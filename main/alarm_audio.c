#include "alarm_audio.h"

#include <stdint.h>
#include <string.h>

#include "board_config.h"
#include "board_power.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "voice.h"
static i2s_chan_handle_t rx;
static void voice_init(void);
#include "esp_check.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
static const audio_codec_if_t *mic;
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#define ALARM_SAMPLE_RATE 24000
#define ALARM_TONE_AMPLITUDE 7000
#define ALARM_ATTACK_MS 70
#define ALARM_RELEASE_MS 110
#define CLICK_AMP_SETTLE_MS 40
#define CLICK_DRAIN_MS 120

extern const uint8_t button_click_pcm_start[] asm("_binary_button_click_pcm_start");
extern const uint8_t button_click_pcm_end[] asm("_binary_button_click_pcm_end");

static const char *TAG = "alarm_audio";
static i2s_chan_handle_t s_tx;
static const audio_codec_data_if_t *s_data_if;
static const audio_codec_ctrl_if_t *s_ctrl_if;
static const audio_codec_gpio_if_t *s_gpio_if;
static const audio_codec_if_t *s_codec_if;
static esp_codec_dev_handle_t s_playback;
static SemaphoreHandle_t s_audio_mutex;
static volatile bool s_playing;
static volatile bool s_click_playing;
static bool s_available;

static const int16_t s_sine_wave[64] = {
    0,      3212,   6393,   9512,   12539,  15446,  18204,  20787,
    23170,  25330,  27245,  28898,  30273,  31356,  32138,  32610,
    32767,  32610,  32138,  31356,  30273,  28898,  27245,  25330,
    23170,  20787,  18204,  15446,  12539,  9512,   6393,   3212,
    0,      -3212,  -6393,  -9512,  -12539, -15446, -18204, -20787,
    -23170, -25330, -27245, -28898, -30273, -31356, -32138, -32610,
    -32767, -32610, -32138, -31356, -30273, -28898, -27245, -25330,
    -23170, -20787, -18204, -15446, -12539, -9512,  -6393,  -3212,
};

typedef struct {
    uint16_t frequency;
    uint16_t duration_ms;
    uint16_t gap_ms;
} alarm_note_t;

/* A gentle rising-and-falling chime. The previous 880/660 Hz square wave
 * changed pitch every 85 ms, which made it sound like an emergency siren. */
static const alarm_note_t s_alarm_melody[] = {
    {523, 300, 90},
    {659, 300, 90},
    {784, 430, 130},
    {659, 340, 720},
};

static void write_silence(void)
{
    int16_t silence[128 * 2] = {0};
    (void)esp_codec_dev_write(s_playback, silence, sizeof(silence));
}

static bool amplifier_on(void)
{
    /* Establish a zero-valued I2S stream before connecting the analog power
     * amplifier. This removes the power-up transient from the speaker. */
    write_silence();
    if (board_power_set_speaker(true) != ESP_OK) {
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(CLICK_AMP_SETTLE_MS));
    return true;
}

static void amplifier_off(void)
{
    write_silence();
    vTaskDelay(pdMS_TO_TICKS(8));
    (void)board_power_set_speaker(false);
}

static bool write_alarm_silence(uint32_t duration_ms)
{
    int16_t samples[256 * 2] = {0};
    uint32_t remaining = (ALARM_SAMPLE_RATE * duration_ms) / 1000U;
    while (remaining > 0 && s_playing) {
        const uint32_t frames = remaining < 256U ? remaining : 256U;
        if (esp_codec_dev_write(s_playback, samples, frames * 2U * sizeof(int16_t)) !=
            ESP_CODEC_DEV_OK) {
            ESP_LOGW(TAG, "alarm silence write failed");
            return false;
        }
        remaining -= frames;
    }
    return s_playing;
}

