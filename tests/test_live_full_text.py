"""Execute the production transcript workflow with fake storage and locks."""
from pathlib import Path
import os,shutil,subprocess,tempfile,unittest
ROOT=Path(__file__).resolve().parents[1]
class FullText(unittest.TestCase):
    def test_corrected_drafts_full_replies_long_turns_and_late_events(self):
        headers=ROOT/'firmware/overlay/esp32/components/muse'
        harness=r'''
        #include <assert.h>
        #include <string.h>
        #include <stdio.h>
        #include "muse_live_text.h"
        #include "muse_conversation.h"
        static muse_conversation_model_t model;static bool active=true;
        static unsigned saved;static char records[12][8193];
        bool muse_live_active(void){return active;}
        bool muse_live_test_mode(void){return false;}
        uint32_t muse_conversation_add_transient(bool user,const char *text){assert(muse_conversation_model_add(&model,user,text));return model.ids[model.count-1];}
        bool muse_conversation_update(uint32_t id,const char *text){return muse_conversation_model_update(&model,id,text);}
        void muse_memory_record(bool user,const char *text){(void)user;assert(saved<12);strcpy(records[saved++],text);}
        static void feed(bool user,bool final,bool delta,const char *s){muse_live_text_feed(user,final,delta,(muse_vc_span_t){s,strlen(s)});}
        int main(void){
          assert(muse_live_text_reset());muse_live_text_begin(true);
          feed(true,false,true,"their blue land turn");assert(model.count==1);
          feed(true,true,false,"The blue lantern is on the table.");assert(model.count==1&&saved==1);
          assert(strstr(model.text,"The blue lantern is on the table.")&&!strstr(model.text,"their"));
          muse_live_text_begin(false);feed(false,false,true,"Every word ");feed(false,false,true,"of this complete reply is retained.");
          feed(false,true,false,"Every word of this complete reply is retained.");assert(model.count==2&&saved==2);
          feed(false,true,false,"Every word of this complete reply is retained.");assert(saved==2);
          muse_live_text_begin(true);feed(true,true,false,"The next question.");
          feed(false,false,true,"A different answer.");feed(false,true,false,"A different answer.");assert(model.count==4&&saved==4);
          assert(strstr(model.text,"Every word")&&strstr(model.text,"different answer"));
          unsigned before=saved;muse_live_text_begin(true);
          static char long_text[9001];memset(long_text,'A',9000);
          feed(true,true,false,long_text);assert(saved==before+2&&strlen(records[before])==8192&&strlen(records[before+1])==808);
          muse_live_text_finish();assert(saved==before+2);
          size_t bytes=model.len;active=false;feed(false,true,false,"A late stale event");assert(model.len==bytes);
          muse_vc_event_t ev;const char *delta="{\"type\":\"conversation.item.input_audio_transcription.delta\",\"delta\":\"The beginning\"}";
          assert(muse_vc_parse_event(delta,strlen(delta),&ev)&&ev.kind==MUSE_VC_EV_USER_DELTA);
          puts("ok");return 0;
        }
        '''
        with tempfile.TemporaryDirectory() as directory:
            p=Path(directory);(p/'freertos').mkdir()
            (p/'cJSON.h').write_text('typedef struct cJSON cJSON;\n')
            (p/'esp_heap_caps.h').write_text('#pragma once\n#include <stdlib.h>\n#define MALLOC_CAP_SPIRAM 1\n#define MALLOC_CAP_8BIT 2\n#define heap_caps_malloc(n,c) malloc(n)\n#define heap_caps_calloc(n,s,c) calloc(n,s)\n')
            (p/'freertos/FreeRTOS.h').write_text('#pragma once\n#define portMAX_DELAY 0\n')
            (p/'freertos/semphr.h').write_text('#pragma once\ntypedef int StaticSemaphore_t;typedef int *SemaphoreHandle_t;\n#define xSemaphoreCreateMutexStatic(p) (p)\n#define xSemaphoreTake(p,t) ((void)0)\n#define xSemaphoreGive(p) ((void)0)\n')
            file=p/'text.c';file.write_text(harness,encoding='utf8');out=p/('text.exe' if os.name=='nt' else 'text')
            sources=[str(file),str(headers/'muse_live_text.c'),str(headers/'muse_conversation_model.c'),str(headers/'muse_voice_call_core.c')]
            cc=shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
            if cc:command=[cc,'-std=c11','-I'+str(p),'-I'+str(headers),*sources,'-o',str(out)]
            elif shutil.which('cl'):command=['cl','/nologo','/std:c11','/I'+str(p),'/I'+str(headers),*sources,'/Fe:'+str(out)]
            else:self.skipTest('C compiler required')
            build=subprocess.run(command,cwd=directory,capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stdout+build.stderr)
            result=subprocess.run([str(out)],capture_output=True,text=True,timeout=10)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertEqual(result.stdout.strip(),'ok')
