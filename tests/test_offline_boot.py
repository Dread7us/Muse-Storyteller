import os,shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

class OfflineBoot(unittest.TestCase):
 def test_production_readonly_boot_policy(self):
  cc=shutil.which('cl') or shutil.which('cc')
  if not cc:self.skipTest('C compiler unavailable')
  with tempfile.TemporaryDirectory() as folder:
   p=Path(folder)
   (p/'nvs.h').write_text('''#include <stdint.h>
typedef int nvs_handle_t;
#define ESP_OK 0
#define NVS_READONLY 1
int nvs_open(const char*,int,nvs_handle_t*);
int nvs_get_u8(nvs_handle_t,const char*,uint8_t*);
void nvs_close(nvs_handle_t);
''')
   header=(ROOT/'firmware/overlay/esp32/components/muse/muse_offline_boot.h').as_posix()
   (p/'test.c').write_text('''#include <assert.h>
#include <string.h>
#include "HEADER"
static int fail_open,fail_read,closed,mode;
int nvs_open(const char *name,int flags,nvs_handle_t *h){assert(!strcmp(name,"muse")&&flags==NVS_READONLY);*h=7;return fail_open;}
int nvs_get_u8(nvs_handle_t h,const char *key,uint8_t *out){assert(h==7&&!strcmp(key,"offline_mode"));*out=(uint8_t)mode;return fail_read;}
void nvs_close(nvs_handle_t h){assert(h==7);closed++;}
int main(void){
mode=0;assert(!muse_offline_boot_selected());
mode=1;assert(muse_offline_boot_selected());
mode=2;assert(muse_offline_boot_selected());
mode=3;assert(muse_offline_boot_selected());
mode=255;assert(!muse_offline_boot_selected());
mode=2;fail_read=1;assert(!muse_offline_boot_selected());assert(closed==6);
fail_read=0;fail_open=1;assert(!muse_offline_boot_selected());assert(closed==6);
return 0;}
'''.replace('HEADER',header))
   exe=p/('test.exe' if os.name=='nt' else 'test')
   args=[cc,'/nologo','/std:c11','/I'+str(p),str(p/'test.c'),'/Fe:'+str(exe)] if Path(cc).stem.lower()=='cl' else [cc,'-std=c11','-I'+str(p),str(p/'test.c'),'-o',str(exe)]
   build=subprocess.run(args,cwd=p,capture_output=True,text=True)
   self.assertEqual(build.returncode,0,build.stdout+build.stderr)
   subprocess.run([str(exe)],check=True)

if __name__=='__main__':unittest.main()
