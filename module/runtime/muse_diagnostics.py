"""Bounded, asynchronous diagnostics. Numeric metadata and fixed labels only.

No free-form error messages, text, URLs, account information or credentials.
Logging failure must never block voice or the UART router.
"""
import collections,json,os,queue,re,threading,time
from pathlib import Path

EVENTS={'service_ready','service_error','native_begin','native_end','native_error','native_slow','native_queue','play_start','play_end','section_start','section_end','section_fallback','logger_test'}
OPS={'begin','end','chunk','prefix','status','abort','series_begin','series_status','series_seal','series_abort','part_begin','part_end','part_offline','play','speak','listen_begin','listen_end','record_begin','hello','inspect','cancel','unknown'}
ERRORS={'None','NativeAudioError','SeriesError','BridgeError','TimeoutError','MemoryError','ValueError','OSError','BrokenPipeError','OtherError'}
NUMBERS={'code','index','elapsed_ms','queue_ms','free_kb','load_milli','ready','total','offline','busy','generation','dropped','kind','detail'}

def error_detail(error):
    """Fixed transport-validation subcodes; exception text never leaves memory."""
    return {
        'Invalid binary block header':1,
        'Binary block header integrity failed':2,
        'Invalid binary block body':3,
        'Invalid binary block encoding':4,
        'Binary block body integrity failed':5,
        'Invalid native request envelope':6,
        'Invalid native request encoding':7,
        'Native request integrity check failed':8,
        'Invalid native request payload':9,
        'Wait for the paired device session':10,
    }.get(str(error),0)

def job_fingerprint(key):
    if not isinstance(key,str) or len(key)>80:return 0
    value=2166136261
    for byte in key.encode():value=((value^byte)*16777619)&0xffffffff
    return value

def error_kind(error):
    """Classify in memory; never retain or write the exception's message."""
    text=str(error).lower()
    if isinstance(error,MemoryError):return 1
    if isinstance(error,TimeoutError) or 'timed out' in text:return 2
    if 'integrity' in text or 'sha' in text or 'checksum' in text:return 3
    if 'decode' in text or 'mp3' in text or 'pcm' in text:return 4
    if 'timing' in text or 'align' in text:return 5
    if 'session' in text or 'paired' in text:return 6
    if isinstance(error,OSError) or 'storage' in text or 'space' in text:return 7
    if 'cancel' in text:return 8
    if 'busy' in text or 'queue' in text:return 9
    if 'invalid' in text:return 10
    if 'playback' in text or 'speaker' in text:return 11
    return 0

def checked(event,job,fields):
    if event not in EVENTS:raise ValueError('Unknown diagnostic event')
    if not isinstance(job,str) or (job and not re.fullmatch('[0-9a-f]{24}',job)):raise ValueError('Invalid diagnostic identity')
    result={'event':event,'job':job_fingerprint(job)}
    for key,value in fields.items():
        if key in NUMBERS and type(value) in (int,bool) and -2147483648<=value<=4294967295:result[key]=int(value)
        elif key=='op' and value in OPS:result[key]=value
        elif key=='error_type' and value in ERRORS:result[key]=value
        else:raise ValueError('Non-metadata diagnostic field rejected')
    return result

class Diagnostics:
    def __init__(self,root='/var/lib/muse-core2-bridge/diagnostics',limit=128*1024,backups=3):
        self.root=Path(root);self.root.mkdir(mode=0o700,parents=True,exist_ok=True)
        self.limit=max(1024,limit);self.backups=min(3,max(1,backups));self.jobs=queue.Queue(128)
        self.lock=threading.Lock();self.counts=collections.Counter();self.dropped=0;self.write_errors=0;self.written=0
        try:self.boot=job_fingerprint(Path('/proc/sys/kernel/random/boot_id').read_text().strip())
        except OSError:self.boot=0
        self.stop=threading.Event();self.thread=threading.Thread(target=self.run,name='muse-diagnostics',daemon=True);self.thread.start()
    def record(self,event,job='',**fields):
        stamp=int(time.time());value=checked(event,job,fields);value.update(boot=self.boot,up_ms=int(time.monotonic()*1000),utc=stamp if 1735689600<=stamp<=4294967295 else 0)
        try:self.jobs.put_nowait(value);return True
        except queue.Full:
            with self.lock:self.dropped+=1
            return False
    def snapshot(self):
        with self.lock:return dict(written=self.written,dropped=self.dropped,write_errors=self.write_errors,queued=self.jobs.qsize(),counts=dict(self.counts))
    def rotate(self):
        current=self.root/'events.jsonl'
        for n in range(self.backups,0,-1):
            source=self.root/('events.jsonl' if n==1 else 'events.%d.jsonl'%(n-1))
            if source.exists():os.replace(source,self.root/('events.%d.jsonl'%n))
    def run(self):
        try:os.setpriority(os.PRIO_PROCESS,threading.get_native_id(),10)
        except (OSError,AttributeError):pass
        last_sync=0.
        while not self.stop.is_set() or not self.jobs.empty():
            try:value=self.jobs.get(timeout=.2)
            except queue.Empty:continue
            try:
                path=self.root/'events.jsonl';data=json.dumps(value,separators=(',',':'))+'\n'
                if path.exists() and path.stat().st_size+len(data.encode())>self.limit:self.rotate()
                fd=os.open(path,os.O_WRONLY|os.O_CREAT|os.O_APPEND,0o600)
                with os.fdopen(fd,'a',encoding='utf8') as output:
                    output.write(data);output.flush()
                    if value['event'].endswith('error') or time.monotonic()-last_sync>=2:
                        os.fsync(output.fileno());last_sync=time.monotonic()
                with self.lock:self.written+=1;self.counts[value['event']]+=1
            except (OSError,ValueError):
                with self.lock:self.write_errors+=1
            finally:self.jobs.task_done()
    def close(self):
        self.stop.set();self.thread.join(5)

_logger=None
_lock=threading.Lock()
_retry_after=0.
def record(event,job='',**fields):
    global _logger,_retry_after
    try:
        if os.name=='nt' or (_logger is None and time.monotonic()<_retry_after):return False
        if _logger is None:
            with _lock:
                if _logger is None:_logger=Diagnostics()
        return _logger.record(event,job,**fields)
    except Exception:
        if _logger is None:_retry_after=time.monotonic()+30
        return False

def resource_fields():
    result={}
    try:
        for line in Path('/proc/meminfo').read_text().splitlines():
            if line.startswith('MemAvailable:'):result['free_kb']=int(line.split()[1]);break
        result['load_milli']=int(os.getloadavg()[0]*1000)
    except (OSError,ValueError,AttributeError):pass
    return result
