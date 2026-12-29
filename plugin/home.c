// OrbitHome: the PS button inside a game. In place of Sony's "quit the game?" question it pauses the game and shows
// a panel drawn like OrbitOS: clock, battery, Back to game / Quit to OrbitOS, volume.
// A kernel plugin for ARK-4 (SEPLUGINS/PLUGINS.TXT, runlevel "umd"). If anything it needs is missing it steps aside
// and Sony's own screen stays.
// How the picture works: the panel is made in a buffer of its own while the game's picture is still on show, and then
// the screen is pointed at it; at the end the screen is pointed back. The game's picture is only read, never written.
#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <psppower.h>
#include <psprtc.h>
#include <string.h>
#include "font.h"
#include "psave.h"
#include "accent.h"

#ifdef SELFTEST
PSP_MODULE_INFO("OrbitHome",0,1,0);
#else
PSP_MODULE_INFO("OrbitHome",0x1000,1,0);
int sceImposeSetHomePopup(int v);
int sceImposeGetParam(int p);
int sceImposeSetParam(int p,int v);
int sctrlKernelExitVSH(void*p);
unsigned sctrlHENFindFunction(const char*mod,const char*lib,unsigned nid);
#endif

#define HOME 0x10000
#define VOL_MAX 30
#define BUF_BYTES (512*272*2)
#define PANEL_Y 70

static volatile int stopNow;static SceUID thid;

// ---- drawing: 565, straight into the buffer on show ----
typedef unsigned short u16_;
static volatile u16_*fb;
static int clip0,clip1=272;              // only rows clip0..clip1-1 are drawn (see draw)
#define RGB(r,g,b) ((r)|((g)<<8)|((b)<<16))
#define C_SURF RGB(26,28,33)
#define C_SURF2 RGB(42,45,52)
#define C_INK RGB(245,245,247)
#define C_SEC RGB(166,170,179)
#define C_TER RGB(127,132,142)
#define C_AMBER accent
#define C_DARK RGB(13,14,17)
#define C_PS_X RGB(138,184,255)
#define C_PS_O RGB(255,138,138)
#define X(r,g,b,R,G,B) RGB(r,g,b),
static const unsigned accCol[ACC_N]={ACCENTS(X)};
#undef X
static unsigned accent=RGB(255,180,84);  // as OrbitOS's settings say
static void px(int x,int y,unsigned c,int a){
 if((unsigned)x>=480||y<clip0||y>=clip1||a<=0)return;
 volatile u16_*p=fb+y*512+x;
 int r=c&255,g=c>>8&255,b=c>>16&255;
 if(a<255){unsigned o=*p;int R=(o&31)*255/31,G=(o>>5&63)*255/63,B=(o>>11&31)*255/31;r=R+(r-R)*a/255;g=G+(g-G)*a/255;b=B+(b-B)*a/255;}
 *p=(u16_)(r>>3|(g>>2)<<5|(b>>3)<<11);
}
// How much of pixel (dx,dy) from a corner's circle centre is inside radius r (4x4 samples).
static int cover(int dx,int dy,int r){
 int n=0;
 for(int j=0;j<4;j++)for(int i=0;i<4;i++){int X=8*dx+2*i+1,Y=8*dy+2*j+1;if(X*X+Y*Y<=64*r*r)n++;}
 return n*255/16;
}
static void rrect(int x,int y,int w,int h,int r,unsigned c){
 int a=y<clip0?clip0-y:0,b=y+h>clip1?clip1-y:h;
 for(int j=a;j<b;j++)for(int i=0;i<w;i++){
  int dx=i<r?r-1-i:i>=w-r?i-(w-r):-1,dy=j<r?r-1-j:j>=h-r?j-(h-r):-1;
  px(x+i,y+j,c,dx>=0&&dy>=0?cover(dx,dy,r):255);
 }
}
enum{S_BATT,S_CHARGING,S_BACK,S_QUIT,S_MUTE,S_CHOOSE,S_SAVE,S_OC};
static int lang;                        // as OrbitOS's settings say; str[lang][...] are the texts
static int next(const char**s){         // one UTF-8 character
 const unsigned char*p=(const unsigned char*)*s;int c=*p++;
 if(c>=0x80){int n=c>=0xF0?3:c>=0xE0?2:1;c&=0x3F>>n;while(n--&&(*p&0xC0)==0x80)c=c<<6|(*p++&0x3F);}
 *s=(const char*)p;return c;
}
static const Glyph*glyph(int f,int ch){
 int k=f*3+(ch<0x2E80?0:lang==8?2:1);
 for(int i=0;i<fontCount[k];i++)if(fontChars[k][i]==ch)return &fontGlyphs[k][i];
 return NULL;
}
static int textW(int f,const char*s){int w=0;while(*s){const Glyph*g=glyph(f,next(&s));w+=g?g->adv4:16;}return (w+2)/4;}
static void blit(const Glyph*g,int x,int y,unsigned c){
 if(y>=clip1||y+g->h<=clip0)return;
 const unsigned char*d=fontData+g->off;
 for(int j=0;j<g->h;j++)for(int i=0;i<g->w;i++)px(x+i,y+j,c,*d++);
}
// align: 0 left, 1 centre, 2 right. y: top of the capitals.
static int text(int f,int x,int y,const char*s,unsigned c,int align){
 int w=textW(f,s);if(align==1)x-=w/2;else if(align==2)x-=w;
 int q=x*4;while(*s){const Glyph*g=glyph(f,next(&s));if(!g){q+=16;continue;}blit(g,(q+2)/4+g->ox,y+g->oy,c);q+=g->adv4;}
 return w;
}
static void icon(int i,int x,int y,unsigned c){blit(&fontIcons[i],x,y,c);}

