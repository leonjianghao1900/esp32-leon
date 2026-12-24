/* Two 128 KiB banks in the unused tail of each voice slot. Commit header last. */
#define BANK_BYTES 0x20000u
#define TONE_LIMIT 120000u
#define TONE_TAG 0x32474e52u
_Static_assert(BLOCK+MAX_BYTES<=STRIDE-2*BANK_BYTES,"voice overlap");
_Static_assert(BLOCK+TONE_LIMIT<=BANK_BYTES,"tone overflow");
typedef struct {uint32_t tag,seq,len;} tone_header;
typedef struct {uint32_t addr,bytes;} source_ref;
static unsigned bank_offset(int i,int bank){
 return base(i)+STRIDE-(2-bank)*BANK_BYTES;
}
static int newest(int i,tone_header *h){
 *h=(tone_header){0};
 int active=-1;
 if(!disk)return active;
 for(int j=0;j<2;j++){
  tone_header t;
  if(esp_partition_read(disk,bank_offset(i,j),&t,sizeof t)==ESP_OK &&
     t.tag==TONE_TAG && t.len>0 && t.len<=TONE_LIMIT && t.seq>h->seq){
   *h=t;active=j;
  }
 }
 return active;
}
static source_ref tone_source(int id){
 if(id>=1&&id<=3 && disk && mode!=V_DELETE && mode!=V_REC)
  return (source_ref){base(id-1)+BLOCK,clips[id-1].bytes};
 if(id>=4&&id<=6){
  tone_header h;
  int bank=newest(id-4,&h);
  if(bank>=0)return (source_ref){bank_offset(id-4,bank)+BLOCK,h.len};
 }
 return (source_ref){0};
}
bool tone_exists(int id){
 return id==0 || id==7 || id==8 || tone_source(id).bytes!=0;
}
static esp_err_t upload_tone(httpd_req_t *r,int i){
 if(!disk||i<0||i>=3||r->content_len<4000||r->content_len>4*TONE_LIMIT||(r->content_len%4))
  return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"length");
 tone_header previous;
 int bank=newest(i,&previous)==0?1:0;
 unsigned addr=bank_offset(i,bank);
 tone_header h={TONE_TAG,previous.seq+1,r->content_len/4};
 if(esp_partition_erase_range(disk,addr,BLOCK)!=ESP_OK)return ESP_FAIL;
 predictor p={0};
 unsigned used=0,off=0;
 for(size_t remaining=r->content_len;remaining;){
  size_t want=remaining>2048?2048:remaining,got=0;
  while(got<want){
   if(!sharing)return ESP_FAIL;
   int n=httpd_req_recv(r,(char*)wave+got,want-got);
   if(n<=0)return ESP_FAIL;
   got+=n;
  }
  remaining-=got;
  for(unsigned j=0;j<got/2;j+=2){
   unsigned lo=pack_sample(&p,wave[j]);
   sector[used++]=lo|(pack_sample(&p,wave[j+1])<<4);
  }
  if(used==BLOCK||!remaining){
   if(!flush_voice(addr+BLOCK+off,used))return ESP_FAIL;
   off+=used;used=0;
  }
 }
 if(!sharing||off!=h.len||esp_partition_write(disk,addr,&h,sizeof h)!=ESP_OK)return ESP_FAIL;
 return httpd_resp_sendstr(r,"ok");
}
esp_err_t tones_http(httpd_req_t *r){
 if(!sharing)return httpd_resp_send_err(r,HTTPD_403_FORBIDDEN,"locked");
 int expected=V_IDLE;
 if(!atomic_compare_exchange_strong(&mode,&expected,V_SEND))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"busy");
 esp_err_t err;
 if(r->method==HTTP_GET){
  char buf[64];
  snprintf(buf,sizeof buf,"%u,%u,%u",(unsigned)tone_source(4).bytes,(unsigned)tone_source(5).bytes,(unsigned)tone_source(6).bytes);
  httpd_resp_set_hdr(r,"Cache-Control","no-store");
  err=httpd_resp_sendstr(r,buf);
 }else err=upload_tone(r,r->uri[6]-'1');
 mode=V_IDLE;
 return err;
}
/* Separate buffers let an alarm interrupt a transfer without corrupting either stream. */
static int16_t ring_pcm[768];
static uint8_t ring_data[512];
static bool play_custom(int id){
 if(id==7||id==8){
  extern const uint8_t desk[] asm("_binary_desk_pcm_start"),desk_end[] asm("_binary_desk_pcm_end");
  extern const uint8_t clock_data[] asm("_binary_clock_pcm_start"),clock_end[] asm("_binary_clock_pcm_end");
  const uint8_t *p=id==7?desk:clock_data;
  size_t remaining=id==7?(size_t)(desk_end-desk):(size_t)(clock_end-clock_data);
  while(s_playing&&remaining){
   size_t n=remaining>sizeof ring_pcm?sizeof ring_pcm:remaining;
   memcpy(ring_pcm,p,n);
   if(esp_codec_dev_write(s_playback,ring_pcm,n)!=ESP_CODEC_DEV_OK)return false;
   p+=n;remaining-=n;
  }
  return true;
 }
 source_ref src=tone_source(id);
 if(!src.bytes)return false;
 predictor p={0};
 for(unsigned off=0;off<src.bytes && s_playing;){
  unsigned n=src.bytes-off;
  if(n>sizeof ring_data)n=sizeof ring_data;
  if(esp_partition_read(disk,src.addr+off,ring_data,n)!=ESP_OK)return false;
  off+=n;
  for(unsigned j=0;j<n && s_playing;){
   unsigned k=0;
   while(j<n&&k<768){
    int v=ring_data[j++];
    for(int b=0;b<=4;b+=4){
     int16_t x=expand_sample(&p,(v>>b)&15);
     for(int m=0;m<6;m++)ring_pcm[k++]=x;
    }
   }
   if(esp_codec_dev_write(s_playback,ring_pcm,k*2)!=ESP_CODEC_DEV_OK)return false;
  }
 }
 return true;
}
