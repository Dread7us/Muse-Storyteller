/* SPDX-License-Identifier: Apache-2.0 */
#include "muse_live.h"
#include "muse_adpcm.h"
#include "muse_live_codec.h"
#include "muse_live_window.h"
#include "muse_live_text.h"
#include "muse_voice_call.h"
#include "muse_voice_call_priv.h"
#include "muse_voice_call_core.h"
#include "muse_module_llm.h"
#include "muse_settings.h"
#include "muse_settings_ui.h"
#include "muse_memory.h"
#include "muse_chat.h"
#include "muse_state.h"
#include "muse_wifi.h"
#include "esp_heap_caps.h"
#include "esp_attr.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include <stdatomic.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>

static portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
EXT_RAM_BSS_ATTR static muse_live_status_t view;
static atomic_bool requested,stop_requested,interrupt_requested,send_requested;
/* UART callbacks publish fixed packets; audio ownership remains on voice task. */
typedef struct {bool available,ready,ended,playing,silent,nack,credit;unsigned seq,error,buffered;size_t bytes;uint8_t audio[2560];} reply_t;
EXT_RAM_BSS_ATTR static reply_t reply,parse_scratch,tick_scratch;
static uint32_t generation;static char session[9];
static bool begun,call_started,holding,armed,flush,wifi_held;
static muse_adpcm_t output_codec;
static unsigned seq,retries,out_fill;static int64_t at,last_send,last_reply,last_pcm,quiet_since,listen_after,out_at,next_step;
static unsigned speaker_buffered;static bool speaker_credit;static int64_t wire_log_at;
EXT_RAM_BSS_ATTR static muse_live_window_t window;
static uint64_t pipe_read_samples;static int64_t pipe_reported;
static bool recovering,retry_requested,mic_open_ready,interrupting;static unsigned retry_seq;
static struct {char json[4600],cached[MUSE_LIVE_WINDOW][4600],encoded[3420],extra[3800];int16_t pcm[2560],out[2560];uint8_t law[2560];} *buffers;
#if LV_USE_SNAPSHOT
static int16_t *fixture;static size_t fixture_len,fixture_at;static bool fixture_on;
bool muse_live_fixture(const char *encoded){
    if(!strcmp(encoded,"again")){if(!fixture_on)return false;fixture_at=0;return true;}
    if(muse_live_active())return false;
    if(!strcmp(encoded,"off")){
        fixture_on=false;fixture_len=fixture_at=0;heap_caps_free(fixture);fixture=NULL;return true;
    }
    if(!strcmp(encoded,"clear")){
        if(!fixture)fixture=heap_caps_malloc(16000*8*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        fixture_len=fixture_at=0;fixture_on=fixture!=NULL;return fixture_on;
    }
    if(!fixture_on||strlen(encoded)>432)return false;
    uint8_t bytes[320];long n=muse_vc_b64_decode((muse_vc_span_t){encoded,strlen(encoded)},bytes,sizeof(bytes));
    if(n<=0||fixture_len+n*2>16000*8)return false;
    for(long i=0;i<n;i++)bytes[i]=(bytes[i]<<4)|(bytes[i]>>4);
    muse_adpcm_t state={0};muse_adpcm_decode_block(&state,bytes,n*2,fixture+fixture_len);fixture_len+=n*2;return true;
}
#endif
static void detail(const char *text){portENTER_CRITICAL(&lock);strlcpy(view.detail,text,sizeof(view.detail));portEXIT_CRITICAL(&lock);}
void muse_live_status(muse_live_status_t *out){portENTER_CRITICAL(&lock);*out=view;portEXIT_CRITICAL(&lock);}
bool muse_live_active(void){muse_live_status_t s;muse_live_status(&s);return s.active||atomic_load(&requested);}
bool muse_live_can_start(void){
    muse_module_llm_status_t st;muse_module_llm_status(&st);
    return !muse_live_active()&&!muse_memory_recorder_active()&&!muse_settings_ui_offline_active()&&
           st.state==MUSE_MODULE_LLM_READY&&muse_wifi_connected()&&muse_chat_wait_state()==MUSE_CHAT_WAIT_NONE&&
           !muse_chat_playback_active()&&!muse_chat_playback_busy();
}
bool muse_live_test_mode(void){
#if LV_USE_SNAPSHOT
    return fixture_on;
#else
    return false;
#endif
}
void muse_live_start(void){if(!muse_live_active())atomic_store(&requested,true);}
void muse_live_end(void){atomic_store(&stop_requested,true);}
void muse_live_interrupt(void){atomic_store(&interrupt_requested,true);}
void muse_live_send_turn(void){atomic_store(&send_requested,true);}
void muse_live_action(void){muse_live_status_t s;muse_live_status(&s);if(!s.active||!s.ready)return;if(s.listening)muse_live_send_turn();else muse_live_interrupt();}
static uint32_t crc32(const uint8_t *data,size_t n){uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=data[i];for(int j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(int32_t)(c&1));}return ~c;}
static bool send_live(const char *action,const char *extra){
    snprintf(buffers->json,sizeof(buffers->json),"{\"request_id\":\"live-%08lx-%u\",\"work_id\":\"musevoice\",\"action\":\"%s\",\"object\":\"musevoice.v1\",\"data\":{\"generation\":%lu,\"session\":\"%s\"%s}}",(unsigned long)generation,seq,action,(unsigned long)generation,session,extra?extra:"");
    return muse_module_llm_send_live_line(buffers->json);
}
static bool send_window_step(unsigned at,const char *extra){
    char *json=buffers->cached[at];
    snprintf(json,4600,"{\"request_id\":\"live-%08lx-%u\",\"work_id\":\"musevoice\",\"action\":\"live_step\",\"object\":\"musevoice.v1\",\"data\":{\"generation\":%lu,\"session\":\"%s\"%s}}",
             (unsigned long)generation,window.packet[at].seq,(unsigned long)generation,session,extra);
    return muse_module_llm_send_live_line(json);
}
bool muse_live_reply(const cJSON *root,const char *boot){
    const char *id=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root,"request_id"));
    if(!id||strncmp(id,"live-",5))return false;
    const cJSON *data=cJSON_GetObjectItemCaseSensitive(root,"data");
    const char *s=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(data,"session"));
    const cJSON *g=cJSON_GetObjectItemCaseSensitive(data,"generation");
    if(!s||strcmp(s,boot)||strcmp(s,session)||!cJSON_IsNumber(g)||(uint32_t)g->valuedouble!=generation){
        printf("@live_reject {\"stage\":1,\"boot\":%s,\"session\":%s,\"generation\":%s}\n",s&&!strcmp(s,boot)?"true":"false",s&&!strcmp(s,session)?"true":"false",cJSON_IsNumber(g)&&(uint32_t)g->valuedouble==generation?"true":"false");fflush(stdout);return true;
    }
    const char *event=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(data,"event"));if(!event)return true;
    reply_t *r=&parse_scratch;memset(r,0,sizeof(*r));r->available=true;
    const cJSON *err=cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(root,"error"),"code");
    if(cJSON_IsNumber(err)&&err->valueint)r->error=(unsigned)-err->valueint;
    if(!strcmp(event,"live_ready"))r->ready=true;
    else if(!strcmp(event,"live_nack")){
        const cJSON *n=cJSON_GetObjectItemCaseSensitive(data,"next_seq");
        if(!cJSON_IsNumber(n)||n->valuedouble<0||n->valuedouble>=100000)r->error=37;
        else{r->nack=true;r->seq=(unsigned)n->valuedouble;}
    }
    else if(!strcmp(event,"live_ended")||!strcmp(event,"cancelled"))r->ended=true;
    else if(!strcmp(event,"live_step")){
        const cJSON *n=cJSON_GetObjectItemCaseSensitive(data,"seq");
        const char *audio=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(data,"audio"));
        const cJSON *crc=cJSON_GetObjectItemCaseSensitive(data,"crc");
        const cJSON *seal=cJSON_GetObjectItemCaseSensitive(data,"reply_crc");
        if(!cJSON_IsNumber(n)||n->valuedouble<0||n->valuedouble>=100000||!audio||strlen(audio)>3416||!cJSON_IsNumber(crc))r->error=37;
        else{
            const cJSON *frames=cJSON_GetObjectItemCaseSensitive(data,"frames");
            bool playing=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(data,"playing"));
            if(!cJSON_IsNumber(frames)||frames->valueint!=2560||!cJSON_IsNumber(seal)||
               seal->valuedouble<0||seal->valuedouble>UINT32_MAX||
               muse_live_reply_crc((unsigned)n->valuedouble,2560,playing,(uint32_t)crc->valuedouble,audio)!=(uint32_t)seal->valuedouble)return true;
            long count=audio[0]?muse_vc_b64_decode((muse_vc_span_t){audio,strlen(audio)},r->audio,sizeof(r->audio)):2560;
            if(!audio[0]&&(!cJSON_IsNumber(frames)||frames->valueint!=2560||crc->valuedouble!=0))r->error=37;
            else if(count<=0||count>2560||(audio[0]&&crc32(r->audio,count)!=(uint32_t)crc->valuedouble))r->error=37;
            else{
                r->bytes=count;r->seq=(unsigned)n->valuedouble;r->silent=!audio[0];r->playing=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(data,"playing"));
                const cJSON *buffered=cJSON_GetObjectItemCaseSensitive(data,"buffered_samples");
                const cJSON *buffer_seal=cJSON_GetObjectItemCaseSensitive(data,"buffer_crc");
                if(cJSON_IsNumber(buffered)&&buffered->valuedouble>=0&&buffered->valuedouble<=16000&&
                   buffered->valuedouble==(double)(unsigned)buffered->valuedouble&&cJSON_IsNumber(buffer_seal)&&
                   buffer_seal->valuedouble>=0&&buffer_seal->valuedouble<=UINT32_MAX&&
                   muse_live_buffer_crc(r->seq,(uint32_t)seal->valuedouble,(unsigned)buffered->valuedouble)==(uint32_t)buffer_seal->valuedouble){
                    r->credit=true;r->buffered=(unsigned)buffered->valuedouble;
                }
            }
        }
    }else if(!r->error)return true; /* accepted is not microphone readiness */
    portENTER_CRITICAL(&lock);reply=*r;portEXIT_CRITICAL(&lock);return true;
}
static void finish(void){
    muse_voice_call_end();
    muse_live_text_finish();
    if(begun)send_live("live_end",NULL);
    if(wifi_held){muse_wifi_keep_awake(false);wifi_held=false;}
    portENTER_CRITICAL(&lock);view.active=false;view.ready=false;view.listening=false;view.playing=false;view.ending=false;portEXIT_CRITICAL(&lock);
    begun=call_started=holding=armed=false;window.count=0;mic_open_ready=recovering=retry_requested=interrupting=false;atomic_store(&stop_requested,false);
#if LV_USE_SNAPSHOT
    fixture_on=false;
#endif
    muse_live_status_t result;muse_live_status(&result);
    atomic_store(&send_requested,false);
    muse_state_set_mode(result.error?MUSE_MODE_ERROR:MUSE_MODE_IDLE);
    muse_state_set_caption("%s",result.error?result.detail:"Live conversation ended");
}
static void fail(unsigned error,const char *why){portENTER_CRITICAL(&lock);view.error=error;portEXIT_CRITICAL(&lock);detail(why);finish();}
static void push_microphone(const int16_t *pcm,size_t frames){
    bool accepted=muse_voice_call_audio(pcm,frames);
    portENTER_CRITICAL(&lock);if(accepted)view.input_frames+=frames;else view.input_rejected+=frames;portEXIT_CRITICAL(&lock);
}
void muse_live_tick(void){
    int64_t now=esp_timer_get_time();
    if(atomic_exchange(&requested,false)){
        if(!muse_live_can_start()){
            portENTER_CRITICAL(&lock);view.error=40;portEXIT_CRITICAL(&lock);
            detail("Finish playback / recording and connect Muse first");return;
        }
        if(!muse_voice_call_init()||!muse_voice_call_ready()){
            portENTER_CRITICAL(&lock);view.error=41;portEXIT_CRITICAL(&lock);
            printf("@live_memory {\"free\":%u,\"largest\":%u}\n",(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),(unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));fflush(stdout);
            detail("Live voice is unavailable; normal Muse is unchanged");return;
        }
        if(!buffers)buffers=heap_caps_calloc(1,sizeof(*buffers),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        if(!buffers||!muse_live_text_reset()){detail("Not enough memory for a live call");return;}
        generation=esp_random()|0x80000000u;muse_module_llm_session(session);
        portENTER_CRITICAL(&lock);view=(muse_live_status_t){.active=true};reply=(reply_t){0};portEXIT_CRITICAL(&lock);
        at=last_reply=now;last_send=last_pcm=quiet_since=listen_after=out_at=0;seq=retries=out_fill=0;begun=true;call_started=holding=armed=flush=false;
        speaker_credit=false;speaker_buffered=0;output_codec=(muse_adpcm_t){0};
        window=(muse_live_window_t){0};recovering=retry_requested=mic_open_ready=interrupting=false;
        next_step=now;pipe_read_samples=0;pipe_reported=now;
        atomic_store(&stop_requested,false);atomic_store(&interrupt_requested,false);atomic_store(&send_requested,false);
        if(!wifi_held){muse_wifi_keep_awake(true);wifi_held=true;}
        detail("Opening microphone and Muse live voice...");
        char extra[150];snprintf(extra,sizeof(extra),",\"volume\":%d,\"mic_level\":%d,\"mic_frames\":2560,\"codec\":\"mulaw16\",\"packet_check\":true",muse_settings_volume(),muse_settings_module_mic_level());
        if(!send_live("live_begin",extra)){fail(38,"Microphone link unavailable; tap Start to retry");return;}
    }
    muse_live_status_t current;muse_live_status(&current);if(!current.active)return;
    muse_voice_call_ptt_status_t st={0};if(call_started)muse_voice_call_ptt_status(&st);
    if(st.overflow){fail(42,"Microphone stream fell behind. Tap Live conversation to reconnect.");return;}
    muse_state_poke();muse_hatch_set_resting(false);
    if(atomic_exchange(&stop_requested,false)){detail("Call ended. Microphone off.");finish();return;}
    bool submit=atomic_exchange(&send_requested,false);
    if(call_started&&holding&&(st.input_ended||submit)){
        muse_voice_call_set_talking(false);holding=false;mic_open_ready=false;
        detail("Turn sent - waiting for Muse...");
    }
    if(call_started&&armed&&st.live&&!st.hold&&now>=listen_after){
        muse_voice_call_set_talking(true);holding=true;armed=false;
    }
    reply_t *r=&tick_scratch;portENTER_CRITICAL(&lock);*r=reply;reply.available=false;portEXIT_CRITICAL(&lock);
    if(r->available){
        if(r->error){fail(r->error,r->error==44?"No microphone audio. Check Module LLM power, then Retry live.":"Live audio stopped safely. Tap Retry live.");return;}
        if(r->ended){detail("Call ended. Microphone off.");finish();return;}
        if(r->nack){
            unsigned wanted=0;int result=muse_live_window_nack(&window,r->seq,&wanted);
            if(result<0){fail(37,"Audio sequence changed. Tap Start to retry.");return;}
            if(result){recovering=true;retry_requested=true;retry_seq=wanted;}
            else if(!window.count)recovering=false;
        }
        if(r->ready&&!call_started){last_reply=now;muse_voice_call_start_ptt();call_started=holding=true;detail("Connecting live voice...");}
        if(r->bytes){
            bool captured=false,flushed=false;
            int accepted=muse_live_window_ack(&window,r->seq,&captured,&flushed);
            if(accepted<0){fail(37,"Audio sequence changed. Tap Start to retry.");return;}
            if(accepted){
                last_reply=now;retries=0;
                portENTER_CRITICAL(&lock);view.steps=r->seq+1;view.playing=r->playing;portEXIT_CRITICAL(&lock);
                speaker_credit=r->credit;speaker_buffered=r->buffered;
                if(r->playing)mic_open_ready=false;
                if(flushed&&interrupting){interrupting=false;listen_after=now+200000;}
                if(recovering){
                    if(window.count){retry_requested=true;retry_seq=window.packet[window.head].seq;}
                    else recovering=retry_requested=false;
                }
                for(size_t i=0;i<r->bytes;i++)buffers->pcm[i]=r->silent?0:muse_live_unlaw(r->audio[i]);
#if LV_USE_SNAPSHOT
                if(fixture_on){
                    memset(buffers->pcm,0,sizeof(buffers->pcm));
                    if(captured&&current.ready&&(holding||armed)&&!st.hold&&now>=listen_after&&fixture_at<fixture_len){size_t n=fixture_len-fixture_at;if(n>r->bytes)n=r->bytes;memcpy(buffers->pcm,fixture+fixture_at,n*2);fixture_at+=n;}
                }
#endif
                if(captured&&!r->playing&&holding&&call_started&&st.live&&!st.hold&&current.ready&&now>=listen_after)
                    push_microphone(buffers->pcm,r->bytes);
            }
        }
    }
    if(now-last_reply>(call_started?2000000:10000000)){fail(39,"Microphone link timed out. Tap Start to retry.");return;}
    int retry_at=-1;
    if(retry_requested){retry_at=muse_live_window_find(&window,retry_seq);retry_requested=false;}
    if(retry_at<0&&window.count){
        unsigned newest=muse_live_window_index(&window,window.count-1);
        if(now-window.packet[newest].sent>=300000)retry_at=(int)newest;
    }
    if(retry_at>=0){
        if(!muse_module_llm_retry_live_line(buffers->cached[retry_at])){fail(38,"Audio connection lost. Tap Start to retry.");return;}
        window.packet[retry_at].sent=now;retries++;
        printf("@live_link {\"seq\":%u,\"retry\":%u}\n",window.packet[retry_at].seq,retries);fflush(stdout);
    }
    char caption[400];muse_voice_call_ev_t event;
    while(call_started&&(event=muse_voice_call_event(caption,sizeof(caption)))!=MUSE_VOICE_CALL_EV_NONE){
        if(event==MUSE_VOICE_CALL_EV_READY){portENTER_CRITICAL(&lock);view.ready=true;portEXIT_CRITICAL(&lock);detail("Opening live microphone...");}
        else if(event==MUSE_VOICE_CALL_EV_ENDED){
            if(caption[0]&&strcmp(caption,"CALL ENDED")&&strcmp(caption,"MUSE ENDED THE CALL")){
                fail(45,caption);return;
            }
            detail("Call ended. Microphone off.");finish();return;
        }
        else if(event==MUSE_VOICE_CALL_EV_SUPPRESSED){
            muse_voice_call_set_talking(false);holding=false;armed=true;mic_open_ready=false;listen_after=now+200000;
            portENTER_CRITICAL(&lock);view.suppressed++;portEXIT_CRITICAL(&lock);
            detail("Didn't catch that - please say it again");
        }
        else if(event==MUSE_VOICE_CALL_EV_HEARD||event==MUSE_VOICE_CALL_EV_REPLY){
            portENTER_CRITICAL(&lock);strlcpy(view.caption,caption,sizeof(view.caption));if(event==MUSE_VOICE_CALL_EV_HEARD)view.heard++;else view.replies++;portEXIT_CRITICAL(&lock);
        }
    }
    if(call_started&&atomic_exchange(&interrupt_requested,false)){
        muse_voice_call_set_talking(true);holding=true;armed=false;flush=true;interrupting=true;mic_open_ready=false;quiet_since=0;out_fill=0;detail("Stopping previous audio...");
    }
    if(call_started&&window.count<MUSE_LIVE_WINDOW&&!recovering){
        bool dropped=false;size_t got=0;
        if(!flush&&out_fill<2560&&(!speaker_credit||speaker_buffered<MUSE_LIVE_TARGET_SAMPLES))
            got=muse_voice_call_read(buffers->out+out_fill,2560-out_fill,&dropped);
        flush|=dropped;
        if(flush)output_codec=(muse_adpcm_t){0};
        if(dropped)out_fill=0;
        if(got){pipe_read_samples+=got;out_fill+=got;out_at=last_pcm=now;quiet_since=0;}
        size_t frames=(out_fill==2560||(out_fill&&now-out_at>60000&&st.reply_done))?out_fill:0;
        if(frames&1)buffers->out[frames++]=0; /* IMA codes come in sample pairs. */
        if(speaker_credit&&speaker_buffered>=MUSE_LIVE_TARGET_SAMPLES)frames=0;
        bool capture=(holding||armed)&&st.live&&!st.hold&&now>=listen_after&&!interrupting&&
                     !frames&&!out_fill&&!current.playing&&!speaker_buffered&&!muse_live_window_output_pending(&window);
        if(muse_live_window_can_send(&window,capture,flush)&&muse_live_step_due(now,next_step,(unsigned)frames,speaker_credit,speaker_buffered,holding||armed)){
        bool nonzero=false;for(size_t i=0;i<frames;i++)if(buffers->out[i]){nonzero=true;break;}
        if(frames&&nonzero){
            buffers->law[0]=(uint8_t)output_codec.pred;buffers->law[1]=(uint8_t)(output_codec.pred>>8);
            buffers->law[2]=(uint8_t)output_codec.index;buffers->law[3]=0;
            muse_adpcm_encode_block(&output_codec,buffers->out,frames,buffers->law+4);
            size_t n=muse_vc_b64_encode(buffers->law,frames/2+4,buffers->encoded);buffers->encoded[n]=0;
        }else{buffers->encoded[0]=0;if(frames)output_codec=(muse_adpcm_t){0};}
        if(frames)out_fill=0;else if(!out_fill&&!quiet_since)quiet_since=now;
        char *extra=buffers->extra;
        unsigned volume=muse_settings_speaker_on()?muse_settings_volume():0;
        uint32_t packet_crc=muse_live_request_codec_crc(seq,(unsigned)frames,volume,flush,capture,"ima16",buffers->encoded);
        snprintf(extra,3800,",\"seq\":%u,\"codec\":\"ima16\",\"samples\":%u,\"audio\":\"%s\",\"crc\":%lu,\"volume\":%u,\"flush\":%s,\"capture\":%s,\"packet_crc\":%lu",seq,(unsigned)frames,buffers->encoded,(unsigned long)(frames&&nonzero?crc32(buffers->law,frames/2+4):0),volume,flush?"true":"false",capture?"true":"false",(unsigned long)packet_crc);
        int slot=muse_live_window_reserve(&window,capture,flush,frames>0,now);
        if(slot<0){fail(37,"Audio window changed. Tap Start to retry.");return;}
        int64_t wire_began=esp_timer_get_time();
        bool sent=send_window_step((unsigned)slot,extra);
        seq=window.next;
        if(frames&&wire_began-wire_log_at>1000000){
            printf("@live_wire {\"samples\":%u,\"send_ms\":%u,\"credit\":%s,\"buffered\":%u,\"binary\":%s,\"capture\":%s}\n",(unsigned)frames,
                   (unsigned)((esp_timer_get_time()-wire_began)/1000),speaker_credit?"true":"false",speaker_buffered,"false",capture?"true":"false");fflush(stdout);wire_log_at=wire_began;
        }
        if(!sent){fail(38,"Audio connection lost. Tap Start to retry.");return;}
        next_step=muse_live_step_deadline(now,next_step,now<next_step);
        if(capture&&!mic_open_ready){mic_open_ready=true;detail("Listening - speak naturally");}
        flush=false;last_send=now;
        }
    }
    if(call_started&&st.live&&!st.hold&&!holding&&!armed&&st.reply_done&&st.settled&&quiet_since&&now-quiet_since>800000&&!current.playing&&now-last_pcm>800000){
        armed=true;detail("Listening - speak naturally");
    }
    if(now-pipe_reported>=1000000){
        printf("@live_pipe {\"samples\":%llu,\"pending\":%u,\"filled\":%u,\"holding\":%s,\"credit\":%u,\"recovering\":%s}\n",
               (unsigned long long)pipe_read_samples,window.count,out_fill,holding?"true":"false",speaker_buffered,recovering?"true":"false");fflush(stdout);
        pipe_reported=now;
    }
    portENTER_CRITICAL(&lock);view.listening=mic_open_ready&&!interrupting&&st.live&&(holding||armed)&&!st.hold&&now>=listen_after&&!view.playing&&!out_fill&&!speaker_buffered&&!muse_live_window_output_pending(&window);view.input_held=st.hold;view.input_overflow=st.overflow;view.input_sending=st.sending;view.input_talking=st.talking;view.reply_done=st.reply_done;view.settled=st.settled;bool playing=view.playing,listening=view.listening;portEXIT_CRITICAL(&lock);
    muse_state_set_mode(playing?MUSE_MODE_SPEAKING:listening?MUSE_MODE_LISTENING:MUSE_MODE_THINKING);
}
