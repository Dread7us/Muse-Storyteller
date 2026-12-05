import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'module/runtime'))
from muse_recorder import Recorder
from muse_whisper_tasks import Tasks, language_name, LANGUAGES

class OfflineTranslation(unittest.TestCase):
    def test_language_tokens_and_fresh_report(self):
        self.assertEqual(len(LANGUAGES), 99)
        self.assertEqual(language_name(50262), ('es', 'Spanish'))
        with tempfile.TemporaryDirectory() as folder:
            task = Tasks(Path(folder)/'control', Path(folder)/'result')
            task.select(50358, 50262)
            self.assertEqual(task.control.read_text(), '50358 50262\n')
            task.report.write_text(json.dumps(dict(sequence=1, task=50358, language_token=50262, confidence=.92)))
            self.assertEqual(task.result(50358)['language'], 'es')
            with self.assertRaises(RuntimeError): task.result(50358)
            with self.assertRaises(RuntimeError): task.result(50359)
        with self.assertRaises(ValueError): language_name(999)

    @patch('muse_recorder.shutil.disk_usage', return_value=type('D', (), {'free': 10**10})())
    def test_original_english_and_restart_are_kept_separate(self, _):
        with tempfile.TemporaryDirectory() as folder:
            recorder = Recorder(folder)
            recorder.prepare(False, purpose='transcribe')
            recorder.append_translation('The blue lantern is on the table.',
                dict(original='La linterna azul está en la mesa.',language='es',language_name='Spanish',confidence=.93))
            recorder.released()
            self.assertIn('linterna azul', recorder.snapshot(page=0, original=True)['text'])
            english = recorder.snapshot(page=0)['text']
            self.assertEqual(english, 'The blue lantern is on the table.')
            self.assertEqual(Recorder(folder).snapshot(page=0)['text'], english)
            self.assertFalse((recorder.folder/'reviewed.txt').exists())
            recorder.review_if_idle(lambda: True)
            self.assertIsNone(recorder.review_thread)
            self.assertFalse(recorder.snapshot()['audio'])

    @patch('muse_recorder.shutil.disk_usage', return_value=type('D', (), {'free': 10**10})())
    def test_long_multibyte_pages_preserve_every_word(self, _):
        with tempfile.TemporaryDirectory() as folder:
            recorder=Recorder(folder);recorder.prepare(False,purpose='transcribe')
            words=['résumé%d'%i for i in range(1400)]
            text=' '.join(words)
            recorder.append_translation(text,dict(original=text,language='fr',language_name='French',confidence=.8))
            recorder.released();first=recorder.snapshot(page=0)
            self.assertGreater(first['pages'],1)
            restored=[]
            for page in range(first['pages']):
                view=recorder.snapshot(page=page)
                self.assertLessEqual(len(view['text'].encode('utf8')),900)
                restored.extend(view['text'].split())
            self.assertEqual(restored,words)
            self.assertEqual(recorder.snapshot(page=99999)['page'],first['pages']-1)

    @patch('muse_recorder.shutil.disk_usage', return_value=type('D', (), {'free': 10**10})())
    def test_missing_translation_metadata_cannot_be_saved_as_verified(self, _):
        with tempfile.TemporaryDirectory() as folder:
            recorder=Recorder(folder);recorder.prepare(False,purpose='transcribe')
            with self.assertRaises(ValueError):recorder.append_translation('Hello',{})
            self.assertEqual((recorder.folder/'english.txt').read_text(),'')

if __name__=='__main__':unittest.main()
