"""Run the production fallback boundary: retain text and never replay a prefix."""
import os,shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class UnstartedFallback(unittest.TestCase):
 def test_missing_initial_audio_falls_back_without_duplicate_speech_or_tasks(self):
  cc=shutil.which('cl') or shutil.which('c++')
  if not cc:self.skipTest('Native compiler unavailable')
  source=(ROOT/'firmware/overlay/esp32/components/muse/muse_chat_session.cpp').read_text()
  function=source[source.index('static bool fallback_unstarted_message('):source.index('static void honor_offline_voice_selection(')]
  code=r'''
#include <cassert>
#include <cstring>
#include <string>
struct msg_t {char external_key[25]{};bool direct_fallback=false;std::string text="The retained reply.";};
struct {char native_job[25]="0123456789abcdef01234567";bool native_claimed=false,native_started=true;} s_turn;
static bool s_can_restart=false,s_local_only=false;static unsigned cancelled=0,dismissed=0,events=0;
static const int MUSE_DIAG_FALLBACK=14;
static unsigned muse_diag_job(const char*){return 7;}
static void muse_diag_record(int e,unsigned j,int reason,int stage,int detail){assert(e==14&&j==7&&reason==1&&stage==-1&&!detail);events++;}
static void muse_native_voice_cancel(){cancelled++;}
static void muse_native_voice_dismiss_failure(){dismissed++;}
static void muse_state_set_caption(const char*){}
FUNCTION
int main(){msg_t m;s_turn.native_claimed=true;assert(!fallback_unstarted_message(m,1)&&!cancelled);
s_turn.native_claimed=false;strcpy(m.external_key,"checked-partial-audio");assert(!fallback_unstarted_message(m,1)&&!cancelled);
m.external_key[0]=0;assert(fallback_unstarted_message(m,1));assert(!s_turn.native_job[0]&&!s_turn.native_started&&m.direct_fallback&&s_can_restart&&s_local_only);
assert(m.text=="The retained reply."&&cancelled==1&&dismissed==1&&events==1);
assert(!fallback_unstarted_message(m,1)&&cancelled==1);return 0;}
'''.replace('FUNCTION',function)
  with tempfile.TemporaryDirectory() as folder:
   p=Path(folder);(p/'test.cpp').write_text(code);exe=p/('test.exe' if os.name=='nt' else 'test')
   args=[cc,'/nologo','/std:c++17','/EHsc',str(p/'test.cpp'),'/Fe:'+str(exe)] if Path(cc).stem.lower()=='cl' else [cc,'-std=c++17',str(p/'test.cpp'),'-o',str(exe)]
   build=subprocess.run(args,cwd=p,capture_output=True,text=True);self.assertEqual(build.returncode,0,build.stdout+build.stderr);subprocess.run([str(exe)],check=True)