static bool write_alarm_note(uint16_t frequency, uint16_t duration_ms)
{
    int16_t samples[256 * 2];
    const uint32_t total_frames = (ALARM_SAMPLE_RATE * duration_ms) / 1000U;
    const uint32_t attack_frames = (ALARM_SAMPLE_RATE * ALARM_ATTACK_MS) / 1000U;
    const uint32_t release_frames = (ALARM_SAMPLE_RATE * ALARM_RELEASE_MS) / 1000U;
    const uint32_t phase_step = (uint32_t)(((uint64_t)frequency << 32) / ALARM_SAMPLE_RATE);
    uint32_t phase = 0;
    uint32_t produced = 0;

    while (produced < total_frames && s_playing) {
        const uint32_t frames = total_frames - produced < 256U
                                    ? total_frames - produced
                                    : 256U;
        for (uint32_t index = 0; index < frames; ++index) {
            const uint32_t position = produced + index;
            uint32_t amplitude = ALARM_TONE_AMPLITUDE;
            if (position < attack_frames) {
                amplitude = (amplitude * position) / attack_frames;
            }
            const uint32_t remaining = total_frames - position;
            if (remaining < release_frames) {
                const uint32_t release_amplitude =
                    (ALARM_TONE_AMPLITUDE * remaining) / release_frames;
                if (release_amplitude < amplitude) amplitude = release_amplitude;
            }

            const int32_t value =
                ((int32_t)s_sine_wave[phase >> 26] * (int32_t)amplitude) / 32767;
            samples[index * 2U] = (int16_t)value;
            samples[index * 2U + 1U] = (int16_t)value;
            phase += phase_step;
        }
        if (esp_codec_dev_write(s_playback, samples, frames * 2U * sizeof(int16_t)) !=
            ESP_CODEC_DEV_OK) {
            ESP_LOGW(TAG, "alarm note write failed");
            return false;
        }
        produced += frames;
    }
    return s_playing;
}

#include "app_settings.h"
static bool play_custom(int id);
static void alarm_tone_task(void *argument)
{
    unsigned tone=((uintptr_t)argument)>>8,vol=((uintptr_t)argument)&255;
    xSemaphoreTake(s_audio_mutex, portMAX_DELAY);
    alarm_audio_set_volume(vol);
    bool output_ready = vol && s_playing && amplifier_on();
    while (s_playing && output_ready) {
        if(tone && play_custom(tone)){
            if(s_playing)write_alarm_silence(400);
            continue;
        }
        tone=0;
        for (size_t index = 0;
             index < sizeof(s_alarm_melody) / sizeof(s_alarm_melody[0]) && s_playing;
             ++index) {
            if (!write_alarm_note(s_alarm_melody[index].frequency,
                                  s_alarm_melody[index].duration_ms) ||
                !write_alarm_silence(s_alarm_melody[index].gap_ms)) {
                output_ready = false;
                break;
            }
        }
    }
    amplifier_off();
    unsigned normal=app_settings_volume();
    alarm_audio_set_volume(normal<10?0:normal);
    xSemaphoreGive(s_audio_mutex);
    s_playing = false;
    vTaskDelete(NULL);
}

static void click_tone_task(void *argument)
{
    (void)argument;
    xSemaphoreTake(s_audio_mutex, portMAX_DELAY);
    if (!s_playing && amplifier_on()) {
        const size_t length = (size_t)(button_click_pcm_end - button_click_pcm_start);
        size_t offset = 0;
        while (offset < length) {
            const size_t remaining = length - offset;
            const int chunk = (int)(remaining < 256U ? remaining : 256U);
            if (esp_codec_dev_write(s_playback,
                                    (void *)(button_click_pcm_start + offset), chunk) !=
                ESP_CODEC_DEV_OK) {
                ESP_LOGW(TAG, "button click PCM write failed at %u bytes",
                         (unsigned)offset);
                break;
            }
            offset += (size_t)chunk;
        }
        /* Short clips fit in the DMA queue, so write() can return before the
         * speaker has rendered them. Keep IO7 high until the queue drains. */
        vTaskDelay(pdMS_TO_TICKS(CLICK_DRAIN_MS));
        amplifier_off();
    }
    xSemaphoreGive(s_audio_mutex);
    s_click_playing = false;
    vTaskDelete(NULL);
}

