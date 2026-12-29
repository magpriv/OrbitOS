// Settings (v4 shelf-settings): a plain list with hairlines, icon and label left, control right. Values persist
// in SETTINGS.TXT. Also About, and USB mode (the card mounts on the computer; ○ stops it safely).
#include <pspkernel.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspusb.h>
#include <pspusbstor.h>
#include <kubridge.h>
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "ui.h"
#include "sys.h"
#include "state.h"
#include "music.h"
#include "img.h"
#include "fs.h"
#include "art.h"
#include "launch.h"
#include "vendor/ark/ark_api.h"
#include "arkcfg.h"
#include "kern.h"
#include "debug.h"
#include "state.h"
#include "update.h"
#include "power.h"
#include "backup.h"
#include "plugin/accent.h"
#include "build/font.h"

int showFps,cpuMhz=333;
#define X(r,g,b,R,G,B) RGB(r,g,b),
static const unsigned accCol[ACC_N]={ACCENTS(X)};
#undef X
#define X(r,g,b,R,G,B) RGB(R,G,B),
static const unsigned accInk[ACC_N]={ACCENTS(X)};
#undef X
static const char*const accName[ACC_N]={"Orange","Blue","Green","Purple","Red"};
unsigned accent=RGB(255,180,84),accentInk=RGB(29,20,4);static int accI;
void accentSet(int i){if(i<0||i>=ACC_N)i=0;accI=i;accent=accCol[i];accentInk=accInk[i];}
void settingsApply(void){
 langInit();accentSet(stateGet("accent",0));
 clock12=stateGet("clock12",0);sfxOn=stateGet("sounds",1);dimLevel=stateGet("dim",1);
 showFps=stateGet("fps",0);cpuMhz=stateGet("cpu",333)==222?222:333;
 chargeOn=stateGet("charge",1);
 musicShuffle=0;musicSetRepeat(stateGet("repeat",0));
}

