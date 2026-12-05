/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
/* Two in-flight 2560-sample blocks keep total credit below the Module's
 * 16000-sample limit, even if the latest acknowledgement is delayed. */
#define MUSE_LIVE_TARGET_SAMPLES 10240
static inline int muse_live_nack_retry(unsigned pending,unsigned seq,unsigned next_seq){
    /* A damaged replay may arrive after the original packet committed. Ask
     * for the same cached ACK again; never advance from a NACK alone. */
    return pending&&(next_seq==seq||next_seq==seq+1);
}
static inline int muse_live_nack_obsolete(unsigned pending,unsigned seq,unsigned next_seq){
    return next_seq<seq || (!pending && next_seq==seq);
}
/* Bind controls and audio together before applying a UART packet. */
static inline uint32_t muse_live_crc_part(uint32_t seed,const char *data,size_t n){
    uint32_t c=~seed;for(size_t i=0;i<n;i++){c^=(uint8_t)data[i];for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(int32_t)(c&1));}return ~c;
}
static inline uint32_t muse_live_request_codec_crc(unsigned seq,unsigned samples,unsigned volume,unsigned flush,unsigned capture,const char *codec,const char *audio){
    char prefix[96];int n=snprintf(prefix,sizeof(prefix),"%u:%u:%u:%u:%u:%s:",seq,samples,volume,flush,capture,codec);
    return muse_live_crc_part(muse_live_crc_part(0,prefix,(size_t)n),audio,strlen(audio));
}
static inline uint32_t muse_live_request_crc(unsigned seq,unsigned samples,unsigned volume,unsigned flush,unsigned capture,const char *audio){
    return muse_live_request_codec_crc(seq,samples,volume,flush,capture,"mulaw16",audio);
}
static inline uint32_t muse_live_reply_crc(unsigned seq,unsigned frames,unsigned playing,uint32_t crc,const char *audio){
    char prefix[96];int n=snprintf(prefix,sizeof(prefix),"%u:%u:%u:%lu:",seq,frames,playing,(unsigned long)crc);
    return muse_live_crc_part(muse_live_crc_part(0,prefix,(size_t)n),audio,strlen(audio));
}
static inline uint32_t muse_live_buffer_crc(unsigned seq,uint32_t reply_crc,unsigned samples){
    char text[80];int n=snprintf(text,sizeof(text),"%u:%lu:%u",seq,(unsigned long)reply_crc,samples);
    return muse_live_crc_part(0,text,(size_t)n);
}
/* Listening stays on the 160 ms microphone clock. Filled speaker packets may
 * go immediately when verified speaker credit is low; a fixed 160 ms wait
 * rounds up to the task tick and progressively starves the 16 kHz speaker. */
static inline int muse_live_step_due(int64_t now,int64_t deadline,unsigned frames,unsigned credit,unsigned buffered,unsigned capturing){
    return now>=deadline || (frames && credit && buffered<MUSE_LIVE_TARGET_SAMPLES && !capturing);
}
static inline int64_t muse_live_step_deadline(int64_t now,int64_t previous,unsigned accelerated){
    return accelerated || now-previous>320000 ? now+160000 : previous+160000;
}
/* Sample-independent mu-law companding. No predictor reset or packet history. */
static inline uint8_t muse_live_mulaw(int16_t pcm){
    int sample=pcm>>2;unsigned mask=0xff;
    if(sample<0){sample=-sample;mask=0x7f;}
    if(sample>8159)sample=8159;
    sample+=33;
    unsigned segment=0;for(int end=63;sample>end&&segment<8;end=(end<<1)|1)segment++;
    unsigned code=segment>=8?0x7f:(segment<<4)|((sample>>(segment+1))&15);
    return (uint8_t)(code^mask);
}
static inline int16_t muse_live_unlaw(uint8_t code){
    unsigned u=(uint8_t)~code;int value=(((u&15)<<3)+132)<<((u>>4)&7);
    return (int16_t)((u&128)?132-value:value-132);
}
