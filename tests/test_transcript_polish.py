import hashlib
import json
import sys
import tempfile
import threading
import unittest
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'module/runtime'))
from muse_transcript_polish import acceptable,reflow,polish,status,current_copy,tokens
from muse_whisper_asr import Segmenter,multilingual_decode,RATE
from muse_recorder import Recorder

class PolishTests(unittest.TestCase):
    def test_capture_chunks_are_rejoined_without_losing_words(self):
        parts=['I am checking the.','that the recorder stays awake.','It keeps my notes.','[Music].']
        result=reflow(parts)
        self.assertNotIn('the. that',result)
        self.assertNotIn('[Music]',result)
        self.assertEqual(tokens(result),tokens(' '.join(parts[:-1])))

    def test_paragraphs_group_sentences_instead_of_every_capture_chunk(self):
        parts=['This is sentence number %s with the blue lantern beside the river.'%n for n in range(20)]
        result=reflow(parts)
        self.assertGreater(result.count('\n\n'),0)
        self.assertLess(result.count('\n\n'),len(parts)-1)
        self.assertEqual(tokens(result),tokens(' '.join(parts)))

    def test_guards_reject_missing_facts_numbers_negations_and_unrelated_loops(self):
        source='I did not pay twelve dollars for 3 red lamps. The yellow notebook stays on the table.'
        self.assertTrue(acceptable(source,source))
        for output in [source.replace('not ',''),source.replace('twelve','twenty'),source.replace('3','4'),source.split('.')[0]+'.','Arduino IDE. '*30,'Sure. '+source]:
            self.assertFalse(acceptable(source,output),output)

    def test_all_sections_finish_and_bad_edits_fall_back(self):
        class Client:
            def generate(self,prompt):return 'Arduino IDE. '*30
            def close(self):pass
        with tempfile.TemporaryDirectory() as directory:
            folder=Path(directory);text=' '.join('Sentence %s has a blue lantern and a yellow notebook.'%i for i in range(20))
            source=folder/'english.txt';source.write_text(text);before=source.read_bytes()
            polish(folder,lambda:True,threading.Event(),lambda _:Client())
            report=status(folder)
            self.assertEqual(report['state'],'done');self.assertEqual(report['done'],report['total'])
            self.assertEqual(report['rejected'],report['total'])
            self.assertEqual(tokens((folder/'polished.txt').read_text()),tokens(text))
            self.assertEqual(source.read_bytes(),before)

    def test_cancelled_cleanup_resumes_and_stale_copy_is_never_used(self):
        cancel=threading.Event();calls=[]
        class Client:
            def __init__(self,stop=False):self.stop=stop;self.count=0
            def generate(self,prompt):
                self.count+=1;calls.append(prompt)
                if self.stop and self.count==2:cancel.set()
                return prompt.split('Text: ',1)[1]
            def close(self):pass
        with tempfile.TemporaryDirectory() as directory:
            folder=Path(directory);source=folder/'english.txt';source.write_text(' '.join('Sentence %s has ten words beside a river and tree.'%i for i in range(20)))
            polish(folder,lambda:True,cancel,lambda _:Client(True))
            self.assertEqual(status(folder)['state'],'deferred');self.assertEqual(status(folder)['done'],1)
            cancel.clear();polish(folder,lambda:True,cancel,lambda _:Client())
            self.assertEqual(status(folder)['state'],'done');self.assertIsNotNone(current_copy(folder))
            self.assertEqual(len(calls),status(folder)['total']+1)
            source.write_text(source.read_text()+' New words.')
            self.assertIsNone(current_copy(folder))

    def test_saved_views_and_playback_source_remain_separate(self):
        with tempfile.TemporaryDirectory() as directory:
            recorder=Recorder(directory);recorder.prepare(False,'transcribe')
            metadata=dict(original='La luz azul está encendida.',language='es',language_name='Spanish',confidence=.9)
            recorder.append_translation('The blue light is on.',metadata);recorder.released()
            raw=(recorder.folder/'english.txt').read_bytes()
            formatted=recorder.snapshot(page=0,view=3)['text']
            (recorder.folder/'polished.txt').write_text('The blue light is on!')
            (recorder.folder/'polish.json').write_text(json.dumps(dict(state='done',source_sha256=hashlib.sha256(raw).hexdigest())))
            self.assertEqual(recorder.snapshot(page=0,view=4)['text'],'The blue light is on!')
            self.assertEqual(recorder.snapshot(page=0,view=3)['text'],formatted)
            self.assertIn('La luz',recorder.snapshot(page=0,original=True)['text'])
            self.assertEqual((recorder.folder/'english.txt').read_bytes(),raw)

    def test_unexpected_model_error_releases_resources_and_preserves_text(self):
        closed=[]
        class Client:
            def generate(self,prompt):raise KeyError('model response')
            def close(self):closed.append(True)
        with tempfile.TemporaryDirectory() as directory:
            folder=Path(directory);source=folder/'english.txt';source.write_text('The blue lantern stays on the table.')
            before=source.read_bytes()
            polish(folder,lambda:True,threading.Event(),lambda _:Client())
            self.assertEqual(status(folder)['state'],'error')
            self.assertEqual(status(folder)['error_type'],'KeyError')
            self.assertEqual(source.read_bytes(),before);self.assertEqual(closed,[True])

class CaptureContextTests(unittest.TestCase):
    def test_soft_cut_waits_for_a_word_gap_and_hard_limit_is_bounded(self):
        jobs=[];segmenter=Segmenter(lambda *x:jobs.append(x),max_seconds=12,silence=.4,soft_seconds=4)
        segmenter.begin()
        for _ in range(410):segmenter.feed(b'\1\0'*160,-20)
        self.assertEqual(jobs,[])
        for _ in range(13):segmenter.feed(b'\0'*320,-80)
        self.assertEqual(len(jobs),1);self.assertFalse(jobs[0][1])
        self.assertGreater(len(jobs[0][0]),4*RATE)

    def test_low_confidence_fragment_does_not_flip_spanish_to_english(self):
        calls=[]
        def decode(pcm,task,language=0):
            calls.append((task,language))
            if task==50358:return 'the window',{}
            if language:return 'la ventana',dict(language='es',language_name='Spanish',language_token=50262,confidence=1.)
            return 'the van',dict(language='en',language_name='English',language_token=50259,confidence=.36)
        text,metadata,held=multilingual_decode(b'',decode,50262)
        self.assertEqual(text,'the window');self.assertEqual(held,50262)
        self.assertEqual(metadata['original'],'la ventana');self.assertEqual(metadata['confidence'],.36)
        self.assertTrue(metadata['language_held']);self.assertEqual(calls[-1],(50358,50262))

if __name__=='__main__':unittest.main()
