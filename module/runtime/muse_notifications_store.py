"""Private update archive, independent of conversation context and usage totals."""
import re
import time


class Notifications:
    def __init__(self, store):
        self.store = store
        self.uploads = {}
        store.db.execute('''CREATE TABLE IF NOT EXISTS notifications
          (key TEXT PRIMARY KEY, text TEXT NOT NULL, received INTEGER NOT NULL,
           unread INTEGER NOT NULL DEFAULT 1)''')
        store.db.commit()

    def handle(self, data):
        op, key = data.get('op'), data.get('chat')
        if not isinstance(key, str) or not re.fullmatch('[0-9a-f]{32}', key):
            raise ValueError('Invalid update identity')
        db = self.store.db
        if op == 'nput':
            part, offset, finish = (data.get(k) for k in ('part', 'offset', 'finish'))
            if (not isinstance(part, str) or '\0' in part or len(part.encode('utf8')) > 256
                    or type(offset) is not int or offset < 0 or type(finish) is not bool):
                raise ValueError('Invalid update part')
            if db.execute('SELECT 1 FROM notifications WHERE key=?', (key,)).fetchone():
                return {'notification': key, 'stored': True}
            now = time.monotonic()
            self.uploads = {k: v for k, v in self.uploads.items() if now-v[1] < 180}
            if key not in self.uploads:
                if offset or len(self.uploads) >= 8:
                    raise ValueError('Update assembly unavailable')
                self.uploads[key] = ['', now]
            old = self.uploads[key][0]
            encoded = old.encode('utf8')
            if offset < len(encoded):
                if encoded[offset:offset+len(part.encode('utf8'))] != part.encode('utf8'):
                    raise ValueError('Update retry differs')
                return {'notification': key, 'stored': False}
            if offset != len(encoded) or offset+len(part.encode('utf8')) > 8192:
                raise ValueError('Invalid update offset')
            text = old+part
            self.uploads[key] = [text, now]
            if finish:
                if not text.strip():
                    raise ValueError('Empty update')
                self.store._room()
                with db:
                    # The Module clock can restart in an earlier year. Keep
                    # receipt ordering stable without inventing a real date.
                    latest=db.execute('SELECT coalesce(max(received),0) FROM notifications').fetchone()[0]
                    stamp=max(int(time.time()),latest+1)
                    db.execute('INSERT INTO notifications VALUES(?,?,?,1)', (key, text, stamp))
                    db.execute('''DELETE FROM notifications WHERE key IN
                      (SELECT key FROM notifications ORDER BY received DESC,rowid DESC LIMIT -1 OFFSET 256)''')
                del self.uploads[key]
            return {'notification': key, 'stored': finish}
        row = db.execute('SELECT text FROM notifications WHERE key=?', (key,)).fetchone()
        if op == 'nget':
            offset = data.get('offset', 0)
            if not row or type(offset) is not int or offset < 0:
                raise ValueError('Update unavailable')
            raw = row[0].encode('utf8')
            if offset > len(raw) or (offset < len(raw) and raw[offset] & 0xc0 == 0x80):
                raise ValueError('Invalid update offset')
            end = min(len(raw), offset+600)
            while end < len(raw) and raw[end] & 0xc0 == 0x80:
                end -= 1
            return {'notification': key, 'text': raw[offset:end].decode('utf8'),
                    'next': end, 'more': end < len(raw)}
        if op not in ('nread', 'ndel'):
            raise ValueError('Unknown update action')
        with db:
            if op == 'ndel':
                db.execute('DELETE FROM notifications WHERE key=?', (key,))
            else:
                db.execute('UPDATE notifications SET unread=0 WHERE key=?', (key,))
        return {'notification': key, 'stored': True}
