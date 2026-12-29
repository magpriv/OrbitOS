// Quick menu (06c, redrawn in v4): START from any screen. A flat panel slides in from the left over the
// dimmed screen: play the last game, Home, music, USB mode, CPU speed, sleep, power off.
#include <pspkernel.h>
#include <pspctrl.h>
#include <psppower.h>
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "power.h"
#include "ui.h"
#include "sys.h"
#include "state.h"
#include "music.h"
#include "build/font.h"

enum{Q_PLAY,Q_HOME,Q_MUSIC,Q_USB,Q_CPU,Q_SONY,Q_SLEEP,Q_OFF,QN};
static int on,focus,closing;static unsigned t0;static Anim slide,rowY;
static int items[QN],n;
static void build(void){
 n=0;
 if(lastGame()>=0)items[n++]=Q_PLAY;
 items[n++]=Q_HOME;
 if(musicCur()>=0||nTracks)items[n++]=Q_MUSIC;
 items[n++]=Q_USB;items[n++]=Q_CPU;items[n++]=Q_SONY;items[n++]=Q_SLEEP;items[n++]=Q_OFF;
}
#define QTOP 57
#define QH 22   // eight rows since M4.1 (Sony's menu)
static int rowTop(int i){int y=QTOP+i*QH;if(items[i]>=Q_USB)y+=6;if(items[i]>=Q_SLEEP)y+=6;return y;}
void quickOpen(void){on=1;closing=0;t0=nowUs;build();focus=0;animSet(&slide,0);animTo(&slide,1,160);animSet(&rowY,rowTop(0));}
int quickActive(void){return on;}
static void close(void){closing=1;animTo(&slide,0,120);}
static void offChosen(int b){if(b==0)scePowerRequestStandby();}
static void act(int dir){
 switch(items[focus]){
  case Q_PLAY:if(!dir){on=0;launchGame(lastGame());}break;
  case Q_HOME:if(!dir){on=0;go(SCR_HOME);}break;
  case Q_MUSIC:if(!dir)musicToggle();break;
  case Q_USB:if(!dir){on=0;usbEnter(screen==SCR_USB?SCR_HOME:screen);}break;
  case Q_CPU:cpuMhz=dir>0?333:dir<0?222:(cpuMhz==333?222:333);stateSet("cpu",cpuMhz);powerApply();break;
  case Q_SONY:if(!dir)sonyMenuAsk(NULL,NULL,0);break;
  case Q_SLEEP:if(!dir){on=0;scePowerRequestSuspend();}break;
  case Q_OFF:if(!dir)dlgOpen(T("Turn the PSP off?"),T("Your settings are already saved."),T("Power off"),T("Cancel"),1,1,offChosen);break;
 }
}
void quickFrame(int nav,unsigned pressed){
 if(!on)return;
 if(!closing&&!dlgActive()){
  if(nav&NAV_UP&&focus>0){focus--;sfx(SFX_MOVE);animTo(&rowY,rowTop(focus),FOCUS_MS);}
  if(nav&NAV_DOWN&&focus<n-1){focus++;sfx(SFX_MOVE);animTo(&rowY,rowTop(focus),FOCUS_MS);}
  if(nav&(NAV_LEFT|NAV_RIGHT)&&items[focus]==Q_CPU){act(nav&NAV_RIGHT?1:-1);sfx(SFX_MOVE);}
  if(pressed&PSP_CTRL_CROSS){sfx(SFX_OK);act(0);if(!on)return;}
  else if(pressed&(PSP_CTRL_CIRCLE|PSP_CTRL_START)){sfx(SFX_BACK);close();}
 }
 float a=animVal(&slide);
 if(closing&&a<=0.001f){on=0;return;}
 rect(0,0,SCR_W,SCR_H,RGBA(9,11,15,(int)(150*a)));
 int w=208,x=(int)(-w*(1-a));
 rect(x,0,w,SCR_H,C_SURF);
 rect(x+w,0,1,SCR_H,RGB(34,37,43));
 // header: name and clock; battery and Wi-Fi
 text(F_NAME,x+16,12,18,WORDMARK,C_INK,0,0);
 char s[64];
 if(clock12)snprintf(s,sizeof s,"%d:%02d %s",(st.t.hour+11)%12+1,st.t.minute,st.t.hour<12?"am":"pm");else snprintf(s,sizeof s,"%02d:%02d",st.t.hour,st.t.minute);
 text(F_NAME,x+w-16,12,18,s,C_INK,2,0);
 if(st.hasBatt)snprintf(s,sizeof s,st.charging?T("%d%% \xc2\xb7 charging"):"%d%%",st.batt);else strcpy(s,T("No battery"));
 text(F_META,x+16,32,14,s,C_SEC,0,0);
 text(F_META,x+w-16,32,14,st.wlanOn?T("Wi-Fi on"):T("Wi-Fi off"),C_SEC,2,0);
 rect(x+16,51,w-32,1,RGB(42,45,52));
 int by=(int)(animVal(&rowY)+.5f);
 for(int f=0;f<2;f++){if(f&&!focusBar(x+8,by,w-16,21,7,0,SCR_H))break;
 for(int i=0;i<n;i++){
  int y=rowTop(i);if(f&&(y>=by+21||y+21<=by))continue;
  if(!f&&i>0&&(items[i]==Q_USB||items[i]==Q_SLEEP))rect(x+16,rowTop(i)-3,w-32,1,RGB(42,45,52));
  unsigned ink=f?C_DARK:(items[i]==Q_OFF?RGB(255,138,138):C_INK),sec=f?RGB(70,74,82):C_SEC;
  char l[200];const char*v="";int ic=0;
  switch(items[i]){
   case Q_PLAY:snprintf(l,sizeof l,T("Play %s"),entries[lastGame()].title);ic=IC_GAMECONTROLLER_12;break;
   case Q_HOME:strcpy(l,T("Home"));ic=IC_HOUSE_13;break;
   case Q_MUSIC:strcpy(l,musicPlaying()?T("Pause music"):T("Play music"));ic=IC_MUSICNOTES_13;break;
   case Q_USB:strcpy(l,T("USB mode"));ic=IC_USB_13;break;
   case Q_CPU:strcpy(l,T("CPU speed"));v=cpuMhz==333?"333 MHz":"222 MHz";ic=IC_CPU_13;break;
   case Q_SONY:strcpy(l,T("Sony's menu"));ic=IC_SIGNOUT_13;break;
   case Q_SLEEP:strcpy(l,T("Sleep"));ic=IC_MOON_13;break;
   case Q_OFF:strcpy(l,T("Power off"));ic=IC_POWER_13;break;
  }
  icon(ic,x+18+(13-iconW(ic))/2,y+11-iconH(ic)/2,f?C_DARK:items[i]==Q_OFF?RGB(255,138,138):RGB(200,203,210));
  text(F_ROW,x+40,y+2,18,l,ink,0,v[0]?110:w-56);
  if(v[0])text(F_ROW,x+w-18,y+2,18,v,sec,2,0);
 }}
 gfxClip(0,0,SCR_W,SCR_H);
 // hints
 int hy=248;btnGlyph('x',x+16,hy+2,13,RGBA(255,255,255,31),C_PS_X);
 int hx=x+16+13+5;hx+=text(F_HINT,hx,hy,16,T("Choose"),C_SEC,0,0)+12;
 int kw=textW(F_KEY,"START")+10;rrect(hx,hy+1,kw,14,4,RGBA(255,255,255,36));text(F_KEY,hx+5,hy+2,12,"START",C_SEC,0,0);
 text(F_HINT,hx+kw+5,hy,16,T("Close"),C_SEC,0,0);
}
