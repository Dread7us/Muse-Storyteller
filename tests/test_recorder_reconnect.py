import ast
import threading
import types
import unittest
from pathlib import Path

source=Path(__file__).resolve().parents[1]/'module/runtime/muse_voice_bridge.py'
engine=next(n for n in ast.parse(source.read_text()).body if isinstance(n,ast.ClassDef) and n.name=='Engine')
method=next(n for n in engine.body if isinstance(n,ast.FunctionDef) and n.name=='submit')
scope={'Operation':lambda req:types.SimpleNamespace(req=req),'BridgeError':RuntimeError}
exec(compile(ast.Module(body=[method],type_ignores=[]),'<production submit>','exec'),scope)

class RecorderReconnect(unittest.TestCase):
    def fixture(self):
        replies=[]
        current=types.SimpleNamespace(req={'action':'record_begin'},cancel=threading.Event(),end=threading.Event())
        engine=types.SimpleNamespace(lock=threading.RLock(),failure=None,ready=True,
            session='current',retired_sessions=set(),pending=None,current=current,wake=threading.Event(),
            ready_event=lambda req,busy:replies.append(busy),fail=lambda *args:self.fail('Unexpected rejection'))
        return engine,current,replies

    def test_same_owner_health_check_keeps_recording_running(self):
        engine,current,replies=self.fixture()
        scope['submit'](engine,dict(action='hello',session='current',generation=0))
        self.assertEqual(replies,[True]);self.assertFalse(current.cancel.is_set())
        self.assertFalse(current.end.is_set());self.assertIsNone(engine.pending)

    def test_real_controller_restart_saves_final_words_before_handover(self):
        engine,current,replies=self.fixture()
        scope['submit'](engine,dict(action='hello',session='newboot',generation=0))
        self.assertTrue(current.end.is_set());self.assertFalse(current.cancel.is_set())
        self.assertEqual(engine.pending.req['session'],'newboot');self.assertTrue(engine.wake.is_set())

if __name__=='__main__':unittest.main()
