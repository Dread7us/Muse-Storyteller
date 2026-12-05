"""Synthetic live UART frames: integrity, ordering, bounded queues and Stop."""
import base64,math,queue,struct,sys,unittest,zlib,time,os,types,threading
from unittest.mock import patch
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'module/runtime'))
try:
    import muse_live_audio as live
except ModuleNotFoundError:
    live=None

@unittest.skipIf(live is None,'Python <=3.12 audioop required, as on Module LLM')
class LiveAudio(unittest.TestCase):
    def pcm(self):return b''.join(struct.pack('<h',int(4000*math.sin(i*.13))) for i in range(640))
    def test_service_library_lookup_never_loads_the_python_executable(self):
        sentinel=object();names=[]
        def load(name):
            self.assertIsNotNone(name);names.append(name)
            if name=='/opt/usr/lib/libtinyalsa.so.2':return sentinel
            raise OSError('synthetic missing library')
        with patch.object(live.ctypes.util,'find_library',return_value=None),patch.object(live.C,'CDLL',side_effect=load):
            self.assertIs(live.load_tinyalsa(),sentinel)
        self.assertIn('/opt/usr/lib/libtinyalsa.so.2',names)
    def test_independent_blocks_decode_with_no_persistent_codec_state(self):
        encoded,crc=live.encode_block(self.pcm())
        pcm=live.decode_block(encoded,crc)
        self.assertEqual(len(pcm),1280)
        self.assertEqual(pcm,live.decode_block(encoded,crc))
        self.assertLess(sum(abs(a-b) for a,b in zip(struct.unpack('<640h',pcm),struct.unpack('<640h',self.pcm())))/640,200)
    def test_corruption_and_oversized_frames_are_rejected(self):
        encoded,crc=live.encode_block(self.pcm())
        for audio,checksum in [(encoded,crc^1),('!',0),('a'*1713,0)]:
            with self.assertRaises((ValueError,TypeError)):live.decode_block(audio,checksum)
    def test_no_microphone_before_explicit_ready(self):
        with self.assertRaises(ValueError):live.LiveAudio().step(dict(seq=0,volume=60))
    def test_closed_microphone_gate_never_returns_capture(self):
        audio=live.LiveAudio();audio.ready=True;audio.incoming.put_nowait(self.pcm())
        reply=audio.step(dict(seq=0,volume=60,capture=False,crc=0))
        self.assertEqual(reply['audio'],'');self.assertEqual(reply['crc'],0);self.assertEqual(reply['frames'],1280)
    def test_quiet_microphone_openings_are_not_replaced_with_silence(self):
        audio=live.LiveAudio();audio.ready=True
        quiet=struct.pack('<1280h',*([24,-24]*640));audio.incoming.put_nowait(quiet)
        reply=audio.step(dict(seq=0,volume=60,capture=True,crc=0))
        self.assertTrue(reply['audio']);self.assertEqual(reply['frames'],1280)
        self.assertGreater(live.audioop.rms(live.decode_block(reply['audio'],reply['crc']),2),0)
    def test_metadata_corruption_cannot_commit_or_change_a_retried_packet(self):
        audio=live.LiveAudio(packet_check=True);audio.ready=True;encoded,crc=live.encode_block(self.pcm())
        request=dict(seq=0,volume=60,capture=True,flush=False,codec='mulaw16',samples=640,audio=encoded,crc=crc)
        request['packet_crc']=zlib.crc32(f'0:640:60:0:1:mulaw16:{encoded}'.encode())
        for change in (dict(volume=6),dict(capture=False),dict(flush=True),dict(seq=9),dict(samples=0)):
            with self.assertRaises(ValueError):audio.step(dict(request,**change))
            self.assertEqual(audio.last_seq,-1);self.assertEqual(audio.outgoing.qsize(),0)
        first=audio.step(request)
        self.assertTrue(first['playing'])
        self.assertEqual(first['reply_crc'],zlib.crc32(f'0:1280:1:0:'.encode()))
        self.assertEqual(audio.step(request),first);self.assertEqual(audio.outgoing.qsize(),1)
    def test_duplicate_packets_are_idempotent_and_conflicts_fail(self):
        audio=live.LiveAudio();audio.ready=True;request=dict(seq=0,volume=60,crc=0)
        first=audio.step(request)
        self.assertEqual(first,audio.step(request));self.assertEqual(audio.last_seq,0)
        with self.assertRaises(ValueError):audio.step(dict(request,volume=80))
        with self.assertRaises(ValueError):audio.step(dict(seq=2,volume=60))
    def test_lost_ack_retry_never_replays_audio_or_consumes_capture_twice(self):
        audio=live.LiveAudio();audio.ready=True;encoded,crc=live.encode_block(self.pcm())
        audio.incoming.put_nowait(self.pcm());audio.incoming.put_nowait(self.pcm())
        request=dict(seq=0,volume=60,audio=encoded,crc=crc,flush=True,codec='mulaw16',samples=640)
        first=audio.step(request)
        self.assertEqual(audio.outgoing.qsize(),1);self.assertEqual(audio.incoming.qsize(),1)
        for attempt in range(4):self.assertEqual(audio.step(request),first)
        self.assertEqual(audio.outgoing.qsize(),1);self.assertEqual(audio.incoming.qsize(),1)
        self.assertEqual(audio.epoch,1)
    def test_interrupt_discards_queued_audio_without_a_later_replay(self):
        audio=live.LiveAudio();audio.ready=True;encoded,crc=live.encode_block(self.pcm())
        audio.step(dict(seq=0,volume=60,audio=encoded,crc=crc,codec='mulaw16',samples=640));self.assertEqual(audio.outgoing.qsize(),1)
        audio.step(dict(seq=1,volume=60,flush=True,crc=0));self.assertEqual(audio.outgoing.qsize(),0)
        self.assertEqual(audio.epoch,1)
    def test_buffer_credit_covers_fifo_and_retries_without_recounting(self):
        audio=live.LiveAudio();audio.ready=True;encoded,crc=live.encode_block(self.pcm())
        req=dict(seq=0,volume=60,audio=encoded,crc=crc,codec='mulaw16',samples=640)
        first=audio.step(req)
        self.assertEqual(first['buffered_samples'],640)
        self.assertEqual(first['buffer_crc'],zlib.crc32(f'0:{first["reply_crc"]}:640'.encode()))
        audio.outgoing.get_nowait()  # Moving to jitter FIFO must not lose credit.
        self.assertEqual(audio.step(dict(seq=1,volume=60,crc=0))['buffered_samples'],640)
        audio.played_samples=320
        self.assertEqual(audio.step(dict(seq=2,volume=60,crc=0))['buffered_samples'],320)
        self.assertEqual(audio.step(dict(seq=2,volume=60,crc=0))['buffered_samples'],320)
        self.assertEqual(audio.step(dict(seq=3,volume=60,crc=0,flush=True))['buffered_samples'],0)
    def test_160ms_profile_preserves_all_samples_and_retry_identity(self):
        pcm=self.pcm()*4;encoded,crc=live.encode_block(pcm)
        self.assertEqual(len(encoded),3416)
        self.assertEqual(len(live.decode_block(encoded,crc)),5120)
        audio=live.LiveAudio(frame_samples=2560,packet_check=True);audio.ready=True
        self.assertEqual(audio.incoming.maxsize,6)
        audio.incoming.put_nowait(pcm)
        req=dict(seq=0,volume=60,codec='mulaw16',samples=2560,audio=encoded,crc=crc,flush=False,capture=True)
        req['packet_crc']=zlib.crc32(f'0:2560:60:0:1:mulaw16:{encoded}'.encode())
        first=audio.step(req)
        self.assertEqual(first['frames'],2560);self.assertEqual(first['buffered_samples'],2560)
        self.assertEqual(first['reply_crc'],zlib.crc32(f'0:2560:1:{first["crc"]}:{first["audio"]}'.encode()))
        for _ in range(3):self.assertEqual(first,audio.step(req))
        self.assertEqual(audio.transmitted_samples,0);self.assertEqual(audio.received_samples,2560)
        self.assertEqual(audio.outgoing.qsize(),1)
        audio.played_samples=2560;audio.incoming.put_nowait(pcm)
        mic=audio.step(dict(seq=1,volume=60,crc=0,capture=True,codec='mulaw16',samples=0,
                            packet_crc=zlib.crc32(b'1:0:60:0:1:mulaw16:')))
        self.assertTrue(mic['audio']);self.assertEqual(audio.transmitted_samples,2560)
    def test_binary_router_keeps_exact_packet_identity_and_checks(self):
        with patch.dict(sys.modules,{'fcntl':types.ModuleType('fcntl')} if os.name=='nt' else {}):
            from muse_voice_bridge import parse_request,pack_pair,encode
        route='ipc:///tmp/musevoice/client-'+'a'*24+'.sock'
        audio=live.LiveAudio(frame_samples=2560,packet_check=True);audio.ready=True
        encoded,crc=live.encode_block(self.pcm()*4)
        fields=dict(generation=7,session='1234abcd',seq=0,volume=60,codec='mulaw16',samples=2560,
                    crc=crc,flush=False,capture=False)
        fields['packet_crc']=zlib.crc32(f'0:2560:60:0:0:mulaw16:{encoded}'.encode())
        req=dict(request_id='raw-live-test',work_id='musevoice',object='musevoice.v1',action='live_step',raw_info=fields,data=encoded)
        parsed=parse_request(b'live_step',pack_pair(route.encode(),encode(req)),route)
        self.assertEqual(parsed['data']['audio'],encoded)
        for change in (dict(volume=61),dict(samples=1280),dict(capture=True)):
            with self.assertRaises(ValueError):audio.step(dict(parsed['data'],**change))
            self.assertEqual(audio.last_seq,-1)
        first=audio.step(parsed['data'])
        for _ in range(3):self.assertEqual(first,audio.step(parsed['data']))
        self.assertEqual(audio.received_samples,2560);self.assertEqual(audio.outgoing.qsize(),1)

    def test_pending_speaker_audio_blocks_early_microphone_rearm(self):
        audio=live.LiveAudio();audio.ready=True
        first=audio.step(dict(seq=0,volume=60,codec='mulaw16',samples=1280,audio='',crc=0,capture=False))
        self.assertTrue(first['playing'])  # Quiet queued PCM still owns playback.
        audio.played_samples=1280
        self.assertFalse(audio.step(dict(seq=1,volume=60,crc=0,capture=False))['playing'])
    def test_speaker_gate_closes_microphone_even_if_peer_requests_capture(self):
        audio=live.LiveAudio();audio.ready=True
        encoded,crc=live.encode_block(self.pcm())
        audio.incoming.put_nowait(self.pcm())
        reply=audio.step(dict(seq=0,volume=60,codec='mulaw16',samples=640,audio=encoded,crc=crc,capture=True))
        self.assertEqual(reply['audio'],'');self.assertTrue(reply['playing'])
        self.assertEqual(audio.transmitted_samples,0)
        audio.played_samples=640;audio.playing_until=time.monotonic()+1
        audio.incoming.put_nowait(self.pcm())
        self.assertEqual(audio.step(dict(seq=1,volume=60,crc=0,capture=True))['audio'],'')
        audio.playing_until=0;audio.incoming.put_nowait(self.pcm())
        self.assertTrue(audio.step(dict(seq=2,volume=60,crc=0,capture=True))['audio'])
    def test_queue_is_bounded_even_when_speaker_stops_consuming(self):
        audio=live.LiveAudio();audio.ready=True;encoded,crc=live.encode_block(self.pcm())
        for seq in range(30):audio.step(dict(seq=seq,volume=60,audio=encoded,crc=crc,codec='mulaw16',samples=640))
        with self.assertRaises(queue.Full):audio.step(dict(seq=30,volume=60,audio=encoded,crc=crc,codec='mulaw16',samples=640))
    def test_optional_live_failure_preserves_the_warmed_voice_worker(self):
        with patch.dict(sys.modules,{'fcntl':types.ModuleType('fcntl')} if os.name=='nt' else {}):
            from muse_voice_bridge import Engine
        class Mic:
            def block(self,on):pass
            def close(self):pass
        class Backend:
            mic=Mic()
            def initialize(self):pass
            def pause_asr(self):pass
            def stop_audio(self):pass
            def close(self):pass
        class Recorder:
            def snapshot(self):return dict(active=False)
        sent=[]
        with patch('muse_recorder.Recorder',return_value=Recorder()),patch('muse_diagnostics.record'),patch.object(live.LiveAudio,'run',side_effect=RuntimeError('synthetic')):
            engine=Engine(lambda route,event:sent.append(event),Backend)
            try:
                end=time.monotonic()+2
                while not engine.ready and time.monotonic()<end:time.sleep(.005)
                engine.session='1234abcd'
                engine.submit(dict(route='local-test',action='live_begin',request_id='live-test',generation=7,session='1234abcd',data=dict(volume=60,mic_level=100)))
                end=time.monotonic()+2
                while not any(r['error']['code']==-36 for r in sent) and time.monotonic()<end:time.sleep(.005)
                self.assertTrue(any(r['error']['code']==-36 for r in sent),sent)
                self.assertIsNone(engine.failure);self.assertTrue(engine.ready)
                self.assertFalse(any(r['error']['code']==-31 for r in sent))
            finally:engine.shutdown()
    def test_speaker_stays_clocked_and_short_audio_drains_before_stop(self):
        class Mic:
            def record(self,on):pass
            def pause_output(self,on):pass
        class Backend:
            mic=Mic()
            def pause_asr(self):pass
            def stop_audio(self):pass
        class Sub:
            delivered=False
            def readable(self,ms):return not self.delivered
            def recv(self):self.delivered=True;return b'\0'*2560
            def close(self):pass
        class Context:
            def socket(self,*a,**k):return Sub()
            def close(self):pass
        Sub.connect=lambda self,address:None
        class Speaker:
            def __init__(self):self.chunks=[];self.until=0.;self.closed=False;self.flushes=0
            def pump(self):return time.monotonic()>=self.until
            def write(self,pcm,volume):self.chunks.append(pcm);self.until=time.monotonic()+len(pcm)/32000
            def flush(self):self.flushes+=1;self.until=0
            def close(self):self.closed=True
        audio=live.LiveAudio();speaker=Speaker();cancel=threading.Event();end=threading.Event();ready=threading.Event()
        fake=types.SimpleNamespace(Context=Context,SUB=2)
        with patch.dict(sys.modules,{'muse_zmq':fake}):
            thread=threading.Thread(target=audio.run,args=(Backend(),cancel,end,ready.set),kwargs=dict(speaker_factory=lambda:speaker))
            thread.start()
            try:
                self.assertTrue(ready.wait(1));encoded,crc=live.encode_block(self.pcm())
                audio.step(dict(seq=0,volume=60,codec='mulaw16',samples=640,audio=encoded,crc=crc))
                time.sleep(.85)
                self.assertGreater(audio.played_samples,0)
                self.assertTrue(any(live.audioop.max(p,2)>1000 for p in speaker.chunks))
                self.assertTrue(any(live.audioop.max(p,2)==0 for p in speaker.chunks))
            finally:end.set();thread.join(1)
        self.assertFalse(thread.is_alive());self.assertTrue(speaker.closed);self.assertEqual(speaker.flushes,0)
    def test_rejected_packet_is_retried_without_canceling_the_call(self):
        with patch.dict(sys.modules,{'fcntl':types.ModuleType('fcntl')} if os.name=='nt' else {}):
            from muse_voice_bridge import Engine
        sent=[];audio=live.LiveAudio();audio.ready=True
        engine=Engine.__new__(Engine);engine.lock=threading.RLock();engine.ready=True;engine.failure=None;engine.session='1234abcd';engine.pending=None
        target=types.SimpleNamespace(req=dict(action='live_begin',generation=7,session=engine.session),live=audio,cancel=threading.Event())
        engine.current=target;engine.emit=lambda route,event:sent.append(event)
        encoded,crc=live.encode_block(self.pcm())
        req=dict(action='live_step',route='local-test',request_id='test-0',generation=7,session=engine.session,
                 data=dict(seq=0,volume=60,codec='mulaw16',samples=640,audio=encoded,crc=crc^1))
        engine.submit(req)
        self.assertFalse(target.cancel.is_set());self.assertEqual(audio.last_seq,-1)
        self.assertEqual(sent[-1]['data']['event'],'live_nack');self.assertEqual(sent[-1]['data']['next_seq'],0)
        req['data']['crc']=crc;engine.submit(req)
        self.assertEqual(sent[-1]['data']['event'],'live_step');self.assertEqual(audio.last_seq,0)

    def test_missing_window_packet_is_nacked_then_recovers_without_duplicate_audio(self):
        with patch.dict(sys.modules,{'fcntl':types.ModuleType('fcntl')} if os.name=='nt' else {}):
            from muse_voice_bridge import Engine
        sent=[];audio=live.LiveAudio();audio.ready=True
        engine=Engine.__new__(Engine);engine.lock=threading.RLock();engine.ready=True;engine.failure=None;engine.session='1234abcd';engine.pending=None
        target=types.SimpleNamespace(req=dict(action='live_begin',generation=7,session=engine.session),live=audio,cancel=threading.Event())
        engine.current=target;engine.emit=lambda route,event:sent.append(event)
        encoded,crc=live.encode_block(self.pcm())
        def request(seq):return dict(action='live_step',route='local-test',request_id='test-'+str(seq),generation=7,session=engine.session,
                 data=dict(seq=seq,volume=60,codec='mulaw16',samples=640,audio=encoded,crc=crc,capture=False))
        engine.submit(request(1))  # Packet zero was lost before reaching us.
        self.assertFalse(target.cancel.is_set());self.assertEqual(audio.received_samples,0)
        self.assertEqual(sent[-1]['data']['event'],'live_nack');self.assertEqual(sent[-1]['data']['next_seq'],0)
        engine.submit(request(0));first=sent[-1]['data'].copy()
        engine.submit(request(1));second=sent[-1]['data'].copy()
        engine.submit(request(0));self.assertEqual(sent[-1]['data'],first)
        engine.submit(request(1));self.assertEqual(sent[-1]['data'],second)
        self.assertEqual(audio.received_samples,1280);self.assertEqual(audio.outgoing.qsize(),2)
        self.assertFalse(target.cancel.is_set())

    def test_ready_requires_an_actual_complete_microphone_frame(self):
        class Mic:
            def record(self,on):pass
            def pause_output(self,on):pass
        backend=types.SimpleNamespace(mic=Mic(),pause_asr=lambda:None,stop_audio=lambda:None)
        capture=queue.Queue()
        class Sub:
            def connect(self,address):pass
            def readable(self,ms):return not capture.empty()
            def recv(self):return capture.get_nowait()
            def close(self):pass
        class Context:
            def socket(self,*a,**k):return Sub()
            def close(self):pass
        class Speaker:
            underruns=0
            def pump(self):return True
            def write(self,p,v):time.sleep(.002)
            def flush(self):pass
            def close(self):pass
        audio=live.LiveAudio();end=threading.Event();ready=threading.Event();errors=[]
        def run():
            try:audio.run(backend,threading.Event(),end,ready.set,speaker_factory=Speaker)
            except Exception as exc:errors.append(type(exc).__name__)
        with patch.dict(sys.modules,{'muse_zmq':types.SimpleNamespace(Context=Context,SUB=2)}):
            worker=threading.Thread(target=run);worker.start()
            try:
                time.sleep(.04);self.assertFalse(ready.is_set())
                capture.put(b'\x40\x1f'*160);time.sleep(.04);self.assertFalse(ready.is_set())
                capture.put(b'\x40\x1f'*1120);self.assertTrue(ready.wait(1))
                reply=audio.step(dict(seq=0,volume=60,crc=0,capture=True))
                self.assertEqual(reply['frames'],1280);self.assertTrue(reply['audio'])
                self.assertEqual(audio.capture_samples,1280);self.assertEqual(audio.transmitted_samples,1280)
                self.assertGreater(live.audioop.rms(live.decode_block(reply['audio'],reply['crc']),2),7000)
            finally:end.set();worker.join(1)
        self.assertFalse(worker.is_alive());self.assertFalse(errors)

    def test_blocking_speaker_cannot_slow_or_own_microphone_capture(self):
        # The vendor writei blocks 20 ms even with NONBLOCK. Native microphone
        # packets arrive every 10 ms. Exercise both clocks, not a zero-time stub.
        owner=[];published=queue.Queue();errors=[];capture_closed=threading.Event()
        class Sub:
            def connect(self,address):owner.append(threading.get_ident())
            def readable(self,ms):return not published.empty()
            def recv(self):return published.get_nowait()
            def close(self):
                if threading.get_ident()!=owner[0]:errors.append('wrong socket owner')
                capture_closed.set()
        class Context:
            def socket(self,*a,**k):return Sub()
            def close(self):pass
        class Speaker:
            underruns=0
            def pump(self):time.sleep(.02);return True
            def write(self,p,v):pass
            def close(self):pass
        mic=types.SimpleNamespace(record=lambda on:None,pause_output=lambda on:None)
        backend=types.SimpleNamespace(mic=mic,pause_asr=lambda:None,stop_audio=lambda:None)
        audio=live.LiveAudio();end=threading.Event();ready=threading.Event()
        def run():
            try:audio.run(backend,threading.Event(),end,ready.set,speaker_factory=Speaker)
            except Exception as exc:errors.append(type(exc).__name__)
        with patch.dict(sys.modules,{'muse_zmq':types.SimpleNamespace(Context=Context,SUB=2)}):
            worker=threading.Thread(target=run);worker.start()
            try:
                for i in range(48):published.put(b'\x18\0'*160);time.sleep(.01)
                self.assertTrue(ready.wait(1))
                until=time.monotonic()+.15
                while not published.empty() and time.monotonic()<until:time.sleep(.005)
                self.assertEqual(audio.capture_samples,48*160)
                self.assertNotEqual(owner[0],worker.ident)
            finally:end.set();worker.join(1)
        self.assertFalse(worker.is_alive());self.assertTrue(capture_closed.is_set());self.assertFalse(errors)

    def test_capture_failure_closes_speaker_and_restores_normal_microphone(self):
        actions=[];errors=[]
        class Sub:
            def connect(self,address):pass
            def readable(self,ms):return True
            def recv(self):return b'bad'  # Invalid native PCM, not user speech.
            def close(self):actions.append('capture_closed')
        class Context:
            def socket(self,*a,**k):return Sub()
            def close(self):pass
        class Speaker:
            underruns=0
            def pump(self):return True
            def write(self,p,v):pass
            def close(self):actions.append('speaker_closed')
        mic=types.SimpleNamespace(record=lambda on:None,pause_output=lambda on:actions.append(('pause',on)))
        backend=types.SimpleNamespace(mic=mic,pause_asr=lambda:None,stop_audio=lambda:None)
        audio=live.LiveAudio()
        with patch.dict(sys.modules,{'muse_zmq':types.SimpleNamespace(Context=Context,SUB=2)}):
            with self.assertRaises(live.CaptureUnavailable):
                audio.run(backend,threading.Event(),threading.Event(),lambda:errors.append('false_ready'),speaker_factory=Speaker)
        self.assertFalse(audio.ready);self.assertFalse(errors)
        self.assertIn('capture_closed',actions);self.assertIn('speaker_closed',actions)
        self.assertEqual(actions[-1],('pause',False))

if __name__=='__main__':unittest.main()