esp_err_t alarm_audio_init(void)
{
    i2c_master_bus_handle_t i2c_bus = NULL;
    ESP_RETURN_ON_ERROR(i2c_master_get_bus_handle(BOARD_RTC_I2C_PORT, &i2c_bus), TAG,
                        "get codec I2C bus");
    ESP_RETURN_ON_ERROR(board_power_set_speaker(false), TAG, "mute speaker amplifier");

    i2s_chan_config_t channel_config = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    channel_config.auto_clear = true;
    channel_config.dma_desc_num=12;
    channel_config.dma_frame_num=256;
    ESP_RETURN_ON_ERROR(i2s_new_channel(&channel_config,&s_tx,&rx),TAG,"duplex");
    i2s_std_config_t cfg={
        .clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(ALARM_SAMPLE_RATE),
        .slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO),
        .gpio_cfg={.mclk=BOARD_AUDIO_PIN_MCLK,.bclk=BOARD_AUDIO_PIN_BCLK,.ws=BOARD_AUDIO_PIN_WS,
                   .dout=BOARD_AUDIO_PIN_DOUT,.din=BOARD_AUDIO_PIN_DIN}
    };
    cfg.clk_cfg.mclk_multiple=I2S_MCLK_MULTIPLE_512;
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_tx,&cfg),TAG,"TX");
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(rx,&cfg),TAG,"RX");
    ESP_RETURN_ON_ERROR(i2s_channel_enable(s_tx),TAG,"TX enable");

    audio_codec_i2s_cfg_t data_config = {
        .port = I2S_NUM_0,
        .tx_handle = s_tx,
    };
    s_data_if = audio_codec_new_i2s_data(&data_config);
    audio_codec_i2c_cfg_t control_config = {
        .port = BOARD_RTC_I2C_PORT,
        .addr = ES8311_CODEC_DEFAULT_ADDR,
        .bus_handle = i2c_bus,
    };
    s_ctrl_if = audio_codec_new_i2c_ctrl(&control_config);
    s_gpio_if = audio_codec_new_gpio();
    es8311_codec_cfg_t codec_config = {
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC,
        .ctrl_if = s_ctrl_if,
        .gpio_if = s_gpio_if,
        .pa_pin = GPIO_NUM_NC,
        .use_mclk = true, .mclk_div=512,
        .hw_gain.pa_gain = 6,
    };
    s_codec_if = es8311_codec_new(&codec_config);
    esp_codec_dev_cfg_t device_config = {
        .codec_if = s_codec_if,
        .data_if = s_data_if,
        .dev_type = ESP_CODEC_DEV_TYPE_OUT,
    };
    s_playback = esp_codec_dev_new(&device_config);
    if (s_data_if == NULL || s_ctrl_if == NULL || s_gpio_if == NULL || s_codec_if == NULL ||
        s_playback == NULL) {
        return ESP_ERR_NO_MEM;
    }
    esp_codec_dev_sample_info_t sample_info = {
        .sample_rate = ALARM_SAMPLE_RATE,
        .channel = 2, .mclk_multiple=512,
        .bits_per_sample = 16,
    };
    if (esp_codec_dev_open(s_playback, &sample_info) != ESP_CODEC_DEV_OK) {
        return ESP_FAIL;
    }
    if (esp_codec_dev_set_out_mute(s_playback, false) != ESP_CODEC_DEV_OK) {
        return ESP_FAIL;
    }
    write_silence();
    s_audio_mutex = xSemaphoreCreateMutex();
    if (s_audio_mutex == NULL) {
        return ESP_ERR_NO_MEM;
    }
    s_available = true;
    control_config.addr=ES7210_CODEC_DEFAULT_ADDR;
    if(i2c_master_probe(i2c_bus,control_config.addr>>1,100)==ESP_OK){
        es7210_codec_cfg_t adc={.ctrl_if=audio_codec_new_i2c_ctrl(&control_config),
            .mic_selected=ES7210_SEL_MIC1|ES7210_SEL_MIC2,.mclk_div=512};
        if(adc.ctrl_if)mic=es7210_codec_new(&adc);
        if(mic && (mic->set_fs(mic,&sample_info) || mic->set_mic_gain(mic,30) ||
                   mic->enable(mic,true) || mic->enable(mic,false)))mic=NULL;
    }
    voice_init();
    ESP_LOGI(TAG, "ES8311 alarm audio ready");
    return ESP_OK;
}

esp_err_t alarm_audio_set_volume(uint8_t volume)
{
    if (!s_available || volume > 100) {
        return ESP_ERR_INVALID_ARG;
    }
    return esp_codec_dev_set_out_vol(s_playback, (float)volume) == ESP_CODEC_DEV_OK
               ? ESP_OK
               : ESP_FAIL;
}

