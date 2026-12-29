#include <pspkernel.h>
#include <pspctrl.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <psprtc.h>
#include <zlib.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
#include "ui.h"
#include "sys.h"
#include "state.h"
#include "fs.h"
#include "music.h"
#include "launch.h"
#include "backup.h"
#include "build/font.h"

#define SAVES "ms0:/PSP/SAVEDATA"
#define ROOT "ms0:/ORBIT_BACKUP"
#define NEW_ ".ORBNEW"     // a save being put back, not complete yet
#define OLD_ ".ORBOLD"     // the save it replaces, until the new one is in place
#define PART ".PART"       // a backup being made
#define MAX_SAVES 300
#define MAX_BK 64
#define DEPTH 6

static int ends(const char*s,const char*e){int a=strlen(s),b=strlen(e);return a>=b&&!strcmp(s+a-b,e);}
static int exists(const char*p){SceIoStat s;return sceIoGetstat(p,&s)>=0;}

// ---- copying, counting and deleting folders (worker thread, or the main one at start: never both) ----
static unsigned char buf[32*1024] __attribute__((aligned(64)));
static volatile unsigned doneB,totalB;static unsigned files;
static int copyFile(const char*a,const char*b,unsigned size){
 SceUID i=sceIoOpen(a,PSP_O_RDONLY,0);if(i<0)return i;
 SceUID o=sceIoOpen(b,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);if(o<0){sceIoClose(i);return o;}
 uLong c1=crc32(0,NULL,0),c2=c1;unsigned got=0;int n,r=0;
 while((n=sceIoRead(i,buf,sizeof buf))>0){
  if(sceIoWrite(o,buf,n)!=n){r=-1;break;}
  c1=crc32(c1,buf,n);got+=n;doneB+=n;
 }
 if(n<0||got!=size)r=-1;
 sceIoClose(i);if(sceIoClose(o)<0)r=-1;
 if(r<0)return r;
 // read it back: a memory stick that doesn't keep what it is given is found out now
 o=sceIoOpen(b,PSP_O_RDONLY,0);if(o<0)return o;got=0;
 while((n=sceIoRead(o,buf,sizeof buf))>0){c2=crc32(c2,buf,n);got+=n;}
 sceIoClose(o);
 return n<0||got!=size||c1!=c2?-1:0;
}
static char pa[DEPTH][256],pb[DEPTH][256];
// Copy a to b, or only count what a holds (b NULL). Anything that can't be read, named or written is a failure:
// a copy is whole or it isn't kept.
static int tree(const char*a,const char*b,int d){
 if(d>=DEPTH||!a[0]||(b&&!b[0]))return -1;
 if(b){int r=sceIoMkdir(b,0777);if(r<0&&!exists(b))return r;}
 SceUID h=sceIoDopen(a);if(h<0)return h;
 SceIoDirent de;int r=0,n;memset(&de,0,sizeof de);
 while((n=sceIoDread(h,&de))>0){
  if(strcmp(de.d_name,".")&&strcmp(de.d_name,"..")){
   fsJoin(pa[d],256,a,de.d_name);if(b)fsJoin(pb[d],256,b,de.d_name);
   if(!pa[d][0]||(b&&!pb[d][0]))r=-1;
   else if(FIO_S_ISDIR(de.d_stat.st_mode))r=tree(pa[d],b?pb[d]:NULL,d+1);
   else if(b)r=copyFile(pa[d],pb[d],(unsigned)de.d_stat.st_size);
   else{files++;totalB+=(unsigned)de.d_stat.st_size;}
   if(r<0)break;
  }
  memset(&de,0,sizeof de);
 }
 sceIoDclose(h);
 return r<0?r:n<0?n:0;
}
// Deletes only what this file made: a folder inside ORBIT_BACKUP, or a save's own NEW/OLD twin.
static int ours(const char*p){
 if(strstr(p,"/../"))return 0;
 if(!strncmp(p,ROOT "/",sizeof ROOT))return p[sizeof ROOT]!=0;
 return !strncmp(p,SAVES "/",sizeof SAVES)&&(strstr(p,NEW_)||strstr(p,OLD_));
}
static int rm(const char*p,int d){
 if(d>=DEPTH||!ours(p))return -1;
 while(1){   // one name at a time: deleting while a listing is open is unsafe
  SceUID h=sceIoDopen(p);if(h<0)return h;
  SceIoDirent de;int dir=0,n,found=0;memset(&de,0,sizeof de);
  while((n=sceIoDread(h,&de))>0){
   if(strcmp(de.d_name,".")&&strcmp(de.d_name,"..")){found=1;dir=FIO_S_ISDIR(de.d_stat.st_mode);fsJoin(pa[d],256,p,de.d_name);break;}
   memset(&de,0,sizeof de);
  }
  sceIoDclose(h);
  if(n<0)return n;
  if(!found)break;
  if(!pa[d][0])return -1;
  int r=dir?rm(pa[d],d+1):sceIoRemove(pa[d]);if(r<0)return r;
 }
 return sceIoRmdir(p);
}

