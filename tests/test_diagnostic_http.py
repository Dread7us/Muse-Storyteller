"""Execute the production HTTP boundary with failures and a fake clock."""
import os,shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class HttpDiagnostics(unittest.TestCase):
 def test_failed_requests_keep_the_real_layer_and_resource(self):
  cc=shutil.which('cl') or shutil.which('c++')
  if not cc:self.skipTest('Native compiler unavailable')
  source=(ROOT/'firmware/overlay/esp32/components/muse/muse_native_voice.cpp').read_text()
  fn=source[source.index('static int read_file_once('):source.index('static int read_file(',source.index('static int read_file_once('))]
  code=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <vector>
#define portENTER_CRITICAL(x) ((void)0)
#define portEXIT_CRITICAL(x) ((void)0)
static const unsigned MUSE_DIAG_FILE=11;
static int lock,reply_status=502;static bool linked=true,open_ok=true,complete=true;static int64_t clock_us,delay_us;
static char job[25]="111111111111111111111111";static unsigned file_requests,file_generation;
static const size_t FILE_BATCH=32768;
struct FileReply {unsigned char data[32768];size_t length=0,limit=0;int status=0;bool overflow=false,done=false;};static FileReply file_reply;
struct Event {int code,stage,detail;};static std::vector<Event> events;
static uint32_t muse_diag_job(const char*){return 7;}
static void muse_diag_record(unsigned event,uint32_t,int code,int stage,int detail){assert(event==11);events.push_back({code,stage,detail});}
static int64_t now(){return clock_us;}
static void pause_ms(int ms){clock_us+=ms*1000;}
static bool stopped(){return false;}
static bool muse_link_req_ready(){return linked;}
static void file_cb(void*,int,const uint8_t*,size_t,bool){}
static int64_t muse_link_req_open(const char*,const char*,const char**,bool,decltype(&file_cb),void*){
 if(!open_ok)return 0;clock_us+=delay_us;file_reply.done=complete;file_reply.status=reply_status;return 1;}
static void muse_link_req_cancel(int64_t){}
FUNCTION
static int run(const char *file){uint8_t output[64];size_t count;return read_file_once(file,0,output,sizeof(output),count);}
int main(){
linked=false;assert(run("meta.json")==-1&&events.back().code==-201);
linked=true;open_ok=false;assert(run("meta.json")==-1&&events.back().code==-202);
open_ok=true;complete=false;assert(run("part-004.mp3")==-1&&events.back().code==-203&&events.back().stage==2004);
complete=true;reply_status=502;assert(run("part-003.json")==502&&events.back().code==502&&events.back().stage==1003);
reply_status=404;auto size=events.size();assert(run("part-003.json")==404&&events.size()==size);
assert(run("part-003.mp3")==404&&events.back().code==404&&events.back().stage==2003);
reply_status=206;size=events.size();assert(run("part-003.mp3")==206&&events.size()==size);
delay_us=4500000;assert(run("part-003.mp3")==206&&events.back().detail==4500);return 0;
}
'''.replace('FUNCTION',fn)
  with tempfile.TemporaryDirectory() as folder:
   p=Path(folder);(p/'test.cpp').write_text(code);exe=p/('test.exe' if os.name=='nt' else 'test')
   args=[cc,'/nologo','/std:c++17','/EHsc',str(p/'test.cpp'),'/Fe:'+str(exe)] if Path(cc).stem.lower()=='cl' else [cc,'-std=c++17',str(p/'test.cpp'),'-o',str(exe)]
   build=subprocess.run(args,cwd=p,capture_output=True,text=True);self.assertEqual(build.returncode,0,build.stdout+build.stderr);subprocess.run([str(exe)],check=True)

if __name__=='__main__':unittest.main()