// ---- what is shown ----
static int focus,row,vol,mute;
static char*num(char*o,int v,int pad){char t[8];int n=0;do{t[n++]='0'+v%10;v/=10;}while(v&&n<7);while(n<pad)t[n++]='0';while(n)*o++=t[--n];*o=0;return o;}
static int volume(void){
#ifdef SELFTEST
 return vol?vol:18;
#else
 int v=sceImposeGetParam(1);return v<0?0:v>VOL_MAX?VOL_MAX:v;
#endif
}
static void volumeSet(int v){
 if(v<0||v>VOL_MAX)return;
#ifndef SELFTEST
 sceImposeSetParam(1,v);
#endif
 vol=v;
}
// ---- power saving (rules in psave.h; OrbitOS's settings say how) ----
static PSave ps;static int psOn,psNote;
#ifdef SELFTEST
static int tB=90;static int bright(void){return tB;}static void brightSet(int v){tB=v;}
#else
static void*sys(const char*mod,const char*lib,unsigned nid,unsigned nid2){
 unsigned a=sctrlHENFindFunction(mod,lib,nid);if((a>>24)!=0x88&&nid2)a=sctrlHENFindFunction(mod,lib,nid2);
 return (a>>24)==0x88&&!(a&3)?(void*)a:NULL;
}
// Back to the home screen. ARK-5 keeps this in a library of its own, ARK-4 with the rest: looked up, so that one plugin
// loads on both.
static void leave(void){
 int(*f)(void)=sys("SystemControl","ArkCtrl",0x8476E2F1,0);if(!f)f=sys("SystemControl","SystemCtrlForKernel",0x8476E2F1,0);
 if(f)f();else sctrlKernelExitVSH(NULL);
}
static int bright(void){
 static int(*f)(int*,int*);static int looked;if(!looked){looked=1;f=sys("sceDisplay_Service","sceDisplay_driver",0x31C4BAA8,0x0043973F);}
 int v=-1,x=0;if(f)f(&v,&x);return v;
}
static void brightSet(int v){
 static void(*f)(int,int);static int looked;if(!looked){looked=1;f=sys("sceDisplay_Service","sceDisplay_driver",0x9E3C6DC6,0x60112E07);}
 if(f)f(v,0);
}
#endif
// The game's processor speed: 222 while power saving asks for it, else 333 with overclock, else what the game had.
// Looked at again now and then, because games set it themselves.
static int oc;                          // overclock, as wanted now; at the start: what ARK's settings say
static void clockTick(void){
#ifndef SELFTEST
 static int(*setClock)(int,int,int);static int looked,fixed,cur,base,seen;
 int c=scePowerGetCpuClockFrequencyInt();
 if(!looked){looked=1;
  // ARK's "overclock" empties the public functions: as in kern.c, use what they all lead to
  static const unsigned nid[2]={0x545A7F3C,0xA4E93389};unsigned to[2]={0,0};
  for(int k=0;k<2;k++){unsigned*a=sys("scePower_Service","scePower",nid[k],0);
   for(int i=2;a&&i<7&&!to[k];i++)if(a[i]>>26==3)to[k]=0x80000000|(a[i]&0x3FFFFFF)<<2;}
  setClock=to[0]&&to[0]==to[1]&&to[0]>>24==0x88?(void*)to[0]:sys("scePower_Service","scePower",0x737486F2,0);
  if(oc){fixed=1;cur=333;base=222;}    // ARK has set 333 and the game can't change it: 222 is what it would have
 }
 if(!setClock)return;
 int want=psOn&&ps.gameCpu?222:oc?333:0;
 if(want!=cur){
  if(!cur)base=c;
  if(want==222&&base<222)want=base;    // power saving never makes a game faster
  int m=want?want:base;if(setClock(m,m,m/2)<0)return;
  cur=psOn&&ps.gameCpu?222:oc?333:0;seen=scePowerGetCpuClockFrequencyInt();
 }else if(cur&&!fixed&&c!=seen&&(cur==222?c>223:c<332)){base=c;if(setClock(cur,cur,cur/2)>=0)seen=scePowerGetCpuClockFrequencyInt();}
#endif
}
static int onPower(void){return scePowerIsBatteryCharging()>0||scePowerIsPowerOnline()>0;}
static void savingTick(void){
 int m=ps.muted,on=psaveEval(&ps,psOn,scePowerGetBatteryLifePercent(),onPower());
 if(on!=psOn){psOn=on;psNote=1;}
 if(psaveBright(&ps,on,bright,brightSet))psNote=1;
 if(m!=ps.muted)psNote=1;
 clockTick();
}
static void savingToggle(void){
 int b=scePowerGetBatteryLifePercent();psaveToggle(&ps,psOn,b);
 psOn=psaveEval(&ps,0,b,onPower());psaveBright(&ps,psOn,bright,brightSet);psNote=1;
}
static void scene(int first){
 static ScePspDateTime t;static int pct,chg;char s[80],*e;
 if(first)rrect(0,PANEL_Y,480,272-PANEL_Y+16,16,C_SURF);
 else rrect(16,PANEL_Y+12,448,272-PANEL_Y-12,0,C_SURF);  // inside the rounded corners, which stay as drawn
 if(clip0<=PANEL_Y+12){memset(&t,0,sizeof t);sceRtcGetCurrentClockLocalTime(&t);pct=scePowerGetBatteryLifePercent();chg=scePowerIsBatteryCharging()>0;}  // once per picture
 e=num(s,t.hour,2);*e++=':';num(e,t.minute,2);
 text(0,20,PANEL_Y+14,s,C_INK,0);
 if(pct>=0){strcpy(s,str[lang][S_BATT]);strcat(s," ");e=num(s+strlen(s),pct,1);strcpy(e,chg?"%, ":"%");if(chg)strcat(s,str[lang][S_CHARGING]);text(1,460,PANEL_Y+18,s,chg?C_AMBER:C_SEC,2);}
 const char*lab[2]={str[lang][S_BACK],str[lang][S_QUIT]};
 for(int i=0;i<2;i++){
  int x=20+i*224,y=PANEL_Y+42,f=row==0&&focus==i;unsigned c=f?C_DARK:C_INK;
  rrect(x,y,216,42,12,f?C_INK:C_SURF2);
  int w=22+10+textW(1,lab[i]),x0=x+(216-w)/2;
  icon(i?ICN_EXIT:ICN_PAD,x0,y+10,c);text(1,x0+32,y+16,lab[i],c,0);
 }
 int vy=PANEL_Y+91,f=row==1,off=mute||!vol;unsigned c=f?C_DARK:off?C_TER:C_INK;
 if(f)rrect(20,vy,440,24,9,C_INK);
 icon(ICN_VOL,32,vy+6,c);
 rrect(56,vy+9,360,6,3,f?RGB(200,201,205):C_SURF2);
 if(vol>0)rrect(56,vy+9,360*vol/VOL_MAX,6,3,f?C_DARK:off?C_TER:C_AMBER);
 if(mute)strcpy(s,str[lang][S_MUTE]);else num(s,vol,1);
 text(1,448,vy+7,s,f?C_DARK:C_INK,2);
 int sy=PANEL_Y+119;f=row==2;c=f?C_DARK:C_INK;
 if(f)rrect(20,sy,440,24,9,C_INK);
 icon(ICN_SAVE,32,sy+6,!f&&psOn?C_AMBER:c);text(1,56,sy+7,str[lang][S_SAVE],c,0);
 rrect(420,sy+4,28,16,8,psOn?C_AMBER:f?RGB(200,201,205):C_SURF2);rrect(psOn?434:422,sy+6,12,12,6,psOn?C_DARK:f?RGB(90,94,102):C_SEC);
 sy+=28;f=row==3;c=f?C_DARK:C_INK;
 if(f)rrect(20,sy,440,24,9,C_INK);
 icon(ICN_FAST,32,sy+6,!f&&oc?C_AMBER:c);text(1,56,sy+7,str[lang][S_OC],c,0);
 rrect(420,sy+4,28,16,8,oc?C_AMBER:f?RGB(200,201,205):C_SURF2);rrect(oc?434:422,sy+6,12,12,6,oc?C_DARK:f?RGB(90,94,102):C_SEC);
 int hy=PANEL_Y+182;
 icon(ICN_X,20,hy-1,C_PS_X);int hx=38+text(2,38,hy+1,str[lang][S_CHOOSE],C_SEC,0)+14;
 icon(ICN_O,hx,hy-1,C_PS_O);text(2,hx+18,hy+1,str[lang][S_BACK],C_SEC,0);
}

