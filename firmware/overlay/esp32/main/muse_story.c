/* SPDX-License-Identifier: Apache-2.0 */
/* Artwork has a separate, low-priority worker and never owns narration.
 * All large buffers/stack use PSRAM. Failed/late art leaves local graphics. */
#include "muse_story.h"
#include "muse_story_graphics.h"
#include "muse_settings.h"
#include "muse_module_llm.h"
#include "muse_native_voice.h"
#include "noise_control.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "rom/tjpgd.h"
#include "psa/crypto.h"
#include "cJSON.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>

#define CAPS (MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)
#define PIXELS (MUSE_STORY_WIDTH*MUSE_STORY_HEIGHT)
#define MAX_JPEG 32768
#define PSRAM_MARGIN (160*1024)
/* Stack, decoder and queued request bytes are external. Keep another 1 KiB
 * above the unchanged 16 KiB transport floor; never borrow that floor. */
#define DMA_MARGIN (17*1024)
static StaticSemaphore_t s_lock_storage;
static SemaphoreHandle_t s_lock;
static bool s_started;
static struct {
 uint32_t generation,revision;
 bool requested;
 char job[25];
 char *text;
 size_t seek,last_word;
 unsigned shown,ready,phase;
 muse_story_frame frame;
 bool pending;
 /* One bounded request on the existing control connection. */
 uint32_t request_token;
 uint8_t *rx;
 size_t rx_cap,rx_len;
 int status;
 bool done,overflow;
} s;
#define LOCK() xSemaphoreTake(s_lock,portMAX_DELAY)
#define UNLOCK() xSemaphoreGive(s_lock)
static bool current(uint32_t gen){LOCK();bool yes=s.generation==gen;UNLOCK();return yes;}
static bool room(size_t need){return heap_caps_get_free_size(CAPS)>PSRAM_MARGIN+need;}
static bool transport_room(void){
 return heap_caps_get_free_size(MALLOC_CAP_DMA)>=DMA_MARGIN &&
 heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>=2048;
}
static bool audio_first(void){
 muse_module_llm_status_t voice;muse_module_llm_status(&voice);
 muse_native_voice_status_t native;muse_native_voice_status(&native);
 return voice.state!=MUSE_MODULE_LLM_LISTENING&&voice.state!=MUSE_MODULE_LLM_FINALIZING&&
        !(native.active&&native.sections_ready<2);
}
static void receive(void *ctx,int status,const uint8_t *data,size_t n,bool end){
 LOCK();
 if((uint32_t)(uintptr_t)ctx==s.request_token&&!s.done){
  if(status)s.status=status;
  if(n&&(s.status==200||s.status==206)){
   if(n>s.rx_cap-s.rx_len)s.overflow=true;
   else{memcpy(s.rx+s.rx_len,data,n);s.rx_len+=n;}
  }
  s.done=end||status<0||s.overflow;
 }
 UNLOCK();
}
/* Exact-sized range reads prevent oversized daemon frames. Cancelled callbacks
 * see a new token before the destination is released. */
