"""Exercise the production session transition before an asynchronous page arrives."""
import os,shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

class RecorderIdentity(unittest.TestCase):
 def test_new_session_discards_only_stale_page_and_same_session_keeps_live_words(self):
  cc=shutil.which('cc') or shutil.which('gcc');cl=shutil.which('cl') if not cc else None
  if not cc and not cl:self.skipTest('Native compiler unavailable')
  source=(ROOT/'firmware/overlay/esp32/components/muse/muse_memory.c').read_text()
  start=source.index('static void recorder_identity(');end=source.index('\n}',start)+2
  code=r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define strlcpy host_strlcpy
static size_t host_strlcpy(char *d,const char *s,size_t n){if(n)snprintf(d,n,"%s",s);return strlen(s);}
static struct {char id[33],text[1025];unsigned page,pages,page_version,seconds,lines;int active;} s_recorder;
FUNCTION
int main(void){
 strcpy(s_recorder.id,"rec-000001-abcdef01");strcpy(s_recorder.text,"Old session words");
 s_recorder.page=4;s_recorder.pages=9;s_recorder.page_version=12;
 s_recorder.active=1;s_recorder.seconds=7;s_recorder.lines=2;
 recorder_identity("rec-000002-abcdef02");
 assert(!s_recorder.text[0]&&s_recorder.page==0&&s_recorder.pages==1&&s_recorder.page_version==13);
 assert(s_recorder.active&&s_recorder.seconds==7&&s_recorder.lines==2);
 strcpy(s_recorder.text,"New session words");recorder_identity("rec-000002-abcdef02");
 assert(!strcmp(s_recorder.text,"New session words")&&s_recorder.page_version==13);
 return 0;
}
'''.replace('FUNCTION',source[start:end])
  with tempfile.TemporaryDirectory() as folder:
   p=Path(folder);file=p/'identity.c';file.write_text(code);exe=p/('identity.exe' if os.name=='nt' else 'identity')
   args=[cl,'/nologo','/std:c11',str(file),'/Fe:'+str(exe)] if cl else [cc,'-std=c11','-Wall','-Wextra','-Werror',str(file),'-o',str(exe)]
   result=subprocess.run(args,cwd=p,capture_output=True,text=True)
   self.assertEqual(result.returncode,0,result.stdout+result.stderr)
   subprocess.run([str(exe)],check=True)
