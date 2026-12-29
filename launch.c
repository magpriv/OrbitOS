// Launch through ARK-4's SystemControl, the same calls arkMenu makes (ARK-4 source, Aug 2026):
//   homebrew  extras/menus/arkMenu/src/eboot.cpp  Eboot::executeHomebrew
//   PSN/minis                                     Eboot::executePSN
//   PS1                                           Eboot::executePOPS
//   ISO/CSO   extras/menus/arkMenu/src/iso.cpp    Iso::executeISO (+ Iso::getShortName)
#include "lang.h"
#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <psploadexec_kernel.h>
#include <pspumd.h>
#include <string.h>
#include <stdio.h>
#include "vendor/ark/ark_api.h"
#include "arkcfg.h"
#include "scan.h"
#include "launch.h"

// Apitypes (arkMenu include/entry.h). All of Sam's games are on ms0:, so the _GO (ef0:) variants are not used.
#define HOMEBREW_RUNLEVEL 0x141
#define ISO_RUNLEVEL 0x123
#define ISO_PBOOT_RUNLEVEL 0x124
#define POPS_RUNLEVEL 0x144
// Boot config index (arkMenu include/entry.h; systemctrl_se.h MODE_*).
#define PSN_DRIVER 0  // NP9660
#define ISO_DRIVER (arkVer==5?4:3)  // Inferno: ARK-5 counts one more driver before it
#define UMD_EBOOT_BIN "disc0:/PSP_GAME/SYSDIR/EBOOT.BIN"

typedef struct{SceSize size;char s_name[16];char l_name[1024];}MsPrivateDirent; // systemctrl.h pspMsPrivateDirent

char logPath[256]="ms0:/PSP/GAME/OrbitOS/LAUNCH.TXT";

int cardLocked;static char held[12288];static int nHeld;
void stateFlush(void);
void cardLock(int on){
 cardLocked=on;if(on)return;
 for(int i=0;nHeld&&i<10;i++){
  SceUID fd=sceIoOpen(logPath,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_APPEND,0777);
  if(fd>=0){sceIoWrite(fd,held,nHeld);sceIoClose(fd);nHeld=0;}else sceKernelDelayThread(50000);}
 stateFlush();
}
void logTrim(void){
 SceIoStat s;char o[260];if(sceIoGetstat(logPath,&s)<0||s.st_size<128*1024)return;
 snprintf(o,sizeof o,"%s",logPath);char*d=strrchr(o,'.');if(!d)return;strcpy(d,".OLD");
 sceIoRemove(o);sceIoRename(logPath,o);
}
void logLine(const char*s){
 if(cardLocked){int l=strlen(s);if(nHeld+l+3<(int)sizeof held){memcpy(held+nHeld,s,l);nHeld+=l;held[nHeld++]='\r';held[nHeld++]='\n';}return;}
 SceUID fd=sceIoOpen(logPath,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_APPEND,0777);
 if(fd<0)return;
 sceIoWrite(fd,s,strlen(s));sceIoWrite(fd,"\r\n",2);
 sceIoClose(fd);
}

static int isEmulator,arkVer;
int arkCheck(char*msg,int n){
 ARKConfig cfg;arkVer=arkConfig(&cfg);
 isEmulator=!strncmp(cfg.exploit_id,"PPSSPP",6);
 int ver=sctrlHENGetVersion();
 if(cfg.magic!=ARK_CONFIG_MAGIC){
  snprintf(msg,n,"ARK not found (magic 0x%08X, HEN 0x%08X)",(unsigned)cfg.magic,(unsigned)ver);
  return ARKERR_NOT_FOUND;
 }
 snprintf(msg,n,"ARK-%d %s, %s, HEN 0x%X",arkVer,cfg.exploit_id,IS_PSP((&cfg))?"PSP":"other",(unsigned)ver);
 return 0;
}

// On a real PSP, ARK boots ISOs by their 8.3 short name when the long name isn't plain (arkMenu does the same).
static void shortName(const char*path,char*out,int n){
 strncpy(out,path,n-1);out[n-1]=0;
 const char*slash=strrchr(path,'/');if(!slash)return;
 char parent[256];int pl=slash-path;if(pl>=(int)sizeof parent)return;
 memcpy(parent,path,pl);parent[pl]=0;
 static MsPrivateDirent pri;SceIoDirent de;
 SceUID d=sceIoDopen(parent);if(d<0)return;
 while(1){
  memset(&de,0,sizeof de);memset(&pri,0,sizeof pri);
  pri.size=sizeof pri;de.d_private=(void*)&pri;
  if(sceIoDread(d,&de)<=0)break;
  if(!strcmp(de.d_name,slash+1)){
   if(pri.s_name[0]){
    char sp[256];SceIoStat st;
    snprintf(sp,sizeof sp,"%s/%s",parent,pri.s_name);
    if(sceIoGetstat(sp,&st)>=0){strncpy(out,sp,n-1);out[n-1]=0;}
   }
   break;
  }
 }
 sceIoDclose(d);
}

