"""Production inbox eviction/deduplication and atomic full-text archive."""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'module/runtime'))
from muse_memory_store import Store
from muse_notifications_store import Notifications


class InboxModel(unittest.TestCase):
    def test_production_inbox_survives_replay_revisions_and_overflow(self):
        code=r'''
        #include <assert.h>
        #include <stdio.h>
        #include "muse_notifications_model.h"
        int main(void){
          muse_notifications_model_t m={0};
          assert(muse_notify_offer(&m,"a","Blue lantern",1,false)==0);
          assert(muse_notify_unread(&m)==1&&!m.items[0].announced);
          assert(muse_notify_offer(&m,"a","Blue lantern",2,false)==-2);
          assert(m.sequence==1);
          assert(muse_notify_offer(&m,"a","Blue lantern updated",3,true)==0);
          assert(m.items[0].announced&&m.items[0].received==3);
          /* Deletion retains the seen ledger: replay cannot resurrect it. */
          memset(&m.items[0],0,sizeof(m.items[0]));
          assert(muse_notify_offer(&m,"a","Blue lantern updated",4,false)==-2);
          assert(muse_notify_offer(&m,"","x",0,false)==-1);
          char huge[MUSE_NOTIFY_FULL+2];memset(huge,'x',sizeof(huge)-1);huge[sizeof(huge)-1]=0;
          assert(muse_notify_offer(&m,"oversize",huge,0,false)==-1);
          huge[MUSE_NOTIFY_FULL]=0;
          assert(muse_notify_offer(&m,"long",huge,5,false)==0);
          assert(m.items[0].shortened&&m.items[0].full_bytes==MUSE_NOTIFY_FULL);
          for(unsigned i=1;i<8;i++){char id[20];sprintf(id,"id%u",i);assert(muse_notify_offer(&m,id,"Update",i,false)==(int)i);}
          m.items[5].unread=false;
          assert(muse_notify_offer(&m,"replace-read","New update",9,false)==5&&!m.overwritten);
          assert(muse_notify_offer(&m,"replace-unread","Next update",10,false)==0&&m.overwritten==1);
          assert(muse_notify_unread(&m)==8);
          char utf8[5];muse_notify_copy(utf8,sizeof(utf8),"abc\xe2\x98\x83");assert(!strcmp(utf8,"abc"));
          muse_notify_copy(utf8,sizeof(utf8),"\xe2\x98\x83x");assert(strlen(utf8)==4);
          puts("ok");
        }
        '''
        with tempfile.TemporaryDirectory() as folder:
            src=Path(folder)/'inbox.c';src.write_text(code)
            out=Path(folder)/('inbox.exe' if os.name=='nt' else 'inbox')
            include=ROOT/'firmware/overlay/esp32/components/muse'
            cc=shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
            if cc:cmd=[cc,'-std=c11','-I'+str(include),str(src),'-o',str(out)]
            elif shutil.which('cl'):cmd=['cl','/nologo','/std:c11','/I'+str(include),str(src),'/Fe:'+str(out)]
            else:self.skipTest('Native C compiler required')
            r=subprocess.run(cmd,cwd=folder,capture_output=True,text=True)
            self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            r=subprocess.run([str(out)],capture_output=True,text=True,timeout=10)
            self.assertEqual(r.returncode,0,r.stdout+r.stderr)


