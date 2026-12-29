// Home: featured card (last played game, Play) then the app tiles, in one row that scrolls (v4 shelf-home).
#include <pspctrl.h>
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "ui.h"
#include "sys.h"
#include "build/font.h"
#include "music.h"
#include "img.h"
#include "fs.h"
#include "state.h"
#include "build/tiles.h"

#define ITEMS 7
#define ROW_Y 62
static const char*const tileName[ITEMS]={"","Games","Music","Videos","Photos","Files","Settings"};
static int focus;
static BoxAnim ringA;
static Anim scrollA;

static int itemX(int i){return i==0?18:238+(i-1)*116;}
static int itemW(int i){return i==0?208:104;}
static int itemH(int i){return i==0?172:124;}
static void place(int snap){
 int x=itemX(focus),w=itemW(focus);float s=scrollA.to;
 if(x+w-s>462)s=x+w-462;
 if(x-s<18)s=x-18;
 if(s<0)s=0;
 if(snap)animSet(&scrollA,s);else animTo(&scrollA,s,FOCUS_MS);
 boxTo(&ringA,x-(int)s,ROW_Y,w,itemH(focus),focus==0?12:9,snap);
}
void homeEnter(void){place(1);}

static void featured(int g,int x){
 rrect(x,ROW_Y,208,172,12,C_GLASS);
 if(g<0){text(F_TILE,x+104,ROW_Y+52,15,T("No games on the card"),C_SEC,1,0);return;}
 const Entry*e=&entries[g];
 gameArt(g,x,ROW_Y,208,124,12,1,3);
 int iy=ROW_Y+124;
 gameIcon(g,x+10,iy+10,28,7,2);
 int pw=playPill(x+198,iy+24,T("Play"));
 int tx=x+47,mw=x+198-pw-9-tx;
 char meta[128];gameMetaFit(e,meta,sizeof meta,mw);
 text(F_NAME,tx,iy+8,17,e->title,C_INK,0,mw);
 text(F_META,tx,iy+25,13,meta,C_SEC,0,mw);
}
// ---- M4 tile art: every tile is filled, with content where there is some and a drawn tile where there isn't.
// Each tile also says what the screen background should be while it is focused (option 1).
static const Tex*drawn(int k){
 static Tex t[TILE_COUNT];
 if(!t[k].px)t[k]=(Tex){(void*)tilePx[k],TILE_W,TILE_H,TILE_W,128,128,0};
 return &t[k];
}
static void drawnTile(int k,int x,int foc){
 image(drawn(k),0,0,TILE_W,TILE_H,x,ROW_Y,104,124,9,0,0xFFFFFFFF,0);
 if(foc)bgWantFlat(tileGround[k]);
}
static unsigned songHash(const char*p){unsigned h=2166136261u;for(;*p;p++)h=(h^(unsigned char)*p)*16777619u;return h&0x7FFFFFFF;}
// The song whose cover stands for Music: the one playing, else the last one played, else the first song
// that has a cover. -1: nothing with a cover (yet).
static const Tex*musicArt(int*track){
 static int seenN=-1,probe,last=-1;static char noArt[192];
 if(seenN!=nTracks){seenN=nTracks;probe=0;last=-1;noArt[0]=0;
  int want=stateGet("song",0);
  if(want)for(int i=0;i<nTracks;i++)if((int)songHash(tracks[i].path)==want){last=i;break;}}
 int pref=musicCur()>=0?musicCur():last;
 if(pref>=0&&pref<nTracks&&strcmp(noArt,tracks[pref].path)){
  const Tex*c=imgGet(tracks[pref].path,IMG_ID3,256,2);
  if(c){*track=pref;return c;}
  if(imgMissing(tracks[pref].path,IMG_ID3,256))strncpy(noArt,tracks[pref].path,sizeof noArt-1);
 }
 while(probe<nTracks&&imgMissing(tracks[probe].path,IMG_ID3,256))probe++;
 if(probe<nTracks){const Tex*c=imgGet(tracks[probe].path,IMG_ID3,256,1);if(c){*track=probe;return c;}}
 return NULL;
}
static void tile(int i,int x,int g,int foc){
 char meta[128];
 switch(i){
  case 1:{  // Games: the next two games' own icons, stacked
   int other[2],n=0;
   for(int k=0;k<nGames&&n<2;k++)if(games[k]!=g)other[n++]=games[k];
   if(n==2){gameCover(other[0],x,ROW_Y,104,60,9,2);gameCover(other[1],x,ROW_Y+64,104,60,9,2);}
   else if(n==1)gameCover(other[0],x,ROW_Y,104,124,9,2);
   else if(g>=0)gameCover(g,x,ROW_Y,104,124,9,2);
   else{rrect(x,ROW_Y,104,124,9,C_GLASS);icon(IC_GAMECONTROLLER_34,x+35,ROW_Y+45,withAlpha(C_INK,.85f));}
   if(foc)bgWant(g);
   snprintf(meta,sizeof meta,nGames==1?T("1 game"):T("%d games"),nGames);break;}
  case 2:{int t=-1;const Tex*c=nTracks?musicArt(&t):NULL;
   if(c){imageCover(c,x,ROW_Y,104,124,9,0,0xFFFFFFFF);if(foc)bgWantImg(tracks[t].path,IMG_ID3,tileGround[TILE_MUSIC]);}
   else drawnTile(TILE_MUSIC,x,foc);
   if(musicCur()>=0)snprintf(meta,sizeof meta,"%s",trackTitle(musicCur()));
   else if(!libState)strcpy(meta,T("Looking..."));
   else snprintf(meta,sizeof meta,nTracks==1?T("1 song"):nTracks?T("%d songs"):T("No songs yet"),nTracks);
   break;}
  case 3:{  // Videos: the newest video that has a thumbnail beside it (.THM, as the PSP and tools/make_video_thumbs.sh write)
   const Tex*c=NULL;const char*p="";
   for(int k=0;k<videoCount()&&k<24&&!c;k++){p=videoThumb(k);
    if(p[0]&&!imgMissing(p,IMG_FILE,256)){c=imgGet(p,IMG_FILE,256,1);break;}}
   if(c){imageCover(c,x,ROW_Y,104,124,9,0,0xFFFFFFFF);if(foc)bgWantImg(p,IMG_FILE,tileGround[TILE_VIDEOS]);}
   else drawnTile(TILE_VIDEOS,x,foc);
   snprintf(meta,sizeof meta,videoCount()==1?T("1 video"):videoCount()?T("%d videos"):T("No videos yet"),videoCount());break;}
  case 4:{  // Photos: the four newest as a mosaic, or the newest alone when there are fewer
   const char*p[4];int n=0,pc=photoCount();
   for(int k=0;k<pc&&k<12&&n<4;k++)if(!imgMissing(photoPath(k),IMG_FILE,128))p[n++]=photoPath(k);
   if(n==4){
    for(int k=0;k<4;k++){int cx=x+(k%2)*54,cy=ROW_Y+(k/2)*64;const Tex*c=imgGet(p[k],IMG_FILE,128,1);
     if(c)imageCover(c,cx,cy,50,60,7,0,0xFFFFFFFF);else rrect(cx,cy,50,60,7,C_GLASS);}
    if(foc)bgWantImg(p[0],IMG_FILE,tileGround[TILE_PHOTOS]);
   }else if(n){const Tex*c=imgGet(p[0],IMG_FILE,256,1);
    if(c)imageCover(c,x,ROW_Y,104,124,9,0,0xFFFFFFFF);else rrect(x,ROW_Y,104,124,9,C_GLASS);
    if(foc)bgWantImg(p[0],IMG_FILE,tileGround[TILE_PHOTOS]);
   }else drawnTile(TILE_PHOTOS,x,foc);
   snprintf(meta,sizeof meta,pc==1?T("1 photo"):pc?T("%d photos"):T("No photos yet"),pc);break;}
  case 5:{char sz[24];fmtFree(sz,sizeof sz);snprintf(meta,sizeof meta,T("%s free"),sz);
   drawnTile(TILE_FILES,x,foc);break;}
  default:strcpy(meta,T("Sound, USB, about"));drawnTile(TILE_SETTINGS,x,foc);break;
 }
 text(F_TILE,x,ROW_Y+129,15,T(tileName[i]),C_INK,0,104);
 text(F_META,x,ROW_Y+144,12,meta,C_SEC,0,104);
}

