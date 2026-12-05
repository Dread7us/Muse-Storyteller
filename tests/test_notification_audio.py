"""Execute the real alert scheduler: no barge-in, mute leaks or retry spin."""
import os,shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

class NotificationAudio(unittest.TestCase):
    def test_queue_fences_completion_volume_and_bounded_recovery(self):
        source=(ROOT/'firmware/overlay/esp32/components/muse/muse_notifications.c').read_text(encoding='utf8')
        scheduler=source[source.index('void muse_notifications_audio_tick('):source.index('void muse_notifications_poll(')]
        code=r'''
        #include <cassert>
        #include <cstdlib>
        #include <cstring>
        #include <cstdint>
        #include "muse_notifications_model.h"
        #define TAKE() ((void)0)
        #define GIVE() ((void)0)
        #define MUSE_BIG_CAPS 0
        #define ESP_OK 0
        enum {MUSE_MODULE_LLM_READY=1,MUSE_CHAT_WAIT_NONE=0,MUSE_MODE_THINKING=1};
        enum muse_module_llm_playback_t {MUSE_MODULE_LLM_PLAYBACK_NONE,MUSE_MODULE_LLM_PLAYBACK_ACTIVE,MUSE_MODULE_LLM_PLAYBACK_DONE,MUSE_MODULE_LLM_PLAYBACK_CANCELLED,MUSE_MODULE_LLM_PLAYBACK_FAILED};
        struct muse_module_llm_status_t{int state;};
        static int lock=1,volume=60,wait_state=0,speech_result=0;
        static bool call=false,record=false,local=false,narration=false,offline=false,speaker=true,face=true,asleep=false,enabled=true,spoken=true;
        static uint32_t playing=0,speech_gen=0x80000000;static int speech_slot=-1,requested=-1;
        static char speech_key[33];static char *full[MUSE_NOTIFY_COUNT]={};
        static unsigned speech_attempts[MUSE_NOTIFY_COUNT],starts=0,changes=0;
        static int64_t now=0,speech_retry_at=0;
        static muse_notifications_model_t model;
        static muse_module_llm_playback_t playback=MUSE_MODULE_LLM_PLAYBACK_ACTIVE;
        static int64_t esp_timer_get_time(){return now;}
        static bool muse_live_active(){return call;}
        static bool muse_memory_recorder_active(){return record;}
        static bool muse_memory_local_busy(){return local;}
        static bool muse_chat_playback_active(){return narration;}
        static int muse_chat_wait_state(){return wait_state;}
        static bool muse_settings_offline_mode(){return offline;}
        static bool muse_settings_speaker_on(){return speaker;}
        static int muse_settings_volume(){return volume;}
        static bool muse_ui_face_active(){return face;}
        static bool muse_state_asleep(){return asleep;}
        static void muse_module_llm_status(muse_module_llm_status_t *s){s->state=1;}
        static muse_module_llm_playback_t muse_module_llm_playback(uint32_t){return playback;}
        static int muse_module_llm_speak(uint32_t gen,const char *text,unsigned vol){assert(gen>0x80000000&&!strcmp(text,"Blue lantern.")&&vol==60);starts++;return speech_result;}
        static uint32_t muse_conversation_add_transient(bool,const char*){return 1;}
        static void muse_conversation_bind_speech(uint32_t){}
        static void muse_state_set_mode(int){}
        static void muse_state_set_caption(const char*){}
        static char *heap_caps_malloc(size_t n,int){return (char *)malloc(n);}
        static void changed(unsigned){changes++;}
        '''+scheduler+r'''
        static void fresh(){model={};muse_notify_offer(&model,"reminder","Blue lantern.",1,false);strcpy(model.items[0].key,"0123456789abcdef0123456789abcdef");playing=0;speech_slot=requested=-1;starts=0;now=speech_retry_at=0;speech_attempts[0]=0;speech_result=0;}
        int main(){fresh();
          bool *fences[]={&call,&record,&local,&narration,&offline};
          for(bool *p:fences){*p=true;muse_notifications_audio_tick();assert(!starts&&!playing);*p=false;}
          speaker=false;muse_notifications_audio_tick();speaker=true;assert(!starts);
          volume=0;muse_notifications_audio_tick();volume=60;assert(!starts);
          wait_state=1;muse_notifications_audio_tick();wait_state=0;assert(!starts);
          face=false;muse_notifications_audio_tick();assert(!starts);
          asleep=true;muse_notifications_audio_tick();assert(starts==1&&playing&&volume==60);asleep=false;face=true;
          muse_notifications_audio_tick();assert(starts==1);
          playback=MUSE_MODULE_LLM_PLAYBACK_DONE;muse_notifications_audio_tick();assert(!playing&&!model.items[0].unread&&model.items[0].announced);
          muse_notifications_audio_tick();assert(starts==1);
          fresh();face=false;requested=0;muse_notifications_audio_tick();assert(starts==1);face=true;
          playback=MUSE_MODULE_LLM_PLAYBACK_FAILED;muse_notifications_audio_tick();assert(!playing&&model.items[0].unread&&model.items[0].announced);
          fresh();speech_result=-1;
          for(unsigned i=0;i<3;i++){now=i*10000000LL;muse_notifications_audio_tick();assert(!playing&&starts==i+1);muse_notifications_audio_tick();assert(starts==i+1);}
          now=100000000;muse_notifications_audio_tick();assert(starts==3&&model.items[0].announced&&model.items[0].unread);
          return 0;
        }
        '''
        with tempfile.TemporaryDirectory() as folder:
            src=Path(folder)/'alerts.cpp';src.write_text(code,encoding='utf8')
            out=Path(folder)/('alerts.exe' if os.name=='nt' else 'alerts')
            include=ROOT/'firmware/overlay/esp32/components/muse'
            cc=shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
            if cc:cmd=[cc,'-std=c++17','-I'+str(include),str(src),'-o',str(out)]
            elif shutil.which('cl'):cmd=['cl','/nologo','/std:c++17','/EHsc','/I'+str(include),str(src),'/Fe:'+str(out)]
            else:self.skipTest('Native C++ compiler required')
            r=subprocess.run(cmd,cwd=folder,capture_output=True,text=True)
            self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            r=subprocess.run([str(out)],capture_output=True,text=True,timeout=10)
            self.assertEqual(r.returncode,0,r.stdout+r.stderr)
