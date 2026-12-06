"""English Whisper-base batches, bounded capture, owned private offline audio path.
No cloud requests or production audio/router reconfiguration. No transcript logs.
"""
import array,collections,io,json,math,os,queue,re,subprocess,threading,time,uuid,wave
from pathlib import Path
MODEL='whisper-base';BASE_HOME=Path('/opt/muse-whisper-base');RATE=32000
class Segmenter:
 def __init__(self,emit,max_seconds=28.,silence=.7,soft_seconds=0.):self.emit=emit;self.cap=int(max_seconds*RATE);self.soft=int(soft_seconds*RATE);self.silence=silence;self.active=False;self.pre=bytearray();self.buffer=bytearray();self.voiced=0.;self.quiet=0.;self.overlap=False
 def begin(self):self.active=True;self.buffer=bytearray(self.pre);self.voiced=0.;self.quiet=0.;self.overlap=False
 def flush(self,forced=False):
  if self.buffer and self.voiced>=.12:self.emit(bytes(self.buffer),self.overlap)
  carry=self.buffer[-int(.45*RATE):] if forced else b''
  self.buffer=bytearray(carry);self.voiced=0.;self.quiet=0.;self.overlap=forced
 def feed(self,pcm,db):
  self.pre.extend(pcm);self.pre=self.pre[-int(.25*RATE):]
  if not self.active:return
  self.buffer.extend(pcm);duration=len(pcm)/RATE
  if db>-48:self.voiced+=duration;self.quiet=0.
  else:self.quiet+=duration
  if not self.voiced and len(self.buffer)>RATE//2:self.buffer=self.buffer[-RATE//2:]
  if len(self.buffer)>=self.cap:self.flush(True)
  elif self.soft and len(self.buffer)>=self.soft and self.voiced and self.quiet>=.12:self.flush()
  elif self.voiced and self.quiet>=self.silence:self.flush()
 def finish(self):
  if self.active:self.flush();self.active=False

def dedupe(previous,text):
 old=re.findall(r'\w+',previous.lower());matches=list(re.finditer(r'\w+',text));new=[m.group().lower() for m in matches]
 for n in range(min(12,len(old),len(new)),0,-1):
  if old[-n:]==new[:n]:return text[matches[n-1].end():].lstrip(' ,.;:!?')
 return text.strip()

def multilingual_decode(pcm,decode,held=None):
 text,metadata=decode(pcm,50359)
 confidence=metadata['confidence']
 if held and confidence<.82 and metadata['language_token']!=held:
  detected=metadata['language'];text,metadata=decode(pcm,50359,held)
  metadata.update(confidence=confidence,language_held=True,detected_language=detected)
 if held is None or confidence>=.82:held=metadata['language_token']
 metadata['original']=text
 if metadata['language']!='en':text,_=decode(pcm,50358,metadata['language_token'])
 metadata['english']=text
 return text,metadata,held

