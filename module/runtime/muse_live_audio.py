"""Explicitly started, bounded live-call audio. No files, credentials or network.

Only the bridge's audio-owner thread opens the speaker. A separate capture
thread owns its native microphone subscription: vendor pcm_writei can block
despite PCM_NONBLOCK and must never pace microphone reads. Independent mu-law blocks fit the verified
460800-baud UART; the Internet call still uses the SDK's PCM16/24 kHz protocol.
TinyALSA ABI: https://github.com/tinyalsa/tinyalsa/blob/master/include/tinyalsa/pcm.h
"""
import audioop
import base64
import ctypes as C
import ctypes.util
import hashlib
import queue
import threading
import time
import zlib
import json
import traceback
import struct
from collections import deque

RATE, SAMPLES = 16000, 2560
PCM_BYTES = SAMPLES * 2
PREFILL_SAMPLES = 10240  # 640 ms: four packets, within checked Core flow credit.
class CaptureUnavailable(RuntimeError):
    pass


def encode_block(pcm):
    if not pcm or len(pcm) > PCM_BYTES or len(pcm) % 4:
        raise ValueError('Invalid live microphone block')
    encoded = audioop.lin2ulaw(pcm, 2)
    return base64.b64encode(encoded).decode('ascii'), zlib.crc32(encoded)


def decode_block(encoded, checksum):
    if not isinstance(encoded, str) or len(encoded) > 3416:
        raise ValueError('Invalid live speaker block')
    raw = base64.b64decode(encoded, validate=True)
    if not raw or len(raw) > SAMPLES or type(checksum) is not int or zlib.crc32(raw) != checksum:
        raise ValueError('Live speaker integrity check failed')
    return audioop.ulaw2lin(raw, 2)


def decode_ima_block(encoded, checksum, samples):
    """A complete IMA predictor/index makes each checked packet independent."""
    if not isinstance(encoded, str) or len(encoded)>1712 or samples%2:
        raise ValueError('Invalid IMA live block')
    raw=base64.b64decode(encoded,validate=True)
    if len(raw)!=4+samples//2 or type(checksum) is not int or zlib.crc32(raw)!=checksum:
        raise ValueError('Live speaker integrity check failed')
    pred,index,reserved=struct.unpack('<hBB',raw[:4])
    if index>88 or reserved:raise ValueError('Invalid IMA live predictor')
    # The SDK uses low nibble first; audioop uses high nibble first.
    swapped=bytes(((b<<4)&255)|(b>>4) for b in raw[4:])
    return audioop.adpcm2lin(swapped,2,(pred,index))[0]


class Config(C.Structure):
    # Installed libtinyalsa.so.2 uses the modern unsigned-long threshold ABI.
    _fields_ = [(n, C.c_uint) for n in ('channels', 'rate', 'period_size', 'period_count', 'format')] + [
        (n, C.c_ulong) for n in ('start_threshold', 'stop_threshold', 'silence_threshold', 'silence_size', 'avail_min')]


def load_tinyalsa():
    # The vendor shell exports /opt/usr/lib; systemd need not inherit it.
    # Never pass None to CDLL: that opens Python itself, not an audio library.
    candidates=[ctypes.util.find_library('tinyalsa'),'libtinyalsa.so.2',
                '/opt/usr/lib/libtinyalsa.so.2','/opt/usr/lib/libtinyalsa.so.2.0.0']
    for name in dict.fromkeys(p for p in candidates if p):
        try:return C.CDLL(name)
        except OSError:continue
    raise RuntimeError('Installed live audio library is unavailable')