enum{R_LANG,R_CLOCK,R_SOUND,R_COLOR,R_DIM,R_WALL,R_CPU,R_POWER,R_SAVES,R_HOME,R_USB,R_CHARGE,R_WIFI,R_FPS,R_BOOT,R_UPDATE,R_TEST,R_ABOUT,NROWS};
static const char*const label[NROWS]={"Language","Clock","Button sounds","Colour","Background","Home picture","CPU speed","Power saving","Saved games","Home screen","USB mode","Charge over USB","Wi-Fi","Frame meter","Start-up animation","Updates","Automatic tests","About"};
static const int rowIcon[NROWS]={IC_GLOBE_13,IC_CLOCK_13,IC_SPEAKERHIGH_13,-1,IC_DROP_13,IC_IMAGE_12,IC_CPU_13,IC_BATT_13,IC_SIMCARD_12,IC_HOUSE_13,IC_USB_13,IC_BOLT_9,IC_WIFIHIGH_14,IC_GAUGE_13,IC_FILMSLATE_12,IC_CPU_13,IC_FILETEXT_12,IC_INFO_13};
static const char*const segClock[]={"24-hour","12-hour"},*const segDim[]={"Light","Medium","Dark"},*const segCpu[]={"222 MHz","333 MHz"},*const segHome[]={"Sony","" WORDMARK};
static int homeLine;   // ARK's launcher line as read when Settings opened: 1 on, 0 off, <0 unreadable
void homeSetLine(int on);
static int focus;static Anim scrollA,rowY;
#define RTOP 62
#define RH 25
static void place(int snap){
 float s=scrollA.to;
 if(focus*RH<s)s=focus*RH;if(focus*RH>s+6*RH)s=(focus-6)*RH;if(s<0)s=0;
 if(snap){animSet(&scrollA,s);animSet(&rowY,RTOP+focus*RH-s);}else{animTo(&scrollA,s,FOCUS_MS);animTo(&rowY,RTOP+focus*RH-s,FOCUS_MS);}
}
static int arkMajor=4;
void settingsEnter(void){homeLine=arkLauncherGet();{ARKConfig c;int v=arkConfig(&c);if(v)arkMajor=v;}place(1);}
static int opens(int f){return f==R_ABOUT||f==R_UPDATE||f==R_POWER||f==R_SAVES||f==R_WALL;}   // rows that lead somewhere else
static void colorChosen(int i){accentSet(i);stateSet("accent",i);}
static void wallChosen(int i){if(i==0)photosPick();else if(i==1){stateSetWall("");toast(T("Home picture removed."),2000);}}
static void langChosen(int l){langSet(l);}
static void change(int dir){
 switch(focus){
  case R_LANG:if(dir)langSet((lang+dir+LANG_N)%LANG_N);
   else{const char*o[LANG_N];for(int i=0;i<LANG_N;i++)o[i]=langName(i);sheetOpen(T("Language"),o,NULL,LANG_N,langChosen);sheetFocus(lang);}
   break;
  case R_CLOCK:clock12=dir>0?1:dir<0?0:!clock12;stateSet("clock12",clock12);break;
  case R_SOUND:sfxOn=dir>0?1:dir<0?0:!sfxOn;stateSet("sounds",sfxOn);break;
  case R_COLOR:if(dir)colorChosen((accI+dir+ACC_N)%ACC_N);else{sheetOpen("Colour",accName,accCol,ACC_N,colorChosen);sheetFocus(accI);}break;
  case R_WALL:if(!dir){static const char*const o[]={"Choose a photo","Remove"};if(stateWall()[0])sheetOpen("Home picture",o,NULL,2,wallChosen);else photosPick();}break;
  case R_SAVES:if(!dir)backupOpen(SCR_SETTINGS);break;
  case R_DIM:dimLevel+=dir?dir:1;if(!dir&&dimLevel>2)dimLevel=0;if(dimLevel<0)dimLevel=0;if(dimLevel>2)dimLevel=2;stateSet("dim",dimLevel);break;
  case R_CPU:cpuMhz=dir>0?333:dir<0?222:(cpuMhz==333?222:333);stateSet("cpu",cpuMhz);powerApply();break;
  case R_HOME:{  // which menu the PSP starts in and games quit to: ARK's launcher line
   int want=dir>0?1:dir<0?0:homeLine!=1;
   if(want==(homeLine==1))break;
   if(homeLine<0){toast(T("ARK's settings file wasn't found on the memory stick."),2500);break;}
   if(want&&!asLauncher){dlgOpen(T(WORDMARK " isn't set as the home screen"),T("That is done once from the computer.\nThen this switch turns it on and off."),T("OK"),NULL,0,0,NULL);break;}
   if(arkLauncherSet(want)<0){toast(T("Couldn't change ARK's settings. Nothing was changed."),3000);break;}
   homeLine=want;homeSetLine(want);stateSet("home",want);
   toast(want?T("Games now quit to " WORDMARK ", and the PSP starts here."):T("From the next quit or restart: Sony's menu."),3000);
   break;}
  case R_USB:usbEnter(SCR_SETTINGS);break;
  case R_CHARGE:chargeOn=dir>0?1:dir<0?0:!chargeOn;stateSet("charge",chargeOn);break;
  case R_FPS:showFps=dir>0?1:dir<0?0:!showFps;stateSet("fps",showFps);break;
  case R_BOOT:{int v=stateGet("bootanim",1);stateSet("bootanim",dir>0?1:dir<0?0:!v);break;}
  case R_TEST:stateSet("autotest",dir>0?1:dir<0?0:!dbgAuto());break;
  case R_POWER:if(!dir)go(SCR_POWER);break;
  case R_UPDATE:if(!dir)go(SCR_UPDATE);break;
  case R_ABOUT:if(!dir)screen=SCR_ABOUT;break;
  case R_WIFI:toast(T("Wi-Fi follows the switch on the side of the PSP."),1800);break;
 }
}
void settingsFrame(int nav,unsigned pressed){
 if(nav&NAV_UP&&focus>0){focus--;place(0);sfx(SFX_MOVE);}
 if(nav&NAV_DOWN&&focus<NROWS-1){focus++;place(0);sfx(SFX_MOVE);}
 if(nav&(NAV_LEFT|NAV_RIGHT)&&!opens(focus)&&focus!=R_WIFI&&focus!=R_USB){change(nav&NAV_RIGHT?1:-1);sfx(SFX_MOVE);}
 if(pressed&PSP_CTRL_CROSS){sfx(SFX_OK);change(0);if(screen!=SCR_SETTINGS)return;}
 if(pressed&PSP_CTRL_CIRCLE){sfx(SFX_BACK);go(SCR_HOME);return;}
 groundFlat();statusBar();pageTitle(T("Settings"));
 int s=(int)(animVal(&scrollA)+.5f);float fy=animVal(&rowY);
 gfxClip(0,RTOP-3,SCR_W,238);
 int by=(int)(fy+.5f);
 for(int f=0;f<2;f++){if(f&&!focusBar(12,by,456,24,8,RTOP-3,238))break;
 for(int i=0;i<NROWS;i++){
  int y=RTOP+i*RH-s;if(y>240||y<RTOP-RH||(f&&(y>=by+24||y+24<=by)))continue;
  int yc=y+12;
  unsigned ink=f?C_DARK:C_INK,sec=f?RGB(70,74,82):C_SEC;
  if(i==R_COLOR)rrect(22,yc-6,12,12,6,C_AMBER);
  else icon(rowIcon[i],21+(13-iconW(rowIcon[i]))/2,yc-iconH(rowIcon[i])/2,f?C_DARK:RGB(200,203,210));
  text(F_ROW,46,y+3,18,T(label[i]),ink,0,0);
  if(!f&&i<NROWS-1&&i!=focus&&i+1!=focus)rect(48,y+24,414,1,RGB(34,37,43));
  char v[96];
  switch(i){
   case R_LANG:{int tw=text(F_ROW,450,y+3,18,langName(lang),f?C_DARK:C_INK,2,0);
    icon(IC_CARETRIGHT_9,455,yc-5,sec);icon(IC_CARETLEFT_8,450-tw-13,yc-4,sec);break;}
   case R_COLOR:{int tw=text(F_ROW,450,y+3,18,T(accName[accI]),ink,2,0);
    icon(IC_CARETRIGHT_9,455,yc-5,sec);icon(IC_CARETLEFT_8,450-tw-13,yc-4,sec);break;}
   case R_WALL:{const char*p=strrchr(stateWall(),'/');text(F_ROW,450,y+3,18,p?p+1:T("No picture"),sec,2,180);icon(IC_CARETRIGHT_9,455,yc-5,sec);break;}
   case R_SAVES:icon(IC_CARETRIGHT_9,455,yc-5,sec);break;
   case R_CLOCK:uiSegmented(462,yc,segClock,2,clock12,f);break;
   case R_SOUND:uiSwitch(462,yc,sfxOn);break;
   case R_DIM:uiSegmented(462,yc,segDim,3,dimLevel,f);break;
   case R_CPU:uiSegmented(462,yc,segCpu,2,cpuMhz==333,f);break;
   case R_HOME:uiSegmented(462,yc,segHome,2,homeLine==1,f);break;
   case R_USB:uiSwitch(462,yc,0);break;
   case R_CHARGE:uiSwitch(462,yc,chargeOn);break;
   case R_FPS:uiSwitch(462,yc,showFps);break;
   case R_BOOT:uiSwitch(462,yc,stateGet("bootanim",1));break;
   case R_TEST:uiSwitch(462,yc,dbgAuto());break;
   case R_WIFI:text(F_ROW,462,y+3,18,st.wlanOn?T("Switch on"):T("Switch off"),sec,2,0);break;
   case R_POWER:if(psOn)strcpy(v,T("Turned on"));else if(ps.pct)snprintf(v,sizeof v,T("Under %d%%"),ps.pct);else v[0]=0;
    text(F_ROW,450,y+3,18,v,sec,2,0);icon(IC_CARETRIGHT_9,455,yc-5,sec);break;
   case R_UPDATE:icon(IC_CARETRIGHT_9,455,yc-5,sec);break;
   case R_ABOUT:snprintf(v,sizeof v,T("%s on ARK-%d"),WORDMARK " " APP_VERSION,arkMajor);text(F_ROW,450,y+3,18,v,sec,2,0);
    icon(IC_CARETRIGHT_9,455,yc-5,sec);break;
  }
 }}
 gfxClip(0,0,SCR_W,SCR_H);
 Hint h[3];int n=0;
 if(opens(focus)){h[n++]=(Hint){'x',T("Open")};}
 else if(focus==R_USB){h[n++]=(Hint){'x',T("Turn on")};}
 else if(focus==R_LANG||focus==R_COLOR){h[n++]=(Hint){'<',T("Change")};h[n++]=(Hint){'x',T("List")};}
 else if(focus!=R_WIFI){h[n++]=(Hint){'<',T("Change")};}
 h[n++]=(Hint){'o',T("Back")};
 bottomStrip(h,n);
}

