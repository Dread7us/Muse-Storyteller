import json,os,shutil,subprocess,sys,tempfile,threading,time,unittest
from pathlib import Path
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'module/runtime'))
from muse_diagnostics import Diagnostics,checked,job_fingerprint,error_kind,error_detail

class Logging(unittest.TestCase):
 def test_transport_subcodes_preserve_the_cause_without_freeform_text(self):
  self.assertEqual(error_detail(ValueError('Invalid binary block header')),1)
  self.assertEqual(error_detail(ValueError('Native request integrity check failed')),8)
  self.assertEqual(error_detail(ValueError('Invalid native request payload')),9)
  self.assertEqual(error_detail(ValueError('private account text')),0)
  self.assertEqual(checked('native_error','',{'detail':8})['detail'],8)
 def test_error_categories_distinguish_causes_without_saving_messages(self):
  cases=[(MemoryError('private text'),1),(TimeoutError('private text'),2),(ValueError('Native integrity failed'),3),(ValueError('Native decode failed'),4),(ValueError('Word timing invalid'),5),(ValueError('paired session changed'),6),(OSError('private path'),7),(ValueError('cancel requested'),8),(ValueError('response queue busy'),9)]
  for error,wanted in cases:self.assertEqual(error_kind(error),wanted)
 def test_rejects_transcripts_credentials_urls_and_freeform_errors(self):
  for fields in ({'text':'private phrase'},{'cookie':'secret'},{'url':'https://private.invalid'},{'error_type':'my private message'},{'op':'my account identifier'}):
   with self.assertRaises(ValueError):checked('native_error','a'*24,fields)
  with self.assertRaises(ValueError):checked('private text','',{})
  with self.assertRaises(ValueError):checked('native_error','private-token',{})
 def test_fingerprint_has_same_unsigned_fnv_as_core(self):
  value=2166136261
  for byte in b'abcdef0123456789abcdef01':value=((value^byte)*16777619)&0xffffffff
  self.assertEqual(job_fingerprint('abcdef0123456789abcdef01'),value)
 def test_metadata_persists_and_rotates_with_a_fixed_budget(self):
  with tempfile.TemporaryDirectory() as folder:
   logger=Diagnostics(folder,limit=1024,backups=3)
   for n in range(80):logger.record('native_error','a'*24,code=-35,index=n,error_type='TimeoutError')
   logger.jobs.join();logger.close()
   files=list(Path(folder).glob('events*.jsonl'));self.assertLessEqual(len(files),4)
   self.assertLessEqual(sum(p.stat().st_size for p in files),4*1024)
   rows=[json.loads(line) for path in files for line in path.read_text().splitlines()]
   self.assertTrue(rows);self.assertEqual(rows[-1]['event'],'native_error')
   self.assertTrue(all('text' not in row and 'message' not in row and 'job' in row for row in rows))
   state=logger.snapshot();self.assertEqual(state['written']+state['dropped'],80);self.assertEqual(state['write_errors'],0)
 def test_slow_storage_does_not_block_submitter(self):
  with tempfile.TemporaryDirectory() as folder:
   held=threading.Event();release=threading.Event()
   def stalled(_):held.set();release.wait(2)
   with patch('muse_diagnostics.os.fsync',stalled):
    logger=Diagnostics(folder);logger.record('native_error',code=-1)
    self.assertTrue(held.wait(1));start=time.monotonic()
    for _ in range(200):logger.record('native_error',code=-1)
    self.assertLess(time.monotonic()-start,.2);self.assertGreater(logger.snapshot()['dropped'],0)
    release.set();logger.jobs.join();logger.close()
 def test_disk_failure_is_counted_and_worker_recovers(self):
  with tempfile.TemporaryDirectory() as folder:
   logger=Diagnostics(folder)
   with patch('muse_diagnostics.os.open',side_effect=OSError('synthetic disk failure')):
    logger.record('native_error',code=-1);logger.jobs.join()
   self.assertEqual(logger.snapshot()['write_errors'],1)
   logger.record('native_error',code=-2);logger.jobs.join();logger.close()
   self.assertEqual(logger.snapshot()['written'],1)
 def test_unsynchronized_clock_does_not_invent_a_calendar_date(self):
  with tempfile.TemporaryDirectory() as folder:
   logger=Diagnostics(folder)
   with patch('muse_diagnostics.time.time',return_value=12):logger.record('logger_test')
   logger.jobs.join();logger.close()
   row=json.loads((Path(folder)/'events.jsonl').read_text());self.assertEqual(row['utc'],0)
 def test_core_ring_wrap_reboot_corruption_and_deduplication(self):
  cc=shutil.which('cl') or shutil.which('cc')
  if not cc:self.skipTest('C compiler unavailable')
  header=(ROOT/'firmware/overlay/esp32/components/muse/muse_diagnostics_ring.h').as_posix()
  code=r'''
#include <assert.h>
#include "HEADER"
int main(void){muse_diag_ring_t r,saved; muse_diag_ring_init(&r);
muse_diag_event_t e={.boot=7,.uptime_s=1,.job=8,.event=11,.code=502,.stage=2000};
assert(muse_diag_append(&r,e));e.uptime_s=2;assert(muse_diag_append(&r,e));assert(r.count==1&&r.events[0].repeats==2);
e.stage=2001;assert(muse_diag_append(&r,e));assert(r.count==2);
for(unsigned i=0;i<100;i++){e.uptime_s=10+i;e.stage=(int)i;assert(muse_diag_append(&r,e));}
assert(r.count==64);unsigned oldest=(r.next+64-r.count)%64;assert(r.events[oldest].stage==36);
r.checksum=muse_diag_checksum(&r);saved=r;assert(muse_diag_valid(&saved));
saved.events[0].code^=1;assert(!muse_diag_valid(&saved));saved=r;saved.schema=9;assert(!muse_diag_valid(&saved));
saved=r;saved.count=65;assert(!muse_diag_valid(&saved));saved=r;saved.next=64;assert(!muse_diag_valid(&saved));
e.event=0;assert(!muse_diag_append(&r,e));e.event=32;assert(!muse_diag_append(&r,e));return 0;}
'''.replace('HEADER',header)
  with tempfile.TemporaryDirectory() as folder:
   p=Path(folder);(p/'test.c').write_text(code);exe=p/('test.exe' if os.name=='nt' else 'test')
   args=[cc,'/nologo','/std:c11',str(p/'test.c'),'/Fe:'+str(exe)] if Path(cc).stem.lower()=='cl' else [cc,'-std=c11',str(p/'test.c'),'-o',str(exe)]
   build=subprocess.run(args,cwd=p,capture_output=True,text=True);self.assertEqual(build.returncode,0,build.stdout+build.stderr);subprocess.run([str(exe)],check=True)

if __name__=='__main__':unittest.main()