void homeFrame(int nav,unsigned pressed){
 int g=lastGame();
 if(nav&NAV_LEFT&&focus>0){focus--;place(0);sfx(SFX_MOVE);}
 if(nav&NAV_RIGHT&&focus<ITEMS-1){focus++;place(0);sfx(SFX_MOVE);}
 if(pressed&PSP_CTRL_CROSS){
  sfx(SFX_OK);
  static const int dest[ITEMS]={-1,SCR_GAMES,SCR_MUSIC,SCR_VIDEOS,SCR_PHOTOS,SCR_FILES,SCR_SETTINGS};
  if(focus==0){if(g>=0)launchGame(g);else toast(T("No games on the memory stick"),2000);}
  else{go(dest[focus]);return;}
 }

 // Background (option 1): the focused item's own art. The focused tile says what that is as it is drawn
 // (bgWant*), which the next frame's bgDraw picks up: one frame late, inside a 200 ms crossfade.
 if(focus==0)bgWant(g);
 // A picture of one's own takes the place of all that, as long as it can be read.
 const char*wall=stateWall();if(wall[0]&&!imgMissing(wall,IMG_FILE,480))bgWantImg(wall,IMG_FILE,C_GROUND);
 int s=(int)(animVal(&scrollA)+.5f);
 bgDraw();
 statusBar();
 pageTitle(T("Home"));
 char d[64];int dow=sceRtcGetDayOfWeek(st.t.year,st.t.month,st.t.day);
 fmtDay(d,sizeof d,dow,st.t.day,st.t.month);
 text(F_DATE,462,35,18,d,C_SEC,2,0);

 for(int i=0;i<ITEMS;i++){
  int x=itemX(i)-s;
  if(x>SCR_W||x+itemW(i)<0)continue;
  if(i==0)featured(g,x);else tile(i,x,g,i==focus);
 }
 focusRing(&ringA,0,0);
 Hint h[]={{'x',focus==0?T("Play"):T("Open")},{'S',T("Menu")}};
 bottomStrip(h,2);
}
