"""Execute the production settings worker, including allocation-failure cleanup."""
import os,shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class SettingResources(unittest.TestCase):
 def test_each_command_releases_its_internal_stack_and_failed_start_drops_action(self):
  cc=shutil.which('cl') or shutil.which('c++')
  if not cc:self.skipTest('Native compiler unavailable')
  source=(ROOT/'firmware/overlay/esp32/components/muse/muse_chat_session.cpp').read_text()
  functions=source[source.index('static QueueHandle_t s_device_commands;'):source.index('static void local_device_reply(')]
  code=r'''
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstddef>
using QueueHandle_t=void*;using SemaphoreHandle_t=void*;
enum {MUSE_DEVICE_VOLUME,MUSE_DEVICE_VOLUME_STEP,MUSE_DEVICE_BRIGHTNESS,MUSE_DEVICE_SPEED,MUSE_DEVICE_MUTE};
struct muse_device_command_t {int kind,value;};
static constexpr int pdTRUE=1,pdPASS=1,portMAX_DELAY=-1,tskNO_AFFINITY=-1,MALLOC_CAP_INTERNAL=1,MALLOC_CAP_8BIT=2;
static bool queued=false,given=false,fail_start=false;static muse_device_command_t pending;
static int created=0,deleted=0,volume=60,speed=1,brightness=85;static bool speaker=true;
// Newer libc versions declare strlcpy; keep the host stub in its own namespace.
static size_t host_strlcpy(char *d,const char *s,size_t n){if(n)snprintf(d,n,"%s",s);return strlen(s);}
#define strlcpy host_strlcpy
static QueueHandle_t xQueueCreate(int,size_t){return (void*)1;}
static SemaphoreHandle_t xSemaphoreCreateBinary(){return (void*)2;}
static void vQueueDelete(void*){}static void vSemaphoreDelete(void*){}
static int xQueueSend(void*,const void *p,int){if(queued)return 0;pending=*(const muse_device_command_t*)p;queued=true;return 1;}
static int xQueueReceive(void*,void *p,int){if(!queued)return 0;*(muse_device_command_t*)p=pending;queued=false;return 1;}
static void xSemaphoreGive(void*){assert(!given);given=true;}
static int xSemaphoreTake(void*,int){if(!given)return 0;given=false;return 1;}
static void vTaskDeleteWithCaps(void*){deleted++;}
static int xTaskCreatePinnedToCoreWithCaps(void(*fn)(void*),const char*,int,void *arg,int,void*,int,int){if(fail_start)return 0;created++;fn(arg);return 1;}
static int muse_settings_volume(){return volume;}static void muse_settings_set_volume(int n){volume=n;}
static void muse_settings_set_speaker_on(bool b){speaker=b;}
static bool muse_settings_speaker_on(){return speaker;}
static void muse_module_llm_set_playback_volume(int){}
static void muse_settings_set_brightness(int n){brightness=n;}static int muse_settings_brightness(){return brightness;}
static void muse_settings_set_speech_speed(int n){speed=n;}static int muse_settings_speech_speed(){return speed;}
static void muse_module_llm_set_speech_speed(int){}
FUNCTIONS
int main(){char answer[140];
for(int n=0;n<3;n++){assert(device_setting_apply({MUSE_DEVICE_VOLUME,60},answer,sizeof(answer)));assert(!queued&&!given&&created==deleted&&volume==60&&strstr(answer,"60 percent"));}
fail_start=true;assert(!device_setting_apply({MUSE_DEVICE_VOLUME,10},answer,sizeof(answer)));assert(!queued&&!given&&volume==60&&created==deleted);
fail_start=false;assert(device_setting_apply({MUSE_DEVICE_VOLUME,60},answer,sizeof(answer)));assert(!queued&&!given&&volume==60&&created==deleted&&created==4);return 0;}
'''.replace('FUNCTIONS',functions)
  with tempfile.TemporaryDirectory() as folder:
   p=Path(folder);(p/'test.cpp').write_text(code);exe=p/('test.exe' if os.name=='nt' else 'test')
   args=[cc,'/nologo','/std:c++17','/EHsc',str(p/'test.cpp'),'/Fe:'+str(exe)] if Path(cc).stem.lower()=='cl' else [cc,'-std=c++17',str(p/'test.cpp'),'-o',str(exe)]
   build=subprocess.run(args,cwd=p,capture_output=True,text=True);self.assertEqual(build.returncode,0,build.stdout+build.stderr);subprocess.run([str(exe)],check=True)
