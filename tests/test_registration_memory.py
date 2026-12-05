"""Compile the actual registration allocator for PSRAM and ordinary boards."""
import os,shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class RegistrationMemory(unittest.TestCase):
 def test_reconnect_buffer_does_not_consume_the_protected_dma_pool(self):
  cc=shutil.which('cl') or shutil.which('c++')
  if not cc:self.skipTest('Native compiler unavailable')
  source=(ROOT/'firmware/overlay/esp32/main/noise_control.cpp').read_text()
  function=source[source.index('static char *session_buffer(size_t size) {'):source.index('static char *build_register_json(')]
  body=r'''
#include <cassert>
#include <cstddef>
#include <cstring>
static constexpr int MALLOC_CAP_SPIRAM=1,MALLOC_CAP_8BIT=2;
static char external[8192],internal[8192];static unsigned external_calls=0,internal_calls=0;static bool external_fails=false;
static void *heap_caps_malloc(size_t n,int caps){assert(n>0&&n<=8192&&caps==3);external_calls++;return external_fails?nullptr:external;}
static void *ordinary_malloc(size_t n){assert(n>0&&n<=8192);internal_calls++;return internal;}
#define malloc ordinary_malloc
FUNCTION
#undef malloc
int main(){char *p=session_buffer(4096);assert(p);strcpy(p,"registration bytes stay unchanged");assert(!strcmp(p,"registration bytes stay unchanged"));
#if CONFIG_MUSE_ENABLED && CONFIG_SPIRAM
assert(p==external&&external_calls==1&&!internal_calls);
assert(session_buffer(8192)==external);assert(!strcmp(session_string_copy("opaque-fixture"),"opaque-fixture"));
external_fails=true;assert(!session_buffer(4096));assert(!session_string_copy("opaque-fixture"));assert(external_calls==5&&!internal_calls);
#else
assert(p==internal&&internal_calls==1&&!external_calls);
assert(!strcmp(session_string_copy("opaque-fixture"),"opaque-fixture"));
#endif
return 0;}
'''.replace('FUNCTION',function)
  with tempfile.TemporaryDirectory() as folder:
   p=Path(folder)
   for muse,psram in ((1,1),(1,0),(0,1)):
    (p/'test.cpp').write_text('#define CONFIG_MUSE_ENABLED %d\n#define CONFIG_SPIRAM %d\n'%(muse,psram)+body)
    exe=p/('test.exe' if os.name=='nt' else 'test')
    args=[cc,'/nologo','/std:c++17','/EHsc',str(p/'test.cpp'),'/Fe:'+str(exe)] if Path(cc).stem.lower()=='cl' else [cc,'-std=c++17',str(p/'test.cpp'),'-o',str(exe)]
    build=subprocess.run(args,cwd=p,capture_output=True,text=True);self.assertEqual(build.returncode,0,build.stdout+build.stderr);subprocess.run([str(exe)],check=True)
