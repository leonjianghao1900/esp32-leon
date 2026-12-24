static const unsigned pg_petal[]={0xfa7057,0xffbf24,0x539ee8,0xb67bef};
static void pg_sprout(int x,int y,int i,int stage){
    pg_box(x-7,y-2,15,5,0x9b5433);
    if(!stage){pg_rect(x-2,y-4,4,3,0xffce61);return;}
    pg_rect(x-1,y-13,3,12,0x30683c);
    pg_box(x-7,y-9,7,5,0x60bb62);pg_box(x+1,y-12,7,5,0x399951);
    if(stage==2){
        for(int j=-1;j<=1;j+=2){
            pg_box(x-3,y-19+j*4,7,7,pg_petal[i]);
            pg_box(x-3+j*4,y-19,7,7,pg_petal[i]);
        }
        pg_box(x-2,y-18,5,5,0xfff2aa);
    }
}
static void pg_prop(int i,int x,int y){
    if(i==0){
        pg_box(x-23,y-5,46,11,0x154e70);pg_box(x-21,y-4,42,9,0x52c9cf);
        for(int j=-16;j<18;j+=8)pg_rect(x+j,y-1,4,3,0xffeecc);
    }else if(i==1){
        pg_rect(x,y-12,1,9,0x68411a);pg_sprite(x-6,y-5,pg_star,12,1);
    }else if(i==2){
        for(int j=-1;j<=1;j+=2){
            pg_box(x+j*9-5,y-10,11,21,0xdb5380);
            pg_rect(x+j*9-3,y-9,3,18,0xffa3ba);pg_rect(x+j*9-5,y+2,11,3,0xffda62);
        }
    }else{
        pg_box(x-16,y-3,33,12,0x743f35);pg_box(x-15,y-5,31,10,0xfffaf1);
        pg_box(x-14,y-8,11,6,0xb4e5f1);pg_box(x-3,y-5,19,10,0x9489de);
        pg_rect(x+5,y-3,3,6,0xffed8a);pg_rect(x+3,y-1,7,2,0xffed8a);
    }
}
static void pg_furniture(void){
    int b=garden.placed;
    if(b&1)for(int j=-1;j<=1;j++)pg_prop(0,150+j*37,73);
    if(b&2)for(int j=0;j<3;j++)pg_prop(1,119+j*30,14);
    if(b&4)for(int j=0;j<2;j++)for(int k=0;k<2;k++){
        int x=96+j*99,y=6+k*20;
        pg_box(x-6,y,13,22,0xd64a76);pg_rect(x-4,y+1,4,20,0xff9cb9);pg_rect(x-6,y+17,13,3,0xffcf67);
    }
    if(b&8)pg_prop(3,218,51);
    if(garden.flower)pg_sprout(78,24,garden.flower-1,2);
    pg_box(198,63,39,20,0x18372f);pg_box(199,64,37,17,0x347658);
}
static int pg_tab,pg_confirm=-1;
static void pg_hub(int tab,const char *note);
static void pg_tap_card(lv_event_t *e){
    int id=(intptr_t)lv_event_get_user_data(e);
    if(id>=4){
        pg_confirm=-1;
        if(id==8)pg_show();else pg_hub(id-4,NULL);
        return;
    }
    pg_world_t old={grove,garden};
    const char *msg=pg_apply(pg_tab,id,pg_confirm==id);
    pg_confirm=-1;
    if(msg){
        if(pg_tab==PG_DECOR&&!(garden.owned&(1<<id))&&pg_current()->coins>=pg_price[id])pg_confirm=id;
    }else{
        pg_store();
        if(pg_due){grove=old.pets;garden=old.garden;msg="保存失败 已撤销";}
        else if(pg_tab==PG_BADGE)msg="领取成功 +10 金币";
    }
    pg_hub(pg_tab,msg);
}
static void pg_tile(lv_obj_t *root,int x,int y,int w,int h,int id){
    lv_obj_t *o=make_shape(root,x,y,w,h,0,LV_OPA_TRANSP,0);
    lv_obj_add_flag(o,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o,pg_tap_card,LV_EVENT_CLICKED,(void*)(intptr_t)id);
}
static void pg_caption(lv_obj_t *root,const char *s,int x,int y,int w,unsigned color){
    make_label(root,s,&course_font,color,x,y,w,23,LV_TEXT_ALIGN_CENTER);
}
static void pg_hub(int tab,const char *note){
    pg_shopping=true;pg_tab=tab;
    lv_obj_t *root=prepare_screen();
    pg_canvas=pg_image(root,0,0,640,172,pg_buf);
    pg_rect(0,0,320,86,0x19392f);
    const char *labels[]={"花园","装修","图鉴","成就","回小屋"};
    char line[96];
    for(int i=0;i<5;i++){
        pg_box(2+64*i,2,60,18,i==tab?0xffcb70:0x35614e);
        pg_caption(root,labels[i],4+128*i,11,120,i==tab?0x56301e:0xfff3d7);
        pg_tile(root,128*i,0,128,42,4+i);
    }
    const char *subjects[]={"语文","数学","英语","拉琴"};
    const char *goals[]={"任一科25分","拉琴60分","四科开花","集齐家具"};
    for(int i=0;i<4;i++){
        int x=2+i*80,c=x+38,bit=1<<i,k=pg_growth(i);
        bool used=tab==PG_DECOR?(garden.placed&bit):tab==PG_ALBUM?garden.flower==i+1:tab==PG_BADGE?(garden.claimed&bit):false;
        pg_box(x,22,76,47,used?0xc7ebac:pg_confirm==i?0xffce70:0xffedca);
        const char *title=subjects[i];
        if(tab==PG_GARDEN){
            pg_sprout(c,55,i,k);
            if(k==2)snprintf(line,sizeof line,"开花 · %u分",(unsigned)(garden.time[i]/60));
            else snprintf(line,sizeof line,"%s · 还差%u分",k?"发芽":"种子",(unsigned)(((k+1)*1500-garden.time[i]+59)/60));
        }else if(tab==PG_DECOR){
            title=pg_decor[i];pg_prop(i,c,46);
            if(garden.owned&bit)snprintf(line,sizeof line,"%s",used?"已摆放 · 收起":"摆进小屋");
            else snprintf(line,sizeof line,"%s%u 金币",pg_confirm==i?"确认 ":"",pg_price[i]);
        }else if(tab==PG_ALBUM){
            title=pg_flowers[i];
            if(k==2){pg_box(c-23,33,46,24,0x9cdde2);pg_rect(c-22,50,44,6,0x7bc773);pg_sprout(c,54,i,2);pg_sprite(c+9,34,pg_star,12,1);}
            else pg_sprite(c-6,39,pg_book,12,1);
            snprintf(line,sizeof line,"%s · %s",subjects[i],k<2?"未开花":used?"收起":"摆放");
        }else{
            title=pg_titles[i];bool ok=pg_earned(i);
            pg_sprite(c-12,33,ok?pg_star:pg_moon,12,2);
            snprintf(line,sizeof line,"%s",used?"已领取":ok?"领取 10 金币":goals[i]);
        }
        pg_caption(root,title,x*2,46,152,0x4d3023);
        pg_caption(root,line,x*2,115,152,0x31573e);
        pg_tile(root,x*2,43,152,95,i);
    }
    const char *tips[]={"累计25分发芽 50分开花","购买后全家共享","开花解锁明信片","每项可领一次"};
    snprintf(line,sizeof line,"%s · %u 金币    %s    图鉴 %u/4",pg_names[grove.selected],(unsigned)pg_current()->coins,note?note:tips[tab],pg_blooms());
    pg_caption(root,line,0,145,640,0xffe69d);
    lv_obj_invalidate(pg_canvas);
}
