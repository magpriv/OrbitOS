// OrbitOS Installer: puts OrbitOS on a PSP that already has ARK-4 or ARK-5. Started from the Game menu:
//   ms0:/PSP/GAME/OrbitInstaller/EBOOT.PBP
//   ms0:/PSP/GAME/OrbitInstaller/<any folder>/   a version: UPDATE.TXT, EBOOT.PBP, orbithome.prx (as in an update package)
// Writes only: PSP/GAME/OrbitOS, SEPLUGINS/OrbitHome, one line in SEPLUGINS/PLUGINS.TXT, and in ARK's folder VBOOT.PBP
// (ARK's own is kept as VBOOT.ARK.PBP) and the launcher line. Nothing goes in the PSP's internal memory.
// Everything is copied beside its place and read back first; then it changes places in an order that can be cut short at
// any point and simply done again: ARK's launcher line stays off for as long as VBOOT.PBP isn't there.
#include <pspkernel.h>
#include <pspctrl.h>
#include <psppower.h>
#include <psputils.h>
#include <psploadexec_kernel.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <stdio.h>
#include "ui.h"
#include "sys.h"
#include "arkcfg.h"
#include "launch.h"
#include "vendor/ark/ark_api.h"
#include "build/font.h"
PSP_MODULE_INFO("OrbitInstaller",0,1,0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER|PSP_THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(1024);
unsigned accent=RGB(255,180,84),accentInk=RGB(29,20,4);   // OrbitOS's usual orange (there: settings.c)

#define APP_DIR "ms0:/PSP/GAME/OrbitOS"
#define PLG_DIR "ms0:/SEPLUGINS/OrbitHome"
#define PLG_TXT "ms0:/SEPLUGINS/PLUGINS.TXT"
#define PLG_LINE "umd, ms0:/SEPLUGINS/OrbitHome/orbithome.prx, on"
#define CHUNK (64*1024)
typedef struct{unsigned size;unsigned char sha[20];}Item;            // 0: EBOOT.PBP, 1: orbithome.prx
typedef struct{char dir[200],ver[24];Item it[2];int here;}Pkg;       // here: it is the one installed now
static const char*const fileName[2]={"EBOOT.PBP","orbithome.prx"};
static Pkg pk[16];static int nPk,sel;
static char dir[200]="ms0:/PSP/GAME/OrbitInstaller",vb[160],keep[160];
static const char*tg[3]={APP_DIR "/EBOOT.PBP",PLG_DIR "/orbithome.prx",vb};static int nTg;   // the last one only if ARK's launcher file is there
static int hasHome,wantHome=1;
static unsigned char buf[CHUNK] __attribute__((aligned(64)));
enum{I_LIST,I_CONFIRM,I_COPY,I_VERIFY,I_SWAP,I_DONE,I_FAIL,I_NOARK,I_NOVER};
static int state,idx,sub,running=1;static const char*why="";
static unsigned long long doneB,totalB;

void logLine(const char*l){
 char p[256];snprintf(p,sizeof p,"%s/INSTALL.TXT",dir);
 SceUID fd=sceIoOpen(p,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_APPEND,0777);if(fd<0)return;
 sceIoWrite(fd,l,strlen(l));sceIoWrite(fd,"\r\n",2);sceIoClose(fd);
}
static int exists(const char*p){SceIoStat s;return sceIoGetstat(p,&s)>=0;}
static void side(char*o,int n,const char*p,const char*x){snprintf(o,n,"%s.%s",p,x);}

// For the tests: STOP.TXT holds a number; the installer stops dead before that change on the card, as if the power went.
static void point(void){
#ifdef SELFTEST
 static int n,stop=-1;if(stop<0){stop=0;char p[256],b[8]={0};snprintf(p,sizeof p,"%s/STOP.TXT",dir);SceUID f=sceIoOpen(p,PSP_O_RDONLY,0);if(f>=0){sceIoRead(f,b,7);sceIoClose(f);stop=atoi(b);}}
 if(++n==stop){logLine("test: power cut");sceKernelExitGame();while(1)sceKernelDelayThread(1000000);}
#endif
}
static int mv(const char*a,const char*b){point();int r=sceIoRename(a,b);if(r<0){char l[420];snprintf(l,sizeof l,"rename %s -> %s: 0x%08X",a,b,(unsigned)r);logLine(l);}return r;}
static int swapIn(const char*p,int old){   // p.NEW -> p; what was there becomes p.OLD
 char n[200],o[200];side(n,sizeof n,p,"NEW");side(o,sizeof o,p,"OLD");
 if(!exists(n))return -1;
 int had=exists(p);if(had){sceIoRemove(o);int r=mv(p,o);if(r<0)return r;}
 int r=mv(n,p);if(r<0&&had)sceIoRename(o,p);
 if(r>=0&&!old)sceIoRemove(o);
 return r;
}

// ---- the versions beside us ----
static int hexv(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
static int readPkg(Pkg*k){
 char p[256];snprintf(p,sizeof p,"%s/UPDATE.TXT",k->dir);
 SceUID fd=sceIoOpen(p,PSP_O_RDONLY,0);if(fd<0)return -1;
 char b[1024];int n=sceIoRead(fd,b,sizeof b-1),head=0,got=0;sceIoClose(fd);b[n>0?n:0]=0;
 for(char*l=strtok(b,"\r\n");l;l=strtok(NULL,"\r\n")){
  if(!strcmp(l,"orbitos-update 1"))head=1;
  else if(!strncmp(l,"version ",8))snprintf(k->ver,sizeof k->ver,"%s",l+8);
  else if(!strncmp(l,"file ",5)){
   Item t;char*q=l+5,*e;if(strlen(q)<=42)return -1;
   for(int i=0;i<20;i++){int a=hexv(q[i*2]),c=hexv(q[i*2+1]);if(a<0||c<0)return -1;t.sha[i]=a<<4|c;}
   t.size=strtoul(q+41,&e,10);if(*e==' ')e++;
   if(t.size<=1024||t.size>=16u<<20)return -1;
   int w=!strcmp(e,fileName[0])?0:!strcmp(e,fileName[1])?1:-1;if(w<0||got>>w&1)return -1;
   k->it[w]=t;got|=1<<w;}
 }
 if(!head||!k->ver[0]||got!=3)return -1;
 for(int i=0;i<2;i++){SceIoStat s;snprintf(p,sizeof p,"%s/%s",k->dir,fileName[i]);if(sceIoGetstat(p,&s)<0||(unsigned)s.st_size!=k->it[i].size)return -1;}
 return 0;
}
static int verCmp(const char*a,const char*b){
 while(*a||*b){char*x,*y;long i=strtol(a,&x,10),j=strtol(b,&y,10);if(i!=j)return i<j?-1:1;if(x==a&&y==b)return strcmp(a,b);a=*x?x+1:x;b=*y?y+1:y;}
 return 0;
}
static int newest(const void*a,const void*b){return verCmp(((const Pkg*)b)->ver,((const Pkg*)a)->ver);}
static int shaFile(const char*p,unsigned char*d){
 SceUID f=sceIoOpen(p,PSP_O_RDONLY,0);if(f<0)return -1;
 SceKernelUtilsSha1Context c;sceKernelUtilsSha1BlockInit(&c);int n;while((n=sceIoRead(f,buf,CHUNK))>0)sceKernelUtilsSha1BlockUpdate(&c,buf,n);
 sceIoClose(f);sceKernelUtilsSha1BlockResult(&c,d);return n;
}
static void findPkgs(void){
 SceUID d=sceIoDopen(dir);nPk=0;if(d<0)return;
 SceIoDirent de;
 while(nPk<16){memset(&de,0,sizeof de);if(sceIoDread(d,&de)<=0)break;
  if(de.d_name[0]=='.'||!FIO_S_ISDIR(de.d_stat.st_mode))continue;
  Pkg*k=&pk[nPk];memset(k,0,sizeof*k);
  if(snprintf(k->dir,sizeof k->dir,"%s/%s",dir,de.d_name)>=(int)sizeof k->dir)continue;
  if(!readPkg(k))nPk++;else{char l[300];snprintf(l,sizeof l,"not a complete version: %s",de.d_name);logLine(l);}}
 sceIoDclose(d);qsort(pk,nPk,sizeof*pk,newest);
 unsigned char h[20];if(shaFile(tg[0],h)==0)for(int i=0;i<nPk;i++)pk[i].here=!memcmp(h,pk[i].it[0].sha,20);
}

// ---- copying, one piece per frame ----
static SceUID inF=-1,outF=-1;static SceKernelUtilsSha1Context sha;static unsigned left;
static void closeAll(void){if(inF>=0)sceIoClose(inF);if(outF>=0)sceIoClose(outF);inF=outF=-1;}
static int step(int verify){   // 0 more to do, 1 this file is done and right, -1 can't read or write, -3 its contents are wrong
 const Item*it=&pk[sel].it[idx==1];
 if(!sub){
  char a[256],n[200];snprintf(a,sizeof a,"%s/%s",pk[sel].dir,fileName[idx==1]);side(n,sizeof n,tg[idx],"NEW");
  inF=sceIoOpen(verify?n:a,PSP_O_RDONLY,0);if(inF<0)return -1;
  if(!verify){sceIoRemove(n);outF=sceIoOpen(n,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);if(outF<0)return -1;}
  sceKernelUtilsSha1BlockInit(&sha);left=it->size;sub=1;
 }
 int n=left>CHUNK?CHUNK:left;
 if(sceIoRead(inF,buf,n)!=n)return -1;
 if(outF>=0&&sceIoWrite(outF,buf,n)!=n)return -1;
 sceKernelUtilsSha1BlockUpdate(&sha,buf,n);left-=n;doneB+=n;if(left)return 0;
 unsigned char d[20];sceKernelUtilsSha1BlockResult(&sha,d);
 int bad=0;if(outF>=0){bad=sceIoClose(outF)<0;outF=-1;sceIoSync("ms0:",0);}
 closeAll();sub=0;return bad?-1:memcmp(d,it->sha,20)?-3:1;
}
static void dropNew(void){char n[200];for(int i=0;i<nTg;i++){side(n,sizeof n,tg[i],"NEW");sceIoRemove(n);}}
static void fail(const char*m){char l[200];closeAll();dropNew();scePowerUnlock(0);why=m;state=I_FAIL;snprintf(l,sizeof l,"failed: %s",m);logLine(l);}

// ---- the plugin's line ----
static char*readAll(const char*p,int*len){
 SceUID f=sceIoOpen(p,PSP_O_RDONLY,0);if(f<0)return NULL;
 int n=sceIoLseek32(f,0,PSP_SEEK_END);sceIoLseek32(f,0,PSP_SEEK_SET);char*b=NULL;
 if(n>=0&&n<=128*1024&&(b=malloc(n+1))){if(sceIoRead(f,b,n)!=n){free(b);b=NULL;}else b[n]=0;}
 sceIoClose(f);*len=n;return b;
}
static int homeChoice(void){   // -1: never chosen
 int n=0,r=-1;char*b=readAll(APP_DIR "/SETTINGS.TXT",&n);if(!b)return -1;
 for(char*l=strtok(b,"\r\n");l;l=strtok(NULL,"\r\n"))if(!strncmp(l,"home=",5))r=atoi(l+5);
 free(b);return r;
}
static int pluginLine(void){
 char n[200],k[200];side(n,sizeof n,PLG_TXT,"NEW");side(k,sizeof k,PLG_TXT,"BAK");
 if(!exists(PLG_TXT)&&exists(k)&&exists(n))mv(k,PLG_TXT);      // cut short last time
 int len=0;char*b=exists(PLG_TXT)?readAll(PLG_TXT,&len):calloc(1,1);if(!b)return -1;
 for(char*l=b;*l;){int e=strcspn(l,"\r\n");char c=l[e];l[e]=0;const char*q=l;while(*q==' '||*q=='\t')q++;
  int hit=*q!='#'&&*q!=';'&&strcasestr(q,"orbithome.prx")!=NULL;l[e]=c;if(hit){free(b);return 0;}l+=e;while(*l=='\r'||*l=='\n')l++;}
 char add[96];int m=snprintf(add,sizeof add,"%s" PLG_LINE "\r\n",len&&b[len-1]!='\n'?"\r\n":"");
 char*o=malloc(len+m);if(!o){free(b);return -1;}
 memcpy(o,b,len);memcpy(o+len,add,m);free(b);len+=m;
 int ok=0;SceUID f=sceIoOpen(n,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);
 if(f>=0){ok=sceIoWrite(f,o,len)==len;if(sceIoClose(f)<0)ok=0;}
 int cl=0;char*c=ok?readAll(n,&cl):NULL;ok=c&&cl==len&&!memcmp(c,o,len);free(c);free(o);
 if(ok&&exists(PLG_TXT)){sceIoRemove(k);ok=mv(PLG_TXT,k)>=0;if(ok&&mv(n,PLG_TXT)<0){sceIoRename(k,PLG_TXT);ok=0;}}
 else if(ok)ok=mv(n,PLG_TXT)>=0;
 if(!ok)sceIoRemove(n);
 return ok?0:-1;
}
static void swapAll(void){
 const char*half="The installation stopped halfway.";
 if(swapIn(tg[0],1)<0){fail("The files couldn't be copied.");return;}
 if(swapIn(tg[1],1)<0){fail(half);return;}
 if(pluginLine()<0){fail(half);return;}
 if(hasHome){
  int was=arkLauncherGet()==1;point();
  if(was&&arkLauncherSet(0)<0){fail(half);return;}
  int r=0;
  if(!exists(keep)&&exists(vb))r=mv(vb,keep);     // ARK's own menu, put aside for good
  if(r>=0)r=swapIn(vb,1);
  if(r<0){if(!exists(vb)&&exists(keep))mv(keep,vb);if(was&&exists(vb))arkLauncherSet(1);fail(half);return;}
  sceIoSync("ms0:",0);point();
  if(arkLauncherSet(wantHome)<0){fail(half);return;}
 }
 sceIoSync("ms0:",0);scePowerUnlock(0);char l[80];snprintf(l,sizeof l,"installed %s, home screen %d",pk[sel].ver,hasHome?wantHome:-1);logLine(l);state=I_DONE;
}
static void start(void){
 sysReadPower();sysReadFree();
 if(st.hasBatt&&st.batt>=0&&st.batt<15&&!st.charging){toast(T("Charge the PSP first: at least 15% battery."),3000);return;}
 nTg=hasHome?3:2;totalB=0;for(int i=0;i<nTg;i++)totalB+=2ull*pk[sel].it[i==1].size;
 if(st.freeBytes<totalB){toast(T("There isn't enough free space on the memory stick."),3000);return;}
 scePowerLock(0);sceIoMkdir("ms0:/PSP/GAME",0777);sceIoMkdir(APP_DIR,0777);sceIoMkdir("ms0:/SEPLUGINS",0777);sceIoMkdir(PLG_DIR,0777);
 idx=sub=0;doneB=0;state=I_COPY;
}
static void open_(void){
 const char*p=hasHome&&wantHome?vb:tg[0];static char path[200];snprintf(path,sizeof path,"%s",p);
 struct SceKernelLoadExecVSHParam a;memset(&a,0,sizeof a);a.size=sizeof a;a.args=strlen(path)+1;a.argp=path;a.key="game";
 int r=sctrlKernelLoadExecVSHWithApitype(0x141,path,&a);char l[80];snprintf(l,sizeof l,"start: 0x%08X",(unsigned)r);logLine(l);running=0;
}

// ---- the screen ----
static void center(const char*t,const char*a,const char*b,int ic,unsigned col,unsigned bg){
 rrect(212,64,56,56,28,bg);icon(ic,240-iconW(ic)/2,92-iconH(ic)/2,col);
 text(F_TITLE,240,130,30,T(t),C_INK,1,450);text(F_ROW,240,164,18,T(a),C_SEC,1,452);if(b&&b[0])text(F_ROW,240,184,18,T(b),C_SEC,1,452);
}
#define GLOW RGBA(255,180,84,36)
static int exitCb(int a,int b,void*c){(void)a;(void)b;(void)c;if(state!=I_COPY&&state!=I_VERIFY&&state!=I_SWAP)running=0;return 0;}
static int cbThread(SceSize a,void*b){(void)a;(void)b;int id=sceKernelCreateCallback("exit",exitCb,NULL);sceKernelRegisterExitCallback(id);sceKernelSleepThreadCB();return 0;}
static void frame(unsigned hit){
 int x=hit&PSP_CTRL_CROSS,o=hit&PSP_CTRL_CIRCLE,first=nPk>1?I_LIST:I_CONFIRM;static int drawn;char a[200];
 switch(state){
  case I_LIST:
   if(hit&PSP_CTRL_UP&&sel>0)sel--;
   if(hit&PSP_CTRL_DOWN&&sel<nPk-1)sel++;
   if(x)state=I_CONFIRM;else if(o)running=0;break;
  case I_CONFIRM:
   if(hasHome&&hit&(PSP_CTRL_LEFT|PSP_CTRL_RIGHT))wantHome=!!(hit&PSP_CTRL_RIGHT);
   if(x)start();else if(o){if(first==I_LIST)state=I_LIST;else running=0;}break;
  case I_COPY:case I_VERIFY:{int r=step(state==I_VERIFY);
   if(r<0)fail(r==-3&&state==I_COPY?"A file of the update is damaged. Nothing was changed.":"The files couldn't be copied.");
   else if(r&&++idx==nTg){idx=0;state++;drawn=0;}break;}
  case I_SWAP:if(drawn++>1)swapAll();break;
  case I_DONE:if(x)open_();else if(o)running=0;break;
  default:if(x||o)running=0;
 }
 groundFlat();statusBar();Hint h[3];int n=0;
 switch(state){
  case I_LIST:{
   pageTitle(T("Choose the version"));int f0=sel>5?sel-5:0;
   for(int i=f0;i<nPk&&i<f0+6;i++){int y=64+(i-f0)*28,f=i==sel;if(f)rrect(12,y,456,26,8,C_INK);
    icon(IC_CPU_13,21,y+13-iconH(IC_CPU_13)/2,f?C_DARK:RGB(200,203,210));snprintf(a,sizeof a,WORDMARK " %s",pk[i].ver);text(F_ROW,46,y+4,18,a,f?C_DARK:C_INK,0,200);
    if(pk[i].here)text(F_ROW,458,y+4,18,T("Installed now"),f?RGB(70,74,82):C_SEC,2,0);}
   h[n++]=(Hint){'x',"Choose"};h[n++]=(Hint){'o',"Exit"};break;}
  case I_CONFIRM:
   pageTitle(T("Installation"));snprintf(a,sizeof a,WORDMARK " %s",pk[sel].ver);
   center(a,hasHome?"Your games, saves and settings stay as they are.":"ARK's menu file is missing: open it from the Game menu.","",IC_BOLT_9,C_AMBER,GLOW);
   if(hasHome){rrect(60,192,360,30,9,C_SURF);text(F_ROW,74,198,18,T("Start the PSP in " WORDMARK),C_INK,0,280);uiSwitch(408,207,wantHome);}
   h[n++]=(Hint){'x',"Install"};if(hasHome)h[n++]=(Hint){'<',"Change"};h[n++]=(Hint){'o',first==I_LIST?"Back":"Exit"};break;
  case I_COPY:case I_VERIFY:case I_SWAP:{
   pageTitle(T("Installation"));snprintf(a,sizeof a,T("Installing " WORDMARK " %s"),pk[sel].ver);
   center(a,state==I_COPY?"Copying the new files...":state==I_VERIFY?"Reading them back from the memory stick...":"Switching over...","Don't turn off the PSP.",IC_CPU_13,C_AMBER,GLOW);
   int w=totalB?(int)(300*doneB/totalB):0;if(w>300)w=300;rrect(90,208,300,6,3,C_SURF2);if(w>=6)rrect(90,208,w,6,3,C_AMBER);break;}
  case I_DONE:
   pageTitle(T("Installation"));snprintf(a,sizeof a,T(WORDMARK " %s is installed."),pk[sel].ver);
   center("All done",a,hasHome&&wantHome?"From now on the PSP starts here.":"Open it from the Game menu.",IC_PS_HOME_22,C_AMBER,GLOW);
   h[n++]=(Hint){'x',"Open"};h[n++]=(Hint){'o',"Exit"};break;
  case I_FAIL:{
   pageTitle(T("Installation"));const char*m=T(why),*d=strstr(m,". "),*z=strstr(m,"\xe3\x80\x82");char l1[260];snprintf(l1,sizeof l1,"%s",m);
   if(d)l1[(d+=2)-m]=0;else if(z&&z[3])l1[(d=z+3)-m]=0;
   center("Not installed",l1,d?d:"Start the installer again to finish.",IC_INFO_13,C_PS_O,C_SURF);h[n++]=(Hint){'o',"Exit"};break;}
  case I_NOARK:pageTitle(T("Installation"));center("ARK isn't on this PSP","Install ARK first, then start the installer again.","",IC_INFO_13,C_PS_O,C_SURF);h[n++]=(Hint){'o',"Exit"};break;
  case I_NOVER:pageTitle(T("Installation"));center("No version was found","Copy a version's folder inside the installer's folder.","",IC_FOLDER_12,C_INK,C_SURF);h[n++]=(Hint){'o',"Exit"};break;
 }
 bottomStrip(h,n);toastDraw();
}
#ifdef SELFTEST
#include <pspdisplay.h>
static void le(unsigned char*p,unsigned v,int n){while(n--){*p++=v;v>>=8;}}
static void shots(void){   // a picture of each screen
 static int last=-1,since;if(state!=last){last=state;since=0;}
 if(++since!=(state==I_COPY||state==I_VERIFY?3:state==I_SWAP?1:20))return;
 void*top=NULL;int bw=0,pf=0;sceDisplayGetFrameBuf(&top,&bw,&pf,0);if(!top||pf!=PSP_DISPLAY_PIXEL_FORMAT_8888)return;
 char p[256];snprintf(p,sizeof p,"%s/S%d.BMP",dir,state);SceUID f=sceIoOpen(p,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);if(f<0)return;
 unsigned char h[54]={'B','M'};int size=480*272*3;le(h+2,54+size,4);le(h+10,54,4);le(h+14,40,4);le(h+18,480,4);le(h+22,272,4);le(h+26,1,2);le(h+28,24,2);le(h+34,size,4);
 sceIoWrite(f,h,54);static unsigned char row[16*480*3];const unsigned*px=(const unsigned*)((unsigned)top|0x40000000);
 for(int y=271;y>=0;y-=16){unsigned char*o=row;for(int j=0;j<16;j++){const unsigned*q=px+(y-j)*bw;for(int x=0;x<480;x++){unsigned c=q[x];*o++=c>>16;*o++=c>>8;*o++=c;}}sceIoWrite(f,row,sizeof row);}
 sceIoClose(f);
}
#endif
int main(int argc,char**argv){
 SceUID th=sceKernelCreateThread("cb",cbThread,0x11,0xFA0,0,0);if(th>=0)sceKernelStartThread(th,0,0);
 {const char*a0=argc>0&&argv[0]?argv[0]:"",*sl=strrchr(a0,'/');if(!strncasecmp(a0,"ms0:/",5)&&sl&&sl-a0<(int)sizeof dir){memcpy(dir,a0,sl-a0);dir[sl-a0]=0;}}
 langInit();gfxInit();nowUs=sceKernelGetSystemTimeLow();sysReadPower();sysReadFree();logLine("=== installer started ===");
 ARKConfig cfg;int ark=arkConfig(&cfg)>0;
#ifdef SELFTEST
 {char p[256];snprintf(p,sizeof p,"%s/NOARK.TXT",dir);ark=!exists(p);}
#endif
 arkCfgInit(ark&&!strncmp(cfg.arkpath,"ms0:/",5)?cfg.arkpath:NULL);
 if(!ark||!exists(arkCfgDir()))state=I_NOARK;
 else{
  arkCfgRecover();snprintf(vb,sizeof vb,"%s/VBOOT.PBP",arkCfgDir());snprintf(keep,sizeof keep,"%s/VBOOT.ARK.PBP",arkCfgDir());
  int l=arkLauncherGet();hasHome=l>=0&&(exists(vb)||exists(keep));
  // Already there with Sony's menu as the choice (home=0 in OrbitOS's settings; the line alone may be off just for now,
  // or because an installation was cut short): stay with it.
  if(l==0&&exists(keep)&&homeChoice()==0)wantHome=0;
  findPkgs();state=!nPk?I_NOVER:nPk>1?I_LIST:I_CONFIRM;
 }
 unsigned old=0xFFFFFFFF,t0=nowUs;int f=0;(void)t0;
 while(running){
  nowUs=sceKernelGetSystemTimeLow();SceCtrlData p;sceCtrlPeekBufferPositive(&p,1);unsigned b=p.Buttons;
#ifdef SELFTEST
  {unsigned ms=(nowUs-t0)/1000;b=0;
   #define AT(t,k) if(ms>(t)&&ms<(t)+120)b=k;
   if(nPk>1){AT(1100,PSP_CTRL_DOWN)AT(1500,PSP_CTRL_CROSS)}
   AT(SELFTEST,PSP_CTRL_CROSS)}
#endif
  if(f++%30==0)sysReadPower();
#ifdef SELFTEST
  shots();
#endif
  scePowerTick(0);gfxBegin(C_GROUND);frame(b&~old);old=b;gfxEnd();
 }
 sceKernelExitGame();return 0;
}