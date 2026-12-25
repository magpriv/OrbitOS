// Music (v4 shelf-music): one flat colour taken from the cover, the cover large on the left, song, artist,
// a thin progress line with times, plain transport icons around one round white play/pause, and T("Up next").
// ← → move along the transport row, ✕ presses the focused control; L R skip, □ shuffle, △ the song list.
#include <pspctrl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "state.h"
#include "app.h"
#include "ui.h"
#include "music.h"
#include "img.h"
#include "sys.h"
#include "build/font.h"
#define PLAYSONG (lang?T("Play song"):T("Play"))   // "play" a song and "play" a game are different words elsewhere

static int ctl=2,listMode,lfocus,backTo=SCR_HOME;   // ctl: 0 shuffle, 1 prev, 2 play/pause, 3 next, 4 repeat
static BoxAnim ringA;static Anim lscroll;
static int tintFor=-2;static unsigned tint=RGB(28,31,38);
static Anim tintR,tintG,tintB;
static const int ctlX[5]={198,255,324,393,450};

static void placeRing(int snap){
 if(ctl==2)boxTo(&ringA,324-19,164-19,38,38,19,snap);
 else boxTo(&ringA,ctlX[ctl]-14,164-14,28,28,14,snap);
}
void musicEnter(void){
 if(screen!=SCR_MUSIC)backTo=screen;
 listMode=0;ctl=2;placeRing(1);
}

// The ground: the hue of the cover's sky (its top third), dark; colourless covers fall back to graphite.
static unsigned coverTint(const Tex*t){
 unsigned r=0,g=0,b=0,n=0;const unsigned char*p=t->px;
 for(int y=0;y<t->h*3/10;y+=2)for(int x=0;x<t->w;x+=2){const unsigned char*q=p+(y*t->tbw+x)*4;r+=q[0];g+=q[1];b+=q[2];n++;}
 if(!n)return RGB(28,31,38);
 float R=r/(255.f*n),G=g/(255.f*n),B=b/(255.f*n);
 float mx=R>G?(R>B?R:B):(G>B?G:B),mn=R<G?(R<B?R:B):(G<B?G:B),d=mx-mn,s=mx>0?d/mx:0,hh=0;
 if(d>0){if(mx==R)hh=(G-B)/d;else if(mx==G)hh=2+(B-R)/d;else hh=4+(R-G)/d;hh*=60;if(hh<0)hh+=360;}
 // As the mock-up (lib4.cover_colour): the sky's hue at a fixed saturation .45 and value .24. A cover with
 // no colour to speak of (black and white) has no hue, so it gets the flat graphite instead.
 if(s<.04f)return RGB(28,31,38);
 s=.45f;float v=.24f;
 float c=v*s,x=c*(1-fabsf(fmodf(hh/60,2)-1)),m=v-c,rr,gg,bb;
 if(hh<60){rr=c;gg=x;bb=0;}else if(hh<120){rr=x;gg=c;bb=0;}else if(hh<180){rr=0;gg=c;bb=x;}
 else if(hh<240){rr=0;gg=x;bb=c;}else if(hh<300){rr=x;gg=0;bb=c;}else{rr=c;gg=0;bb=x;}
 return RGB((int)((rr+m)*255),(int)((gg+m)*255),(int)((bb+m)*255));
}
static void updateTint(int t){
 if(t!=tintFor){
  const Tex*c=t>=0?imgGet(tracks[t].path,IMG_ID3,256,3):NULL;
  int known=c||t<0||imgMissing(tracks[t].path,IMG_ID3,256);
  if(known){
   tint=c?coverTint(c):RGB(28,31,38);tintFor=t;
   animTo(&tintR,tint&255,FADE_MS*2);animTo(&tintG,tint>>8&255,FADE_MS*2);animTo(&tintB,tint>>16&255,FADE_MS*2);
  }
 }
}

static void act(int c){
 int t=musicCur();
 switch(c){
  case 0:musicSetShuffle(!musicShuffle);toast(musicShuffle?T("Shuffle on"):T("Shuffle off"),1000);break;
  case 1:musicPrev();break;
  case 2:musicToggle();break;
  case 3:if(t>=0)musicNext();else musicToggle();break;
  case 4:musicSetRepeat((musicRepeat+1)%3);stateSet("repeat",musicRepeat);
   toast(musicRepeat==0?T("Repeat off"):musicRepeat==1?T("Repeat all"):T("Repeat this song"),1000);break;
 }
}

