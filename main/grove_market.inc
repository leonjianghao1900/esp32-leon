static void pg_food_art(int id,int x,int y,int scale){
    if(id==0){pg_sprite(x,y,pg_apple,12,scale);return;}
    static const char *const art[2][12]={
        {".......g..G.",".......G.gG.",".....kkGGGgg","....koookG..","...koyyyok..","..kooooook..","..koyyoook..",".kooooook...",".koyoook....",".koookk.....","kookk.......","kk.........."},
        {".....gg.....","....krrk....","....krrk....","..kkkwwkkk..",".kwwwwwwwwk.","kwwppwwppwwk","kppppppppppk","kyyyyyyyyyyk","krrrrrrrrrrk","kyyyyyyyyyyk","kooooooooook",".kkkkkkkkkk."}
    };
    const char *keys="kogrGwy p";
    const unsigned colors[]={0x612c28,0xff872b,0x8ad549,0xe94355,0x378553,0xfffbe1,0xffcf70,0,0xfb9b9b};
    for(int j=0;j<12;j++)for(int i=0;i<12;i++){
        const char *v=strchr(keys,art[id-1][j][i]);
        if(v)pg_rect(x+i*scale,y+j*scale,scale,scale,colors[v-keys]);
    }
}
static void pg_show(void);
static void pg_market(int tab);
static void pg_say(const char *text,int duration);
static int pg_shop_tab,pg_pending=-1,pg_meal;
static lv_obj_t *pg_shop_text,*pg_shop_cost[3];
static void pg_shop_refresh(const char *hint){
    pg_pet_t *p=pg_current();char s[96];
    unsigned k=pg_stage(p->sessions);
    if(hint)snprintf(s,sizeof s,"%s",hint);
    else if(k<3)snprintf(s,sizeof s,"%s · %s期    还差%u分钟进化",pg_names[grove.selected],pg_stages[k],
      (unsigned)(((pg_steps[k+1]-p->sessions)*1500-p->seconds+59)/60));
    else snprintf(s,sizeof s,"%s · 星耀形态",pg_names[grove.selected]);
    lv_label_set_text(pg_shop_text,s);
    snprintf(s,sizeof s,"%u",(unsigned)p->coins);lv_label_set_text(pg_money,s);
    for(int i=0;i<3;i++){
        int id=pg_shop_tab*3+i;
        if(pg_pending==id)snprintf(s,sizeof s,"确认 -%u",pg_goods[id].price);
        else if(pg_owned(p,id))snprintf(s,sizeof s,"%s",pg_on(p,id)?"已穿戴 · 摘下":"穿戴");
        else snprintf(s,sizeof s,"%u 金币",pg_goods[id].price);
        lv_label_set_text(pg_shop_cost[i],s);
        lv_obj_set_style_text_color(pg_shop_cost[i],lv_color_hex(pg_pending==id?0xffd671:0xfff8df),0);
    }
}
static void pg_buy(lv_event_t *e){
    int id=(intptr_t)lv_event_get_user_data(e);
    if(id==6){pg_show();return;}
    if(id==7||id==8){pg_market(id-7);return;}
    if(id<0||id>=6)return;
    pg_pet_t *p=pg_current(),candidate=*p;
    int result=pg_trade(&candidate,id);
    if(result!=PG_DONE){
        pg_pending=-1;
        pg_shop_refresh(result==PG_FULL?"这项状态已满 金币已保留":"金币不足 学习25分钟可得10金币");
        return;
    }
    if(!pg_owned(p,id)&&pg_pending!=id){
        pg_pending=id;pg_shop_refresh(id<3?"再点一次购买并喂食":"再点一次购买并穿戴");return;
    }
    pg_pet_t old=*p;
    pg_today();uint8_t tasks=trail.tasks;
    if(id<3)trail.tasks|=2;
    *p=candidate;
    pg_store();
    if(pg_due){
        *p=old;trail.tasks=tasks;pg_pending=-1;pg_shop_refresh("保存失败 本次未扣款");return;
    }
    char s[64];
    if(id<3){
        pg_show();pg_event=PG_FEED;pg_meal=id;pg_until=uptime_ms()+2100;
        snprintf(s,sizeof s,"%s  %s",pg_goods[id].name,pg_goods[id].effect);
        pg_say(s,1750);
    }else{
        pg_market(1);
        snprintf(s,sizeof s,"%s%s",pg_on(p,id)?"已穿戴":"已摘下",pg_goods[id].name);
        pg_shop_refresh(s);
    }
}
static void pg_hit(lv_obj_t *root,int x,int y,int w,int h,int id){
    lv_obj_t *o=make_shape(root,x,y,w,h,0,LV_OPA_TRANSP,0);
    lv_obj_add_flag(o,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o,pg_buy,LV_EVENT_CLICKED,(void*)(intptr_t)id);
}
static void pg_market(int tab){
    pg_shopping=true;pg_pending=-1;pg_shop_tab=tab;
    lv_obj_t *root=prepare_screen();
    pg_canvas=pg_image(root,0,0,640,172,pg_buf);
    pg_rect(0,0,320,86,0x18372f);
    const char *tabs[]={"食物店","装扮店","回小屋"};
    for(int i=0;i<3;i++){
        pg_box(3,3+27*i,59,25,i==tab?0xffca6a:0x35604d);
        make_label(root,tabs[i],&course_font,i==tab?0x503323:0xfff6da,6,20+54*i,118,25,LV_TEXT_ALIGN_CENTER);
        pg_hit(root,4,5+i*54,120,51,i==2?6:7+i);
    }
    pg_sprite(67,4,pg_coin,12,1);
    pg_money=make_label(root,"",FONT_VALUE,0xffd16a,162,6,85,26,LV_TEXT_ALIGN_LEFT);
    pg_shop_text=make_label(root,"",&course_font,0xfff2ca,249,9,382,23,LV_TEXT_ALIGN_RIGHT);
    pg_pet_t *p=pg_current();
    for(int i=0;i<3;i++){
        int id=3*tab+i,x=66+i*84;
        pg_box(x,19,81,64,0xba763c);pg_box(x,19,81,62,0xffedc4);
        pg_box(x+2,63,77,17,pg_on(p,id)?0x247560:0x643e2b);
        if(tab)pg_sprite(x-1,17,pg_dress(0,1<<id),48,1);
        else pg_food_art(id,x+4,23,3);
        make_label(root,pg_goods[id].name,&course_font,0x522c21,x*2+86,58,73,24,LV_TEXT_ALIGN_CENTER);
        make_label(root,pg_goods[id].effect,&course_font,0x904d32,x*2+82,89,80,25,LV_TEXT_ALIGN_CENTER);
        pg_shop_cost[i]=make_label(root,"",&course_font,0xfff8df,x*2+2,133,158,24,LV_TEXT_ALIGN_CENTER);
        pg_hit(root,x*2,38,162,128,id);
    }
    pg_shop_refresh(NULL);
    lv_obj_invalidate(pg_canvas);
}