// The panel is drawn on the picture being shown, so wiping and redrawing it there flickers. After the first time it is
// made a few rows at a time in a small buffer of our own, and only the finished rows go to the screen.
#define BAND 8
static void draw(int first){
 static u16_ band[512*BAND];volatile u16_*scr=fb;
 if(first){scene(1);return;}
 for(int y=PANEL_Y+12;y<272;y+=BAND){
  clip0=y;clip1=y+BAND>272?272:y+BAND;fb=band-y*512;
  scene(0);
  for(int j=clip0;j<clip1;j++)for(int x=16;x<464;x++)scr[j*512+x]=band[(j-y)*512+x];
 }
 clip0=0;clip1=272;fb=scr;
}

#ifdef DIAG
// A trial build that films itself on the PSP: DIAG ms after the start it presses HOME and some keys, and keeps what the
// screen really shows at every step (read as the display reads it). Written to ORBIT_DEBUG once the game is running again.
static struct{SceUID id;char n[16];}snaps[14];static int nSnap;static char dl[3000];static int dn;
static void dlog(const char*k,unsigned v){if(dn>2900)return;strcpy(dl+dn,k);dn+=strlen(k);dl[dn++]=' ';for(int i=28;i>=0;i-=4)dl[dn++]="0123456789ABCDEF"[v>>i&15];dl[dn++]='\n';}
static void snap(const char*n){
 void*b=NULL;int w=0,f=0;if(nSnap>=14||sceDisplayGetFrameBuf(&b,&w,&f,0)<0||!b)return;
 static const int parts[]={2,8,9};SceUID id=-1;for(int i=0;i<3&&id<0;i++)id=sceKernelAllocPartitionMemory(parts[i],"OHdiag",PSP_SMEM_High,480*272*2,NULL);
 dlog(n,id);if(id<0)return;
 volatile unsigned*q=(volatile unsigned*)(((unsigned)b&0x1FFFFFFF)|0x40000000);volatile u16_*h=(volatile u16_*)q;u16_*o=sceKernelGetBlockHeadAddr(id);
 for(int y=0;y<272;y++)for(int x=0;x<480;x++){int i=y*w+x;unsigned c;
  if(f==PSP_DISPLAY_PIXEL_FORMAT_8888){c=q[i];c=(c>>3&31)|(c>>10&63)<<5|(c>>19&31)<<11;}
  else{c=h[i];if(f==PSP_DISPLAY_PIXEL_FORMAT_5551)c=(c&31)|(c>>5&31)<<6|(c>>10&31)<<11;else if(f==PSP_DISPLAY_PIXEL_FORMAT_4444)c=(c&15)<<1|(c>>4&15)<<7|(c>>8&15)<<12;}
  *o++=c;}
 strcpy(snaps[nSnap].n,n);snaps[nSnap++].id=id;
}
static void snapSave(void){
 char p[64];SceUID fd;
 for(int i=0;i<nSnap;i++){if(snaps[i].id<0)continue;
  strcpy(p,"ms0:/ORBIT_DEBUG/");strcat(p,snaps[i].n);strcat(p,".RAW");fd=sceIoOpen(p,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);
  if(fd>=0){sceIoWrite(fd,sceKernelGetBlockHeadAddr(snaps[i].id),480*272*2);sceIoClose(fd);}
  sceKernelFreePartitionMemory(snaps[i].id);snaps[i].id=-1;}
 fd=sceIoOpen("ms0:/ORBIT_DEBUG/PLUGIN.TXT",PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);if(fd>=0){sceIoWrite(fd,dl,dn);sceIoClose(fd);}
}
static unsigned film(void){
 static const struct{int t;unsigned b;}k[]={{0,HOME},{1500,PSP_CTRL_RIGHT},{2300,PSP_CTRL_DOWN},{3100,PSP_CTRL_DOWN},{3900,PSP_CTRL_DOWN},{4700,PSP_CTRL_UP},{5500,PSP_CTRL_CIRCLE},{9000,HOME},{10000,PSP_CTRL_RIGHT},{10800,PSP_CTRL_CROSS}};
 static unsigned t0;unsigned now=sceKernelGetSystemTimeLow();if(!t0)t0=now|1;int m=(int)((now-t0)/1000)-DIAG;
 for(unsigned i=0;i<sizeof k/sizeof*k;i++)if(m>=k[i].t&&m<k[i].t+150)return k[i].b;
 return 0;
}
#define SNAP(n) snap(n)
#define DLOG(k,v) dlog(k,(unsigned)(v))
#else
#define SNAP(n)
#define DLOG(k,v)
#define snapSave()
#endif
// ---- the buffer on show ----
static void*gameBuf;static int gameW,gameFmt;static volatile unsigned*bufStart;
static SceUID bufId=-1;
static int takeScreen(void){
 void*b=NULL;int w=0,f=0;
 if(sceDisplayGetFrameBuf(&b,&w,&f,0)<0||!b||w<480||w>1024)return -1;
 // 8: extra memory that games don't use (every PSP but the first model). 2: the game's own, if it left any. Never 1, the
 // system's: the PSP hangs (GTA Liberty City Stories, which fills 2 while playing). With neither, Sony's screen comes.
 static const int parts[]={8,2};
 for(unsigned i=0;i<2&&bufId<0;i++){
#ifdef SELFTEST
  if(parts[i]!=2)continue;
#endif
  bufId=sceKernelAllocPartitionMemory(parts[i],"OrbitHome",PSP_SMEM_High,BUF_BYTES,NULL);}
 if(bufId<0)return -2;
 gameBuf=b;gameW=w;gameFmt=f;
 // Both past the cache: the game's drawing done a moment ago may still sit there if its buffer is in main memory, and
 // ours must be in memory for the screen to find it.
 bufStart=(volatile unsigned*)(((unsigned)sceKernelGetBlockHeadAddr(bufId)&0x1FFFFFFF)|0x40000000);
 fb=(volatile u16_*)bufStart;
 sceKernelDcacheWritebackInvalidateAll();
 DLOG("buffer",b);DLOG("width",w);DLOG("format",f);DLOG("ours",bufStart);SNAP("a_gioco");DLOG("t convert",sceKernelGetSystemTimeLow());
 const volatile unsigned*src=(const volatile unsigned*)(((unsigned)b&0x1FFFFFFF)|0x40000000);
 // The game's picture, darkened, as our background.
 for(int y=0;y<272;y++){
  for(int x=0;x<480;x++){
   int r,g,bl,i=y*w+x;
   if(f==PSP_DISPLAY_PIXEL_FORMAT_8888){unsigned c=src[i];r=c&255;g=c>>8&255;bl=c>>16&255;}
   else{unsigned c=((const volatile u16_*)src)[i];
    if(f==PSP_DISPLAY_PIXEL_FORMAT_565){r=(c&31)<<3;g=(c>>5&63)<<2;bl=(c>>11&31)<<3;}
    else if(f==PSP_DISPLAY_PIXEL_FORMAT_5551){r=(c&31)<<3;g=(c>>5&31)<<3;bl=(c>>10&31)<<3;}
    else{r=(c&15)<<4;g=(c>>4&15)<<4;bl=(c>>8&15)<<4;}}
   r=(r*90+9*165)>>8;g=(g*90+11*165)>>8;bl=(bl*90+15*165)>>8;
   fb[y*512+x]=(u16_)(r>>3|(g>>2)<<5|(bl>>3)<<11);
  }
  if(y==136)SNAP("b_meta");
 }
 DLOG("t end",sceKernelGetSystemTimeLow());SNAP("c_convertito");
 return 0;
}
static void showOurs(void){sceDisplaySetFrameBuf((void*)bufStart,512,PSP_DISPLAY_PIXEL_FORMAT_565,PSP_DISPLAY_SETBUF_NEXTFRAME);}
static void giveScreen(void){
 SNAP("x_chiude");
 sceDisplaySetFrameBuf(gameBuf,gameW,gameFmt,PSP_DISPLAY_SETBUF_NEXTFRAME);
 sceKernelDelayThread(34000);          // two frames: our buffer is really off the screen before its memory goes back
 if(bufId>=0){sceKernelFreePartitionMemory(bufId);bufId=-1;}
}

