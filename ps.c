// The volume bar (drops in from the top when the volume changes, leaves by itself) and the HOME panel: what the
// PS button opens in place of Sony's "quit the game?" question, drawn like the rest of Capsule.
#include <pspkernel.h>
#include <pspctrl.h>
#include <psppower.h>
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "ui.h"
#include "sys.h"
#include "kern.h"
#include "music.h"
#include "state.h"
#include "power.h"
#include "build/font.h"

// ---- volume bar ----
#define VOL_SHOW_US 1600000u
static int vol=-1,volMuted,volUp;static unsigned volT0;static Anim volY;
static void slider(int x,int y,int w,int v,unsigned back,unsigned fill){
 rrect(x,y,w,6,3,back);
 int f=w*v/VOL_MAX;if(v>0&&f<6)f=6;
 if(f)rrect(x,y,f,6,3,fill);
}
void volumeFrame(unsigned kb,int hidden){
 static int tick;
 if(vol<0||kb&(KBTN_VOLUP|KBTN_VOLDOWN)||++tick%8==0){
  int v=kernVolume(),m=kernMuted();
  if(v>VOL_MAX)v=VOL_MAX;
  if(vol>=0&&v>=0&&(v!=vol||m!=volMuted||kb&(KBTN_VOLUP|KBTN_VOLDOWN))){
   if(!volUp){volUp=1;animTo(&volY,1,140);}
   volT0=nowUs;
  }
  if(v>=0){vol=v;volMuted=m;}
 }
 if(vol<0)return;
 if(volUp&&nowUs-volT0>VOL_SHOW_US){volUp=0;animTo(&volY,0,180);}
 float a=animVal(&volY);
 if(a<=.001f||hidden)return;   // the HOME panel has a volume line of its own
 int w=168,h=32,x=(SCR_W-w)/2,y=(int)(-h+(h+8)*a);
 rrect(x,y,w,h,16,withAlpha(C_SURF,.96f));
 int off=volMuted||vol==0;
 icon(IC_SPEAKERHIGH_13,x+14,y+16-iconH(IC_SPEAKERHIGH_13)/2,off?C_TER:C_INK);
 slider(x+35,y+13,92,vol,C_SURF2,off?C_TER:C_AMBER);
 char s[24];if(volMuted)strcpy(s,T("Mute"));else snprintf(s,sizeof s,"%d",vol);
 text(F_STATUS,x+w-13,y+8,16,s,off?C_SEC:C_INK,2,0);
}

