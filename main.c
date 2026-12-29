// Capsule launcher, milestone 4: Home, Games, Files, Music, Videos, Photos, Settings, USB mode and the quick
// menu, on the v4 "Shelf" design (background option 1 on Home and Games).
// A normal homebrew in ms0:/PSP/GAME/<NAME>/. It does not replace ARK's menu, touch ARK_01234 or write to flash.
#include <pspkernel.h>
#include <pspctrl.h>
#include <string.h>
#include <stdio.h>
#include "gfx.h"
#include "scan.h"
#include "launch.h"
#include "art.h"
#include "sys.h"
#include "state.h"
#include "ui.h"
#include "app.h"
#include "osk.h"
#include "build/font.h"
#include "fs.h"
#include "img.h"
#include "music.h"
#include "arkcfg.h"
#include "kern.h"
#include "update.h"
#include "debug.h"
#include "boot.h"
#include "power.h"
#include "backup.h"
#include "vendor/ark/ark_api.h"

PSP_MODULE_INFO("OrbitOS",0,1,0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER|PSP_THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-2560);  // all free user memory but 2.5 MB (thread stacks, the MP3 decoder modules, USB drivers): textures live here

static int running=1;
static int launcherOn;   // ARK's launcher line, as last read or written by us
static volatile int quitAsked;
// HOME > Quit. As the home screen there is nowhere to quit to (ARK would start us again at once), so the
// request is turned into a hint instead of an exit.
static int exitCb(int a,int b,void*c){(void)a;(void)b;(void)c;if(asLauncher&&launcherOn)quitAsked=1;else running=0;return 0;}
void appExit(void){running=0;}
int homeIsCapsule(void){return asLauncher&&launcherOn;}
void homeSetLine(int on){launcherOn=on;}
static void sonyChosen(int b){
 if(b)return;
 // Only if the line is on does it need changing; if that fails, quitting would just restart us, so stay.
 int l=arkLauncherGet();
 if(l==1&&arkLauncherSet(0)<0){toast(T("Couldn't change ARK's settings. Nothing was changed."),3500);return;}
 launcherOn=0;
 logLine("opening Sony's menu");
 running=0;
}
void sonyMenuAsk(const char*title,const char*body,int focus){
 dlgOpen(title?title:T("Open Sony's menu?"),body?body:T(WORDMARK " closes. To come back, choose\nGame, then Custom Launcher."),T("Open Sony's menu"),T("Stay"),focus,0,sonyChosen);
}
static int cbThread(SceSize a,void*b){(void)a;(void)b;
 int id=sceKernelCreateCallback("exit",exitCb,NULL);sceKernelRegisterExitCallback(id);
 sceKernelSleepThreadCB();return 0;}

int games[MAX_ENTRIES],nGames;
int screen=SCR_HOME;
char appDir[200]="ms0:/PSP/GAME/" WORDMARK;
int asLauncher;                // 1: started as ARK's custom launcher (VBOOT.PBP), not from PSP/GAME
static int pendingLaunch=-1;static unsigned pendingT0;
#define LOADING_MIN_MS 700    // the loading screen is up at least this long, so it reads as a screen and not a flash
#define LOADING_MAX_MS 1600   // and no longer than this waiting for the game's background to decode

int lastGame(void){
 const char*p=stateLast();
 for(int i=0;i<nGames;i++)if(!strcmp(entries[games[i]].path,p))return games[i];
 return nGames?games[0]:-1;
}
int findGame(const char*p){
 for(int i=0;i<nGames;i++)if(!strcasecmp(entries[games[i]].path,p))return games[i];
 return -1;
}
static void listGames(int log){
 nGames=0;static char all[4096];int n=0;   // many lines at a time: every write opens the file again, which is slow
 for(int i=0;i<entryCount;i++){const Entry*e=&entries[i];
  if(log){char line[400];int m=snprintf(line,sizeof line,"  [%s%s] %s | %s | %s",typeName[e->type],e->blocked?", hidden":"",e->title,e->id,e->path);
   if(m>=(int)sizeof line)m=sizeof line-1;
   if(n&&n+m+3>(int)sizeof all){logLine(all);n=0;}
   if(n){all[n++]='\r';all[n++]='\n';}
   memcpy(all+n,line,m+1);n+=m;}
  if(!e->blocked&&e->type!=T_OTHER)games[nGames++]=i;}
 if(n)logLine(all);
}
void rescanCard(void){
 // After USB mode the computer may have added or removed anything: read the card again.
 artPause(1);artReset();scanAll();listGames(0);artPause(0);
 imgFlush();musicRescan();photosScan();videosScan();sysReadFree();fsStorageStart();
 logLine("rescanned after USB mode");
}
void go(int scr){
 screen=scr;
 switch(scr){case SCR_HOME:homeEnter();break;case SCR_GAMES:gamesEnter();break;case SCR_FILES:filesEnter();break;
  case SCR_MUSIC:musicEnter();break;case SCR_VIDEOS:videosEnter();break;case SCR_PHOTOS:photosEnter();break;
  case SCR_SETTINGS:settingsEnter();break;case SCR_UPDATE:updateEnter();break;case SCR_POWER:powerEnter();break;case SCR_STATS:statsEnter();break;}
}
void launchGame(int e){
 if(e<0||pendingLaunch>=0)return;
 pendingLaunch=e;pendingT0=nowUs;  // the loading screen shows from the next frame; the launch follows it
}
static void doLaunch(int e){
 char msg[260];
 stateLaunch(entries[e].path);
 sysFreeWait();chargeStop();homePopup(1);powerRelease(0);
 launchEntry(&entries[e],msg,sizeof msg);  // only returns if it failed
 homePopup(0);
 stateUndoLaunch();powerApply();
 toast(msg,3500);
}

