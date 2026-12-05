"""Production bounded output pipeline: lost ACKs, capture and flush fences."""
import os,shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

class LiveWindow(unittest.TestCase):
    def test_output_pipeline_and_exact_capture_flush_recovery(self):
        code=r'''
        #include <assert.h>
        #include <stdio.h>
        #include "muse_live_window.h"
        int main(void){
          muse_live_window_t w={0};bool cap=false,flush=false;unsigned retry=999;
          assert(muse_live_window_reserve(&w,true,false,false,0)==0);
          assert(!muse_live_window_can_send(&w,false,false));
          assert(muse_live_window_ack(&w,1,&cap,&flush)==-1);
          assert(muse_live_window_nack(&w,1,&retry)==1&&retry==0&&w.count==1);
          assert(muse_live_window_ack(&w,0,&cap,&flush)==1&&cap&&!flush&&!w.count);
          assert(muse_live_window_ack(&w,0,&cap,&flush)==0);
          int a=muse_live_window_reserve(&w,false,false,true,10);
          int b=muse_live_window_reserve(&w,false,false,true,20);
          assert(a!=b&&w.count==2&&!muse_live_window_can_send(&w,false,false));
          assert(muse_live_window_output_pending(&w));
          /* ACK of the second output commits both; no microphone is skipped. */
          assert(muse_live_window_ack(&w,2,&cap,&flush)==1&&!cap&&!w.count);
          assert(muse_live_window_ack(&w,1,&cap,&flush)==0);
          a=muse_live_window_reserve(&w,false,false,true,30);
          b=muse_live_window_reserve(&w,false,false,true,40);
          assert(muse_live_window_nack(&w,4,&retry)==1&&retry==4&&w.count==1);
          assert(muse_live_window_find(&w,4)==b&&muse_live_window_find(&w,3)<0);
          assert(muse_live_window_ack(&w,4,&cap,&flush)==1&&!w.count);
          a=muse_live_window_reserve(&w,false,false,true,50);
          b=muse_live_window_reserve(&w,false,false,true,60);
          assert(muse_live_window_nack(&w,7,&retry)==0&&!w.count);
          a=muse_live_window_reserve(&w,false,true,false,70);
          assert(!muse_live_window_can_send(&w,false,false));
          assert(muse_live_window_nack(&w,8,&retry)==1&&retry==7&&w.count==1);
          assert(muse_live_window_ack(&w,7,&cap,&flush)==1&&flush&&!w.count);
          assert(!muse_live_window_output_pending(&w));
          /* Ring reuse never changes a pending packet's identity. */
          for(unsigned i=0;i<100;i++){
            unsigned first=w.next;
            a=muse_live_window_reserve(&w,false,false,true,i*2);
            b=muse_live_window_reserve(&w,false,false,true,i*2+1);
            assert(w.packet[a].seq==first&&w.packet[b].seq==first+1);
            assert(muse_live_window_ack(&w,first+1,&cap,&flush)==1&&!w.count);
          }
          assert(muse_live_window_nack(&w,w.next+1,&retry)==-1);
          /* With 145ms sends and 245ms ACKs, output must still meet a160ms
             producer clock. The sender cannot inspect ACKs while transmitting. */
          w=(muse_live_window_t){0};int64_t busy=0,last_delivery=0;
          int64_t ack_at[20];unsigned ack_seq[20],acks=0,read=0,sent=0;
          for(int64_t now=0;now<5000000;now+=1000){
            if(now<busy)continue;
            while(read<acks&&ack_at[read]<=now){
              assert(muse_live_window_ack(&w,ack_seq[read++],&cap,&flush)==1);
            }
            if(sent<20&&now>=(int64_t)sent*160000&&muse_live_window_can_send(&w,false,false)){
              a=muse_live_window_reserve(&w,false,false,true,now);
              ack_at[acks]=now+245000;ack_seq[acks++]=w.packet[a].seq;
              busy=now+145000;last_delivery=busy;++sent;
            }
          }
          assert(sent==20&&read==20&&!w.count&&last_delivery<=3200000);
          puts("ok");
        }
        '''
        with tempfile.TemporaryDirectory() as folder:
            src=Path(folder)/'window.c';src.write_text(code)
            out=Path(folder)/('window.exe' if os.name=='nt' else 'window')
            include=ROOT/'firmware/overlay/esp32/components/muse'
            cc=shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
            if cc:cmd=[cc,'-std=c11','-I'+str(include),str(src),'-o',str(out)]
            elif shutil.which('cl'):cmd=['cl','/nologo','/std:c11','/I'+str(include),str(src),'/Fe:'+str(out)]
            else:self.skipTest('Native C compiler required')
            r=subprocess.run(cmd,cwd=folder,capture_output=True,text=True)
            self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            r=subprocess.run([str(out)],capture_output=True,text=True,timeout=10)
            self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            self.assertEqual(r.stdout.strip(),'ok')
