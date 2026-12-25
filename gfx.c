#include <pspgu.h>
#include <pspdisplay.h>
#include <pspkernel.h>
#include <string.h>
#include <math.h>
#include "gfx.h"
#include "lang.h"
#include "build/font.h"

#define BUF_W 512
static unsigned int __attribute__((aligned(64))) gList[2][128*1024];
static int gCur;
static unsigned frameT0;
unsigned gfxBusyUs;
void(*gfxAfterDraw)(void);  // runs after the frame is drawn, before the swap (Sony's keyboard draws here)  // CPU + GPU time of the last frame, before waiting for the vblank
static unsigned int __attribute__((aligned(16))) gClut[256];

typedef struct{unsigned int c;short x,y,z;}CV;
typedef struct{float u,v;unsigned int c;float x,y,z;}TV;
typedef struct{unsigned short u,v;unsigned int c;short x,y,z;}TV16;

void gfxInit(void){
 for(int i=0;i<256;i++)gClut[i]=RGBA(255,255,255,i);
 sceKernelDcacheWritebackAll();
 sceGuInit();
 sceGuStart(GU_DIRECT,gList[0]);
 sceGuDrawBuffer(GU_PSM_8888,(void*)0,BUF_W);
 sceGuDispBuffer(SCR_W,SCR_H,(void*)(BUF_W*SCR_H*4),BUF_W);
 sceGuOffset(2048-SCR_W/2,2048-SCR_H/2);
 sceGuViewport(2048,2048,SCR_W,SCR_H);
 sceGuScissor(0,0,SCR_W,SCR_H);
 sceGuEnable(GU_SCISSOR_TEST);
 sceGuDisable(GU_DEPTH_TEST);
 sceGuEnable(GU_BLEND);
 sceGuBlendFunc(GU_ADD,GU_SRC_ALPHA,GU_ONE_MINUS_SRC_ALPHA,0,0);
 sceGuShadeModel(GU_FLAT);
 sceGuTexWrap(GU_CLAMP,GU_CLAMP);
 sceGuFinish();
 sceGuSync(0,0);
 sceDisplayWaitVblankStart();
 sceGuDisplay(GU_TRUE);
}
void gfxBegin(unsigned clear){
 frameT0=sceKernelGetSystemTimeLow();
 sceGuStart(GU_DIRECT,gList[gCur]);
 sceGuClearColor(clear);
 sceGuClear(GU_COLOR_BUFFER_BIT);
}
void gfxEnd(void){
 sceGuFinish();
 sceGuSync(0,0);
 gfxBusyUs=sceKernelGetSystemTimeLow()-frameT0;
 if(gfxAfterDraw)gfxAfterDraw();
 sceDisplayWaitVblankStart();
 sceGuSwapBuffers();
 gCur^=1;
}
void gfxClip(int x0,int y0,int x1,int y1){sceGuScissor(x0,y0,x1-x0,y1-y0);}  // pspsdk takes x, y, w, h

// ---- flat shapes ----
static CV*cv;static int cn;
static void cvBegin(int max){cv=(CV*)sceGuGetMemory(max*sizeof(CV));cn=0;}
static void cvRect(int x,int y,int w,int h,unsigned c){
 if(w<=0||h<=0||(c>>24)==0)return;
 cv[cn++]=(CV){c,x,y,0};cv[cn++]=(CV){c,x+w,y+h,0};}
