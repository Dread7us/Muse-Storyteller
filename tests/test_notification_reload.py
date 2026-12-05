"""Production full-text fetch: bounded retries and no truncated readback."""
import os,shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class NotificationReload(unittest.TestCase):
    def test_long_readback_waits_for_checked_full_text_and_fetch_failures_back_off(self):
        source=(ROOT/'firmware/overlay/esp32/components/muse/muse_notifications.c').read_text(encoding='utf8')
        code=r'''
        #include <cassert>
        #include <cstdlib>
        #include <cstring>
        #include <string>
        #include "muse_notifications_model.h"
        #define TAKE() ((void)0)
        #define GIVE() ((void)0)
        #define MUSE_BIG_CAPS 0
        static int lock=1,requested=-1;static uint32_t playing=0,version=0;
        static unsigned fetches=0,speech_attempts[MUSE_NOTIFY_COUNT]={};
        static int64_t clock_us=0,speech_retry_at=0,load_retry_at[MUSE_NOTIFY_COUNT]={};
        static muse_notifications_model_t model;
        static char *full[MUSE_NOTIFY_COUNT]={};static bool loading[MUSE_NOTIFY_COUNT]={};
        static int64_t esp_timer_get_time(){return clock_us;}
        static char *heap_caps_malloc(size_t n,int){return (char *)malloc(n);}
        static bool muse_memory_notification_action(const char *op,const char *key,const char*){assert(!strcmp(op,"nget")&&strlen(key)==32);fetches++;return true;}
        '''
        code+=source[source.index('bool muse_notifications_detail('):source.index('void muse_notifications_stored(')]
        code+=source[source.index('void muse_notifications_full('):source.index('bool muse_notifications_speaking(')]
        code+=source[source.index('bool muse_notifications_speak('):source.index('/* Frequent, cheap voice-task poll;')]
        code+=r'''
        int main(){
          std::string text(3000,'x');muse_notify_offer(&model,"long",text.c_str(),1,true);
          strcpy(model.items[0].key,"0123456789abcdef0123456789abcdef");model.items[0].synced=true;
          assert(model.items[0].shortened&&!muse_notifications_speak(0));
          char body[8193];bool complete=false;
          assert(muse_notifications_detail(0,body,sizeof(body),&complete)&&!complete&&fetches==1&&muse_notifications_loading(0));
          muse_notifications_detail(0,body,sizeof(body),&complete);assert(fetches==1);
          muse_notifications_full(model.items[0].key,nullptr);assert(!muse_notifications_loading(0));
          clock_us=29999999;muse_notifications_detail(0,body,sizeof(body),&complete);assert(fetches==1);
          clock_us=30000000;muse_notifications_detail(0,body,sizeof(body),&complete);assert(fetches==2);
          std::string wrong(3000,'y');muse_notifications_full(model.items[0].key,wrong.c_str());assert(!full[0]&&!muse_notifications_speak(0));
          clock_us=60000000;muse_notifications_detail(0,body,sizeof(body),&complete);assert(fetches==3);
          muse_notifications_full(model.items[0].key,text.c_str());
          muse_notifications_detail(0,body,sizeof(body),&complete);assert(complete&&strlen(body)==3000&&std::string(body)==text&&fetches==3);
          assert(muse_notifications_speak(0)&&requested==0);free(full[0]);return 0;
        }
        '''
        with tempfile.TemporaryDirectory() as folder:
            src=Path(folder)/'reload.cpp';src.write_text(code,encoding='utf8')
            out=Path(folder)/('reload.exe' if os.name=='nt' else 'reload')
            include=ROOT/'firmware/overlay/esp32/components/muse'
            cc=shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
            if cc:cmd=[cc,'-std=c++17','-I'+str(include),str(src),'-o',str(out)]
            elif shutil.which('cl'):cmd=['cl','/nologo','/std:c++17','/EHsc','/I'+str(include),str(src),'/Fe:'+str(out)]
            else:self.skipTest('Native C++ compiler required')
            r=subprocess.run(cmd,cwd=folder,capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            r=subprocess.run([str(out)],capture_output=True,text=True,timeout=10);self.assertEqual(r.returncode,0,r.stdout+r.stderr)
