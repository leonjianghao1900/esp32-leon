#include "alarm_store.h"
#include "app_settings.h"
typedef struct {uint8_t hour,minute,days_mask;bool enabled;} legacy_alarm;

#include <string.h>

#include "esp_check.h"
#include "nvs.h"
#include "study_store.h"

#define ALARM_MAGIC   0x414C524DU
#define ALARM_VERSION 1U
#define ALARM_NS      "alarm_clock"
#define ALARM_KEY     "config"

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    legacy_alarm config;
} alarm_blob_t;

static const char *TAG = "alarm_store";
static nvs_handle_t s_nvs;
static alarm_blob_t s_alarm;


static alarm_config_t clocks[CLOCK_COUNT];

esp_err_t alarm_store_init(void){
 ESP_RETURN_ON_ERROR(nvs_open(ALARM_NS,NVS_READWRITE,&s_nvs),TAG,"open alarms");
 size_t n=sizeof clocks;
 esp_err_t result=nvs_get_blob(s_nvs,"ten_v2",clocks,&n);
 if(result==ESP_OK && n==sizeof clocks)return ESP_OK;
 legacy_alarm old[CLOCK_COUNT]={0};
 n=sizeof old;
 if(nvs_get_blob(s_nvs,"ten_v1",old,&n)!=ESP_OK || n!=sizeof old){
  n=sizeof s_alarm;
  if(nvs_get_blob(s_nvs,ALARM_KEY,&s_alarm,&n)==ESP_OK && n==sizeof s_alarm &&
     s_alarm.magic==ALARM_MAGIC && s_alarm.version==1)old[0]=s_alarm.config;
 }
 for(int i=0;i<CLOCK_COUNT;i++){
  legacy_alarm a=old[i];
  if(a.hour<24 && a.minute<60 && a.days_mask<=127)
   clocks[i]=(alarm_config_t){a.hour,a.minute,a.days_mask,a.enabled,0,app_settings_volume()};
 }
 ESP_RETURN_ON_ERROR(nvs_set_blob(s_nvs,"ten_v2",clocks,sizeof clocks),TAG,"migrate");
 return nvs_commit(s_nvs);

}
alarm_config_t alarm_at(int i){return clocks[i];}
esp_err_t alarm_put(int i,alarm_config_t a){
 if(i<0||i>=CLOCK_COUNT||a.hour>=24||a.minute>=60||a.days_mask>127||a.tone>8||a.volume>100)return ESP_ERR_INVALID_ARG;
 alarm_config_t copy[CLOCK_COUNT];
 memcpy(copy,clocks,sizeof copy);
 copy[i]=a;
 esp_err_t r=nvs_set_blob(s_nvs,"ten_v2",copy,sizeof copy);
 if(r==ESP_OK)r=nvs_commit(s_nvs);
 if(r==ESP_OK)clocks[i]=a;
 return r;
}
int alarm_match_index(const rtc_datetime_t *now){
 if(!now)return -1;
 int weekday=study_monday_weekday(study_days_from_civil(now->year,now->month,now->day));
 for(int i=0;i<CLOCK_COUNT;i++){
  alarm_config_t a=clocks[i];
  if(a.enabled && (a.days_mask&(1<<weekday)) && now->hour==a.hour && now->minute==a.minute)return i;
 }
 return -1;
}
