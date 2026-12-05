/* SPDX-License-Identifier: Apache-2.0 */
#include "muse_live_text.h"
#include "muse_live.h"
#include "muse_conversation.h"
#include "muse_memory.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include <string.h>
#include <stdlib.h>
typedef struct {char text[8193];size_t len,committed;uint32_t id;bool final,dirty;} text_t;
static text_t *texts;static SemaphoreHandle_t mutex;
static unsigned user_partials;
static void save(text_t *t,bool user){if(t->dirty&&t->len&&!muse_live_test_mode())muse_memory_record(user,t->text);t->dirty=false;}
bool muse_live_text_reset(void){
    if(!mutex){static StaticSemaphore_t storage;mutex=xSemaphoreCreateMutexStatic(&storage);}
    if(!texts)texts=heap_caps_calloc(2,sizeof(*texts),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!mutex||!texts)return false;
    xSemaphoreTake(mutex,portMAX_DELAY);memset(texts,0,2*sizeof(*texts));user_partials=0;xSemaphoreGive(mutex);return true;
}
void muse_live_text_begin(bool user){
    if(!texts||!mutex||!muse_live_active())return;
    xSemaphoreTake(mutex,portMAX_DELAY);
    text_t *t=&texts[user?0:1];
    if(user||t->final){save(t,user);memset(t,0,sizeof(*t));}
    if(user){
        save(&texts[1],false);memset(&texts[1],0,sizeof(texts[1]));
        t->id=muse_conversation_add_transient(true,"Listening...");
    }
    xSemaphoreGive(mutex);
}
void muse_live_text_feed(bool user,bool final,bool delta,muse_vc_span_t raw){
    if(!texts||!mutex||!muse_live_active()||!raw.p||raw.n>32768)return;
    char *decoded=heap_caps_malloc(raw.n+1,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(!decoded)return;
    if(!muse_vc_json_unescape(raw,decoded,raw.n+1)){free(decoded);return;}
    xSemaphoreTake(mutex,portMAX_DELAY);text_t *t=&texts[user?0:1];
    if(user&&delta)user_partials++;
    if(!muse_live_active()){xSemaphoreGive(mutex);free(decoded);return;}
    if(t->final&&!delta&&!strcmp(t->text,decoded)){xSemaphoreGive(mutex);free(decoded);return;}
    if(t->final)memset(t,0,sizeof(*t));
    const char *p=decoded;
    if(!delta){size_t n=strlen(p);p+=n<t->committed?n:t->committed;t->len=0;t->text[0]=0;}
    while(*p){
        size_t n=strlen(p),room=8192-t->len;if(n>room)n=room;
        while(n&&((unsigned char)p[n]&0xc0)==0x80)n--;
        if(!n){if(!t->len)break;save(t,user);t->committed+=t->len;t->id=0;t->len=0;t->text[0]=0;continue;}
        memcpy(t->text+t->len,p,n);t->len+=n;t->text[t->len]=0;p+=n;t->dirty=true;
        if(!t->id||!muse_conversation_update(t->id,t->text))t->id=muse_conversation_add_transient(user,t->text);
    }
    if(final){save(t,user);t->final=true;}
    xSemaphoreGive(mutex);free(decoded);
}
void muse_live_text_finish(void){
    if(!mutex||!texts)return;
    xSemaphoreTake(mutex,portMAX_DELAY);
    save(&texts[0],true);save(&texts[1],false);xSemaphoreGive(mutex);
}
void muse_live_text_diagnostic(unsigned *user,unsigned *reply,unsigned *partial){
    *user=*reply=*partial=0;if(!mutex||!texts)return;
    xSemaphoreTake(mutex,portMAX_DELAY);*user=texts[0].len+texts[0].committed;*reply=texts[1].len+texts[1].committed;*partial=user_partials;xSemaphoreGive(mutex);
}
