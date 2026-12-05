import json
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'module/runtime'))
from muse_offline_chat import OfflineChat, pages
from muse_recorder import Recorder


class Client:
    calls = []
    def __init__(self, check):
        self.check = check
    def generate(self, prompt):
        self.check()
        self.calls.append(prompt)
        return 'Four. The blue lantern is on the table.'
    def close(self):
        pass


class OfflineTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        Client.calls = []
        self.chat = OfflineChat(self.tmp.name, factory=Client)
    def tearDown(self):
        self.chat.close()
        self.tmp.cleanup()
    def wait(self):
        limit = time.monotonic()+3
        while self.chat.busy and time.monotonic() < limit:
            time.sleep(.005)
        self.assertFalse(self.chat.busy)
    def ask(self, q='What is two plus two?', key='a'*24):
        self.chat.handle(dict(op='loask', query=q, key=key))
        self.wait()
    def test_saved_answer_and_retry_identity(self):
        self.ask()
        self.ask()
        self.assertEqual(len(Client.calls), 1)
        self.assertEqual(self.chat.snapshot()['state'], 'done')
        self.assertIn('Four.', self.chat.snapshot()['text'])
        self.assertEqual(self.chat.db.execute('SELECT count(*) FROM turns').fetchone()[0], 1)
    def test_story_metadata_uses_latest_question_and_survives_reopening(self):
        self.ask()
        self.assertFalse(self.chat.snapshot()['story'])
        self.ask('Tell me a blue lantern story.','b'*24)
        self.assertTrue(self.chat.snapshot()['story'])
        self.chat.close();self.chat=OfflineChat(self.tmp.name,factory=Client)
        self.assertTrue(self.chat.snapshot()['story'])
        self.ask('What is the history of this city?','c'*24)
        self.assertFalse(self.chat.snapshot()['story'])
    def test_changed_retry_is_rejected_without_overwrite(self):
        self.ask()
        self.ask('Different question')
        self.assertIn('retry differs', self.chat.snapshot()['note'])
        self.assertEqual(len(Client.calls), 1)
    def test_context_and_history_survive_restart(self):
        self.ask()
        identity = self.chat.selected
        self.chat.close()
        self.chat = OfflineChat(self.tmp.name, factory=Client)
        self.assertEqual(self.chat.selected, identity)
        self.ask('Where is the lantern?', 'b'*24)
        self.assertIn('Four.', Client.calls[-1])
        self.assertIn('Where is the lantern?', Client.calls[-1])
    def test_clock_changes_do_not_reorder_questions_or_read_old_answer(self):
        self.ask('First question', '1'*24)
        self.chat.db.execute('UPDATE turns SET created=9999999999')
        self.chat.db.commit()
        self.ask('Second question', '2'*24)
        self.assertEqual(self.chat.snapshot()['key'],'2'*24)
        self.assertIn('Second question',self.chat.snapshot()['text'])
        self.assertIn('First question',Client.calls[-1])
    def test_history_is_preserved_while_prompt_is_bounded(self):
        for n in range(12):
            self.ask(('Question %d '%n)*25, '%024x'%n)
        self.assertEqual(self.chat.db.execute('SELECT count(*) FROM turns').fetchone()[0], 12)
        self.assertLess(len(Client.calls[-1]), 2800)
    def test_new_previous_and_next_are_separate_from_muse(self):
        self.ask()
        first = self.chat.selected
        self.chat.handle(dict(op='lonew'))
        second = self.chat.selected
        self.assertNotEqual(first, second)
        self.chat.handle(dict(op='loprev'))
        self.assertEqual(first, self.chat.selected)
        self.chat.handle(dict(op='lonext'))
        self.assertEqual(second, self.chat.selected)
        self.assertEqual(sorted(p.name for p in Path(self.tmp.name).iterdir()), ['chats.sqlite3'])
    def test_unicode_pages_reconstruct_exact_text(self):
        text = ('Café lantern 🕯. '*200)
        self.assertEqual(''.join(pages(text)), text)
        self.assertTrue(all(len(p.encode('utf8')) <= 768 for p in pages(text)))
    def test_cancel_releases_client_before_idle(self):
        closed = threading.Event()
        class Slow(Client):
            def generate(self, prompt):
                while True:
                    self.check()
                    time.sleep(.005)
            def close(self):
                closed.set()
        self.chat.factory = Slow
        self.chat.handle(dict(op='loask', query='Tell me a story', key='c'*24))
        self.chat.handle(dict(op='locancel'))
        self.wait()
        self.assertTrue(closed.is_set() or not Client.calls)
        self.assertEqual(self.chat.snapshot()['state'], 'cancelled')
        self.assertIn('Tell me a story', self.chat.snapshot()['text'])
    def test_full_recorded_question_not_just_last_page(self):
        with tempfile.TemporaryDirectory() as folder:
            r = Recorder(folder)
            r.prepare(False, purpose='chat')
            for n in range(20):
                r.append('Sentence %d has a blue lantern on the table.'%n, elapsed=n)
            r.released()
            text = r.question(r.state['id'])
            self.assertIn('Sentence 0 ', text)
            self.assertIn('Sentence 19 ', text)
            self.assertGreater(len(text), 768)
            self.assertNotIn('[00:', text)
            self.chat.handle(dict(op='loaskrec', key='d'*24, chat=r.state['id']), r)
            self.wait()
            self.assertIn('Sentence 0 ', Client.calls[-1])
            self.assertIn('Sentence 19 ', Client.calls[-1])
    def test_recording_must_finish_before_local_answer(self):
        with tempfile.TemporaryDirectory() as folder:
            r = Recorder(folder)
            r.prepare(False, purpose='chat')
            self.chat.handle(dict(op='loaskrec', key='e'*24, chat=r.state['id']), r)
            self.assertFalse(self.chat.busy)
            self.assertIn('final recorded words', self.chat.snapshot()['note'])
            r.released()
    def test_interrupted_request_never_runs_again_automatically(self):
        self.ask()
        self.chat.db.execute("UPDATE turns SET state='thinking',answer=''")
        self.chat.db.commit()
        self.chat.close()
        Client.calls=[]
        self.chat=OfflineChat(self.tmp.name, factory=Client)
        self.assertIn('Interrupted', self.chat.snapshot()['text'])
        self.assertEqual(Client.calls, [])
        self.assertFalse(self.chat.busy)
    def test_invalid_and_long_requests_do_not_overwrite_history(self):
        self.ask()
        self.chat.handle(dict(op='loask', query='x'*1801, key='f'*24))
        self.assertEqual(self.chat.db.execute('SELECT count(*) FROM turns').fetchone()[0], 1)
        self.assertIn('shorter', self.chat.snapshot()['note'])
    def test_chat_question_is_not_auto_cleaned(self):
        with tempfile.TemporaryDirectory() as folder:
            r=Recorder(folder)
            r.prepare(False,purpose='chat')
            r.append('Original question.',elapsed=1)
            r.released()
            r.review_if_idle(lambda:True)
            self.assertIsNone(r.review_thread)
            self.assertIn('Original question.',r.question(r.state['id']))

if __name__=='__main__':
    unittest.main()
