/* Included by study_ui.c to share the display lifecycle. */
static int pane,page_no,chosen,clip_no,previous_mode;
static bool sounds,editing,confirm_remove,exporting;
static const char *notice;
static alarm_config_t draft;
static lv_obj_t *digits;
static int64_t sw_zero,sw_value,deadline,left_ms=300000,setting_ms=300000;
static bool sw_running,cd_running,cd_bell;
static void redraw_tools(void *unused){if(s_screen==SCREEN_ALARM)show_alarm();}
static void tools_action(lv_event_t *event){
 int a=(intptr_t)lv_event_get_user_data(event);
 int64_t now=uptime_ms();
 notice=NULL;
 if(a<5){
  if(voice_state()!=V_IDLE)return;
  voice_share(false);exporting=false;editing=false;confirm_remove=false;
  if(a==4){show_menu();return;}
  pane=a;
 }else if(a>=10&&a<20){
  chosen=a-10;draft=alarm_at(chosen);
  if(!draft.days_mask)draft=(alarm_config_t){7,0,31,true,0,app_settings_volume()};
  sounds=false;editing=true;
 }else if(a>=30&&a<=36)draft.days_mask^=1u<<(a-30);
 else switch(a){
 case 5:page_no^=1;break;
 case 20:draft.hour=(draft.hour+1)%24;break;
 case 21:draft.hour=(draft.hour+23)%24;break;
 case 22:draft.minute=(draft.minute+1)%60;break;
 case 23:draft.minute=(draft.minute+59)%60;break;
 case 24:draft.enabled=!draft.enabled;break;
 case 25:
  if(!draft.days_mask){notice="请选择星期";break;}
  if(alarm_put(chosen,draft)!=ESP_OK)notice="保存失败";
  else editing=false;
  break;
 case 26:confirm_remove=true;break;
 case 27:
  if(alarm_put(chosen,(alarm_config_t){0})!=ESP_OK)notice="删除失败";
  else editing=false;
  confirm_remove=false;break;
 case 28:confirm_remove=false;break;
 case 29:editing=false;confirm_remove=false;break;
 case 60:sounds=true;break;
 case 61:sounds=false;break;
 case 62:draft.volume=draft.volume>10?draft.volume-10:0;break;
 case 63:draft.volume=draft.volume<90?draft.volume+10:100;break;
 case 70:case 71:case 72:case 73:case 74:case 75:case 76:case 77:case 78:
  if(tone_exists(a-70))draft.tone=a-70;else notice="该位置为空";
  break;
 case 37:draft.minute=(draft.minute+5)%60;break;
 case 40:
  if(sw_running)sw_value=now-sw_zero;else sw_zero=now-sw_value;
  sw_running=!sw_running;break;
 case 41:sw_running=false;sw_value=0;break;
 case 42:
  if(cd_running){left_ms=deadline-now;if(left_ms<0)left_ms=0;cd_running=false;}
  else{if(!left_ms)left_ms=setting_ms;deadline=now+left_ms;cd_running=true;}
  break;
 case 43:cd_running=false;left_ms=setting_ms;break;
 case 44:case 45:case 46:case 47:case 48:case 49:
  if(!cd_running){
   const int change[]={-600,-60,-1,1,60,600};
   int64_t v=setting_ms/1000+change[a-44];
   if(v<0)v=0;
   if(v>86399)v=86399;
   setting_ms=left_ms=v*1000;
  }
  break;
 case 50:case 51:case 52:if(voice_state()==V_IDLE)clip_no=a-50;break;
 case 53:case 54:
  if(!voice_begin(a==53?V_REC:V_PLAY,clip_no))notice="无法开始";
  break;
 case 55:voice_stop();break;
 case 56:confirm_remove=true;break;
 case 57:if(!voice_begin(V_DELETE,clip_no))notice="无法删除";confirm_remove=false;break;
 case 58:exporting=!exporting;voice_share(exporting);break;
 }
 lv_async_call(redraw_tools,NULL);
}
static void keycap(lv_obj_t *root,int a,const char *text,int x,int y,int w,int h,uint32_t color){
 lv_obj_t *b=lv_button_create(root);
 lv_obj_set_pos(b,x,y);lv_obj_set_size(b,w,h);
 style_surface(b,color,COLOR_PANEL_DARK,11,1);
 lv_obj_set_style_shadow_width(b,2,0);
 lv_obj_add_event_cb(b,tools_action,LV_EVENT_CLICKED,(void*)(intptr_t)a);
 if(a>=20&&a<=23)lv_obj_add_event_cb(b,tools_action,LV_EVENT_LONG_PRESSED_REPEAT,(void*)(intptr_t)a);
 lv_obj_t *label=make_label(b,text,&course_font,COLOR_TEXT,0,0,w-4,LV_SIZE_CONTENT,LV_TEXT_ALIGN_CENTER);
 lv_obj_center(label);
}
static void info_line(lv_obj_t *root,const char *text,int x,int y,int width){
 make_label(root,text,&course_font,COLOR_TEXT,x,y,width,24,LV_TEXT_ALIGN_CENTER);
}
static void refresh_digits(int64_t now){
 if(!digits||s_screen!=SCREEN_ALARM)return;
 char t[40];
 if(pane==3){
  int v=voice_seconds(clip_no);
  snprintf(t,sizeof t,"%02d:%02d",v/60,v%60);
 }else{
  int64_t ms=pane==1?(sw_running?now-sw_zero:sw_value):(cd_running?deadline-now:left_ms);
  if(ms<0)ms=0;
  unsigned seconds=(ms+(pane==2?999:0))/1000;
  snprintf(t,sizeof t,"%02u:%02u:%02u",seconds/3600,seconds/60%60,seconds%60);
  if(pane==1)snprintf(t+strlen(t),8,".%02u",(unsigned)(ms%1000)/10);
 }
 lv_label_set_text(digits,t);
}
static void show_alarm(void){
 s_screen=SCREEN_ALARM;
 lv_obj_t *root=prepare_screen();
 digits=NULL;
 char t[96];
 if(confirm_remove){
  snprintf(t,sizeof t,"确定删除%s %02d 吗?",pane==3?"录音":"闹钟",(pane==3?clip_no:chosen)+1);
  info_line(root,t,0,28,640);
  keycap(root,28,"取消",108,82,190,60,COLOR_PANEL);
  keycap(root,pane==3?57:27,"确认删除",336,82,190,60,COLOR_DANGER_2);
  return;
 }
 if(editing&&sounds){
  const char *labels[]={"原铃声","录音 1","录音 2","录音 3","上传 1","上传 2","上传 3","清脆铃","机械铃"};
  const int ids[]={0,7,8,1,2,3,4,5,6};
  for(int j=0;j<9;j++){
   int i=ids[j];
   bool used=tone_exists(i);
   snprintf(t,sizeof t,"%s%s",labels[i],used?"":" 空");
   keycap(root,70+i,t,6+(j%3)*128,5+(j/3)*55,122,50,!used?COLOR_PANEL:i==draft.tone?COLOR_BREAK_2:COLOR_ENGLISH_2);
  }
  snprintf(t,sizeof t,"闹钟 %02d   音量 %u%%",chosen+1,draft.volume);
  info_line(root,t,391,4,243);
  info_line(root,notice?notice:!draft.volume?"静音提醒":!tone_exists(draft.tone)?"空位将使用原铃声":labels[draft.tone],391,31,243);
  keycap(root,62,"- 10",396,60,114,48,COLOR_PANEL);
  keycap(root,63,"+ 10",518,60,114,48,COLOR_PANEL);
  keycap(root,61,"完成",396,116,236,49,COLOR_CHINESE);
  return;
 }
 if(editing){
  keycap(root,60,"铃声",6,4,72,46,COLOR_WIFI_2);
  keycap(root,29,"取消",6,56,72,47,COLOR_PANEL);
  keycap(root,20,"+",86,4,70,40,COLOR_ENGLISH);
  keycap(root,21,"-",86,66,70,40,COLOR_ENGLISH);
  keycap(root,22,"+",308,4,70,40,COLOR_ENGLISH);
  keycap(root,23,"-",308,66,70,40,COLOR_ENGLISH);
  snprintf(t,sizeof t,"%02u:%02u",draft.hour,draft.minute);
  make_label(root,t,FONT_TIMER,COLOR_TEXT,154,26,156,59,LV_TEXT_ALIGN_CENTER);
  keycap(root,37,"+5 分",388,4,108,46,COLOR_PANEL);
  keycap(root,24,draft.enabled?"已开启":"已关闭",388,57,108,49,draft.enabled?COLOR_BREAK_2:COLOR_PANEL);
  keycap(root,25,notice?notice:"保存",504,4,129,46,COLOR_CHINESE);
  keycap(root,26,"删除",504,57,129,49,COLOR_DANGER_2);
  const char *names[]={"周一","周二","周三","周四","周五","周六","周日"};
  for(int i=0;i<7;i++)keycap(root,30+i,names[i],6+i*90,116,84,49,(draft.days_mask&(1<<i))?COLOR_BREAK_2:COLOR_PANEL);
  return;
 }
 previous_mode=voice_state();
 if(pane==3 && exporting){
  wifi_manager_status_t st;wifi_manager_get_status(&st);
  info_line(root,"网页传输已开启   在同一网络打开下方地址",0,12,640);
  snprintf(t,sizeof t,"http://%s    PIN  %s",st.ip,EDIT_PIN);
  make_label(root,st.ip[0]?t:"Wi-Fi OFF",FONT_VALUE,COLOR_TEXT,0,50,640,32,LV_TEXT_ALIGN_CENTER);
  keycap(root,58,"关闭传输",210,103,220,56,COLOR_WIFI_2);return;
 }
 if(pane==3&&previous_mode!=V_IDLE){
  const char *states[]={"","正在录音   最长 10 分钟","正在播放","正在删除","正在传输"};
  info_line(root,states[previous_mode],8,20,355);
  if(previous_mode==V_REC||previous_mode==V_PLAY){
   digits=make_label(root,"",FONT_TIMER,COLOR_TEXT,8,68,355,68,LV_TEXT_ALIGN_CENTER);
   keycap(root,55,previous_mode==V_REC?"停止并保存":"停止播放",390,40,211,90,COLOR_DANGER_2);
  }
  refresh_digits(uptime_ms());return;
 }
 const char *tabs[]={"闹钟","秒表","倒计时","录音","返回"};
 for(int i=0;i<5;i++)keycap(root,i,tabs[i],6+126*i,5,121,43,i==pane?COLOR_CHINESE:COLOR_PANEL);
 if(pane==0){
  for(int i=0;i<5;i++){
   int j=5*page_no+i;
   alarm_config_t c=alarm_at(j);
   if(c.days_mask)snprintf(t,sizeof t,"%02d   %s\n\n%02u:%02u",j+1,c.enabled?"开启":"关闭",c.hour,c.minute);
   else snprintf(t,sizeof t,"%02d\n\n+ 添加",j+1);
   keycap(root,10+j,t,6+i*108,58,102,106,c.enabled?COLOR_BREAK_2:COLOR_PANEL);
  }
  keycap(root,5,page_no?"上页\n1-5":"下页\n6-10",548,58,86,106,COLOR_ENGLISH);
 }else if(pane==1||pane==2){
  bool running=pane==1?sw_running:cd_running;
  digits=make_label(root,"",FONT_TIMER,COLOR_TEXT,4,pane==1?80:51,362,62,LV_TEXT_ALIGN_CENTER);
  if(pane==1||running||setting_ms)
   keycap(root,pane==1?40:42,running?"暂停":"开始",372,pane==1?72:55,126,54,COLOR_BREAK_2);
  keycap(root,pane==1?41:43,"复位",506,pane==1?72:55,126,54,COLOR_ENGLISH);
  if(pane==2&&!running){
   const char *adjust[]={"-10 分","-1 分","-1 秒","+1 秒","+1 分","+10 分"};
   for(int i=0;i<6;i++)keycap(root,44+i,adjust[i],6+105*i,119,99,46,COLOR_PANEL);
  }
  refresh_digits(uptime_ms());
 }else{
  for(int i=0;i<3;i++){
   int n=voice_seconds(i);
   snprintf(t,sizeof t,"%d   %02d:%02d",i+1,n/60,n%60);
   keycap(root,50+i,t,6+i*139,56,132,46,clip_no==i?COLOR_ENGLISH:COLOR_PANEL);
  }
  keycap(root,58,"网页传输",427,56,205,46,COLOR_WIFI_2);
  bool filled=voice_seconds(clip_no)>0;
  if(filled)voice_stamp(clip_no,t,sizeof t);
  else strcpy(t,voice_ready()?"空白录音   最长 10 分钟":"麦克风不可用");
  info_line(root,notice?notice:voice_failed()?"操作失败":t,5,127,276);
  if(filled||voice_ready())keycap(root,filled?54:53,filled?"播放":"开始录音",287,111,filled?173:345,54,filled?COLOR_BREAK_2:COLOR_DANGER_2);
  if(filled)keycap(root,56,"删除",469,111,163,54,COLOR_PANEL);
 }
}
static void tools_tick(int64_t now){
 if(cd_running&&now>=deadline){
  cd_running=false;left_ms=0;
  if(s_screen!=SCREEN_ALARM_RING){cd_bell=true;trigger_alarm((alarm_config_t){.volume=app_settings_volume()});cd_bell=false;}
 }
 if(s_screen!=SCREEN_ALARM)return;
 if(pane==3&&!exporting&&voice_state()!=previous_mode)show_alarm();
 else refresh_digits(now);
}
