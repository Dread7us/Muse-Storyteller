"""Decoder-loop regression, immutable originals, ordered backlog and completion receipts."""
import ast
import json
import queue
import shutil
import subprocess
import sys
import tempfile
import threading
import types
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'module/runtime'))
from muse_transcript_quality import readable, NOTICE
from muse_transcript_polish import reflow
from muse_playback_receipts import PlaybackReceipts
from muse_recorder import Recorder
from muse_whisper_asr import WhisperASR, RATE

class TranscriptionQuality(unittest.TestCase):
    def test_runaway_word_and_phrase_are_flagged_without_guessing(self):
        for bad in ('still '*180, 'we are still here '*20):
            actual, bad_output = readable('Before. '+bad+' After.')
            self.assertTrue(bad_output)
            self.assertEqual(actual, 'Before. '+NOTICE+'  After.')

    def test_ordinary_repetition_codes_and_digits_are_untouched(self):
        for text in ('No no, do not turn it off. Still, it is still blue.',
                     'SCP 9 1 9 2. 0 '*30, 'zero '*16, 'nine one '*20,
                     'A '*5, 'The red door. The red door.'):
            self.assertEqual(readable(text), (text, False))

    def test_noise_cues_do_not_become_dictated_words(self):
        self.assertEqual(reflow(['*Music*','[Silence]','The lantern is blue.']), 'The lantern is blue.')

    @patch('muse_recorder.shutil.disk_usage', return_value=types.SimpleNamespace(free=10**10))
    def test_old_inactive_error_cannot_keep_a_ghost_backlog(self, _):
        with tempfile.TemporaryDirectory() as folder:
            r=Recorder(folder);r.prepare(False,purpose='transcribe');r.released()
            r.state.update(state='error',decoding=True,queued=6,capture_live=True);r.persist()
            restored=Recorder(folder)
            self.assertEqual(restored.state['state'],'error')
            self.assertFalse(restored.state['decoding']);self.assertFalse(restored.state['capture_live'])
            self.assertEqual(restored.state['queued'],0)

    @patch('muse_recorder.shutil.disk_usage', return_value=types.SimpleNamespace(free=10**10))
    def test_raw_and_original_survive_while_formatted_readback_is_safe(self, _):
        with tempfile.TemporaryDirectory() as folder:
            r=Recorder(folder);r.prepare(False,purpose='transcribe')
            raw='and you are '+'still '*200
            r.append_translation(raw,dict(original='Unsicherer Text.',language='de',language_name='German',confidence=.6))
            original=(r.folder/'transcript.txt').read_bytes()
            english=(r.folder/'english.txt').read_bytes()
            r.released();view=r.snapshot(page=0)
            self.assertIn(NOTICE,view['text']);self.assertNotIn('still still',view['text'])
            self.assertIn('still still',r.snapshot(page=0,view=2)['text'])
            self.assertEqual((r.folder/'transcript.txt').read_bytes(),original)
            self.assertEqual((r.folder/'english.txt').read_bytes(),english)
            self.assertFalse(r.state['decoding']);self.assertEqual(r.state['queued'],0)
            self.assertTrue(json.loads((r.folder/'languages.jsonl').read_text())['repeated_speech'])

    @patch('muse_recorder.shutil.disk_usage', return_value=types.SimpleNamespace(free=10**10))
    def test_explicit_english_is_not_falsely_claimed_as_detected(self, _):
        with tempfile.TemporaryDirectory() as folder:
            r=Recorder(folder);r.prepare(False,purpose='transcribe')
            r.append_translation('The lantern is blue.',dict(original='The lantern is blue.',language='en',language_name='English',confidence=None,language_selected=True))
            r.released()
            self.assertIsNone(r.state['confidence'])
            self.assertTrue(json.loads((r.folder/'languages.jsonl').read_text())['language_selected'])

    def test_backlog_coalesces_in_order_without_losing_audio_or_end_marker(self):
        r=WhisperASR.__new__(WhisperASR)
        r.jobs=queue.Queue(12);r.epoch=7;r.multilingual=True;r.failure=None;r.finished=threading.Event()
        for value in range(9):r._enqueue(bytes([value])*RATE*4,False)
        r._enqueue(None,False)
        jobs=list(r.jobs.queue)
        self.assertEqual(b''.join(j[1] for j in jobs if j[1] is not None),b''.join(bytes([i])*RATE*4 for i in range(9)))
        self.assertTrue(all(len(j[1])<=28*RATE for j in jobs if j[1] is not None))
        self.assertIsNone(jobs[-1][1]);self.assertIsNone(r.failure)

    def test_queued_sessions_and_end_markers_are_never_combined(self):
        r=WhisperASR.__new__(WhisperASR);r.jobs=queue.Queue(12);r.epoch=7;r.multilingual=True;r.failure=None;r.finished=threading.Event()
        for job in ((6,b'a',False,True),(7,None,False,True),(7,b'b',False,True)):r.jobs.put_nowait(job)
        r._enqueue(b'c',False)
        self.assertEqual(len(r.jobs.queue),4)

