/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#define MUSE_DIAG_COUNT 64
#define MUSE_DIAG_MAGIC 0x4d444731u
typedef struct {uint32_t sequence,boot,uptime_s,unix_s,job,event;int32_t code,stage,detail;uint32_t heap,repeats;} muse_diag_event_t;
typedef struct {uint32_t magic,schema,sequence,count,next,checksum;muse_diag_event_t events[MUSE_DIAG_COUNT];} muse_diag_ring_t;
static inline uint32_t muse_diag_checksum(const muse_diag_ring_t *ring){
 const unsigned char *p=(const unsigned char *)ring;uint32_t value=2166136261u;
 for(unsigned i=0;i<sizeof(*ring);i++){unsigned char byte=i>=20&&i<24?0:p[i];value=(value^byte)*16777619u;}return value;
}
static inline bool muse_diag_valid(const muse_diag_ring_t *r){return r->magic==MUSE_DIAG_MAGIC&&r->schema==1&&r->count<=MUSE_DIAG_COUNT&&r->next<MUSE_DIAG_COUNT&&r->checksum==muse_diag_checksum(r);}
static inline void muse_diag_ring_init(muse_diag_ring_t *r){memset(r,0,sizeof(*r));r->magic=MUSE_DIAG_MAGIC;r->schema=1;}
static inline bool muse_diag_append(muse_diag_ring_t *r,muse_diag_event_t e){
 if(e.event==0||e.event>31)return false;
 if(r->count){muse_diag_event_t *last=&r->events[(r->next+MUSE_DIAG_COUNT-1)%MUSE_DIAG_COUNT];
  if(last->boot==e.boot&&last->job==e.job&&last->event==e.event&&last->code==e.code&&last->stage==e.stage&&last->detail==e.detail&&e.uptime_s>=last->uptime_s&&e.uptime_s-last->uptime_s<5){last->uptime_s=e.uptime_s;if(last->repeats<UINT32_MAX)last->repeats++;last->sequence=++r->sequence;return true;}}
 e.sequence=++r->sequence;e.repeats=1;r->events[r->next]=e;r->next=(r->next+1)%MUSE_DIAG_COUNT;if(r->count<MUSE_DIAG_COUNT)r->count++;return true;
}