static void cvEnd(void){
 if(!cn)return;
 sceGuDisable(GU_TEXTURE_2D);
 sceGuDrawArray(GU_SPRITES,GU_COLOR_8888|GU_VERTEX_16BIT|GU_TRANSFORM_2D,cn,0,cv);
}
// One row from a to b (fractional x): partly covered end pixels get partial alpha.
static void cvSpan(float a,float b,int y,unsigned c){
 if(b<=a)return;
 int ia=(int)floorf(a),ib=(int)floorf(b);
 if(ia==ib){cvRect(ia,y,1,1,withAlpha(c,b-a));return;}
 cvRect(ia,y,1,1,withAlpha(c,ia+1-a));
 cvRect(ia+1,y,ib-ia-1,1,c);
 if(b>ib)cvRect(ib,y,1,1,withAlpha(c,b-ib));
}
// How far a rounded corner cuts into row j of a box h tall (sampled at the row's centre).
static float inset(int j,int h,float r){
 float yc=j+.5f,dy;
 if(yc<r)dy=r-yc;else if(yc>h-r)dy=yc-(h-r);else return 0;
 float d=r*r-dy*dy;return r-(d>0?sqrtf(d):0);
}
void rect(int x,int y,int w,int h,unsigned c){cvBegin(2);cvRect(x,y,w,h,c);cvEnd();}
void rrect(int x,int y,int w,int h,float r,unsigned c){
 if(w<=0||h<=0)return;
 if(r>w/2.f)r=w/2.f;if(r>h/2.f)r=h/2.f;
 int rr=(int)ceilf(r);
 cvBegin((2*rr+1)*6+2);
 for(int j=0;j<rr&&j<h;j++){float i=inset(j,h,r);cvSpan(x+i,x+w-i,y+j,c);}
 cvRect(x,y+rr,w,h-2*rr,c);
 for(int j=h-rr;j<h;j++)if(j>=rr){float i=inset(j,h,r);cvSpan(x+i,x+w-i,y+j,c);}
 cvEnd();
}
void disc(float cx,float cy,float r,unsigned c){
 if(r<=0)return;
 int y0=(int)floorf(cy-r),y1=(int)ceilf(cy+r);
 cvBegin((y1-y0+1)*6);
 for(int y=y0;y<y1;y++){
  // coverage of the row, then its span at the row's middle (clamped into the circle)
  float a=y>cy-r?y:cy-r,b=y+1<cy+r?y+1:cy+r;if(b<=a)continue;
  float d=(a+b)/2-cy,h=sqrtf(r*r-d*d);cvSpan(cx-h,cx+h,y,b-a<1?withAlpha(c,b-a):c);}
 cvEnd();
}
void ring(int x,int y,int w,int h,float r,int t,unsigned c){
 int X=x-t,Y=y-t,W=w+2*t,H=h+2*t;float R=r+t;int RR=(int)ceilf(R);
 cvBegin((2*RR+2)*12+4);
 for(int j=0;j<H;j++){
  if(j==RR&&H-RR>RR){cvRect(X,Y+j,t,H-2*RR,c);cvRect(x+w,Y+j,t,H-2*RR,c);j=H-RR-1;continue;}
  float io=inset(j,H,R);
  if(j>=t&&j<t+h){float ii=inset(j-t,h,r);cvSpan(X+io,x+ii,Y+j,c);cvSpan(x+w-ii,X+W-io,Y+j,c);}
  else cvSpan(X+io,X+W-io,Y+j,c);
 }
 cvEnd();
}

// ---- text and icons (8-bit alpha atlas through a white CLUT) ----
// The other alphabets' pages, as they come from tools/font_bake.py.
__asm__(".section .rodata\n.balign 64\n.globl fontPages\nfontPages:\n.incbin \"build/fontpages.bin\"\n.balign 4\n.text\n");
extern const unsigned char fontPages[];
static void useAtlas(int page){
 sceGuEnable(GU_TEXTURE_2D);
 sceGuClutMode(GU_PSM_8888,0,0xff,0);
 sceGuClutLoad(256/8,gClut);
 sceGuTexMode(GU_PSM_T8,0,0,0);
 if(!page)sceGuTexImage(0,FONT_W,FONT_H,FONT_W,fontAtlas);
 else sceGuTexImage(0,512,page==FONT_PAGES?FONT_LAST_H:512,512,fontPages+(page-1)*512*512);
 sceGuTexFunc(GU_TFX_MODULATE,GU_TCC_RGBA);
 sceGuTexFilter(GU_NEAREST,GU_NEAREST);
}
static int find16(const unsigned short*t,int n,int cp){
 int a=0,b=n-1;while(a<=b){int m=(a+b)/2;if(t[m]==cp)return m;if(t[m]<cp)a=m+1;else b=m-1;}return -1;}