// ---- the saves in a folder ----
typedef struct{char dir[96],title[96],detail[96];}Save;
static Save sv[MAX_SAVES];static int nSv;
static int bySave(const void*a,const void*b){const Save*x=a,*y=b;int c=strcasecmp(x->title,y->title);return c?c:strcasecmp(x->dir,y->dir);}
static int listSaves(const char*dir,int titles){
 nSv=0;SceUID h=sceIoDopen(dir);if(h<0)return h;
 SceIoDirent de;int n,r=0;char p[256],why[96];memset(&de,0,sizeof de);
 while((n=sceIoDread(h,&de))>0){
  const char*m=de.d_name;
  if(FIO_S_ISDIR(de.d_stat.st_mode)&&m[0]!='.'&&!ends(m,NEW_)&&!ends(m,OLD_)){
   fsJoin(p,sizeof p,SAVES,m);
   if(p[0]&&fsProtected(p,why,sizeof why)){}   // ARK's own
   else if(!p[0]||strlen(m)>=sizeof sv->dir||nSv>=MAX_SAVES){r=-1;break;}
   else{Save*s=&sv[nSv++];memset(s,0,sizeof*s);strcpy(s->dir,m);strcpy(s->title,m);}
  }
  memset(&de,0,sizeof de);
 }
 sceIoDclose(h);
 if(r<0||n<0)return -1;
 if(titles){
  for(int i=0;i<nSv;i++){
   char q[256];int k=-1;snprintf(q,sizeof q,"%s/%s/PARAM.SFO",dir,sv[i].dir);
   SceUID f=sceIoOpen(q,PSP_O_RDONLY,0);if(f>=0){k=sceIoRead(f,buf,sizeof buf);sceIoClose(f);}
   if(k<=0)continue;
   char t[96];memset(t,0,sizeof t);if(sfoGet(buf,k,"TITLE",t,sizeof t-1)>0&&t[0])strcpy(sv[i].title,t);
   memset(t,0,sizeof t);if(sfoGet(buf,k,"SAVEDATA_TITLE",t,sizeof t-1)>0)strcpy(sv[i].detail,t);
   for(char*c=sv[i].title;*c;c++)if(*c=='\n'||*c=='\r')*c=' ';
   for(char*c=sv[i].detail;*c;c++)if(*c=='\n'||*c=='\r')*c=' ';
  }
  qsort(sv,nSv,sizeof*sv,bySave);
 }
 return nSv;
}

