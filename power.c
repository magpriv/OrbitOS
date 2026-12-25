#include <pspkernel.h>
#include <psppower.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "ui.h"
#include "sys.h"
#include "state.h"
#include "kern.h"
#include "launch.h"
#include "update.h"
#include "power.h"
#include "arkcfg.h"

PSave ps;int psOn,ocOn;
static int setMhz;
static void cpu(int on){
 static const int mhz[]={333,222,133};int c=cpuMhz;
 if(on&&ps.menuCpu&&mhz[ps.menuCpu]<c)c=mhz[ps.menuCpu];
 if(c!=setMhz){setMhz=c;kernClock(c);}
}
static void keep(void){stateSet("psave",ps.manual);stateSet("psmute",ps.muted);stateSet("psold",ps.old);}
void powerLoad(void){
 // The plugin writes POWER.TXT when power saving was switched inside a game: same lines as our settings.
 char p[256],b[128];int oc=-1;snprintf(p,sizeof p,"%s/POWER.TXT",appDir);
 SceUID fd=sceIoOpen(p,PSP_O_RDONLY,0);
 if(fd>=0){
  int n=sceIoRead(fd,b,sizeof b-1);sceIoClose(fd);b[n>0?n:0]=0;
  for(char*l=strtok(b,"\r\n");l;l=strtok(NULL,"\r\n")){char*e=strchr(l,'=');if(!e)continue;*e=0;
   if(!strcmp(l,"oc"))oc=atoi(e+1)==1;
   if(!strcmp(l,"psave")||!strcmp(l,"psmute")||!strcmp(l,"psold"))stateSet(l,atoi(e+1));}
  sceIoRemove(p);
 }
 // Overclock lives in ARK's own settings; "oc" in ours only tells the plugin what they said when the game started.
 ocOn=arkGet("overclock")==1;if(oc>=0&&oc!=ocOn&&arkSet("overclock",oc)==0)ocOn=oc;
 stateSet("oc",ocOn);
 ps.manual=stateGet("psave",0)==1;ps.muted=stateGet("psmute",0)==1;ps.old=stateGet("psold",-1);
 ps.pct=stateGet("pspct",PS_PCT_DEF);if(ps.pct<0||ps.pct>90)ps.pct=PS_PCT_DEF;
 ps.bright=stateGet("psbright",PS_BRIGHT_DEF);if(ps.bright<0||ps.bright>2)ps.bright=PS_BRIGHT_DEF;
 ps.menuCpu=stateGet("psmenu",PS_MENU_DEF);if(ps.menuCpu<0||ps.menuCpu>2)ps.menuCpu=PS_MENU_DEF;
 ps.gameCpu=stateGet("psgame",0)==1;
}
int ocToggle(void){int r=arkSet("overclock",!ocOn);if(r<0)return r;ocOn=!ocOn;stateSet("oc",ocOn);return 0;}
void powerApply(void){psaveBright(&ps,psOn,kernBright,kernBrightSet);cpu(psOn);keep();}
void powerTick(void){
 static int first=1;
 if(updateLocked())return;
 int m=ps.muted,on=psaveEval(&ps,psOn,st.hasBatt?st.batt:-1,st.charging>0||st.online>0);
 if(!first&&on==psOn){if((on&&psaveBright(&ps,1,kernBright,kernBrightSet))||m!=ps.muted)keep();return;}
 psOn=on;powerApply();
 char l[128];snprintf(l,sizeof l,"power saving %d: battery %d%%, brightness %d (own %d), cpu %d",on,st.batt,kernBright(),ps.old,scePowerGetCpuClockFrequency());logLine(l);
 if(on&&!ps.manual&&!first){snprintf(l,sizeof l,T("Battery under %d%%: power saving is on."),ps.pct);toast(l,3000);}
 first=0;
}
void powerToggle(void){
 psaveToggle(&ps,psOn,st.hasBatt?st.batt:-1);
 psOn=psaveEval(&ps,0,st.hasBatt?st.batt:-1,st.charging>0||st.online>0);powerApply();
}
void powerRelease(int bright){
 cpu(0);
 if(bright){psaveBright(&ps,0,kernBright,kernBrightSet);keep();}
}