int launchSelf(const char*p){
 struct SceKernelLoadExecVSHParam param;memset(&param,0,sizeof param);static char path[256];strncpy(path,p,sizeof path-1);
 param.size=sizeof param;param.args=strlen(path)+1;param.argp=path;param.key="game";
 return sctrlKernelLoadExecVSHWithApitype(HOMEBREW_RUNLEVEL,path,&param);
}
int launchEntry(const Entry*e,char*msg,int n){
 char line[400];
 if(e->blocked){snprintf(msg,n,"Locked: ARK tool or this app (0x4C540002)");return ARKERR_BLOCKED;}
 int r=arkCheck(msg,n);
 snprintf(line,sizeof line,"check: %s",msg);logLine(line);
 if(r)return r;
 // Cheap checks first, so a bad file shows a code instead of a crash.
 {SceIoStat fs;if(sceIoGetstat(e->path,&fs)<0){snprintf(msg,n,T("File not found: %s"),e->path);return ARKERR_NO_FILE;}}
 if(e->type<=T_PS1){
  unsigned char h[40];unsigned size=0,elf=0;SceUID fd=sceIoOpen(e->path,PSP_O_RDONLY,0);
  if(fd>=0){size=sceIoLseek32(fd,0,PSP_SEEK_END);sceIoLseek32(fd,0,PSP_SEEK_SET);
   if(sceIoRead(fd,h,40)==40)elf=h[32]|h[33]<<8|h[34]<<16|(unsigned)h[35]<<24;sceIoClose(fd);}
  if(!elf||elf>=size){snprintf(msg,n,"Not launched: EBOOT has no program data (0x%08X)",ARKERR_NO_PROGRAM);return ARKERR_NO_PROGRAM;}
 }
 // PPSSPP emulates ARK's API (exploit id "PPSSPP") but can't boot PS1 or ISO this way, and a failed
 // LoadExec there stops the emulator. Only homebrew is tried in the emulator.
 if(isEmulator&&e->type!=T_HOMEBREW){snprintf(msg,n,"Emulator: %s launches on the real PSP only (0x%08X)",typeName[e->type],ARKERR_EMULATOR);return ARKERR_EMULATOR;}

 struct SceKernelLoadExecVSHParam param;memset(&param,0,sizeof param);
 static char path[256],argp[256];
 strncpy(path,e->path,sizeof path-1);
 int apitype;
 switch(e->type){
 case T_HOMEBREW:
  apitype=HOMEBREW_RUNLEVEL;
  strcpy(argp,path);
  param.args=strlen(argp)+1;param.argp=argp;param.key="game";
  break;
 case T_PSN:{
  // arkMenu: NP9660 driver, no UMD file, boot disc0 EBOOT.BIN (or the PBOOT.PBP update beside it).
  apitype=ISO_RUNLEVEL;
  strcpy(argp,UMD_EBOOT_BIN);
  char pboot[256];strcpy(pboot,path);char*sl=strrchr(pboot,'/');strcpy(sl+1,"PBOOT.PBP");
  SceIoStat st;
  if(sceIoGetstat(pboot,&st)>=0){apitype=ISO_PBOOT_RUNLEVEL;strcpy(argp,pboot);}
  param.args=strlen(argp)+1;param.argp=argp;param.key="umdemu";
  sctrlSESetBootConfFileIndex(PSN_DRIVER);
  sctrlSESetUmdFile((char*)"");
  break;}
 case T_PS1:
  apitype=POPS_RUNLEVEL;
  strcpy(argp,path);
  param.args=strlen(argp)+1;param.argp=argp;param.key="pops";
  break;
 case T_ISO:case T_CSO:
  // arkMenu: Inferno driver, disc type game, the image as the UMD file, boot disc0 EBOOT.BIN.
  // (arkMenu also boots EBOOT.OLD for Prometheus-patched ISOs and an installed PBOOT.PBP; not handled in M0.)
  apitype=ISO_RUNLEVEL;
  shortName(e->path,path,sizeof path);
  strcpy(argp,UMD_EBOOT_BIN);
  param.size=sizeof param;param.args=strlen(argp)+1;param.argp=argp;param.key="umdemu";
  sctrlSESetDiscType(PSP_UMD_TYPE_GAME);
  sctrlSESetBootConfFileIndex(ISO_DRIVER);
  sctrlSESetUmdFile(path);
  break;
 default:
  snprintf(msg,n,"Unknown EBOOT type, not launched");return ARKERR_UNKNOWN_TYPE;
 }
 snprintf(line,sizeof line,"launch: type=%d apitype=0x%X key=%s file=%s argp=%s",e->type,apitype,param.key,path,(char*)param.argp);
 logLine(line);
 r=sctrlKernelLoadExecVSHWithApitype(apitype,path,&param);
 // Only reached if the launch failed.
 snprintf(msg,n,T("Launch failed: 0x%08X (apitype 0x%X)"),(unsigned)r,apitype);
 snprintf(line,sizeof line,"result: 0x%08X",(unsigned)r);logLine(line);
 return r?r:ARKERR_RETURNED;
}