class WhisperASR:
 def __init__(self,gain=lambda:100,capture_endpoint='ipc:///tmp/llm/pcm.cap.socket',startup_timeout=90):
  self.warm_seconds=0.;self.warmed=False;self.last_frame=0.;self.gain=gain;self.endpoint=capture_endpoint;self.stop=threading.Event();self.ready=threading.Event();self.frame=threading.Event();self.lock=threading.RLock();self.jobs=queue.Queue(12);self.outputs=queue.Queue();self.epoch=0;self.finished=threading.Event();self.finished.set();self.failure=None;self.busy=False;self.proc=None;self.count=0;self.last_decode=0.;self.finish_at=None;self.preroll_blocked=False;self.segmenter=Segmenter(self._enqueue)
  self.multilingual=False;self.last_result={}
  self.worker=threading.Thread(target=self._work,name='whisper-base-worker',daemon=True);self.worker.start()
  if not self.ready.wait(startup_timeout):self.close();raise RuntimeError('Whisper-base startup timed out')
  if self.failure:self.close();raise RuntimeError('Whisper-base could not start: '+self.failure)
  self.capture=threading.Thread(target=self._capture,name='whisper-pcm-capture',daemon=True);self.capture.start()
  if not self.frame.wait(5):self.close();raise RuntimeError('Whisper microphone has no live PCM frames')
 def healthy(self):
  return self.warmed and not self.failure and not self.stop.is_set() and self.worker.is_alive() and self.proc is not None and self.proc.poll() is None and time.monotonic()-self.last_frame<2.
 def _status(self):
  try:
   p=Path('/var/lib/muse-core2-bridge/whisper-asr-status.json');tmp=p.with_suffix('.new');tmp.write_text(json.dumps(dict(model=MODEL,ready=self.ready.is_set() and not self.failure and not self.stop.is_set(),warmed=self.warmed,warm_seconds=round(self.warm_seconds,3),capture_age_seconds=round(time.monotonic()-self.last_frame,3) if self.last_frame else None,busy=self.busy,error=self.failure,chunks=self.count,last_decode_seconds=round(self.last_decode,3))));os.chmod(tmp,0o600);os.replace(tmp,p)
  except OSError:pass
 def _enqueue(self,pcm,overlap):
  # Under load, combine adjacent pending captures into the decoder's 28-second
  # window. Preserve every byte and ordering; never merge across session/end.
  with self.jobs.mutex:
   pending=self.jobs.queue
   if len(pending)>=3:
    for i in range(len(pending)-1):
     a,b=pending[i],pending[i+1]
     if a[0]==b[0]==self.epoch and a[3]==b[3] and a[1] is not None and b[1] is not None and len(a[1])+len(b[1])<=28*RATE:
      pending[i]=(a[0],a[1]+b[1],a[2],a[3]);del pending[i+1];break
  try:self.jobs.put_nowait((self.epoch,pcm,overlap,self.multilingual))
  except queue.Full:self.failure='Whisper recognition backlog is full';self.finished.set()
 def begin(self):
  if self.failure:raise RuntimeError(self.failure)
  if not self.frame.wait(3):raise RuntimeError('Whisper microphone has no PCM frames')
  with self.lock:
   self.epoch+=1;self.finish_at=None;self.finished.clear();self.segmenter.begin()
   while True:
    try:self.outputs.get_nowait()
    except queue.Empty:break
  return self.epoch
 def set_multilingual(self,enabled):
  with self.lock:
   if self.segmenter.active or self.busy or not self.jobs.empty():raise RuntimeError('Finish recognition before changing language mode')
   if enabled and not (BASE_HOME/'whisper_tasks.so').is_file():raise RuntimeError('Offline translation adapter is not installed')
   self.multilingual=bool(enabled);self.segmenter=Segmenter(self._enqueue,max_seconds=12. if enabled else 28.,silence=.4 if enabled else .7,soft_seconds=4. if enabled else 0.)
 def output_guard(self,on):
  with self.lock:self.preroll_blocked=bool(on);self.segmenter.pre.clear()
 def finish(self):
  with self.lock:
   if self.segmenter.active and self.finish_at is None:self.finish_at=time.monotonic()+.12
 def abort(self):
  with self.lock:self.epoch+=1;self.finish_at=None;self.segmenter.active=False;self.segmenter.buffer.clear();self.finished.set()
 def done(self):return self.finished.is_set() and self.outputs.empty()
 def poll(self):
  if self.failure:raise RuntimeError(self.failure)
  while True:
   try:epoch,text,metadata=self.outputs.get_nowait()
   except queue.Empty:return None
   if epoch==self.epoch:self.last_result=metadata;return text
 def _capture(self):
  import muse_zmq as z
  from muse_mic_meter import scaled_pcm,pcm_db
  ctx=z.Context();sub=ctx.socket(z.SUB,timeout_ms=100,max_bytes=1024*1024);sub.connect(self.endpoint)
  try:
   while not self.stop.is_set():
    if sub.readable(50):
     raw=sub.recv();pcm=scaled_pcm(raw,self.gain());db=pcm_db(pcm)
     with self.lock:
      if self.preroll_blocked and not self.segmenter.active:self.segmenter.pre.clear()
      else:self.segmenter.feed(pcm,db if db is not None else -100.)
     self.last_frame=time.monotonic();self.frame.set()
    with self.lock:
     if self.finish_at is not None and time.monotonic()>=self.finish_at:self.segmenter.finish();self._enqueue(None,False);self.finish_at=None
  except Exception as exc:self.failure='Whisper microphone capture failed: '+type(exc).__name__;self.finished.set();self._status()
  finally:sub.close();ctx.close()
 def _work(self):
  import muse_zmq as z
  from muse_voice_backend import encode,pack_pair
  from muse_whisper_tasks import Tasks
  ctx=z.Context();identity=uuid.uuid4().hex[:16];route='ipc:///tmp/musevoice/client-'+uuid.uuid4().hex[:24]+'.sock';rpc='ipc:///tmp/musevoice/whisper-audio-'+identity+'.sock';feed='ipc:///tmp/musevoice/whisper-pcm-'+identity+'.sock';control='/tmp/musevoice/whisper-task-'+identity;report=control+'-result';tasks=Tasks(control,report);pull=ctx.socket(z.PULL,timeout_ms=100,max_bytes=65536);pull.bind(route);pub=ctx.socket(z.XPUB,timeout_ms=1000,max_bytes=2*1024*1024);pub.bind(feed);proxy_stop=threading.Event();proxy_ready=threading.Event();task=None;proxy=None
  def serve_audio():
   rep=ctx.socket(z.REP,timeout_ms=100,max_bytes=65536);rep.bind(rpc);proxy_ready.set()
   try:
    while not proxy_stop.is_set():
     if not rep.readable(100):continue
     frames=rep.recv_multipart(2);rep.send(feed.encode() if frames[0]==b'cap' else b'None')
   finally:rep.close()
  def command(action,data=None,kind='None',timeout=60):
   request='wb33-'+uuid.uuid4().hex[:16];q=ctx.socket(z.REQ,timeout_ms=3000,max_bytes=65536);msg=dict(request_id=request,work_id=task or 'whisper',action=action,object=kind,data=data if data is not None else 'None')
   try:q.connect('ipc:///tmp/rpc.whisper');q.send_multipart([action.encode(),pack_pair(route.encode(),encode(msg))]);assert q.recv()==b'None'
   finally:q.close()
   end=time.monotonic()+timeout
   while time.monotonic()<end and not self.stop.is_set():
    if not pull.readable(100):continue
    reply=json.loads(pull.recv())
    if reply.get('request_id')!=request:continue
    if reply.get('error',{}).get('code')!=0:raise RuntimeError('Whisper native code '+str(reply.get('error',{}).get('code')))
    return reply
   raise RuntimeError('Whisper command did not finish')
  try:
   # A competing recognizer must not be taken over.
   for proc in Path('/proc').iterdir():
    if proc.name.isdigit():
     try:
      if 'llm_whisper' in (proc/'comm').read_text():raise RuntimeError('Another Whisper process is already running')
     except FileNotFoundError:pass
   proxy=threading.Thread(target=serve_audio,name='whisper-private-audio-rpc',daemon=True);proxy.start();assert proxy_ready.wait(3)
   tasks.select()
   preloads=str(BASE_HOME/'audio_rpc_shim.so')
   if (BASE_HOME/'whisper_tasks.so').is_file():preloads+=':'+str(BASE_HOME/'whisper_tasks.so')
   env=dict(os.environ,LD_PRELOAD=preloads,MUSE_WHISPER_TASK_CONTROL=control,MUSE_WHISPER_TASK_REPORT=report,MUSE_STT_PRIVATE_AUDIO_RPC=rpc,LD_LIBRARY_PATH=str(BASE_HOME/'lib')+':/opt/m5stack/lib:/opt/lib:/usr/local/m5stack/lib')
   self.proc=subprocess.Popen([str(BASE_HOME/'bin/llm_whisper-1.8')],stdin=subprocess.DEVNULL,cwd=str(BASE_HOME),env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
   end=time.monotonic()+10
   while not Path('/tmp/rpc.whisper').exists():
    if self.proc.poll() is not None or time.monotonic()>end:raise RuntimeError('Whisper process did not start')
    time.sleep(.05)
   time.sleep(.1)
   reply=command('setup',dict(model=MODEL,language='en',response_format='asr.utf-8',input=['sys.pcm','whisper.wav'],enoutput=True),'whisper.setup');task=reply.get('work_id');assert re.fullmatch(r'whisper\.[0-9]{1,10}',str(task))
   end=time.monotonic()+5
   while time.monotonic()<end:
    if pub.readable(100) and pub.recv()==b'\x01':break
   else:raise RuntimeError('Whisper private PCM subscription missing')
   # Exercise the actual Whisper decoder with fixed synthetic speech, never
   # ambient microphone audio. Discard the result; do not save a chat/recording.
   from muse_piper import synthesize
   warm_started=time.monotonic()
   prime=synthesize('The blue lantern is on the table.',None,lambda _:None)
   pub.send(prime+b'\0'*8000);deadline=time.monotonic()+60;verified=False
   while time.monotonic()<deadline and not self.stop.is_set():
    if self.proc.poll() is not None:raise RuntimeError('Whisper stopped during warm-up')
    if not pull.readable(100):continue
    candidate=json.loads(pull.recv())
    if candidate.get('work_id')!=task or candidate.get('object')!='asr.utf-8':continue
    if candidate.get('error',{}).get('code')!=0 or not isinstance(candidate.get('data'),str) or not candidate['data'].strip():raise RuntimeError('Whisper warm-up did not decode speech')
    verified=True;break
   if not verified:raise RuntimeError('Whisper decoder warm-up timed out')
   self.warm_seconds=time.monotonic()-warm_started
   self.warmed=True
   self.ready.set();self._status();previous='';previous_epoch=None;held_language=None
   def decode(pcm,kind=0,language=0):
    tasks.select(kind,language);pub.send(pcm);deadline=time.monotonic()+60
    while time.monotonic()<deadline and not self.stop.is_set():
     if self.proc.poll() is not None:raise RuntimeError('Whisper process stopped')
     if not pull.readable(100):continue
     value=json.loads(pull.recv())
     if value.get('work_id')!=task or value.get('object')!='asr.utf-8':continue
     if value.get('error',{}).get('code')!=0 or not isinstance(value.get('data'),str):raise RuntimeError('Whisper returned invalid recognition')
     return value['data'].strip(),tasks.result(kind) if kind else {}
    raise RuntimeError('Whisper transcription timed out')
   while not self.stop.is_set():
    try:epoch,pcm,overlap,multilingual=self.jobs.get(timeout=.1)
    except queue.Empty:continue
    if epoch!=self.epoch:continue
    if pcm is None:self.finished.set();continue
    if previous_epoch!=epoch:previous='';previous_epoch=epoch;held_language=None
    self.busy=True;self._status();start=time.monotonic()
    if multilingual:text,metadata,held_language=multilingual_decode(pcm,decode,held_language)
    else:
     text,metadata=decode(pcm)
     # English is selected, not detected. Do not invent detection confidence.
     metadata=dict(original=text,english=text,language='en',language_name='English',confidence=None,language_selected=True)
    text=re.sub(r'\.{2,}$','.',text);text=dedupe(previous,text) if overlap else text
    self.last_decode=time.monotonic()-start;self.count+=1;self.busy=False
    if epoch==self.epoch and any(c.isalnum() for c in text):self.outputs.put((epoch,text,metadata));previous=(previous+' '+text).strip()[-1200:]
    self._status()
  except Exception as exc:self.failure=type(exc).__name__+': '+str(exc)[:120];self.ready.set();self.finished.set();self._status()
  finally:
   if self.proc:
    self.proc.terminate()
    try:self.proc.wait(timeout=4)
    except subprocess.TimeoutExpired:self.proc.kill();self.proc.wait(timeout=3)
   proxy_stop.set()
   if proxy:proxy.join(3)
   pub.close();pull.close();ctx.close();self.busy=False;self._status()
   for name in (route,rpc,feed):
    try:Path(name[6:]).unlink()
    except FileNotFoundError:pass
   for name in (control,report):
    try:Path(name).unlink()
    except FileNotFoundError:pass
 def close(self):
  self.stop.set();self.abort()
  if hasattr(self,'capture'):self.capture.join(3)
  self.worker.join(10)
  if self.worker.is_alive():raise RuntimeError('Whisper worker did not close')