esp_err_t alarm_audio_click(void)
{
    if (!s_available || s_playing || voice_state()!=V_IDLE) {
        return ESP_ERR_INVALID_STATE;
    }
    if (s_click_playing) {
        return ESP_OK;
    }
    s_click_playing = true;
    /* Keep UI navigation responsive: the short I2S write must not preempt the
     * LVGL task while it is constructing and drawing the next page. */
    if (xTaskCreatePinnedToCore(click_tone_task, "button_click", 4096, NULL, 1, NULL, 1) !=
        pdPASS) {
        s_click_playing = false;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

esp_err_t alarm_audio_start(uint8_t tone,uint8_t volume)
{
    if (!s_available) {
        return ESP_ERR_INVALID_STATE;
    }
    if (s_playing) {
        return ESP_OK;
    }
    voice_stop();
    s_playing = true;
    if (xTaskCreatePinnedToCore(alarm_tone_task, "alarm_tone", 6144, (void*)(uintptr_t)((tone<<8)|volume), 4, NULL, 1) !=
        pdPASS) {
        s_playing = false;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void alarm_audio_stop(void)
{
    s_playing = false;
}

bool alarm_audio_available(void)
{
    return s_available;
}

#include "adpcm.h"
#include "esp_partition.h"
#include "esp_timer.h"
#include "rtc_pcf85063.h"
#include <stdatomic.h>
#include <stdio.h>
#define STRIDE 0x290000u
#define BLOCK 4096u
#define MAX_BYTES (600u*4000u)
#define MAGIC 0x31434552u
_Static_assert(MAX_BYTES+BLOCK<=STRIDE,"slot size");
typedef struct {uint32_t magic,bytes;rtc_datetime_t when;} clip;
static clip clips[3];
static const esp_partition_t *disk;
static atomic_int mode,position;
static atomic_bool stopped,sharing,failed;
static int slot;
static uint8_t sector[BLOCK];
static int16_t wave[1536];
static uint32_t base(int i){return STRIDE*i;}
static void voice_init(void){
 disk=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,0x40,"voice");
 if(!disk||disk->size<3*STRIDE){disk=NULL;ESP_LOGE(TAG,"no voice partition");return;}
 for(int i=0;i<3;i++){
  clip c;
  if(esp_partition_read(disk,base(i),&c,sizeof c)==ESP_OK && c.magic==MAGIC &&
     c.bytes && c.bytes<=MAX_BYTES)clips[i]=c;
 }
 ESP_LOGI(TAG,"voice partition %lu, ES7210 %s",(unsigned long)disk->size,mic?"ready":"missing");
}
int voice_state(void){return mode;}
bool voice_ready(void){return disk && mic;}
bool voice_failed(void){return failed;}
int voice_seconds(int i){
 int state=mode;
 if(state==V_REC||state==V_PLAY)return position/4000;
 if(state==V_DELETE)return 0;
 return (clips[i].bytes+3999)/4000;
}
void voice_stamp(int i,char *out,size_t n){
 if(mode!=V_IDLE){*out=0;return;}
 rtc_datetime_t d=clips[i].when;
 snprintf(out,n,"%02u/%02u  %02u:%02u",d.month,d.day,d.hour,d.minute);
}
void voice_stop(void){stopped=true;}
void voice_share(bool on){sharing=on;}
static bool flush_voice(uint32_t addr,unsigned n){
 return esp_partition_erase_range(disk,addr,BLOCK)==ESP_OK &&
        esp_partition_write(disk,addr,sector,n)==ESP_OK;
}
static bool capture_voice(void){
 clip c={.magic=MAGIC};
 rtc_pcf85063_read(&c.when);
 uint32_t addr=base(slot);
 if(esp_partition_erase_range(disk,addr,BLOCK)!=ESP_OK)return false;
 if(mic->enable(mic,true))return false;
 if(i2s_channel_enable(rx)!=ESP_OK){mic->enable(mic,false);return false;}
 predictor p={0};
 unsigned filled=0;
 bool ok=true;
 int64_t start=esp_timer_get_time();
 while(!stopped && c.bytes<MAX_BYTES && esp_timer_get_time()-start<600000000LL){
  size_t got=0;
  if(i2s_channel_read(rx,wave,sizeof wave,&got,300)!=ESP_OK||got!=sizeof wave){ok=false;break;}
  for(unsigned j=0;j<1536 && c.bytes<MAX_BYTES;j+=12){
   int a=(wave[j]+wave[j+2]+wave[j+4])/3;
   int b=(wave[j+6]+wave[j+8]+wave[j+10])/3;
   unsigned low=pack_sample(&p,a);
   sector[filled++]=low|(pack_sample(&p,b)<<4);
   c.bytes++;
  }
  position=c.bytes;
  if(filled==BLOCK){
   addr+=BLOCK;
   if(!flush_voice(addr,filled)){ok=false;break;}
   filled=0;
  }
 }
 i2s_channel_disable(rx);
 mic->enable(mic,false);
 if(!ok||!c.bytes)return false;
 if(filled&&!flush_voice(addr+BLOCK,filled))return false;
 if(esp_partition_write(disk,base(slot),&c,sizeof c)!=ESP_OK)return false;
 clips[slot]=c;
 return true;
}
static void wav_header(char *h,uint32_t bytes){
 uint32_t riff=bytes+36;
 memcpy(h,"RIFF....WAVEfmt \020\0\0\0\1\0\1\0\100\037\0\0\200\076\0\0\2\0\020\0data....",44);
 memcpy(h+4,&riff,4);memcpy(h+40,&bytes,4);
}
static bool render_voice(int i,httpd_req_t*r){
 uint32_t total=clips[i].bytes;
 predictor p={0};
 if(r){
  char header[44],name[100];
  wav_header(header,total*4);
  snprintf(name,sizeof name,"attachment; filename=Voice-%d-%02u%02u-%02u%02u.wav",i+1,
   clips[i].when.month,clips[i].when.day,clips[i].when.hour,clips[i].when.minute);
  httpd_resp_set_type(r,"audio/wav");
  httpd_resp_set_hdr(r,"Content-Disposition",name);
  httpd_resp_set_hdr(r,"Cache-Control","no-store");
  if(httpd_resp_send_chunk(r,header,44)!=ESP_OK)return false;
 }
 for(unsigned off=0;off<total;){
  if(r?!sharing:stopped)return !r;
  unsigned n=total-off;
  if(n>BLOCK)n=BLOCK;
  if(esp_partition_read(disk,base(i)+BLOCK+off,sector,n)!=ESP_OK)return false;
  for(unsigned j=0;j<n;){
   if(r?!sharing:stopped)return !r;
   int k=0,repeat=r?1:6;
   while(j<n && k+2*repeat<=1536){
    unsigned v=sector[j++];
    for(int shift=0;shift<=4;shift+=4){
     int16_t x=expand_sample(&p,(v>>shift)&15);
     for(int m=0;m<repeat;m++)wave[k++]=x;
    }
   }
   if(r){if(httpd_resp_send_chunk(r,(char*)wave,k*2)!=ESP_OK)return false;}
   else if(esp_codec_dev_write(s_playback,wave,k*2)!=ESP_CODEC_DEV_OK)return false;
   position=off+j;
  }
  off+=n;
 }
 return !r||httpd_resp_send_chunk(r,NULL,0)==ESP_OK;
}
static void voice_worker(void *unused){
 bool ok=false;
 if(mode==V_DELETE){
  unsigned bytes=clips[slot].bytes;
  ok=esp_partition_erase_range(disk,base(slot),BLOCK)==ESP_OK;
  if(ok){
   clips[slot]=(clip){0};
   for(unsigned off=0;off<bytes;off+=BLOCK){
    if(esp_partition_erase_range(disk,base(slot)+BLOCK+off,BLOCK)!=ESP_OK){ok=false;break;}
    position=off+BLOCK;
    vTaskDelay(1);
   }
  }
 }else{
  xSemaphoreTake(s_audio_mutex,portMAX_DELAY);
  if(mode==V_REC){if(!stopped)ok=capture_voice();}
  else if(!stopped && amplifier_on()){
   ok=render_voice(slot,NULL);
   vTaskDelay(pdMS_TO_TICKS(150));
   amplifier_off();
  }
  xSemaphoreGive(s_audio_mutex);
 }
 failed=!ok;
 mode=V_IDLE;
 vTaskDelete(NULL);
}
bool voice_begin(int job,int i){
 int expected=V_IDLE;
 if(!disk||i<0||i>=3||s_playing||!atomic_compare_exchange_strong(&mode,&expected,job))return false;
 if((job==V_REC && (!mic||clips[i].bytes)) || (job!=V_REC&&!clips[i].bytes)){
  mode=V_IDLE;return false;
 }
 slot=i;position=0;stopped=false;failed=false;
 if(xTaskCreate(voice_worker,"voice",6144,NULL,5,NULL)!=pdPASS){failed=true;mode=V_IDLE;return false;}
 return true;
}
esp_err_t voice_http(httpd_req_t*r){
 if(!sharing)return httpd_resp_send_err(r,HTTPD_403_FORBIDDEN,"locked");
 int expected=V_IDLE;
 if(!atomic_compare_exchange_strong(&mode,&expected,V_SEND))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"busy");
 esp_err_t err=ESP_OK;
 if(!strcmp(r->uri,"/clips")){
  char buf[160];
  snprintf(buf,sizeof buf,"%lu,%lu,%lu",(unsigned long)clips[0].bytes,
   (unsigned long)clips[1].bytes,(unsigned long)clips[2].bytes);
  httpd_resp_set_hdr(r,"Cache-Control","no-store");
  err=httpd_resp_sendstr(r,buf);
 }else{
  int i=r->uri[6]-'1';
  if(i<0||i>=3||!clips[i].bytes)err=httpd_resp_send_err(r,HTTPD_404_NOT_FOUND,"empty");
  else if(!render_voice(i,r))err=ESP_FAIL;
 }
 mode=V_IDLE;
 return err;
}

#include "tones.inc"
