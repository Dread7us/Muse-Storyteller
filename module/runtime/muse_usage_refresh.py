"""Local receipt for Core2 paired Wi-Fi checks; no PC/browser queue."""
import contextlib,fcntl,json,os
from pathlib import Path

class Refresh:
 def __init__(self,directory='/var/lib/muse-core2-bridge'):
  self.root=Path(directory);self.root.mkdir(parents=True,exist_ok=True);self.path=self.root/'usage-refresh.json'
 @contextlib.contextmanager
 def state(self):
  with (self.root/'usage-refresh.lock').open('a') as lock:
   fcntl.flock(lock,fcntl.LOCK_EX)
   try:
    try:s=json.loads(self.path.read_text())
    except (OSError,ValueError):s={'status':'idle','last_sync':''}
    before=json.dumps(s,sort_keys=True)
    yield s
    if json.dumps(s,sort_keys=True)==before:return
    tmp=self.path.with_suffix('.tmp');tmp.write_text(json.dumps(s));os.chmod(tmp,0o600);os.replace(tmp,self.path)
   finally:fcntl.flock(lock,fcntl.LOCK_UN)
 def snapshot(self):
  with self.state() as s:
   if s.get('status') in ('queued','checking'):s.update(status='idle',id='',note='Use Check now on the M5 over Wi-Fi.')
   paired=s.get('source')=='paired-wifi' or s.get('note')=='Muse reading updated over Wi-Fi.'
   return {'supported':True,'status':s.get('status','idle'),'pending':False,'note':'Muse reading updated over Wi-Fi.' if paired else 'Check now uses the paired Muse over Wi-Fi.','last_sync':s.get('last_sync',''),'source':'paired-wifi' if paired else 'unverified'}
 def paired_sync(self,label):
  with self.state() as s:s.clear();s.update(status='done',last_sync=label,source='paired-wifi',note='Muse reading updated over Wi-Fi.')

if __name__=='__main__':
 import sys
 if len(sys.argv)!=2 or sys.argv[1]!='status':raise SystemExit('PC/browser usage syncing is retired. Use Check now on the M5.')
 print(json.dumps(Refresh().snapshot()))
