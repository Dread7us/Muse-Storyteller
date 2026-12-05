/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define MUSE_LIVE_WINDOW 2
typedef struct {unsigned seq;bool capture,flush,audio;int64_t sent;} muse_live_packet_t;
typedef struct {unsigned head,count,next;muse_live_packet_t packet[MUSE_LIVE_WINDOW];} muse_live_window_t;
static inline unsigned muse_live_window_index(const muse_live_window_t *w,unsigned n){return (w->head+n)%MUSE_LIVE_WINDOW;}
static inline bool muse_live_window_can_send(const muse_live_window_t *w,bool capture,bool flush){
    if(w->count>=MUSE_LIVE_WINDOW)return false;
    if(!w->count)return true;
    if(capture||flush)return false;
    for(unsigned i=0;i<w->count;i++){
        const muse_live_packet_t *p=&w->packet[muse_live_window_index(w,i)];
        if(p->capture||p->flush)return false;
    }
    return true;
}
static inline int muse_live_window_reserve(muse_live_window_t *w,bool capture,bool flush,bool audio,int64_t now){
    if(!muse_live_window_can_send(w,capture,flush))return -1;
    unsigned at=muse_live_window_index(w,w->count++);
    w->packet[at]=(muse_live_packet_t){.seq=w->next++,.capture=capture,.flush=flush,.audio=audio,.sent=now};
    return (int)at;
}
static inline int muse_live_window_find(const muse_live_window_t *w,unsigned seq){
    for(unsigned i=0;i<w->count;i++){unsigned at=muse_live_window_index(w,i);if(w->packet[at].seq==seq)return (int)at;}
    return -1;
}
static inline void muse_live_window_retire(muse_live_window_t *w){w->head=(w->head+1)%MUSE_LIVE_WINDOW;--w->count;}
/* 1: a new ACK; 0: an old ACK; -1: an impossible/unsafe ACK. */
static inline int muse_live_window_ack(muse_live_window_t *w,unsigned seq,bool *capture,bool *flushed){
    int at=muse_live_window_find(w,seq);
    if(at<0)return seq<w->next?0:-1;
    for(unsigned i=0;i<w->count;i++){
        unsigned k=muse_live_window_index(w,i);
        if(w->packet[k].capture&&k!=(unsigned)at)return -1;
        if(k==(unsigned)at)break;
    }
    *capture=w->packet[at].capture;*flushed=w->packet[at].flush;
    while(w->count){unsigned s=w->packet[w->head].seq;muse_live_window_retire(w);if(s==seq)break;}
    return 1;
}
/* Output-only commits may be acknowledged cumulatively by a NACK's next_seq.
 * A microphone packet always needs its cached ACK, including its PCM. */
static inline int muse_live_window_nack(muse_live_window_t *w,unsigned expected,unsigned *retry){
    if(expected>w->next)return -1;
    while(w->count&&w->packet[w->head].seq<expected&&!w->packet[w->head].capture&&!w->packet[w->head].flush)muse_live_window_retire(w);
    if(!w->count)return 0;
    muse_live_packet_t *p=&w->packet[w->head];
    if(expected<p->seq)return 0;
    *retry=p->seq;
    return 1;
}
static inline bool muse_live_window_output_pending(const muse_live_window_t *w){
    for(unsigned i=0;i<w->count;i++){const muse_live_packet_t *p=&w->packet[muse_live_window_index(w,i)];if(p->audio||p->flush)return true;}
    return false;
}
