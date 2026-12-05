/* Included by muse_settings_ui.c: all widgets belong to the LVGL task. */
#if CONFIG_MUSE_MODULE_LLM
static muse_recorder_view_t *s_offline_view;
static lv_obj_t *s_offline_status,*s_offline_tools_note,*s_offline_text,*s_offline_start,*s_offline_save,*s_offline_latest,*s_offline_read,*s_offline_pause,*s_offline_stop,*s_offline_previous,*s_offline_next,*s_offline_copy,*s_offline_export,*s_offline_audio_sw;
static bool s_offline_follow=true,s_offline_original=true,s_offline_audio,s_offline_exit,s_offline_held,s_offline_reading;
static int64_t s_offline_poll;
static void local_cancel(void);
static bool s_local_chat;
static uint32_t s_offline_generation=0xe0000000;
static char s_offline_note[96];
static void tick_offline(void);
static void local_open(bool chat);
static muse_recorder_view_t *offline_view(void){
    if(!s_offline_view)s_offline_view=heap_caps_calloc(1,sizeof(*s_offline_view),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(s_offline_view)muse_memory_recorder_copy(s_offline_view);
    return s_offline_view;
}
static void offline_leave(void){
    if(s_offline_exit)return;
    s_offline_exit=true;strlcpy(s_offline_note,"Saving before returning to Muse...",sizeof(s_offline_note));
    if(muse_memory_recorder_active())muse_memory_recorder_action("recstop",0,0);
    if(s_offline_reading)muse_module_llm_cancel(s_offline_generation);
    local_cancel();
}
static bool offline_back(void){
    if(!atomic_load(&s_offline_active))return false;
    if(s_current==s_offline_menu||s_current==s_local_menu||s_current==s_sd_page||s_current==s_sound){show(s_local_chat?s_local_page:s_offline_page);tick_offline();return true;}
    offline_leave();return true;
}
static void offline_action(lv_event_t *e){
    int a=(int)(intptr_t)lv_event_get_user_data(e);muse_recorder_view_t *v=offline_view();if(!v)return;
    muse_state_poke();s_offline_note[0]=0;
    if(a==1&&!v->active&&!muse_wifi_connected()){
        s_offline_follow=true;s_offline_original=true;s_offline_held=false;
        lv_label_set_text(s_offline_text,"Listening locally... Words appear after each short phrase.");
        if(!muse_memory_recorder_action("recstart",s_offline_audio?1:0,muse_settings_module_mic_level()))strlcpy(s_offline_note,"Recorder busy. Try again shortly.",96);
    }else if(a==2)muse_memory_recorder_action("recstop",0,0);
    else if(a==3&&v->page){s_offline_follow=false;muse_memory_recorder_action("recpage",v->page-1,s_offline_original?1:0);}
    else if(a==4){
        if(!s_offline_follow&&v->page+1<v->pages)muse_memory_recorder_action("recpage",v->page+1,s_offline_original?1:0);
        else{s_offline_follow=true;muse_memory_recorder_action(v->active?"reclive":"recpage",v->pages?v->pages-1:0,s_offline_original?1:0);}
    }
    else if(a==5){show(s_offline_menu);tick_offline();}
    else if(a==6&&!v->active&&v->text[0]&&!s_offline_reading){
        char *text=heap_caps_calloc(1,sizeof(v->text),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        if(text){muse_offline_note_speech(v->text,text,sizeof(v->text));s_offline_generation++;s_offline_reading=muse_module_llm_speak(s_offline_generation,text,muse_settings_volume())==ESP_OK;free(text);}
        if(!s_offline_reading)strlcpy(s_offline_note,"Local speaker busy. Try again shortly.",96);
    }else if(a==7&&!v->active){
        if(s_offline_original&&strncmp(v->note,"AI review ready",15)){strlcpy(s_offline_note,"AI cleanup follows saving; Original is kept.",96);}
        else{s_offline_original=!s_offline_original;s_offline_follow=false;muse_memory_recorder_action("recpage",v->page,s_offline_original?1:0);}
    }
    else if(a==8&&!v->active){s_offline_follow=false;muse_memory_recorder_action("recprev",0,s_offline_original?1:0);}
    else if(a==9&&!v->active){s_offline_follow=false;muse_memory_recorder_action("recnext",0,s_offline_original?1:0);}
    else if(a==10&&!v->active&&v->id[0])sd_open_recording(v->id);
    else if(a==11)offline_leave();
    else if(a==12&&s_offline_reading)muse_module_llm_toggle_pause();
    else if(a==13&&s_offline_reading)muse_module_llm_cancel(s_offline_generation);
    else if(a==15)muse_settings_ui_open_sound();
    else if(a==16)local_open(true);
    tick_offline();
}
static lv_obj_t *offline_button(lv_obj_t *parent,const char *text,int a){
    lv_obj_t *b=button(parent,text,COLOR_ACCENT,offline_action,NULL);
    lv_obj_set_height(b,38);lv_obj_remove_event_cb(b,offline_action);
    lv_obj_add_event_cb(b,offline_action,LV_EVENT_CLICKED,(void *)(intptr_t)a);return b;
}
static lv_obj_t *offline_bar(lv_obj_t *parent){
    lv_obj_t *b=lv_obj_create(parent);lv_obj_remove_style_all(b);lv_obj_set_size(b,lv_pct(100),32);
    lv_obj_set_flex_flow(b,LV_FLEX_FLOW_ROW);lv_obj_set_style_pad_column(b,6,0);return b;
}
static lv_obj_t *offline_small(lv_obj_t *bar,const char *text,int a){
    lv_obj_t *b=offline_button(bar,text,a);lv_obj_set_width(b,1);lv_obj_set_height(b,32);lv_obj_set_flex_grow(b,1);
    lv_obj_t *t=lv_obj_get_child(b,0);lv_obj_set_style_text_font(t,&lv_font_montserrat_14,0);return b;
}
static void build_offline_page(lv_obj_t *tile);
#include "muse_local_chat_ui.inc"
static void offline_audio_change(lv_event_t *e){s_offline_audio=lv_obj_has_state(lv_event_get_target(e),LV_STATE_CHECKED);}
static void build_offline_page(lv_obj_t *tile){
    lv_obj_t *list;s_offline_page=page(tile,"OFFLINE NOTES",true,&list);
    lv_obj_align(list,LV_ALIGN_TOP_MID,0,36);lv_obj_set_height(list,muse_board->height-36);lv_obj_set_style_pad_row(list,4,0);
    s_offline_status=label(list,&lv_font_montserrat_14,COLOR_DIM,"Pausing Wi-Fi...");lv_obj_set_width(s_offline_status,lv_pct(100));
    lv_obj_t *bar=offline_bar(list);s_offline_start=offline_small(bar,"Record",1);s_offline_save=offline_small(bar,"Stop & Save",2);
    lv_obj_t *reader=lv_obj_create(list);lv_obj_remove_style_all(reader);lv_obj_set_size(reader,lv_pct(100),110);
    lv_obj_set_style_bg_color(reader,lv_color_hex(COLOR_CARD),0);lv_obj_set_style_bg_opa(reader,LV_OPA_COVER,0);lv_obj_set_style_radius(reader,14,0);lv_obj_set_style_pad_all(reader,8,0);lv_obj_set_scroll_dir(reader,LV_DIR_VER);
    s_offline_text=label(reader,&lv_font_montserrat_16,COLOR_TEXT,"Tap Record for live local dictation, or hold the middle button. Words appear after short phrases.");lv_obj_set_width(s_offline_text,lv_pct(100));lv_label_set_long_mode(s_offline_text,LV_LABEL_LONG_MODE_WRAP);
    bar=offline_bar(list);offline_small(bar,"Earlier",3);s_offline_latest=offline_small(bar,"Latest",4);offline_small(bar,"Tools",5);
    lv_obj_t *tools;s_offline_menu=page(tile,"LOCAL TOOLS",true,&tools);
    s_offline_tools_note=note(tools,"");
    offline_button(tools,"Local AI chat / Qwen",16);
    note(tools,"Whisper Base hears. Qwen cleans a copy. Piper reads. No Muse or internet is used here.");
    s_offline_read=offline_button(tools,"Read this page / Piper",6);
    s_offline_pause=offline_button(tools,"Pause / Resume reading",12);s_offline_stop=offline_button(tools,"Stop reading",13);
    s_offline_copy=offline_button(tools,"View AI copy / Original",7);
    s_offline_previous=offline_button(tools,"Older saved note",8);s_offline_next=offline_button(tools,"Newer saved note",9);
    s_offline_export=offline_button(tools,"Export note to microSD",10);
    offline_button(tools,"Sound & microphone level",15);
    s_offline_audio_sw=switch_row(tools,"Save audio too",s_offline_audio,offline_audio_change);
    note(tools,"Text is saved locally; optional audio is compressed. AI cleanup follows Stop & Save. Your original is kept. Updates arrive by phrase, not every word.");
    offline_button(tools,"Return to Muse",11);
}
static void tick_offline(void){
    if(!atomic_load(&s_offline_active))return;
    muse_recorder_view_t *v=offline_view();if(!v)return;
    unsigned keys=atomic_exchange(&s_offline_keys,0);
    if((keys&1)&&s_current!=s_sd_page&&!v->active&&!muse_wifi_connected()&&!s_offline_reading){
        s_offline_held=s_local_chat?local_start_record():muse_memory_recorder_action("recstart",s_offline_audio?1:0,muse_settings_module_mic_level());s_offline_follow=true;s_offline_original=true;
        if(s_offline_held&&!s_local_chat)lv_label_set_text(s_offline_text,"Listening locally... Words appear after each short phrase.");
    }
    if((keys&2)&&s_offline_held){muse_memory_recorder_action("recstop",0,0);s_offline_held=false;}
    if(s_offline_reading){muse_module_llm_playback_t p=muse_module_llm_playback(s_offline_generation);if(p==MUSE_MODULE_LLM_PLAYBACK_DONE||p==MUSE_MODULE_LLM_PLAYBACK_CANCELLED||p==MUSE_MODULE_LLM_PLAYBACK_FAILED)s_offline_reading=false;}
    tick_local();
    if(s_offline_exit&&!v->active&&!s_offline_reading&&!muse_memory_local_busy()&&!s_local_wait_record){
        muse_settings_set_offline_mode(0);atomic_store(&s_offline_active,false);s_offline_exit=false;atomic_store(&s_offline_keys,0);muse_state_poke();muse_wifi_apply();show(s_home);
        /* Both sibling pages must be released, whichever one was visible. */
        if(s_offline_page)drop(s_offline_page);
        if(s_offline_menu)drop(s_offline_menu);
        if(s_local_page)drop(s_local_page);
        if(s_local_menu)drop(s_local_menu);
        s_local_chat=false;
        return;
    }
    if(s_local_chat)return;
    if(!s_offline_reading&&esp_timer_get_time()>s_offline_poll){
        s_offline_poll=esp_timer_get_time()+1000000;
        muse_memory_recorder_action(v->active&&s_offline_follow?"reclive":"recpage",v->page,s_offline_original?1:0);
    }
    muse_module_llm_status_t voice;muse_module_llm_status(&voice);
    char status[96];
    if(s_offline_note[0])snprintf(status,sizeof(status),"%s",s_offline_note);
    else if(!v->supported||voice.state==MUSE_MODULE_LLM_DISCOVERING)snprintf(status,sizeof(status),"Loading local tools...");
    else if(voice.state==MUSE_MODULE_LLM_UNAVAILABLE||voice.state==MUSE_MODULE_LLM_NEEDS_MODELS)snprintf(status,sizeof(status),"Connect and power the Module LLM.");
    else if(!strcmp(v->state,"error")||!strcmp(v->state,"interrupted"))snprintf(status,sizeof(status),"%s",v->note);
    else if(muse_wifi_connected())snprintf(status,sizeof(status),"Pausing Wi-Fi safely...");
    else if(s_offline_reading)snprintf(status,sizeof(status),"%s locally / Piper",voice.paused?"Paused":"Reading");
    else if(v->active&&!strcmp(v->state,"starting"))snprintf(status,sizeof(status),"Starting microphone... Wait for LISTENING.");
    else if(v->active&&!strcmp(v->state,"saving"))snprintf(status,sizeof(status),"Saving the final words...");
    else if(v->active)snprintf(status,sizeof(status),"LISTENING / %u:%02u / %u phrases",v->seconds/60,v->seconds%60,v->lines);
    else if(!strncmp(v->note,"Reviewing offline",17))snprintf(status,sizeof(status),"%s",v->note);
    else snprintf(status,sizeof(status),"Offline / %s / page %u of %u",s_offline_original?"Original":"AI copy",v->page+1,v->pages?v->pages:1);
    set_text(s_offline_status,status);set_text(s_offline_tools_note,status);lv_obj_set_style_text_color(s_offline_status,lv_color_hex(v->active?COLOR_DANGER:COLOR_OK),0);
    if(v->text[0]&&strcmp(lv_label_get_text(s_offline_text),v->text)){
        lv_label_set_text(s_offline_text,v->text);if(s_offline_follow)lv_obj_scroll_to_y(lv_obj_get_parent(s_offline_text),LV_COORD_MAX,LV_ANIM_OFF);
    }
    rec_enabled(s_offline_start,v->supported&&!v->active&&!muse_wifi_connected()&&!s_offline_reading&&voice.state==MUSE_MODULE_LLM_READY&&!s_offline_exit);
    rec_enabled(s_offline_save,v->active&&strcmp(v->state,"saving")&&!s_offline_exit);
    rec_enabled(s_offline_read,!v->active&&v->text[0]&&!s_offline_reading&&voice.state==MUSE_MODULE_LLM_READY);
    rec_enabled(s_offline_stop,s_offline_reading);rec_enabled(s_offline_previous,!v->active&&v->older&&!s_offline_reading);rec_enabled(s_offline_next,!v->active&&v->newer&&!s_offline_reading);
    rec_enabled(s_offline_pause,s_offline_reading);rec_enabled(s_offline_export,!v->active&&v->id[0]&&!s_offline_reading);
    bool cleaned=!strncmp(v->note,"AI review ready",15);
    rec_enabled(s_offline_copy,!v->active&&v->id[0]&&!s_offline_reading&&(!s_offline_original||cleaned));rec_enabled(s_offline_audio_sw,!v->active);
    set_text(lv_obj_get_child(s_offline_copy,0),!s_offline_original?"View original words":cleaned?"View AI-cleaned copy":"AI copy preparing / Original kept");
    set_text(lv_obj_get_child(s_offline_latest,0),s_offline_follow?"Following":v->page+1<v->pages?"Later":"Latest");
}
void muse_settings_ui_transcribe_handoff(void){
    atomic_store(&s_offline_active,false);atomic_store(&s_offline_keys,0);s_offline_exit=false;s_local_chat=false;
    show(s_home);
    if(s_offline_page)drop(s_offline_page);
    if(s_offline_menu)drop(s_offline_menu);
    if(s_local_page)drop(s_local_page);
    if(s_local_menu)drop(s_local_menu);
}
bool muse_settings_ui_offline_active(void){return atomic_load(&s_offline_active)||muse_settings_offline_mode()==3;}
void muse_settings_ui_offline_ptt(bool down){if(muse_settings_offline_mode()==3){muse_ui_transcribe_ptt(down);return;}atomic_fetch_or(&s_offline_keys,down?1u:2u);}
void muse_settings_ui_open_offline(void){
    muse_module_llm_status_t voice;muse_module_llm_status(&voice);
    muse_wake_access_status_t *wake=wake_view();
    muse_mode_t mode=muse_state_mode(NULL);
    bool turn=mode==MUSE_MODE_THINKING||mode==MUSE_MODE_LISTENING||mode==MUSE_MODE_SPEAKING;
    muse_chat_retry_status_t retry;muse_chat_retry_status(&retry);
    if(retry.active||(wake&&(wake->busy||wake->needs_code||wake->needs_account||wake->needs_factor))||voice.state!=MUSE_MODULE_LLM_READY||turn||muse_memory_recorder_active()){
        if(s_home_offline)set_text(s_home_offline,"Finish current task");
        return;
    }
    if(!s_offline_page)build_offline_page(s_tile);
    s_offline_exit=false;s_offline_follow=true;s_offline_original=true;s_offline_note[0]=0;s_offline_poll=0;s_last_route=&OFFLINE;s_forward_route=NULL;
    muse_settings_set_offline_mode(1);s_local_chat=false;atomic_store(&s_offline_active,true);muse_state_poke();muse_wifi_apply();show(s_offline_page);tick_offline();
}
static void on_open_offline(lv_event_t *e){(void)e;muse_settings_ui_open_offline();}
static const page_t OFFLINE={&s_offline_page,build_offline_page};
#if LV_USE_SNAPSHOT
void muse_settings_ui_bench_offline(int action){
    if(action==1)muse_settings_ui_open_offline();
    if(action==2&&atomic_load(&s_offline_active)){show(s_offline_menu);tick_offline();}
    if(action==3&&atomic_load(&s_offline_active))offline_leave();
    if(action==4&&atomic_load(&s_offline_active))local_open(true);
    if(action==5&&s_local_chat)local_type_done("What is two plus two? Answer in one short sentence.");
    if(action==6&&s_local_chat)local_cancel();
    if(action==7&&s_offline_reading)muse_module_llm_toggle_pause();
    if(action==8&&s_local_chat)local_read();
    if(action==9&&s_local_chat)muse_memory_local_action("lonew",NULL,NULL,0);
    if(action==10&&s_local_chat)local_open(false);
    if(action==11&&s_local_chat)local_start_record();
    if(action==12&&s_local_chat)local_type_done("Tell me a short story titled The Blue Lantern, about a girl walking beside a river at night. Give it a hopeful ending.");
    if(action==13&&s_local_chat)muse_ui_story_local_next();
    muse_local_view_t *l=local_view();
    printf("@offline_chat {\"active\":%s,\"chat_page\":%s,\"tools_page\":%s,\"busy\":%s,\"supported\":%s,\"state\":\"%s\",\"has_answer\":%s,\"page\":%u,\"pages\":%u,\"saved_mode\":%d}\n",s_local_chat?"true":"false",s_current==s_local_page?"true":"false",s_current==s_local_menu?"true":"false",l&&l->busy?"true":"false",l&&l->supported?"true":"false",l?l->state:"idle",l&&l->answer[0]?"true":"false",l?l->page:0,l?l->pages:1,muse_settings_offline_mode());
    muse_recorder_view_t *v=offline_view();
    printf("@offline_notes {\"active\":%s,\"wifi_connected\":%s,\"recording\":%s,\"reading\":%s,\"notes_page\":%s,\"tools_page\":%s,\"has_text\":%s,\"page\":%u,\"pages\":%u}\n",atomic_load(&s_offline_active)?"true":"false",muse_wifi_connected()?"true":"false",v&&v->active?"true":"false",s_offline_reading?"true":"false",s_current==s_offline_page?"true":"false",s_current==s_offline_menu?"true":"false",v&&v->text[0]?"true":"false",v?v->page:0,v?v->pages:1);fflush(stdout);
}
#endif
#else
bool muse_settings_ui_offline_active(void){return false;}
void muse_settings_ui_offline_ptt(bool down){(void)down;}
void muse_settings_ui_open_offline(void){}
void muse_settings_ui_transcribe_handoff(void){}
#endif
