"""Compile the production active-playback response handler and exercise rejection."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

class PlaybackProbe(unittest.TestCase):
    def test_rejected_probe_joins_and_wrong_identity_is_ignored(self):
        cc=shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
        if not cc:self.skipTest('Linux CI compiles the production probe handler')
        source=(ROOT/'firmware/overlay/esp32/components/muse/muse_module_llm.c').read_text()
        body=source[source.index('static bool playback_probe_reply('):source.index('static void fail(')]
        harness=r'''
#include <cassert>
#include <cstring>
#include <cstdint>
#include "muse_playback_receipt.h"
enum {OP_NONE,OP_SPEAK,OP_CANCEL};
enum {MUSE_LLM_EVENT_READY,MUSE_LLM_EVENT_ERROR};
enum {MUSE_MODULE_LLM_PLAYBACK_DONE=1,MUSE_MODULE_LLM_PLAYBACK_FAILED=2,MUSE_MODULE_LLM_READY=3};
struct cJSON {double valuedouble=0;char *valuestring=nullptr;};
static const cJSON *cJSON_GetObjectItemCaseSensitive(const cJSON*,const char*) {return nullptr;}
static bool cJSON_IsString(const cJSON*) {return false;}
static bool cJSON_IsNumber(const cJSON*) {return false;}
static bool cJSON_IsTrue(const cJSON*) {return false;}
struct runtime_t {
 int operation=OP_SPEAK;char probe_id[48]="probe-1",session[9]="12345678";
 uint32_t generation=7;unsigned missing_playback=0;
 int64_t deadline=100,pause_since=0,buffering_since=0;
};
struct muse_llm_reply_t {const char *request="probe-1",*session="12345678";uint32_t generation=7;int kind=MUSE_LLM_EVENT_ERROR;const cJSON *data=nullptr;};
struct muse_llm_bridge_event_t {int kind;};
static bool muse_llm_bridge_event(const muse_llm_reply_t *q,const char *session,const char *request,uint32_t generation,muse_llm_bridge_event_t *e) {
 if(strcmp(q->request,request)||strcmp(q->session,session)||q->generation!=generation)return false;
 e->kind=q->kind;return true;
}
static int playback=0,cancels=0;
static void set_playback(int p) {playback=p;}
static void set_status(int,const char*) {}
static void cancel_operation(runtime_t *r,bool failed) {assert(failed);cancels++;r->operation=OP_CANCEL;}
''' +body+r'''
int main() {
 runtime_t r;muse_llm_reply_t q;
 q.request="old-probe";assert(!playback_probe_reply(&r,&q));assert(!cancels&&!playback);
 q.request="probe-1";q.generation=6;assert(!playback_probe_reply(&r,&q));assert(!cancels&&!playback);
 q.generation=7;q.session="87654321";assert(!playback_probe_reply(&r,&q));assert(!cancels&&!playback);
 q.session="12345678";assert(playback_probe_reply(&r,&q));
 assert(cancels==1&&r.operation==OP_CANCEL&&playback==MUSE_MODULE_LLM_PLAYBACK_FAILED);
 r=runtime_t{};q.kind=MUSE_LLM_EVENT_READY;cancels=0;playback=0;
 assert(playback_probe_reply(&r,&q));assert(!cancels&&!playback&&r.operation==OP_SPEAK);
 assert(playback_probe_reply(&r,&q));assert(!cancels&&playback==MUSE_MODULE_LLM_PLAYBACK_FAILED&&r.operation==OP_NONE);
}
'''
        with tempfile.TemporaryDirectory() as folder:
            path=Path(folder)/'probe.cpp';path.write_text(harness);exe=path.with_suffix('')
            subprocess.run([cc,'-std=c++17','-I',str(ROOT/'firmware/overlay/esp32/components/muse'),str(path),'-o',str(exe)],check=True,capture_output=True)
            subprocess.run([str(exe)],check=True,capture_output=True)

if __name__=='__main__':unittest.main()
