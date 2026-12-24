#include "voice.h"
#include "schedule.h"
#include "editor_pin.h"
#include "esp_http_server.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static struct week { uint32_t version; school_day days[5]; } data = {1,{
 {7,{"语文","数学","英语","信息","语文","科学","班会"}},
 {7,{"数学","英语","语文","音乐","美术","选修","选修"}},
 {7,{"数学","语文","英语","体育","语文","语文","数学"}},
 {7,{"语文","英语","数学","体育","劳动","美术","科学"}},
 {6,{"英语","数学","语文","武术","竖笛","数学"}}
}};
static SemaphoreHandle_t lock;
uint32_t schedule_read(int i, school_day *day){
 if(lock)xSemaphoreTake(lock,portMAX_DELAY);
 if(day)*day=data.days[i];
 uint32_t v=data.version;
 if(lock)xSemaphoreGive(lock);
 return v;
}
static esp_err_t reply(httpd_req_t*r,const char *status,const char *body){
 httpd_resp_set_status(r,status);
 httpd_resp_set_type(r,"text/plain; charset=utf-8");
 httpd_resp_set_hdr(r,"Cache-Control","no-store");
 return httpd_resp_sendstr(r,body);
}
static esp_err_t page(httpd_req_t*r){
 extern const char html[] asm("_binary_schedule_html_start");
 httpd_resp_set_type(r,"text/html; charset=utf-8");
 httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
 httpd_resp_set_hdr(r,"Cache-Control","no-store");
 return httpd_resp_sendstr(r,html);
}
// Protocol: version, then five counts each followed by ten lines, including blanks.
static int valid(const char *s){
 int n=0;
 const unsigned char *p=(const unsigned char*)s;
 while(*p){
  if(++n>6)return 0;
  if(*p>=32 && *p<=126){p++;continue;}
  if(*p==0xc2 && p[1]==0xb7){p+=2;continue;}
  if(*p<0xe2||*p>0xef||(p[1]&192)!=128||(p[2]&192)!=128)return 0;
  unsigned u=((*p&15)<<12)|((p[1]&63)<<6)|(p[2]&63);
  if(!(u>=0x4e00 && u<=0x9fff) && u!=0x2014 && u!=0xff08 && u!=0xff09)return 0;
  p+=3;
 }
 return 1;
}
static char *line(char **cursor){
 char *start=*cursor;
 if(!start)return NULL;
 char *next=strchr(start,'\n');
 if(next)*next++=0;
 *cursor=next;
 return start;
}
static bool parse(char *buf,struct week *w){
 char *t=line(&buf),*end;
 unsigned long v=strtoul(t,&end,10);
 if(!v||*end)return false;
 w->version=v;
 for(int i=0;i<5;i++){
  school_day *d=&w->days[i];
  t=line(&buf);
  if(!t||!*t)return false;
  unsigned long count=strtoul(t,&end,10);
  if(*end||count>PERIODS)return false;
  d->count=count;
  for(int j=0;j<PERIODS;j++){
   t=line(&buf);
   if(!t||strlen(t)>=sizeof d->name[j]||!valid(t)){
    ESP_LOGW("schedule","invalid field %d/%d",i,j);
    return false;
   }
   if(j<count)strcpy(d->name[j],t);
  }
 }
 return !buf;
}
static esp_err_t api(httpd_req_t*r){
 static int failures;
 static int64_t until;
 char pin[8];
 if(esp_timer_get_time()<until)return reply(r,"429 Too Many Requests","wait");
 if(httpd_req_get_hdr_value_str(r,"X-Edit-Code",pin,sizeof pin)!=ESP_OK || strcmp(pin,EDIT_PIN)){
  if(++failures>=5){until=esp_timer_get_time()+30000000;failures=0;}
  return reply(r,"403 Forbidden","code");
 }
 failures=0;
 if(!strncmp(r->uri,"/tone",5))return tones_http(r);
 if(strcmp(r->uri,"/week"))return voice_http(r);
 char buf[1100];
 if(r->method==HTTP_POST){
  int len=r->content_len,off=0;
  if(r->content_len>=sizeof buf||len<=0)return reply(r,"400 Bad Request","size");
  while(off<len){
   int got=httpd_req_recv(r,buf+off,len-off);
   if(got<=0)return ESP_FAIL;
   off+=got;
  }
  buf[len]=0;
  struct week w={0};
  if(memchr(buf,0,len)||!parse(buf,&w))return reply(r,"400 Bad Request","invalid");
  if(w.version!=data.version)return reply(r,"409 Conflict","reload");
  w.version++;
  nvs_handle_t h;
  esp_err_t err=nvs_open("class_week",NVS_READWRITE,&h);
  if(err==ESP_OK){
   err=nvs_set_blob(h,"v1",&w,sizeof w);
   if(err==ESP_OK)err=nvs_commit(h);
   nvs_close(h);
  }
  if(err!=ESP_OK)return reply(r,"500 Internal Server Error","storage");
  xSemaphoreTake(lock,portMAX_DELAY);
  data=w;
  xSemaphoreGive(lock);
 }
 int n=snprintf(buf,sizeof buf,"%lu",(unsigned long)data.version);
 for(int i=0;i<5;i++){
  school_day*d=&data.days[i];
  n+=snprintf(buf+n,sizeof buf-n,"\n%u",d->count);
  for(int j=0;j<PERIODS;j++)n+=snprintf(buf+n,sizeof buf-n,"\n%s",d->name[j]);
 }
 return reply(r,"200 OK",buf);
}
void schedule_start(void){
 lock=xSemaphoreCreateMutex();
 if(!lock)return;
 nvs_handle_t h;
 if(nvs_open("class_week",NVS_READONLY,&h)==ESP_OK){
  struct week w;
  size_t sz=sizeof w;
  if(nvs_get_blob(h,"v1",&w,&sz)==ESP_OK && sz==sizeof w && w.version)data=w;
  nvs_close(h);
 }
 httpd_config_t c=HTTPD_DEFAULT_CONFIG();
 c.max_uri_handlers=12;
 c.stack_size=9216;c.max_open_sockets=3;c.lru_purge_enable=true;c.recv_wait_timeout=4;
 httpd_handle_t server;
 if(httpd_start(&server,&c)!=ESP_OK){ESP_LOGE("schedule","HTTP unavailable");return;}
 const httpd_uri_t routes[]={
  {.uri="/tones",.method=HTTP_GET,.handler=api},
  {.uri="/tone/1",.method=HTTP_POST,.handler=api},
  {.uri="/tone/2",.method=HTTP_POST,.handler=api},
  {.uri="/tone/3",.method=HTTP_POST,.handler=api},
  {.uri="/clips",.method=HTTP_GET,.handler=api},
  {.uri="/clip/1",.method=HTTP_GET,.handler=api},
  {.uri="/clip/2",.method=HTTP_GET,.handler=api},
  {.uri="/clip/3",.method=HTTP_GET,.handler=api},
  {.uri="/",.method=HTTP_GET,.handler=page},
  {.uri="/week",.method=HTTP_GET,.handler=api},
  {.uri="/week",.method=HTTP_POST,.handler=api}};
 for(size_t i=0;i<sizeof routes/sizeof routes[0];i++)ESP_ERROR_CHECK(httpd_register_uri_handler(server,&routes[i]));
 ESP_LOGI("schedule","ready v%lu",(unsigned long)data.version);
}