// ---- pausing the game: its own (user mode) threads only ----
static SceUID held[96];static int nHeld;
static void hold(void){
 static SceUID ids[128];int n=0;nHeld=0;
 if(sceKernelGetThreadmanIdList(SCE_KERNEL_TMID_Thread,ids,128,&n)<0)return;
 if(n>128)n=128;
 for(int i=0;i<n&&nHeld<96;i++){
  if(ids[i]==thid)continue;
  SceKernelThreadInfo t;memset(&t,0,sizeof t);t.size=sizeof t;
  if(sceKernelReferThreadStatus(ids[i],&t)<0||!(t.attr&PSP_THREAD_ATTR_USER))continue;
  if(sceKernelSuspendThread(ids[i])>=0)held[nHeld++]=ids[i];
 }
}
static void release(void){while(nHeld>0)sceKernelResumeThread(held[--nHeld]);}

// ---- buttons ----
static unsigned pad(void){
 SceCtrlData d;memset(&d,0,sizeof d);sceCtrlPeekBufferPositive(&d,1);unsigned b=d.Buttons;
#ifdef SELFTEST
 // A little film for the emulator: HOME, right, down, down, cross (power saving), HOME (back to the game).
 static unsigned t0;unsigned now=sceKernelGetSystemTimeLow();if(!t0)t0=now|1;unsigned m=(now-t0)/1000;b=0;
 #define AT(a,k) if(m>(a)&&m<(a)+150)b=k;
 AT(SELFTEST,HOME)AT(SELFTEST+500,PSP_CTRL_RIGHT)AT(SELFTEST+1000,PSP_CTRL_DOWN)AT(SELFTEST+1500,PSP_CTRL_DOWN)AT(SELFTEST+3000,PSP_CTRL_CROSS)AT(SELFTEST+3500,PSP_CTRL_DOWN)AT(SELFTEST+4000,PSP_CTRL_CROSS)AT(SELFTEST+6000,HOME)
#endif
#ifdef DIAG
 b|=film();
#endif
 return b;
}
static void popup(int sony){
#ifndef SELFTEST
 sceImposeSetHomePopup(sony);
#else
 (void)sony;
#endif
}

