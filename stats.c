// Statistics: total play time, the last seven days, and the games by time played. The figures come from state.c: the time
// between a launch and the next start of OrbitOS.
#include <pspctrl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
#include "ui.h"
#include "sys.h"
#include "state.h"
#include "music.h"
#include "build/font.h"

#define SHOWN 5
typedef struct{const char*path;unsigned total;}Row;
static Row r[64];static int n,first;static unsigned sum,week[7];
static int byTime(const void*a,const void*b){const Row*x=a,*y=b;return x->total<y->total?1:x->total>y->total?-1:strcmp(x->path,y->path);}
void statsEnter(void){
 n=0;first=0;sum=0;const char*p;unsigned t;
 for(int i=0;n<64&&(p=stateGame(i,&t));i++)if(t){r[n].path=p;r[n++].total=t;sum+=t;}
 qsort(r,n,sizeof*r,byTime);stateWeek(week);
}
// A game that is no longer on the card: its folder's or its file's name.
static void nameOf(const char*p,char*o,int len){
 char b[256];snprintf(b,sizeof b,"%s",p);char*s=strrchr(b,'/');
 if(s&&!strcasecmp(s+1,"EBOOT.PBP")){*s=0;s=strrchr(b,'/');}
 snprintf(o,len,"%s",s?s+1:b);
}
void statsFrame(int nav,unsigned pressed){
 if(nav&NAV_DOWN&&first+SHOWN<n){first++;sfx(SFX_MOVE);}
 if(nav&NAV_UP&&first>0){first--;sfx(SFX_MOVE);}
 if(pressed&PSP_CTRL_CIRCLE){sfx(SFX_BACK);go(SCR_GAMES);return;}
 groundFlat();statusBar();pageTitle(T("Statistics"));
 Hint h[]={{'o',T("Back")}};char s[128];
 if(!n){
  rrect(18,62,444,172,12,C_SURF);icon(IC_GAUGE_13,240-iconW(IC_GAUGE_13)/2,106,C_TER);
  text(F_NAME,240,130,18,T("No play time yet"),C_INK,1,420);
  text(F_META,240,152,14,T("Start a game from " WORDMARK ": its time shows up here."),C_SEC,1,420);
  bottomStrip(h,1);return;
 }
 rrect(18,62,200,172,12,C_SURF);
 text(F_META,32,72,14,T("Total play time"),C_SEC,0,172);
 fmtDuration(s,sizeof s,sum);text(F_TITLE,32,87,28,s,C_INK,0,172);
 snprintf(s,sizeof s,T("Games: %d"),n);text(F_META,32,117,14,s,C_SEC,0,172);
 rect(32,138,172,1,C_SURF2);
 unsigned most=1,ws=0;for(int i=0;i<7;i++){ws+=week[i];if(week[i]>most)most=week[i];}
 int lw=text(F_META,32,144,14,T("Last 7 days"),C_SEC,0,0);
 if(ws){fmtDuration(s,sizeof s,ws);text(F_META,204,144,14,s,C_INK,2,166-lw);}
 static const char*const wd[]={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
 int dow=sceRtcGetDayOfWeek(st.t.year,st.t.month,st.t.day);
 for(int i=0;i<7;i++){  // today on the right
  int ago=6-i,cx=44+i*25,bh=(int)(46ull*week[ago]/most);if(week[ago]&&bh<4)bh=4;
  rect(cx-7,212,14,1,C_SURF2);if(bh)rrect(cx-7,212-bh,14,bh,3,ago?withAlpha(C_AMBER,.55f):C_AMBER);
  text(F_SMALL,cx,216,13,T(wd[(dow+7-ago)%7]),ago?C_SEC:C_INK,1,25);
 }
 for(int i=first;i<n&&i<first+SHOWN;i++){
  int y=62+(i-first)*35,e=findGame(r[i].path);char nm[128];
  if(e>=0){gameIcon(e,232,y+2,28,7,2);snprintf(nm,sizeof nm,"%s",entries[e].title);}
  else{rrect(232,y+2,28,28,7,C_SURF2);icon(IC_GAMECONTROLLER_12,232+(28-iconW(IC_GAMECONTROLLER_12))/2,y+16-iconH(IC_GAMECONTROLLER_12)/2,C_TER);nameOf(r[i].path,nm,sizeof nm);}
  fmtDuration(s,sizeof s,r[i].total);int tw=text(F_META,462,y+4,14,s,C_SEC,2,0);
  text(F_ROW,270,y+2,18,nm,C_INK,0,192-tw-8);
  int w=(int)(192ull*r[i].total/r[0].total);if(w<4)w=4;
  rrect(270,y+24,192,4,2,C_SURF2);rrect(270,y+24,w,4,2,C_AMBER);
 }
 if(n>SHOWN){snprintf(s,sizeof s,T("%d of %d"),first+SHOWN,n);text(F_DATE,462,35,18,s,C_SEC,2,0);}
 bottomStrip(h,1);
}