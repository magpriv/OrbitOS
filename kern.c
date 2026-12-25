#include <pspkernel.h>
#include <pspctrl.h>
#include <pspimpose.h>
#include <psppower.h>
#include <pspusb.h>
#include <kubridge.h>
#include <string.h>
#include <stdio.h>
#include "kern.h"
#include "launch.h"
#include "sys.h"

unsigned sctrlHENFindFunction(const char*mod,const char*lib,unsigned nid);
int chargeOn=1;

static int homeOurs;static void*fPopup,*fPeek,*fGet,*fSet,*fChgOn,*fChgOff,*fActCharge,*fBriGet,*fBriSet;
static void*find(const char*mod,const char*lib,unsigned nid){
 unsigned a=sctrlHENFindFunction(mod,lib,nid);
 // A kernel address (0x88......). Errors (0x8002....) and 0 are not one.
 return (a>>24)==0x88&&!(a&3)?(void*)a:NULL;
}
static int kcall(void*f,unsigned a,unsigned b,int*ret){
 if(!f)return -1;
 struct KernelCallArg k;memset(&k,0,sizeof k);k.arg1=a;k.arg2=b;
 int r=kuKernelCall(f,&k);if(r<0)return r;
 if(ret)*ret=(int)k.ret1;
 return 0;
}
#ifdef SELFTEST
static int tVol=14;static unsigned testButtons(void){return 0;}
#endif
void kernInit(void){
 fPeek=find("sceController_Service","sceCtrl_driver",0x3A622550);
 fGet=find("sceImpose_Driver","sceImpose_driver",0xDC3BECFF);
 fSet=find("sceImpose_Driver","sceImpose_driver",0x3C318569);
 fPopup=find("sceImpose_Driver","sceImpose_driver",0xC08C41EF);
 fChgOn=find("scePower_Service","scePower_driver",0x733F973B);
  if(!fChgOn)fChgOn=find("scePower_Service","scePower_driver",0x72D1B53A);  // its name on 6.60 and later
  fChgOff=find("scePower_Service","scePower_driver",0x90285886);if(!fChgOff)fChgOff=find("scePower_Service","scePower_driver",0x7EAA4247);
 fBriGet=find("sceDisplay_Service","sceDisplay_driver",0x31C4BAA8);if(!fBriGet)fBriGet=find("sceDisplay_Service","sceDisplay_driver",0x0043973F);
 fBriSet=find("sceDisplay_Service","sceDisplay_driver",0x9E3C6DC6);if(!fBriSet)fBriSet=find("sceDisplay_Service","sceDisplay_driver",0x60112E07);
 fActCharge=find("sceUSB_Driver","sceUsb_driver",0xE20B23A6);
 char l[160];snprintf(l,sizeof l,"kernel: pad %p volume %p/%p charge %p/%p usb %p light %p/%p",fPeek,fGet,fSet,fChgOn,fChgOff,fActCharge,fBriGet,fBriSet);logLine(l);
}
int kernPadOk(void){
#ifdef SELFTEST
 return 1;
#endif
 return fPeek!=NULL&&homeOurs;
}
unsigned kernButtons(void){
#ifdef SELFTEST
 return testButtons();
#endif
 static SceCtrlData p __attribute__((aligned(64)));memset(&p,0,sizeof p);
 if(kcall(fPeek,(unsigned)&p,1,NULL)<0)return 0;
 return p.Buttons&(KBTN_HOME|KBTN_VOLUP|KBTN_VOLDOWN);
}
int kernVolume(void){
#ifdef SELFTEST
 return tVol;
#endif
 int v;return kcall(fGet,1,0,&v)<0?-1:v;
}
int kernMuted(void){int v;return kcall(fGet,8,0,&v)<0?0:v>0;}
void kernVolumeSet(int v){
 if(v<0)v=0;if(v>VOL_MAX)v=VOL_MAX;
#ifdef SELFTEST
 tVol=v;return;
#endif
 kcall(fSet,1,v,NULL);
}
#ifdef SELFTEST
static int tBri=90;
#endif
int kernBright(void){
#ifdef SELFTEST
 return tBri;
#endif
 static int v[2] __attribute__((aligned(64)));v[0]=-1;
 return kcall(fBriGet,(unsigned)&v[0],(unsigned)&v[1],NULL)<0?-1:v[0];
}
void kernBrightSet(int v){
#ifdef SELFTEST
 tBri=v;return;
#endif
 kcall(fBriSet,v,0,NULL);
}
// The processor speed. With ARK's "overclock" on, ARK turns every public "set the clock" function into one that does
// nothing (only its first two instructions are replaced), so what they all lead to is called instead. It is found by
// reading, never changing, two of them: both must jump to the same place. Otherwise the public one is used.
void kernClock(int mhz){
 static void*f;static int looked;int r=-1;
 if(!looked){
  looked=1;unsigned to[2]={0,0};static const unsigned nid[2]={0x545A7F3C,0xA4E93389};
  for(int k=0;k<2;k++){unsigned*a=find("scePower_Service","scePower",nid[k]);
   for(int i=2;a&&i<7&&!to[k];i++){unsigned op=kuKernelPeekw(a+i);if(op>>26==3)to[k]=0x80000000|(op&0x3FFFFFF)<<2;}}
  if(to[0]&&to[0]==to[1]&&to[0]>>24==0x88)f=(void*)to[0];
  char l[80];snprintf(l,sizeof l,"kernel: clock %08X %08X",to[0],to[1]);logLine(l);
 }
 if(f){struct KernelCallArg k;memset(&k,0,sizeof k);k.arg1=k.arg2=mhz;k.arg3=mhz/2;if(kuKernelCall(f,&k)>=0)r=(int)k.ret1;}
 if(r<0)r=scePowerSetClockFrequency(mhz,mhz,mhz/2);
 if(r<0){char l[80];snprintf(l,sizeof l,"clock %d: 0x%08X",mhz,(unsigned)r);logLine(l);}
}
void homePopup(int sony){
 if(!fPeek)return;
 int r=sceImposeSetHomePopup(sony);
 if(r<0&&fPopup){int k=-1;if(kcall(fPopup,sony,0,&k)==0)r=k;}
 homeOurs=!sony&&r>=0;   // if Sony's question can't be switched off, it stays and our panel doesn't open
 static int said;if(r<0&&!said){said=1;char l[64];snprintf(l,sizeof l,"home popup %d: 0x%08X",sony,(unsigned)r);logLine(l);}
}

