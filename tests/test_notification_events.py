"""Execute the production unsolicited-message parser with controlled JSON trees."""
import os,shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

class NotificationEvents(unittest.TestCase):
    def test_final_delta_structured_replay_overflow_and_foreground_fences(self):
        source=(ROOT/'firmware/overlay/esp32/components/muse/muse_notifications.c').read_text(encoding='utf8')
        parser=source[source.index('static const char *string('):source.index('unsigned muse_notifications_unread(')]
        code=r'''
        #include <cassert>
        #include <cstdlib>
        #include <cstring>
        #include <map>
        #include <string>
        #include <vector>
        #include "muse_notifications_model.h"
        #define EXT_RAM_BSS_ATTR
        #define MUSE_BIG_CAPS 0
        #define TAKE() ((void)0)
        #define GIVE() ((void)0)
        static unsigned rejected=0,accepted=0;
        static bool enabled=true;
        static muse_notifications_model_t model;
        static bool muse_notifications_background(){return enabled;}
        static bool muse_notifications_push(const char *id,const char *text,bool quiet){int i=muse_notify_offer(&model,id,text,1,quiet);if(i>=0)accepted++;return i>=0||i==-2;}
        static char *heap_caps_malloc(size_t n,int){return (char *)malloc(n);}
        struct cJSON{int type=0;std::string value;std::map<std::string,cJSON*> fields;std::vector<cJSON*> items;};
        static cJSON *obj(){return new cJSON;}
        static cJSON *str(const char *s){auto *p=obj();p->type=1;p->value=s;return p;}
        static cJSON *cJSON_GetObjectItemCaseSensitive(const cJSON *p,const char *key){return p&&p->fields.count(key)?p->fields.at(key):nullptr;}
        static const char *cJSON_GetStringValue(const cJSON *p){return p&&p->type==1?p->value.c_str():nullptr;}
        static bool cJSON_IsObject(const cJSON *p){return p&&p->type==0;}
        static bool cJSON_IsFalse(const cJSON *p){return p&&p->type==4;}
        #define cJSON_ArrayForEach(el,array) for(unsigned _i=0;(array)&&_i<(array)->items.size()&&((el)=(array)->items[_i],true);++_i)
        '''+parser+r'''
        static cJSON *event(const char *kind,const char *id){auto *l=obj(),*p=obj();l->fields["event"]=str(kind);l->fields["payload"]=p;if(id)p->fields["message_id"]=str(id);return l;}
        static cJSON *payload(cJSON *l){return l->fields["payload"];}
        int main(){
          auto *l=event("message.assistant","one");payload(l)->fields["display_text"]=str("First update.");
          muse_notifications_receive(l,true);assert(!accepted);
          enabled=false;muse_notifications_receive(l,false);assert(!accepted);enabled=true;
          muse_notifications_receive(l,false);assert(accepted==1);
          muse_notifications_receive(l,false);assert(accepted==1);
          payload(l)->fields["display_text"]=str("Revised update.");muse_notifications_receive(l,false);assert(accepted==2);
          muse_notifications_receive(event("delta.message_start","two"),false);
          l=event("delta.text_append","two");payload(l)->fields["text"]=str("Blue ");muse_notifications_receive(l,false);
          payload(l)->fields["text"]=str("lantern.");muse_notifications_receive(l,false);assert(accepted==2);
          muse_notifications_receive(event("delta.message_done","two"),false);assert(accepted==3&&!strcmp(model.items[1].text,"Blue lantern."));
          l=event("message.assistant","three");auto *content=obj(),*part=obj(),*part2=obj();content->type=2;
          part->fields["type"]=str("text");part->fields["text"]=str("Paragraph one.");part2->fields["type"]=str("text");part2->fields["text"]=str("Paragraph two.");content->items={part,part2};payload(l)->fields["content"]=content;
          muse_notifications_receive(l,false);assert(accepted==4&&!strcmp(model.items[2].text,"Paragraph one.\nParagraph two."));
          auto *notready=obj();notready->type=4;payload(l)->fields["display_text_ready"]=notready;payload(l)->fields["display_text"]=str("Not finished.");muse_notifications_receive(l,false);assert(accepted==4);
          l=event("delta.text_append","huge");payload(l)->fields["text"]=str(std::string(8193,'x').c_str());muse_notifications_receive(l,false);muse_notifications_receive(event("delta.message_done","huge"),false);assert(accepted==4);
          l=event("message.assistant",nullptr);payload(l)->fields["display_text"]=str("Missing ID.");muse_notifications_receive(l,false);assert(accepted==4);
          l=event("message.user","user");payload(l)->fields["display_text"]=str("User words.");muse_notifications_receive(l,false);assert(accepted==4);
          return 0;
        }
        '''
        with tempfile.TemporaryDirectory() as folder:
            src=Path(folder)/'events.cpp';src.write_text(code,encoding='utf8')
            out=Path(folder)/('events.exe' if os.name=='nt' else 'events')
            include=ROOT/'firmware/overlay/esp32/components/muse'
            cc=shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
            if cc:cmd=[cc,'-std=c++17','-I'+str(include),str(src),'-o',str(out)]
            elif shutil.which('cl'):cmd=['cl','/nologo','/std:c++17','/EHsc','/I'+str(include),str(src),'/Fe:'+str(out)]
            else:self.skipTest('Native C++ compiler required')
            r=subprocess.run(cmd,cwd=folder,capture_output=True,text=True)
            self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            r=subprocess.run([str(out)],capture_output=True,text=True,timeout=10)
            self.assertEqual(r.returncode,0,r.stdout+r.stderr)
