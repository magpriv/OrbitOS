#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <malloc.h>
#include <setjmp.h>
#include <jpeglib.h>
#include "img.h"
#include "id3.h"

#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_SIMD
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_THREAD_LOCALS
#include <stb_image.h>   // implementation lives in art.c

enum{S_NONE,S_WANT,S_LOADING,S_READY,S_FAILED,S_DROP};
#define NSLOT 48
typedef struct{char path[192];int kind,maxDim;volatile int state,prio;volatile unsigned used;Tex t;unsigned bytes;}Slot;
static Slot slots[NSLOT];
static volatile unsigned frameNo=10;
static volatile int paused,busy;

static int pow2(int n){int p=1;while(p<n)p<<=1;return p;}

// ---- read the encoded bytes ----
static unsigned char*readBytes(const char*path,int kind,int*len){
 unsigned off=0,n=0;
 if(kind==IMG_ID3){Id3 t;if(id3Read(path,&t)||!t.picLen)return NULL;off=t.picOff;n=t.picLen;}
 SceUID fd=sceIoOpen(path,PSP_O_RDONLY,0);if(fd<0)return NULL;
 if(kind==IMG_FILE){int s=sceIoLseek32(fd,0,PSP_SEEK_END);n=s>0?s:0;}
 if(!n||n>16*1024*1024){sceIoClose(fd);return NULL;}  // over 16 MB: not a picture we can open
 unsigned char*b=malloc(n);
 if(b){sceIoLseek32(fd,off,PSP_SEEK_SET);if(sceIoRead(fd,b,n)!=(int)n){free(b);b=NULL;}}
 sceIoClose(fd);*len=n;return b;
}

// ---- JPEG through libjpeg, from memory, with errors returned instead of exit() ----
typedef struct{struct jpeg_error_mgr pub;jmp_buf jb;}JErr;
static void jErrExit(j_common_ptr c){longjmp(((JErr*)c->err)->jb,1);}
static void jNop(j_decompress_ptr c){(void)c;}
static boolean jFill(j_decompress_ptr c){static const JOCTET eoi[2]={0xFF,JPEG_EOI};c->src->next_input_byte=eoi;c->src->bytes_in_buffer=2;return TRUE;}
static void jSkip(j_decompress_ptr c,long n){if(n<=0)return;if((size_t)n>c->src->bytes_in_buffer)n=c->src->bytes_in_buffer;c->src->next_input_byte+=n;c->src->bytes_in_buffer-=n;}
static unsigned char*decodeJpeg(const unsigned char*buf,int len,int maxDim,int*ow,int*oh){
 struct jpeg_decompress_struct c;JErr e;struct jpeg_source_mgr src;
 unsigned char*volatile px=NULL;
 c.err=jpeg_std_error(&e.pub);e.pub.error_exit=jErrExit;
 if(setjmp(e.jb)){jpeg_destroy_decompress(&c);free(px);return NULL;}
 jpeg_create_decompress(&c);
 src.init_source=jNop;src.fill_input_buffer=jFill;src.skip_input_data=jSkip;src.resync_to_restart=jpeg_resync_to_restart;src.term_source=jNop;
 src.next_input_byte=buf;src.bytes_in_buffer=len;c.src=&src;
 jpeg_read_header(&c,TRUE);
 // The largest reduction that still leaves at least maxDim on the long side (then a clean box-filter down).
 int big=c.image_width>c.image_height?c.image_width:c.image_height;
 int d=1;while(d<8&&big/(d*2)>=maxDim)d*=2;
 if((long long)c.image_width*c.image_height/(d*d)>4000000){jpeg_destroy_decompress(&c);return NULL;}
 c.scale_num=1;c.scale_denom=d;c.out_color_space=JCS_EXT_RGBA;c.dct_method=JDCT_IFAST;c.do_fancy_upsampling=FALSE;
 jpeg_start_decompress(&c);
 int w=c.output_width,h=c.output_height;
 px=malloc(w*h*4);if(!px)longjmp(e.jb,1);
 while(c.output_scanline<c.output_height){JSAMPROW r=px+c.output_scanline*w*4;jpeg_read_scanlines(&c,&r,1);}
 jpeg_finish_decompress(&c);jpeg_destroy_decompress(&c);
 *ow=w;*oh=h;return px;
}

