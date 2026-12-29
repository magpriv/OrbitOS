// Files (v4 shelf-files): breadcrumb beside the title, plain two-line rows (icon, name, grey detail), and a
// storage card with a segmented bar and legend. △ options: open, rename, delete (with a confirm that starts on
// Keep). Protected folders (fs.h) can be opened but never renamed or deleted. Also the plain text viewer.
#include <pspkernel.h>
#include <pspctrl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
#include "ui.h"
#include "fs.h"
#include "sys.h"
#include "music.h"
#include "osk.h"
#include "build/font.h"

#define TOP 62
#define ROW 35
#define LIST_W 276
#define VISIBLE 5
#define MAX_ITEMS 256
static FItem items[MAX_ITEMS];
static int nItems,focus,depth,listErr;
static char cwd[256]="ms0:/";
static struct{int focus;float scroll;}stack[24];
static BoxAnim ringA;static Anim scrollA;
static int busyJob;static char busyName[256];

static void path(char*o,int n,int i){fsJoin(o,n,cwd,items[i].name);}
static void place(int snap){
 float s=scrollA.to;
 if(focus*ROW<s)s=focus*ROW;
 if(focus*ROW>s+(VISIBLE-1)*ROW)s=(focus-VISIBLE+1)*ROW;
 if(s<0)s=0;
 if(snap)animSet(&scrollA,s);else animTo(&scrollA,s,FOCUS_MS);
 boxTo(&ringA,18,TOP+focus*ROW-(int)s,LIST_W,33,8,snap);
}
static void load(const char*select){
 nItems=fsList(cwd,items,MAX_ITEMS);listErr=nItems<0;if(nItems<0)nItems=0;
 focus=0;
 if(select)for(int i=0;i<nItems;i++)if(!strcasecmp(items[i].name,select)){focus=i;break;}
 animSet(&scrollA,0);place(1);
}
void filesEnter(void){
 if(!depth){strcpy(cwd,"ms0:/");load(NULL);}
 else{int f=focus;load(NULL);focus=f<nItems?f:0;place(1);}
 fsStorageStart();
}
void filesOpenAt(const char*dir,const char*select){
 strncpy(cwd,dir,sizeof cwd-1);depth=0;for(const char*p=cwd+5;*p;p++)if(*p=='/')depth++;if(cwd[5])depth++;
 load(select);
}
static void enter(int i){
 if(depth>=23)return;
 stack[depth].focus=focus;stack[depth].scroll=scrollA.to;depth++;
 char p[256];path(p,sizeof p,i);strncpy(cwd,p,sizeof cwd-1);load(NULL);
}
static void up(void){
 char*sl=strrchr(cwd,'/');if(!sl||sl<=cwd+4){go(SCR_HOME);return;}
 char name[256];strncpy(name,sl+1,sizeof name-1);name[sizeof name-1]=0;
 if(sl==cwd+4)sl[1]=0;else*sl=0;
 depth--;load(name);
 if(depth>=0&&depth<24&&!strcasecmp(items[focus].name,name)){animSet(&scrollA,stack[depth].scroll);place(1);}
}

// ---- opening things ----
static void openItem(int i){
 char p[256];path(p,sizeof p,i);const FItem*f=&items[i];
 const char*e=fsExt(f->name);char m[260];
 if(!p[0]){fsProtected(p,m,sizeof m);dlgOpen(f->name,m,T("OK"),NULL,0,0,NULL);return;}
 switch(f->kind){
  case K_FOLDER:enter(i);return;
  case K_MUSIC:
   if(strcasecmp(e,".mp3")){toast(T(WORDMARK " plays MP3 songs. AT3 and other formats play from Sony's menu."),2600);return;}
   {int t=musicAddFile(p);if(t<0){toast(T("The music library is still loading. Try again in a moment."),2000);return;}
    musicPlay(t);go(SCR_MUSIC);}
   return;
  case K_PHOTO:
   if(!strcasecmp(e,".jpg")||!strcasecmp(e,".jpeg")||!strcasecmp(e,".png")||!strcasecmp(e,".thm")){viewerOpen(cwd,f->name,SCR_FILES);return;}
   break;
  case K_VIDEO:videoHandOff(f->name);return;
  case K_TEXT:textOpen(p);return;
  case K_GAME:case K_DISC:{int g=findGame(p);if(g>=0){launchGame(g);return;}
   toast(f->kind==K_GAME?T("This EBOOT isn't one " WORDMARK " can start. Games start from Games."):T("Disc images start from Games (they need to be in ISO)."),2600);return;}
 }
 if(e[0])snprintf(m,sizeof m,T("There's no viewer for %s files."),e);else strcpy(m,T("This file can't be opened here."));toast(m,2000);
}