static int extFind(int cp){return find16(extCp,EXT_N,cp);}
static int nextChar(const char**s){
 const unsigned char*p=(const unsigned char*)*s;int c=*p++;
 if(c>=0x80){
  int cp=0,n=c>=0xF0?3:c>=0xE0?2:1;cp=c&(0x3F>>n);
  for(int i=0;i<n&&(*p&0xC0)==0x80;i++)cp=(cp<<6)|(*p++&0x3F);
  *s=(const char*)p;
  if(cp>=0x2E80||extFind(cp)>=0)return cp;
  if(cp==0xAE||cp==0x2122||cp==0xA9)return 0;  // (R), (TM), (C): dropped
  if(cp==0xB7)return 7;
  if(cp>=0xC0&&cp<=0xFF){static const char m[]="AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";return m[cp-0xC0];}
  if(cp==0x2019||cp==0x2018)return '\'';
  if(cp==0x2013||cp==0x2014)return '-';
  if(cp==0x2026)return '.';
  return '?';
 }
 *s=(const char*)p;
 if(c<32&&c!=7)return '?';
 return c;
}
// The glyph for a character; *dy moves Chinese and Japanese ones to the middle of the capitals.
static const Glyph*glyphOf(int set,int c,int*dy){
 *dy=0;
 if(c<128)return &fontGlyph[set][c];
 if(c<0x2E80)return &extGlyph[set][extFind(c)];
 for(int i=0;i<2;i++){
  const CjkSet*k=&cjk[(lang==L_JA)^i][fontCls[set]];int j=find16(k->cp,k->n,c);
  if(j>=0){*dy=(fontCapTop[set]+fontCapBot[set])/2;return &k->g[j];}
 }
 return &fontGlyph[set]['?'];
}
static int adv(int set,int c){int d;return c?glyphOf(set,c,&d)->adv4:0;}
static int w4(int set,const char*s){int w=0;while(*s)w+=adv(set,nextChar(&s));return w;}
int textW(int set,const char*s){return (w4(set,s)+2)/4;}
int text(int set,int x,int y,int lineH,const char*s,unsigned col,int align,int maxw){
 char tmp[260];
 if(maxw>0&&textW(set,s)>maxw){
  int dots=w4(set,"..."),n=0,w=0;const char*p=s;
  while(*p&&n<250){const char*q=p;int c=nextChar(&p);int a=adv(set,c);
   if((w+a+dots+2)/4>maxw)break;memcpy(tmp+n,q,p-q);n+=p-q;w+=a;}
  while(n>0&&tmp[n-1]==' ')n--;
  strcpy(tmp+n,"...");s=tmp;
 }
 int w=textW(set,s);
 if(align==1)x-=w/2;else if(align==2)x-=w;
 int top=y+(lineH-(fontAscent[set]+fontDescent[set])+1)/2;
 int n=strlen(s);
 for(unsigned page=0,pages=1;page<=FONT_PAGES;page++){   // one batch per page of glyphs the text uses
 if(!(pages>>page&1))continue;
 TV16*v=(TV16*)sceGuGetMemory(n*2*sizeof(TV16));int k=0;
 const char*p=s;int cx=x*4;
 while(*p){int c=nextChar(&p),dy;if(!c)continue;const Glyph*g=glyphOf(set,c,&dy);pages|=1u<<g->page;
  if(g->w&&g->page==page){short gx=(cx+2)/4+g->ox,gy=top+g->oy+dy;
   v[k++]=(TV16){g->x,g->y,col,gx,gy,0};
   v[k++]=(TV16){g->x+g->w,g->y+g->h,col,gx+g->w,gy+g->h,0};}
  cx+=g->adv4;}
 if(k){useAtlas(page);sceGuDrawArray(GU_SPRITES,GU_TEXTURE_16BIT|GU_COLOR_8888|GU_VERTEX_16BIT|GU_TRANSFORM_2D,k,0,v);}
 }
 return w;
}
int iconW(int id){return icons[id].w;}
int iconH(int id){return icons[id].h;}
void icon(int id,int x,int y,unsigned col){
 const Icon*ic=&icons[id];
 TV16*v=(TV16*)sceGuGetMemory(2*sizeof(TV16));
 v[0]=(TV16){ic->x,ic->y,col,x,y,0};v[1]=(TV16){ic->x+ic->w,ic->y+ic->h,col,x+ic->w,y+ic->h,0};
 useAtlas(0);sceGuDrawArray(GU_SPRITES,GU_TEXTURE_16BIT|GU_COLOR_8888|GU_VERTEX_16BIT|GU_TRANSFORM_2D,2,0,v);
}

