#include "lang.h"
#include <pspkernel.h>
#include <psppower.h>
#include <psprtc.h>
#include <pspwlan.h>
#include <pspiofilemgr.h>
#include <string.h>
#include <stdio.h>
#include "sys.h"

Status st;

// Same calls as M0 (src-m0/main.c), confirmed on the real PSP-3000 on 16 Dec.
void sysReadFree(void){
 struct{unsigned maxClusters,freeClusters,maxSectors,sectorSize,sectorCount;}info;
 void*p=&info;memset(&info,0,sizeof info);
 st.freeErr=sceIoDevctl("ms0:",0x02425818,&p,sizeof p,NULL,0);
 st.freeBytes=(unsigned long long)info.freeClusters*info.sectorSize*info.sectorCount;
}
static volatile int counting;static volatile unsigned countMs;
static int freeThread(SceSize a,void*b){(void)a;(void)b;
 unsigned t=sceKernelGetSystemTimeLow();sysReadFree();countMs=(sceKernelGetSystemTimeLow()-t)/1000|1;
 counting=0;sceKernelExitDeleteThread(0);return 0;}
void sysFreeStart(void){
 if(counting||countMs)return;
 counting=1;
 SceUID th=sceKernelCreateThread("free",freeThread,0x29,0x2000,PSP_THREAD_ATTR_USER,0);
 if(th<0||sceKernelStartThread(th,0,0)<0){counting=0;sysReadFree();}
}
void sysFreeGuess(unsigned mb){st.freeBytes=(unsigned long long)mb<<20;st.freeErr=!mb;}
void sysFreeWait(void){for(int i=0;counting&&i<2500;i++)sceKernelDelayThread(2000);}
unsigned sysFreeMs(void){return countMs;}
void sysReadPower(void){
 st.hasBatt=scePowerIsBatteryExist();
 st.batt=scePowerGetBatteryLifePercent();
 st.charging=scePowerIsBatteryCharging();
 st.online=scePowerIsPowerOnline();
 sceRtcGetCurrentClockLocalTime(&st.t);
 st.wlanOn=sceWlanGetSwitchState()==1;
}
unsigned sysNow(void){
 u64 tick=0;sceRtcGetCurrentTick(&tick);
 return (unsigned)((tick-62135596800000000ULL)/1000000ULL);
}
void fmtSize(char*o,int n,unsigned long long b){
 if(b>=1000ULL*1000*1000)snprintf(o,n,"%d.%d GB",(int)(b/1000000000ULL),(int)(b/100000000ULL%10));
 else if(b>=10ULL*1000*1000)snprintf(o,n,"%d MB",(int)((b+500000ULL)/1000000ULL));
 else if(b>=1000ULL*1000)snprintf(o,n,"%d.%d MB",(int)((b+50000ULL)/1000000ULL),(int)((b+50000ULL)/100000ULL%10));
 else snprintf(o,n,"%d KB",(int)((b+999)/1000));
}
void fmtFree(char*o,int n){
 if(st.freeErr)snprintf(o,n,"%s",st.freeErr<0?"?":"...");else fmtSize(o,n,st.freeBytes);
}
void fmtDuration(char*o,int n,unsigned s){
 unsigned m=s/60,h=m/60;m%=60;
 if(h)snprintf(o,n,T("%u h %u min"),h,m);else snprintf(o,n,T("%u min"),m?m:1);
}
static int localOffset(void){
 u64 u=0,l=0;sceRtcGetCurrentTick(&u);
 if(sceRtcConvertUtcToLocalTime(&u,&l)<0)return 0;
 return (int)((long long)(l-u)/1000000LL);
}
int sysDay(unsigned when){return (int)((when+localOffset())/86400);}
int sysDaysAgo(unsigned when){return sysDay(sysNow())-sysDay(when);}
void fmtWhen(char*o,int n,unsigned when){
 int d=sysDaysAgo(when);
 if(d<=0)snprintf(o,n,"%s",T("Today"));else if(d==1)snprintf(o,n,"%s",T("Yesterday"));else if(d<7)snprintf(o,n,T("%d days ago"),d);
 else{u64 t=(u64)when*1000000ULL+62135596800000000ULL,l=t;sceRtcConvertUtcToLocalTime(&t,&l);
  ScePspDateTime dt;sceRtcSetTick(&dt,&l);fmtDay(o,n,-1,dt.day,dt.month);}
}