// ---- options: rename, delete ----
static int optTarget;
static void deleteChosen(int b){
 if(b!=0)return;
 char p[256];path(p,sizeof p,optTarget);
 if(fsDeleteStart(p)<0){toast(T("Couldn't delete that."),2000);return;}
 busyJob=1;strncpy(busyName,items[optTarget].name,sizeof busyName-1);
}
static void askDelete(int i){
 char p[256],why[240],t[240],b[256],sz[24];path(p,sizeof p,i);
 int fi,fo;unsigned long long by;
 if(fsSurvey(p,&fi,&fo,&by,why,sizeof why)){
  snprintf(t,sizeof t,T("%s is protected"),items[i].name);dlgOpen(t,why,T("OK"),NULL,0,0,NULL);return;}
 fmtSize(sz,sizeof sz,by);
 snprintf(t,sizeof t,T("Delete %s?"),items[i].name);
 if(items[i].kind==K_FOLDER){if(fi==1)snprintf(b,sizeof b,T("1 file, %s. This can't be undone."),sz);else snprintf(b,sizeof b,T("%d files, %s. This can't be undone."),fi,sz);}
 else snprintf(b,sizeof b,T("%s. This can't be undone."),sz);
 optTarget=i;dlgOpen(t,b,T("Delete"),T("Keep"),1,1,deleteChosen);
}
static int renaming;static char renameOld[256];
static void askRename(int i){
 char p[256],why[240],t[240];path(p,sizeof p,i);
 int fi,fo;unsigned long long by;
 if(items[i].kind==K_FOLDER?fsSurvey(p,&fi,&fo,&by,why,sizeof why):fsProtected(p,why,sizeof why)){
  snprintf(t,sizeof t,T("%s is protected"),items[i].name);dlgOpen(t,why,T("OK"),NULL,0,0,NULL);return;}
 strncpy(renameOld,items[i].name,sizeof renameOld-1);
 if(oskStart("New name",items[i].name)<0){toast(T("The keyboard didn't open."),2000);return;}
 renaming=1;
}
static void optChosen(int k){
 if(!nItems)return;
 if(k==0)openItem(focus);else if(k==1)askRename(focus);else if(k==2)askDelete(focus);
}
static void options(void){
 if(!nItems)return;
 char p[256],why[8];path(p,sizeof p,focus);
 int prot=fsProtected(p,why,sizeof why);
 static const char*const o[]={"Open","Rename","Delete"};
 unsigned c[3]={C_INK,prot?C_TER:C_INK,prot?C_TER:RGB(255,138,138)};
 sheetOpen(items[focus].name,o,c,3,optChosen);
}