// What changed here, for OrbitOS to read when it comes back (and for the next game). Never while the game is held:
// one of its threads could be in the middle of using the card.
static void noteWrite(void){
 if(!psNote)return;
 psNote=0;
#ifndef SELFTEST
 char b[64],*e;strcpy(b,ps.manual?"psave=1\npsmute=":"psave=0\npsmute=");e=b+strlen(b);*e++=ps.muted?'1':'0';strcpy(e,"\npsold=");e+=7;
 if(ps.old<0){*e++='-';*e++='0'-ps.old;}else e=num(e,ps.old,1);
 strcpy(e,oc?"\noc=1\n":"\noc=0\n");e+=6;
 SceUID fd=sceIoOpen("ms0:/PSP/GAME/OrbitOS/POWER.TXT",PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);
 if(fd>=0){sceIoWrite(fd,b,e-b);sceIoClose(fd);}
#endif
}
static void panel(void){
 hold();
 sceKernelDelayThread(34000);          // two frames: let the graphics chip finish what it was given
 int r=takeScreen();
 if(r<0){release();popup(1);stopNow=1;return;}   // no room or no picture: Sony's screen from the next press on
 focus=0;row=0;vol=volume();mute=0;
 draw(1);DLOG("t drawn",sceKernelGetSystemTimeLow());showOurs();DLOG("held",nHeld);
#ifdef DIAG
 sceKernelDelayThread(60000);SNAP("d_aperto");int key=0;
#endif
 unsigned old=pad()|HOME;int quit=0,open=1,tick=0,batt=0;
 while(open&&!stopNow){
  sceKernelDelayThread(16000);
  unsigned b=pad(),hit=b&~old;old=b;int dirty=0;
  void*cur=NULL;int cw=0,cf=0;sceDisplayGetFrameBuf(&cur,&cw,&cf,0);
  if(cur&&((unsigned)cur&0x1FFFFFFF)!=((unsigned)bufStart&0x1FFFFFFF)){gameBuf=cur;gameW=cw;gameFmt=cf;showOurs();DLOG("swapped",cur);}  // an interrupt of the game's swapped it
  if(hit&(PSP_CTRL_UP|PSP_CTRL_DOWN)){row+=hit&PSP_CTRL_DOWN?1:-1;row=row<0?0:row>3?3:row;dirty=1;}
  if(row==0&&hit&(PSP_CTRL_LEFT|PSP_CTRL_RIGHT)){focus=hit&PSP_CTRL_RIGHT?1:0;dirty=1;}
  if(row==1&&b&(PSP_CTRL_LEFT|PSP_CTRL_RIGHT)){
   static int rep;if(hit&(PSP_CTRL_LEFT|PSP_CTRL_RIGHT))rep=0;
   if(rep==0||(rep>18&&rep%4==0)){volumeSet(vol+(b&PSP_CTRL_RIGHT?1:-1));dirty=1;}
   rep++;
  }
  if(row==2&&(hit&PSP_CTRL_CROSS||(hit&(PSP_CTRL_LEFT|PSP_CTRL_RIGHT)&&!!(hit&PSP_CTRL_RIGHT)!=psOn))){savingToggle();dirty=1;}
  if(row==3&&(hit&PSP_CTRL_CROSS||(hit&(PSP_CTRL_LEFT|PSP_CTRL_RIGHT)&&!!(hit&PSP_CTRL_RIGHT)!=oc))){oc=!oc;psNote=1;dirty=1;}   // takes effect when the game goes on
  if(hit&PSP_CTRL_CROSS&&row==0){open=0;quit=focus==1;}
  if(hit&(PSP_CTRL_CIRCLE|HOME))open=0;
  if(++tick%8==0){
   int v=volume();if(v!=vol){vol=v;dirty=1;}
#ifndef SELFTEST
   int m=sceImposeGetParam(8)>0;if(m!=mute){mute=m;dirty=1;}
#endif
   if(++batt%60==0)dirty=1;            // the clock and the battery, now and then
  }
  if(dirty&&open)draw(0);
#ifdef DIAG
  if(dirty&&open&&hit&&key<6){static char n[]="e_tasto0";n[7]='0'+key++;SNAP(n);}
#endif
 }
 // Let go of the buttons before the game sees them again.
 for(int i=0;i<60&&pad()&(HOME|PSP_CTRL_CROSS|PSP_CTRL_CIRCLE);i++)sceKernelDelayThread(16000);
 giveScreen();
 release();DLOG("quit",quit);
#ifdef DIAG
 sceKernelDelayThread(100000);SNAP("y_chiuso");
#endif
 snapSave();
#if defined(DIAG)&&!defined(SELFTEST)
 // ARK refuses to leave while the game has a dialog of Sony's open: say so, and keep asking.
 for(int i=0;quit&&i<40;i++){
  DLOG("save module",sceKernelFindModuleByName("sceVshSDUtility_Module"));DLOG("dialog module",sceKernelFindModuleByName("sceDialogmain_Module"));snapSave();
  noteWrite();leave();sceKernelDelayThread(1500000);}
#endif
#ifndef SELFTEST
 if(quit){noteWrite();leave();sceKernelDelayThread(3000000);}  // comes back only if ARK refused (a save dialog is open)
#else
 (void)quit;
#endif
}

