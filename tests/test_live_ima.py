"""Cross-language production IMA packets, including predictor continuity/retry."""
import base64,math,os,shutil,struct,subprocess,sys,tempfile,unittest,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'module/runtime'))
try:
 import audioop
 import muse_live_audio as live
except ImportError:live=None
@unittest.skipIf(live is None,'Module Python audioop required')
class ImaPackets(unittest.TestCase):
 def test_real_sdk_encoder_matches_module_decode_and_independent_replay(self):
  headers=ROOT/'firmware/overlay/esp32/components/muse'
  code=r"""
  #include <stdio.h>
  #include <stdint.h>
  #include <assert.h>
  #include "muse_adpcm.h"
  #include "muse_live_codec.h"
  #ifdef _WIN32
  #include <io.h>
  #include <fcntl.h>
  #endif
  int main(void){
   #ifdef _WIN32
   _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
   #endif
   muse_adpcm_t encoder={0};int16_t pcm[2560],decoded[2560];uint8_t wire[1284];
   const unsigned lengths[]={2560,1280,640};
   assert(muse_live_request_codec_crc(7,2560,60,0,0,"ima16","test")==EXPECTEDu);
   for(unsigned k=0;k<3;k++){
    unsigned n=lengths[k];assert(fread(pcm,2,n,stdin)==n);
    wire[0]=(uint8_t)encoder.pred;wire[1]=(uint8_t)(encoder.pred>>8);wire[2]=(uint8_t)encoder.index;wire[3]=0;
    muse_adpcm_t decoder=encoder;muse_adpcm_encode_block(&encoder,pcm,n,wire+4);
    muse_adpcm_decode_block(&decoder,wire+4,n,decoded);
    assert(decoder.pred==encoder.pred&&decoder.index==encoder.index);
    fwrite(wire,1,4+n/2,stdout);fwrite(decoded,2,n,stdout);
   }
   return 0;
  }
  """.replace('EXPECTED',str(zlib.crc32(b'7:2560:60:0:0:ima16:test')))
  lengths=(2560,1280,640)
  source=b''.join(struct.pack('<h',int(5500*math.sin(i*.13)+1900*math.sin(i*.037))) for i in range(sum(lengths)))
  with tempfile.TemporaryDirectory() as d:
   src=Path(d)/'ima.c';src.write_text(code);out=Path(d)/('ima.exe' if os.name=='nt' else 'ima')
   cc=shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
   sources=[str(src),str(headers/'muse_adpcm.c')]
   if cc:cmd=[cc,'-std=c11','-I'+str(headers),*sources,'-o',str(out)]
   elif shutil.which('cl'):cmd=['cl','/nologo','/std:c11','/I'+str(headers),*sources,'/Fe:'+str(out)]
   else:self.skipTest('C compiler required')
   r=subprocess.run(cmd,cwd=d,capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stdout+r.stderr)
   r=subprocess.run([str(out)],input=source,capture_output=True,timeout=10);self.assertEqual(r.returncode,0,r.stderr)
  cursor=source_cursor=0
  for n in lengths:
   raw=r.stdout[cursor:cursor+4+n//2];cursor+=4+n//2
   expected=r.stdout[cursor:cursor+2*n];cursor+=2*n
   encoded=base64.b64encode(raw).decode();crc=zlib.crc32(raw)
   decoded=live.decode_ima_block(encoded,crc,n)
   self.assertEqual(decoded,expected)
   self.assertEqual(live.decode_ima_block(encoded,crc,n),decoded)
   original=source[source_cursor:source_cursor+2*n];source_cursor+=2*n
   delta=audioop.add(original,audioop.mul(decoded,2,-1),2)
   self.assertLess(audioop.rms(delta,2),160)
   with self.assertRaises(ValueError):live.decode_ima_block(encoded,crc^1,n)
   with self.assertRaises(ValueError):live.decode_ima_block(encoded,crc,n-2)
   invalid=raw[:2]+bytes((89,0))+raw[4:]
   with self.assertRaises(ValueError):live.decode_ima_block(base64.b64encode(invalid).decode(),zlib.crc32(invalid),n)
  self.assertEqual(cursor,len(r.stdout))
