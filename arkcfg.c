#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include "arkcfg.h"
#include "launch.h"
#include "vendor/ark/ark_api.h"
#include <kubridge.h>

unsigned sctrlHENFindFunction(const char*mod,const char*lib,unsigned nid);

static char fTxt[160],fNew[160],fBak[160];
static char arkDir[128]="ms0:/PSP/SAVEDATA/ARK_01234";
const char*arkCfgDir(void){return arkDir;}
void arkCfgInit(const char*d){
 char dir[128];strncpy(dir,d&&d[0]?d:"ms0:/PSP/SAVEDATA/ARK_01234",sizeof dir-1);dir[sizeof dir-1]=0;
 int l=strlen(dir);if(l&&dir[l-1]=='/')dir[l-1]=0;
 strcpy(arkDir,dir);
 snprintf(fTxt,sizeof fTxt,"%s/SETTINGS.TXT",dir);snprintf(fNew,sizeof fNew,"%s/SETTINGS.NEW",dir);snprintf(fBak,sizeof fBak,"%s/SETTINGS.BAK",dir);
}
static int exists(const char*p){SceIoStat s;return sceIoGetstat(p,&s)>=0;}
void arkCfgRecover(void){
 if(!fTxt[0]||exists(fTxt))return;
 // A swap was cut short (power lost between the two renames). The old file is the safe one to bring back.
 if(exists(fBak)){int r=sceIoRename(fBak,fTxt);char l[96];snprintf(l,sizeof l,"ark settings: restored from SETTINGS.BAK (0x%08X)",(unsigned)r);logLine(l);}
 else if(exists(fNew)){int r=sceIoRename(fNew,fTxt);char l[96];snprintf(l,sizeof l,"ark settings: restored from SETTINGS.NEW (0x%08X)",(unsigned)r);logLine(l);}
}
static char*readAll(const char*p,int*len){
 SceUID fd=sceIoOpen(p,PSP_O_RDONLY,0);if(fd<0)return NULL;
 int n=sceIoLseek32(fd,0,PSP_SEEK_END);sceIoLseek32(fd,0,PSP_SEEK_SET);
 char*b=NULL;
 if(n>=0&&n<=256*1024&&(b=malloc(n+1))){if(sceIoRead(fd,b,n)!=n){free(b);b=NULL;}else b[n]=0;}
 sceIoClose(fd);*len=n;return b;
}
// Find the launcher line that applies everywhere: "always, launcher, <value>" (spaces and case free, as ARK
// reads it). Returns the value's offset and length; the last such line wins, as it does in ARK. 0 if none.
static int findValue(const char*b,int len,const char*name,int*off,int*vlen){
 int found=0,nn=strlen(name);
 for(int i=0;i<len;){
  int e=i;while(e<len&&b[e]!='\n'&&b[e]!='\r')e++;
  int p=i;
  #define SKIP while(p<e&&(b[p]==' '||b[p]=='\t'))p++
  SKIP;
  if(e-p>=6&&!strncasecmp(b+p,"always",6)){p+=6;SKIP;
   if(p<e&&b[p]==','){p++;SKIP;
    if(e-p>=nn&&!strncasecmp(b+p,name,nn)){p+=nn;SKIP;
     if(p<e&&b[p]==','){p++;SKIP;int v=p;while(p<e&&b[p]!=' '&&b[p]!='\t'&&b[p]!=',')p++;
      if(p>v){*off=v;*vlen=p-v;found=1;}}}}}
  #undef SKIP
  i=e;while(i<len&&(b[i]=='\n'||b[i]=='\r'))i++;
 }
 return found;
}
static int isOn(const char*v,int n){  // ARK: true, on, 1, enabled
 return (n==2&&!strncasecmp(v,"on",2))||(n==1&&v[0]=='1')||(n==4&&!strncasecmp(v,"true",4))||(n==7&&!strncasecmp(v,"enabled",7));
}
int arkGet(const char*name){
 int len,off,vl;char*b=readAll(fTxt,&len);if(!b)return -1;
 int r=findValue(b,len,name,&off,&vl)?isOn(b+off,vl):0;
 free(b);return r;
}
int arkSet(const char*name,int on){
 char line[160];
 arkCfgRecover();
 int len,off,vl;char*b=readAll(fTxt,&len);
 if(!b){logLine("ark settings: SETTINGS.TXT can't be read; nothing changed");return -1;}  // never made from nothing
 const char*val=on?"on":"off";int nv=strlen(val);
 int has=findValue(b,len,name,&off,&vl);
 if(has&&isOn(b+off,vl)==(on!=0)){free(b);return 0;}
 // The new file: everything before the value, the new value, everything after. No such line: one is added
 // at the end, on a line of its own, with the file's own line ending.
 int nl=0;char*o=malloc(len+80);if(!o){free(b);return -2;}
 if(has){memcpy(o,b,off);memcpy(o+off,val,nv);memcpy(o+off+nv,b+off+vl,len-off-vl);nl=len-vl+nv;}
 else{const char*eol=memchr(b,'\r',len)?"\r\n":"\n";
  memcpy(o,b,len);nl=len;
  if(len&&b[len-1]!='\n'){memcpy(o+nl,eol,strlen(eol));nl+=strlen(eol);}
  nl+=sprintf(o+nl,"always, %s, %s%s",name,val,eol);}
 free(b);
 int r=-3;
 sceIoRemove(fNew);
 SceUID fd=sceIoOpen(fNew,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);
 if(fd>=0){int w=sceIoWrite(fd,o,nl);sceIoClose(fd);
  // Read it back: the card must hold exactly what we meant before the real file is touched.
  int cl;char*c=w==nl?readAll(fNew,&cl):NULL;
  if(c&&cl==nl&&!memcmp(c,o,nl)){
   sceIoRemove(fBak);
   int r1=sceIoRename(fTxt,fBak);
   if(r1>=0){
    int r2=sceIoRename(fNew,fTxt);
    if(r2>=0&&exists(fTxt))r=0;
    else{sceIoRename(fBak,fTxt);r=-5;}   // put the old one straight back
   }else r=-4;
  }
  free(c);
  if(r)sceIoRemove(fNew);
 }
 free(o);
 if(!exists(fTxt))arkCfgRecover();
 snprintf(line,sizeof line,"ark settings: %s -> %s: %s (%d)",name,val,r?"FAILED, file left as it was":"done",r);logLine(line);
 return r;
}
// Which ARK this is (4 or 5, 0: none) and its configuration. ARK-4 gives it to anyone who asks; ARK-5 moved the
// function to a library of its own (ArkCtrl), so there it is looked up and called, as ARK's own updater does.
int arkConfig(ARKConfig*c){
 memset(c,0,sizeof*c);sctrlArkGetConfig(c);if(c->magic==ARK_CONFIG_MAGIC)return 4;
 static ARKConfig k __attribute__((aligned(64)));memset(&k,0,sizeof k);memset(c,0,sizeof*c);
 unsigned a=sctrlHENFindFunction("SystemControl","ArkCtrl",0xB00B1E55);
 if(a>>24!=0x88||a&3)return 0;
 struct KernelCallArg g;memset(&g,0,sizeof g);g.arg1=(unsigned)&k;
 if(kuKernelCall((void*)a,&g)<0||k.magic!=ARK_CONFIG_MAGIC)return 0;
 *c=k;return 5;
}
// Games at 333 MHz: "overclock" in ARK-4. ARK-5 still reads that name but writes "cpuclock:333" itself.
#define OC5 "cpuclock:333"
static int hasLine(const char*name){int len,o,v;char*b=readAll(fTxt,&len);if(!b)return 0;int r=findValue(b,len,name,&o,&v);free(b);return r;}
int arkOcGet(void){int a=arkGet("overclock");return a<0?a:a==1||arkGet(OC5)==1;}
int arkOcSet(int on){
 if(on)return arkSet(hasLine(OC5)?OC5:"overclock",1);
 int r=0;if(arkGet(OC5)==1)r=arkSet(OC5,0);
 if(r>=0&&(arkGet("overclock")==1||!hasLine(OC5)))r=arkSet("overclock",0);
 return r;
}
int arkLauncherGet(void){return arkGet("launcher");}
int arkLauncherSet(int on){return arkSet("launcher",on);}
