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
static pg_world_t saved;
static int present;
static int nvs_get_blob(int h,const char *key,void *buf,size_t *size){
 if(!strcmp(key,"pets1")){
   assert(*size==sizeof legacy);memcpy(buf,&legacy,*size);return 0;
 }
 assert(!strcmp(key,"world3") && *size==sizeof saved);
 if(!present)return 1;
 memcpy(buf,&saved,*size);return 0;
}
static int nvs_set_blob(int h,const char *key,const void *buf,size_t size){
 assert(!strcmp(key,"world3") && size==sizeof saved);
 memcpy(&saved,buf,size);present=1;return 0;
}
''' + g[g.index('static void pg_load'):g.index('static int pg_limit')] + '''
int main(void){
 legacy=grove;legacy.selected=2;
 legacy.pet[2]=(pg_pet_t){97,48,1499,12,34,56,63};
 pg_load();assert(!memcmp(&legacy,&grove,sizeof legacy));
 pg_grow(3,3600);
 assert(!pg_apply(PG_DECOR,3,true));
 assert(!pg_apply(PG_BADGE,1,false));
 assert(!pg_apply(PG_ALBUM,3,false));
 pg_store();
 memset(&grove,0,sizeof grove);memset(&garden,0,sizeof garden);
 pg_load();
 assert(grove.selected==2 && pg_current()->coins==77 && pg_current()->gear==63);
 assert(garden.flower==4 && garden.placed==8 && garden.time[3]==3600);
 assert(pg_apply(PG_BADGE,1,false) && pg_current()->coins==77);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'test'
    subprocess.run(['cc','-I',str(d),'-x','c','-','-o',str(exe)],input=src,text=True,check=True)
    subprocess.run([exe],check=True)
    print('V2 import and V3 save/reload passed')
