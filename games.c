// Games: filter pills, the featured card (last played, or the first game in the filter), then every other game
// as a cover in a two-column grid that scrolls (v4 shelf-games). The focused game's art is the background.
#include <pspctrl.h>
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "ui.h"
#include "art.h"
#include "sys.h"
#include "build/font.h"
#include "music.h"
#include "backup.h"

#define TOP 62
#define GRID_X 268
#define GRID_BOTTOM 236  // the bottom strip starts at 240; nothing of a third row may show above it
static const char*const pills[]={"All","Homebrew","PSP","PS1"};
static int filter,featuredE=-1,grid[MAX_ENTRIES],nGrid,focus=-1;  // focus -1: the featured card
static BoxAnim ringA;
static Anim scrollA;

static int match(const Entry*e){
 switch(filter){case 1:return e->type==T_HOMEBREW;case 2:return e->type==T_PSN||e->type==T_ISO||e->type==T_CSO;case 3:return e->type==T_PS1;}
 return 1;
}
static void rebuild(void){
 int lg=lastGame();featuredE=-1;nGrid=0;
 if(lg>=0&&match(&entries[lg]))featuredE=lg;
 for(int i=0;i<nGames;i++){int e=games[i];if(!match(&entries[e]))continue;
  if(featuredE<0)featuredE=e;else if(e!=featuredE)grid[nGrid++]=e;}
 focus=-1;
}
static int cellX(int i){return GRID_X+(i%2)*102;}
static int cellY(int i){return TOP+(i/2)*88;}
static void place(int snap){
 float s=scrollA.to;
 if(focus>=0){
  // Whole rows only: two rows fit, so the focused row is kept as the first or second one shown.
  int row=focus/2;
  if(row*88<s)s=row*88;
  if(row*88>s+88)s=(row-1)*88;
 }
 if(snap)animSet(&scrollA,s);else animTo(&scrollA,s,FOCUS_MS);
 if(focus<0)boxTo(&ringA,18,TOP,236,172,12,snap);
 else boxTo(&ringA,cellX(focus),cellY(focus)-(int)s,92,52,9,snap);
}
void gamesEnter(void){filter=0;rebuild();animSet(&scrollA,0);place(1);}
static int focusedEntry(void){return focus<0?featuredE:grid[focus];}

static void more(int i){if(i==0)go(SCR_STATS);else if(i==1)backupOpen(SCR_GAMES);}
void gamesFrame(int nav,unsigned pressed){
 int moved=0;
 if(pressed&(PSP_CTRL_LTRIGGER|PSP_CTRL_RTRIGGER)){
  filter=(filter+(pressed&PSP_CTRL_RTRIGGER?1:3))%4;rebuild();animSet(&scrollA,0);moved=1;
 }else if(focus<0){
  if(nav&NAV_RIGHT&&nGrid){int row=(int)(scrollA.to/88+.5f);focus=row*2<nGrid?row*2:0;moved=1;}
 }else{
  int col=focus%2;
  if(nav&NAV_LEFT){focus=col?focus-1:-1;moved=1;}
  else if(nav&NAV_RIGHT&&!col&&focus+1<nGrid){focus++;moved=1;}
  else if(nav&NAV_UP&&focus>=2){focus-=2;moved=1;}
  else if(nav&NAV_DOWN){if(focus+2<nGrid){focus+=2;moved=1;}else if((focus/2+1)*2<nGrid){focus=nGrid-1;moved=1;}}
 }
 if(moved){place(0);sfx(SFX_MOVE);}
 if(pressed&PSP_CTRL_CIRCLE){sfx(SFX_BACK);go(SCR_HOME);return;}
 if(pressed&PSP_CTRL_CROSS&&focusedEntry()>=0){sfx(SFX_OK);launchGame(focusedEntry());}

 if(pressed&PSP_CTRL_TRIANGLE){static const char*const o[]={"Statistics","Saved games"};sfx(SFX_OK);sheetOpen("Games",o,NULL,2,more);}

 int fe=focusedEntry();
 bgWant(fe);
 // Fetch the neighbours' backgrounds early so the crossfade can start at once.
 if(focus>=0){if(focus+1<nGrid)artGet(grid[focus+1],ART_PIC1,1);if(focus>0)artGet(grid[focus-1],ART_PIC1,1);}
 else if(nGrid)artGet(grid[0],ART_PIC1,1);
 bgDraw();
 statusBar();
 pageTitle(T("Games"));
 // Filter pills, right-aligned: the chosen one filled white.
 int x=462;
 for(int i=3;i>=0;i--){
  const char*pl=T(pills[i]);int w=textW(F_PILL,pl)+18;x-=w;
  rrect(x,35,w,18,9,i==filter?C_INK:C_GLASS);
  text(F_PILL,x+9,37,14,pl,i==filter?C_DARK:C_SEC,0,0);
  x-=5;
 }

 if(featuredE>=0){
  const Entry*e=&entries[featuredE];
  rrect(18,TOP,236,172,12,C_GLASS);
  gameArt(featuredE,18,TOP,236,124,12,1,focus<0?3:2);
  int iy=TOP+124;
  gameIcon(featuredE,28,iy+10,28,7,2);
  int pw=playPill(244,iy+24,T("Play"));
  int mw=244-pw-9-65;
  char meta[128];gameMetaFit(e,meta,sizeof meta,mw);
  text(F_NAME,65,iy+8,17,e->title,C_INK,0,mw);
  text(F_META,65,iy+25,13,meta,C_SEC,0,mw);
 }else{
  char m[128];
  if(filter)snprintf(m,sizeof m,T("No %s games on the card"),pills[filter]);else strcpy(m,T("No games on the card"));
  text(F_TILE,136,TOP+78,15,m,C_SEC,1,0);
 }

 int s=(int)(animVal(&scrollA)+.5f);
 gfxClip(0,TOP-2,SCR_W,GRID_BOTTOM);
 for(int i=0;i<nGrid;i++){
  int cx=cellX(i),cy=cellY(i)-s;
  if(cy>GRID_BOTTOM||cy+84<TOP-2)continue;
  const Entry*e=&entries[grid[i]];
  gameCover(grid[i],cx,cy,92,52,9,2);
  char meta[128];char sz[24];
  fmtSize(sz,sizeof sz,e->size);snprintf(meta,sizeof meta,"%s \xc2\xb7 %s",typeShort(e),sz);
  text(F_TILE,cx,cy+57,15,e->title,C_INK,0,92);
  text(F_META,cx,cy+72,12,meta,C_SEC,0,92);
 }
 gfxClip(0,0,SCR_W,SCR_H);
 if(fe>=0)focusRing(&ringA,0,0);
 Hint h[]={{'x',T("Play")},{'o',T("Back")},{'L',T("Filter")},{'t',T("Options")}};
 bottomStrip(h,4);
}
