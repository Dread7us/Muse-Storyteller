"""Private, durable local chat. No sockets, cloud calls or Muse archive access.

Inference runs on a separate worker; UART requests only submit, browse or poll.
The small on-device model receives bounded recent context, not the whole archive.
"""
import json
import os
import queue
import re
import shutil
import sqlite3
import threading
import time
import uuid
from pathlib import Path

SYSTEM = ('You are a small offline English assistant on a handheld device. '
          'Answer clearly and briefly in plain text. You have no internet, email, '
          'calendar or device tools. Never claim to have used those services. '
          'Use only the supplied conversation. If unsure, say so. Use US units.')


def pages(text, limit=768):
    result = []
    part = ''
    for ch in text:
        if len((part + ch).encode('utf8')) > limit:
            result.append(part)
            part = ''
        part += ch
    return result + [part] if part or not result else result


class OfflineChat:
    def __init__(self, root='/var/lib/muse-offline', factory=None, idle=lambda: True):
        self.root = Path(root)
        self.root.mkdir(mode=0o700, parents=True, exist_ok=True)
        self.lock = threading.RLock()
        self.db = sqlite3.connect(self.root / 'chats.sqlite3', check_same_thread=False)
        os.chmod(self.root / 'chats.sqlite3', 0o600)
        self.db.execute('PRAGMA journal_mode=DELETE')
        self.db.executescript('''
          CREATE TABLE IF NOT EXISTS chats(id TEXT PRIMARY KEY, created REAL);
          CREATE TABLE IF NOT EXISTS turns(key TEXT PRIMARY KEY, chat TEXT,
            question TEXT, answer TEXT DEFAULT '', state TEXT, created REAL);
          CREATE TABLE IF NOT EXISTS prefs(key TEXT PRIMARY KEY, value TEXT);
          CREATE TABLE IF NOT EXISTS display_pages(turnkey TEXT, part INTEGER,
            chat TEXT, created REAL, text TEXT, PRIMARY KEY(turnkey,part));
        ''')
        interrupted=[r[0] for r in self.db.execute("SELECT key FROM turns WHERE state IN ('queued','loading','thinking')")]
        self.db.execute("UPDATE turns SET state='interrupted' WHERE state IN ('queued','loading','thinking')")
        missing=[r[0] for r in self.db.execute('SELECT key FROM turns WHERE key NOT IN (SELECT turnkey FROM display_pages)')]
        if self.db.execute("SELECT value FROM prefs WHERE key='page_order'").fetchone()!=('sequence',):
            missing=[r[0] for r in self.db.execute('SELECT key FROM turns ORDER BY rowid')]
            self.db.execute("INSERT OR REPLACE INTO prefs VALUES ('page_order','sequence')")
        for key in set(interrupted+missing):
            self.render(key)
        self.db.commit()
        old = self.db.execute("SELECT value FROM prefs WHERE key='selected'").fetchone()
        self.selected = old[0] if old else ''
        self.factory, self.idle = factory, idle
        self.cancel = threading.Event()
        self.stopping = threading.Event()
        self.jobs = queue.Queue(1)
        self.busy = False
        self.state = 'idle'
        self.note = 'Small local AI / no internet'
        self.current = ''
        self.page = 0
        self.follow = True
        self.thread = threading.Thread(target=self.run, name='offline-local-chat', daemon=True)
        self.thread.start()

    def select(self, identity):
        self.selected = identity
        self.db.execute("INSERT OR REPLACE INTO prefs VALUES ('selected',?)", (identity,))
        self.db.commit()
        self.page = 0
        self.follow = True

    def new(self):
        if self.busy:
            raise ValueError('Stop the local answer before starting a new chat')
        identity = uuid.uuid4().hex
        self.db.execute('INSERT INTO chats VALUES (?,?)', (identity, time.time()))
        self.select(identity)
        self.state, self.note = 'idle', 'New local chat / hold the middle button'

    def ask(self, text, key):
        text = ' '.join(str(text).split())
        if not re.fullmatch('[0-9a-f]{24}', str(key)):
            raise ValueError('Invalid local request identity')
        if not text or len(text.encode('utf8')) > 1800:
            raise ValueError('Ask a shorter question; the original note is kept')
        old = self.db.execute('SELECT question FROM turns WHERE key=?', (key,)).fetchone()
        if old:
            if old[0] != text:
                raise ValueError('Local retry differs; original retained')
            return
        if self.busy:
            raise ValueError('Local AI is still working; wait or tap Stop')
        if shutil.disk_usage(self.root).free < 128 * 1024**2:
            raise ValueError('Storage low; existing local chats retained')
        if not self.selected:
            self.new()
        self.db.execute('INSERT INTO turns(key,chat,question,state,created) VALUES (?,?,?,?,?)',
                        (key, self.selected, text, 'queued', time.time()))
        self.render(key)
        self.db.commit()
        self.current, self.busy, self.state = key, True, 'queued'
        self.note = 'Waiting for the local model'
        self.follow = True
        self.cancel.clear()
        self.jobs.put_nowait((key, self.selected, text))

    def prompt(self, chat, question, key):
        recent = self.db.execute("SELECT question,answer FROM turns WHERE chat=? AND state='done' AND key!=? ORDER BY rowid DESC LIMIT 4", (chat, key)).fetchall()[::-1]
        history = ''
        for q, a in recent:
            history += 'User: ' + q + '\nAssistant: ' + a + '\n'
        # Trim whole old turns first; the current question is never truncated.
        while len(history) > 900 and recent:
            recent.pop(0)
            history = ''.join('User: '+q+'\nAssistant: '+a+'\n' for q, a in recent)
        return history + 'User: ' + question + '\nAssistant:'

    def render(self,key):
        row=self.db.execute('SELECT chat,question,answer,state,rowid FROM turns WHERE key=?',(key,)).fetchone()
        if not row:return
        chat,q,a,s,sequence=row
        text='You:\n'+q+'\n\nLocal AI:\n'+(a or ('[Interrupted; ask again]' if s=='interrupted' else '[Preparing local answer]' if s in ('queued','loading','thinking') else '[No answer saved]'))
        self.db.execute('DELETE FROM display_pages WHERE turnkey=?',(key,))
        self.db.executemany('INSERT INTO display_pages VALUES (?,?,?,?,?)',((key,n,chat,sequence,p) for n,p in enumerate(pages(text))))

    def snapshot(self):
        with self.lock:
            count=self.db.execute('SELECT count(*) FROM display_pages WHERE chat=?',(self.selected,)).fetchone()[0]
            count=max(1,count)
            self.page=count-1 if self.follow else min(self.page,count-1)
            row=self.db.execute('SELECT text FROM display_pages WHERE chat=? ORDER BY created,turnkey,part LIMIT 1 OFFSET ?',(self.selected,self.page)).fetchone()
            text=row[0] if row else 'Private local chat. Hold the middle button and wait for LISTENING, or tap Type. This small model cannot access Muse, email or the internet. Chats are saved automatically.'
            chats = [r[0] for r in self.db.execute('SELECT id FROM chats ORDER BY rowid')]
            index = chats.index(self.selected) if self.selected in chats else 0
            latest=self.db.execute('SELECT key,question,answer,state FROM turns WHERE chat=? ORDER BY rowid DESC LIMIT 1',(self.selected,)).fetchone() or ('','','','')
            title=self.db.execute('SELECT question FROM turns WHERE chat=? ORDER BY rowid LIMIT 1',(self.selected,)).fetchone()
            return dict(supported=True, busy=self.busy, state=self.state, note=self.note,
                        id=self.selected, key=latest[0], answer=latest[2], page=self.page,
                        story=bool(re.search(r'\b(?:story|stories|tale|fairytale|creepypasta|bedtime|fable)\b',latest[1],re.I)),
                        pages=count, text=text, older=index > 0,
                        newer=index+1 < len(chats), title=(title[0].encode('utf8')[:90].decode('utf8','ignore') if title else 'New local chat'))

    def handle(self, data, recorder=None):
        with self.lock:
            op = data.get('op')
            try:
                if op == 'loask':
                    self.ask(data.get('query', ''), data.get('key'))
                elif op == 'loaskrec':
                    if not recorder:
                        raise ValueError('Local microphone is unavailable')
                    self.ask(recorder.question(data.get('chat')), data.get('key'))
                elif op == 'lonew':
                    self.new()
                elif op == 'locancel':
                    if self.busy:
                        self.cancel.set()
                        self.note = 'Stopping safely / original question kept'
                elif op in ('loprev', 'lonext'):
                    if self.busy:
                        raise ValueError('Stop the local answer before browsing')
                    chats = [r[0] for r in self.db.execute('SELECT id FROM chats ORDER BY rowid')]
                    if chats:
                        i = chats.index(self.selected) if self.selected in chats else len(chats)-1
                        self.select(chats[max(0, min(len(chats)-1, i + (-1 if op == 'loprev' else 1)))])
                elif op == 'lopage':
                    page = int(data.get('page', 0))
                    self.follow = page >= 1000000
                    self.page = max(0, page)
                elif op != 'lostatus':
                    raise ValueError('Unsupported offline action')
            except (ValueError, OSError) as exc:
                self.note = str(exc)[:95]
                if not self.busy:
                    self.state = 'error'
            return self.snapshot()

    def run(self):
        while not self.stopping.is_set():
            try:
                job = self.jobs.get(timeout=.2)
            except queue.Empty:
                continue
            if job is None:
                break
            key, chat, question = job
            client = None
            answer, state, note = '', 'error', 'Local answer failed; question is saved. Try again.'
            def check():
                if self.cancel.is_set() or self.stopping.is_set():
                    raise InterruptedError('Local answer stopped')
                if not self.idle():
                    raise InterruptedError('Microphone or playback needs the local model')
            try:
                deadline = time.monotonic() + 100
                while True:
                    check()
                    try:
                        if self.factory:
                            client = self.factory(check)
                        else:
                            from muse_local_cleaner import LocalCleaner
                            client = LocalCleaner(check, system=SYSTEM, scope='chat', max_tokens=384)
                        break
                    except BlockingIOError:
                        if time.monotonic() >= deadline:
                            raise TimeoutError('Local model is busy')
                        time.sleep(.2)
                with self.lock:
                    self.state, self.note = 'loading', 'Loading the on-device model...'
                    prompt = self.prompt(chat, question, key)
                def ready():
                    with self.lock:self.state,self.note='thinking','Thinking locally / small Qwen model'
                client.on_ready=ready
                answer = client.generate(prompt)
                answer = answer.strip()
                if not answer or len(answer.encode('utf8')) > 2048:
                    raise ValueError('Invalid local response')
                check()
                state, note = 'done', 'Saved locally / ready to read'
            except InterruptedError:
                answer, state, note = '', 'cancelled', 'Stopped / question kept in this chat'
            except TimeoutError:
                answer, note = '', 'Local AI timed out; question saved. Ask again or use Notes.'
            except MemoryError:
                answer, note = '', 'Local memory low; question saved. Return to Muse and retry.'
            except Exception:
                answer = ''
            finally:
                if client:
                    try:
                        client.close()
                    except Exception:
                        state, note = 'error', 'Local model cleanup failed; return to Muse and retry'
                with self.lock:
                    self.db.execute('UPDATE turns SET answer=?,state=? WHERE key=?', (answer, state, key))
                    self.render(key)
                    self.db.commit()
                    self.state, self.note, self.busy = state, note, False

    def close(self):
        self.cancel.set()
        self.stopping.set()
        self.thread.join(120)
        if not self.thread.is_alive():
            self.db.close()