class UpdateArchive(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.store=Store(self.temp.name,reserve=0);self.addCleanup(self.store.close)
        self.updates=Notifications(self.store);self.key='a'*32
        self.active=self.store.active

    def put(self,text,key=None):
        key=key or self.key;offset=0;answer=None
        # Split at characters, with strict byte offsets on the wire.
        while text:
            part=text[:50];text=text[50:]
            answer=self.updates.handle(dict(op='nput',chat=key,part=part,offset=offset,finish=not text))
            offset+=len(part.encode('utf8'))
        return answer

    def test_chunked_utf8_roundtrip_has_no_missing_or_duplicate_words(self):
        text=('A blue lantern. Snowman \u2603. '*150)+'The end.'
        self.assertTrue(self.put(text)['stored'])
        pieces=[];offset=0
        while True:
            reply=self.updates.handle(dict(op='nget',chat=self.key,offset=offset))
            pieces.append(reply['text']);offset=reply['next']
            if not reply['more']:break
        self.assertEqual(''.join(pieces),text)
        self.assertEqual(offset,len(text.encode('utf8')))

    def test_retries_and_restart_are_idempotent(self):
        data=dict(op='nput',chat=self.key,part='First ',offset=0,finish=False)
        self.updates.handle(data);self.updates.handle(data)
        self.assertEqual(self.updates.handle(dict(data,part='last.',offset=6,finish=True))['stored'],True)
        reopened=Notifications(self.store)
        self.assertTrue(reopened.handle(data)['stored'])
        self.assertEqual(reopened.handle(dict(op='nget',chat=self.key))['text'],'First last.')
        self.assertEqual(self.store.db.execute('select count(*) from notifications').fetchone()[0],1)

    def test_partial_upload_never_becomes_a_saved_message(self):
        self.updates.handle(dict(op='nput',chat=self.key,part='Partial',offset=0,finish=False))
        self.assertEqual(self.store.db.execute('select count(*) from notifications').fetchone()[0],0)
        with self.assertRaises(ValueError):Notifications(self.store).handle(dict(op='nput',chat=self.key,part='end',offset=7,finish=True))

    def test_conflicting_repeat_and_invalid_byte_offsets_fail(self):
        self.updates.handle(dict(op='nput',chat=self.key,part='Hi',offset=0,finish=False))
        for part,offset in [('Ho',0),('x',9)]:
            with self.assertRaises(ValueError):self.updates.handle(dict(op='nput',chat=self.key,part=part,offset=offset,finish=True))

    def test_notifications_do_not_pollute_chats_context_or_usage(self):
        self.put('Private reminder')
        self.assertEqual(self.store.active,self.active)
        self.assertEqual(self.store.db.execute('select count(*) from messages').fetchone()[0],0)
        self.assertEqual(self.store.db.execute('select count(*) from chats').fetchone()[0],1)

    def test_read_and_delete_are_scoped_and_idempotent(self):
        self.put('Keep');self.put('Remove','b'*32)
        self.updates.handle(dict(op='nread',chat=self.key))
        self.assertEqual(self.store.db.execute('select unread from notifications where key=?',(self.key,)).fetchone()[0],0)
        for _ in range(2):self.updates.handle(dict(op='ndel',chat='b'*32))
        self.assertEqual(self.updates.handle(dict(op='nget',chat=self.key))['text'],'Keep')

    def test_bounded_archive_retains_latest_256(self):
        for n in range(260):self.put('Update',f'{n:032x}')
        self.assertEqual(self.store.db.execute('select count(*) from notifications').fetchone()[0],256)
        self.assertIsNone(self.store.db.execute('select key from notifications where key=?',('0'*32,)).fetchone())

    def test_full_disk_keeps_old_updates(self):
        self.put('Keep')
        def no_room():raise ValueError('Full')
        self.store._room=no_room
        with self.assertRaises(ValueError):self.put('New','b'*32)
        self.assertEqual(self.updates.handle(dict(op='nget',chat=self.key))['text'],'Keep')

    def test_module_clock_rollback_does_not_prune_newer_receipts_first(self):
        self.put('Earlier receipt')
        old=self.store.db.execute('select received from notifications').fetchone()[0]
        with patch('muse_notifications_store.time.time',return_value=1):
            self.put('Newer receipt','b'*32)
        latest=self.store.db.execute('select key,received from notifications order by received desc limit 1').fetchone()
        self.assertEqual(latest[0],'b'*32)
        self.assertGreater(latest[1],old)

    def test_invalid_inputs_cannot_create_files_or_rows(self):
        for data in [dict(op='ndel',chat='../x'),dict(op='nput',chat=self.key,part='\0',offset=0,finish=True),dict(op='nput',chat=self.key,part='x'*257,offset=0,finish=True)]:
            with self.assertRaises(ValueError):self.updates.handle(data)
        self.assertEqual(self.store.db.execute('select count(*) from notifications').fetchone()[0],0)