// ---- images ----
static TV*tv;static int tn;
static void tq(float x0,float y0,float x1,float y1,float u0,float v0,float u1,float v1,unsigned c){
 if(x1<=x0||(c>>24)==0)return;
 tv[tn++]=(TV){u0,v0,c,x0,y0,0};tv[tn++]=(TV){u1,v1,c,x1,y1,0};}
void image(const Tex*t,float su,float sv,float sw,float sh,int dx,int dy,int dw,int dh,float r,int bottomSquare,unsigned col,int linear){
 if(!t||!t->px||dw<=0||dh<=0)return;
 if(r>dw/2.f)r=dw/2.f;if(r>dh/2.f)r=dh/2.f;
 int rr=(int)ceilf(r);
 float ku=sw/dw,kv=sh/dh;
 tv=(TV*)sceGuGetMemory(((2*rr+1)*6+(dw/64+2)*2)*sizeof(TV));tn=0;
 #define U(x) (su+((x)-dx)*ku)
 #define V(y) (sv+((y)-dy)*kv)
 for(int j=0;j<dh;j++){
  int corner=j<rr||(!bottomSquare&&j>=dh-rr);
  if(!corner){
   // the straight middle block, in 64-pixel-wide slices (the GU texture cache likes narrow sprites)
   int j1=bottomSquare?dh:dh-rr;
   for(int x=dx;x<dx+dw;x+=64){int x1=x+64>dx+dw?dx+dw:x+64;
    tq(x,dy+j,x1,dy+j1,U(x),V(dy+j),U(x1),V(dy+j1),col);}
   j=j1-1;continue;
  }
  float i=bottomSquare&&j>=rr?0:inset(j,dh,r);
  float a=dx+i,b=dx+dw-i;int ia=(int)floorf(a),ib=(int)floorf(b);int y=dy+j;
  if(ia==ib){tq(ia,y,ia+1,y+1,U(ia),V(y),U(ia+1),V(y+1),withAlpha(col,b-a));continue;}
  tq(ia,y,ia+1,y+1,U(ia),V(y),U(ia+1),V(y+1),withAlpha(col,ia+1-a));
  tq(ia+1,y,ib,y+1,U(ia+1),V(y),U(ib),V(y+1),col);
  if(b>ib)tq(ib,y,ib+1,y+1,U(ib),V(y),U(ib+1),V(y+1),withAlpha(col,b-ib));
 }
 #undef U
 #undef V
 if(!tn)return;
 sceGuEnable(GU_TEXTURE_2D);
 sceGuTexMode(GU_PSM_8888,0,0,t->swz);
 sceGuTexImage(0,t->pw,t->ph,t->tbw,t->px);
 sceGuTexFunc(GU_TFX_MODULATE,GU_TCC_RGBA);
 sceGuTexFilter(linear?GU_LINEAR:GU_NEAREST,linear?GU_LINEAR:GU_NEAREST);
 sceGuTexFlush();
 sceGuDrawArray(GU_SPRITES,GU_TEXTURE_32BITF|GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D,tn,0,tv);
}
void imageCover(const Tex*t,int dx,int dy,int dw,int dh,float r,int bottomSquare,unsigned col){
 if(!t||!t->px)return;
 float sw=t->w,sh=t->h;
 if(sw*dh>sh*dw)sw=sh*dw/dh;else sh=sw*dh/dw;
 int same=(int)(sw+.5f)==dw&&(int)(sh+.5f)==dh;
 image(t,(t->w-sw)/2,(t->h-sh)/2,sw,sh,dx,dy,dw,dh,r,bottomSquare,col,!same);
}
