"""Compile the real load/store functions against an in-memory NVS fixture."""
from pathlib import Path
import subprocess
import tempfile

d = Path(__file__).resolve().parents[1] / 'main'
g = (d/'grove.inc').read_text()
src = '''
#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
typedef int nvs_handle_t, esp_err_t;
#define ESP_OK 0
#define ESP_ERROR_CHECK(x) assert((x)==0)
#define ESP_ERR_NO_MEM 1
#define ESP_LOGI(...)
#define ESP_LOGW(...)
#define nvs_open(...) 0
#define nvs_close(...)
#define nvs_commit(...) 0
#define uptime_ms() 0
static uint16_t *pg_small, scratch[2304];
#define heap_caps_aligned_alloc(...) scratch
#define heap_caps_malloc(...) scratch
''' + g[g.index('typedef struct'):g.index('static const char *pg_names')] + g[g.index('static pg_pet_t *pg_current'):g.index('static lv_obj_t *pg_canvas')] + '''
static pg_save_t legacy;
static pg_game_t saved;
static pg_world_t v3;
static int present;
static int nvs_get_blob(int h,const char *key,void *buf,size_t *size){
 if(!strcmp(key,"world3")){
   if(!v3.pets.pet[2].coins)return 1;
   assert(*size==sizeof v3);memcpy(buf,&v3,*size);return 0;
 }
 if(!strcmp(key,"pets1")){
   assert(*size==sizeof legacy);memcpy(buf,&legacy,*size);return 0;
 }
 assert(!strcmp(key,"world31") && *size==sizeof saved);
 if(!present)return 1;
 memcpy(buf,&saved,*size);return 0;
}
static int nvs_set_blob(int h,const char *key,const void *buf,size_t size){
 assert(!strcmp(key,"world31") && size==sizeof saved);
 memcpy(&saved,buf,size);present=1;return 0;
}
''' + g[g.index('static void pg_load'):g.index('static bool pg_today')] + '''
int main(void){
 legacy=grove;legacy.selected=2;
 legacy.pet[2]=(pg_pet_t){97,48,1499,12,34,56,63};
 pg_load();assert(!memcmp(&legacy,&grove,sizeof legacy));
 pg_grow(3,3600);
 assert(!pg_apply(PG_DECOR,3,true));
 assert(!pg_apply(PG_BADGE,1,false));
 assert(!pg_apply(PG_ALBUM,3,false));
 v3=(pg_world_t){grove,garden};
 memset(&grove,0,sizeof grove);memset(&garden,0,sizeof garden);
 pg_load();assert(garden.flower==4 && pg_current()->coins==77 && trail.tickets==1);
 trail.stamps=27;trail.wood=2;trail.day=20261224;trail.tasks=trail.paid=7;trail.tickets=8;
 pg_store();
 memset(&trail,0,sizeof trail);
 memset(&grove,0,sizeof grove);memset(&garden,0,sizeof garden);
 pg_load();
 assert(trail.stamps==27 && trail.wood==2 && trail.paid==7 && trail.tickets==8);
 assert(grove.selected==2 && pg_current()->coins==77 && pg_current()->gear==63);
 assert(garden.flower==4 && garden.placed==8 && garden.time[3]==3600);
 assert(pg_apply(PG_BADGE,1,false) && pg_current()->coins==77);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'test'
    subprocess.run(['cc','-I',str(d),'-x','c','-','-o',str(exe)],input=src,text=True,check=True)
    subprocess.run([exe],check=True)
    print('V2/V3 import and V3.1 save/reload passed')