// Everything Home needs from the card. Runs behind the start-up animation, if there is one. The times go in the log.
static unsigned bootT0,bootLast;static char bootLog[300];
static unsigned msNow(void){return sceKernelGetSystemTimeLow()/1000;}
static void bootMark(const char*what){   // what has just been done, and how many ms it took
 unsigned t=msNow();int n=strlen(bootLog);snprintf(bootLog+n,sizeof bootLog-n,", %s %u",what,t-bootLast);bootLast=t;}
static void loadCard(void){
 char p[256];
 scanAll();listGames(1);bootMark("games");
 snprintf(p,sizeof p,"%s/ART",appDir);artStart(p);
 snprintf(p,sizeof p,"%s/CACHE",appDir);imgSetCacheDir(p);
 imgStart();
 photosScan();videosScan();bootMark("photos and videos");
 musicInit();bootMark("music");
}
int main(int argc,char**argv){
 bootT0=bootLast=msNow();
 SceUID th=sceKernelCreateThread("cb",cbThread,0x11,0xFA0,0,0);if(th>=0)sceKernelStartThread(th,0,0);
 // Our own folder: settings, the log and the sidecar art live beside the EBOOT.
 char dir[200]="ms0:/PSP/GAME/" WORDMARK,path[256];
 // Started from PSP/GAME/<folder>/EBOOT.PBP: that folder is ours. Started any other way, above all as ARK's
 // custom launcher (ARK_01234/VBOOT.PBP): our files stay in PSP/GAME/<NAME>. Our SETTINGS.TXT must never land
 // in ARK's folder, where ARK keeps its own file of the same name.
 const char*a0=argc>0&&argv[0]?argv[0]:"";
 {const char*sl=strrchr(a0,'/');
  if(!strncasecmp(a0,"ms0:/PSP/GAME/",14)&&sl&&!strcasecmp(sl+1,"EBOOT.PBP")&&!strstr(a0,"/ARK_")){
   strncpy(dir,a0,sizeof dir-1);dir[sl-a0]=0;}
  else{sceIoMkdir(dir,0777);asLauncher=strstr(a0,"VBOOT")||strstr(a0,"/ARK_");}}
 strncpy(appDir,dir,sizeof appDir-1);fsSetSelf(appDir);
 snprintf(logPath,sizeof logPath,"%s/LAUNCH.TXT",dir);logTrim();
 snprintf(path,sizeof path,"%s/SETTINGS.TXT",dir);
 stateLoad(path);bootMark("settings");
 // ARK's settings: where they are, mend a cut-short swap, and (as the launcher) keep the home-screen choice.
 {ARKConfig cfg;int av=arkConfig(&cfg);
  arkCfgInit(av&&!strncmp(cfg.arkpath,"ms0:/",5)?cfg.arkpath:NULL);}
 arkCfgRecover();updateRecover();backupRecover();
 launcherOn=arkLauncherGet()==1;bootMark("checks");
 powerLoad();bootMark("power");
#if AUTOTEST_DEF
 stateSet("autotest",1);   // trial builds only
#endif
 sceCtrlSetSamplingCycle(0);sceCtrlSetSamplingMode(PSP_CTRL_MODE_DIGITAL);
 gfxInit();bootMark("screen");
 logLine("=== " WORDMARK " " APP_VERSION " started ===");
 {char l[300];snprintf(l,sizeof l,"started from: %s",a0);logLine(l);}
 kernInit();settingsApply();homePopup(0);bootMark("system");
 sysReadPower();powerTick();bootMark("battery");
 // The animation plays when the PSP is switched on, not on every way back from a game or a debug restart.
 int fromGame=statePending(),fromDebug=stateGet("dbgback",0);stateSettle();bootMark("play time");
 sysFreeGuess(stateGet("freemb",0));
 if(!fromGame&&!fromDebug&&stateGet("bootanim",1))bootAnim(loadCard);else loadCard();
 if(asLauncher){
  // "home" is Sam's choice (the Settings switch, or the line found on by the installer). A trip to Sony's
  // menu turns the line off but leaves the choice, so coming back through Custom Launcher turns it on again.
  if(launcherOn)stateSet("home",1);
  else if(stateGet("home",0)==1&&arkLauncherSet(1)==0){launcherOn=1;logLine("back from Sony's menu: launcher line on again");}
  logLine(launcherOn?"running as ARK's launcher, home screen: " WORDMARK:"running as ARK's launcher, home screen: Sony");
 }
 {char ark[96];arkCheck(ark,sizeof ark);char line[160];snprintf(line,sizeof line,"check: %s",ark);logLine(line);}

 nowUs=sceKernelGetSystemTimeLow();
 homeEnter();
 if(fromDebug){logLine("debug: started again during a test, back to USB mode");usbEnter(SCR_HOME);}
#ifdef SELFTEST
 if(!fromDebug&&dbgPending())dbgStart();
#endif
 unsigned old=0;int hold=0,frame=0,fps=0,frames=0;unsigned fpsT0=nowUs,busy=0,busyMax=0;
 while(running||backupBusy()){
  nowUs=sceKernelGetSystemTimeLow();
  SceCtrlData pad;sceCtrlPeekBufferPositive(&pad,1);
  static unsigned oldReal;unsigned realPressed=pad.Buttons&~oldReal;oldReal=pad.Buttons;
  if(dbgActive)pad.Buttons=dbgPad()&0xFFFF;
  unsigned b=pad.Buttons,pressed=b&~old;old=b;
  const unsigned dirs=PSP_CTRL_UP|PSP_CTRL_DOWN|PSP_CTRL_LEFT|PSP_CTRL_RIGHT;
  int nav=0;
  if(b&dirs){
   int rep=0;if(pressed&dirs){hold=0;rep=1;}else if(++hold>18&&hold%5==0)rep=1;  // repeat after 0.3 s, 12 a second
   if(rep)nav=(b&PSP_CTRL_UP?NAV_UP:0)|(b&PSP_CTRL_DOWN?NAV_DOWN:0)|(b&PSP_CTRL_LEFT?NAV_LEFT:0)|(b&PSP_CTRL_RIGHT?NAV_RIGHT:0);
  }
  if(pendingLaunch>=0){nav=0;pressed=0;}
  if(frame++%30==0){sysReadPower();dbgPower();if(pendingLaunch<0)powerTick();if(pendingLaunch<0)chargeTick(screen==SCR_USB||screen==SCR_UPDATE);}
  if(quitAsked){quitAsked=0;toast(T(WORDMARK " is the home screen. START, then Sony's menu, to leave."),3500);}
  gfxBegin(C_GROUND);
  // Overlays take the buttons: a dialog first, then an options sheet, then the quick menu. An overlay opened
  // this frame only gets the buttons from the next frame on (so the press that opened it doesn't also choose).
  int wasPs=psActive(),wasDlg=dlgActive(),wasSheet=sheetActive(),wasQuick=quickActive();
  int modal=backupBusy()||wasPs||wasDlg||wasSheet||wasQuick||oskBusy();
  int sn=modal?0:nav;   // while saves are copied nothing else may open
  unsigned sp=modal?0:pressed;
  // HOME: our panel (Sony's question is switched off while Capsule runs).
  unsigned kb=dbgActive?dbgPad()&(KBTN_HOME|KBTN_VOLUP|KBTN_VOLDOWN):kernButtons();static unsigned oldKb;int homeHit=kb&~oldKb&KBTN_HOME;oldKb=kb;
  if(homeHit&&pendingLaunch<0&&kernPadOk()){if(wasPs){if(!wasDlg)psClose();}else if(!modal&&screen!=SCR_USB&&screen!=SCR_UPDATE){psOpen();sn=0;sp=0;}}
  int openQuick=!modal&&!psActive()&&pressed&PSP_CTRL_START&&screen!=SCR_USB&&screen!=SCR_UPDATE&&screen!=SCR_VIEWER;
  if(openQuick){sn=0;sp=0;}
  switch(screen){
   case SCR_HOME:homeFrame(sn,sp);break;case SCR_GAMES:gamesFrame(sn,sp);break;case SCR_FILES:filesFrame(sn,sp);break;
   case SCR_TEXT:textFrame(sn,sp);break;case SCR_MUSIC:musicFrame(sn,sp);break;case SCR_VIDEOS:videosFrame(sn,sp);break;
   case SCR_PHOTOS:photosFrame(sn,sp);break;case SCR_VIEWER:viewerFrame(sn,sp);break;case SCR_SETTINGS:settingsFrame(sn,sp);break;
   case SCR_ABOUT:aboutFrame(sn,sp);break;case SCR_USB:usbFrame(sn,sp);break;case SCR_UPDATE:updateFrame(sn,sp);break;case SCR_POWER:powerFrame(sn,sp);break;
   case SCR_STATS:statsFrame(sn,sp);break;case SCR_BACKUP:backupFrame(sn,sp);break;
  }
  if(openQuick){quickOpen();sfx(SFX_OK);}
  if(quickActive())quickFrame(wasQuick&&!wasDlg?nav:0,wasQuick&&!wasDlg?pressed:0);
  if(psActive())psFrame(wasPs&&!wasDlg?nav:0,wasPs&&!wasDlg?pressed:0);
  if(sheetActive())sheetFrame(wasSheet?nav:0,wasSheet?pressed:0);
  if(dlgActive())dlgFrame(wasDlg?nav:0,wasDlg?pressed:0);
  if(pendingLaunch>=0)loadingDraw(pendingLaunch,(nowUs-pendingT0)/1000);
  else{toastDraw();volumeFrame(kb,psActive());}
  // SELECT: a small meter, for checking smoothness on the PSP (frames per second, and how much of a frame we use).
  if(pressed&PSP_CTRL_SELECT&&!modal){showFps^=1;stateSet("fps",showFps);}
  if(showFps){char s[48];snprintf(s,sizeof s,"%d fps  %u.%u ms",fps,busy/1000,busy/100%10);
   rrect(160,5,160,20,10,RGBA(0,0,0,200));text(F_META,240,5,20,s,C_AMBER,1,0);}
  dbgBadge();
  gfxEnd();
  {static int said;static unsigned home;
   if(!said){said=1;bootMark("the rest");home=msNow()-bootT0;}
   // The free space is counted once Home has its pictures and nobody is doing anything: the card is busy meanwhile.
   static unsigned quiet;if(!quiet||pad.Buttons||modal||cardLocked||pendingLaunch>=0||musicPlaying()||screen!=SCR_HOME)quiet=nowUs|1;
   if(said==1&&nowUs-quiet>=2500000u){said=2;sysFreeStart();}
   if(said==2&&sysFreeMs()&&!cardLocked){said=3;char l[400];
    if(!st.freeErr)stateSet("freemb",(int)(st.freeBytes>>20));
    snprintf(l,sizeof l,"boot: started at %u ms, home at +%u%s, later free space %u",bootT0,home,bootLog,sysFreeMs());logLine(l);}}
  if(gfxBusyUs>busyMax)busyMax=gfxBusyUs;
  frames++;if(nowUs-fpsT0>=1000000){fps=frames;frames=0;fpsT0=nowUs;busy=busyMax;busyMax=0;}
  artFrame();imgFrame();dbgFrame(realPressed,fps);usbAfterFrame(backupBusy()||pendingLaunch>=0||dlgActive()||sheetActive()||quickActive()||psActive()||oskBusy());
  if(pendingLaunch>=0){
   unsigned ms=(nowUs-pendingT0)/1000;int e=pendingLaunch;
   int artIn=artGet(e,ART_PIC1,9)||artMissing(e,ART_PIC1);
   if(ms>=LOADING_MAX_MS||(ms>=LOADING_MIN_MS&&artIn)){doLaunch(e);pendingLaunch=-1;}
  }
  // Remember the last song played (its cover is the Music tile next time).
  {static int lastCur=-1;int c=musicCur();
   if(c!=lastCur){lastCur=c;if(c>=0){unsigned h=2166136261u;for(const char*p=tracks[c].path;*p;p++)h=(h^(unsigned char)*p)*16777619u;stateSet("song",h&0x7FFFFFFF);}}}
 }
 chargeStop();homePopup(1);powerRelease(1);
 sceKernelExitGame();
 return 0;
}