// ---- Power saving ----
enum{W_NOW,W_AUTO,W_BRIGHT,W_MENU,W_GAME,NW};
static int pf;static Anim pY;
#define PTOP 64
void powerEnter(void){pf=0;animSet(&pY,PTOP);}
static int step(int v,int dir,int n){v+=dir?dir:1;return v>=n?(dir?n-1:0):v<0?0:v;}
void powerFrame(int nav,unsigned pressed){
 static const char*const lab[NW]={"Now","Turns on by itself","Screen brightness","CPU speed in menus","CPU speed in games"};
 static const char*const tip[NW]={"The PS button panel has this switch too, also inside a game.","It turns off again when you charge the PSP.","A darker screen saves battery. Your own level comes back later.","Slower uses less battery. Menus may take a little longer to load.","Heavy games may run slower. If you notice it, choose As is."};
 static const char*const sb[]={"As is","Low","Lowest"},*const sm[]={"As is","222 MHz","133 MHz"};
 static const int ics[NW]={IC_BATT_13,IC_CLOCK_13,IC_DROP_13,IC_CPU_13,IC_GAMECONTROLLER_12};
 int f0=pf;if(nav&NAV_UP&&pf>0)pf--;if(nav&NAV_DOWN&&pf<NW-1)pf++;
 if(pf!=f0){animTo(&pY,PTOP+pf*28,FOCUS_MS);sfx(SFX_MOVE);}
 int go1=pressed&PSP_CTRL_CROSS,dir=nav&NAV_RIGHT?1:nav&NAV_LEFT?-1:0;
 if(go1||dir){
  if(go1)dir=0;sfx(go1?SFX_OK:SFX_MOVE);
  switch(pf){
   case W_NOW:if(!dir||(dir>0)!=psOn)powerToggle();break;
   case W_AUTO:ps.pct=step(ps.pct/10,dir,10)*10;ps.muted=0;stateSet("pspct",ps.pct);break;   // powerTick does the rest
   case W_BRIGHT:ps.bright=step(ps.bright,dir,3);stateSet("psbright",ps.bright);if(ps.old==-2)ps.old=-1;powerApply();break;
   case W_MENU:ps.menuCpu=step(ps.menuCpu,dir,3);stateSet("psmenu",ps.menuCpu);powerApply();break;
   case W_GAME:ps.gameCpu=step(ps.gameCpu,dir,2);stateSet("psgame",ps.gameCpu);break;
  }
 }
 if(pressed&PSP_CTRL_CIRCLE){sfx(SFX_BACK);screen=SCR_SETTINGS;return;}
 groundFlat();statusBar();pageTitle(T("Power saving"));
 int by=(int)(animVal(&pY)+.5f);
 for(int f=0;f<2;f++){if(f&&!focusBar(12,by,456,26,8,0,SCR_H))break;
 for(int i=0;i<NW;i++){
  int y=PTOP+i*28,yc=y+13;if(f&&(y>=by+26||y+26<=by))continue;unsigned sec=f?RGB(70,74,82):C_SEC;char v[64];
  icon(ics[i],21+(13-iconW(ics[i]))/2,yc-iconH(ics[i])/2,f?C_DARK:RGB(200,203,210));
  text(F_ROW,46,y+4,18,T(lab[i]),f?C_DARK:C_INK,0,0);
  if(!f&&i<NW-1&&i!=pf&&i+1!=pf)rect(48,y+27,414,1,RGB(34,37,43));
  if(i==W_NOW)uiSwitch(462,yc,psOn);
  else if(i==W_AUTO){
   if(ps.pct)snprintf(v,sizeof v,T("Under %d%%"),ps.pct);else strcpy(v,T("Never"));
   int tw=text(F_ROW,450,y+4,18,v,f?C_DARK:C_INK,2,0);icon(IC_CARETRIGHT_9,455,yc-5,sec);icon(IC_CARETLEFT_8,450-tw-13,yc-4,sec);}
  else if(i==W_BRIGHT)uiSegmented(462,yc,sb,3,ps.bright,f);
  else if(i==W_MENU)uiSegmented(462,yc,sm,3,ps.menuCpu,f);
  else uiSegmented(462,yc,sm,2,ps.gameCpu,f);
 }}
 gfxClip(0,0,SCR_W,SCR_H);
 text(F_ROW,20,PTOP+NW*28+8,18,T(tip[pf]),C_SEC,0,442);
 Hint h[]={{'<',T("Change")},{'o',T("Back")}};bottomStrip(h,2);
}

