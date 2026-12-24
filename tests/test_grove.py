from pathlib import Path
p=Path(__file__).resolve().parents[1]/'main'
s=(p/'study_store.c').read_text()
h=(p/'study_store.h').read_text()
g=(p/'grove.inc').read_text()
g=g.replace('#include "grove_style.inc"', '')
src='''#include <assert.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
typedef int esp_err_t;
typedef int nvs_handle_t;
typedef struct {int year,month,day;} rtc_datetime_t;
#define ESP_OK 0
#define ESP_ERR_INVALID_ARG 1
#define ESP_RETURN_ON_FALSE(a,...) assert(a)
#define ESP_RETURN_ON_ERROR(a,...) assert((a)==0)
#define ESP_LOGI(...)
#define nvs_open(...) 0
#define nvs_commit(...) 0
#define nvs_set_blob(...) 0
static int read_old(const char *,void *,size_t*);
#define nvs_get_blob(n,k,b,z) read_old(k,b,z)
''' +h[h.index('typedef enum'):]+s[s.index('#define STORE_MAGIC'):]+'''
static old_store_t old;
static int read_old(const char *key,void *dest,size_t *size){
 if(strcmp(key,"weeks"))return 1;
 assert(*size==sizeof old);
 memcpy(dest,&old,sizeof old);return 0;
}
static void pg_store(void){}
static rtc_datetime_t s_now={2026,12,24};
''' +g[g.index('typedef struct'):g.index('static const char *pg_names')]+g[g.index('static pg_pet_t *pg_current'):g.index('static int64_t pg_due')]+g[g.index('static bool pg_today'):g.index('static lv_obj_t *pg_image')]+'''
int main(void){
 rtc_datetime_t date={2026,12,24};
 old=(old_store_t){.magic=STORE_MAGIC,.version=1,.size=sizeof old};
 assert(sizeof old==80);
 old.current.monday_day=monday_anchor(&date);old.current.subject_seconds[2]=1234;
 old.current.sessions[1]=6;old.current.break_seconds=91;old.previous.subject_seconds[1]=720;
 study_store_init(&date);
 assert(study_store_previous()->subject_seconds[1]==720 && study_store_current()->sessions[1]==6);
 assert(study_store_current()->subject_seconds[3]==0 && study_store_focus_seconds()==1234);
 study_store_add_session(STUDY_SUBJECT_PRACTICE,1800,&date);
 study_store_add_session(STUDY_SUBJECT_BREAK,9,&date);
 assert(study_store_current()->break_seconds==100&&study_store_current()->sessions[3]==1);
 assert(study_store_focus_seconds()==3034 && study_store_current()->completion_mask==8);
 assert(pg_credit(1499)==0 && pg_credit(1)==1 && pg_credit(1800)==1);
 assert(pg_current()->coins==56 && pg_current()->sessions==2 && pg_current()->seconds==300);
 grove.selected=2;assert(pg_current()->coins==36 && pg_current()->seconds==0);
 date.day=31;study_store_refresh_period(&date);
 assert(study_store_previous()->subject_seconds[3]==1800&&study_store_focus_seconds()==0);
 pg_pet_t pet={.coins=128,.food=90,.energy=5,.joy=20};
 assert(pg_stage(11)==0 && pg_stage(12)==1 && pg_stage(47)==1 && pg_stage(48)==2 && pg_stage(95)==2 && pg_stage(96)==3);
 assert(pg_trade(&pet,0)==PG_DONE && pet.food==100 && pg_trade(&pet,0)==PG_FULL && pet.coins==125);
 assert(pg_trade(&pet,1)==PG_DONE && pet.energy==35);
 assert(pg_trade(&pet,2)==PG_DONE && pet.joy==45);
 for(int i=3;i<6;i++)assert(pg_trade(&pet,i)==PG_DONE && pg_on(&pet,i));
 assert(pet.coins==0 && pet.gear==63 && pg_trade(&pet,2)==PG_POOR && pet.joy==45);
 assert(pg_trade(&pet,4)==PG_DONE && !pg_on(&pet,4) && pg_owned(&pet,4));
 assert(pg_trade(&pet,4)==PG_DONE && pet.gear==63 && !pg_current()->gear);
 assert(sizeof(pg_world_t)==72 && sizeof(pg_save_t)==52);
 pg_grow(STUDY_SUBJECT_BREAK,5000);
 assert(!pg_earned(0) && pg_blooms()==0);
 pg_grow(0,1499);assert(!pg_growth(0));pg_grow(0,1);
 assert(pg_growth(0)==1 && pg_earned(0) && pg_apply(PG_ALBUM,0,true));
 pg_grow(0,1500);assert(!pg_apply(PG_ALBUM,0,true) && garden.flower==1);
 for(int i=1;i<4;i++)pg_grow(i,3000);
 assert(pg_blooms()==4 && pg_earned(2) && !pg_earned(1));
 pg_grow(3,600);assert(pg_earned(1));
 pg_current()->coins=0;assert(pg_apply(PG_DECOR,0,true));
 pg_current()->coins=90;
 for(int i=0;i<4;i++){
    assert(pg_apply(PG_DECOR,i,false));
    assert(!pg_apply(PG_DECOR,i,true));
 }
 assert(pg_current()->coins==0 && garden.placed==15 && pg_earned(3));
 assert(!pg_apply(PG_DECOR,2,false) && garden.placed==11 && !pg_current()->coins);
 for(int i=0;i<4;i++){
    assert(!pg_apply(PG_BADGE,i,false));assert(pg_apply(PG_BADGE,i,false));
 }
 assert(pg_current()->coins==40);
 assert(trail.tickets==3 && trail.tasks==1 && pg_claim(0) && !pg_claim(0));
 assert(trail.tickets==4 && !pg_claim(2));
 pg_loot_t loot;
 assert(pg_loot(0,35,&loot)&&loot.coins==5&&!loot.duplicate);
 assert(pg_loot(0,99,&loot)&&loot.coins==8&&loot.duplicate);
 assert(pg_loot(1,99,&loot)&&loot.coins==10&&trail.wood==0);
 assert(pg_loot(2,9,&loot)&&loot.coins==20&&trail.tickets==0);
 assert(!pg_loot(3,9,&loot)&&pg_claim(2)&&!pg_claim(2));
 assert(pg_roll(20261225)&&!pg_roll(20261224)&&!trail.paid&&!trail.tasks&&trail.stamps==7);
 unsigned counts[3]={0};
 for(unsigned r=0;r<100;r++){
    trail.wood=0;trail.tickets=1;assert(pg_loot(r%6,r,&loot));counts[loot.tier]++;
 }
 assert(counts[0]==65&&counts[1]==25&&counts[2]==10&&trail.stamps==63);
 puts("V3.1 chest ranges, pity, duplicates, stamps, tickets and daily rollover passed");
 puts("V3 subjects, garden, album, decor and one-time rewards passed");
 puts("V2 stages, food, wardrobe and balances passed");
 puts("V1 migration, practice, break isolation, weekly rollover and pet rewards passed");
}
'''
import subprocess, tempfile
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'test'
    subprocess.run(['cc','-I',str(p),'-x','c','-','-o',str(exe)],input=src,text=True,check=True)
    subprocess.run([exe],check=True)
