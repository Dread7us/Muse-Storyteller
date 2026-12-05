"""Run upstream's synthetic lifecycle and interruption cases on the real core."""
from pathlib import Path
import os,re,shutil,subprocess,tempfile,unittest,math,struct
ROOT=Path(__file__).resolve().parents[1]
class NativeCallProtocol(unittest.TestCase):
    def test_live_uplink_batches_existing_audio_without_waiting_or_sending_after_end(self):
        source=(ROOT/'firmware/overlay/esp32/components/muse/muse_voice_call.cpp').read_text(encoding='utf8')
        function=source[source.index('static bool pump_ptt('):source.index('static bool pump_mic(')]
        code=r'''
        #include <cassert>
        #include <cstdint>
        #include <cstdio>
        #include <cstring>
        #include <string>
        #include <vector>
        #define MUSE_VC_TURN_ID_MAX 128
        #define LINES_PER_POLL 16
        #define UPLINK_BATCH_LINES 6
        #define MIC_PIECE 320
        #define QUIET_STEP_US 20000
        static char s_cancel[128],s_append[256],s_uplink_batch[1024];
        static int s_media_id=1;
        static bool ended,fail_send,end_after_send,s_talk=true,accepted,leftover;
        static uint32_t s_press=1;
        static bool input_done_for_press(uint32_t press){return press==s_press&&accepted;}
        static int16_t s_mic[320],s_quiet[320];
        static size_t s_mic_off,s_mic_len,left;
        static int64_t s_quiet_next_us;
        static uint32_t s_tail_left;
        static struct {int fill,line;} s_up;
        static struct {int64_t live_us;} s_call;
        static std::vector<std::string> packets;
        static bool muse_vc_json_escape(const char*,char*,size_t){return false;}
        static bool muse_session_call_send(int,const uint8_t *data,size_t n,bool){
            assert(!ended);if(fail_send)return false;
            packets.emplace_back(reinterpret_cast<const char*>(data),n);
            if(end_after_send)ended=true;return true;
        }
        static void muse_vc_call_activity(void*,int64_t){}
        static bool end_requested(){return ended;}
        static void muse_vc_uplink_discard(decltype(s_up)*u){u->fill=0;}
        static bool muse_vc_uplink_may_send(void*,int64_t,int64_t){return true;}
        static size_t mic_take(){size_t n=left<320?left:320;left-=n;return n;}
        static size_t muse_vc_uplink_push(decltype(s_up)*u,const int16_t*,size_t n,char *out,size_t *len){
            u->fill+=int(n);*len=0;
            if(u->fill>=640){u->fill-=640;if(leftover)++u->fill;*len=snprintf(out,256,"{\"n\":%d}\n",++u->line);}
            return n;
        }
        '''+function+r'''
        static void reset(){ended=fail_send=end_after_send=accepted=leftover=false;s_quiet_next_us=0;packets.clear();
            s_up={};s_mic_off=s_mic_len=left=0;}
        int main(){
          reset();left=1280;assert(pump_ptt(1000));
          assert(packets.size()==1 && packets[0]=="{\"n\":1}\n{\"n\":2}\n");
          reset();left=12800;assert(pump_ptt(1000));assert(packets.size()==3 && s_up.line==16);
          assert(pump_ptt(2000));assert(packets.size()==4 && s_up.line==20);
          std::string all;for(auto p:packets)all+=p;std::string expected;
          for(int i=1;i<=20;++i)expected+="{\"n\":"+std::to_string(i)+"}\n";
          assert(all==expected);
          reset();left=320;assert(pump_ptt(1000));assert(packets.empty());
          left=320;assert(pump_ptt(2000));assert(packets.size()==1);
          reset();left=12800;end_after_send=true;assert(pump_ptt(1000));assert(packets.size()==1);
          reset();left=1280;fail_send=true;assert(!pump_ptt(1000));assert(packets.empty());
          reset();left=1280;ended=true;assert(pump_ptt(1000));assert(packets.empty());
          reset();s_talk=false;accepted=true;s_tail_left=16000;left=0;
          assert(pump_ptt(100000));assert(packets.empty()&&s_tail_left==0);
          reset();s_talk=false;accepted=true;left=640;s_tail_left=16000;
          assert(pump_ptt(100000));assert(packets.size()==1&&s_tail_left==0);
          reset();s_talk=false;accepted=true;s_up.fill=320;s_tail_left=16000;
          assert(pump_ptt(100000));assert(packets.size()==1&&s_up.fill==0&&s_tail_left==0);
          reset();s_talk=false;accepted=true;leftover=true;s_up.fill=321;s_tail_left=16000;
          assert(pump_ptt(100000));assert(packets.size()==1&&s_up.fill==0&&s_tail_left==0);
          reset();s_talk=false;accepted=false;s_tail_left=16000;
          assert(pump_ptt(100000));assert(s_tail_left<16000&&s_tail_left>0);

        }
        '''
        with tempfile.TemporaryDirectory() as directory:
            file=Path(directory)/'uplink.cpp';file.write_text(code,encoding='utf8')
            out=Path(directory)/('uplink.exe' if os.name=='nt' else 'uplink')
            cc=shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
            if cc:command=[cc,'-std=c++17',str(file),'-o',str(out)]
            elif shutil.which('cl'):command=['cl','/nologo','/EHsc','/std:c++17',str(file),'/Fe:'+str(out)]
            else:self.skipTest('C++ compiler required')
            build=subprocess.run(command,cwd=directory,capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stdout+build.stderr)
            result=subprocess.run([str(out)],capture_output=True,text=True,timeout=10)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)

    def test_websocket_coalescing_preserves_wire_frames_and_write_failures(self):
        source=(ROOT/'firmware/overlay/esp32/components/muse/muse_chat_session.cpp').read_text(encoding='utf8')
        function=source[source.index('static bool ws_send_binary('):source.index('static bool ws_send_ping(')]
        code=r'''
        #include <cassert>
        #include <cstdint>
        #include <cstring>
        #include <vector>
        #include <algorithm>
        struct esp_tls_t {};
        static std::vector<uint8_t> wire;
        static unsigned writes,fail_at;
        static uint32_t esp_random(){return 0x12345678;}
        static bool write_all(esp_tls_t *,const void *p,size_t n){
            if(++writes==fail_at)return false;
            auto b=static_cast<const uint8_t *>(p);wire.insert(wire.end(),b,b+n);return true;
        }
        '''+function+r'''
        int main(){
          esp_tls_t tls;
          for(size_t n: {0u,1u,125u,126u,2630u,4096u,4097u,65535u,65536u}){
            std::vector<uint8_t> payload(n);
            for(size_t i=0;i<n;++i)payload[i]=(i*37+11)&255;
            std::vector<uint8_t> buffer(n+28,0xa5);
            if(n)memcpy(buffer.data()+14,payload.data(),n);
            wire.clear();writes=fail_at=0;
            assert(ws_send_binary(&tls,buffer.data()+14,n));
            assert(wire[0]==0x82 && (wire[1]&0x80));
            size_t at=2;uint64_t length=wire[1]&127;
            if(length==126){length=(wire[at]<<8)|wire[at+1];at+=2;}
            else if(length==127){length=0;for(int j=0;j<8;++j)length=(length<<8)|wire[at++];}
            assert(length==n && wire.size()==at+4+n);
            for(size_t i=0;i<n;++i)assert((wire[at+4+i]^wire[at+(i&3)])==payload[i]);
            assert(writes==1);
            for(size_t i=n+14;i<buffer.size();++i)assert(buffer[i]==0xa5);
            for(size_t i=0;i<14-at-4;++i)assert(buffer[i]==0xa5);
          }
          std::vector<uint8_t> payload(5028,42);
          for(unsigned failure: {1u}){
            wire.clear();writes=0;fail_at=failure;
            assert(!ws_send_binary(&tls,payload.data()+14,5000));
            assert(writes==failure);
          }
        }
        '''
        with tempfile.TemporaryDirectory() as directory:
            file=Path(directory)/'websocket.cpp';file.write_text(code,encoding='utf8')
            out=Path(directory)/('websocket.exe' if os.name=='nt' else 'websocket')
            cc=shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
            if cc:command=[cc,'-std=c++17',str(file),'-o',str(out)]
            elif shutil.which('cl'):command=['cl','/nologo','/EHsc','/std:c++17',str(file),'/Fe:'+str(out)]
            else:self.skipTest('C++ compiler required')
            build=subprocess.run(command,cwd=directory,capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stdout+build.stderr)
            result=subprocess.run([str(out)],capture_output=True,text=True,timeout=10)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)

    def test_native_end_signal_cannot_release_a_newer_microphone_press(self):
        source=(ROOT/'firmware/overlay/esp32/components/muse/muse_voice_call.cpp').read_text(encoding='utf8')
        function=re.search(r'static bool input_done_for_press\(uint32_t press\)\s*\{[^}]*\}',source)
        self.assertIsNotNone(function)
        code='#include <atomic>\n#include <cstdint>\n#include <cassert>\nstatic std::atomic<uint32_t> s_input_done_press{0};\n'+function.group(0)+'''
        int main(){
          assert(!input_done_for_press(0));assert(!input_done_for_press(1));
          for(uint32_t press: {1u,32767u,32768u,65536u,100000u}){
            s_input_done_press.store(press);assert(input_done_for_press(press));
            assert(!input_done_for_press(press+1));
            s_input_done_press.store(0);assert(!input_done_for_press(press));
          }
        }'''
        code=code.replace('#include <atomic>','#include <atomic>\n#include <initializer_list>')
        with tempfile.TemporaryDirectory() as directory:
            file=Path(directory)/'input.cpp';file.write_text(code,encoding='utf8');out=Path(directory)/('input.exe' if os.name=='nt' else 'input')
            cc=shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
            if cc:command=[cc,'-std=c++17',str(file),'-o',str(out)]
            elif shutil.which('cl'):command=['cl','/nologo','/EHsc','/std:c++17',str(file),'/Fe:'+str(out)]
            else:self.skipTest('C++ compiler required')
            build=subprocess.run(command,cwd=directory,capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stdout+build.stderr)
            result=subprocess.run([str(out)],capture_output=True,text=True,timeout=10)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)

    def test_turn_edges_wake_the_existing_stream_without_reconnecting(self):
        source=(ROOT/'firmware/overlay/esp32/components/muse/muse_chat_session.cpp').read_text(encoding='utf8')
        def function(name):
            match=re.search(r'extern "C" void '+name+r'\(void\)\s*\{[^}]*\}',source)
            self.assertIsNotNone(match,name)
            return match.group(0)
        # Execute the actual integration wrappers. The old wake->connect mapping
        # compiles too, but fails because CMD_CONNECT tears down a live stream.
        harness='''
        #include <cassert>
        enum {CMD_CONNECT=1,CMD_WAKE=2};
        static unsigned wakes, reconnects;
        static void post(int command,unsigned){
            if(command==CMD_WAKE)++wakes;else if(command==CMD_CONNECT)++reconnects;
        }
        '''+function('muse_hatch_chat_connect')+function('muse_session_call_wake')+'''
        int main(){for(int edge=0;edge<100;++edge)muse_session_call_wake();
                   assert(wakes==100 && reconnects==0);return 0;}
        '''
        with tempfile.TemporaryDirectory() as directory:
            file=Path(directory)/'wake.cpp';file.write_text(harness,encoding='utf8')
            out=Path(directory)/('wake.exe' if os.name=='nt' else 'wake')
            cc=shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
            if cc:command=[cc,'-std=c++17',str(file),'-o',str(out)]
            elif shutil.which('cl'):command=['cl','/nologo','/EHsc','/std:c++17',str(file),'/Fe:'+str(out)]
            else:self.skipTest('C++ compiler required')
            build=subprocess.run(command,cwd=directory,capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stdout+build.stderr)
            result=subprocess.run([str(out)],capture_output=True,text=True,timeout=10)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)

    def test_admission_cleanup_deadlines_reply_gates_and_resampling(self):
        with tempfile.TemporaryDirectory() as directory:
            out=Path(directory)/('call.exe' if os.name=='nt' else 'call')
            core=ROOT/'firmware/overlay/esp32/components/muse'
            sources=[str(ROOT/'tests/live_voice_core.c'),str(core/'muse_voice_call_core.c')]
            cc=shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
            if cc:command=[cc,'-std=c11','-I'+str(core),*sources,'-o',str(out)]
            elif shutil.which('cl'):command=['cl','/nologo','/std:c11','/I'+str(core),*sources,'/Fe:'+str(out)]
            else:self.skipTest('C compiler required')
            build=subprocess.run(command,cwd=directory,capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stdout+build.stderr)
            result=subprocess.run([str(out),'unit'],capture_output=True,text=True,timeout=10)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertEqual(result.stdout.strip(),'ok')
            # Execute the production resampler: reject aliased high-frequency
            # noise while preserving speech-band gain and exact packet continuity.
            def resample(data,piece):
                result=subprocess.run([str(out),'resample','24000','16000',str(piece)],
                                      input=data,capture_output=True,timeout=10)
                self.assertEqual(result.returncode,0,result.stderr)
                return result.stdout
            def tone(hz):
                return b''.join(struct.pack('<h',round(12000*math.sin(2*math.pi*hz*i/24000))) for i in range(24000))
            def rms(data):
                samples=struct.unpack('<'+str(len(data)//2)+'h',data)[64:]
                return math.sqrt(sum(v*v for v in samples)/len(samples))
            voice=tone(2000);whole=resample(voice,24000)
            self.assertEqual(len(whole),32000)
            self.assertTrue(7800<rms(whole)<8600)
            self.assertEqual(whole,resample(voice,1))
            self.assertEqual(whole,resample(voice,960))
            self.assertLess(rms(resample(tone(10000),960)),85)
