// Start-up animation: the moon draws the orbit, the planet lights up, the name appears. It hides the card scan, which
// runs behind it. Any button skips it (once the scan is done).
#include <pspkernel.h>
#include <pspctrl.h>
#include <math.h>
#include <string.h>
#include "ui.h"
#include "gfx.h"
#include "boot.h"
#include "debug.h"
#include <stdio.h>
#include "build/font.h"

#define CX 240.f
#define CY 112.f
#define RX 78.f
#define RY 24.f
#define TILT -.21f
#define SPEED 1.8f   // times in draw() are for a slower film: this is how much faster it runs
#define TOTAL 1200
#define FADE 150
static volatile int done;static void(*job)(void);
static int thread(SceSize a,void*b){(void)a;(void)b;job();done=1;sceKernelExitDeleteThread(0);return 0;}
static float clamp(float x){return x<0?0:x>1?1:x;}
static float outc(float x){x=1-clamp(x);return 1-x*x*x;}
static unsigned mix(unsigned a,unsigned b,float t){  // opaque colours
 unsigned r=0;for(int s=0;s<24;s+=8){float x=a>>s&255,y=b>>s&255;r|=(unsigned)(x+(y-x)*t+.5f)<<s;}return r|0xFF000000;}
static void orbit(float t,float*x,float*y){
 float a=RX*cosf(t),b=RY*sinf(t);*x=CX+a*cosf(TILT)-b*sinf(TILT);*y=CY+a*sinf(TILT)+b*cosf(TILT);}
static void draw(float ms){
 static const short star[][2]={{34,40},{88,196},{61,118},{122,30},{150,232},{205,18},{318,34},{352,214},{398,66},{431,170},{452,28},{286,240},{20,238},{378,130},{110,84},{462,232}};
 for(unsigned i=0;i<sizeof star/sizeof*star;i++){
  float k=clamp((ms-i*45)/500)*(.55f+.45f*sinf(ms*.004f+i*1.7f));rect(star[i][0],star[i][1],i%3?1:2,i%3?1:2,mix(C_GROUND,C_SEC,k*.8f));}
 // the moon: one and a half quick turns that slow down, then a steady drift
 float p=clamp((ms-150)/1700),turn=4.4f*3.14159265f*outc(p)*.68f+ms*.00035f,m=-2.6f+turn;
 float drawn=turn>6.2832f?6.2832f:turn;
 float R=25*outc((ms-500)/700)+1.2f*sinf(clamp((ms-900)/500)*3.14159265f);
 for(int front=0;front<2;front++){
  for(int i=0;i<200;i++){
   float back=i*6.2832f/200;if(back>drawn)break;      // how far behind the moon this bit of the ring is
   float t=m-back;if((sinf(t)>0)!=front)continue;
   float x,y;orbit(t,&x,&y);float glow=clamp(1-back/1.6f);
   disc(x,y,1.f+.7f*glow,mix(mix(C_GROUND,C_SEC,front?.75f:.42f),C_INK,glow));}
  if(!front&&R>.5f)disc(CX,CY,R,mix(C_GROUND,C_AMBER,clamp((ms-500)/400)));
  if((sinf(m)>0)==front){float x,y;orbit(m,&x,&y);disc(x,y,5.5f*clamp(ms/300),C_INK);}
 }
 // the name, letter by letter
 const char*s=WORDMARK;char pre[32],one[2]={0,0};int W=textW(F_TITLE,s),n=strlen(s);
 for(int i=0;i<n&&i<30;i++){float k=outc((ms-1050-i*70)/450);if(k<=0)continue;
  memcpy(pre,s,i);pre[i]=0;one[0]=s[i];
  text(F_TITLE,240-W/2+textW(F_TITLE,pre),176+(int)((1-k)*12+.5f),30,one,withAlpha(C_INK,k),0,0);}
}
void bootAnim(void(*load)(void)){
 job=load;done=0;
 SceUID th=sceKernelCreateThread("load",thread,0x28,0x20000,PSP_THREAD_ATTR_USER|PSP_THREAD_ATTR_VFPU,0);
 if(th<0||sceKernelStartThread(th,0,0)<0){load();done=1;}
 unsigned t0=sceKernelGetSystemTimeLow(),end=0;
 SceCtrlData pad;sceCtrlPeekBufferPositive(&pad,1);unsigned old=pad.Buttons;int skip=0;
 while(1){
  nowUs=sceKernelGetSystemTimeLow();float ms=(nowUs-t0)/1000.f;
#ifdef SELFTEST
  static int fr;ms=fr++*50/3.f;   // a steady clock, so the pictures below show the same moments every time
  static int sh;char nm[16];int take=sh<12&&ms>=80+sh*110;
#endif
  sceCtrlPeekBufferPositive(&pad,1);if(pad.Buttons&~old&0xFFFF)skip=1;old=pad.Buttons;
  if(!end&&done&&(skip||ms>=TOTAL))end=nowUs|1;
  float f=end?clamp((nowUs-end)/1000.f/FADE):0;
  gfxBegin(C_GROUND);draw(ms*SPEED);
  if(f>0)rect(0,0,SCR_W,SCR_H,withAlpha(C_GROUND,f));
  gfxEnd();
#ifdef SELFTEST
  if(take){snprintf(nm,sizeof nm,"boot%02d",sh++);dbgShot(nm);}
#endif
  if(end&&f>=1)break;
 }
}