// Box-filter RGBA down so the long side is at most maxDim; returns a 16-aligned texture buffer.
static unsigned char*toTexture(unsigned char*px,int w,int h,int maxDim,int*tw,int*th,int*tbw){
 int nw=w,nh=h;
 if(w>maxDim||h>maxDim){if(w>=h){nw=maxDim;nh=(int)((long long)h*maxDim/w);}else{nh=maxDim;nw=(int)((long long)w*maxDim/h);}}
 if(nw<1)nw=1;if(nh<1)nh=1;
 int bw=(nw+3)&~3;
 unsigned char*t=memalign(16,bw*nh*4);if(!t)return NULL;
 if(nw==w&&nh==h){for(int y=0;y<h;y++)memcpy(t+y*bw*4,px+y*w*4,w*4);}
 else for(int y=0;y<nh;y++){
  int y0=(long long)y*h/nh,y1=(long long)(y+1)*h/nh;if(y1<=y0)y1=y0+1;
  for(int x=0;x<nw;x++){
   int x0=(long long)x*w/nw,x1=(long long)(x+1)*w/nw;if(x1<=x0)x1=x0+1;
   unsigned s[4]={0,0,0,0},n=0;
   for(int yy=y0;yy<y1;yy++){const unsigned char*p=px+(yy*w+x0)*4;for(int xx=x0;xx<x1;xx++,p+=4){s[0]+=p[0];s[1]+=p[1];s[2]+=p[2];s[3]+=p[3];n++;}}
   unsigned char*o=t+(y*bw+x)*4;o[0]=s[0]/n;o[1]=s[1]/n;o[2]=s[2]/n;o[3]=s[3]/n;
  }
 }
 *tw=nw;*th=nh;*tbw=bw;return t;
}

// ---- M4: thumbnails kept on the card. A cover has to be dug out of its MP3 and a phone photo is megabytes of
// JPEG; decoding either takes the PSP a second or more. So once a small picture (256 or less) has been made
// from a big source, it is saved as a small JPEG in <launcher>/CACHE, named by a hash of the source's path,
// size and date, and read from there next time. Delete the folder at any time; it is rebuilt as needed.
static char cacheDir[200];
void imgSetCacheDir(const char*d){strncpy(cacheDir,d,sizeof cacheDir-1);sceIoMkdir(cacheDir,0777);}
static int cacheName(const Slot*s,char*o,int n){
 if(!cacheDir[0]||s->maxDim>256)return 0;
 SceIoStat st;if(sceIoGetstat(s->path,&st)<0)return 0;
 unsigned h=2166136261u;
 for(const char*p=s->path;*p;p++)h=(h^(unsigned char)*p)*16777619u;
 unsigned v[5]={(unsigned)st.st_size,st.sce_st_mtime.day|st.sce_st_mtime.month<<8|st.sce_st_mtime.year<<16,
                st.sce_st_mtime.second|st.sce_st_mtime.minute<<8|st.sce_st_mtime.hour<<16,(unsigned)s->kind,(unsigned)s->maxDim};
 for(int i=0;i<5;i++)for(int k=0;k<4;k++)h=(h^((v[i]>>(k*8))&255))*16777619u;
 snprintf(o,n,"%s/%08X.JPG",cacheDir,h);return 1;
}
static void cacheWrite(const char*name,const unsigned char*t,int w,int h,int tbw){
 struct jpeg_compress_struct c;JErr e;unsigned char*out=NULL;unsigned long outLen=0;
 c.err=jpeg_std_error(&e.pub);e.pub.error_exit=jErrExit;
 if(setjmp(e.jb)){jpeg_destroy_compress(&c);free(out);return;}
 jpeg_create_compress(&c);jpeg_mem_dest(&c,&out,&outLen);
 c.image_width=w;c.image_height=h;c.input_components=4;c.in_color_space=JCS_EXT_RGBA;
 jpeg_set_defaults(&c);jpeg_set_quality(&c,88,TRUE);c.dct_method=JDCT_IFAST;
 jpeg_start_compress(&c,TRUE);
 while(c.next_scanline<c.image_height){JSAMPROW r=(JSAMPROW)(t+c.next_scanline*tbw*4);jpeg_write_scanlines(&c,&r,1);}
 jpeg_finish_compress(&c);jpeg_destroy_compress(&c);
 if(out&&outLen){
  char tmp[232];snprintf(tmp,sizeof tmp,"%s.TMP",name);  // written whole, then renamed: a half-written file is never read
  SceUID fd=sceIoOpen(tmp,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);
  if(fd>=0){int ok=sceIoWrite(fd,out,outLen)==(int)outLen;sceIoClose(fd);
   if(ok){sceIoRemove(name);ok=sceIoRename(tmp,name)>=0;}
   if(!ok)sceIoRemove(tmp);}
 }
 free(out);
}

