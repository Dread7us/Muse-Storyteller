"""Exercise the production permission-to-speak state gate without a display."""
import shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]/'firmware/overlay/esp32/components/muse'
HARNESS=r'''
#include "muse_transcribe_cue.h"
#include <assert.h>
#include <string.h>
int main(int argc,char **argv){
 assert(argc==2);
 muse_transcribe_cue_input_t x={0};x.module_ready=true;
 if(!strcmp(argv[1],"permission")){
   for(unsigned mask=0;mask<16;mask++){
     x.recording=(mask&1)!=0;x.capture_live=(mask&2)!=0;x.fresh=(mask&4)!=0;x.module_ready=(mask&8)!=0;
     assert((muse_transcribe_cue(x)==MUSE_CUE_LISTENING)==(mask==15));
   }
 }else if(!strcmp(argv[1],"starting")){
   x.starting=true;x.recording=true;x.capture_live=true;x.fresh=true;
   assert(muse_transcribe_cue(x)==MUSE_CUE_STARTING);
   x.module_ready=false;assert(muse_transcribe_cue(x)==MUSE_CUE_MODULE);
 }else if(!strcmp(argv[1],"saving")){
   x.recording=true;x.capture_live=true;x.fresh=true;x.saving=true;
   assert(muse_transcribe_cue(x)==MUSE_CUE_SAVING);
 }else if(!strcmp(argv[1],"output")){
   x.reading=true;x.recording=true;x.capture_live=true;x.fresh=true;
   assert(muse_transcribe_cue(x)==MUSE_CUE_SPEAKING);
   x.preparing=true;assert(muse_transcribe_cue(x)==MUSE_CUE_PREPARING);
   x.paused=true;assert(muse_transcribe_cue(x)==MUSE_CUE_PAUSED);
 }else if(!strcmp(argv[1],"stale")){
   x.recording=true;x.capture_live=true;assert(muse_transcribe_cue(x)==MUSE_CUE_MIC_CHECK);
   x.fresh=true;x.capture_live=false;assert(muse_transcribe_cue(x)==MUSE_CUE_MIC_CHECK);
 }else if(!strcmp(argv[1],"idle")){
   x.capture_live=true;x.fresh=true;assert(muse_transcribe_cue(x)==MUSE_CUE_READY);
   x.has_text=true;assert(muse_transcribe_cue(x)==MUSE_CUE_SAVED);
   x.polishing=true;assert(muse_transcribe_cue(x)==MUSE_CUE_POLISHING);
   x.error=true;assert(muse_transcribe_cue(x)==MUSE_CUE_ERROR);
 }else if(!strcmp(argv[1],"wifi")){
   x.wifi=true;x.recording=true;x.capture_live=true;x.fresh=true;
   assert(muse_transcribe_cue(x)==MUSE_CUE_WIFI);
 }else if(!strcmp(argv[1],"touch")){
   for(unsigned cue=0;cue<=MUSE_CUE_ERROR;cue++){
     unsigned action=muse_transcribe_cue_action((muse_transcribe_cue_t)cue);
     assert(action==(cue==MUSE_CUE_READY||cue==MUSE_CUE_SAVED?1u:cue==MUSE_CUE_LISTENING?2u:0u));
   }
 }else if(!strcmp(argv[1],"level")){
   assert(muse_transcribe_input_level(false,-10.f)==0);
   assert(muse_transcribe_input_level(true,-80.f)==0);
   assert(muse_transcribe_input_level(true,-65.f)==0);
   assert(muse_transcribe_input_level(true,-40.f)>40);
   assert(muse_transcribe_input_level(true,-40.f)<50);
   assert(muse_transcribe_input_level(true,-10.f)==100);
   assert(muse_transcribe_input_level(true,0.f)==100);
   unsigned last=0;for(int db=-64;db<=0;db++){unsigned n=muse_transcribe_input_level(true,(float)db);assert(n>=last&&n<=100);last=n;}
 }else assert(0);
 return 0;
}
'''
class TranscribeCue(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  cc=shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
  cl=shutil.which('cl') if not cc else None
  if not cc and not cl:raise unittest.SkipTest('Native C compiler unavailable')
  cls.temp=tempfile.TemporaryDirectory();cls.addClassCleanup(cls.temp.cleanup)
  source=Path(cls.temp.name)/'cue.c';source.write_text(HARNESS);cls.exe=source.with_suffix('.exe' if cl else '')
  args=[cl,'/nologo','/std:c11','/W4','/WX','/I'+str(ROOT),str(source),'/Fe:'+str(cls.exe)] if cl else [cc,'-std=c11','-Wall','-Wextra','-Werror','-I',str(ROOT),str(source),'-o',str(cls.exe)]
  subprocess.run(args,cwd=cls.temp.name,check=True,capture_output=True)
 def run_case(self,name):subprocess.run([str(self.exe),name],check=True,capture_output=True)
 def test_only_confirmed_fresh_capture_allows_speech(self):self.run_case('permission')
 def test_cached_capture_cannot_skip_starting(self):self.run_case('starting')
 def test_stop_request_removes_permission_immediately(self):self.run_case('saving')
 def test_readback_and_pause_never_claim_to_be_listening(self):self.run_case('output')
 def test_missing_or_stale_frames_request_a_mic_check(self):self.run_case('stale')
 def test_idle_level_monitor_is_not_a_recording(self):self.run_case('idle')
 def test_offline_handoff_does_not_claim_readiness(self):self.run_case('wifi')

 def test_header_actions_are_disabled_during_handoffs_saving_and_readback(self):self.run_case('touch')
 def test_input_level_is_bounded_monotonic_and_zero_without_live_capture(self):self.run_case('level')
