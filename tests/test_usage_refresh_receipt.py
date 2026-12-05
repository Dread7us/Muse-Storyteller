import importlib.util,json,sys,tempfile,types,unittest
from pathlib import Path
from unittest.mock import patch

SOURCE=Path(__file__).resolve().parents[1]/'module/runtime/muse_usage_refresh.py'

class PairedReceipt(unittest.TestCase):
 def setUp(self):
  spec=importlib.util.spec_from_file_location('paired_receipt_fixture',SOURCE)
  self.module=importlib.util.module_from_spec(spec)
  try:import fcntl
  except ImportError:fcntl=types.SimpleNamespace(LOCK_EX=1,LOCK_UN=2,flock=lambda *args:None)
  with patch.dict(sys.modules,{'fcntl':fcntl}):spec.loader.exec_module(self.module)
 def test_legacy_pending_queue_cannot_restart_a_pc_check(self):
  with tempfile.TemporaryDirectory() as d:
   p=Path(d)/'usage-refresh.json';p.write_text(json.dumps({'status':'checking','last_sync':'old label','note':'Open Chrome on your PC.'}))
   anchor=Path(d)/'usage-estimate.json';anchor.write_text('protected estimator')
   result=self.module.Refresh(d).snapshot()
   self.assertFalse(result['pending']);self.assertEqual(result['last_sync'],'old label');self.assertNotIn('Chrome',result['note'])
   self.assertEqual(anchor.read_text(),'protected estimator')
   self.assertFalse(hasattr(self.module.Refresh,'request'));self.assertFalse(hasattr(self.module.Refresh,'update'))
 def test_existing_paired_receipt_retains_its_verified_label(self):
  with tempfile.TemporaryDirectory() as d:
   p=Path(d)/'usage-refresh.json';p.write_text(json.dumps({'status':'done','last_sync':'Nov 22, 2026 11:33 PST','note':'Muse reading updated over Wi-Fi.'}))
   r=self.module.Refresh(d).snapshot();self.assertEqual(r['source'],'paired-wifi');self.assertIn('11:33',r['last_sync'])
 def test_new_paired_receipt_clears_obsolete_pc_identifiers(self):
  with tempfile.TemporaryDirectory() as d:
   p=Path(d)/'usage-refresh.json';p.write_text(json.dumps({'id':'retired queue','boot':'retired pc','status':'checking'}))
   receipt=self.module.Refresh(d);receipt.paired_sync('Nov 22, 2026 11:33 PST')
   self.assertNotIn('id',json.loads(p.read_text()));self.assertEqual(receipt.snapshot()['source'],'paired-wifi')