// ---- About ----
void aboutFrame(int nav,unsigned pressed){
 (void)nav;
 if(pressed&PSP_CTRL_CIRCLE){sfx(SFX_BACK);screen=SCR_SETTINGS;return;}
 groundFlat();statusBar();pageTitle(T("About"));
 char v[8][160];const char*lab[8]={"Launcher","Custom firmware","System software","Memory Stick","Battery","Processor","Library",""};
 snprintf(v[0],160,WORDMARK " " APP_VERSION);
 ARKConfig c;int av=arkConfig(&c);
 int hv=sctrlHENGetVersion();
 if(av)snprintf(v[1],160,"ARK-%d (%s) \xc2\xb7 HEN %d",av,c.exploit_id,hv);else snprintf(v[1],160,"%s",T("ARK not found"));
 int dv=sceKernelDevkitVersion();snprintf(v[2],160,"%d.%d%d",dv>>24&0xF,dv>>16&0xFF,dv>>8&0xFF);
 {char a[24],b[24];fmtFree(a,sizeof a);if(storage.ready){fmtSize(b,sizeof b,storage.total);snprintf(v[3],160,T("%s free of %s"),a,b);}else snprintf(v[3],160,T("%s free"),a);}
 if(!st.hasBatt)snprintf(v[4],160,"%s",T("No battery"));
 else{int m=scePowerGetBatteryLifeTime();
  if(st.charging)snprintf(v[4],160,T("%d%% \xc2\xb7 charging"),st.batt);
  else if(m>0)snprintf(v[4],160,T("%d%% \xc2\xb7 about %d h %02d min left"),st.batt,m/60,m%60);else snprintf(v[4],160,"%d%%",st.batt);}
 snprintf(v[5],160,"%d MHz",scePowerGetCpuClockFrequency());
 snprintf(v[6],160,T("%d games \xc2\xb7 %d songs \xc2\xb7 %d photos \xc2\xb7 %d videos"),nGames,nTracks,photoCount(),videoCount());
 for(int i=0;i<7;i++){
  int y=62+i*25;
  text(F_ROW,20,y+3,18,T(lab[i]),C_INK,0,0);
  text(F_ROW,462,y+3,18,v[i],C_SEC,2,300);
  if(i<6)rect(20,y+24,442,1,RGB(34,37,43));
 }
 Hint h[]={{'o',T("Back")}};
 bottomStrip(h,1);
}