// ---- the backups ----
typedef struct{char name[24];ScePspDateTime t;int saves;unsigned bytes;}Bk;
static Bk bk[MAX_BK];static int nBk;
static int parse(const char*m,ScePspDateTime*t){  // 2026-12-27 22-16-30
 int y,o,d,h,i,s;memset(t,0,sizeof*t);
 if(strlen(m)!=19||sscanf(m,"%4d-%2d-%2d %2d-%2d-%2d",&y,&o,&d,&h,&i,&s)!=6||o<1||o>12||d<1||d>31)return 0;
 t->year=y;t->month=o;t->day=d;t->hour=h;t->minute=i;t->second=s;return 1;
}
static int byName(const void*a,const void*b){return strcmp(((const Bk*)b)->name,((const Bk*)a)->name);}
static void listBk(void){
 nBk=0;SceUID h=sceIoDopen(ROOT);if(h<0)return;
 SceIoDirent de;memset(&de,0,sizeof de);
 while(nBk<MAX_BK&&sceIoDread(h,&de)>0){
  Bk*b=&bk[nBk];
  if(FIO_S_ISDIR(de.d_stat.st_mode)&&parse(de.d_name,&b->t)){strcpy(b->name,de.d_name);b->saves=-1;b->bytes=0;nBk++;}
  memset(&de,0,sizeof de);
 }
 sceIoDclose(h);qsort(bk,nBk,sizeof*bk,byName);
 for(int i=0;i<nBk;i++){
  char p[96],c[64];snprintf(p,sizeof p,ROOT "/%s/ORBIT.TXT",bk[i].name);
  SceUID f=sceIoOpen(p,PSP_O_RDONLY,0);if(f<0)continue;
  int k=sceIoRead(f,c,sizeof c-1);sceIoClose(f);c[k>0?k:0]=0;
  unsigned a,b;if(sscanf(c,"saves %u bytes %u",&a,&b)==2){bk[i].saves=a;bk[i].bytes=b;}
 }
}

