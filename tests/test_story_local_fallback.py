"""Run the production local frame/publish functions with allocation failures.

No transport implementation is linked: this path must work without network/DMA.
"""
import re,shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]/'firmware/overlay/esp32'

def function(source,name):
    match=re.search(r'^(?:static )?(?:bool|void) '+name+r'\(',source,re.M)
    assert match,name
    start=source.index('{',match.start());depth=0
    for end in range(start,len(source)):
        if source[end]=='{':depth+=1
        elif source[end]=='}':
            depth-=1
            if not depth:return source[match.start():end+1]
    raise AssertionError(name)

HARNESS=r'''
#include "muse_story.h"
#include "muse_story_graphics.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define CAPS 3
#define PIXELS (MUSE_STORY_WIDTH*MUSE_STORY_HEIGHT)
#define LOCK() do{}while(0)
#define UNLOCK() do{}while(0)
#define ESP_LOGI(tag,fmt,...) ((void)printf(fmt,__VA_ARGS__))
static bool s_started,fail_alloc,space=true;
static int s_lock=1,mode=2;static unsigned allocated,rendered;
static struct {uint32_t generation,revision;bool requested;char *text;char job[25];size_t seek;bool pending;muse_story_frame frame;unsigned shown,phase;} s;
static void *heap_caps_malloc(size_t n,unsigned caps){assert(caps==CAPS);allocated++;return fail_alloc?NULL:malloc(n);}
static void *heap_caps_calloc(size_t n,size_t z,unsigned caps){assert(caps==CAPS);allocated++;return fail_alloc?NULL:calloc(n,z);}
static bool room(size_t bytes){(void)bytes;return space;}
static int muse_settings_story_art(void){return mode;}
static int64_t clock_us;
static int64_t esp_timer_get_time(void){clock_us+=1000;return clock_us;}
static bool network_room,task_ok=true;static unsigned worker_starts;
#define pdPASS 1
static bool transport_room(void){return network_room;}
static bool audio_first(void){return true;}
static void worker(void *arg){(void)arg;}
static int xTaskCreateWithCaps(void(*fn)(void*),const char *name,unsigned stack,void *arg,int priority,void *handle,unsigned caps){(void)fn;(void)name;(void)stack;(void)priority;(void)handle;assert(caps==CAPS);worker_starts++;if(task_ok)free(arg);return task_ok;}
static size_t strlcpy(char *out,const char *in,size_t cap){size_t n=strlen(in);if(cap){size_t k=n<cap-1?n:cap-1;memcpy(out,in,k);out[k]=0;}return n;}
static bool decode(const unsigned char *jpeg,size_t n,uint16_t *pixels){(void)jpeg;(void)n;(void)pixels;assert(0);return false;}
'''
MAIN=r'''
int main(int argc,char **argv){
 assert(argc==2);muse_story_frame out={0};
 s.generation=1;s.revision=1;s.requested=true;
 s.text="# The blue lantern\n\nA girl crossed a quiet river beside the forest.\n\nA castle stood beyond the bridge.\n\nAt dawn a mountain village welcomed her.\n\nA boat passed the house by the sea.";
 if(!strcmp(argv[1],"worker_retry")){
  strlcpy(s.job,"1234567890abcdef12345678",sizeof(s.job));
  assert(muse_story_take_frame(&out)&&out.pixels&&!s_started&&!worker_starts);free(out.pixels);
  network_room=true;clock_us+=3000000;
  assert(!muse_story_take_frame(&out)&&s_started&&worker_starts==1);
  clock_us+=3000000;assert(!muse_story_take_frame(&out)&&worker_starts==1);
 }else if(!strcmp(argv[1],"worker_oom")){
  strlcpy(s.job,"1234567890abcdef12345678",sizeof(s.job));network_room=true;fail_alloc=true;
  assert(!muse_story_take_frame(&out)&&!s_started&&!worker_starts);
  fail_alloc=false;clock_us+=3000000;
  assert(!muse_story_take_frame(&out)&&s_started&&worker_starts==1);
 }else if(!strcmp(argv[1],"long_text")){
  char *input=malloc(10001);assert(input);memset(input,'a',10000);input[10000]=0;
  s.text=calloc(8193,1);assert(s.text);
  memcpy(input+8191,"\xe2\x80\x94",3);
  muse_story_text(input);assert(strlen(s.text)==8191&&s.revision==2);
  muse_story_text(input);assert(s.revision==2);
  assert(muse_story_take_frame(&out)&&out.pixels);free(out.pixels);
  free(input);free(s.text);
 }else if(!strcmp(argv[1],"local")){
  assert(muse_story_take_frame(&out)&&out.pixels&&!out.native&&out.generation==1);free(out.pixels);
  unsigned count=allocated;assert(!muse_story_take_frame(&out));assert(allocated==count);
 }else if(!strcmp(argv[1],"scene")){
  assert(muse_story_take_frame(&out));unsigned first=out.scene;free(out.pixels);
  muse_story_plan plan;muse_story_plan_build(&plan,s.text);assert(plan.count>1);s.seek=plan.cues[1];
  assert(muse_story_take_frame(&out)&&out.scene!=first);free(out.pixels);
 }else if(!strcmp(argv[1],"inactive")){
  s.requested=false;assert(!muse_story_take_frame(&out)&&!allocated);
  s.requested=true;mode=0;assert(!muse_story_take_frame(&out)&&!allocated);
 }else if(!strcmp(argv[1],"oom")){
  fail_alloc=true;assert(!muse_story_take_frame(&out));fail_alloc=false;
  assert(muse_story_take_frame(&out)&&out.pixels);free(out.pixels);
 }else if(!strcmp(argv[1],"reserve")){
  space=false;assert(!muse_story_take_frame(&out));space=true;
  assert(muse_story_take_frame(&out)&&out.pixels);free(out.pixels);
 }else if(!strcmp(argv[1],"worker")){
  s_started=true;s.pending=true;s.frame.native=true;s.frame.generation=7;
  assert(muse_story_take_frame(&out)&&out.native&&out.generation==7&&!allocated);
 }else if(!strcmp(argv[1],"clear")){
  assert(muse_story_take_frame(&out));free(out.pixels);
  s.requested=false;s.generation++;s.pending=true;s.frame=(muse_story_frame){0};s.frame.generation=s.generation;
  assert(muse_story_take_frame(&out)&&!out.pixels&&out.generation==2);
 }else assert(0);
 assert(!rendered);return 0;
}
'''

