"""Guard the caption call against the installed LVGL attributes-pointer ABI."""
import os,shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

class CaptionMeasurement(unittest.TestCase):
 def test_width_measurement_supplies_live_initialized_layout_attributes(self):
  cc=shutil.which('cc') or shutil.which('gcc');cl=shutil.which('cl') if not cc else None
  if not cc and not cl:self.skipTest('Native compiler unavailable')
  text=(ROOT/'firmware/overlay/esp32/components/muse/muse_reader_visibility_ui.inc').read_text()
  start=text.index('static int32_t conversation_caption_width(');end=text.index('\n}',start)+2
  code=r'''
#include <stdint.h>
#include <stddef.h>
#include <assert.h>
typedef struct {int letter_space,text_flags,max_width;} lv_text_attributes_t;
static const int lv_font_montserrat_14=14;
static unsigned calls;
static int32_t lv_text_get_width(const char *text,uint32_t n,const int *font,const lv_text_attributes_t *attributes){
 assert(text&&font==&lv_font_montserrat_14&&attributes);
 assert(!attributes->letter_space&&!attributes->text_flags&&!attributes->max_width);
 calls++;return (int32_t)n*7;
}
FUNCTION
int main(void){assert(conversation_caption_width("Words",5)==35);assert(conversation_caption_width("",0)==0);assert(calls==2);return 0;}
'''.replace('FUNCTION',text[start:end])
  with tempfile.TemporaryDirectory() as folder:
   p=Path(folder);source=p/'caption.c';source.write_text(code);exe=p/('caption.exe' if os.name=='nt' else 'caption')
   args=[cl,'/nologo','/std:c11',str(source),'/Fe:'+str(exe)] if cl else [cc,'-std=c11','-Wall','-Wextra','-Werror',str(source),'-o',str(exe)]
   result=subprocess.run(args,cwd=p,capture_output=True,text=True)
   self.assertEqual(result.returncode,0,result.stdout+result.stderr)
   subprocess.run([str(exe)],check=True)