// ---- the worker ----
enum{J_NONE,J_SAVE,J_OPEN,J_REST,J_DEL};
enum{E_FAIL=-1,E_EMPTY=-2,E_SPACE=-3};
static volatile int job,jobOver,jobRes;static int jFrom,jTo,jOk;static char cur[96];
static ScePspDateTime when;
static int doSave(void){
 int n=listSaves(SAVES,0);if(n==0||!exists(SAVES))return E_EMPTY;if(n<0)return E_FAIL;
 char a[256],p[128],f[128];
 for(int i=0;i<n;i++){fsJoin(a,sizeof a,SAVES,sv[i].dir);if(tree(a,NULL,0)<0)return E_FAIL;}
 sysReadFree();if(st.freeBytes<totalB+32768ull*(files+n+2))return E_SPACE;
 sceIoMkdir(ROOT,0777);
 snprintf(f,sizeof f,ROOT "/%04d-%02d-%02d %02d-%02d-%02d",when.year,when.month,when.day,when.hour,when.minute,when.second);
 snprintf(p,sizeof p,"%s" PART,f);
 if(exists(f))return E_FAIL;
 if(exists(p)&&rm(p,0)<0)return E_FAIL;
 int r=sceIoMkdir(p,0777);
 for(int i=0;i<n&&r>=0;i++){char b[256];fsJoin(a,sizeof a,SAVES,sv[i].dir);fsJoin(b,sizeof b,p,sv[i].dir);r=tree(a,b,0);}
 if(r>=0){
  char t[64];int k=snprintf(t,sizeof t,"saves %d bytes %u\r\n",n,totalB);snprintf(a,sizeof a,"%s/ORBIT.TXT",p);
  SceUID o=sceIoOpen(a,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);
  if(o<0)r=o;else{if(sceIoWrite(o,t,k)!=k)r=-1;if(sceIoClose(o)<0)r=-1;}
 }
 if(r>=0){sceIoSync("ms0:",0);r=sceIoRename(p,f);if(r>=0&&!exists(f))r=-1;}
 if(r<0){rm(p,0);return E_FAIL;}
 sceIoSync("ms0:",0);return n;
}
// The save goes in beside the old one first, and takes its place only when it is all there.
static int putBack(const char*dir){
 char a[256],d[256],n[256],o[256],why[96];
 if(snprintf(a,sizeof a,ROOT "/%s/%s",cur,dir)>=(int)sizeof a)return -1;
 fsJoin(d,sizeof d,SAVES,dir);if(!d[0]||fsProtected(d,why,sizeof why))return -1;
 snprintf(n,sizeof n,"%s" NEW_,d);snprintf(o,sizeof o,"%s" OLD_,d);
 if(exists(n)&&rm(n,0)<0)return -1;
 if(exists(o)&&(!exists(d)||rm(o,0)<0))return -1;
 if(tree(a,n,0)<0){rm(n,0);return -1;}
 sceIoSync("ms0:",0);
 int had=exists(d);
 if(had&&(sceIoRename(d,o)<0||exists(d))){rm(n,0);return -1;}
 if(sceIoRename(n,d)<0||!exists(d)){if(had)sceIoRename(o,d);rm(n,0);return -1;}
 sceIoSync("ms0:",0);
 if(had)rm(o,0);
 return 0;
}
static int worker(SceSize a,void*b){(void)a;(void)b;
 int r=E_FAIL;char p[256];
 switch(job){
  case J_SAVE:r=doSave();break;
  case J_OPEN:snprintf(p,sizeof p,ROOT "/%s",cur);r=listSaves(p,1);break;
  case J_REST:
   for(int i=jFrom;i<jTo;i++){snprintf(p,sizeof p,ROOT "/%s/%s",cur,sv[i].dir);tree(p,NULL,0);}
   jOk=0;for(int i=jFrom;i<jTo;i++)if(putBack(sv[i].dir)==0)jOk++;
   r=jOk;sceIoSync("ms0:",0);break;
  case J_DEL:snprintf(p,sizeof p,ROOT "/%s",cur);r=rm(p,0);break;
 }
 sysReadFree();jobRes=r;jobOver=1;
 sceKernelExitDeleteThread(0);return 0;
}
int backupBusy(void){return job!=J_NONE;}
static void start(int j){
 int d,t,q;if(job||fsJob(&d,&t,&q))return;
 doneB=totalB=0;files=0;jobOver=0;jobRes=E_FAIL;job=j;when=st.t;
 if(j==J_REST)stateSet("bkrest",1);
 if(j!=J_OPEN)scePowerLock(0);
 SceUID th=sceKernelCreateThread("bk",worker,0x28,0x6000,PSP_THREAD_ATTR_USER,0);
 if(th<0||sceKernelStartThread(th,0,0)<0)jobOver=1;
}
void backupRecover(void){
 if(!stateGet("bkrest",0))return;
 // names first, changes after: the folder must not be open while it changes
 static char nm[16][112];int n=0,bad=0;char p[256],q[256];
 SceUID h=sceIoDopen(SAVES);if(h<0)return;
 SceIoDirent de;memset(&de,0,sizeof de);
 while(n<16&&sceIoDread(h,&de)>0){
  if((ends(de.d_name,NEW_)||ends(de.d_name,OLD_))&&strlen(de.d_name)<112)strcpy(nm[n++],de.d_name);
  memset(&de,0,sizeof de);
 }
 sceIoDclose(h);
 for(int i=0;i<n;i++){
  snprintf(p,sizeof p,SAVES "/%s",nm[i]);strcpy(q,p);q[strlen(q)-7]=0;   // both endings are 7 long
  if(ends(p,OLD_)&&!exists(q)){if(sceIoRename(p,q)<0)bad=1;}else if(rm(p,0)<0)bad=1;
  char l[300];snprintf(l,sizeof l,"saves: a restore was cut short, %s put right%s",nm[i],bad?": failed":"");logLine(l);
 }
 sceIoSync("ms0:",0);if(!bad)stateSet("bkrest",0);
}

