"""Exercise production turn/status/revision logic with a fake clock and JSON tree."""
import shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def harness():
    source=(ROOT/'firmware/overlay/esp32/components/muse/muse_chat_session.cpp').read_text(encoding='utf8')
    tracking=source[source.index('struct task_progress_t {'):source.index('/* End reply work tracking. */')]
    final=source[source.index('static const char *reply_final_text('):source.index('EXT_RAM_BSS_ATTR static char s_final_reply')]
    done=source[source.index('static void message_done('):source.index('static const char *msg_id(')]
    binding=source[source.index('static int find_msg('):source.index('static void append_text(')]
    events=source[source.index('static const char *msg_id('):source.index('static bool on_chat_ack(')]
    history=source[source.index('static bool recover_saved_reply('):source.index('/* End saved reply recovery. */')]
    reconnect=source[source.index('static void drop_connection('):source.index('static void drain_out(void);',source.index('static void drop_connection('))]
    voice_selection=source[source.index('static void honor_offline_voice_selection('):source.index('#endif\n\nstatic void start_tts(')]
    restart=source[source.index('static void restart_reply('):source.index('static void handle(')]
    check=source[source.index('static void check_turn(void)'):source.index('/* ---- Inbound dispatch ---- */')]
    drain=source[source.index('    if (playback == MUSE_MODULE_LLM_PLAYBACK_DONE) {'):source.index('    if (playback == MUSE_MODULE_LLM_PLAYBACK_CANCELLED) {')]
    return r'''
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <string>
#include <map>
#include <vector>
#define CONFIG_MUSE_MODULE_LLM 1
#define EXT_RAM_BSS_ATTR
#define TEXT_MAX 8193
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
enum {P_IDLE,P_WAIT_REPLY,P_WAIT_FINAL,TTS_NONE,TTS_QUEUED,TTS_ACTIVE,TTS_FINISHED,M_DONE,M_TEXT,MUSE_HATCH_EV_SENT,MUSE_HATCH_EV_HEARD,MUSE_MODULE_LLM_PLAYBACK_DONE};
static const int64_t FINAL_TIMEOUT_US=15000000,REPLY_TIMEOUT_US=60000000,TEXT_REPLY_TIMEOUT_US=300000000,TEXT_TURN_CAP_US=900000000,SETTLE_US=3000000;
static const int64_t CHAT_ACK_TIMEOUT_US=25000000,CHAT_REPLY_IDLE_US=150000000,CHAT_HISTORY_INTERVAL_US=15000000,CHAT_HISTORY_TIMEOUT_US=6000000;
struct cJSON {int type=0;double valuedouble=0;std::string value;std::map<std::string,cJSON*> fields;std::vector<cJSON*> items;};
static cJSON *object(){return new cJSON;}
static cJSON *str(const char *s){auto *p=new cJSON;p->type=1;p->value=s;return p;}
static cJSON *arr(std::initializer_list<cJSON*> items){auto *p=new cJSON;p->type=2;p->items=items;return p;}
static cJSON *cJSON_GetObjectItem(cJSON *p,const char *k){return p&&p->fields.count(k)?p->fields[k]:nullptr;}
static const char *cJSON_GetStringValue(cJSON *p){return p&&p->type==1?p->value.c_str():nullptr;}
static bool cJSON_IsArray(cJSON *p){return p&&p->type==2;}
static bool cJSON_IsNumber(cJSON *p){return p&&p->type==3;}
static bool cJSON_IsFalse(cJSON *p){return p&&p->type==4;}
static int cJSON_GetArraySize(cJSON *p){return p?(int)p->items.size():0;}
static cJSON *cJSON_GetArrayItem(cJSON *p,int i){return p&&i>=0&&i<(int)p->items.size()?p->items[i]:nullptr;}
#define strlcpy test_strlcpy
#define strlcat test_strlcat
static size_t strlcpy(char *out,const char *in,size_t cap){size_t n=strlen(in);if(cap){size_t k=n<cap-1?n:cap-1;memcpy(out,in,k);out[k]=0;}return n;}
static size_t strlcat(char *out,const char *in,size_t cap){size_t n=strlen(out);return n+strlcpy(out+n,in,cap-n);}
''' + tracking + r'''
struct msg_t {char id[80]{},tail[128]{},external_key[25]{};bool done=false,native_skip=false,direct_fallback=false;int64_t direct_wait_started=0;size_t len=0;unsigned conversation_id=0,pcm_start=0,pcm_frames=0;int tts=TTS_NONE;};
struct rejected_t {bool overflow=false;};
static bool muse_chat_is_rejected(rejected_t*,const char*){return false;}
static void muse_chat_reject(rejected_t*,const char*){}
#define MAX_MSGS 8
struct turn_t {int phase=P_WAIT_REPLY,tts_msg=-1,nmsgs=1;unsigned gen=1,pcm_out=0;size_t mp3_len=0;bool text=false,native_started=false,native_direct=false,agent_busy=false,acked=false,silent=false,native_claimed=false,chat_posted=false,recovered_subscription=false;int64_t start_us=0,end_sent_us=0,chat_us=0,last_event_us=0,last_content_us=0,playback_paused_us=0,playback_pause_check=0,history_id=0,history_started_us=0,history_next_us=0,reconnect_since_us=0,chat_id=0;char *texts=nullptr,native_job[25]{},user_ids[2][80]{};msg_t msgs[8];task_progress_t task_progress{};rejected_t rejected;};
static turn_t s_turn;
static char text_storage[8*TEXT_MAX],s_pending_reply[TEXT_MAX];
static char s_final_reply[TEXT_MAX];
static int64_t s_last_seq=0;
static int s_pending_reply_msg=-1;
static bool s_bench_reply=false,s_can_restart=false,s_playback_active=false;
static int voice_source=1;
static int muse_settings_voice_source(){return voice_source;}
static bool s_restart_wait=false,s_transport_pending=false,s_replaying=false,native_rebind_ok=false,sections_pending=false;
static bool s_local_only=false,s_connected=true;
static unsigned background_updates=0,own_replies=0;
static bool call_busy=false;
static bool muse_voice_call_busy(){return call_busy;}
static void muse_notifications_receive(const cJSON*,bool foreground){if(!foreground)background_updates++;}
static void muse_notifications_own_reply(const char*,const char*){own_replies++;}
static std::string artwork_text;
static void muse_story_text(const char *text){artwork_text=text;}
enum {MUSE_CHAT_WAIT_NONE,MUSE_CHAT_WAIT_ACCEPTED,MUSE_CHAT_WAIT_WORKING,MUSE_CHAT_WAIT_CHECKING,MUSE_CHAT_WAIT_RECONNECTING,K_CHAT_HISTORY,MUSE_HATCH_UNTESTED};
static int s_chat_wait=MUSE_CHAT_WAIT_NONE;
static int64_t s_auto_backoff_us=5000000,s_auto_next_us=0;
static unsigned history_reads=0,history_resets=0;
static int64_t open_stream(int kind,const char *verb,const char *path,const char *,const char *,const char *body,bool end){
 assert(kind==K_CHAT_HISTORY&&!strcmp(verb,"GET")&&!strcmp(path,"/chat/history?limit=1")&&!body&&end);
 return ++history_reads;
}
static void send_reset(int64_t id){assert(id>0);++history_resets;}
static void disconnect(const char*){s_connected=false;}
static void muse_hatch_report(int,const char*){}
static unsigned s_gen=1,rebound_previous=0,rebound_current=0;
static char s_reply_shown[128];
static int64_t clock_us=0;
static bool completed=false;static std::string failure;static unsigned conversations=0,cancels=0;
struct muse_module_llm_status_t {bool paused=false;};
static void muse_module_llm_status(muse_module_llm_status_t *out){out->paused=false;}
static int64_t now_us(){return clock_us;}
static void on_dictation_end(bool){}
static void turn_fail(const char *reason){failure=reason;s_turn.phase=P_IDLE;}
static void turn_done(bool){completed=true;s_turn.phase=P_IDLE;}
static void log_marks(){}
static void mark(int){}
static void emit(int,const char*){}
static void muse_state_set_caption(const char*){}
static void muse_hatch_console(const char*,const char*,const char*,...){}
static unsigned muse_conversation_add(bool,const char*){return ++conversations;}
static unsigned muse_conversation_add_transient(bool,const char*){return ++conversations;}
static void muse_native_voice_answer_ready(unsigned,bool){}
static void muse_native_voice_cancel(){cancels++;}
static bool muse_native_voice_has_pending_sections(){return sections_pending;}
static bool muse_native_voice_rebind(unsigned previous,unsigned current){rebound_previous=previous;rebound_current=current;return native_rebind_ok;}
static void muse_module_llm_cancel(unsigned){}
static void drain_out(){}
static void append_text(msg_t &m,const char *text){m.len+=strlen(text);strlcat(s_turn.texts+(&m-s_turn.msgs)*TEXT_MAX,text,TEXT_MAX);strlcat(m.tail,text,sizeof(m.tail));}
static void show_reply_start(const msg_t&){}
''' + binding + final + done + events + history + reconnect + voice_selection + restart + check + '\nstatic void drain(int playback){\n'+drain+'\n}\n'+r'''
static void reset(){background_updates=own_replies=0;call_busy=false;s_turn=turn_t{};memset(text_storage,0,sizeof(text_storage));s_turn.texts=text_storage;clock_us=0;failure.clear();completed=false;conversations=cancels=0;s_pending_reply_msg=-1;s_last_seq=0;s_gen=1;native_rebind_ok=false;sections_pending=false;s_can_restart=false;s_restart_wait=false;s_transport_pending=false;s_replaying=false;rebound_previous=rebound_current=0;}
static void incoming(const char *kind,int seq,const char *id,const char *text){auto *line=object(),*p=object(),*n=object();n->type=3;n->valuedouble=seq;line->fields["seq"]=n;line->fields["type"]=str("event");line->fields["event"]=str(kind);line->fields["payload"]=p;p->fields["message_id"]=str(id);p->fields["display_text"]=str(text);p->fields["text"]=str(text);on_event(line);}
static void ack(){strcpy(text_storage,"I am working.");s_turn.msgs[0].done=true;s_turn.msgs[0].len=strlen(text_storage);s_turn.msgs[0].tts=TTS_FINISHED;}
static void work(bool task,const char *id,const char *status,const char *activity=nullptr,bool linked=false){task_progress_update(s_turn.task_progress,task,id,status,activity,linked);s_turn.agent_busy=task_progress_busy(s_turn.task_progress);}
static void accepted_turn(){
 s_turn.nmsgs=0;s_turn.acked=s_turn.chat_posted=true;
 strcpy(s_turn.user_ids[0],"our-request");
}
static cJSON *saved_reply(const char *parent,const char *id="result"){
 auto *root=object(),*reply=object();
 root->fields["messages"]=arr({reply});
 reply->fields["role"]=str("assistant");reply->fields["id"]=str(id);
 reply->fields["reply_to_message_id"]=str(parent);reply->fields["content"]=str("Finished.");
 return root;
}
int main(int argc,char **argv){assert(argc==2);std::string c=argv[1];reset();
 if(c=="busy_gap"){ack();work(true,"root","running");clock_us=61000000;check_turn();assert(!completed&&failure.empty()&&s_turn.phase==P_WAIT_REPLY);}
 else if(c=="idle_activity"){work(true,"root","running");work(false,nullptr,nullptr,"idle");assert(s_turn.agent_busy);work(false,nullptr,"idle");assert(s_turn.agent_busy);}
 else if(c=="children"){ack();work(true,"root","running");work(true,"child","running");work(true,"child","completed");assert(s_turn.agent_busy);work(true,"root","completed");clock_us=4000000;check_turn();assert(completed&&failure.empty());}
 else if(c=="foreign"){work(true,"root","running");assert(!task_progress_update(s_turn.task_progress,true,"old","completed",nullptr,false));assert(task_progress_busy(s_turn.task_progress));}
 else if(c=="failed"){ack();work(true,"root","running");work(true,"root","failed");clock_us=4000000;check_turn();assert(!completed&&failure=="MUSE TASK FAILED - CHECK CHAT");}
 else if(c=="deadline"){ack();work(true,"root","running");clock_us=TEXT_TURN_CAP_US+1;check_turn();assert(!completed&&failure=="MUSE TASK TIMED OUT");}
 else if(c=="queued_final"){ack();s_turn.msgs[0].tts=TTS_QUEUED;clock_us=61000000;check_turn();assert(!completed&&failure.empty());}
 else if(c=="art_before_audio"){strcpy(s_turn.native_job,"pending-native-job");message_done(0,"The girl crossed the moonlit forest.");assert(artwork_text=="The girl crossed the moonlit forest."&&!conversations);}
 else if(c=="revision"){ack();strcpy(s_turn.msgs[0].external_key,"old");message_done(0,"The completed result is here.");assert(std::string(text_storage)=="The completed result is here."&&s_turn.msgs[0].tts==TTS_QUEUED&&!s_turn.msgs[0].external_key[0]&&conversations==1);}
 else if(c=="duplicate"){ack();message_done(0,"I am working.");assert(s_turn.msgs[0].tts==TTS_FINISHED&&!conversations);}
 else if(c=="active_revision"){ack();s_turn.tts_msg=0;s_turn.msgs[0].tts=TTS_ACTIVE;message_done(0,"The completed result is here.");assert(std::string(text_storage)=="I am working."&&s_pending_reply_msg==0);drain(MUSE_MODULE_LLM_PLAYBACK_DONE);assert(std::string(text_storage)=="The completed result is here."&&s_turn.msgs[0].tts==TTS_QUEUED&&s_pending_reply_msg==-1);}
 else if(c=="structured"){auto *p=object(),*t=object(),*m=object(),*part=object(),*part2=object();p->fields["transcript"]=t;m->fields["id"]=str("root");m->fields["role"]=str("assistant");part->fields["type"]=str("text");part->fields["text"]=str("Result one.");part2->fields["type"]=str("text");part2->fields["text"]=str("Result two.");m->fields["content"]=arr({part,part2});t->fields["messages"]=arr({m});char out[80];assert(std::string(reply_final_text(p,"root",out,sizeof(out)))=="Result one.\nResult two.");char small[4];assert(!reply_final_text(p,"root",small,sizeof(small)));assert(!failure.empty());}
 else if(c=="legacy_idle"){work(false,nullptr,nullptr,"working");assert(s_turn.agent_busy);work(false,nullptr,"idle");assert(!s_turn.agent_busy);ack();clock_us=4000000;check_turn();assert(completed);}
 else if(c=="mixed_sequence"){s_turn.nmsgs=0;incoming("delta.message_start",3157,"ack","");incoming("delta.text_append",3158,"ack","Working.");incoming("delta.message_done",3161,"ack","Working.");incoming("chat.seen",3163,"","");assert(s_turn.nmsgs==1);incoming("message.assistant",3030,"final","The delay test is complete.");assert(s_turn.nmsgs==2&&s_turn.msgs[1].done&&s_turn.msgs[1].tts==TTS_QUEUED&&std::string(text_storage+TEXT_MAX)=="The delay test is complete.");assert(s_last_seq==3163);}
 else if(c=="stream_replay"){s_turn.nmsgs=0;incoming("delta.message_start",100,"reply","");incoming("delta.text_append",101,"reply","Once.");incoming("delta.text_append",101,"reply","Once.");assert(std::string(text_storage)=="Once.");}
 else if(c=="durable_duplicate"){s_turn.nmsgs=0;s_last_seq=4000;incoming("message.assistant",3030,"final","Completed.");s_turn.msgs[0].tts=TTS_FINISHED;unsigned saved=conversations;incoming("message.assistant",3030,"final","Completed.");assert(conversations==saved&&s_turn.msgs[0].tts==TTS_FINISHED);incoming("message.assistant",3030,"final","Completed with detail.");assert(s_turn.msgs[0].tts==TTS_QUEUED&&std::string(text_storage)=="Completed with detail.");}
 else if(c=="failed_direct_restart"){ack();s_can_restart=true;s_turn.native_direct=s_turn.native_started=true;s_turn.phase=P_IDLE;restart_reply();assert(s_turn.gen==2&&s_turn.phase==P_WAIT_REPLY&&!s_turn.native_started&&s_turn.msgs[0].tts==TTS_QUEUED&&rebound_previous==1&&rebound_current==2&&s_restart_wait);assert(std::string(text_storage)=="I am working."&&!conversations);}
 else if(c=="buffered_direct_restart"){ack();s_can_restart=true;s_turn.native_direct=s_turn.native_started=true;native_rebind_ok=true;restart_reply();assert(s_turn.native_started&&rebound_previous==1&&rebound_current==2&&s_turn.gen==2);}
 else if(c=="cached_direct_restart"){ack();s_can_restart=true;s_turn.native_direct=true;strcpy(s_turn.msgs[0].external_key,"verified-cache");restart_reply();assert(!strcmp(s_turn.msgs[0].external_key,"verified-cache")&&s_turn.msgs[0].tts==TTS_QUEUED&&!rebound_previous);}
 else if(c=="legacy_restart"){ack();s_can_restart=true;s_turn.native_started=true;strcpy(s_turn.native_job,"legacy-job");restart_reply();assert(!s_turn.native_started&&!s_replaying&&s_turn.gen==2);}
 else if(c=="section_restart"){ack();s_can_restart=true;sections_pending=true;s_turn.native_claimed=true;strcpy(s_turn.native_job,"section-job");strcpy(s_turn.msgs[0].external_key,"partial-cache");restart_reply();assert(s_turn.gen==2&&!s_turn.native_claimed&&!s_turn.native_started&&!s_replaying&&!s_turn.msgs[0].external_key[0]&&s_restart_wait&&cancels==1);}
 else if(c=="offline_switch"){ack();s_turn.msgs[0].tts=TTS_QUEUED;voice_source=0;s_turn.native_started=true;strcpy(s_turn.native_job,"stalled-job");honor_offline_voice_selection();assert(!s_turn.native_job[0]&&!s_turn.native_started&&cancels==1&&s_turn.msgs[0].tts==TTS_QUEUED&&std::string(text_storage)=="I am working.");honor_offline_voice_selection();assert(cancels==1);}
 else if(c=="offline_restart"){ack();voice_source=0;s_can_restart=true;s_turn.native_direct=true;s_turn.native_started=true;strcpy(s_turn.msgs[0].external_key,"verified-cache");restart_reply();assert(!s_turn.native_direct&&!s_turn.native_started&&!s_turn.msgs[0].external_key[0]&&s_turn.msgs[0].tts==TTS_QUEUED&&!rebound_previous&&cancels==1&&s_restart_wait);}
 else if(c=="slow_accepted"){
   accepted_turn();clock_us=67000000;check_turn();
   assert(s_turn.phase==P_WAIT_REPLY&&failure.empty());
   clock_us=CHAT_REPLY_IDLE_US;check_turn();
   assert(failure=="REPLY NOT RECEIVED - CHECK MUSE APP");
 }
 else if(c=="unconfirmed"){
   s_turn.nmsgs=0;s_turn.chat_posted=true;clock_us=CHAT_ACK_TIMEOUT_US;check_turn();
   assert(failure=="SEND UNCONFIRMED - CHECK MUSE APP");
 }
 else if(c=="saved_reply"){
   accepted_turn();assert(!recover_saved_reply(saved_reply("another-request")));
   assert(!s_turn.nmsgs&&!conversations);
   auto *result=saved_reply("our-request");
   assert(recover_saved_reply(result));
   assert(s_turn.nmsgs==1&&conversations==1&&s_turn.msgs[0].tts==TTS_QUEUED);
   assert(!recover_saved_reply(result)&&conversations==1);
 }
 else if(c=="reconnect"){
   accepted_turn();clock_us=40000000;s_turn.chat_id=12;s_turn.history_id=13;
   drop_connection("test");
   assert(!s_connected&&s_turn.phase==P_WAIT_REPLY&&s_turn.acked&&s_turn.recovered_subscription);
   assert(s_turn.reconnect_since_us==clock_us&&!s_turn.chat_id&&!s_turn.history_id);
   assert(s_chat_wait==MUSE_CHAT_WAIT_RECONNECTING&&!history_reads);
   s_connected=true;check_saved_reply(clock_us);
   assert(history_reads==1&&s_chat_wait==MUSE_CHAT_WAIT_CHECKING);
   check_saved_reply(clock_us+CHAT_HISTORY_TIMEOUT_US);
   assert(history_resets==1&&history_reads==1&&s_chat_wait==MUSE_CHAT_WAIT_ACCEPTED);
   check_saved_reply(clock_us+CHAT_HISTORY_INTERVAL_US);
   assert(history_reads==2);
   incoming("delta.text_append",100,"stale","Duplicate delta.");
   assert(!s_turn.nmsgs);
   assert(recover_saved_reply(saved_reply("our-request")));
 }
 else if(c=="idle_update"){s_turn.phase=P_IDLE;incoming("message.assistant",10,"reminder","The reminder is due.");assert(background_updates==1&&!conversations&&s_turn.phase==P_IDLE);}
 else if(c=="foreign_update"){accepted_turn();auto *line=object(),*p=object();line->fields["type"]=str("event");line->fields["event"]=str("message.assistant");line->fields["payload"]=p;p->fields["reply_to_message_id"]=str("different-request");p->fields["message_id"]=str("reminder");p->fields["display_text"]=str("Reminder.");on_event(line);assert(background_updates==1&&!conversations&&!s_turn.nmsgs);}
 else if(c=="foreground_no_alert"){s_turn.nmsgs=0;incoming("message.assistant",10,"our-reply","Our answer.");assert(!background_updates&&own_replies==1&&conversations==1);}
 else if(c=="call_no_alert"){call_busy=true;s_turn.phase=P_IDLE;incoming("message.assistant",10,"live-reply","Live answer.");assert(background_updates==1&&!conversations);}
 else assert(false);
}
'''
class TaskLifecycle(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.compiler=shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
        msvc=shutil.which('cl') if not cls.compiler else None
        cls.compiler=cls.compiler or msvc
        if not cls.compiler:raise unittest.SkipTest('Native C++ compiler unavailable; Linux CI exercises production lifecycle.')
        cls.tmp=tempfile.TemporaryDirectory();cls.addClassCleanup(cls.tmp.cleanup)
        source=Path(cls.tmp.name)/'lifecycle.cpp';source.write_text(harness(),encoding='utf8')
        cls.exe=Path(cls.tmp.name)/('lifecycle.exe' if msvc else 'lifecycle')
        command=([cls.compiler,'/nologo','/std:c++17','/EHsc',f'/Fe:{cls.exe}',str(source)] if msvc else
                 [cls.compiler,'-std=c++17','-O0',str(source),'-o',str(cls.exe)])
        result=subprocess.run(command,cwd=cls.tmp.name,capture_output=True,text=True)
        if result.returncode:raise RuntimeError(result.stdout+result.stderr)
    def run_case(self,name):subprocess.run([str(self.exe),name],check=True,capture_output=True,text=True)
    def test_restart_resumes_the_section_producer_as_well_as_audio(self):self.run_case('section_restart')
    def test_story_text_reaches_artwork_before_native_audio_or_reader_insertion(self):self.run_case('art_before_audio')
    def test_work_survives_more_than_twenty_seconds_after_ack(self):self.run_case('busy_gap')
    def test_idle_activity_cannot_finish_running_task(self):self.run_case('idle_activity')
    def test_child_task_completion_preserves_root(self):self.run_case('children')
    def test_unrelated_terminal_status_is_ignored(self):self.run_case('foreign')
    def test_failed_task_after_ack_is_explicit(self):self.run_case('failed')
    def test_overall_deadline_cannot_report_success(self):self.run_case('deadline')
    def test_queued_result_is_not_complete(self):self.run_case('queued_final')
    def test_revised_final_text_replaces_ack_and_refreshes_audio(self):self.run_case('revision')
    def test_duplicate_final_does_not_replay(self):self.run_case('duplicate')
    def test_active_ack_finishes_before_revision(self):self.run_case('active_revision')
    def test_structured_final_and_overflow(self):self.run_case('structured')
    def test_legacy_idle_status_can_finish(self):self.run_case('legacy_idle')
    def test_lower_persisted_sequence_delivers_real_final(self):self.run_case('mixed_sequence')
    def test_live_delta_replay_does_not_duplicate_text(self):self.run_case('stream_replay')
    def test_persisted_duplicate_and_revision(self):self.run_case('durable_duplicate')
    def test_failed_direct_restart_allows_fresh_fetch(self):self.run_case('failed_direct_restart')
    def test_running_direct_restart_rebinds_generation(self):self.run_case('buffered_direct_restart')
    def test_cached_direct_restart_keeps_verified_audio(self):self.run_case('cached_direct_restart')
    def test_legacy_restart_keeps_retry_behavior(self):self.run_case('legacy_restart')
    def test_offline_switch_releases_a_stalled_online_job_without_losing_text(self):self.run_case('offline_switch')
    def test_offline_restart_does_not_rebind_or_play_cached_online_audio(self):self.run_case('offline_restart')
    def test_accepted_slow_reply_has_a_bounded_deadline(self):self.run_case('slow_accepted')
    def test_unconfirmed_send_has_a_distinct_deadline(self):self.run_case('unconfirmed')
    def test_saved_reply_requires_correlation_and_is_deduplicated(self):self.run_case('saved_reply')
    def test_reconnection_only_reads_the_saved_result(self):self.run_case('reconnect')

    def test_idle_update_reaches_the_inbox_without_starting_a_turn(self):self.run_case('idle_update')
    def test_unrelated_parent_is_delivered_without_hijacking_the_active_question(self):self.run_case('foreign_update')
    def test_foreground_reply_is_remembered_without_duplicate_alert(self):self.run_case('foreground_no_alert')
    def test_updates_received_during_live_are_not_bound_to_a_foreground_turn(self):self.run_case('call_no_alert')
