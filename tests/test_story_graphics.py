"""Exercise production story detection, byte cues and bounded offline rendering."""
from pathlib import Path
import os,shutil,subprocess,tempfile,unittest
ROOT=Path(__file__).resolve().parents[1]/'firmware/overlay/esp32/components/muse'
HARNESS=r'''
#include "muse_story_graphics.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
 assert(argc==2);
 if(!strcmp(argv[1],"detection")){
  assert(muse_story_requested("Tell me a brand-new SCP story."));
  assert(muse_story_requested("A BEDTIME tale, please"));
  assert(!muse_story_requested("What is the history of the library?"));
  assert(muse_story_requested("Awesome, thank you. Now tell me a creepy pasta."));
  assert(muse_story_requested("Tell me a scary creep pasta."));
  assert(muse_story_requested("You forgot the background art. Restart with the art."));
  assert(!muse_story_requested("What is state of the art speech recognition?"));
  assert(!muse_story_requested("Read my emails"));assert(!muse_story_requested(NULL));
 }else if(!strcmp(argv[1],"plan")){
  char text[8193];strcpy(text,"# The Blue Lantern\n\n");
  while(strlen(text)<7500)strcat(text,"A girl carried a blue lantern into the forest beside a river.\n\n");
  muse_story_plan p;muse_story_plan_build(&p,text);
  assert(!strcmp(p.title,"The Blue Lantern"));assert(p.count==4&&p.bytes==strlen(text));
  assert(p.cues[0]==0);for(unsigned i=1;i<p.count;i++){assert(p.cues[i]>=p.cues[i-1]);assert(p.cues[i]<p.bytes);}
  for(unsigned i=0;i<p.count;i++)assert(muse_story_scene_at(&p,p.cues[i])==i);
  assert(muse_story_scene_at(&p,p.bytes)==3);
 }else if(!strcmp(argv[1],"utf8")){
  const char *text="# A lantern\n\nThe girl said \xe2\x80\x9chello\xe2\x80\x9d beside a river.\n\nThey walked home beneath the moon.";
  muse_story_plan p;muse_story_plan_build(&p,text);for(unsigned i=0;i<p.count;i++)assert(((unsigned char)text[p.cues[i]]&0xc0)!=0x80);
 }else if(!strcmp(argv[1],"cover_setting")){
  muse_story_plan p;muse_story_plan_build(&p,"# The Blue Lantern\n\nA girl walked in a moonlit forest full of trees.\n\nA distant ship sailed the sea by an island.");
  assert(p.scenes[0].kind==MUSE_ART_FOREST&&p.scenes[0].night);
  muse_story_plan_build(&p,"Title: The Blue Lantern\n\nA girl walked beside the river.");
  assert(!strcmp(p.title,"The Blue Lantern"));
 }else if(!strcmp(argv[1],"render_bounds")){
  unsigned n=320*180;uint16_t *raw=malloc((n+2)*2);assert(raw);raw[0]=0xa55a;raw[n+1]=0x5aa5;
  for(unsigned k=0;k<10;k++){
   muse_story_scene s={.seed=1234,.flags=3,.kind=(uint8_t)k,.night=1};
   memset(raw+1,0,n*2);muse_story_render(raw+1,320,180,&s,0);
   assert(raw[0]==0xa55a&&raw[n+1]==0x5aa5);unsigned colors=0;for(unsigned i=1;i<n;i++)colors+=raw[i]!=raw[i+1];assert(colors>100);
  }free(raw);
 }else assert(0);return 0;
}
'''
class StoryGraphics(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  cls.tmp=tempfile.TemporaryDirectory();cls.addClassCleanup(cls.tmp.cleanup)
  src=Path(cls.tmp.name)/'story.c';src.write_text(HARNESS);cls.exe=src.with_suffix('.exe' if os.name=='nt' else '')
  cc=shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
  if cc:args=[cc,'-std=c11','-I',str(ROOT),str(src),str(ROOT/'muse_story_graphics.c'),'-o',str(cls.exe)]
  elif shutil.which('cl'):args=['cl','/nologo','/std:c11','/utf-8','/I'+str(ROOT),str(src),str(ROOT/'muse_story_graphics.c'),'/Fe:'+str(cls.exe)]
  else:raise unittest.SkipTest('C compiler required')
  subprocess.run(args,cwd=cls.tmp.name,check=True,capture_output=True)
 def case(self,name):subprocess.run([str(self.exe),name],check=True,capture_output=True)
 def test_story_requests_do_not_match_unrelated_history(self):self.case('detection')
 def test_four_images_never_limit_story_paragraphs_and_scene_cues_remain_original_bytes(self):self.case('plan')
 def test_cues_do_not_split_unicode(self):self.case('utf8')
 def test_cover_matches_opening_rather_than_unrelated_ending(self):self.case('cover_setting')
 def test_all_ten_local_themes_render_without_writing_outside_the_surface(self):self.case('render_bounds')