static int read_range(uint32_t gen,const char *path,uint8_t *out,size_t cap,size_t offset,size_t *got){
 if(!current(gen)||!noise_ctrl_is_connected()||!transport_room()||!audio_first())return 0;
 char range[48];snprintf(range,sizeof(range),"bytes=%u-%u",(unsigned)offset,(unsigned)(offset+cap-1));
 const char *headers[]={"Range",range,NULL};
 LOCK();uint32_t token=++s.request_token;s.rx=out;s.rx_cap=cap;s.rx_len=0;s.status=0;s.done=s.overflow=false;UNLOCK();
 int64_t id=noise_ctrl_req_open("GET",path,headers,true,receive,(void *)(uintptr_t)token);
 int64_t deadline=esp_timer_get_time()+5000000;
 bool done=false;
 while(id&&current(gen)&&esp_timer_get_time()<deadline){
  LOCK();done=s.done;UNLOCK();if(done)break;vTaskDelay(pdMS_TO_TICKS(25));
 }
 LOCK();int status=s.status;*got=s.rx_len;bool ok=s.done&&!s.overflow;
 s.request_token++;s.rx=NULL;s.done=true;UNLOCK();
 if(id&&!done)noise_ctrl_req_cancel(id);
 return ok?status:0;
}
static size_t chunk_size(void){size_t n=noise_ctrl_req_max_body();return n<2048?n:2048;}
static uint8_t *read_file(uint32_t gen,const char *path,size_t limit,size_t *length){
 if(!room(limit+1))return NULL;
 uint8_t *raw=heap_caps_malloc(limit+1,CAPS);if(!raw)return NULL;
 size_t have=0;int64_t until=esp_timer_get_time()+30000000;
 while(have<limit&&esp_timer_get_time()<until){
  size_t chunk=chunk_size();if(!chunk)break;if(chunk>limit-have)chunk=limit-have;
  size_t got=0;int status=read_range(gen,path,raw+have,chunk,have,&got);
  if(status==416&&have){raw[have]=0;*length=have;return raw;}
  if(status!=206&&!(status==200&&!have))break;
  have+=got;
  if(status==200||got<chunk){raw[have]=0;*length=have;return raw;}
 }
 free(raw);return NULL;
}
static bool hash_matches(const void *raw,size_t n,const char *expected){
 if(!expected||strlen(expected)!=64)return false;
 unsigned char sum[32];char hex[65];size_t written=0;
 if(psa_hash_compute(PSA_ALG_SHA_256,raw,n,sum,sizeof(sum),&written)!=PSA_SUCCESS||written!=32)return false;
 for(unsigned i=0;i<32;i++)snprintf(hex+i*2,3,"%02x",sum[i]);
 return !strcmp(hex,expected);
}
typedef struct {const uint8_t *raw;size_t n,at;uint16_t *pixels;} decoder_t;
static UINT jpeg_input(JDEC *jd,uint8_t *out,UINT n){
 decoder_t *d=jd->device;if(n>d->n-d->at)n=d->n-d->at;
 if(out)memcpy(out,d->raw+d->at,n);
 d->at+=n;return n;
}
static UINT jpeg_output(JDEC *jd,void *bitmap,JRECT *r){
 decoder_t *d=jd->device;const uint8_t *src=bitmap;
 if(r->right>=MUSE_STORY_WIDTH||r->bottom>=MUSE_STORY_HEIGHT)return 0;
 for(unsigned y=r->top;y<=r->bottom;y++)for(unsigned x=r->left;x<=r->right;x++,src+=3)
  d->pixels[y*MUSE_STORY_WIDTH+x]=((src[0]&248)<<8)|((src[1]&252)<<3)|(src[2]>>3);
 return 1;
}
static bool decode(const uint8_t *raw,size_t n,uint16_t *pixels){
 void *pool=heap_caps_malloc(3100,CAPS);if(!pool)return false;
 decoder_t d={.raw=raw,.n=n,.pixels=pixels};JDEC jd;
 JRESULT rc=jd_prepare(&jd,jpeg_input,pool,3100,&d);
 if(rc==JDR_OK&&(jd.width!=MUSE_STORY_WIDTH||jd.height!=MUSE_STORY_HEIGHT))rc=JDR_FMT1;
 if(rc==JDR_OK)rc=jd_decomp(&jd,jpeg_output,0);
 free(pool);return rc==JDR_OK;
}
static void publish(uint32_t gen,const muse_story_plan *plan,unsigned scene,const uint8_t *jpeg,size_t n,unsigned phase){
 if(!room(PIXELS*2))return;
 uint16_t *pixels=heap_caps_malloc(PIXELS*2,CAPS);if(!pixels)return;
 bool native=jpeg&&decode(jpeg,n,pixels);
 if(!native)muse_story_render(pixels,MUSE_STORY_WIDTH,MUSE_STORY_HEIGHT,&plan->scenes[scene],scene);
 LOCK();
 if(s.generation!=gen){UNLOCK();free(pixels);return;}
 if(s.pending)free(s.frame.pixels);
 memset(&s.frame,0,sizeof(s.frame));s.frame.pixels=pixels;s.frame.generation=gen;
 s.frame.scene=scene;s.frame.count=plan->count;s.frame.native=native;
 strlcpy(s.frame.title,plan->title,sizeof(s.frame.title));
 strlcpy(s.frame.note,native?"Muse illustration":phase==1?"Local graphics / Muse art preparing":"Local graphics",sizeof(s.frame.note));
 s.pending=true;s.shown=scene;s.phase=native?3:phase;UNLOCK();
}
static bool same_story(const char *a,const char *b){
 while(isspace((unsigned char)*a))a++;
 while(isspace((unsigned char)*b))b++;
 size_t n=strlen(a),m=strlen(b);while(n&&isspace((unsigned char)a[n-1]))n--;while(m&&isspace((unsigned char)b[m-1]))m--;
 return n==m&&!memcmp(a,b,n);
}
static void worker(void *buffer){
 uint32_t gen=0,revision=0;muse_story_plan plan={0};
 uint8_t *images[4]={0};size_t sizes[4]={0};char job[25]={0};
 char *text=buffer;unsigned shown=99,shown_ready=0;bool active=false,terminal=false;
 int64_t next_check=0,expires=0;
 for(;;){
  vTaskDelay(pdMS_TO_TICKS(120));
  LOCK();uint32_t now_gen=s.generation,now_rev=s.revision;size_t seek=s.seek;
  if(gen!=now_gen||revision!=now_rev){
   active=s.requested&&s.text&&s.text[0]&&muse_settings_story_art()!=0;
   if(text&&active)strlcpy(text,s.text,8193);else active=false;
   strlcpy(job,s.job,sizeof(job));
  }UNLOCK();
  if(gen!=now_gen||revision!=now_rev){
   for(unsigned i=0;i<4;i++){free(images[i]);images[i]=NULL;sizes[i]=0;}
   gen=now_gen;revision=now_rev;shown=99;shown_ready=0;terminal=false;
   if(active)muse_story_plan_build(&plan,text);
   next_check=esp_timer_get_time()+3000000;expires=esp_timer_get_time()+300000000;
  }
  if(!active||!plan.count)continue;
  if(!muse_settings_story_art()){muse_story_clear();continue;}
  unsigned scene=muse_story_scene_at(&plan,seek),ready=images[scene]!=NULL;
  if(scene!=shown||ready!=shown_ready){
   publish(gen,&plan,scene,images[scene],sizes[scene],job[0]&&!terminal?1:2);shown=scene;shown_ready=ready;
  }
  if(!job[0]||terminal||muse_settings_story_art()!=2||esp_timer_get_time()<next_check)continue;
  if(esp_timer_get_time()>expires){terminal=true;shown=99;continue;}
  /* Audio gets first use of the shared transport. Never issue artwork reads
   * during capture or while the opening voice sections are still preparing. */
  muse_module_llm_status_t voice;muse_module_llm_status(&voice);
  muse_native_voice_status_t native;muse_native_voice_status(&native);
  if(voice.state==MUSE_MODULE_LLM_LISTENING||voice.state==MUSE_MODULE_LLM_FINALIZING||
     (native.active&&native.sections_ready<2)||!transport_room())continue;
  next_check=esp_timer_get_time()+10000000;
  char path[180];snprintf(path,sizeof(path),"/fs/raw/muse-storyteller/replies/%s/art/art.json",job);
  size_t length=0;uint8_t *raw=read_file(gen,path,2048,&length);if(!raw)continue;
  cJSON *meta=cJSON_ParseWithLength((char *)raw,length);free(raw);if(!meta)continue;
  const cJSON *state=cJSON_GetObjectItemCaseSensitive(meta,"state"),*files=cJSON_GetObjectItemCaseSensitive(meta,"files");
  if(cJSON_IsString(state)&&!strcmp(state->valuestring,"error")){terminal=true;shown=99;}
  const cJSON *version=cJSON_GetObjectItemCaseSensitive(meta,"version");
  if(cJSON_IsNumber(version)&&version->valueint==1&&cJSON_IsString(state)&&!strcmp(state->valuestring,"complete")&&cJSON_IsArray(files)&&cJSON_GetArraySize(files)==4){
   snprintf(path,sizeof(path),"/fs/raw/muse-storyteller/replies/%s/source.md",job);
   size_t source_n=0;uint8_t *source=read_file(gen,path,8193,&source_n);
   const char *source_hash=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(meta,"source_sha256"));
   bool verified=source&&source_n<=8192&&!memchr(source,0,source_n)&&same_story(text,(char *)source)&&hash_matches(source,source_n,source_hash);free(source);
   static const char *names[]={"cover.jpg","scene-1.jpg","scene-2.jpg","scene-3.jpg"};
   if(verified)for(unsigned i=0;i<plan.count&&current(gen);i++){
    const cJSON *file=cJSON_GetArrayItem(files,i),*size=cJSON_GetObjectItemCaseSensitive(file,"bytes");
    const char *name=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(file,"name"));
    const char *hash=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(file,"sha256"));
    if(!name||strcmp(name,names[i])||!cJSON_IsNumber(size)||size->valueint<128||size->valueint>MAX_JPEG)continue;
    snprintf(path,sizeof(path),"/fs/raw/muse-storyteller/replies/%s/art/%s",job,names[i]);
    size_t n=0;uint8_t *jpeg=read_file(gen,path,(size_t)size->valueint+1,&n);
    if(jpeg&&n==(size_t)size->valueint&&hash_matches(jpeg,n,hash)){images[i]=jpeg;sizes[i]=n;}
    else free(jpeg);
   }
   unsigned ready_count=0;for(unsigned i=0;i<4;i++)ready_count+=images[i]!=NULL;
   LOCK();if(s.generation==gen)s.ready=ready_count;UNLOCK();
   terminal=true;shown=99;
   ESP_LOGI("muse.story","art verified=%u ready=%u",verified,ready_count);
  }
  cJSON_Delete(meta);
 }
}
static bool init(void){
 if(s_started)return true;
 if(!s_lock)s_lock=xSemaphoreCreateMutexStatic(&s_lock_storage);
 if(!s.text)s.text=heap_caps_calloc(8193,1,CAPS);
 if(!s.text)return false;
 return true;
}
/* Display-task owner, retried later when audio releases scarce transport RAM.
 * A failed first admission must not permanently disable native illustrations.
 * Allocate the worker's input before starting it, so OOM retains local frames. */