// ---- drawing ----
static int kindIcon(int k){
 static const int m[]={IC_FOLDER_12,IC_GAMECONTROLLER_12,IC_DISC_12,IC_FILE_12,IC_MUSICNOTE_12,IC_IMAGE_12,IC_FILMSLATE_12,IC_FILETEXT_12,IC_FILE_12};
 return m[k];
}
static void when(char*o,int n,const ScePspDateTime*t){
 // Only recent changes are worth a line: "Today, 18:49", "Yesterday, 09:10", "Mon, 10:02".
 o[0]=0;u64 a=0,b=0;ScePspDateTime x=*t;x.hour=x.minute=x.second=0;x.microsecond=0;ScePspDateTime y=st.t;y.hour=y.minute=y.second=0;y.microsecond=0;
 if(t->year<1990||sceRtcGetTick(&x,&a)<0||sceRtcGetTick(&y,&b)<0)return;
 long long d=(long long)(b-a)/86400000000LL;
 static const char*const wd[]={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
 if(d==0)snprintf(o,n,T("Today, %02d:%02d"),t->hour,t->minute);
 else if(d==1)snprintf(o,n,T("Yesterday, %02d:%02d"),t->hour,t->minute);
 else if(d>1&&d<7)snprintf(o,n,"%s, %02d:%02d",T(wd[sceRtcGetDayOfWeek(t->year,t->month,t->day)%7]),t->hour,t->minute);
}
static void detail(int i,char*o,int n){
 const FItem*f=&items[i];
 if(f->kind==K_FOLDER){
  if(f->items<0){snprintf(o,n,T("Folder"));return;}
  snprintf(o,n,f->items==1?T("Folder \xc2\xb7 1 item"):f->items?T("Folder \xc2\xb7 %d items"):T("Folder \xc2\xb7 empty"),f->items);return;
 }
 char sz[24],w[64];fmtSize(sz,sizeof sz,f->size);when(w,sizeof w,&f->mtime);
 if(w[0])snprintf(o,n,"%s \xc2\xb7 %s \xc2\xb7 %s",T(kindName[f->kind]),sz,w);else snprintf(o,n,"%s \xc2\xb7 %s",T(kindName[f->kind]),sz);
}
static void breadcrumb(void){
 // "Memory Stick > PSP > GAME > Briarwatch", right-aligned; leading parts give way to "..." if too long.
 const char*seg[24];int n=0;static char buf[256];strncpy(buf,cwd+5,sizeof buf-1);
 seg[n++]=T("Memory Stick");
 for(char*t=strtok(buf,"/");t&&n<24;t=strtok(NULL,"/"))seg[n++]=t;
 int first=0,sep=16;
 for(;;){
  int w=0;for(int i=first;i<n;i++)w+=textW(F_DATE,seg[i])+(i>first?sep:0);
  if(first>0)w+=textW(F_DATE,"...")+sep;
  if(w<=300||first>=n-1)break;
  first++;
 }
 int x=462;
 for(int i=n-1;i>=first;i--){
  x-=text(F_DATE,x,35,18,seg[i],i==n-1?C_INK:C_SEC,2,i==n-1?220:0);
  if(i>first||first>0){x-=13;icon(IC_CARETRIGHT_9,x+2,39,C_TER);x-=4;}
 }
 if(first>0)text(F_DATE,x,35,18,"...",C_SEC,2,0);
}
static void storageCard(void){
 int x=310,y=TOP,w=152;
 rrect(x,y,w,172,10,C_SURF);
 text(F_NAME,x+12,y+9,18,T("Memory Stick"),C_INK,0,w-24);
 char a[24],b[24],l[128];
 const Storage*s=&storage;
 unsigned long long used=s->total>s->freeB?s->total-s->freeB:0;
 if(s->ready){fmtSize(a,sizeof a,used);fmtSize(b,sizeof b,s->total);snprintf(l,sizeof l,T("%s used of %s"),a,b);}
 else{fmtFree(a,sizeof a);snprintf(l,sizeof l,T("%s free \xc2\xb7 counting..."),a);}
 text(F_META,x+12,y+28,14,l,C_SEC,0,w-24);
 unsigned ar=C_AMBER&255,ag=C_AMBER>>8&255,ab=C_AMBER>>16&255;   // the accent, then two darker steps of it
 unsigned col[4]={C_AMBER,RGB((ar*18+13*7)/25,(ag*18+14*7)/25,(ab*18+17*7)/25),RGB((ar*12+13*13)/25,(ag*12+14*13)/25,(ab*12+17*13)/25),RGB(127,132,142)};
 static const char*const lab[5]={"Games","Video","Music","Other","Free"};
 unsigned long long v[5]={s->games,s->video,s->music,s->other+s->photos,s->freeB};
 int bx=x+12,by=y+48,bw=w-24;
 rrect(bx,by,bw,7,3.5f,C_SURF2);
 if(s->ready&&s->total){
  // segments with 1 px gaps; the ends rounded by drawing inside a clip of the rounded track
  int cx=bx;
  gfxClip(bx,by,bx+bw,by+7);
  for(int i=0;i<4;i++){
   int sw=(int)((double)v[i]/s->total*bw+.5);if(v[i]&&sw<2)sw=2;
   if(cx+sw>bx+bw)sw=bx+bw-cx;
   if(sw>0){if(i==0)rrect(cx,by,sw+4,7,3.5f,col[i]);else rect(cx,by,sw,7,col[i]);rect(cx+sw-1,by,1,7,C_SURF);}
   cx+=sw;
  }
  rect(cx,by,bw-(cx-bx),7,C_SURF2);
  gfxClip(0,0,SCR_W,SCR_H);
 }
 for(int i=0;i<5;i++){
  int ly=y+72+i*20;
  if(i<4)rrect(x+14,ly+5,7,7,3.5f,col[i]);else ring(x+15,ly+6,5,5,2.5f,1,C_TER);
  text(F_DATE,x+28,ly,17,T(lab[i]),C_INK,0,0);
  if(s->ready){fmtSize(a,sizeof a,v[i]);text(F_DATE,x+w-12,ly,17,a,C_SEC,2,0);}
 }
}

void filesFrame(int nav,unsigned pressed){
 // rename result (Sony's keyboard has closed)
 if(renaming&&!oskBusy()){
  renaming=0;char nn[112];
  if(oskResult(nn,sizeof nn)&&strcmp(nn,renameOld)){
   char p[256];fsJoin(p,sizeof p,cwd,renameOld);int r=fsRename(p,nn);
   if(r<0){char m[260];
    if(r==-3)snprintf(m,sizeof m,T("There's already something called %s here."),nn);else snprintf(m,sizeof m,T("Couldn't rename it (0x%08X)."),(unsigned)r);
    toast(m,2400);}
   else{load(nn);toast(T("Renamed"),1200);}
  }
 }
 if(busyJob){
  int d,t,r;
  if(!fsJob(&d,&t,&r)){
   busyJob=0;char m[260];
   if(r<0)snprintf(m,sizeof m,T("Couldn't delete everything (0x%08X)."),(unsigned)r);else snprintf(m,sizeof m,T("Deleted %s"),busyName);
   toast(m,2000);int f=focus;load(NULL);focus=f<nItems?f:nItems-1;if(focus<0)focus=0;place(1);fsStorageStart();
  }
  nav=0;pressed=0;
 }
 if(renaming){nav=0;pressed=0;}
 int moved=0;
 if(nav&NAV_UP&&focus>0){focus--;moved=1;}
 if(nav&NAV_DOWN&&focus<nItems-1){focus++;moved=1;}
 if(nav&NAV_LEFT&&focus>0){focus=focus>VISIBLE?focus-VISIBLE:0;moved=1;}
 if(nav&NAV_RIGHT&&focus<nItems-1){focus=focus+VISIBLE<nItems?focus+VISIBLE:nItems-1;moved=1;}
 if(moved){place(0);sfx(SFX_MOVE);}
 if(pressed&PSP_CTRL_CROSS&&nItems){sfx(SFX_OK);openItem(focus);if(screen!=SCR_FILES)return;}
 else if(pressed&PSP_CTRL_TRIANGLE){sfx(SFX_OK);options();}
 else if(pressed&PSP_CTRL_CIRCLE){sfx(SFX_BACK);up();if(screen!=SCR_FILES)return;}

 // Count one folder's items per frame, the visible ones first.
 int s=(int)(animVal(&scrollA)+.5f);
 for(int i=s/ROW;i<nItems&&i<s/ROW+VISIBLE+1;i++)if(items[i].kind==K_FOLDER&&items[i].items<0){char p[256];path(p,sizeof p,i);items[i].items=fsCountItems(p);break;}

 groundFlat();
 statusBar();
 pageTitle(T("Files"));
 breadcrumb();

 gfxClip(0,TOP-3,300,238);
 if(!nItems)text(F_ROW,18+LIST_W/2,TOP+70,18,listErr?T("This folder can't be read"):T("This folder is empty"),C_SEC,1,0);
 float ry=animVal(&ringA.y);
 for(int i=s/ROW;i<nItems&&i<s/ROW+VISIBLE+1;i++){
  int y=TOP+i*ROW-s,f=i==focus;
  if(f)rrect(18,(int)(ry+.5f),LIST_W,33,8,C_INK);
  int fy=f?(int)(ry+.5f):y;  // the focused row's content rides with the white row
  unsigned ink=f?C_DARK:C_INK,sec=f?RGB(70,74,82):C_SEC;
  rrect(24,fy+4,24,24,6,f?RGB(222,223,227):C_SURF);
  char p[256],why[8];path(p,sizeof p,i);
  int prot=fsProtected(p,why,sizeof why);
  int ic=kindIcon(items[i].kind);
  icon(ic,24+(24-iconW(ic))/2,fy+4+(24-iconH(ic))/2,f?C_DARK:RGB(200,203,210));
  text(F_FILE,58,fy+2,16,items[i].name,ink,0,prot?186:200);
  if(prot)icon(IC_LOCK_12,58+textW(F_FILE,items[i].name)+5>250?250:58+textW(F_FILE,items[i].name)+5,fy+4,f?RGB(110,114,122):C_TER);
  char d[160];detail(i,d,sizeof d);
  text(F_META,58,fy+17,13,d,sec,0,212);
  if(items[i].kind==K_FOLDER)icon(IC_CARETRIGHT_9,276,fy+12,f?C_DARK:C_TER);
 }
 gfxClip(0,0,SCR_W,SCR_H);
 storageCard();

 if(busyJob){int d,t,r;fsJob(&d,&t,&r);char m[240];snprintf(m,sizeof m,T("Deleting %s... %d of %d"),busyName,d,t);
  rect(0,240,SCR_W,32,C_SURF);text(F_TOAST,16,240,32,m,C_INK,0,448);
  rect(0,240,t?SCR_W*d/t:0,2,C_AMBER);return;}
 Hint h[]={{'x',T("Open")},{'t',T("Options")},{'o',T("Back")}};
 bottomStrip(h,3);
}

// ---- text viewer ----
#define TXT_MAX (48*1024)
static char txt[TXT_MAX+1],txtName[112];static int txtLen;
static int lineStart[4096],nLines,txtTop;static Anim txtScroll;
void textOpen(const char*p){
 SceUID fd=sceIoOpen(p,PSP_O_RDONLY,0);txtLen=0;
 if(fd>=0){txtLen=sceIoRead(fd,txt,TXT_MAX);sceIoClose(fd);if(txtLen<0)txtLen=0;}
 txt[txtLen]=0;
 const char*s=strrchr(p,'/');strncpy(txtName,s?s+1:p,sizeof txtName-1);
 // wrap to the page width
 nLines=0;int i=0;
 while(i<txtLen&&nLines<4096){
  lineStart[nLines++]=i;int w=0,lastSp=-1,j=i;
  while(j<txtLen&&txt[j]!='\n'){
   char c=txt[j];if(c=='\r'||c=='\t'){txt[j]=' ';c=' ';}
   char one[2]={c,0};w+=textW(F_META,one);
   if(c==' ')lastSp=j;
   if(w>440){if(lastSp>i){j=lastSp+1;}break;}
   j++;
  }
  if(j<txtLen&&txt[j]=='\n')j++;
  i=j;
 }
 txtTop=0;animSet(&txtScroll,0);
 go(SCR_TEXT);
}
void textFrame(int nav,unsigned pressed){
 int page=12;
 if(nav&NAV_DOWN&&txtTop<nLines-page)txtTop++;
 if(nav&NAV_UP&&txtTop>0)txtTop--;
 if(nav&NAV_RIGHT||pressed&PSP_CTRL_RTRIGGER){txtTop+=page;if(txtTop>nLines-page)txtTop=nLines-page;if(txtTop<0)txtTop=0;}
 if(nav&NAV_LEFT||pressed&PSP_CTRL_LTRIGGER){txtTop-=page;if(txtTop<0)txtTop=0;}
 animTo(&txtScroll,txtTop*14,FOCUS_MS);
 if(pressed&PSP_CTRL_CIRCLE){sfx(SFX_BACK);screen=SCR_FILES;return;}
 groundFlat();statusBar();
 text(F_TITLE,18,28,28,txtName,C_INK,0,300);
 char m[96],sz[24];fmtSize(sz,sizeof sz,txtLen);snprintf(m,sizeof m,T("%d lines \xc2\xb7 %s"),nLines,sz);
 text(F_DATE,462,35,18,m,C_SEC,2,0);
 int s=(int)(animVal(&txtScroll)+.5f);
 gfxClip(0,TOP-2,SCR_W,TOP+12*14);  // whole lines only, nothing half-hidden under the strip
 for(int l=s/14;l<nLines&&l<s/14+14;l++){
  char b[200];int a=lineStart[l],e=l+1<nLines?lineStart[l+1]:txtLen,n=e-a;if(n>199)n=199;
  memcpy(b,txt+a,n);b[n]=0;while(n>0&&(b[n-1]=='\n'||b[n-1]==' '))b[--n]=0;
  text(F_META,20,TOP+l*14-s,14,b,RGB(214,216,221),0,0);
 }
 if(!nLines)text(F_ROW,240,TOP+60,18,T("This file is empty"),C_SEC,1,0);
 gfxClip(0,0,SCR_W,SCR_H);
 if(nLines>page){int th=174*page/nLines;if(th<12)th=12;int ty=TOP+(174-th)*txtTop/(nLines-page);rrect(466,ty,3,th,1.5f,C_SURF2);}
 Hint h[]={{'<',T("Page")},{'o',T("Back")}};
 bottomStrip(h,2);
}
