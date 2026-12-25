#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <psppower.h>
#include <pspusb.h>
#include <pspiofilemgr.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <malloc.h>
#include "app.h"
#include "ui.h"
#include "sys.h"
#include "state.h"
#include "launch.h"
#include "kern.h"
#include "update.h"
#include "debug.h"
#include "power.h"
#include "build/font.h"

// TEST.TXT, one step per line:
//   wait <ms>            press <button> [ms]     shot <name>
//   note <text>          info                    # comment
// Buttons: up down left right cross circle triangle square l r start home volup voldown
// SELECT on the PSP stops a test. The file is renamed before it runs, so a crash can't make it run again.
#define DIR "ms0:/ORBIT_DEBUG"
int dbgActive;
static char script[8192],*at;static unsigned held,until;static int gap,lineNo,shots;
static const struct{const char*n;unsigned b;}btn[]={{"up",PSP_CTRL_UP},{"down",PSP_CTRL_DOWN},{"left",PSP_CTRL_LEFT},{"right",PSP_CTRL_RIGHT},
 {"cross",PSP_CTRL_CROSS},{"circle",PSP_CTRL_CIRCLE},{"triangle",PSP_CTRL_TRIANGLE},{"square",PSP_CTRL_SQUARE},{"l",PSP_CTRL_LTRIGGER},{"r",PSP_CTRL_RTRIGGER},
 {"start",PSP_CTRL_START},{"home",KBTN_HOME},{"volup",KBTN_VOLUP},{"voldown",KBTN_VOLDOWN}};

static void out(const char*s){
 SceUID fd=sceIoOpen(DIR "/RESULT.TXT",PSP_O_WRONLY|PSP_O_CREAT|PSP_O_APPEND,0777);if(fd<0)return;
 sceIoWrite(fd,s,strlen(s));sceIoWrite(fd,"\r\n",2);sceIoClose(fd);
}
int dbgPending(void){SceIoStat s;return sceIoGetstat(DIR "/TEST.TXT",&s)>=0;}
int dbgAuto(void){return stateGet("autotest",AUTOTEST_DEF)==1;}
void dbgStart(void){
 SceUID fd=sceIoOpen(DIR "/TEST.TXT",PSP_O_RDONLY,0);if(fd<0)return;
 int n=sceIoRead(fd,script,sizeof script-1);sceIoClose(fd);script[n>0?n:0]=0;
 sceIoRemove(DIR "/TEST.DONE");
 int r=sceIoRename(DIR "/TEST.TXT",DIR "/TEST.DONE");
 if(r<0){char l[80];snprintf(l,sizeof l,"debug: can't set the test aside 0x%08X",(unsigned)r);logLine(l);return;}
 sceIoRemove(DIR "/RESULT.TXT");
 out("# " WORDMARK " " APP_VERSION " test started");logLine("debug: test started");
 stateSet("dbgback",1);   // if the test restarts the PSP or crashes it, the next start goes back to USB mode
 at=script;lineNo=shots=0;held=0;gap=0;until=nowUs+800000u;dbgActive=1;
}
unsigned dbgPad(void){return dbgActive?held:0;}