static void songList(int nav,unsigned pressed){
 if(nav&NAV_UP&&lfocus>0){lfocus--;sfx(SFX_MOVE);}
 if(nav&NAV_DOWN&&lfocus<nTracks-1){lfocus++;sfx(SFX_MOVE);}
 if(nav&NAV_LEFT&&lfocus>0){lfocus=lfocus>5?lfocus-5:0;sfx(SFX_MOVE);}
 if(nav&NAV_RIGHT&&lfocus<nTracks-1){lfocus=lfocus+5<nTracks?lfocus+5:nTracks-1;sfx(SFX_MOVE);}
 float s=lscroll.to;
 if(lfocus*35<s)s=lfocus*35;if(lfocus*35>s+4*35)s=(lfocus-4)*35;if(s<0)s=0;animTo(&lscroll,s,FOCUS_MS);
 if(pressed&PSP_CTRL_CROSS&&nTracks){sfx(SFX_OK);musicPlay(lfocus);listMode=0;return;}
 if(pressed&(PSP_CTRL_CIRCLE|PSP_CTRL_TRIANGLE)){sfx(SFX_BACK);listMode=0;return;}
 groundFlat();statusBar();pageTitle(T("Songs"));
 char m[96];snprintf(m,sizeof m,nTracks==1?T("1 song"):T("%d songs"),nTracks);text(F_DATE,462,35,18,m,C_SEC,2,0);
 int sc=(int)(animVal(&lscroll)+.5f),cur=musicCur();
 gfxClip(0,59,SCR_W,238);
 for(int i=sc/35;i<nTracks&&i<sc/35+6;i++){
  int y=62+i*35-sc,f=i==lfocus;
  if(f)rrect(18,y,444,33,8,C_INK);
  musicCover(i,24,y+4,24,5,f?2:1);
  unsigned ink=f?C_DARK:(i==cur?C_AMBER:C_INK);
  text(F_FILE,58,y+2,16,trackTitle(i),ink,0,330);
  char d[140];if(tracks[i].album[0])snprintf(d,sizeof d,"%s \xc2\xb7 %s",trackArtist(i),tracks[i].album);else snprintf(d,sizeof d,"%s",trackArtist(i));
  text(F_META,58,y+17,13,d,f?RGB(70,74,82):C_SEC,0,330);
  if(i==cur)icon(musicPlaying()?IC_PAUSE_11:IC_PLAY_11,442,y+11,f?C_DARK:C_AMBER);
 }
 gfxClip(0,0,SCR_W,SCR_H);
 Hint h[]={{'x',PLAYSONG},{'o',T("Back")}};
 bottomStrip(h,2);
}