// ---- the screen: the backups, then the saves in one ----
#define TOP 62
#define RH 25
#define SHOWN 6
static int back=SCR_SETTINGS,level,focus,keep;static Anim scrollA,rowY;
static int rows(void){return level?nSv:nBk+1;}
static void place(int snap){
 float s=scrollA.to;
 if(focus*RH<s)s=focus*RH;if(focus*RH>s+(SHOWN-1)*RH)s=(focus-SHOWN+1)*RH;if(s<0)s=0;
 if(snap){animSet(&scrollA,s);animSet(&rowY,TOP+focus*RH-s);}else{animTo(&scrollA,s,FOCUS_MS);animTo(&rowY,TOP+focus*RH-s,FOCUS_MS);}
}
static void show(int lv,int f){level=lv;focus=f<rows()?f:rows()-1;if(focus<0)focus=0;animSet(&scrollA,0);place(1);}
void backupOpen(int backTo){back=backTo;listBk();show(0,0);screen=SCR_BACKUP;}
static void delChosen(int b){if(!b)start(J_DEL);}
static void restChosen(int b){if(!b)start(J_REST);}
static void label(const Bk*b,char*o,int n){
 char d[64];fmtDay(d,sizeof d,sceRtcGetDayOfWeek(b->t.year,b->t.month,b->t.day),b->t.day,b->t.month);
 if(clock12)snprintf(o,n,"%s \xc2\xb7 %d:%02d %s",d,(b->t.hour+11)%12+1,b->t.minute,b->t.hour<12?"am":"pm");
 else snprintf(o,n,"%s \xc2\xb7 %02d:%02d",d,b->t.hour,b->t.minute);
}
static void finished(void){
 int j=job,r=jobRes;char l[160],m[200];
 if(j!=J_OPEN)scePowerUnlock(0);
 job=J_NONE;jobOver=0;
 snprintf(l,sizeof l,"saves: job %d %s: %d",j,cur,r);logLine(l);
 switch(j){
  case J_SAVE:listBk();show(0,r>0?1:0);
   if(r>0){snprintf(m,sizeof m,T("Backup done. Saves copied: %d"),r);toast(m,3000);}
   else toast(r==E_EMPTY?T("There are no saved games to copy."):r==E_SPACE?T("There isn't enough free space on the memory stick."):T("The backup failed. Your saves were not touched."),3500);
   break;
  case J_OPEN:if(r>0)show(1,0);else toast(T("This backup can't be read."),3000);break;
  case J_REST:{int all=jTo-jFrom;
   // leftovers, if any, are dealt with at the next start; nothing left: no need to look
   if(r==all)stateSet("bkrest",0);
   if(r==all)snprintf(m,sizeof m,T("Saves restored: %d"),r);
   else if(r>0)snprintf(m,sizeof m,T("Restored %d of %d. The others are as they were."),r,all);
   else snprintf(m,sizeof m,"%s",T("Not restored. The saves on the PSP are as they were."));
   toast(m,3500);break;}
  case J_DEL:listBk();show(0,keep);toast(r<0?T("Couldn't delete that."):T("Backup deleted."),2500);break;
 }
}
static void working(void){
 static const char*const what[]={"","Copying the saved games...","Reading the backup...","Restoring...","Deleting..."};
 groundFlat();statusBar();pageTitle(T("Saved games"));
 text(F_TITLE,240,112,30,T(what[job]),C_INK,1,450);
 if(job==J_OPEN)return;
 text(F_ROW,240,148,18,T("Don't turn off the PSP."),C_SEC,1,450);
 unsigned t=totalB,d=doneB;
 if(job!=J_DEL){int f=t?(int)(300ull*d/t):0;if(f>300)f=300;rrect(90,182,300,6,3,C_SURF2);if(f>=6)rrect(90,182,f,6,3,C_AMBER);}
}
void backupFrame(int nav,unsigned pressed){
 if(job){if(jobOver)finished();else{working();return;}}
 int n=rows();char s[256];
 if(nav&NAV_UP&&focus>0){focus--;place(0);sfx(SFX_MOVE);}
 if(nav&NAV_DOWN&&focus<n-1){focus++;place(0);sfx(SFX_MOVE);}
 if(pressed&PSP_CTRL_CIRCLE){
  sfx(SFX_BACK);
  if(level){int f=0;for(int i=0;i<nBk;i++)if(!strcmp(bk[i].name,cur))f=i+1;show(0,f);}else go(back);
  return;
 }
 if(pressed&PSP_CTRL_CROSS){
  sfx(SFX_OK);
  if(level){jFrom=focus;jTo=focus+1;snprintf(s,sizeof s,T("Restore %s?"),sv[focus].title);
   dlgOpen(s,"The save on the PSP is replaced by the one in the backup.","Restore","Cancel",1,1,restChosen);}
  else if(!focus){cur[0]=0;start(J_SAVE);}
  else{strcpy(cur,bk[focus-1].name);start(J_OPEN);}
 }else if(pressed&PSP_CTRL_TRIANGLE){
  if(level){sfx(SFX_OK);jFrom=0;jTo=nSv;dlgOpen("Restore every save?","The saves in this backup replace the ones on the PSP. The others stay.","Restore","Cancel",1,1,restChosen);}
  else if(focus){sfx(SFX_OK);keep=focus;strcpy(cur,bk[focus-1].name);dlgOpen("Delete this backup?","The saves on the PSP stay as they are.","Delete","Cancel",1,1,delChosen);}
 }
 if(job){working();return;}
 groundFlat();statusBar();pageTitle(T("Saved games"));
 if(level){for(int i=0;i<nBk;i++)if(!strcmp(bk[i].name,cur)){label(&bk[i],s,sizeof s);text(F_DATE,462,35,18,s,C_SEC,2,250);}}
 int sc=(int)(animVal(&scrollA)+.5f),by=(int)(animVal(&rowY)+.5f),bot=TOP+SHOWN*RH;
 gfxClip(0,TOP-3,SCR_W,bot);
 for(int f=0;f<2;f++){if(f&&!focusBar(12,by,456,24,8,TOP-3,bot))break;
 for(int i=0;i<n;i++){
  int y=TOP+i*RH-sc;if(y>bot||y<TOP-RH||(f&&(y>=by+24||y+24<=by)))continue;
  int yc=y+12,ic=!level&&!i?IC_PLUS_15:level?IC_GAMECONTROLLER_12:IC_SIMCARD_12;
  unsigned ink=f?C_DARK:C_INK,sec=f?RGB(70,74,82):C_SEC;
  icon(ic,21+(13-iconW(ic))/2,yc-iconH(ic)/2,f?C_DARK:RGB(200,203,210));
  if(!f&&i<n-1&&i!=focus&&i+1!=focus)rect(48,y+24,414,1,RGB(34,37,43));
  if(level){int w=sv[i].detail[0]?text(F_META,462,y+5,14,sv[i].detail,sec,2,150):0;text(F_ROW,46,y+3,18,sv[i].title,ink,0,408-w);}
  else if(!i)text(F_ROW,46,y+3,18,T("Back up now"),ink,0,400);
  else{
   const Bk*b=&bk[i-1];label(b,s,sizeof s);text(F_ROW,46,y+3,18,s,ink,0,230);
   if(b->saves>=0){char z[24];fmtSize(z,sizeof z,b->bytes);snprintf(s,sizeof s,T("Saves: %d \xc2\xb7 %s"),b->saves,z);text(F_META,450,y+5,14,s,sec,2,170);}
   icon(IC_CARETRIGHT_9,455,yc-5,sec);
  }
 }}
 gfxClip(0,0,SCR_W,SCR_H);
 if(!level)text(F_META,20,219,14,T("Copies are in ORBIT_BACKUP. Keep one on the computer too, to be safe."),C_SEC,0,442);
 Hint h[3];int k=0;
 h[k++]=(Hint){'x',level?T("Restore"):focus?T("Open"):T("Start")};
 if(level)h[k++]=(Hint){'t',T("All")};else if(focus)h[k++]=(Hint){'t',T("Delete")};
 h[k++]=(Hint){'o',T("Back")};
 bottomStrip(h,k);
}