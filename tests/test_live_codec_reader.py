"""Real C compander and conversation updates, against synthetic PCM/text."""
from pathlib import Path
import os,shutil,subprocess,tempfile,unittest,struct,zlib
try:import audioop
except ImportError:audioop=None
ROOT=Path(__file__).resolve().parents[1]
class CodecReader(unittest.TestCase):
    def test_compander_all_samples_and_in_place_reader_updates(self):
        headers=ROOT/'firmware/overlay/esp32/components/muse'
        code=r'''
        #include <stdio.h>
        #include <assert.h>
        #include <string.h>
        #include "muse_live_codec.h"
        #include "muse_conversation_model.h"
        #ifdef _WIN32
        #include <io.h>
        #include <fcntl.h>
        #endif
        int main(void){
          #ifdef _WIN32
          _setmode(_fileno(stdout),_O_BINARY);
          #endif
          static muse_conversation_model_t model;
          assert(muse_conversation_model_add(&model,1,"The beginning"));unsigned user=model.ids[0];
          assert(muse_conversation_model_add(&model,0,"The reply"));unsigned muse=model.ids[1];
          assert(muse_conversation_model_update(&model,user,"The beginning and the full recognized sentence."));
          assert(model.count==2&&model.ids[1]==muse&&strstr(model.text,"Muse:\nThe reply"));
          assert(muse_conversation_model_update(&model,muse,"A longer complete reply with every word kept."));
          assert(strstr(model.text,"every word kept.")&&model.count==2);
          assert(!muse_conversation_model_update(&model,999,"missing"));
          for(unsigned i=0;i<100;i++)assert(muse_conversation_model_add(&model,i&1,"A complete recent message."));
          assert(model.count==64);
          for(int i=-32768;i<=32767;i++)putchar(muse_live_mulaw((int16_t)i));
          for(int i=0;i<256;i++){int16_t p=muse_live_unlaw((uint8_t)i);putchar(p&255);putchar((p>>8)&255);}
          return 0;
        }
        '''
        checks=['assert(muse_live_nack_retry(1,969,969));assert(muse_live_nack_retry(1,969,970));',
                'assert(!muse_live_nack_retry(0,969,969));assert(!muse_live_nack_retry(1,969,968));assert(!muse_live_nack_retry(1,969,971));']
        checks += [r'''
          assert(muse_live_nack_obsolete(1,10,9));assert(muse_live_nack_obsolete(0,10,10));
          assert(!muse_live_nack_obsolete(1,10,10));assert(!muse_live_nack_obsolete(1,10,11));
          assert(!muse_live_nack_obsolete(0,10,11));
          assert(MUSE_LIVE_TARGET_SAMPLES+2*2560<=16000);
          assert(muse_live_step_due(40000,160000,1280,1,0,0));
          assert(!muse_live_step_due(40000,160000,1280,0,0,0));
          assert(!muse_live_step_due(40000,160000,1280,1,MUSE_LIVE_TARGET_SAMPLES,0));
          assert(!muse_live_step_due(40000,160000,0,1,0,0));
          assert(!muse_live_step_due(40000,160000,1280,1,0,1));
          assert(muse_live_step_due(160000,160000,0,1,5120,1));
          /* A nominal 16 ms tick plus work must not stretch every interval. */
          int64_t deadline=0;unsigned steps=0;
          for(int64_t now=0;now<16000000;now+=17000){
            if(muse_live_step_due(now,deadline,0,1,0,1)){
              ++steps;deadline=muse_live_step_deadline(now,deadline,0);
            }
          }
          assert(steps==100);
          assert(muse_live_step_deadline(1000000,0,0)==1160000);
          assert(muse_live_step_deadline(40000,160000,1)==200000);
        ''']
        for seq,samples,volume,flush,capture,audio in [(0,0,60,0,1,''),(99999,1280,100,1,0,'+/8='),(969,640,6,0,1,'aW50ZWdyaXR5')]:
            expected=zlib.crc32(f'{seq}:{samples}:{volume}:{flush}:{capture}:mulaw16:{audio}'.encode())
            checks.append(f'assert(muse_live_request_crc({seq},{samples},{volume},{flush},{capture},"{audio}")=={expected}u);')
            for playing in (0,1):
                crc=4294967295
                expected=zlib.crc32(f'{seq}:1280:{playing}:{crc}:{audio}'.encode())
                checks.append(f'assert(muse_live_reply_crc({seq},1280,{playing},{crc}u,"{audio}")=={expected}u);')
                for buffered in (0,1280,5120,16000):
                    credit_crc=zlib.crc32(f'{seq}:{expected}:{buffered}'.encode())
                    checks.append(f'assert(muse_live_buffer_crc({seq},{expected}u,{buffered})=={credit_crc}u);')
        code=code.replace('static muse_conversation_model_t model;','\n'.join(checks)+'\nstatic muse_conversation_model_t model;')
        with tempfile.TemporaryDirectory() as directory:
            src=Path(directory)/'codec.c';src.write_text(code)
            out=Path(directory)/('codec.exe' if os.name=='nt' else 'codec')
            cc=shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
            sources=[str(src),str(headers/'muse_conversation_model.c')]
            if cc:cmd=[cc,'-std=c11','-I'+str(headers),*sources,'-o',str(out)]
            elif shutil.which('cl'):cmd=['cl','/nologo','/std:c11','/I'+str(headers),*sources,'/Fe:'+str(out)]
            else:self.skipTest('C compiler required')
            build=subprocess.run(cmd,cwd=directory,capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stdout+build.stderr)
            result=subprocess.run([str(out)],capture_output=True,timeout=10)
            self.assertEqual(result.returncode,0,result.stderr)
            self.assertEqual(len(result.stdout),66048)
            if audioop:
                raw=struct.pack('<65536h',*range(-32768,32768))
                self.assertEqual(result.stdout[:65536],audioop.lin2ulaw(raw,2))
                self.assertEqual(result.stdout[65536:],audioop.ulaw2lin(bytes(range(256)),2))