class LocalStoryFallback(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  cc=shutil.which('cc') or shutil.which('gcc') or shutil.which('clang');cl=shutil.which('cl') if not cc else None
  if not cc and not cl:raise unittest.SkipTest('Native C compiler unavailable')
  cls.temp=tempfile.TemporaryDirectory();cls.addClassCleanup(cls.temp.cleanup)
  source=(ROOT/'main/muse_story.c').read_text(encoding='utf8')
  code=HARNESS+'\n'+'\n'.join(function(source,n) for n in ('publish','muse_story_text','worker_start','local_frame','muse_story_take_frame'))+'\n'+MAIN
  path=Path(cls.temp.name)/'fallback.c';path.write_text(code);cls.exe=path.with_suffix('.exe' if cl else '')
  includes=ROOT/'components/muse';graphics=includes/'muse_story_graphics.c'
  args=[cl,'/nologo','/std:c11','/W4','/WX','/I'+str(includes),str(path),str(graphics),'/Fe:'+str(cls.exe)] if cl else [cc,'-std=c11','-Wall','-Wextra','-Werror','-I',str(includes),str(path),str(graphics),'-lm','-o',str(cls.exe)]
  result=subprocess.run(args,cwd=cls.temp.name,capture_output=True,text=True)
  if result.returncode:raise RuntimeError(result.stdout+result.stderr)
 def run_case(self,name):subprocess.run([str(self.exe),name],check=True,capture_output=True)
 def test_local_frame_needs_no_transport_and_unchanged_frames_do_no_work(self):self.run_case('local')
 def test_scene_progression_publishes_the_new_scene(self):self.run_case('scene')
 def test_disabled_and_inactive_art_allocates_nothing(self):self.run_case('inactive')
 def test_allocation_failure_recovers_without_a_partial_frame(self):self.run_case('oom')
 def test_existing_psram_reserve_is_preserved_and_retried(self):self.run_case('reserve')
 def test_worker_frames_keep_their_native_identity(self):self.run_case('worker')
 def test_clear_removes_a_previous_image(self):self.run_case('clear')

 def test_oversized_story_keeps_a_valid_unicode_local_illustration_prefix(self):self.run_case('long_text')
 def test_native_worker_retries_after_memory_admission_without_duplicate_tasks(self):self.run_case('worker_retry')
 def test_missing_worker_buffer_preserves_local_fallback_and_retries_later(self):self.run_case('worker_oom')