// ---- USB mode ----
static int usbBack=SCR_SETTINGS,usbOn,usbErr;static unsigned usbT0;
static const char*const kmods[]={"flash0:/kd/chkreg.prx","flash0:/kd/npdrm.prx","flash0:/kd/semawm.prx","flash0:/kd/usbstor.prx",
 "flash0:/kd/usbstormgr.prx","flash0:/kd/usbstorms.prx","flash0:/kd/usbstorboot.prx"};
static int modsLoaded;
// What the storage driver reports (card opened, ejected...). Only written to the log for now.
static SceUID evf=-1;static int evOn;static unsigned lastState,lostT0;static int wasConn;
int usbStart(void){
 sysFreeWait();
 char line[128];
 if(!modsLoaded){
  for(unsigned i=0;i<sizeof kmods/sizeof*kmods;i++){
   SceUID m=kuKernelLoadModule(kmods[i],0,NULL);int r=m,st2=0;
   if(m>=0)r=sceKernelStartModule(m,0,NULL,&st2,NULL);
   snprintf(line,sizeof line,"usb: %s load 0x%08X start 0x%08X",kmods[i],(unsigned)m,(unsigned)r);logLine(line);
  }
  modsLoaded=1;
 }
 int r=sceUsbStart(PSP_USBBUS_DRIVERNAME,0,0);
 if(r<0&&r!=(int)0x80243001){snprintf(line,sizeof line,"usb: bus start 0x%08X",(unsigned)r);logLine(line);return r;}
 r=sceUsbStart(PSP_USBSTOR_DRIVERNAME,0,0);
 if(r<0&&r!=(int)0x80243001){snprintf(line,sizeof line,"usb: stor start 0x%08X",(unsigned)r);logLine(line);sceUsbStop(PSP_USBBUS_DRIVERNAME,0,0);return r;}
 sceUsbstorBootSetCapacity(0x800000);
 if(evf<0)evf=sceKernelCreateEventFlag("usbstor",0,0,NULL);
 if(evf>=0&&!evOn){int e=sceUsbstorBootRegisterNotify(evf);evOn=e>=0;snprintf(line,sizeof line,"usb: notify 0x%08X",(unsigned)e);logLine(line);}
 lastState=0;lostT0=0;wasConn=0;
 r=usbActivateCharging(0x1c8);
 snprintf(line,sizeof line,"usb: activate 0x%08X",(unsigned)r);logLine(line);
 return r<0?r:0;
}
void usbStop(void){
 if(evOn){sceUsbstorBootUnregisterNotify(evf);evOn=0;}
 sceUsbDeactivate(0x1c8);
 sceUsbStop(PSP_USBSTOR_DRIVERNAME,0,0);
 sceUsbStop(PSP_USBBUS_DRIVERNAME,0,0);
 int r=cardCacheDrop();  // forget cached FAT data: the computer may have changed the card
 char l[64];snprintf(l,sizeof l,"usb: card cache dropped 0x%08X",(unsigned)r);logLine(l);
 // The first accesses after that are refused while the card is looked at afresh: wait until it answers.
 int e=0,first=0,n=0;for(;n<60;n++){e=sceIoDopen("ms0:/");if(e>=0){sceIoDclose(e);break;}if(!n)first=e;sceKernelDelayThread(50000);}
 snprintf(l,sizeof l,"usb: stopped, card back after %d tries (0x%08X)",n,(unsigned)first);logLine(l);
}
void usbEnter(int backTo){
 usbBack=backTo;usbT0=nowUs;
 // let go of the card first: no song, picture or art reads while the computer owns it
 musicSuspend();imgPause(1);artPause(1);chargeStop();
 stateSet("dbgback",0);cardLock(1);usbErr=usbStart();usbOn=usbErr==0;
 if(!usbOn)cardLock(0);
 if(!usbOn){imgPause(0);artPause(0);}
 screen=SCR_USB;
}
// What did the computer leave? A test runs at once and comes back to USB mode; an update opens its screen. New files
// can take a moment to show up after the session, so this looks twice a second for ten seconds.
static unsigned lookT0,lookNext;static int looking;
void usbAfterFrame(int busy){
 if(!looking)return;
 if(screen==SCR_USB||screen==SCR_UPDATE||dbgActive){looking=0;return;}
 if(busy||(int)(nowUs-lookNext)<0)return;
 SceIoStat s;char l[128];unsigned ms=(nowUs-lookT0)/1000;lookNext=nowUs+500000u;
 int t=sceIoGetstat("ms0:/ORBIT_DEBUG/TEST.TXT",&s),u=sceIoGetstat("ms0:/ORBIT_UPDATE/UPDATE.TXT",&s);
 static int lt,lu;if(ms<400||t!=lt||u!=lu){lt=t;lu=u;snprintf(l,sizeof l,"usb: after %u ms: test 0x%08X, update 0x%08X",ms,(unsigned)t,(unsigned)u);logLine(l);}
 if(t>=0&&!dbgAuto()){if(u<0){looking=0;toast(T("There is a test on the card. Automatic tests are off in Settings."),4000);return;}t=-1;}
 if(t>=0){looking=0;go(SCR_HOME);dbgStart();return;}
 if(u>=0){looking=0;go(SCR_UPDATE);return;}
 if(ms>10000){looking=0;return;}
 if(ms>1500)cardCacheDrop();
}
static void leave(void){
 if(usbOn){usbStop();usbOn=0;cardLock(0);rescanCard();}
 imgPause(0);artPause(0);
 looking=1;lookT0=lookNext=nowUs;
 go(usbBack);
}
static void stopChosen(int b){if(b==0&&screen==SCR_USB)leave();}
void usbFrame(int nav,unsigned pressed){
 (void)nav;
 int state=usbOn?sceUsbGetState():0;
 int connected=usbOn&&(state&PSP_USB_CONNECTION_ESTABLISHED);
#ifdef SELFTEST
 if(nowUs-usbT0>3000000u){leave();return;}
#endif
 if(usbOn){
  char l[80];scePowerTick(0);
  if((unsigned)state!=lastState){lastState=state;snprintf(l,sizeof l,"usb: state 0x%X at %u ms",(unsigned)state,(nowUs-usbT0)/1000);logLine(l);}
  u32 bits=0;if(evOn&&sceKernelPollEventFlag(evf,0xFFFFFFFF,PSP_EVENT_WAITOR|PSP_EVENT_WAITCLEAR,&bits)>=0&&bits){snprintf(l,sizeof l,"usb: event 0x%X at %u ms",(unsigned)bits,(nowUs-usbT0)/1000);logLine(l);}
  // The computer is gone (ejected and disconnected, or the cable was pulled): carry on by ourselves.
  if(connected){wasConn=1;lostT0=0;}else if(wasConn){if(!lostT0)lostT0=nowUs|1;else if(nowUs-lostT0>2000000u&&!dlgActive()){logLine("usb: the computer left");leave();return;}}
 }
 if(pressed&PSP_CTRL_CIRCLE){
  sfx(SFX_BACK);
  if(connected)dlgOpen(T("Stop USB mode?"),T("Eject the memory stick on the computer first,\nor files still copying may be damaged."),T("Stop"),T("Keep on"),1,0,stopChosen);
  else{leave();return;}
 }
 groundFlat();statusBar();
 int cy=96;
 rrect(240-34,cy-34,68,68,34,connected?withAlpha(C_AMBER,.14f):C_SURF);
 icon(IC_USB_34,240-17,cy-17,connected?C_AMBER:usbOn?C_INK:C_TER);
 const char*t,*b1,*b2;
 if(!usbOn){t=T("USB mode didn't start");b1=T("The PSP's USB driver said no. The code is in LAUNCH.TXT.");b2="";}
 else if(connected){t=T("Connected to computer");b1=T("Your memory stick is open on the computer.");b2=T("Eject it there, then press @ to stop.");}
 else if(state&PSP_USB_CABLE_CONNECTED){t=T("Connecting...");b1=T("The computer is opening the memory stick.");b2="";}
 else{t=T("USB mode is on");b1=T("Connect the PSP to your computer with a USB cable.");b2=T("To stop, press @.");}
 text(F_TITLE,240,cy+46,30,T(t),C_INK,1,440);
 text(F_ROW,240,cy+80,18,T(b1),C_SEC,1,440);
 if(!usbOn){char c[48];snprintf(c,sizeof c,"0x%08X",(unsigned)usbErr);text(F_ROW,240,cy+100,18,c,C_TER,1,0);}
 if(b2[0]){
  // "... then press @ to stop." with the real button glyph in place of the @
  char l1[160];snprintf(l1,sizeof l1,"%s",T(b2));char*l2=strchr(l1,'@');if(l2)*l2++=0;else l2="";
  int w1=textW(F_ROW,l1)+2,w2=textW(F_ROW,l2),x=240-(w1+15+2+w2)/2,y=cy+100;
  text(F_ROW,x,y,18,l1,C_SEC,0,0);
  btnGlyph('o',x+w1,y+2,15,RGBA(255,255,255,31),C_PS_O);
  text(F_ROW,x+w1+15+2,y,18,l2,C_SEC,0,0);
 }
 if(usbOn&&dbgAuto()){rrect(166,30,148,22,11,C_SURF);disc(181,41,3.5f,C_PS_T);text(F_PILL,246,30,22,T("Debug mode is on"),C_SEC,1,0);}
 Hint h[]={{'o',usbOn?T("Stop USB mode"):T("Back")}};
 bottomStrip(h,1);
}