static void worker_start(void){
 static int64_t retry_at;
 int64_t now=esp_timer_get_time();
 if(s_started||!s_lock||!s.text||muse_settings_story_art()!=2||now<retry_at)return;
 LOCK();bool wanted=s.requested&&s.text[0]&&s.job[0];UNLOCK();
 if(!wanted)return;
 retry_at=now+2000000;
 if(!room(16384)||!transport_room()||!audio_first())return;
 char *text=heap_caps_calloc(8193,1,CAPS);if(!text)return;
 if(xTaskCreateWithCaps(worker,"story-art",8192,text,1,NULL,CAPS)!=pdPASS){free(text);return;}
 s_started=true;
}
void muse_story_begin(const char *job,bool requested){
 if(!init())return;
 LOCK();s.generation++;s.revision++;s.requested=requested;s.text[0]=0;s.seek=0;s.last_word=SIZE_MAX;s.ready=0;s.phase=0;
 bool valid=job&&strlen(job)==24;for(unsigned i=0;valid&&i<24;i++)if(!isxdigit((unsigned char)job[i])||isupper((unsigned char)job[i]))valid=false;
 strlcpy(s.job,valid?job:"",sizeof(s.job));
 if(s.pending)free(s.frame.pixels);
 memset(&s.frame,0,sizeof(s.frame));s.frame.generation=s.generation;s.pending=true;UNLOCK();
}
void muse_story_text(const char *text){
 if(!s_lock||!s.text||!text)return;
 size_t n=strlen(text);
 if(n>8192){n=8192;while(n&&((unsigned char)text[n]&0xc0)==0x80)n--;}
 LOCK();
 if(s.requested&&(strlen(s.text)!=n||memcmp(s.text,text,n))){memcpy(s.text,text,n);s.text[n]=0;s.revision++;}
 UNLOCK();
}
void muse_story_seek(size_t byte){if(!s_lock||!s.text)return;LOCK();if(s.last_word!=byte){s.last_word=byte;s.seek=byte;}UNLOCK();}
void muse_story_next(void){if(!s_lock||!s.text)return;LOCK();muse_story_plan plan;muse_story_plan_build(&plan,s.text);if(plan.count)s.seek=plan.cues[(s.shown+1)%plan.count];UNLOCK();}
void muse_story_clear(void){if(!s_lock||!s.text)return;muse_story_begin("",false);}