int cardCacheDrop(void){
 static void*f;static int looked;
 if(!looked){looked=1;f=find("sceIOFileManager","IoFileMgrForKernel",0x54F5FB11);if(!f)logLine("card cache: kernel call not found");}
 if(f){struct KernelCallArg k;memset(&k,0,sizeof k);k.arg1=(unsigned)"fatms0:";k.arg2=0x0240D81E;
  int r=kuKernelCall(f,&k);if(r>=0)return (int)k.ret1;}
 return sceIoDevctl("fatms0:",0x0240D81E,NULL,0,NULL,0);
}

// ---- USB charging ----
// ARK's "usbcharge" setting switches the battery charger on by itself every few seconds, but a computer only gives
// real power to a device that has introduced itself on the USB bus, and Sony's menu does that while Capsule didn't.
// So: ask for the charger, and if the battery still isn't charging, bring the bus up. No storage driver is started
// here, so the memory stick is never offered to the computer by this.
// Asking again does nothing while the PSP believes USB charging is already on (scePowerBatteryEnableUsbCharging only
// acts on a change), and with ARK's "usbcharge" the USB driver's own request is switched off. So when the battery isn't
// charging: off, a pause, on again, and give it time. This runs in USB mode too.
static int busUp;static unsigned lastAsk,firstAsk,lastSay;static int logged,offPhase;
static void note(const char*what,int r){
 char l[220];snprintf(l,sizeof l,"charge: %s 0x%08X, usb state 0x%X, charging %d, battery %d%%, %d mA, %d mV, %d of %d mAh, external power %d, at %u s",what,(unsigned)r,(unsigned)sceUsbGetState(),scePowerIsBatteryCharging(),scePowerGetBatteryLifePercent(),scePowerGetBatteryElec(),scePowerGetBatteryVolt(),scePowerGetBatteryRemainCapacity(),scePowerGetBatteryFullCapacity(),scePowerIsPowerOnline(),sceKernelGetSystemTimeLow()/1000000u);logLine(l);
}
int usbActivateCharging(int pid){
 int r=-1;
 if(chargeOn&&fActCharge&&kcall(fActCharge,pid,1,&r)==0&&r>=0){note("USB mode with charging",r);return r;}
 return sceUsbActivate(pid);
}
void chargeStop(void){
 lastAsk=firstAsk=0;offPhase=0;
 if(!busUp)return;
 sceUsbDeactivate(0x1c8);sceUsbStop(PSP_USBBUS_DRIVERNAME,0,0);busUp=0;
 logLine("charge: usb port released");
}
// usbMode: the USB port is in use for the memory stick, so only the charger is ours to touch.
void chargeTick(int usbMode){
 if(!fChgOn)return;
 int r=0;
 if(!chargeOn){static int off;if(st.charging&&!off){off=1;kcall(fChgOff,0,0,&r);}else if(!st.charging)off=0;if(!usbMode)chargeStop();return;}
 if(!st.hasBatt)return;
 unsigned now=sceKernelGetSystemTimeLow();
 static int was=-1;if(st.charging!=was){if(was>=0){note(st.charging?"started":"stopped",0);logged=0;}was=st.charging;}
 static int said;if(said<60&&now-lastSay>=60000000u){lastSay=now;said++;note("now",0);}
 if(st.charging||st.batt>=99){offPhase=0;lastAsk=0;return;}
 if(!firstAsk)firstAsk=now|1;
 if(lastAsk&&now-lastAsk<(offPhase?4000000u:20000000u))return;
 int again=lastAsk&&!offPhase;lastAsk=now|1;
 if(again&&fChgOff){offPhase=1;kcall(fChgOff,0,0,&r);if(logged<8){logged++;note("charger off for a moment",r);}return;}
 offPhase=0;kcall(fChgOn,1,0,&r);
 if(logged<8){logged++;note("asked for the charger",r);}
 if(!usbMode&&!busUp&&now-firstAsk>=14000000u){
  int s=sceUsbStart(PSP_USBBUS_DRIVERNAME,0,0),a=-1;
  if(s>=0||s==(int)0x80243001){busUp=1;if(fActCharge)kcall(fActCharge,0x1c8,1,&a);else a=sceUsbActivate(0x1c8);}
  note("usb port start",s);note("usb port on",a);
 }
}
