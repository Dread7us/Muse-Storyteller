/* Offline workspace: LVGL widgets on the display task, inference on Module. */
static muse_local_view_t *s_local_view;
static lv_obj_t *s_local_heading,*s_local_text,*s_local_status,*s_local_tools_note,*s_local_type,*s_local_new,*s_local_read,*s_local_pause,*s_local_stop,*s_local_older,*s_local_newer,*s_local_auto_switch,*s_local_notes,*s_local_earlier,*s_local_scene;
static bool s_local_wait_record,s_local_cancel_record,s_local_auto=true,s_local_auto_pending;
static unsigned s_local_rendered_page;
static uint32_t s_local_wait_version;
static char s_local_spoken[25],s_local_art_key[25];
static bool s_local_wants_story;
static int64_t s_local_poll;
static void tick_local(void);
static void local_cancel(void){s_local_auto_pending=false;if(muse_memory_local_busy())muse_memory_local_action("locancel",NULL,NULL,0);}
static void local_open(bool chat);
static void offline_restore(void);
static muse_local_view_t *local_view(void){
 if(!s_local_view)s_local_view=heap_caps_calloc(1,sizeof(*s_local_view),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 if(s_local_view)muse_memory_local_copy(s_local_view);
 return s_local_view;
}
static void local_type_done(const char *text){
 if(!atomic_load(&s_offline_active)||!text||!text[0])return;
 if(muse_memory_local_action("loask",text,NULL,0)){s_local_wants_story=muse_story_requested(text);s_local_art_key[0]=0;muse_story_begin("",s_local_wants_story);s_local_auto_pending=true;s_offline_note[0]=0;}
}
static bool local_start_record(void){
 muse_local_view_t *v=local_view();muse_recorder_view_t *r=offline_view();muse_module_llm_status_t voice;muse_module_llm_status(&voice);
 if(!v||!r||v->busy||r->active||s_offline_reading||muse_wifi_connected()||voice.state!=MUSE_MODULE_LLM_READY||s_local_wait_record||s_offline_exit)return false;
 bool accepted=muse_memory_recorder_action("recchat",0,muse_settings_module_mic_level());
 if(accepted){s_local_wait_version=r->version;s_local_wait_record=true;s_local_cancel_record=false;s_local_auto_pending=false;s_offline_note[0]=0;}
 return accepted;
}
static void local_read(void){
 muse_local_view_t *v=local_view();if(!v||!v->answer[0]||v->busy||s_offline_reading||muse_memory_recorder_active())return;
 s_offline_generation++;s_offline_reading=muse_module_llm_speak(s_offline_generation,v->answer,muse_settings_volume())==ESP_OK;
 if(!s_offline_reading)strlcpy(s_offline_note,"Local speaker busy. Try Read answer again.",96);
}
static void local_action(lv_event_t *e){
 int a=(int)(intptr_t)lv_event_get_user_data(e);muse_local_view_t *v=local_view();if(!v)return;muse_state_poke();s_offline_note[0]=0;
 if(a==1&&!v->busy&&!s_local_wait_record&&!s_offline_reading)local_open(false);
 else if(a==2&&!v->busy&&!s_local_wait_record&&!s_offline_reading)open_text("Ask local AI","",false,256,"Your offline question",local_type_done,s_local_page);
 else if(a==3){
  if(s_offline_reading)muse_module_llm_cancel(s_offline_generation);
  else if(v->busy)muse_memory_local_action("locancel",NULL,NULL,0);
  else if(s_local_wait_record){s_local_cancel_record=true;muse_memory_recorder_action("recstop",0,0);}
  else{muse_memory_local_action("lonew",NULL,NULL,0);s_local_auto_pending=false;s_local_art_key[0]=0;muse_story_clear();}
 }
 else if(a==4&&v->page)muse_memory_local_action("lopage",NULL,NULL,v->page-1);
 else if(a==5)muse_memory_local_action("lopage",NULL,NULL,v->page+1<v->pages?v->page+1:1000000);
 else if(a==6)show(s_local_menu);
 else if(a==7)local_read();
 else if(a==8&&s_offline_reading)muse_module_llm_toggle_pause();
 else if(a==9){s_local_auto_pending=false;if(s_offline_reading)muse_module_llm_cancel(s_offline_generation);if(v->busy)muse_memory_local_action("locancel",NULL,NULL,0);}
 else if(a==10||a==11){s_local_auto_pending=false;muse_memory_local_action(a==10?"loprev":"lonext",NULL,NULL,0);}
 else if(a==12)offline_leave();
 else if(a==13)muse_settings_ui_open_sound();
 else if(a==14)muse_ui_story_local_next();
 tick_local();
}
static lv_obj_t *local_button(lv_obj_t *parent,const char *text,int action,bool small){
 lv_obj_t *b=button(parent,text,COLOR_ACCENT,local_action,NULL);lv_obj_remove_event_cb(b,local_action);lv_obj_add_event_cb(b,local_action,LV_EVENT_CLICKED,(void *)(intptr_t)action);lv_obj_set_height(b,small?30:38);
 if(small){lv_obj_set_width(b,1);lv_obj_set_flex_grow(b,1);lv_obj_set_style_text_font(lv_obj_get_child(b,0),&lv_font_montserrat_14,0);}return b;
}
static void local_auto_change(lv_event_t *e){s_local_auto=lv_obj_has_state(lv_event_get_target(e),LV_STATE_CHECKED);muse_settings_set_offline_read(s_local_auto);}
static void build_local_page(lv_obj_t *tile){
 s_local_auto=muse_settings_offline_read();
 lv_obj_t *list;s_local_page=page(tile,"LOCAL AI / OFFLINE",true,&list);lv_obj_align(list,LV_ALIGN_TOP_MID,0,36);lv_obj_set_height(list,muse_board->height-36);lv_obj_set_style_pad_row(list,4,0);lv_obj_set_style_pad_ver(list,3,0);
 /* Explicit bounds avoid deferred content-width alignment on a hidden tile. */
 s_local_heading=lv_obj_get_child(s_local_page,0);lv_obj_set_align(s_local_heading,LV_ALIGN_TOP_LEFT);lv_obj_set_size(s_local_heading,muse_board->width-64,22);lv_obj_set_pos(s_local_heading,52,10);lv_obj_set_style_text_align(s_local_heading,LV_TEXT_ALIGN_CENTER,0);lv_label_set_long_mode(s_local_heading,LV_LABEL_LONG_MODE_DOTS);
 s_local_status=label(list,&lv_font_montserrat_14,COLOR_OK,"Small Qwen model / hold middle to talk");lv_obj_set_size(s_local_status,lv_pct(100),18);lv_label_set_long_mode(s_local_status,LV_LABEL_LONG_MODE_DOTS);
 lv_obj_t *bar=offline_bar(list);lv_obj_set_height(bar,30);s_local_notes=local_button(bar,"Notes",1,true);s_local_type=local_button(bar,"Type",2,true);s_local_new=local_button(bar,"New",3,true);
 lv_obj_t *reader=lv_obj_create(list);lv_obj_remove_style_all(reader);lv_obj_set_size(reader,lv_pct(100),90);lv_obj_set_flex_grow(reader,1);lv_obj_set_style_bg_color(reader,lv_color_hex(COLOR_CARD),0);lv_obj_set_style_bg_opa(reader,LV_OPA_COVER,0);lv_obj_set_style_radius(reader,12,0);lv_obj_set_style_pad_all(reader,8,0);lv_obj_set_scroll_dir(reader,LV_DIR_VER);
 lv_obj_set_scrollbar_mode(reader,LV_SCROLLBAR_MODE_AUTO);lv_obj_set_style_width(reader,3,LV_PART_SCROLLBAR);lv_obj_set_style_bg_color(reader,lv_color_hex(COLOR_ACCENT),LV_PART_SCROLLBAR);lv_obj_set_style_bg_opa(reader,LV_OPA_70,LV_PART_SCROLLBAR);lv_obj_set_style_radius(reader,3,LV_PART_SCROLLBAR);
 lv_obj_set_flex_flow(reader,LV_FLEX_FLOW_COLUMN);
 lv_obj_t *art=lv_image_create(reader);lv_obj_set_size(art,280,158);lv_image_set_inner_align(art,LV_IMAGE_ALIGN_CONTAIN);lv_obj_set_style_margin_bottom(art,4,0);lv_obj_remove_flag(art,LV_OBJ_FLAG_CLICKABLE);muse_ui_story_bind(art);
 s_local_text=label(reader,&lv_font_montserrat_16,COLOR_TEXT,"Loading saved local chat...");lv_obj_set_width(s_local_text,lv_pct(100));lv_label_set_long_mode(s_local_text,LV_LABEL_LONG_MODE_WRAP);
 bar=offline_bar(list);lv_obj_set_height(bar,30);s_local_earlier=local_button(bar,"Earlier",4,true);local_button(bar,"Later",5,true);s_local_scene=local_button(bar,"Scene",14,true);local_button(bar,"Tools",6,true);
 lv_obj_t *tools;s_local_menu=page(tile,"LOCAL CHAT TOOLS",true,&tools);
 s_local_tools_note=note(tools,"");
 note(tools,"Qwen 0.5B is a small offline model, with limited knowledge and a short recent context. All chat text is saved locally. It cannot access Muse, email or the internet.");
 s_local_read=local_button(tools,"Read answer / Piper",7,false);s_local_pause=local_button(tools,"Pause / Resume reading",8,false);s_local_stop=local_button(tools,"Stop answer / reading",9,false);
 s_local_older=local_button(tools,"Older local chat",10,false);s_local_newer=local_button(tools,"Newer local chat",11,false);
 s_local_auto_switch=switch_row(tools,"Read answers aloud",s_local_auto,local_auto_change);
 local_button(tools,"Sound & microphone level",13,false);
 note(tools,"Use Notes for long dictation. Local chat questions are also kept as original transcripts. Offline mode survives reboot; Return to Muse restores Wi-Fi and your online voice.");
 local_button(tools,"Return to Muse",12,false);
}
static void local_open(bool chat){
 if(s_offline_reading||muse_memory_recorder_active()||muse_memory_local_busy()||s_local_wait_record)return;
 if(chat){s_local_art_key[0]=0;muse_story_clear();}
 if(chat&&!s_local_page)build_local_page(s_tile);
 s_local_chat=chat;muse_settings_set_offline_mode(chat?2:1);s_offline_note[0]=0;s_local_poll=0;
 show(chat?s_local_page:s_offline_page);
 if(chat)muse_memory_local_action("lostatus",NULL,NULL,0);
}
static void offline_restore(void){
 if(muse_settings_offline_mode()==3){muse_ui_open_transcribe();return;}
 if(!s_offline_page)build_offline_page(s_tile);
 atomic_store(&s_offline_active,true);s_offline_exit=false;s_offline_note[0]=0;
 s_local_chat=muse_settings_offline_mode()==2;
 if(s_local_chat&&!s_local_page)build_local_page(s_tile);
 show(s_local_chat?s_local_page:s_offline_page);muse_wifi_apply();
}
static void tick_local(void){
 if(!s_local_chat)return;
 muse_local_view_t *v=local_view();muse_recorder_view_t *r=offline_view();if(!v||!r)return;
 muse_module_llm_status_t voice;muse_module_llm_status(&voice);
 if(s_local_wait_record&&r->version>s_local_wait_version&&!r->active){
  s_local_wait_record=false;
  if(s_local_cancel_record)strlcpy(s_offline_note,"Question saved locally / not sent to AI",96);
  else if(!s_offline_exit&&r->lines&&r->id[0]&&strcmp(r->state,"error")&&strcmp(r->state,"interrupted")){s_local_wants_story=muse_story_requested(r->text);s_local_art_key[0]=0;s_local_auto_pending=muse_memory_local_action("loaskrec",NULL,r->id,0);}
  else if(!s_offline_exit)strlcpy(s_offline_note,"No words captured. Hold again and wait for LISTENING.",96);
 }
 v=local_view();
 if(!v->busy&&v->answer[0]&&v->key[0]&&strcmp(s_local_art_key,v->key)){
  strlcpy(s_local_art_key,v->key,sizeof(s_local_art_key));
  bool story=v->story||muse_story_requested(v->title);
  muse_story_begin("",story);if(story)muse_story_text(v->answer);
 }
 if(s_offline_reading&&voice.word_active)muse_story_seek(voice.word_start);
 if(!s_offline_reading&&esp_timer_get_time()>s_local_poll){
  s_local_poll=esp_timer_get_time()+1000000;
  if(s_current==s_local_page)lv_obj_invalidate(s_local_heading);
  muse_memory_local_action("lostatus",NULL,NULL,0);
  if(s_local_wait_record)muse_memory_recorder_action("recstatus",0,1);
 }
 if(s_local_auto_pending&&!v->busy&&(!strcmp(v->state,"done")||!strcmp(v->state,"error")||!strcmp(v->state,"cancelled"))){
  s_local_auto_pending=false;
  if(!strcmp(v->state,"done")&&s_local_auto&&muse_settings_speaker_on()&&strcmp(s_local_spoken,v->key)){strlcpy(s_local_spoken,v->key,25);local_read();}
 }
 char status[96];
 if(s_offline_exit)strlcpy(status,"Stopping local work before returning...",96);
 else if(s_offline_note[0])strlcpy(status,s_offline_note,96);
 else if(muse_wifi_connected())strlcpy(status,"Pausing Wi-Fi safely...",96);
 else if(voice.state==MUSE_MODULE_LLM_UNAVAILABLE||voice.state==MUSE_MODULE_LLM_ERROR)strlcpy(status,"Connect and power the Module LLM.",96);
 else if(s_local_wait_record)strlcpy(status,!strcmp(r->state,"recording")?"LISTENING / release middle when finished":!strcmp(r->state,"saving")?"Saving the final recorded words...":"Starting microphone / wait for LISTENING",96);
 else if(s_offline_reading)strlcpy(status,voice.paused?"Paused / local Piper":"Reading locally / Piper",96);
 else if(v->busy)strlcpy(status,v->note,96);
 else if(!v->supported)strlcpy(status,"Loading local AI tools...",96);
 else snprintf(status,96,"%.64s / %u of %u",v->note,v->page+1,v->pages?v->pages:1);
 set_text(s_local_status,status);set_text(s_local_tools_note,status);
 if(v->text[0]&&strcmp(lv_label_get_text(s_local_text),v->text)){
  bool moved=v->page!=s_local_rendered_page;s_local_rendered_page=v->page;lv_label_set_text(s_local_text,v->text);lv_obj_update_layout(lv_obj_get_parent(s_local_text));
  lv_obj_scroll_to_y(lv_obj_get_parent(s_local_text),moved?0:LV_COORD_MAX,LV_ANIM_OFF);
 }
 bool idle=!v->busy&&!s_local_wait_record&&!s_offline_reading&&!s_offline_exit;
 rec_enabled(s_local_type,idle&&v->supported);rec_enabled(s_local_read,idle&&v->answer[0]);rec_enabled(s_local_pause,s_offline_reading);rec_enabled(s_local_stop,v->busy||s_offline_reading);rec_enabled(s_local_older,idle&&v->older);rec_enabled(s_local_newer,idle&&v->newer);
 rec_enabled(s_local_notes,idle);rec_enabled(s_local_earlier,v->page>0);
 rec_enabled(s_local_scene,muse_settings_story_art()!=0&&v->story&&v->answer[0]);
 set_text(lv_obj_get_child(s_local_new,0),idle?"New":"Stop");
}
