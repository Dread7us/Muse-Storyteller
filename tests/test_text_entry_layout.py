"""Check the production short-screen form geometry with a native compiler."""
from pathlib import Path
import shutil,subprocess,tempfile,unittest

SOURCE=Path(__file__).resolve().parents[1]/'firmware/overlay/esp32/components/muse'

class TextEntryLayout(unittest.TestCase):
 def test_fields_and_keyboard_fit_short_flat_screens(self):
  compiler=shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
  msvc=shutil.which('cl') if not compiler else None
  if not compiler and not msvc:self.skipTest('A native C compiler is required.')
  with tempfile.TemporaryDirectory() as temp:
   root=Path(temp);source=root/'layout.c';exe=root/('layout.exe' if msvc else 'layout')
   source.write_text(r'''
#include <assert.h>
#include "muse_text_entry_layout.h"
int main(void){
 for(int w=240;w<=640;w+=8)for(int h=200;h<=320;h+=8){
  assert(muse_text_entry_compact(w,h,false));
  muse_text_entry_layout_t r=muse_text_entry_layout(w,h);
  assert(r.title_y>=0&&r.field_y>=32&&r.field_y+r.field_h<r.keyboard_y);
  assert(r.field_w<=w-16&&r.field_w-r.show_w-8>=150);
  assert(r.keyboard_h>=100&&r.keyboard_y+r.keyboard_h<=h-8);
 }
 assert(!muse_text_entry_compact(320,240,true));
 assert(!muse_text_entry_compact(320,466,false));
 return 0;
}
''',encoding='utf8')
   cmd=([msvc,'/nologo','/std:c11',f'/I{SOURCE}',str(source),f'/Fe:{exe}'] if msvc else [compiler,'-std=c11','-I',str(SOURCE),str(source),'-o',str(exe)])
   result=subprocess.run(cmd,cwd=root,capture_output=True,text=True)
   self.assertEqual(result.returncode,0,result.stdout+result.stderr)
   subprocess.run([str(exe)],check=True,capture_output=True)