static void load(Slot*s){
 int len,w=0,h=0,n,fromCache=0;unsigned char*px=NULL;
 char cn[224];int cacheable=cacheName(s,cn,sizeof cn);
 unsigned char*buf=NULL;
 if(cacheable){
  SceUID fd=sceIoOpen(cn,PSP_O_RDONLY,0);
  if(fd>=0){len=sceIoLseek32(fd,0,PSP_SEEK_END);sceIoLseek32(fd,0,PSP_SEEK_SET);
   if(len>0&&len<512*1024&&(buf=malloc(len))&&sceIoRead(fd,buf,len)==len)px=decodeJpeg(buf,len,s->maxDim,&w,&h);
   sceIoClose(fd);free(buf);buf=NULL;fromCache=px!=NULL;}
 }
 if(!px)buf=readBytes(s->path,s->kind,&len);
 if(buf){
  if(len>3&&buf[0]==0xFF&&buf[1]==0xD8)px=decodeJpeg(buf,len,s->maxDim,&w,&h);
  else if(len>8&&buf[0]==0x89&&buf[1]=='P'){
   if(stbi_info_from_memory(buf,len,&w,&h,&n)&&(long long)w*h<=2500000)px=stbi_load_from_memory(buf,len,&w,&h,&n,4);
  }
  free(buf);
 }
 if(!px){s->state=S_FAILED;return;}
 int tw,th,tbw;unsigned char*t=toTexture(px,w,h,s->maxDim,&tw,&th,&tbw);
 free(px);  // stbi_image_free is free() here
 if(!t){s->state=S_FAILED;return;}
 // Worth keeping: it came out of an MP3, or from a file big enough to be slow (a .THM or a small picture isn't).
 if(cacheable&&!fromCache&&(s->kind==IMG_ID3||len>150*1024))cacheWrite(cn,t,tw,th,tbw);
 sceKernelDcacheWritebackRange(t,tbw*th*4);
 s->t=(Tex){t,tw,th,tbw,pow2(tw),pow2(th),0};s->bytes=tbw*th*4;
 s->state=S_READY;
}
static int thread(SceSize a,void*b){(void)a;(void)b;
 while(1){
  busy=1;
  if(paused){busy=0;sceKernelDelayThread(4000);continue;}
  int best=-1,bp=-1;
  for(int i=0;i<NSLOT;i++){Slot*s=&slots[i];
   if(s->state==S_DROP){free(s->t.px);s->t.px=NULL;s->state=S_NONE;s->path[0]=0;continue;}
   if(s->state!=S_WANT)continue;
   if(frameNo-s->used>3){s->state=S_NONE;s->path[0]=0;continue;}
   if(s->prio>bp){bp=s->prio;best=i;}
  }
  if(best<0){busy=0;sceKernelDelayThread(4000);continue;}
  slots[best].state=S_LOADING;load(&slots[best]);busy=0;
 }
 return 0;
}
void imgStart(void){
 SceUID th=sceKernelCreateThread("img",thread,0x31,0x10000,PSP_THREAD_ATTR_USER,0);
 if(th>=0)sceKernelStartThread(th,0,0);
}
static Slot*find(const char*p,int k,int m){
 for(int i=0;i<NSLOT;i++){Slot*s=&slots[i];
  if(s->state!=S_NONE&&s->state!=S_DROP&&s->kind==k&&s->maxDim==m&&!strcmp(s->path,p))return s;}
 return NULL;
}
const Tex*imgGet(const char*p,int k,int m,int prio){
 if(!p||!p[0])return NULL;
 Slot*s=find(p,k,m);
 if(!s){
  for(int i=0;i<NSLOT&&!s;i++)if(slots[i].state==S_NONE)s=&slots[i];
  if(!s)return NULL;  // all busy: asked again next frame
  strncpy(s->path,p,sizeof s->path-1);s->path[sizeof s->path-1]=0;s->kind=k;s->maxDim=m;s->prio=prio;s->used=frameNo;
  s->state=S_WANT;return NULL;
 }
 s->used=frameNo;
 if(s->state==S_READY)return &s->t;
 if(s->state==S_WANT)s->prio=prio;
 return NULL;
}
int imgMissing(const char*p,int k,int m){Slot*s=find(p,k,m);return s&&s->state==S_FAILED;}
void imgFrame(void){
 unsigned total=0;int ready=0;
 for(int i=0;i<NSLOT;i++)if(slots[i].state==S_READY){total+=slots[i].bytes;ready++;}
 // Failed lookups are remembered for a while, then forgotten (so a fixed file is tried again).
 for(int i=0;i<NSLOT;i++)if(slots[i].state==S_FAILED&&frameNo-slots[i].used>600){slots[i].state=S_NONE;slots[i].path[0]=0;}
 while(total>IMG_BUDGET||ready>NSLOT-8){
  int old=-1;
  for(int i=0;i<NSLOT;i++){Slot*s=&slots[i];
   if(s->state==S_READY&&s->used!=frameNo&&(old<0||s->used<slots[old].used))old=i;}
  if(old<0)break;
  total-=slots[old].bytes;ready--;slots[old].state=S_DROP;
 }
 frameNo++;
}
void imgPause(int on){paused=on;if(on)while(busy)sceKernelDelayThread(2000);}
void imgFlush(void){
 for(int i=0;i<NSLOT;i++){Slot*s=&slots[i];
  if(s->state==S_READY)s->state=S_DROP;else if(s->state==S_WANT||s->state==S_FAILED){s->state=S_NONE;s->path[0]=0;}}
}
