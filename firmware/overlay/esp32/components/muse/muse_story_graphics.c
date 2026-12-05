/* SPDX-License-Identifier: Apache-2.0 */
#include "muse_story_graphics.h"
#include <ctype.h>
#include <string.h>
#include <stdio.h>
enum {ART_LANTERN=1,ART_PERSON=2};
static bool word(const char *text,size_t len,const char *wanted){
 size_t n=strlen(wanted);if(n>len)return false;
 for(size_t i=0;i+n<=len;i++){
  if(i&&isalpha((unsigned char)text[i-1]))continue;
  size_t j=0;while(j<n&&tolower((unsigned char)text[i+j])==(unsigned char)wanted[j])j++;
  if(j==n&&(i+n==len||!isalpha((unsigned char)text[i+n])))return true;
 }return false;
}
bool muse_story_requested(const char *s){
 if(!s)return false;
 size_t n=strlen(s);
 const char *keys[]={"story","stories","tale","fairytale","creepypasta","creepypastas","creepy pasta","creepy pastas","creep pasta","bedtime","fable","artwork","story art","background art","cover art","illustrations",NULL};
 for(unsigned i=0;keys[i];i++)if(word(s,n,keys[i]))return true;
 return false;
}
static uint32_t hash_text(const char *s,size_t n){uint32_t h=2166136261u;for(size_t i=0;i<n;i++)h=(h^(unsigned char)s[i])*16777619u;return h;}
static muse_story_scene describe(const char *s,size_t n,uint32_t seed,unsigned fallback){
 static const char *keys[10][9]={
  {"forest","woods","woodland","pine","trees","tree","grove",NULL},
  {"river","stream","brook","waterfall","bridge","creek",NULL},
  {"mountain","mountains","summit","peak","valley","snow",NULL},
  {"ocean","sea","ship","boat","island","waves","sail",NULL},
  {"space","planet","spaceship","galaxy","astronaut","orbit","starship",NULL},
  {"castle","palace","kingdom","princess","knight","fortress",NULL},
  {"city","street","skyscraper","rooftop","alley","town",NULL},
  {"scp","foundation","laboratory","containment","facility","corridor","anomaly",NULL},
  {"room","house","bedroom","library","door","window","hallway",NULL},
  {"desert","dunes","sand","oasis","caravan",NULL}};
 unsigned best=0,kind=fallback;for(unsigned k=0;k<10;k++){
  unsigned score=0;for(unsigned j=0;keys[k][j];j++)if(word(s,n,keys[k][j]))score+=j<3?3:2;
  if(score>best){best=score;kind=k;}
 }
 muse_story_scene a={.seed=seed,.kind=(uint8_t)kind};
 const char *dark[]={"night","moon","moonlit","dark","midnight","haunted","horror","scp","stars",NULL};
 const char *people[]={"traveler","traveller","girl","boy","woman","man","keeper","child",NULL};
 for(unsigned i=0;dark[i];i++)if(word(s,n,dark[i]))a.night=1;
 for(unsigned i=0;people[i];i++)if(word(s,n,people[i]))a.flags|=ART_PERSON;
 if(word(s,n,"lantern")||word(s,n,"candle"))a.flags|=ART_LANTERN;
 if(kind==MUSE_ART_SPACE||kind==MUSE_ART_LAB)a.night=1;
 return a;
}
static void title(muse_story_plan *p,const char *s){
 while(*s==' '||*s=='\n'||*s=='\r')s++;
 bool heading=*s=='#'||(*s=='*'&&s[1]=='*');
 if(!heading){
  if(!strncmp(s,"Title: ",7)||!strncmp(s,"TITLE: ",7))s+=7;
  size_t n=strcspn(s,"\r\n");
  if(n>2&&n<80&&s[n]&&s[n-1]!='.'&&s[n-1]!='!'&&s[n-1]!='?'){
   memcpy(p->title,s,n);p->title[n]=0;return;
  }
 }
 if(heading){while(*s=='#'||*s=='*'||*s==' ')s++;size_t n=strcspn(s,"\r\n");while(n&&(s[n-1]=='*'||s[n-1]==' '))n--;
  if(n>0&&n<sizeof(p->title)){memcpy(p->title,s,n);p->title[n]=0;return;}}
 snprintf(p->title,sizeof(p->title),"A story to remember");
}
void muse_story_plan_build(muse_story_plan *p,const char *text){
 memset(p,0,sizeof(*p));if(!text||!*text)return;
 size_t n=strlen(text);if(n>8192)n=8192;while(n&&((unsigned char)text[n]&0xc0)==0x80)n--;
 p->bytes=(uint32_t)n;title(p,text);unsigned words=0;bool in=false;
 for(size_t i=0;i<n;i++){bool a=isalnum((unsigned char)text[i])!=0;if(a&&!in)words++;in=a;}
 p->count=words<80?2:4;uint32_t seed=hash_text(text,n);
 size_t opening=0;unsigned breaks=0;
 for(size_t j=0;j+1<n;j++)if(text[j]=='\n'&&text[j+1]=='\n'&&++breaks==2){opening=j;break;}
 if(!opening)opening=n<600?n:600;
 muse_story_scene all=describe(text,opening,seed,MUSE_ART_FOREST);
 for(unsigned i=0;i<p->count;i++){
  size_t at=i?(n*i/p->count):0;
  if(i){size_t target=at,limit=at>180?at-180:0;while(at>limit&&!(text[at-1]=='\n'&&text[at]=='\n'))at--;if(at==limit)at=target;}
  while(at<n&&((unsigned char)text[at]&0xc0)==0x80)at++;
  p->cues[i]=(uint32_t)at;size_t content=at;while(content<n&&(text[content]=='\n'||text[content]=='\r'||text[content]==' '))content++;
  size_t take=0;while(content+take<n&&take<750){if(take&&text[content+take]=='\n'&&text[content+take-1]=='\n')break;take++;}
  p->scenes[i]=i?describe(text+content,take,seed+0x9e3779b9u*i,all.kind):all;
 }
}
unsigned muse_story_scene_at(const muse_story_plan *p,size_t byte){
 if(!p||!p->count)return 0;
 unsigned chosen=0;
 for(unsigned i=1;i<p->count;i++)if(byte>=p->cues[i])chosen=i;
 return chosen;
}
typedef struct {uint16_t *p;int w,h;} surface;
static uint16_t rgb(unsigned c){return (uint16_t)(((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31));}
static unsigned mix(unsigned a,unsigned b,unsigned t){unsigned r=(((a>>16)&255)*(255-t)+((b>>16)&255)*t)/255,g=(((a>>8)&255)*(255-t)+((b>>8)&255)*t)/255,v=((a&255)*(255-t)+(b&255)*t)/255;return (r<<16)|(g<<8)|v;}
static void dot(surface *s,int x,int y,unsigned c){if(x>=0&&x<s->w&&y>=0&&y<s->h)s->p[y*s->w+x]=rgb(c);}
static void box(surface *s,int x,int y,int w,int h,unsigned c){int r=x+w,b=y+h;if(x<0)x=0;if(y<0)y=0;if(r>s->w)r=s->w;if(b>s->h)b=s->h;for(int j=y;j<b;j++)for(int i=x;i<r;i++)s->p[j*s->w+i]=rgb(c);}
static void disc(surface *s,int x,int y,int r,unsigned c){for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++)if(i*i+j*j<=r*r)dot(s,x+i,y+j,c);}
static void glow(surface *s,int x,int y,int r,unsigned c){for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++){
 int d=i*i+j*j,px=x+i,py=y+j;if(d>r*r||px<0||px>=s->w||py<0||py>=s->h)continue;
 unsigned p=s->p[py*s->w+px];unsigned before=((((p>>11)&31)*255/31)<<16)|((((p>>5)&63)*255/63)<<8)|((p&31)*255/31);
 dot(s,px,py,mix(before,c,(unsigned)(r*r-d)*90/(unsigned)(r*r)));
}}
static void tri(surface *s,int x1,int y1,int x2,int y2,int x3,int y3,unsigned c){
 if(y1>y2){int t=y1;y1=y2;y2=t;t=x1;x1=x2;x2=t;}if(y2>y3){int t=y2;y2=y3;y3=t;t=x2;x2=x3;x3=t;}if(y1>y2){int t=y1;y1=y2;y2=t;t=x1;x1=x2;x2=t;}
 for(int y=y1<0?0:y1;y<=y3&&y<s->h;y++){
  int a=y3==y1?x1:x1+(x3-x1)*(y-y1)/(y3-y1);
  int b=y<y2?(y2==y1?x2:x1+(x2-x1)*(y-y1)/(y2-y1)):(y3==y2?x3:x2+(x3-x2)*(y-y2)/(y3-y2));
  if(a>b){int t=a;a=b;b=t;}box(s,a,y,b-a+1,1,c);
 }
}
static uint32_t random_next(uint32_t *r){*r=*r*1664525u+1013904223u;return *r;}
static void pine(surface *s,int x,int y,int h,unsigned c){box(s,x-1,y-h/2,3,h/2,0x12232b);for(int k=0;k<3;k++){int top=y-h+k*h/5;tri(s,x,top,x-h/4,y-h/3+k*h/7,x+h/4,y-h/3+k*h/7,c);}}
void muse_story_render(uint16_t *pixels,unsigned width,unsigned height,const muse_story_scene *a,unsigned index){
 if(!pixels||!a||width<16||height<16||width>512||height>512)return;
 surface s={pixels,(int)width,(int)height};int w=s.w,h=s.h;uint32_t rng=a->seed^(index*8191u);
 unsigned sky=a->night?0x17122e:0x6cbbd4,haze=a->night?0x355f74:0xe6d9bb,ink=0x111c30,accent=0xbba0f7;
 if(a->kind==MUSE_ART_DESERT){sky=a->night?0x282344:0xe8ad86;haze=0xcf9171;}
 if(a->kind==MUSE_ART_LAB){sky=0x101a2e;haze=0x284e62;accent=0x78dfdb;}
 for(int y=0;y<h;y++){unsigned c=mix(sky,haze,(unsigned)y*180/(unsigned)h);box(&s,0,y,w,1,c);}
 if(a->night){for(unsigned i=0;i<80;i++){int x=(int)(random_next(&rng)%(unsigned)w),y=(int)(random_next(&rng)%(unsigned)(h*3/5));dot(&s,x,y,0xc5d3e7);}disc(&s,w*4/5,h/5,h/13,0x607990);disc(&s,w*4/5,h/5,h/16,0xe6dfbc);}
 else{disc(&s,w*4/5,h/5,h/11,0xe1c28e);disc(&s,w*4/5,h/5,h/15,0xffe9b4);}
 for(int i=0;i<5;i++){int x=i*w/4-w/8,peak=h/3+(int)(random_next(&rng)%(unsigned)(h/6));tri(&s,x,peak,x-w/3,h*3/4,x+w/3,h*3/4,mix(0x547e86,ink,40+i*15));}
 box(&s,0,h*2/3,w,h/3,0x173d42);
 switch(a->kind){
 case MUSE_ART_RIVER:
  tri(&s,w/2,h/2,w/5,h,w*4/5,h,0x4a929d);tri(&s,w/2,h/2,w/3,h,w*2/3,h,0x224f70);
  for(int i=0;i<12;i++){int y=h*3/5+i*h/35;box(&s,w/2-i*w/100,y,w/18+i*w/90,1,mix(0x8bcad0,0x254854,i*14));}
  for(int i=0;i<9;i++){int x=(int)(random_next(&rng)%(unsigned)(w/3));pine(&s,x,h*4/5,h/3,0x123a3d);pine(&s,w-x,h*4/5,h/3,0x16313a);}break;
 case MUSE_ART_FOREST:
  tri(&s,w/2,h*2/3,w/4,h,w*3/4,h,0x738173);tri(&s,w/2,h*2/3,w/3,h,w*2/3,h,0xa2a58a);
  for(int i=0;i<22;i++){int x=(int)(random_next(&rng)%(unsigned)w),t=h/5+(int)(random_next(&rng)%(unsigned)(h/3));if(x>w*2/5&&x<w*3/5)continue;pine(&s,x,h*9/10,t,mix(0x1c6762,ink,i*6));}break;
 case MUSE_ART_SPACE:
  box(&s,0,h*2/3,w,h/3,0x1d1e3c);disc(&s,w/4,h/3,h/7,0x7a6db0);disc(&s,w/4-h/40,h/3-h/40,h/11,0x9787c6);
  tri(&s,w*3/5,h*3/5,w*4/5,h*4/5,w/2,h*4/5,0xb9d5dc);tri(&s,w*3/5,h*3/5,w*3/5,h*4/5,w/2,h*4/5,0x6889a2);box(&s,w*11/20,h*3/4,w/12,2,0x79efdd);break;
 case MUSE_ART_CASTLE:
  box(&s,w/3,h*2/5,w/3,h/3,0x273447);for(int k=0;k<3;k++){int x=w/3+k*w/6;box(&s,x-w/22,h/3,w/11,h*2/5,0x334657);tri(&s,x,h/4,x-w/14,h*2/5,x+w/14,h*2/5,0x71628a);box(&s,x-2,h*5/12,4,h/15,0xf2cb89);}disc(&s,w/2,h*7/10,h/14,0x132536);box(&s,w/2-h/14,h*7/10,h/7,h/10,0x132536);break;
 case MUSE_ART_SEA:
  box(&s,0,h/2,w,h/2,0x225e76);for(int i=0;i<10;i++)box(&s,(i%3)*w/15,h/2+i*h/20,w*4/5,1,0x4a94a2);
  tri(&s,w/3,h*3/4,w*2/3,h*3/4,w*3/5,h*4/5,ink);box(&s,w/2,h/3,2,h*5/12,0xd0bd96);tri(&s,w/2+3,h/3,w/2+3,h*2/3,w*2/3,h*2/3,0xf2dfb6);break;
 case MUSE_ART_CITY:
  for(int i=0;i<12;i++){int bw=w/10,bh=h/6+(int)(random_next(&rng)%(unsigned)(h/3)),x=i*w/10-w/15;box(&s,x,h*4/5-bh,bw,bh,0x233449);for(int y=h*4/5-bh+5;y<h*4/5;y+=8)for(int xx=x+3;xx<x+bw-2;xx+=6)if(random_next(&rng)&1)box(&s,xx,y,2,3,0xc5ae79);}break;
 case MUSE_ART_LAB:
  tri(&s,0,0,w/2,h/2,0,h,0x183343);tri(&s,w,0,w/2,h/2,w,h,0x234454);box(&s,w*2/5,h/3,w/5,h*2/5,0x101d30);box(&s,w*2/5+3,h/3+3,w/5-6,h*2/5-6,0x256172);box(&s,w/2-1,h/3,2,h*2/5,0x8aeadc);disc(&s,w/2,h*7/15,h/24,0xe0bb79);box(&s,w*2/5,h*3/4,w/5,2,0xcda76d);break;
 case MUSE_ART_ROOM:
  box(&s,w/6,h/5,w/3,h*2/5,0x5c8f9f);box(&s,w/6+3,h/5+3,w/3-6,h*2/5-6,0x1b3856);box(&s,w/3,h/5,2,h*2/5,0xb4aa92);box(&s,w/6,h*2/5,w/3,2,0xb4aa92);box(&s,w*3/5,h/4,w/4,h/2,0x23303c);for(int i=0;i<4;i++)box(&s,w*3/5,h/3+i*h/10,w/4,2,0x8c796b);break;
 case MUSE_ART_DESERT:
  tri(&s,0,h*3/5,0,h,w,h,0xc18a65);tri(&s,w,h/2,w,h,w/3,h,0x9c6c61);tri(&s,w/4,h*2/3,w/3,h/2,w*5/12,h*2/3,0x574953);break;
 default:tri(&s,w/2,h/4,w/5,h*4/5,w*4/5,h*4/5,0x366572);tri(&s,w/2,h/4,w*2/5,h/2,w*3/5,h/2,0xe3dec8);break;
 }
 if(a->flags&ART_PERSON){int x=w*3/5,y=h*4/5,r=h/40;disc(&s,x,y-h/8,r,0x16202b);tri(&s,x,y-h/10,x-r*2,y,x+r*2,y,0x152330);}
 if(a->flags&ART_LANTERN){int x=w*2/5,y=h*4/5,r=h/22;glow(&s,x,y,r*3,0xffd689);box(&s,x-r,y-r,r*2,r*2,0xffd784);box(&s,x-r-2,y-r-2,r*2+4,2,0x243340);box(&s,x-r-2,y+r,r*2+4,2,0x243340);}
 /* Quiet lower third for readable glass cards; saturated artwork stays above. */
 for(int y=h*3/5;y<h;y++)for(int x=0;x<w;x++){
  unsigned p=pixels[y*w+x],v=(unsigned)(y-h*3/5)*70/(unsigned)(h*2/5);
  unsigned r=(p>>11)&31,g=(p>>5)&63,b=p&31;pixels[y*w+x]=(uint16_t)(((r*(255-v)/255)<<11)|((g*(255-v)/255)<<5)|(b*(255-v)/255));
 }
 if(!index){box(&s,8,h/12,2,h*5/6,accent);box(&s,12,h/12,1,h*5/6,0x7d7fa6);box(&s,8,h/12,w-16,1,accent);box(&s,8,h*11/12,w-16,1,accent);box(&s,w-9,h/12,1,h*5/6,accent);}
}