class BenchLanguageControl(unittest.TestCase):
    def test_language_test_edge_reaches_the_display_task(self):
        source=(ROOT/'firmware/overlay/esp32/components/muse/muse_ui.c').read_text()
        import re
        limit=int(re.search(r'void muse_ui_bench_playback\(int action\).*?action<=(\d+)',source).group(1))
        self.assertGreaterEqual(limit,88)
        ui=(ROOT/'firmware/overlay/esp32/components/muse/muse_transcribe_ui.inc').read_text()
        self.assertIn('action == 88',ui)
        self.assertIn('transcribe_action(19)',ui)

class ReceiptRecovery(unittest.TestCase):
    def test_lost_terminal_event_can_be_queried_only_for_its_generation(self):
        r=PlaybackReceipts();r.finish(7,'done')
        self.assertEqual(r.fields(7)['playback_result'],'done')
        self.assertTrue(r.fields(7)['playback_result_joined'])
        self.assertIsNone(r.fields(8)['playback_result'])
        r.clear();self.assertIsNone(r.fields(7)['playback_result'])

    def test_cache_is_bounded_and_keeps_errors_distinct(self):
        r=PlaybackReceipts()
        for generation in range(1,30):r.finish(generation,'error' if generation==29 else 'done')
        self.assertEqual(len(r.results),16)
        self.assertIsNone(r.fields(1)['playback_result'])
        self.assertEqual(r.fields(29)['playback_result'],'error')

    def test_production_controller_cannot_treat_idle_as_completed(self):
        cc=shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
        if not cc:self.skipTest('Linux CI compiles the production receipt policy')
        source=r'''#include <assert.h>
#include "muse_playback_receipt.h"
int main(void) {
 unsigned missing=0;
 assert(muse_playback_receipt(7,7,0,false,0,true,&missing)==MUSE_RECEIPT_WAIT);
 assert(muse_playback_receipt(7,7,6,true,1,true,&missing)==MUSE_RECEIPT_WAIT);
 assert(muse_playback_receipt(7,0,7,false,1,false,&missing)==MUSE_RECEIPT_WAIT);
 assert(muse_playback_receipt(7,7,0,false,0,true,&missing)==MUSE_RECEIPT_WAIT);
 assert(missing==0);
 assert(muse_playback_receipt(7,0,7,true,1,false,&missing)==MUSE_RECEIPT_DONE);
 assert(muse_playback_receipt(7,0,7,true,3,false,&missing)==MUSE_RECEIPT_FAILED);
 assert(muse_playback_receipt(7,0,0,false,0,false,&missing)==MUSE_RECEIPT_WAIT);
 assert(muse_playback_receipt(7,0,0,false,0,false,&missing)==MUSE_RECEIPT_FAILED);
 return 0;
}'''
        with tempfile.TemporaryDirectory() as folder:
            p=Path(folder)/'receipt.c';p.write_text(source);exe=p.with_suffix('')
            subprocess.run([cc,'-std=c11','-I',str(ROOT/'firmware/overlay/esp32/components/muse'),str(p),'-o',str(exe)],check=True,capture_output=True)
            subprocess.run([str(exe)],check=True,capture_output=True)

if __name__=='__main__':unittest.main()