static void le(unsigned char*p,unsigned v,int n){while(n--){*p++=v;v>>=8;}}
int dbgShot(const char*name){
 void*top=NULL;int bw=0,pf=0;sceDisplayGetFrameBuf(&top,&bw,&pf,0);
 if(!top||pf!=PSP_DISPLAY_PIXEL_FORMAT_8888)return -1;
 char p[96];snprintf(p,sizeof p,DIR "/%s.BMP",name);
 SceUID fd=sceIoOpen(p,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);if(fd<0)return fd;
 unsigned char h[54]={'B','M'};int size=480*272*3;
 le(h+2,54+size,4);le(h+10,54,4);le(h+14,40,4);le(h+18,480,4);le(h+22,272,4);le(h+26,1,2);le(h+28,24,2);le(h+34,size,4);
 int ok=sceIoWrite(fd,h,54)==54;static unsigned char row[16*480*3];
 const unsigned*px=(const unsigned*)((unsigned)top|0x40000000);
 for(int y=271;y>=0&&ok;y-=16){unsigned char*o=row;
  for(int j=0;j<16;j++){const unsigned*s=px+(y-j)*bw;for(int x=0;x<480;x++){unsigned c=s[x];*o++=c>>16;*o++=c>>8;*o++=c;}}
  ok=sceIoWrite(fd,row,sizeof row)==(int)sizeof row;}
 sceIoClose(fd);return ok?0:-2;
}
static int fakeBatt=-1;
void dbgPower(void){if(fakeBatt>=0){st.batt=fakeBatt;st.hasBatt=1;st.charging=0;st.online=0;}}
#ifdef SELFTEST
// The power saving rules, checked in the emulator ("rules").
static int B;static int bg(void){return B;}static void bs(int v){B=v;}
static void rules(void){
 int bad=0,n=0;char o[60];
#define A(x) do{n++;if(!(x)){bad++;snprintf(o,sizeof o,"rules: line %d",__LINE__);out(o);}}while(0)
 PSave p={0,0,40,1,1,0,-1};int on=0;
 on=psaveEval(&p,on,40,0);A(!on);on=psaveEval(&p,on,39,0);A(on);on=psaveEval(&p,on,42,0);A(on);on=psaveEval(&p,on,43,0);A(!on);
 on=psaveEval(&p,on,41,0);A(!on);on=psaveEval(&p,on,30,0);A(on);
 psaveToggle(&p,on,30);on=psaveEval(&p,0,30,0);A(!on);on=psaveEval(&p,on,20,0);A(!on);
 on=psaveEval(&p,on,20,1);A(!on);on=psaveEval(&p,on,20,0);A(on);on=psaveEval(&p,on,20,1);A(!on);
 psaveToggle(&p,0,80);A(psaveEval(&p,0,80,0));A(psaveEval(&p,1,80,1));psaveToggle(&p,1,80);A(!p.muted);A(!psaveEval(&p,0,80,0));
 psaveToggle(&p,0,41);psaveToggle(&p,1,41);A(!psaveEval(&p,0,41,0));A(psaveEval(&p,0,39,0));
 p.pct=0;A(!psaveEval(&p,0,5,0));p.pct=40;A(!psaveEval(&p,0,-1,0));
#define L(on) psaveBright(&p,on,bg,bs)
 B=90;L(1);A(B==44&&p.old==90);L(1);A(B==44&&p.old==90);
 p.bright=2;L(1);A(B==20&&p.old==90);p.bright=1;L(1);A(B==44);p.bright=0;L(1);A(B==90&&p.old==-1);
 p.bright=1;L(1);B=10;L(1);A(B==10&&p.old==90);B=90;L(1);A(B==44&&p.old==90);L(0);A(B==90&&p.old==-1);   // dimmed, woken, off
 L(1);B=100;L(1);A(B==100&&p.old==-2);L(1);A(B==100);L(0);A(B==100&&p.old==-1);                          // changed by hand
 B=30;L(1);A(B==30&&p.old==-1);L(0);A(B==30);B=-1;L(1);A(p.old==-1);
#undef L
 snprintf(o,sizeof o,"rules: %d checks, %d wrong",n,bad);out(o);
}
#endif
static void info(int fps){
 char l[240];
 snprintf(l,sizeof l,"info: screen %d, %d fps, frame %u us, free ram %u, biggest %u, in use %u, card free %u MB",screen,fps,gfxBusyUs,(unsigned)sceKernelTotalFreeMemSize(),(unsigned)sceKernelMaxFreeMemSize(),(unsigned)mallinfo().uordblks,(unsigned)(st.freeBytes>>20));out(l);
 snprintf(l,sizeof l,"info: battery %d%%, charging %d, %d mV, %d C, volume %d, home panel %d, usb 0x%X, launcher %d, cpu %d, %d mA, %d of %d mAh",st.batt,st.charging,scePowerGetBatteryVolt(),scePowerGetBatteryTemp(),kernVolume(),kernPadOk(),(unsigned)sceUsbGetState(),asLauncher,scePowerGetCpuClockFrequency(),scePowerGetBatteryElec(),scePowerGetBatteryRemainCapacity(),scePowerGetBatteryFullCapacity());out(l);
}
static void finish(const char*why){
 fakeBatt=-1;out(why);logLine("debug: test ended");dbgActive=0;held=0;
 if(updateLocked()){logLine("debug: an update is in hand, not going back to USB");return;}
 if(screen!=SCR_USB)usbEnter(SCR_HOME);
}
void dbgFrame(unsigned real,int fps){
 if(!dbgActive)return;
 scePowerTick(0);
 if(real&PSP_CTRL_SELECT){finish("# stopped with SELECT");return;}
 if((int)(nowUs-until)<0)return;
 if(held){held=0;until=nowUs+gap*1000u;return;}
 while(1){
  char*l=at;if(!*l){finish("# test finished");return;}
  char*e=l+strcspn(l,"\r\n");if(*e){*e=0;at=e+1;}else at=e;
  while(*l==' ')l++;
  if(!*l||*l=='#')continue;
  lineNo++;
  char o[256];
  if(!strncmp(l,"wait ",5)){until=nowUs+strtoul(l+5,NULL,10)*1000u;return;}
  if(!strncmp(l,"note ",5)){out(l+5);continue;}
  if(!strcmp(l,"info")){info(fps);snprintf(o,sizeof o,"info: saving %d (hand %d, muted %d, under %d), brightness %d, own %d",psOn,ps.manual,ps.muted,ps.pct,kernBright(),ps.old);out(o);continue;}
#ifdef SELFTEST
  if(!strcmp(l,"rules")){rules();continue;}
#endif
  if(!strncmp(l,"batt ",5)){fakeBatt=atoi(l+5);sysReadPower();dbgPower();continue;}
  if(!strncmp(l,"bright ",7)){kernBrightSet(atoi(l+7));until=nowUs+400000u;return;}
  if(!strncmp(l,"shot ",5)){
   char n[32];int k=0;for(char*p=l+5;*p&&k<31;p++)if((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='_'||*p=='-')n[k++]=*p;n[k]=0;
   int r=k&&shots++<60?dbgShot(n):-3;snprintf(o,sizeof o,"shot %s: 0x%08X",n,(unsigned)r);out(o);
   until=sceKernelGetSystemTimeLow()+50000u;return;}
  if(!strncmp(l,"press ",6)){
   char*p=l+6;int len=strcspn(p," ");unsigned b=0;
   for(unsigned i=0;i<sizeof btn/sizeof*btn;i++)if((int)strlen(btn[i].n)==len&&!strncmp(btn[i].n,p,len))b=btn[i].b;
   if(b){unsigned ms=strtoul(p+len,NULL,10);if(!ms)ms=80;held=b;gap=250;until=nowUs+ms*1000u;return;}}
  snprintf(o,sizeof o,"? step %d not understood: %.120s",lineNo,l);out(o);
 }
}
void dbgBadge(void){
 if(!dbgActive)return;
 rrect(204,4,72,20,10,C_AMBER);text(F_PILL,240,4,20,"TEST",C_ONAMB,1,0);
}