// OrbitOS's settings: "name=number" lines. Read once, a little at a time; what isn't there keeps its usual value.
static void setting(const char*k,int v){
 if(!strcmp(k,"lang")){if(v>=0&&v<9)lang=v;}
 else if(!strcmp(k,"accent")){if(v>=0&&v<ACC_N)accent=accCol[v];}
 else if(!strcmp(k,"psave"))ps.manual=v==1;else if(!strcmp(k,"psmute"))ps.muted=v==1;
 else if(!strcmp(k,"pspct")){if(v>=0&&v<=90)ps.pct=v;}
 else if(!strcmp(k,"psbright")){if(v>=0&&v<=2)ps.bright=v;}
 else if(!strcmp(k,"oc"))oc=v==1;
 else if(!strcmp(k,"psgame"))ps.gameCpu=v==1;
 else if(!strcmp(k,"psold"))ps.old=v>=-2&&v<=100?v:-1;
}
static void readCfg(const char*path){
 SceUID fd=sceIoOpen(path,PSP_O_RDONLY,0);if(fd<0)return;
 char b[256],k[12];int n,at=0,val=0,neg=0,v=0,ok=1;   // at: letters of the name so far, val: 1 past the "="
 while((n=sceIoRead(fd,b,sizeof b))>0)for(int i=0;i<n;i++){
  char c=b[i];
  if(c=='\n'){if(ok&&val){k[at]=0;setting(k,neg?-v:v);}at=val=neg=v=0;ok=1;}
  else if(c=='\r'||!ok)continue;
  else if(!val){if(c=='=')val=1;else if(at<11)k[at++]=c;else ok=0;}
  else if(c=='-'&&!v)neg=1;else if(c>='0'&&c<='9'&&v<100000)v=v*10+c-'0';else ok=0;
 }
 sceIoClose(fd);
}
static int run(SceSize a,void*b){
 (void)a;(void)b;
 sceKernelDelayThread(3000000);        // let the game start first
 ps.old=-1;ps.pct=PS_PCT_DEF;ps.bright=PS_BRIGHT_DEF;
 readCfg("ms0:/PSP/GAME/OrbitOS/SETTINGS.TXT");readCfg("ms0:/PSP/GAME/OrbitOS/POWER.TXT");
#ifdef TESTLANG
 lang=TESTLANG;
#endif
 unsigned old=HOME;int n=0;
 while(!stopNow){
  if(n%250==0){savingTick();noteWrite();}
  if(n++%25==0)popup(0);               // games switch it on themselves now and then
  unsigned k=pad();
  if(k&~old&HOME){panel();clockTick();noteWrite();}
  old=k;
  sceKernelDelayThread(20000);
 }
 return 0;
}
int module_start(SceSize a,void*b){
 (void)a;(void)b;
 thid=sceKernelCreateThread("OrbitHome",run,16,0x1800,0,NULL);
 if(thid>=0)sceKernelStartThread(thid,0,NULL);
 return 0;
}
int module_stop(SceSize a,void*b){(void)a;(void)b;stopNow=1;return 0;}