// ---- HOME panel ----
enum{P_HOME,P_PLAY,P_USB,P_SLEEP,P_OFF,P_SONY,PN};
static int on,closing,focus,row,items[PN],n;static Anim slide,fx;
#define TW 68
#define TG 7
static int tileX(int i){return (SCR_W-(n*TW+(n-1)*TG))/2+i*(TW+TG);}
int psActive(void){return on;}
void psOpen(void){
 n=0;items[n++]=P_HOME;if(lastGame()>=0)items[n++]=P_PLAY;
 items[n++]=P_USB;items[n++]=P_SLEEP;items[n++]=P_OFF;items[n++]=P_SONY;
 on=1;closing=0;focus=0;row=0;animSet(&slide,0);animTo(&slide,1,180);animSet(&fx,tileX(0));sfx(SFX_OK);
}
void psClose(void){if(on&&!closing){closing=1;animTo(&slide,0,130);sfx(SFX_BACK);}}
static void offChosen(int b){if(b==0)scePowerRequestStandby();}
static void act(void){
 switch(items[focus]){
  case P_HOME:on=0;go(SCR_HOME);break;
  case P_PLAY:on=0;launchGame(lastGame());break;
  case P_USB:on=0;if(screen!=SCR_USB)usbEnter(screen);break;
  case P_SLEEP:on=0;scePowerRequestSuspend();break;
  case P_OFF:dlgOpen(T("Turn the PSP off?"),T("Your settings are already saved."),T("Power off"),T("Cancel"),1,1,offChosen);break;
  case P_SONY:sonyMenuAsk(NULL,NULL,0);break;
 }
}
void psFrame(int nav,unsigned pressed){
 if(!on)return;
 if(!closing&&!dlgActive()){
  if(nav&(NAV_UP|NAV_DOWN)){int d=nav&NAV_DOWN?1:-1,r=row+d;if(r==1&&vol<0)r+=d;if(r>=0&&r<4&&r!=row){row=r;sfx(SFX_MOVE);}}
  if(row==0){
   int f=focus;if(nav&NAV_LEFT&&f>0)f--;if(nav&NAV_RIGHT&&f<n-1)f++;
   if(f!=focus){focus=f;animTo(&fx,tileX(f),FOCUS_MS);sfx(SFX_MOVE);}
   if(pressed&PSP_CTRL_CROSS){sfx(SFX_OK);act();if(!on)return;}
  }else if(row==2){
   if(pressed&PSP_CTRL_CROSS||(nav&(NAV_LEFT|NAV_RIGHT)&&!!(nav&NAV_RIGHT)!=psOn)){sfx(SFX_OK);powerToggle();}
  }else if(row==3){
   if(pressed&PSP_CTRL_CROSS||(nav&(NAV_LEFT|NAV_RIGHT)&&!!(nav&NAV_RIGHT)!=ocOn)){sfx(SFX_OK);
    if(ocToggle()<0)toast(T("Couldn't change ARK's settings. Nothing was changed."),3000);
    else toast(ocOn?T("Games will run at 333 MHz."):T("Games will run at the speed they ask for."),2500);}
  }else if(nav&(NAV_LEFT|NAV_RIGHT)){
   int v=vol+(nav&NAV_RIGHT?1:-1);
   if(v>=0&&v<=VOL_MAX){kernVolumeSet(v);vol=v;sfx(SFX_MOVE);}
  }
  if(pressed&PSP_CTRL_CIRCLE)psClose();
 }
 float a=animVal(&slide);
 if(closing&&a<=.001f){on=0;return;}
 rect(0,0,SCR_W,SCR_H,RGBA(9,11,15,(int)(165*a)));
 int h=238,y=SCR_H-(int)(h*a+.5f);
 rrect(0,y,SCR_W,h+16,16,C_SURF);
 // header: the clock, then battery and Wi-Fi in words
 char s[96];
 if(clock12)snprintf(s,sizeof s,"%d:%02d %s",(st.t.hour+11)%12+1,st.t.minute,st.t.hour<12?"am":"pm");else snprintf(s,sizeof s,"%02d:%02d",st.t.hour,st.t.minute);
 text(F_TITLE,20,y+10,28,s,C_INK,0,0);
 if(st.hasBatt)snprintf(s,sizeof s,st.charging?T("Battery %d%% \xc2\xb7 charging"):T("Battery %d%%"),st.batt<0?0:st.batt);else strcpy(s,T("No battery"));
 int bw=text(F_ROW,460,y+15,18,s,st.charging?C_AMBER:C_SEC,2,0);
 if(st.charging)icon(IC_BOLT_9,460-bw-14,y+20,C_AMBER);
 // tiles
 static const int ic[PN]={IC_PS_HOME_22,IC_GAMECONTROLLER_22,IC_PS_USB_22,IC_PS_MOON_22,IC_PS_POWER_22,IC_PS_EXIT_22};
 static const char*const lab[PN]={"Home","Play","USB mode","Sleep","Power off","Sony menu"};
 int ty=y+48,th=66;
 for(int i=0;i<n;i++)rrect(tileX(i),ty,TW,th,12,C_SURF2);
 int bx=(int)(animVal(&fx)+.5f);
 for(int f=0;f<2;f++){if(f&&(row||!focusBar(bx,ty,TW,th,12,0,SCR_H)))break;
 for(int i=0;i<n;i++){
  int k=items[i],x=tileX(i);if(f&&(x>=bx+TW||x+TW<=bx))continue;
  unsigned c=f?C_DARK:k==P_OFF?RGB(255,138,138):C_INK;
  icon(ic[k],x+(TW-iconW(ic[k]))/2,ty+13,c);
  text(F_PILL,x+TW/2,ty+44,14,lang&&k==P_USB?T("USB"):T(lab[k]),c,1,TW-6);
 }}
 gfxClip(0,0,SCR_W,SCR_H);
 // volume line
 if(vol>=0){
  int vy=ty+th+8,x=tileX(0),w=tileX(n-1)+TW-x,f=row==1,offv=volMuted||vol==0;
  if(f)rrect(x,vy,w,24,9,C_INK);
  icon(IC_SPEAKERHIGH_13,x+12,vy+12-iconH(IC_SPEAKERHIGH_13)/2,f?C_DARK:offv?C_TER:C_INK);
  slider(x+34,vy+9,w-76,vol,f?RGBA(0,0,0,40):C_SURF2,f?C_DARK:offv?C_TER:C_AMBER);
  if(volMuted)strcpy(s,T("Mute"));else snprintf(s,sizeof s,"%d",vol);
  text(F_STATUS,x+w-12,vy+4,16,s,f?C_DARK:C_INK,2,0);
 }
 // power saving line
 {int py=ty+th+36,x=tileX(0),w=tileX(n-1)+TW-x,f=row==2;
  if(f)rrect(x,py,w,24,9,C_INK);
  icon(IC_BATT_13,x+12,py+12-iconH(IC_BATT_13)/2,f?C_DARK:psOn?C_AMBER:C_INK);
  text(F_ROW,x+34,py+3,18,T("Power saving"),f?C_DARK:C_INK,0,0);
  if(ps.pct){snprintf(s,sizeof s,T("Under %d%%"),ps.pct);text(F_META,x+w-46,py+5,14,s,f?RGB(70,74,82):C_SEC,2,0);}
  uiSwitch(x+w-10,py+12,psOn);
  py+=28;f=row==3;
  if(f)rrect(x,py,w,24,9,C_INK);
  icon(IC_GAUGE_13,x+12,py+12-iconH(IC_GAUGE_13)/2,f?C_DARK:ocOn?C_AMBER:C_INK);
  text(F_ROW,x+34,py+3,18,T("Overclock"),f?C_DARK:C_INK,0,0);
  text(F_META,x+w-46,py+5,14,"333 MHz",f?RGB(70,74,82):C_SEC,2,0);
  uiSwitch(x+w-10,py+12,ocOn);}
 // hints
 int hy=y+h-24,hx=20;
 if(row==0){btnGlyph('x',hx,hy+2,13,RGBA(255,255,255,31),C_PS_X);hx+=18;
  if(items[focus]==P_PLAY){char t[200];snprintf(t,sizeof t,T("Play %s"),entries[lastGame()].title);hx+=text(F_HINT,hx,hy,16,t,C_SEC,0,300)+12;}
  else hx+=text(F_HINT,hx,hy,16,T("Choose"),C_SEC,0,0)+12;}
 else if(row>=2){btnGlyph('x',hx,hy+2,13,RGBA(255,255,255,31),C_PS_X);hx+=18;hx+=text(F_HINT,hx,hy,16,T("Change"),C_SEC,0,0)+12;}
 else{icon(IC_CARETLEFT_8,hx,hy+4,C_SEC);icon(IC_CARETRIGHT_8,hx+9,hy+4,C_SEC);hx+=22;hx+=text(F_HINT,hx,hy,16,T("Volume"),C_SEC,0,0)+12;}
 btnGlyph('o',hx,hy+2,13,RGBA(255,255,255,31),C_PS_O);text(F_HINT,hx+18,hy,16,T("Close"),C_SEC,0,0);
}
