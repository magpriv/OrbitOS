#include <pspkernel.h>
#include <pspctrl.h>
#include <psppower.h>
#include <psputils.h>
#include <pspiofilemgr.h>
#include <pspusb.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <stdio.h>
#include "app.h"
#include "ui.h"
#include "sys.h"
#include "music.h"
#include "img.h"
#include "art.h"
#include "launch.h"
#include "arkcfg.h"
#include "kern.h"
#include "state.h"
#include "update.h"
#include "build/font.h"

// Package: ms0:/ORBIT_UPDATE/UPDATE.TXT
//   orbitos-update 1
//   version 1.1
//   file <sha1, 40 hex> <bytes> EBOOT.PBP
//   file <sha1, 40 hex> <bytes> orbithome.prx
// Only these two names are accepted, and only we decide where they go.
#define PKG "ms0:/ORBIT_UPDATE"
#define PLUGIN_DIR "ms0:/SEPLUGINS/OrbitHome"
#define CHUNK (64*1024)
typedef struct{char name[32];unsigned size;unsigned char sha[20];}Item;
typedef struct{int item;char path[192];}Target;     // where an item goes; path+".NEW"/".OLD" beside it
static Item items[4];static int nItems;
static Target tg[4];static int nTg;
static char newVer[24],msg[160];
enum{U_IDLE,U_USB,U_CHECK,U_READY,U_COPY,U_VERIFY,U_SWAP,U_DONE,U_FAIL,U_RESTORED};
static int st_=U_IDLE,usbOk,wantCheck,sub;
static unsigned long long doneB,totalB;
static unsigned char buf[CHUNK] __attribute__((aligned(64)));

static int exists(const char*p){SceIoStat s;return sceIoGetstat(p,&s)>=0;}
static void side(char*o,int n,const char*p,const char*ext){snprintf(o,n,"%s.%s",p,ext);}
static void vbootPath(char*o,int n){snprintf(o,n,"%s/VBOOT.PBP",arkCfgDir());}
static void targetsFor(int withItems){
 nTg=0;
 // The home screen file goes last: it is the one the PSP starts from.
 char v[160],keep[160];vbootPath(v,sizeof v);snprintf(keep,sizeof keep,"%s/VBOOT.ARK.PBP",arkCfgDir());
 for(int i=0;i<(withItems?nItems:2);i++){
  const char*n=withItems?items[i].name:i?"orbithome.prx":"EBOOT.PBP";
  if(!strcmp(n,"EBOOT.PBP")){tg[nTg].item=i;snprintf(tg[nTg++].path,192,"%s/EBOOT.PBP",appDir);}
  else{tg[nTg].item=i;snprintf(tg[nTg++].path,192,PLUGIN_DIR "/orbithome.prx");}
 }
 // VBOOT.ARK.PBP is ARK's own menu put aside: it is there only if we are installed as the home screen. ARK-5's updater
 // deletes it (it clears out what it doesn't know), so running from VBOOT.PBP says the same.
 for(int i=0;i<(withItems?nItems:1);i++)if((!withItems||!strcmp(items[i].name,"EBOOT.PBP"))&&(exists(keep)||(asLauncher&&exists(v)))){
  tg[nTg].item=i;snprintf(tg[nTg++].path,192,"%s",v);break;}
}
static void logSwap(const char*w,const char*p,int r){char l[260];snprintf(l,sizeof l,"update: %s %s: 0x%08X",w,p,(unsigned)r);logLine(l);}
static int swapOne(const char*p,const char*from,const char*to){  // p -> p.to, p.from -> p
 char f[200],t[200];side(f,sizeof f,p,from);side(t,sizeof t,p,to);
 if(!exists(f))return -1;
 if(exists(p)){sceIoRemove(t);int r=sceIoRename(p,t);if(r<0){logSwap("setting aside",p,r);return r;}}
 int r=sceIoRename(f,p);
 if(r<0){logSwap("putting in place",p,r);sceIoRename(t,p);}
 return r;
}
// While VBOOT.PBP changes places there is an instant without it, and ARK would look for it if the PSP was switched on
// again right then. So for that moment ARK's launcher line is off (Sony's menu would start) and it goes back on after;
// "updsw" remembers to do so if we were cut short. The other files change places before, with VBOOT.PBP still there.
static int isVboot(const char*p){char v[160];vbootPath(v,sizeof v);return !strcmp(p,v);}
static int homeOff(void){
 if(arkLauncherGet()!=1)return 0;
 stateSet("updsw",1);if(arkLauncherSet(0)==0)return 0;
 stateSet("updsw",0);return -1;
}
static void homeOn(void){
 char v[160];vbootPath(v,sizeof v);
 if(stateGet("updsw",0)&&exists(v)&&arkLauncherSet(1)==0)stateSet("updsw",0);
}
void updateRecover(void){
 targetsFor(0);
 for(int i=0;i<nTg;i++){
  const char*p=tg[i].path;char o[200],n[200],l[260];if(exists(p))continue;
  side(o,sizeof o,p,"OLD");side(n,sizeof n,p,"NEW");
  if(exists(n)&&exists(o)){int r=sceIoRename(o,p);snprintf(l,sizeof l,"update: %s was missing, old one back (0x%08X)",p,(unsigned)r);logLine(l);}
 }
 homeOn();
}
static int prevExists(void){
 targetsFor(0);char o[200];side(o,sizeof o,tg[0].path,"OLD");return exists(o);
}

