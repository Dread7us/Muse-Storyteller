import ast,json,sys,tempfile,threading,unittest,types
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'module/runtime'))
from muse_recorder import Recorder
tree=ast.parse((ROOT/'module/runtime/muse_voice_bridge.py').read_text(encoding='utf8'))
engine=next(n for n in tree.body if isinstance(n,ast.ClassDef) and n.name=='Engine')
fn=next(n for n in engine.body if isinstance(n,ast.FunctionDef) and n.name=='recorder_command')
space={};exec(compile(ast.Module(body=[fn],type_ignores=[]),'<production recorder command>','exec'),space)
recorder_command=space['recorder_command']

class OfflineNotes(unittest.TestCase):
 def test_live_tail_and_original_are_available_during_recording(self):
  with tempfile.TemporaryDirectory() as folder:
   r=Recorder(folder);r.prepare(False)
   for n in range(70):r.append('Phrase %d: the blue lantern stays on the table. Café.'%n,elapsed=n)
   v=r.snapshot(page=10**9,original=True)
   self.assertTrue(v['active']);self.assertEqual(v['page'],v['pages']-1)
   self.assertIn('Phrase 69:',v['text']);self.assertIn('Café',v['text'])
   self.assertTrue((r.folder/'transcript.txt').exists())
   self.assertEqual((r.folder/'transcript.txt').read_text(encoding='utf8').count('Phrase '),70)
 def test_live_command_uses_local_recorder_and_never_archive(self):
  class FakeRecorder:
   state={"purpose":"note"}
   def review_if_idle(self,idle):pass
   def snapshot(self,**kw):return kw
  e=types.SimpleNamespace(lock=threading.RLock(),ready=True,failure=None,session='fixture',recorder=FakeRecorder())
  result=recorder_command(e,{'session':'fixture','data':{'op':'reclive'}})
  self.assertEqual(result,{'page':10**9,'original':True})
 def test_browsing_retains_the_requested_original(self):
  with tempfile.TemporaryDirectory() as folder:
   r=Recorder(folder);r.prepare(False);r.append('Original words.',elapsed=1)
   r.state.update(active=False,state='saved');r.persist()
   (r.folder/'reviewed.txt').write_text('An AI copy.',encoding='utf8')
   self.assertIn('Original words.',r.select(0,original=True)['text'])
   self.assertEqual(r.select(0,original=False)['text'],'An AI copy.')

if __name__=='__main__':unittest.main()
