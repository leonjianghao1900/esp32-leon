/* Pages: routes, daily, stamps, fork, chest, result, pets, subjects. */
static int trip_page=-1,trip_route,trip_stamp;
static int64_t trip_start;
static pg_loot_t trip_reward;
static const char *trip_places[]={"松针林","月牙湖","星光岭"};
static const char *trip_paths[]={"爬上老松树","钻进树洞","划向小岛","沿岸找找","登上山顶","走进山洞"};
static const char *trip_names[]={"金松果","小蘑菇","月亮贝","荷叶蛙","流星石","紫水晶"};
static void start_subject_event(lv_event_t *event);
static void pg_trip(int page,const char *msg);

static void trip_scene(int i,int x,int y,int w,int h){
    static const unsigned palette[][5]={
        {0xffdda1,0xeba267,0x9ebd6d,0x367563,0x194f45},
        {0xa1e3ed,0xffe2a3,0x69babc,0x277789,0x174964},
        {0x393466,0xbb7caa,0x8466a8,0x523f89,0x2e2856}};
    const unsigned *c=palette[i];
    int s=h>30?3:1;
    pg_rect(x,y,w,h,c[0]);pg_rect(x,y+h/3,w,h*2/3,c[1]);
    pg_box(x+w*2/3,y+5*s,8*s,8*s,0xfff1ba);
    if(i==2)pg_box(x+w*2/3-2*s,y+4*s,8*s,8*s,c[0]);
    for(int j=0;j<17;j++)pg_rect(x+2+j*47%(w-6),y+1+j*7%(h/3),s,1,0xfff8bc);
    for(int j=0;j<w;j++){
        int t=h/2+pg_wave(j,5*s)-3*s;
        pg_rect(x+j,y+t,1,h-t,c[2]);
    }
    pg_rect(x,y+h*2/3,w,h-h*2/3,i==1?0x50bdd5:c[3]);
    for(int j=0;j<19;j++){
        int px=x+5*s+j*(w-10*s)/18,py=y+h*2/3;
        int n=(j<2||j>=17)?5*s:2*s;
        for(int a=0;a<3;a++)for(int b=0;b<n;b++)
            pg_rect(px-b,py-3*n+a*n+b,2*b+1,1,j%2?c[3]:c[4]);
    }
    pg_rect(x,y+h*3/4,w,3*s,i==1?0xaf663d:i==2?0xb6a1f7:0xffdf8c);
    for(int j=0;j<w-3*s;j+=6*s)pg_rect(x+j,y+h*3/4+s,3*s,1,0xffe4a4);
}
static void trip_box(int x,int y,int s,bool open){
    unsigned trim=!open||trip_reward.tier==0?0xffbb51:trip_reward.tier==1?0xddf7ff:0xffed46;
    pg_box(x-8*s,y-9*s,16*s,10*s,0x512d31);
    pg_rect(x-7*s,y-8*s,14*s,7*s,0xb65426);
    for(int j=-1;j<=1;j+=2)pg_rect(x+(j*5-1)*s,y-8*s,2*s,7*s,trim);
    int lid=y-(open?15:11)*s;
    pg_box(x-8*s,lid,16*s,6*s,0x482930);
    pg_rect(x-7*s,lid+s,14*s,3*s,0xea843b);
    pg_rect(x-7*s,lid+4*s,14*s,s,trim);
    pg_rect(x-2*s,y-6*s,4*s,3*s,trim);
}
static void trip_frame(int64_t now){
    int f=(now-trip_start)/90;
    trip_scene(trip_route,0,0,320,86);
    int x=(trip_page==3?116:142)-(f<10?30-3*f:0);
    pg_sprite(x-21,19-pg_wave(f,3),pg_dress((trip_page==5?4:0)+(f/3)%2,pg_current()->gear),48,1);
    if(trip_page==3){
        pg_rect(194,30,5,37,0x693523);
        for(int j=0;j<2;j++){
            int a=171+6*j,b=31+13*j;
            pg_box(a,b,44,12,0x763827);pg_box(a+2,b+2,40,8,0xffcd72);
            pg_rect(a+7,b+5,29,2,0x613523);
            for(int k=0;k<5;k++)for(int m=-1;m<=1;m+=2)
                pg_rect(a+(j?36-k:5+k),b+5+m*k,2,2,0x613523);
        }
    }else{
        trip_box(199,63,2,trip_page==5);
        if(trip_page==5)for(int j=0;j<5;j++)
            pg_sprite(172+j*12,38-(f+j*7)%24,j%2?pg_coin:pg_star,12,1);
    }
    pg_next=now+100;lv_obj_invalidate(pg_canvas);
}
static void trip_touch(lv_event_t *e){
    int id=(intptr_t)lv_event_get_user_data(e);
    if(id==9){pg_show();return;}
    if(id<3){pg_trip(id,NULL);return;}
    if(id>=30){grove.selected=id-30;pg_store();pg_show();return;}
    if(id>=20){
        if(!trail.tickets){pg_trip(0,"先学习25分钟获得探险券");return;}
        trip_route=id-20;pg_trip(3,NULL);return;
    }
    if(id>=16){trip_stamp=trip_route*2+id-16;pg_trip(4,NULL);return;}
    pg_today();
    pg_trail_t old=trail;uint32_t coins=pg_current()->coins;
    if(id==15){
        if(trip_page!=4||!pg_loot(trip_stamp,(uint64_t)esp_random()*100>>32,&trip_reward))return;
    }else if(!pg_claim(id-10)){
        pg_trip(1,NULL);return;
    }
    pg_store();
    if(pg_due){
        trail=old;pg_current()->coins=coins;
        pg_trip(id==15?4:1,"保存失败 请重试");return;
    }
    pg_trip(id==15?5:1,id==15?NULL:"奖励已领取");
}
static void trip_button(lv_obj_t *root,int x,int y,int w,int h,int id){
    lv_obj_t *b=make_shape(root,x,y,w,h,0,LV_OPA_TRANSP,0);
    lv_obj_add_flag(b,LV_OBJ_FLAG_CLICKABLE);
    if(id>=40)lv_obj_add_event_cb(b,start_subject_event,LV_EVENT_CLICKED,(void*)(intptr_t)(id-40));
    else lv_obj_add_event_cb(b,trip_touch,LV_EVENT_CLICKED,(void*)(intptr_t)id);
}
static void trip_bar(lv_obj_t *root,const char *s,int x,int y,int w,int id,bool selected){
    pg_box(x/2+1,y/2,w/2-2,18,selected?0xffcb70:0x35614e);
    pg_caption(root,s,x,y+8,w,selected?0x51301d:0xfff6d9);
    trip_button(root,x,y,w,38,id);
}
static void pg_trip(int page,const char *msg){
    pg_today();pg_shopping=true;trip_page=page;trip_start=uptime_ms();
    lv_obj_t *root=prepare_screen();
    pg_canvas=pg_image(root,0,0,640,172,pg_buf);
    char line[128]={0};
    if(page>=3&&page<=5){
        trip_frame(trip_start);
        if(page==3){
            const char *story[]={"松鼠的脚印在这里分成两串","水面泛起涟漪 岸边传来扑通声","一颗流星照亮两条小路"};
            snprintf(line,sizeof line,"%s · %s",trip_places[trip_route],story[trip_route]);
            for(int i=0;i<2;i++){
                int k=2*trip_route+i;char s[64];
                snprintf(s,sizeof s,"%s · 寻找%s",trip_paths[k],trip_names[k]);
                trip_bar(root,s,60+i*264,134,256,16+i,true);
            }
        }else if(page==4){
            snprintf(line,sizeof line,"发现%s · 木箱65%% 银箱25%% 金箱10%%",trip_names[trip_stamp]);
            if(trail.wood==2)snprintf(line,sizeof line,"发现%s · 本次至少银箱",trip_names[trip_stamp]);
            trip_bar(root,"打开宝箱 · 使用1张券",140,134,360,15,true);
        }else{
            const char *kind[]={"木箱","银箱","金箱"};
            snprintf(line,sizeof line,"%s · %s · %s  共 +%u 金币",kind[trip_reward.tier],trip_names[trip_stamp],trip_reward.duplicate?"重复补3币":"新纪念章",trip_reward.coins);
            trip_bar(root,"返回地图",64,134,252,0,true);
            trip_bar(root,"查看手册",324,134,252,2,true);
        }
        lv_obj_t *title=make_label(root,msg?msg:line,&course_font,0xfff8db,78,3,484,27,LV_TEXT_ALIGN_CENTER);
        lv_obj_set_style_bg_color(title,lv_color_hex(0x17372e),0);
        lv_obj_set_style_bg_opa(title,LV_OPA_COVER,0);
        lv_obj_set_style_pad_top(title,3,0);
        return;
    }
    pg_rect(0,0,320,86,0x19392f);
    if(page<3){
        const char *tabs[]={"森林探险","每日任务","旅行手册","回小屋"};
        for(int i=0;i<4;i++)trip_bar(root,tabs[i],160*i,4,160,i==3?9:i,page==i);
    }else{
        pg_caption(root,page==6?"点击选择伙伴":"选择科目开始计时",0,12,480,0xffedbf);
        trip_bar(root,"回小屋",480,4,160,9,false);
    }
    if(page==2){
        unsigned count=0;
        for(int i=0;i<6;i++){
            int x=4+i%3*212,y=44+i/3*50;
            bool got=trail.stamps&(1<<i);count+=got;
            pg_box(x/2,y/2,104,23,got?0xffe6a3:0xbccfc5);
            pg_caption(root,trip_names[i],x,y+2,208,0x4d3023);
            snprintf(line,sizeof line,"%s · %s",trip_places[i/2],trip_paths[i]);
            pg_caption(root,line,x,y+23,208,0x244938);
        }
        snprintf(line,sizeof line,"已收集 %u/6 · 重复纪念章换3金币",count);
    }else{
        int n=page==7?4:3;
        for(int i=0;i<n;i++){
            int w=n==4?158:212,x=4+i*w,c=x/2+w/4;
            pg_box(x/2,22,w/2-2,48,0xffedca);
            if(page==0){
                trip_scene(i,x/2+1,23,w/2-4,25);trip_box(c,46,1,false);
                pg_caption(root,trip_places[i],x,96,w-4,0x493023);
                snprintf(line,sizeof line,"%s / %s",trip_names[2*i],trip_names[2*i+1]);
                trip_button(root,x,44,w-4,96,20+i);
            }else if(page==1){
                const char *task[]={"学习累计25分钟","照顾一次伙伴","打开一个宝箱"};
                const char *award[]={"1张券","5金币","8金币"};
                int bit=1<<i;
                pg_sprite(c-6,24,(trail.tasks&bit)?pg_star:pg_coin,12,1);
                pg_caption(root,task[i],x,78,w-4,0x493023);
                if(trail.paid&bit)snprintf(line,sizeof line,"已领取");
                else snprintf(line,sizeof line,"%s · %s",trail.tasks&bit?"领取":"奖励",award[i]);
                trip_button(root,x,44,w-4,96,10+i);
            }else if(page==6){
                for(int j=0;j<48;j++)for(int k=0;k<48;k++){
                    uint16_t v=pg_frames[i][0][j*48+k];
                    if(v)pg_pixel(c-17+k*3/4,22+j*3/4,v);
                }
                snprintf(line,sizeof line,"%s%s",pg_names[i],grove.selected==(unsigned)i?" · 当前":"");
                trip_button(root,x,44,w-4,96,30+i);
            }else{
                const char *subjects[]={"语文","数学","英语","拉琴"};
                pg_sprout(c,48,i,pg_growth(i));
                pg_caption(root,subjects[i],x,95,w-4,0x493023);
                snprintf(line,sizeof line,"%u 分钟",(unsigned)app_settings_focus_minutes(i));
                trip_button(root,x,44,w-4,96,40+i);
            }
            pg_caption(root,line,x,116,w-4,0x26543f);
        }
        if(page==0)snprintf(line,sizeof line,"探险券 %u · %s",(unsigned)trail.tickets,trail.tickets?"选择路线 每次1张券":"学习25分钟赚1张券");
        else if(page==1)snprintf(line,sizeof line,"%u月%u日 · 点击领取 · %s %u金币",s_now.month,s_now.day,pg_names[grove.selected],(unsigned)pg_current()->coins);
        else snprintf(line,sizeof line,"%s",page==6?"花园和探险券共享":"学习和拉琴都可获得探险券");
    }
    pg_caption(root,msg?msg:line,0,146,640,0xffedba);
    lv_obj_invalidate(pg_canvas);
}
static void pg_trip_tick(int64_t now){
    if(pg_today()&&trip_page==1)pg_trip(1,NULL);
    if(trip_page>=3&&trip_page<=5&&now>=pg_next)trip_frame(now);
}