/* Display-task-only fallback. Cache the plan in PSRAM, redraw at scene changes,
 * and leave every network/DMA guard in the background worker unchanged. */
static void local_frame(void){
 static muse_story_plan *plan;
 static uint32_t generation,revision;
 static unsigned shown=99;
 if(s_started||!s_lock||!s.text||!muse_settings_story_art())return;
 LOCK();uint32_t gen=s.generation,rev=s.revision;size_t seek=s.seek;
 bool active=s.requested&&s.text[0];UNLOCK();
 if(!active)return;
 if(!plan){plan=heap_caps_calloc(1,sizeof(*plan),CAPS);if(!plan)return;}
 if(gen!=generation||rev!=revision){
  char *text=heap_caps_malloc(8193,CAPS);if(!text)return;
  LOCK();bool same=s.generation==gen&&s.revision==rev;
  if(same){strlcpy(text,s.text,8193);}
  UNLOCK();
  if(!same){free(text);return;}
  muse_story_plan_build(plan,text);free(text);generation=gen;revision=rev;shown=99;
 }
 if(!plan->count||s_started)return;
 unsigned scene=muse_story_scene_at(plan,seek);
 if(scene!=shown){
  int64_t started=esp_timer_get_time();publish(gen,plan,scene,NULL,0,2);
  LOCK();bool ready=s.generation==gen&&s.pending&&s.frame.pixels&&s.frame.scene==scene;UNLOCK();
  if(ready){shown=scene;ESP_LOGI("muse_story","Local PSRAM frame prepared in %u ms",(unsigned)((esp_timer_get_time()-started)/1000));}
 }
}
bool muse_story_take_frame(muse_story_frame *out){if(!s_lock||!s.text||!out)return false;worker_start();local_frame();LOCK();bool yes=s.pending;if(yes){*out=s.frame;s.pending=false;s.frame.pixels=NULL;}UNLOCK();return yes;}
void muse_story_diagnostic(unsigned *generation,unsigned *scene,unsigned *ready,unsigned *phase){
 *generation=*scene=*ready=*phase=0;if(!s_lock||!s.text)return;LOCK();*generation=s.generation;*scene=s.shown;*ready=s.ready;*phase=s.phase;UNLOCK();
}