// ---- the package ----
static int hexv(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
static int readManifest(void){
 nItems=0;newVer[0]=0;
 SceUID fd=sceIoOpen(PKG "/UPDATE.TXT",PSP_O_RDONLY,0);if(fd<0){strcpy(msg,"No update was found on the memory stick.");return -1;}
 char b[1024];int n=sceIoRead(fd,b,sizeof b-1);sceIoClose(fd);if(n<0)n=0;b[n]=0;
 int head=0;
 for(char*l=strtok(b,"\r\n");l;l=strtok(NULL,"\r\n")){
  if(!strcmp(l,"orbitos-update 1"))head=1;
  else if(!strncmp(l,"version ",8))snprintf(newVer,sizeof newVer,"%s",l+8);
  else if(!strncmp(l,"file ",5)&&nItems<2){
   Item*it=&items[nItems];char*p=l+5;int ok=strlen(p)>42;
   for(int i=0;ok&&i<20;i++){int a=hexv(p[i*2]),c=hexv(p[i*2+1]);if(a<0||c<0)ok=0;else it->sha[i]=a<<4|c;}
   if(ok){char*e;it->size=strtoul(p+41,&e,10);if(*e==' ')e++;snprintf(it->name,sizeof it->name,"%s",e);
    ok=(!strcmp(it->name,"EBOOT.PBP")||!strcmp(it->name,"orbithome.prx"))&&it->size>1024&&it->size<16u<<20;
    if(ok&&nItems&&!strcmp(items[0].name,it->name))ok=0;}
   if(!ok){strcpy(msg,"The update's list of files isn't valid.");return -1;}
   nItems++;}
 }
 if(!head||!newVer[0]||!nItems){strcpy(msg,"The update isn't complete.");return -1;}
 return 0;
}
// One file being hashed (and copied, if out is open), a chunk per frame so the screen keeps moving.
static SceUID inFd=-1,outFd=-1;static SceKernelUtilsSha1Context sha;static unsigned left;static int idx;
static void closeAll(void){if(inFd>=0)sceIoClose(inFd);if(outFd>=0)sceIoClose(outFd);inFd=outFd=-1;}
static int begin(const char*in,const char*out,unsigned size){
 closeAll();
 SceIoStat s;if(sceIoGetstat(in,&s)<0||(unsigned)s.st_size!=size)return -1;
 inFd=sceIoOpen(in,PSP_O_RDONLY,0);if(inFd<0)return -1;
 if(out){sceIoRemove(out);outFd=sceIoOpen(out,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);if(outFd<0)return -1;}
 left=size;sceKernelUtilsSha1BlockInit(&sha);return 0;
}
// 0: more to do, 1: finished and the hash is right, <0 failed
static int step(const unsigned char*want){
 int n=left>CHUNK?CHUNK:left;
 if(n){
  if(sceIoRead(inFd,buf,n)!=n)return -1;
  if(outFd>=0&&sceIoWrite(outFd,buf,n)!=n)return -2;
  sceKernelUtilsSha1BlockUpdate(&sha,buf,n);left-=n;doneB+=n;
  if(left)return 0;
 }
 unsigned char d[20];sceKernelUtilsSha1BlockResult(&sha,d);
 if(outFd>=0){int r=sceIoClose(outFd);outFd=-1;if(r<0)return -2;sceIoSync("ms0:",0);}
 closeAll();
 return memcmp(d,want,20)?-3:1;
}
static void dropNew(void){char n[200];for(int i=0;i<nTg;i++){side(n,sizeof n,tg[i].path,"NEW");sceIoRemove(n);}}
static void dropPackage(void){
 char p[96];for(int i=0;i<nItems;i++){snprintf(p,sizeof p,PKG "/%s",items[i].name);sceIoRemove(p);}
 sceIoRemove(PKG "/UPDATE.TXT");sceIoRmdir(PKG);
}
static void fail(const char*why){
 char l[200];closeAll();if(why)snprintf(msg,sizeof msg,"%s",why);
 snprintf(l,sizeof l,"update: failed: %s",msg);logLine(l);st_=U_FAIL;sub=0;
}
static void quiet(int on){if(on){musicSuspend();chargeStop();}imgPause(on);artPause(on);}
static void leave(int scr){quiet(0);st_=U_IDLE;go(scr);}

int updateLocked(void){return screen==SCR_UPDATE&&(st_==U_USB||st_==U_CHECK||st_==U_COPY||st_==U_VERIFY||st_==U_SWAP||st_==U_DONE||st_==U_RESTORED);}
void updateEnter(void){st_=U_IDLE;sub=0;wantCheck=exists(PKG "/UPDATE.TXT");}

static void startCheck(void){
 st_=U_CHECK;idx=0;doneB=0;totalB=0;sub=0;
 if(readManifest()<0){fail(NULL);return;}
 for(int i=0;i<nItems;i++)totalB+=items[i].size;
}
static void stepCheck(void){
 char p[96];
 if(!sub){snprintf(p,sizeof p,PKG "/%s",items[idx].name);
  if(begin(p,NULL,items[idx].size)<0){fail("A file of the update is missing or cut short. Nothing was changed.");return;}sub=1;}
 int r=step(items[idx].sha);
 if(r<0){fail("A file of the update is damaged. Nothing was changed.");return;}
 if(r){sub=0;if(++idx==nItems){st_=U_READY;char l[96];snprintf(l,sizeof l,"update: package %s is good",newVer);logLine(l);}}
}
static void startInstall(void){
 sysReadPower();sysReadFree();
 if(st.hasBatt&&st.batt>=0&&st.batt<15&&!st.charging){toast(T("Charge the PSP first: at least 15% battery."),3000);return;}
 targetsFor(1);totalB=0;for(int i=0;i<nTg;i++)totalB+=2ull*items[tg[i].item].size;
 if(st.freeBytes<totalB){toast(T("There isn't enough free space on the memory stick."),3000);return;}
 quiet(1);scePowerLock(0);st_=U_COPY;idx=0;sub=0;doneB=0;sceIoMkdir("ms0:/SEPLUGINS",0777);sceIoMkdir(PLUGIN_DIR,0777);
}
static void stepCopy(int verify){
 const Item*it=&items[tg[idx].item];char p[96],n[200];side(n,sizeof n,tg[idx].path,"NEW");
 if(!sub){snprintf(p,sizeof p,PKG "/%s",it->name);
  if(begin(verify?n:p,verify?NULL:n,it->size)<0){dropNew();scePowerUnlock(0);fail("A file couldn't be written. The old version is untouched.");return;}sub=1;}
 int r=step(it->sha);
 if(r<0){dropNew();scePowerUnlock(0);fail("The memory stick didn't keep a file correctly. The old version is untouched.");return;}
 if(r){sub=0;if(++idx==nTg){idx=0;st_=verify?U_SWAP:U_VERIFY;}}
}
static void doSwap(void){
 int i;for(i=0;i<nTg;i++){if(isVboot(tg[i].path)&&homeOff()<0)break;if(swapOne(tg[i].path,"NEW","OLD")<0)break;}
 if(i<nTg){while(--i>=0)swapOne(tg[i].path,"OLD","NEW");homeOn();dropNew();scePowerUnlock(0);fail("The files couldn't be swapped. The old version is back.");return;}
 sceIoSync("ms0:",0);homeOn();dropPackage();sceIoSync("ms0:",0);scePowerUnlock(0);
 char l[96];snprintf(l,sizeof l,"update: %s installed in %d places",newVer,nTg);logLine(l);
 st_=U_DONE;
}
static void restoreChosen(int b){
 if(b)return;
 targetsFor(0);quiet(1);scePowerLock(0);int n=0,bad=0;char o[200],t[200];
 for(int i=0;i<nTg;i++){const char*p=tg[i].path;side(o,sizeof o,p,"OLD");side(t,sizeof t,p,"NEW");
  if(!exists(o))continue;
  if((isVboot(p)&&homeOff()<0)||swapOne(p,"OLD","NEW")<0){bad=1;continue;}   // the current one is now .NEW: keep it as the way forward again
  sceIoRename(t,o);n++;}
 sceIoSync("ms0:",0);homeOn();scePowerUnlock(0);
 char l[96];snprintf(l,sizeof l,"update: previous version restored (%d files%s)",n,bad?", some failed":"");logLine(l);
 if(!n||bad){fail("Not every file could be restored. See LAUNCH.TXT.");return;}
 st_=U_RESTORED;
}
static void restart(void){
 char p[200];if(asLauncher)vbootPath(p,sizeof p);else snprintf(p,sizeof p,"%s/EBOOT.PBP",appDir);
 if(stateGet("dbgback",0))logLine("update: restarting inside a test");
 homePopup(1);int r=launchSelf(p);homePopup(0);
 char l[96];snprintf(l,sizeof l,"update: restart 0x%08X",(unsigned)r);logLine(l);
 toast(T("Turn the PSP off and on to finish."),4000);
}

// ---- the screen ----
static void center(const char*t,const char*a,const char*b,int ic,unsigned icCol,unsigned disc){
 rrect(240-28,64,56,56,28,disc);icon(ic,240-iconW(ic)/2,92-iconH(ic)/2,icCol);
 text(F_TITLE,240,130,30,T(t),C_INK,1,450);
 text(F_ROW,240,164,18,T(a),C_SEC,1,452);if(b&&b[0])text(F_ROW,240,184,18,T(b),C_SEC,1,452);
}
static void bar(void){
 int w=300,f=totalB?(int)(w*doneB/totalB):0;if(f>w)f=w;
 rrect(90,208,w,6,3,C_SURF2);if(f>=6)rrect(90,208,f,6,3,C_AMBER);
}
void updateFrame(int nav,unsigned pressed){
 (void)nav;
 if(wantCheck&&st_==U_IDLE){wantCheck=0;quiet(1);startCheck();}
 int x=pressed&PSP_CTRL_CROSS,o=pressed&PSP_CTRL_CIRCLE;
 switch(st_){
  case U_IDLE:
   if(x){sfx(SFX_OK);quiet(1);cardLock(1);usbOk=usbStart()==0;if(!usbOk){cardLock(0);quiet(0);toast(T("USB didn't start. The code is in LAUNCH.TXT."),3000);}else st_=U_USB;}
   else if(pressed&PSP_CTRL_TRIANGLE&&prevExists())dlgOpen(T("Go back to the previous version?"),T("The version in use now is kept, so you\ncan switch again."),T("Go back"),T("Cancel"),1,0,restoreChosen);
   else if(o){sfx(SFX_BACK);leave(SCR_SETTINGS);return;}
   break;
  case U_USB:
   if(o){sfx(SFX_OK);usbStop();cardLock(0);startCheck();}
   break;
  case U_CHECK:stepCheck();break;
  case U_READY:
   if(x){sfx(SFX_OK);startInstall();}else if(o){sfx(SFX_BACK);leave(SCR_SETTINGS);rescanCard();return;}
   break;
  case U_COPY:stepCopy(0);break;
  case U_VERIFY:stepCopy(1);break;
  case U_SWAP:doSwap();break;
  case U_DONE:case U_RESTORED:if(x){sfx(SFX_OK);restart();}break;
  case U_FAIL:if(x||o){sfx(SFX_BACK);quiet(0);rescanCard();st_=U_IDLE;}break;
 }
 groundFlat();statusBar();pageTitle(T("Updates"));
 char a[200];Hint h[3];int n=0;
 switch(st_){
  case U_IDLE:
   snprintf(a,sizeof a,T("You have %s."),WORDMARK " " APP_VERSION);
   center(T("Ready for an update"),a,T("Connect the USB cable, then start."),IC_USB_34,C_INK,C_SURF);
   h[n++]=(Hint){'x',T("Start")};{static int prev;static unsigned t;if(!t||nowUs-t>2000000u){t=nowUs|1;prev=prevExists();}if(prev)h[n++]=(Hint){'t',T("Previous version")};}
   h[n++]=(Hint){'o',T("Back")};break;
  case U_USB:{int s=sceUsbGetState(),c=s&PSP_USB_CONNECTION_ESTABLISHED;
   center(c?T("Connected, system isolated"):T("Waiting for the computer"),T(WORDMARK " isn't using the memory stick now."),c?T("Copy the update, eject on the computer, then continue."):T("Connect the USB cable."),IC_USB_34,c?C_AMBER:C_INK,c?withAlpha(C_AMBER,.14f):C_SURF);
   h[n++]=(Hint){'o',T("Continue")};break;}
  case U_CHECK:center(T("Checking the update"),T("Every file is compared with its fingerprint."),"",IC_GAUGE_13,C_INK,C_SURF);bar();break;
  case U_READY:snprintf(a,sizeof a,T(WORDMARK " %s is complete and undamaged."),newVer);
   center(T("Update ready"),a,T("Installing takes a few seconds."),IC_BOLT_9,C_AMBER,withAlpha(C_AMBER,.14f));h[n++]=(Hint){'x',T("Install")};h[n++]=(Hint){'o',T("Not now")};break;
  case U_COPY:case U_VERIFY:case U_SWAP:snprintf(a,sizeof a,T("Installing " WORDMARK " %s"),newVer);
   center(a,st_==U_COPY?T("Copying the new files..."):st_==U_VERIFY?T("Reading them back from the memory stick..."):T("Switching over..."),T("Don't turn off the PSP."),IC_CPU_13,C_AMBER,withAlpha(C_AMBER,.14f));bar();break;
  case U_DONE:snprintf(a,sizeof a,T(WORDMARK " %s is installed."),newVer);center(T("All done"),a,T("The previous version is kept, just in case."),IC_PS_HOME_22,C_AMBER,withAlpha(C_AMBER,.14f));h[n++]=(Hint){'x',T("Restart")};break;
  case U_RESTORED:center(T("Previous version restored"),T("Restart to use it."),"",IC_PS_HOME_22,C_AMBER,withAlpha(C_AMBER,.14f));h[n++]=(Hint){'x',T("Restart")};break;
  case U_FAIL:{const char*m=T(msg),*d=strstr(m,". "),*z=strstr(m,"\xe3\x80\x82");char l1[260];snprintf(l1,sizeof l1,"%s",m);  // two sentences, two lines
   if(d)l1[(d+=2)-m]=0;else if(z&&z[3])l1[(d=z+3)-m]=0;
   center(T("Not installed"),l1,d?d:"",IC_INFO_13,C_PS_O,C_SURF);h[n++]=(Hint){'x',T("OK")};break;}
 }
 bottomStrip(h,n);
}
