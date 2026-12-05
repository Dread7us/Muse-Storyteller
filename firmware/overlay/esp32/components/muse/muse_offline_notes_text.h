#pragma once
#include <stddef.h>
#include <stdbool.h>
#include <ctype.h>
/* Remove Recorder timestamps for local readback; retain every spoken word. */
static inline void muse_offline_note_speech(const char *text,char *out,size_t cap){
    size_t n=0;bool start=true;
    while(text&&*text&&n+1<cap){
        if(start&&text[0]=='['&&isdigit((unsigned char)text[1])&&isdigit((unsigned char)text[2])&&text[3]==':'){
            const char *p=text+4;while(isdigit((unsigned char)*p)||*p==':'||*p==' ')p++;
            if(*p=='p'&&p[1]=='a'&&p[2]=='r'&&p[3]=='t'&&p[4]=='i'&&p[5]=='a'&&p[6]=='l')p+=7;
            if(*p==']'){text=p+1;if(*text==' ')text++;}
        }
        if(!*text)break;
        char c=*text++;out[n++]=c;start=c=='\n';
    }
    if(cap)out[n]=0;
}
