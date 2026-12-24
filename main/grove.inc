/* Pocket Grove: only the LVGL thread owns these objects and the save state. */
#include "grove_art.h"
#include "esp_heap_caps.h"
#include "nvs.h"
#include "esp_random.h"
typedef struct {
    uint32_t coins, sessions, seconds;
    uint8_t food, joy, energy, gear;
} pg_pet_t;
typedef struct { uint32_t selected; pg_pet_t pet[3]; } pg_save_t;
static pg_save_t grove={0,{{36,0,0,68,83,55,0},{36,0,0,76,77,65,0},{36,0,0,84,71,75,0}}};
static const char *pg_names[]={"橘子","糯米","青豆"};
static const uint16_t *pg_rooms[]={pg_room0,pg_room1,pg_room2};
static const uint16_t *pg_frames[][6]={
 {pg_pet00,pg_pet01,pg_pet02,pg_pet03,pg_pet04,pg_pet05},
 {pg_pet10,pg_pet11,pg_pet12,pg_pet13,pg_pet14,pg_pet15},
 {pg_pet20,pg_pet21,pg_pet22,pg_pet23,pg_pet24,pg_pet25}};
static pg_pet_t *pg_current(void){return &grove.pet[grove.selected];}
#include "grove_garden.h"
#include "grove_trail.h"
static int64_t pg_due,pg_until,pg_msg_end,pg_next;
static lv_obj_t *pg_canvas,*pg_name,*pg_money,*pg_note,*pg_mini;
static uint16_t *pg_buf;
static uint16_t *pg_small;
static int pg_event,pg_weather,pg_override=-1;
enum {PG_IDLE,PG_FEED,PG_PLAY,PG_WASH,PG_SLEEP,PG_PAT,PG_CHANGE,PG_SKY,PG_BACK,PG_WIN,PG_SHOP,PG_HUB,PG_TRIP,PG_STUDY,PG_PICK};
static void pg_load(void){
    pg_small=heap_caps_aligned_alloc(16,48*48*sizeof(uint16_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!pg_small)pg_small=heap_caps_malloc(48*48*sizeof(uint16_t),MALLOC_CAP_8BIT);
    ESP_ERROR_CHECK(pg_small?ESP_OK:ESP_ERR_NO_MEM);
    nvs_handle_t h;
    if(nvs_open("grove",NVS_READONLY,&h)==ESP_OK){
        pg_game_t save;size_t n=sizeof save;
        if(nvs_get_blob(h,"world31",&save,&n)==ESP_OK && n==sizeof save &&
           save.world.pets.selected<3 && save.world.garden.flower<=4 && save.trail.wood<=2){
            grove=save.world.pets;garden=save.world.garden;trail=save.trail;
        }else{
        pg_world_t w;n=sizeof w;
        if(nvs_get_blob(h,"world3",&w,&n)==ESP_OK && n==sizeof w && w.pets.selected<3 &&
           w.garden.flower<=4 && !(w.garden.placed & ~w.garden.owned)){
            grove=w.pets;garden=w.garden;
        }else{
        pg_save_t tmp;n=sizeof tmp;
        if(nvs_get_blob(h,"pets1",&tmp,&n)==ESP_OK && n==sizeof tmp && tmp.selected<3){
            bool valid=true;
            for(int i=0;i<3;i++)if(tmp.pet[i].food>100||tmp.pet[i].joy>100||tmp.pet[i].energy>100||tmp.pet[i].seconds>=1500)valid=false;
            if(valid)grove=tmp;
        }
        }
        }
        nvs_close(h);
    }
    ESP_LOGI("grove","Pocket Grove V3.1: 3 pets ready, selected %u",(unsigned)grove.selected);
}
static void pg_store(void){
    nvs_handle_t h;
    esp_err_t e=nvs_open("grove",NVS_READWRITE,&h);
    if(e==ESP_OK){
        pg_game_t w={{grove,garden},trail};
        e=nvs_set_blob(h,"world31",&w,sizeof w);
        if(e==ESP_OK)e=nvs_commit(h);
        nvs_close(h);
    }
    pg_due=e==ESP_OK?0:uptime_ms()+10000;
    if(e!=ESP_OK)ESP_LOGW("grove","save retry: %s",esp_err_to_name(e));
}
static bool pg_today(void){
    if(s_now.year<2024||s_now.month<1||s_now.day<1)return false;
    return pg_roll((uint32_t)s_now.year*10000+s_now.month*100+s_now.day);
}
static int pg_limit(int x){return x<0?0:x>100?100:x;}
#include "grove_goods.h"
#include "grove_style.inc"
static bool pg_shopping;
static unsigned pg_credit(uint32_t seconds){
    pg_pet_t *p=pg_current();
    uint64_t total=(uint64_t)p->seconds+seconds;
    unsigned n=total/1500;
    p->seconds=total%1500;
    pg_today();trail.tickets+=n;
    if(trail.seconds<1500)trail.seconds+=seconds;
    if(trail.seconds>=1500)trail.tasks|=1;
    p->coins+=10*n;p->sessions+=n;
    p->joy=pg_limit(p->joy+8*(int)n);
    p->food=pg_limit(p->food-6*(int)n);
    p->energy=pg_limit(p->energy-5*(int)n);
    pg_store();return n;
}
static lv_obj_t *pg_image(lv_obj_t *root,int x,int y,int w,int h,uint16_t *mem){
    lv_obj_t *c=lv_canvas_create(root);
    lv_canvas_set_buffer(c,mem,w,h,LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(c,x,y);lv_obj_remove_flag(c,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    return c;
}
static void pg_portrait(int face,bool reading){
    const uint16_t *src=pg_dress(face,pg_current()->gear);
    for(int i=0;i<48*48;i++)pg_small[i]=src[i]?src[i]:0x0944;
    if(reading)for(int i=0;i<144;i++)if(pg_book[i])pg_small[(34+i/12)*48+15+i%12]=pg_book[i];
}
static void pg_buddy(lv_obj_t *root){
    pg_portrait(0,true);
    pg_mini=pg_image(root,312,81,48,48,pg_small);
    lv_obj_set_style_radius(pg_mini,10,0);
}
static uint16_t pg_color(unsigned c){return ((c>>8)&0xf800)|((c>>5)&2016)|((c>>3)&31);}
static void pg_pixel(int x,int y,uint16_t c){
    if((unsigned)x>=320||(unsigned)y>=86)return;
    uint16_t *p=pg_buf+y*1280+x*2;
    p[0]=p[1]=p[640]=p[641]=c;
}
static void pg_rect(int x,int y,int w,int h,unsigned color){
    uint16_t c=pg_color(color);
    for(int j=0;j<h;j++)for(int i=0;i<w;i++)pg_pixel(x+i,y+j,c);
}
static void pg_box(int x,int y,int w,int h,unsigned color){
    pg_rect(x+2,y,w-4,h,color);pg_rect(x,y+2,w,h-4,color);pg_rect(x+1,y+1,w-2,h-2,color);
}
static void pg_sprite(int x,int y,const uint16_t *src,int size,int scale){
    for(int j=0;j<size;j++)for(int i=0;i<size;i++){
        uint16_t c=src[j*size+i];
        if(c)for(int u=0;u<scale;u++)for(int v=0;v<scale;v++)pg_pixel(x+i*scale+u,y+j*scale+v,c);
    }
}
static int pg_sky(void){
    if(pg_override>=0)return pg_override;
    if(s_now.hour>=19||s_now.hour<6)return 2;
    weather_status_t w={0};weather_manager_get_status(&w);
    return w.day_count&&w.days[0].icon_code>=300&&w.days[0].icon_code<400?1:0;
}
static int pg_wave(int a,int peak){int k=a%(peak*2);return k>peak?peak*2-k:k;}
#include "grove_market.inc"
#include "grove_hub.inc"
#include "grove_journey.inc"
static void pg_draw(int64_t now){
    int f=(now/100)%6000;
    const uint16_t *bg=pg_rooms[pg_weather];
    for(int j=0;j<86;j++){
        uint16_t *p=pg_buf+j*1280;
        for(int i=0;i<320;i++){uint16_t c=*bg++;p[2*i]=p[2*i+1]=c;}
        memcpy(p+640,p,1280);
    }
    pg_box(196,3,42,16,0x234535);
    if(pg_weather==1)for(int i=0;i<24;i++)pg_rect(107+i*29%85,8+(i*13+f*4)%35,1,3,0xe0fbff);
    pg_pet_t *p=pg_current();
    pg_box(4,3,57,62,0x1a362c);pg_box(5,4,55,60,0x294738);
    const uint16_t *icons[]={pg_apple,pg_heart,pg_star};
    const int values[]={p->food,p->joy,p->energy};
    const unsigned colors[]={0xffad49,0xff7574,0x96dc96};
    for(int j=0;j<3;j++){
        int y=18+j*11;
        pg_sprite(8,y,icons[j],12,1);pg_rect(23,y+3,32,5,0x162e25);
        pg_rect(23,y+3,32*values[j]/100,5,colors[j]);
    }
    pg_box(6,49,53,15,0x72502c);
    pg_sprite(7,51,pg_coin,12,1);
    pg_box(65,63,37,20,0x543a2a);pg_box(66,64,35,17,0xffcf75);
    pg_box(4,66,57,18,0x173329);pg_box(5,67,55,16,0x345e48);
    const uint16_t *actions[]={pg_apple,pg_ball,pg_soap,pg_moon};
    for(int i=0;i<4;i++){
        int x=241+39*(i%2),y=4+40*(i/2);
        pg_box(x,y,36,38,0x784128);pg_box(x+1,y+1,34,35,0xeec588);
        pg_box(x+1,y+1,34,33,pg_event==i+1?0xffdc92:0xfff4cf);
        pg_sprite(x+6,y+2,actions[i],12,2);
    }
    pg_furniture();
    pg_box(64,47,40,17,0x255749);
    pg_box(196,47,42,17,0x305e4a);
    pg_box(196,65,42,20,0x86462b);
    if(trail.tasks&~trail.paid)pg_box(232,66,5,5,0xffd457);
    bool jump=pg_event==PG_PLAY||pg_event==PG_PAT||pg_event==PG_WIN;
    int x=149+(pg_event==PG_PLAY?pg_wave(f*3,18)-9:pg_wave(f/2,8)-4);
    int y=70+(f%12<6)-(jump?pg_wave(f*3,9):0);
    pg_box(x-17,69,34,5,0xa54b32);
    int face=jump||pg_event==PG_FEED?4:(pg_event==PG_SLEEP||f%37<2?2:0);
    pg_sprite(x-20,y-46,pg_dress(face+(f/4)%2,p->gear),48,1);
    switch(pg_event){
    case PG_FEED:pg_food_art(pg_meal,x-6,y-15+f%3,1);break;
    case PG_PLAY:pg_sprite(x+24,55-pg_wave(f*5,22),pg_ball,12,1);break;
    case PG_WASH:
        for(int i=0;i<16;i++){
            int a=x-23+(i*19)%47,b=68-(i*23+f*2)%43;
            pg_box(a,b,6,6,0xfaffff);pg_rect(a+1,b+1,4,4,0xa1e4ff);
        }break;
    case PG_SLEEP:
        for(int j=0;j<3;j++){
            int a=x+20+j*6,b=42-j*6-f%3;
            pg_rect(a,b,5,1,0xffffff);pg_rect(a,b+4,5,1,0xffffff);
            for(int k=1;k<4;k++)pg_rect(a+4-k,b+k,1,1,0xffffff);
        }break;
    case PG_PAT:case PG_WIN:
        for(int j=0;j<7;j++)pg_sprite(x-38+j*11,67-(f*3+j*21)%48,pg_event==PG_WIN?pg_coin:pg_heart,12,1);
        break;
    default:pg_sprite(x+18,29+pg_wave(f,4),pg_heart,12,1);break;
    }
    lv_obj_invalidate(pg_canvas);
}
static void pg_stats(void){
    pg_pet_t *p=pg_current();char text[64];
    snprintf(text,sizeof text,"%s  Lv.%u >",pg_names[grove.selected],(unsigned)(p->sessions/2+1));
    lv_label_set_text(pg_name,text);
    snprintf(text,sizeof text,"%u",(unsigned)p->coins);
    lv_label_set_text(pg_money,text);
}
static void pg_say(const char *text,int duration){
    lv_label_set_text(pg_note,text);lv_obj_remove_flag(pg_note,LV_OBJ_FLAG_HIDDEN);
    pg_msg_end=uptime_ms()+duration;
}
static void pg_touch(lv_event_t *e){
    int a=(intptr_t)lv_event_get_user_data(e);
    if(a==PG_TRIP){pg_trip(0,NULL);return;}
    if(a==PG_PICK){pg_trip(6,NULL);return;}
    if(a==PG_STUDY){pg_trip(7,NULL);return;}
    if(a==PG_HUB){pg_hub(0,NULL);return;}
    if(a==PG_FEED||a==PG_SHOP){pg_market(0);return;}
    if(a==PG_BACK){if(pg_due)pg_store();show_home();return;}
    pg_pet_t *p=pg_current();
    if(a!=PG_CHANGE&&a!=PG_SKY){pg_today();trail.tasks|=2;}
    pg_event=a;pg_until=uptime_ms()+2100;
    switch(a){
    case PG_CHANGE:
        grove.selected=(grove.selected+1)%3;
        {char msg[64];snprintf(msg,sizeof msg,"%s来啦  还差%u分得金币",pg_names[grove.selected],(unsigned)((1500-pg_current()->seconds+59)/60));pg_say(msg,1800);}
        break;
    case PG_SKY:
        pg_override=pg_override==2?-1:pg_override+1;
        pg_weather=pg_sky();pg_say(((const char *[]){"自动天气","晴天","雨天","夜晚"})[pg_override+1],1100);
        return;
    case PG_PLAY:p->joy=pg_limit(p->joy+16);p->energy=pg_limit(p->energy-8);pg_say("接住啦!",1400);break;
    case PG_WASH:p->joy=pg_limit(p->joy+8);pg_say("洗得香喷喷!",1500);break;
    case PG_SLEEP:p->energy=pg_limit(p->energy+35);pg_until+=1800;pg_say("晚安...",1300);break;
    default:p->joy=pg_limit(p->joy+5);pg_say("喜欢和你在一起!",1400);break;
    }
    pg_due=uptime_ms()+1200;pg_stats();
}
static void pg_zone(lv_obj_t *root,int x,int y,int w,int h,int a){
    lv_obj_t *o=make_shape(root,x,y,w,h,0,LV_OPA_TRANSP,0);
    lv_obj_add_flag(o,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o,pg_touch,LV_EVENT_CLICKED,(void*)(intptr_t)a);
}
static void pg_show(void){
    if(!pg_buf)pg_buf=heap_caps_aligned_alloc(16,640*172*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!pg_buf){ESP_LOGE("grove","no canvas memory");return;}
    s_screen=SCREEN_GROVE;
    lv_obj_t *root=prepare_screen();
    trip_page=-1;pg_today();
    pg_shopping=false;pg_event=PG_IDLE;pg_override=-1;pg_weather=pg_sky();pg_next=0;
    pg_canvas=pg_image(root,0,0,640,172,pg_buf);
    pg_name=make_label(root,"",&course_font,0xfff4c9,8,13,114,24,LV_TEXT_ALIGN_CENTER);
    pg_money=make_label(root,"",FONT_VALUE,0xffdf70,46,101,72,26,LV_TEXT_ALIGN_LEFT);
    make_label(root,"回首页",&course_font,0xfff8e2,8,139,114,24,LV_TEXT_ALIGN_CENTER);
    pg_zone(root,0,0,124,95,PG_PICK);pg_zone(root,0,95,124,36,PG_SHOP);pg_zone(root,0,131,124,41,PG_BACK);
    pg_zone(root,124,0,354,44,PG_SKY);pg_zone(root,124,44,354,128,PG_PAT);
    make_label(root,"商店",&course_font,0x543120,130,134,74,24,LV_TEXT_ALIGN_CENTER);
    pg_caption(root,"学习",128,101,80,0xfff8e2);
    pg_caption(root,"花园",392,101,84,0xfff8e2);
    pg_caption(root,"探险",392,140,84,0xfff8e2);
    pg_caption(root,"天气",392,10,84,0xfff8e2);
    pg_zone(root,392,92,86,38,PG_HUB);
    pg_zone(root,392,130,86,42,PG_TRIP);
    pg_zone(root,126,92,84,36,PG_STUDY);
    pg_zone(root,126,128,84,44,PG_SHOP);
    const char *actions[]={"喂食","玩耍","洗澡","睡觉"};
    for(int i=0;i<4;i++){
        int x=482+i%2*78,y=8+i/2*80;
        make_label(root,actions[i],&course_font,0x623624,x,y+46,72,23,LV_TEXT_ALIGN_CENTER);
        pg_zone(root,x-2,y-3,76,79,PG_FEED+i);
    }
    pg_note=make_label(root,"",&course_font,0x633920,177,6,246,33,LV_TEXT_ALIGN_CENTER);
    lv_obj_set_style_bg_opa(pg_note,LV_OPA_COVER,0);
    lv_obj_set_style_bg_color(pg_note,lv_color_hex(0xfff4cf),0);
    lv_obj_set_style_pad_top(pg_note,6,0);lv_obj_set_style_radius(pg_note,10,0);
    lv_obj_add_flag(pg_note,LV_OBJ_FLAG_HIDDEN);
    pg_stats();pg_draw(uptime_ms());
}
static void pg_open(lv_event_t *e){
    pg_show();
    if(s_screen==SCREEN_GROVE)pg_say("点名字换伙伴 左下回首页",1700);
}
static void pg_reward(unsigned n){
    pg_show();
    if(s_screen!=SCREEN_GROVE){show_home();return;}
    char msg[64];
    if(pg_stage(pg_current()->sessions)>pg_stage(pg_current()->sessions-n))
        snprintf(msg,sizeof msg,"进化为%s形态! +%u金币",pg_stages[pg_stage(pg_current()->sessions)],10*n);
    else snprintf(msg,sizeof msg,"%s +%u币 +%u券",pg_current()->sessions/2>(pg_current()->sessions-n)/2?"升级啦!":"学习完成!",10*n,n);
    pg_event=PG_WIN;pg_until=uptime_ms()+2500;pg_say(msg,2400);
}
static void pg_tick(int64_t now){
    if(s_screen==SCREEN_GROVE && trip_page>=0)pg_trip_tick(now);
    if(pg_due && now>=pg_due)pg_store();
    if(s_screen==SCREEN_TIMER&&pg_mini){
        int frame=s_session.running?(now/400)%2:2;
        if(s_session.running&&now%3500<180)frame=2;
        pg_portrait(frame,s_session.running);lv_obj_invalidate(pg_mini);
    }
    if(s_screen!=SCREEN_GROVE||pg_shopping||now<pg_next)return;
    pg_next=now+95;
    if(now>=pg_until){
        if(pg_event==PG_WIN){show_home();return;}
        pg_event=PG_IDLE;
    }
    if(now>=pg_msg_end)lv_obj_add_flag(pg_note,LV_OBJ_FLAG_HIDDEN);
    if(now/1000!=(now-100)/1000)pg_weather=pg_sky();
    pg_draw(now);
}