class Speaker:
    def __init__(self):
        self.lib = load_tinyalsa()
        signatures = {
            'pcm_open': (C.c_void_p, [C.c_uint, C.c_uint, C.c_uint, C.POINTER(Config)]),
            'pcm_is_ready': (C.c_int, [C.c_void_p]),
            'pcm_writei': (C.c_int, [C.c_void_p, C.c_void_p, C.c_uint]),
            'pcm_prepare': (C.c_int, [C.c_void_p]),
            'pcm_stop': (C.c_int, [C.c_void_p]),
            'pcm_close': (C.c_int, [C.c_void_p]),
        }
        for name, (result, args) in signatures.items():
            f = getattr(self.lib, name); f.restype, f.argtypes = result, args
        self.handle = self.lib.pcm_open(0, 1, 16, C.byref(Config(2, RATE, 320, 8, 0, 960, 2560, 0, 0, 320)))
        if not self.handle or not self.lib.pcm_is_ready(self.handle):
            self.close()
            raise RuntimeError('Live speaker could not open')
        self.pending = b''
        self.underruns = 0

    def write(self, pcm, volume):
        # Native speaker is stereo, while the live call is mono. Keep one open
        # handle throughout a call; nonblocking writes preserve Stop responsiveness.
        if self.pending:
            raise RuntimeError('Live speaker write is already pending')
        self.pending = audioop.tostereo(audioop.mul(pcm, 2, volume / 100), 2, 1, 1)

    def pump(self):
        if not self.pending:
            return True
        data = C.create_string_buffer(self.pending)
        n = self.lib.pcm_writei(self.handle, data, len(self.pending) // 4)
        if n == -11:
            return False
        if n == -32:
            self.underruns += 1
            # Recover an underrun once without replaying samples already accepted.
            if self.lib.pcm_prepare(self.handle):
                raise RuntimeError('Live speaker underrun recovery failed')
            return False
        if n <= 0 or n * 4 > len(self.pending):
            raise RuntimeError('Live speaker rejected audio')
        self.pending = self.pending[n * 4:]
        return not self.pending

    def flush(self):
        self.pending = b''
        if self.handle:
            self.lib.pcm_stop(self.handle)
            self.lib.pcm_prepare(self.handle)

    def close(self):
        if getattr(self, 'handle', None):
            self.lib.pcm_stop(self.handle)
            self.lib.pcm_close(self.handle)
            self.handle = None


class LiveAudio:
    def __init__(self, volume=60, mic_level=100,frame_samples=1280,packet_check=False):
        self.lock = threading.Lock()
        self.incoming = queue.Queue(maxsize=12 if frame_samples<2560 else 6)
        self.outgoing = queue.Queue(maxsize=30)
        self.volume, self.mic_level = volume, mic_level
        if frame_samples not in (640,1280,2560):raise ValueError('Invalid live frame profile')
        self.frame_samples=frame_samples
        self.packet_check=packet_check
        self.ready, self.failure = False, False
        self.last_step = time.monotonic()
        self.last_seq, self.last_hash, self.last_reply = -1, None, None
        self.last_fields=None
        self.recent=deque(maxlen=2)
        self.epoch = 0
        self.playing_until = 0.
        self.played_samples = 0
        self.received_samples = 0
        self.capture_samples = self.transmitted_samples = 0
        self.capture_drops = self.empty_capture_steps = self.output_gaps = 0
        self.capture_at = 0.
        self.output_trace = deque(maxlen=128)
        self.trace_started = time.monotonic()

    def step(self, data):
        seq = data.get('seq')
        if type(seq) is not int or not 0 <= seq < 100000:
            raise ValueError('Invalid live step sequence')
        encoded = data.get('audio', '')
        codec=data.get('codec','adpcm-legacy')
        if codec not in ('mulaw16','ima16','adpcm-legacy'):raise ValueError('Unsupported live speaker codec')
        samples=data.get('samples',0)
        if type(samples) is not int or not 0<=samples<=SAMPLES:raise ValueError('Invalid live sample count')
        if codec=='adpcm-legacy':
            raw=base64.b64decode(encoded,validate=True) if encoded else b''
            if len(raw)>320 or type(data.get('crc')) is not int or zlib.crc32(raw)!=data['crc']:raise ValueError('Invalid legacy live block')
            pcm=audioop.adpcm2lin(raw,2,(0,0))[0];samples=len(pcm)//2
        elif codec=='ima16':pcm=decode_ima_block(encoded,data.get('crc'),samples) if encoded else b'\0'*(samples*2)
        else:pcm = decode_block(encoded, data.get('crc')) if encoded else b'\0'*(samples*2)
        if not encoded and (type(data.get('crc')) is not int or data.get('crc')!=0):raise ValueError('Invalid silent live block')
        if len(pcm)!=samples*2:raise ValueError('Live sample count mismatch')
        volume = data.get('volume')
        if type(volume) is not int or not 0 <= volume <= 100:
            raise ValueError('Invalid live volume')
        flush = data.get('flush', False)
        if type(flush) is not bool:
            raise ValueError('Invalid live flush')
        capture = data.get('capture', True)
        if type(capture) is not bool:
            raise ValueError('Invalid live microphone gate')
        fields=(encoded,data.get('crc'),volume,flush,capture,samples,codec)
        canonical=f'{seq}:{samples}:{volume}:{int(flush)}:{int(capture)}:{codec}:{encoded}'.encode('ascii')
        if self.packet_check and (type(data.get('packet_crc')) is not int or zlib.crc32(canonical)!=data['packet_crc']):
            raise ValueError('Live packet metadata integrity check failed')
        signature = hashlib.sha256(repr(fields).encode()).digest()
        with self.lock:
            if not self.ready or self.failure:
                raise ValueError('Live audio is not ready')
            cached=next((row for row in self.recent if row[0]==seq),None)
            if cached:
                if signature != cached[1]:
                    names=('audio','crc','volume','flush','capture','samples','codec')
                    print(json.dumps(dict(phase='live_replay_conflict',changed=[n for n,a,b in zip(names,cached[2],fields) if a!=b],checked=self.packet_check)),flush=True)
                    raise ValueError('Conflicting repeated live step')
                self.last_step = time.monotonic()
                return cached[3]
            if seq != self.last_seq + 1:
                raise ValueError('Live audio step is out of order')
            if flush:
                self.epoch += 1
                while not self.outgoing.empty():
                    try: self.outgoing.get_nowait()
                    except queue.Empty: break
                self.playing_until = 0.
                self.received_samples = self.played_samples
            self.volume = volume
            if pcm:
                self.outgoing.put_nowait((self.epoch, pcm))
                self.received_samples += len(pcm)//2
                self.output_trace.append((round((time.monotonic()-self.trace_started)*1000),len(pcm)//2,
                                          int(audioop.max(pcm,2)>256)))
            try: mic = self.incoming.get_nowait()
            except queue.Empty:
                self.empty_capture_steps += 1
                mic = b'\0' * (self.frame_samples*2)
            # Gate the speaker's own sound, but let native VAD hear quiet
            # openings and the real room floor. Only digital zero is omitted.
            speaker_busy=bool(pcm) or self.received_samples>self.played_samples or time.monotonic()<self.playing_until
            if not capture or speaker_busy or audioop.max(mic,2)==0:audio,crc='',0
            else:
                if self.frame_samples==640:
                    raw,_=audioop.lin2adpcm(mic,2,(0,0));audio,crc=base64.b64encode(raw).decode(),zlib.crc32(raw)
                else:audio,crc=encode_block(mic)
            if audio:self.transmitted_samples+=len(mic)//2
            reply = dict(seq=seq, audio=audio, crc=crc, frames=self.frame_samples,
                         playing=time.monotonic() < self.playing_until or self.received_samples>self.played_samples,
                         played_samples=self.played_samples, queued=self.outgoing.qsize())
            reply['reply_crc']=zlib.crc32(f'{seq}:{self.frame_samples}:{int(reply["playing"])}:{crc}:{audio}'.encode('ascii'))
            # Separately seal the optional flow credit for older Core firmware.
            # Counts include the jitter FIFO, not just the router queue.
            reply['buffered_samples']=max(0,self.received_samples-self.played_samples)
            reply['buffer_crc']=zlib.crc32(f'{seq}:{reply["reply_crc"]}:{reply["buffered_samples"]}'.encode('ascii'))
            self.last_seq, self.last_hash, self.last_reply = seq, signature, reply
            self.last_fields=fields
            self.recent.append((seq,signature,fields,reply))
            self.last_step = time.monotonic()
            return reply

    def _capture(self, stop, captured, failures):
        """Own the ZMQ socket here, independently of the speaker's clock."""
        import muse_zmq as zmq
        context = sub = None
        try:
            context = zmq.Context()
            sub = context.socket(zmq.SUB, timeout_ms=10, max_bytes=12800)
            sub.connect('ipc:///tmp/llm/pcm.cap.socket')
            pending = bytearray()
            while not stop.is_set():
                if not sub.readable(10):
                    stop.wait(.001)
                    continue
                raw = sub.recv()
                if not raw or len(raw) % 2 or len(raw) > 12800:
                    raise ValueError('Invalid native microphone frame')
                self.capture_at = time.monotonic()
                self.capture_samples += len(raw)//2
                pending.extend(audioop.mul(raw, 2, self.mic_level / 100))
                while len(pending) >= self.frame_samples*2:
                    frame = bytes(pending[:self.frame_samples*2])
                    del pending[:self.frame_samples*2]
                    try:
                        self.incoming.put_nowait(frame)
                    except queue.Full:
                        # step() can consume between Full and get_nowait().
                        # Prefer fresh PCM without turning that race into a call error.
                        try:
                            self.incoming.get_nowait()
                            self.capture_drops += 1
                        except queue.Empty:
                            pass
                        self.incoming.put_nowait(frame)
                    captured.set()
        except Exception as exc:
            failures.append(exc)
        finally:
            if sub: sub.close()
            if context: context.close()

    def run(self, backend, cancel, end, on_ready, speaker_factory=Speaker):
        speaker = capture_thread = None
        capture_stop, captured = threading.Event(), threading.Event()
        capture_failures = []
        phase='pause_recognizer'
        try:
            backend.pause_asr()
            phase='join_speaker'
            backend.stop_audio()
            phase='microphone_guard'
            backend.mic.record(False)
            backend.mic.pause_output(True)
            phase='open_speaker';speaker = speaker_factory()
            phase='capture_subscription'
            capture_thread = threading.Thread(target=self._capture,
                args=(capture_stop, captured, capture_failures), name='muse-live-capture')
            capture_thread.start()
            opened=time.monotonic()
            phase='wait_capture'
            epoch = self.epoch
            from collections import deque
            fifo=deque();buffered=0;started=False;arrived=0.;last_sample=0
            while not cancel.is_set() and not end.is_set():
                now = time.monotonic()
                if capture_failures:
                    phase='capture_failed'
                    raise CaptureUnavailable('Live microphone capture failed') from capture_failures[0]
                if not self.ready and captured.is_set():
                    with self.lock:self.ready=True;self.last_step=now
                    phase='ready_callback';on_ready();phase='stream'
                if self.ready and now - self.last_step > 2.5:
                    raise TimeoutError('Live audio connection stopped')
                if not self.ready and now-opened>5:
                    raise CaptureUnavailable('Live microphone did not provide PCM')
                if self.capture_at and now-self.capture_at>1.5:
                    phase='capture_stalled';raise CaptureUnavailable('Live microphone PCM stopped')
                if epoch != self.epoch:
                    speaker.flush(); epoch = self.epoch;fifo.clear();buffered=0;started=False;last_sample=0
                while not self.outgoing.empty():
                    try: item_epoch, pcm = self.outgoing.get_nowait()
                    except queue.Empty: break
                    if item_epoch == epoch:
                        fifo.append(pcm);buffered+=len(pcm);arrived=now
                if buffered>32000:raise ValueError('Live jitter buffer exceeded one second')
                if not started and buffered and (buffered>=PREFILL_SAMPLES*2 or now-arrived>=PREFILL_SAMPLES/RATE):started=True
                pumped=speaker.pump()
                if epoch != self.epoch:continue
                if pumped:
                    chunk=b''
                    if started:
                        while fifo and len(chunk)<640:
                            part=fifo.popleft();need=640-len(chunk);chunk+=part[:need]
                            if len(part)>need:fifo.appendleft(part[need:])
                        buffered-=len(chunk)
                    if chunk:
                        last_sample=int.from_bytes(chunk[-2:],'little',signed=True)
                        audible=audioop.max(chunk,2)>256
                        with self.lock:
                            if epoch != self.epoch:continue
                            self.played_samples+=len(chunk)//2
                            if audible:self.playing_until=now+.22
                    else:
                        # Keep ALSA clocked through network gaps. Fade only on
                        # underflow, never at every packet boundary.
                        if last_sample:
                            self.output_gaps += 1
                            import struct
                            chunk=b''.join(struct.pack('<h',int(last_sample*(1-i/160))) for i in range(160))+b'\0'*320
                        else:chunk=b'\0'*640
                        last_sample=0
                        if not buffered:started=False
                    speaker.write(chunk,self.volume)
                # Nonblocking drivers need a short yield; the vendor's blocking
                # write already supplies its own clock. Never add microphone polling here.
                if time.monotonic()-now < .001:end.wait(.001)
        except Exception as exc:
            # Fixed stage/type/line metadata only; never log audio or text.
            frames=traceback.extract_tb(exc.__traceback__)
            print(json.dumps(dict(phase='live_audio_error',stage=phase,
                                  exception_type=type(exc).__name__,line=frames[-1].lineno,
                                  last_seq=self.last_seq,step_age_ms=round((time.monotonic()-self.last_step)*1000),
                                  queued=self.outgoing.qsize(),played_samples=self.played_samples,
                                  underruns=getattr(speaker,'underruns',0))),flush=True)
            raise
        finally:
            with self.lock: self.ready = False
            capture_stop.set()
            if capture_thread: capture_thread.join()
            print(json.dumps(dict(phase='live_audio_end',last_seq=self.last_seq,
                                  step_age_ms=round((time.monotonic()-self.last_step)*1000),
                                  queued=self.outgoing.qsize(),played_samples=self.played_samples,
                                  underruns=getattr(speaker,'underruns',0),capture_samples=self.capture_samples,
                                  transmitted_samples=self.transmitted_samples,capture_drops=self.capture_drops,
                                  empty_capture_steps=self.empty_capture_steps,output_gaps=self.output_gaps,
                                  output_trace=list(self.output_trace))),flush=True)
            if speaker: speaker.close()
            backend.mic.record(False)
            backend.mic.pause_output(False)
