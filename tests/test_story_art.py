import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import muse_vm_story_art as art

class StoryArt(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.job=Path(self.tmp.name)/'job';self.job.mkdir()
        (self.job/'source.md').write_text('# The Lantern\n\nA girl crossed the river.\n\nShe found her home.',encoding='utf8')
        self.calls=0
    def tearDown(self):self.tmp.cleanup()
    def run_image(self,directory,query):
        self.calls+=1
        self.assertIn('river',query)
        path=directory/'sheet.jpg';path.write_bytes(b'fixture');return path
    def render(self,source,output,index):
        raw=b'\xff\xd8'+bytes([index])*150;output.write_bytes(raw)
        return dict(name=output.name,bytes=len(raw),sha256=hashlib.sha256(raw).hexdigest(),width=320,height=180)
    def test_one_native_job_four_bounded_outputs_and_no_duplicate_generation(self):
        result=art.generate(self.job,self.run_image,self.render)
        self.assertEqual(result['state'],'complete');self.assertEqual(len(result['files']),4)
        self.assertEqual(result['source_sha256'],hashlib.sha256((self.job/'source.md').read_bytes()).hexdigest())
        self.assertEqual(art.generate(self.job,self.run_image,self.render),result);self.assertEqual(self.calls,1)
    def test_failure_is_terminal_art_only_and_keeps_original_story(self):
        before=(self.job/'source.md').read_bytes()
        def fail(*args):raise RuntimeError('private details must not reach device')
        result=art.generate(self.job,fail,self.render)
        self.assertEqual(result['state'],'error');self.assertEqual(result['error'],'generation_failed')
        self.assertNotIn('private details',json.dumps(result));self.assertEqual((self.job/'source.md').read_bytes(),before)
    def test_changed_script_does_not_reuse_or_regenerate_claimed_art(self):
        art.generate(self.job,self.run_image,self.render)
        (self.job/'source.md').write_text('A different story')
        with self.assertRaises(ValueError):art.generate(self.job,self.run_image,self.render)
        self.assertEqual(self.calls,1)
    def test_empty_or_oversized_script_never_starts_generator(self):
        for raw in (b'',b'a'*(art.MAX_SOURCE+1),b'a\0b',b'   '):
            (self.job/'source.md').write_bytes(raw)
            with self.assertRaises(ValueError):art.generate(self.job,self.run_image,self.render)
        self.assertEqual(self.calls,0)
    def test_native_tool_contract_and_timeout_are_bounded(self):
        from unittest.mock import patch,MagicMock
        directory=self.job/'native';directory.mkdir();(directory/'sheet.jpg').write_bytes(b'x'*128)
        proc=MagicMock();proc.wait.return_value=0
        with patch.object(art.subprocess,'Popen',return_value=proc) as launch:
            art.native_image(directory,'Safe story')
        argv=launch.call_args.args[0]
        self.assertIn('--media-subagent-output-type',argv);self.assertIn('image',argv)
        self.assertIn('--timeout-secs',argv);self.assertTrue(launch.call_args.kwargs['start_new_session'])
        self.assertEqual(json.loads(argv[argv.index('--conversation-json')+1]),[{'text':'Safe story'}])

if __name__=='__main__':unittest.main()
