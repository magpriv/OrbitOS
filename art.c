#include <pspkernel.h>
#include <string.h>
#include <stdlib.h>
#include <malloc.h>
#include "art.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_SIMD
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_THREAD_LOCALS
#include <stb_image.h>

enum{S_NONE,S_WANT,S_LOADING,S_READY,S_FAILED,S_DROP};
typedef struct{volatile int state,prio;volatile unsigned used;Tex t;}Slot;
static Slot slots[MAX_ENTRIES][2];
static char dir[256];
static volatile unsigned frameNo=10;
static volatile int paused,busy;

static int pow2(int n){int p=1;while(p<n)p<<=1;return p;}

// Only the main thread moves a slot NONE->WANT and READY->DROP; only the loader does everything else.
static void load(int e,int k){
 Slot*s=&slots[e][k];
 unsigned char*buf;int len,w,h,n,own;
 if(artRead(&entries[e],k,dir[0]?dir:NULL,&buf,&len,&own)){s->state=S_FAILED;return;}
 // Its size first: a tiny file can claim a picture that wouldn't fit in memory.
 if(!stbi_info_from_memory(buf,len,&w,&h,&n)||w<=0||h<=0||w>512||h>512){free(buf);s->state=S_FAILED;return;}
 unsigned char*px=stbi_load_from_memory(buf,len,&w,&h,&n,4);
 free(buf);
 if(!px||w<=0||h<=0||w>512||h>512){if(px)stbi_image_free(px);s->state=S_FAILED;return;}
 int tbw=(w+3)&~3;
 int hh=(h+7)&~7;unsigned char*t=memalign(64,(tbw*hh*4+63)&~63);
 if(!t){stbi_image_free(px);s->state=S_FAILED;return;}
 memset(t,0,tbw*hh*4);   // each block: 4 pixels wide, 8 rows
 for(int y=0;y<h;y++){unsigned char*o=t+(y&~7)*tbw*4+(y&7)*16;for(int x=0;x<w;x+=4)memcpy(o+x*32,px+(y*w+x)*4,(w-x<4?w-x:4)*4);}
 stbi_image_free(px);
 sceKernelDcacheWritebackRange(t,tbw*hh*4);  // the GU reads main memory, not the CPU cache
 s->t=(Tex){t,w,h,tbw,pow2(w),pow2(h),own,1};
 s->state=S_READY;
}

static int loaderThread(SceSize a,void*b){
 (void)a;(void)b;
 while(1){
  busy=1;
  if(paused){busy=0;sceKernelDelayThread(4000);continue;}
  int be=-1,bk=0,bp=-1;
  for(int e=0;e<entryCount;e++)for(int k=0;k<2;k++){
   Slot*s=&slots[e][k];
   if(s->state==S_DROP){free(s->t.px);s->t.px=NULL;s->state=S_NONE;continue;}
   if(s->state!=S_WANT)continue;
   if(frameNo-s->used>3){s->state=S_NONE;continue;}  // not wanted any more (focus moved on)
   if(s->prio>bp){bp=s->prio;be=e;bk=k;}
  }
  if(be<0){busy=0;sceKernelDelayThread(4000);continue;}
  slots[be][bk].state=S_LOADING;
  load(be,bk);
  busy=0;
 }
 return 0;
}

void artStart(const char*artDir){
 strncpy(dir,artDir?artDir:"",sizeof dir-1);
 // Lower priority than the main thread (0x20): it only runs while the main thread waits for the vblank.
 SceUID th=sceKernelCreateThread("art",loaderThread,0x30,0x10000,PSP_THREAD_ATTR_USER,0);
 if(th>=0)sceKernelStartThread(th,0,0);
}
const Tex*artGet(int e,int k,int prio){
 if(e<0||e>=entryCount)return NULL;
 Slot*s=&slots[e][k];
 s->used=frameNo;
 if(s->state==S_READY)return &s->t;
 if(s->state==S_NONE){s->prio=prio;s->state=S_WANT;}
 else if(s->state==S_WANT)s->prio=prio;
 return NULL;
}
int artMissing(int e,int k){return e<0||e>=entryCount||slots[e][k].state==S_FAILED;}
void artFrame(void){
 int n=0;
 for(int e=0;e<entryCount;e++)if(slots[e][ART_PIC1].state==S_READY)n++;
 while(n>PIC1_KEEP){
  int old=-1;
  for(int e=0;e<entryCount;e++){Slot*s=&slots[e][ART_PIC1];
   if(s->state==S_READY&&s->used!=frameNo&&(old<0||s->used<slots[old][ART_PIC1].used))old=e;}
  if(old<0)break;
  slots[old][ART_PIC1].state=S_DROP;n--;
 }
 frameNo++;
}
void artPause(int on){paused=on;if(on)while(busy)sceKernelDelayThread(2000);}
void artReset(void){  // only while paused: every texture freed, every slot empty (the entries are about to change)
 for(int e=0;e<MAX_ENTRIES;e++)for(int k=0;k<2;k++){Slot*s=&slots[e][k];
  if(s->t.px&&(s->state==S_READY||s->state==S_DROP))free(s->t.px);
  s->t.px=NULL;s->state=S_NONE;}
}