void musicFrame(int nav,unsigned pressed){
 if(listMode){songList(nav,pressed);return;}
 int t=musicCur(),shown=t>=0?t:musicUpNext();
 int empty=nTracks==0;
 if(!empty){
  if(nav&NAV_LEFT&&ctl>0){ctl--;placeRing(0);sfx(SFX_MOVE);}
  if(nav&NAV_RIGHT&&ctl<4){ctl++;placeRing(0);sfx(SFX_MOVE);}
  if(pressed&PSP_CTRL_CROSS){sfx(SFX_OK);act(ctl);}
  if(pressed&PSP_CTRL_LTRIGGER){sfx(SFX_MOVE);act(1);}
  if(pressed&PSP_CTRL_RTRIGGER){sfx(SFX_MOVE);act(3);}
  if(pressed&PSP_CTRL_SQUARE){sfx(SFX_OK);act(0);}
  if(pressed&PSP_CTRL_TRIANGLE){sfx(SFX_OK);listMode=1;lfocus=t>=0?t:0;animSet(&lscroll,lfocus>4?(lfocus-4)*35:0);return;}
 }else if(pressed&PSP_CTRL_CROSS&&libState){sfx(SFX_OK);usbEnter(SCR_MUSIC);return;}
 if(pressed&PSP_CTRL_CIRCLE){sfx(SFX_BACK);go(backTo==SCR_MUSIC?SCR_HOME:backTo);return;}

 updateTint(shown);
 unsigned g=RGB((int)animVal(&tintR),(int)animVal(&tintG),(int)animVal(&tintB));
 if(tintFor==-2){animSet(&tintR,28);animSet(&tintG,31);animSet(&tintB,38);g=RGB(28,31,38);}
 groundTint(g);
 statusBar();
 musicCover(shown,18,36,150,10,3);

 int x=186;
 if(empty){
  text(F_META,x,40,16,libState?T("Music"):T("Looking for music..."),C_SEC,0,276);
  text(F_TITLE,x,56,30,libState?T("No songs yet"):T("One moment"),C_INK,0,276);
  if(libState){
   text(F_ARTIST,x,88,18,T("Put MP3s in the MUSIC folder"),RGB(214,217,222),0,276);
   text(F_META,x,108,14,T("Connect by USB, copy them in, and they appear here."),C_SEC,0,276);
  }
  Hint h[]={{'x',T("USB mode")},{'o',T("Back")}};
  if(libState)bottomStrip(h,2);else bottomStrip(h+1,1);
  return;
 }
 char from[200];
 const Track*tr=&tracks[shown];
 snprintf(from,sizeof from,T("Playing from %s"),tr->album[0]?tr->album:!strcasecmp(tr->folder,"MUSIC")?T("Music"):tr->folder);
 text(F_META,x,40,16,from,RGB(196,200,207),0,276);
 text(F_TITLE,x,54,30,trackTitle(shown),C_INK,0,276);
 text(F_ARTIST,x,84,19,trackArtist(shown),RGB(214,217,222),0,276);

 // progress line with a white knob; times underneath
 float d=t>=0?musicDur():0,p=t>=0?musicPos():0,f=d>0?p/d:0;if(f>1)f=1;
 int bw=276,kx=x+(int)(bw*f+.5f);
 rrect(x,112,bw,3,1.5f,RGBA(255,255,255,56));
 if(kx>x)rrect(x,112,kx-x,3,1.5f,C_INK);
 rrect(kx-5,108,10,10,5,C_INK);
 char a[16],b[16];fmtClock(a,sizeof a,p);if(d>0)fmtClock(b,sizeof b,d);else b[0]=0;
 text(F_META,x,121,14,a,RGB(196,200,207),0,0);
 text(F_META,x+bw,121,14,b,RGB(196,200,207),2,0);
 if(musicErr[0])text(F_META,x+bw/2,121,14,musicErr,RGB(255,138,138),1,170);

 // transport
 unsigned soft=RGBA(245,245,247,230);
 icon(IC_SHUFFLE_14,ctlX[0]-7,157,musicShuffle?C_AMBER:soft);
 icon(IC_SKIPBACK_15,ctlX[1]-7,157,soft);
 rrect(324-19,164-19,38,38,19,C_INK);
 icon(musicPlaying()?IC_PAUSE_15:IC_PLAY_15,324-7+(musicPlaying()?0:1),157,C_DARK);
 icon(IC_SKIPFORWARD_15,ctlX[3]-7,157,soft);
 icon(musicRepeat==2?IC_REPEATONCE_14:IC_REPEAT_14,ctlX[4]-7,157,musicRepeat?C_AMBER:soft);
 // focus: a white ring, offset from the control (on the big button it sits just outside it)
 {float rx=animVal(&ringA.x),ry=animVal(&ringA.y),rw=animVal(&ringA.w);
  ring((int)(rx+.5f)-2,(int)(ry+.5f)-2,(int)(rw+.5f)+4,(int)(rw+.5f)+4,rw/2+2,2,RGBA(245,245,247,ctl==2?140:255));}

 // up next
 rrect(18,198,444,34,10,RGBA(0,0,0,46));
 int nx=t>=0?musicUpNext():musicOrder(1);
 if(nx>=0){
  musicCover(nx,23,203,24,4,1);
  text(F_SMALL,56,201,13,T("Up next"),RGB(196,200,207),0,0);
  char l[260];snprintf(l,sizeof l,"%s  \xc2\xb7  %s",trackTitle(nx),trackArtist(nx));
  text(F_TILE,56,213,16,l,C_INK,0,300);
 }else text(F_TILE,30,207,18,t<0?T("Ready to play"):T("End of the list"),C_SEC,0,300);
 int tot,q=musicQueuePos(&tot);char qs[40];snprintf(qs,sizeof qs,T("%d of %d"),t>=0?q:1,tot);
 text(F_DATE,451,206,18,qs,RGB(196,200,207),2,0);

 Hint h[]={{'x',ctl==2?(musicPlaying()?T("Pause"):PLAYSONG):ctl==0?T("Shuffle"):ctl==4?T("Repeat"):T("Skip")},{'L',T("Skip")},{'s',T("Shuffle")},{'t',T("Songs")},{'o',T("Back")}};
 bottomStrip(h,5);
}
