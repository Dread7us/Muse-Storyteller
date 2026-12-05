/* SPDX-License-Identifier: Apache-2.0 */
#include "muse_diagnostics.h"
#include "muse_diagnostics_ring.h"
#include "muse_module_llm.h"
#include "muse_native_voice.h"
#include "muse_memory.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "nvs.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
EXT_RAM_BSS_ATTR static muse_diag_ring_t ring,snapshot;
static uint32_t boot_id,persisted,write_errors;
static bool initialized,force_flush;
static int64_t last_write=-15000000;
static nvs_handle_t store;
static bool store_open;
static const char *event_name(unsigned id){switch(id){
case 1:return "boot";case 2:return "connect_start";case 3:return "connect_result";case 4:return "disconnect";case 5:return "connection_retry";
case 6:return "network_state";
case 10:return "voice_begin";case 11:return "file_request";case 12:return "module_rpc";case 13:return "section_wait";case 14:return "piper_section";case 15:return "voice_recovery";case 16:return "voice_end";
case 20:return "module_state";case 21:return "module_timeout";case 22:return "wake_result";case 23:return "live_end";case 31:return "diagnostic_test";default:return "unknown";}}
uint32_t muse_diag_job(const char *key){uint32_t value=2166136261u;if(!key)return 0;for(unsigned n=0;key[n]&&n<80;n++)value=(value^(unsigned char)key[n])*16777619u;return value;}
void muse_diag_record(unsigned event,uint32_t job,int code,int stage,int detail){
 if(!initialized)return;
 time_t t=time(NULL);muse_diag_event_t e={.boot=boot_id,.uptime_s=(uint32_t)(esp_timer_get_time()/1000000),.unix_s=t>=1735689600&&(uint64_t)t<=UINT32_MAX?(uint32_t)t:0,.job=job,.event=event,.code=code,.stage=stage,.detail=detail,.heap=(uint32_t)heap_caps_get_free_size(MALLOC_CAP_INTERNAL)};
 portENTER_CRITICAL(&lock);muse_diag_append(&ring,e);portEXIT_CRITICAL(&lock);
}
void muse_diagnostics_flush(void){portENTER_CRITICAL(&lock);force_flush=true;portEXIT_CRITICAL(&lock);}
static bool safe_to_write(void){
 muse_module_llm_status_t voice;muse_module_llm_status(&voice);muse_native_voice_status_t native;muse_native_voice_status(&native);
 return !native.active&&!muse_memory_recorder_active()&&(voice.state==MUSE_MODULE_LLM_READY||voice.state==MUSE_MODULE_LLM_DISCOVERING||voice.state==MUSE_MODULE_LLM_UNAVAILABLE||voice.state==MUSE_MODULE_LLM_NEEDS_MODELS||voice.state==MUSE_MODULE_LLM_MODELS_MISSING||voice.state==MUSE_MODULE_LLM_PROTOCOL_UNVERIFIED||voice.state==MUSE_MODULE_LLM_ERROR);
}
/* Called only by app_run's existing internal-RAM background task. A separate
 * internal stack would take scarce DMA-capable RAM from the download gate;
 * a PSRAM stack cannot safely perform the NVS writes. No UI/audio caller writes. */
void muse_diagnostics_poll(void){
  if(!initialized)return;
  portENTER_CRITICAL(&lock);bool dirty=ring.sequence!=persisted,forced=force_flush;portEXIT_CRITICAL(&lock);
  if(!dirty||!store_open||(!forced&&esp_timer_get_time()-last_write<15000000)||!safe_to_write())return;
  portENTER_CRITICAL(&lock);snapshot=ring;force_flush=false;portEXIT_CRITICAL(&lock);snapshot.checksum=muse_diag_checksum(&snapshot);
  esp_err_t error=nvs_set_blob(store,"events",&snapshot,sizeof(snapshot));if(error==ESP_OK)error=nvs_commit(store);
  portENTER_CRITICAL(&lock);if(error==ESP_OK)persisted=snapshot.sequence;else write_errors++;portEXIT_CRITICAL(&lock);last_write=esp_timer_get_time();
}
void muse_diagnostics_init(void){
 if(initialized)return;
 muse_diag_ring_init(&ring);store_open=nvs_open("muse_diag",NVS_READWRITE,&store)==ESP_OK;
 if(store_open){size_t size=sizeof(snapshot);if(nvs_get_blob(store,"events",&snapshot,&size)==ESP_OK&&size==sizeof(snapshot)&&muse_diag_valid(&snapshot)){ring=snapshot;persisted=ring.sequence;}}
 boot_id=esp_random();initialized=true;
 muse_diag_record(MUSE_DIAG_BOOT,0,(int)esp_reset_reason(),store_open?1:0,0);
}
size_t muse_diagnostics_json(char *out,size_t cap){
 if(!out||cap<64)return 0;
 if(cap<256)return (size_t)snprintf(out,cap,"{\"available\":false}");
 muse_diag_ring_t *copy=heap_caps_malloc(sizeof(*copy),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(!copy){snprintf(out,cap,"{\"available\":false}");return 0;}
 portENTER_CRITICAL(&lock);*copy=ring;uint32_t saved=persisted,errors=write_errors;portEXIT_CRITICAL(&lock);
 size_t at=(size_t)snprintf(out,cap,"{\"schema\":1,\"durable\":%s,\"boot\":%lu,\"persisted\":%lu,\"sequence\":%lu,\"write_errors\":%lu,\"dma_free\":%lu,\"dma_largest\":%lu,\"events\":[",store_open?"true":"false",(unsigned long)boot_id,(unsigned long)saved,(unsigned long)copy->sequence,(unsigned long)errors,(unsigned long)heap_caps_get_free_size(MALLOC_CAP_DMA),(unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_DMA));
 for(unsigned i=0;i<copy->count&&at+300<cap;i++){
  muse_diag_event_t *e=&copy->events[(copy->next+MUSE_DIAG_COUNT-copy->count+i)%MUSE_DIAG_COUNT];
  int n=snprintf(out+at,cap-at,"%s{\"seq\":%lu,\"boot\":%lu,\"up\":%lu,\"utc\":%lu,\"job\":%lu,\"event\":\"%s\",\"code\":%ld,\"stage\":%ld,\"detail\":%ld,\"heap\":%lu,\"repeat\":%lu}",i?",":"",(unsigned long)e->sequence,(unsigned long)e->boot,(unsigned long)e->uptime_s,(unsigned long)e->unix_s,(unsigned long)e->job,event_name(e->event),(long)e->code,(long)e->stage,(long)e->detail,(unsigned long)e->heap,(unsigned long)e->repeats);
  if(n<0||(size_t)n>=cap-at)break;
  at+=(size_t)n;
 }
 if(at+3<cap){out[at++]=']';out[at++]='}';out[at]=0;}free(copy);return at;
}
