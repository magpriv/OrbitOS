#include <pspkernel.h>
#include <string.h>
#include <stdio.h>
#include "ui.h"
#include "art.h"
#include "sys.h"
#include "power.h"
#include "state.h"
#include "app.h"
#include <pspctrl.h>
#include "lang.h"
#include "build/font.h"
#include "music.h"
#include "img.h"

unsigned nowUs;
int clock12,dimLevel=1;           // settings: 12-hour clock; background dim 0 light, 1 medium (the mock-up), 2 dark
static const unsigned char dimAlpha[3]={128,168,204};
static unsigned stripCol=C_GLASS; // the bottom strip: glass over art, flat surface over the flat ground
static int stripOnArt=1;
void groundFlat(void){stripCol=C_SURF;stripOnArt=0;}
void groundTint(unsigned c){rect(0,0,SCR_W,SCR_H,c);stripCol=RGBA(0,0,0,64);stripOnArt=1;}

// ---- motion ----
static float ease(float t){t=1-t;return 1-t*t*t;}
float animVal(const Anim*a){
 if(!a->ms)return a->to;
 float t=(nowUs-a->t0)/(a->ms*1000.f);
 if(t>=1)return a->to;if(t<0)t=0;
 return a->from+(a->to-a->from)*ease(t);
}
void animTo(Anim*a,float to,int ms){if(to==a->to)return;a->from=animVal(a);a->to=to;a->t0=nowUs;a->ms=ms;}
void animSet(Anim*a,float v){a->from=a->to=v;a->ms=0;}
void boxTo(BoxAnim*b,int x,int y,int w,int h,float r,int snap){
 b->r=r;
 if(snap){animSet(&b->x,x);animSet(&b->y,y);animSet(&b->w,w);animSet(&b->h,h);return;}
 animTo(&b->x,x,FOCUS_MS);animTo(&b->y,y,FOCUS_MS);animTo(&b->w,w,FOCUS_MS);animTo(&b->h,h,FOCUS_MS);
}
static int ri(float v){return (int)(v<0?v-.5f:v+.5f);}

// ---- background: option 1, the focused game's own art under one flat dark layer ----
// A source is a game's art (BG_GAME), a picture on the card (BG_IMG: a cover, a photo, a video thumbnail) or
// one flat colour (BG_FLAT: the drawn tiles lend their ground colour; also what a picture falls back to).
enum{BG_GAME,BG_IMG,BG_FLAT};
typedef struct{int type,e,kind;unsigned col;char path[192];}BgSrc;
static BgSrc bgCur={BG_GAME,-1},bgPrev={BG_GAME,-1},bgNext={BG_GAME,-1};
static int bgFading;static unsigned bgT0;
static int bgSame(const BgSrc*a,const BgSrc*b){
 if(a->type!=b->type)return 0;
 return a->type==BG_GAME?a->e==b->e:a->type==BG_FLAT?a->col==b->col:(a->kind==b->kind&&!strcmp(a->path,b->path));
}
static int bgReady(const BgSrc*s){
 if(s->type==BG_FLAT)return 1;
 if(s->type==BG_IMG)return imgGet(s->path,s->kind,480,3)||imgMissing(s->path,s->kind,480);
 int e=s->e;
 if(e<0)return 1;
 if(artGet(e,ART_PIC1,3))return 1;
 if(!artMissing(e,ART_PIC1))return 0;
 return artGet(e,ART_ICON0,3)||artMissing(e,ART_ICON0);
}
static void bgLayer(const BgSrc*s,float a){
 unsigned c=withAlpha(0xFFFFFFFF,a);
 const Tex*t=NULL;unsigned flat=C_GROUND;
 if(s->type==BG_GAME){
  int e=s->e;
  t=e>=0?artGet(e,ART_PIC1,3):NULL;
  if(!t&&e>=0&&artMissing(e,ART_PIC1))t=artGet(e,ART_ICON0,3);
  if(e>=0)flat=RGB(30,33,40);
 }else if(s->type==BG_IMG){t=imgGet(s->path,s->kind,480,3);flat=s->col;}
 else flat=s->col;
 if(t)imageCover(t,0,0,SCR_W,SCR_H,0,0,c);
 else rect(0,0,SCR_W,SCR_H,withAlpha(flat,a));
}
void bgWant(int e){bgNext.type=BG_GAME;bgNext.e=e;}
void bgWantImg(const char*path,int kind,unsigned fallback){
 bgNext.type=BG_IMG;bgNext.kind=kind;bgNext.col=fallback;strncpy(bgNext.path,path,sizeof bgNext.path-1);bgNext.path[sizeof bgNext.path-1]=0;}
void bgWantFlat(unsigned col){  // a little deeper than the tile itself, so the tile still stands off it
 unsigned r=(col&255)*7/10,g=(col>>8&255)*7/10,b=(col>>16&255)*7/10;bgNext.type=BG_FLAT;bgNext.col=RGB(r,g,b);}
void bgDraw(void){
 if(!bgSame(&bgNext,&bgCur)&&bgReady(&bgNext)){
  float f=bgFading?(nowUs-bgT0)/(FADE_MS*1000.f):1;
  if(!bgFading||f>.5f)bgPrev=bgCur;  // mid-fade: keep whichever of the two shows more
  bgCur=bgNext;bgT0=nowUs;bgFading=1;
 }
 float f=bgFading?(nowUs-bgT0)/(FADE_MS*1000.f):1;
 if(f>=1){f=1;bgFading=0;}
 if(bgFading){bgLayer(&bgPrev,1);bgLayer(&bgCur,ease(f));}
 else bgLayer(&bgCur,1);
 rect(0,0,SCR_W,SCR_H,RGBA(9,11,15,dimAlpha[dimLevel%3]));
 stripCol=C_GLASS;stripOnArt=1;
}

// ---- status bar: clock left; Wi-Fi, memory card + free space, battery + % right (top 7, 16 tall) ----
static void battery(int x,int y,int pct,unsigned col,unsigned fill){
 ring(x+1,y+1,20,10,2.6f,1,withAlpha(col,.55f));
 if(pct>0){int w=15*(pct>100?100:pct)/100;rrect(x+3,y+3,w+1,6,1.6f,fill);}
 rrect(x+22,y+4,2,4,.8f,withAlpha(col,.55f));
}
void statusBar(void){
 char s[32];
 if(clock12)snprintf(s,sizeof s,"%d:%02d %s",(st.t.hour+11)%12+1,st.t.minute,st.t.hour<12?"am":"pm");
 else snprintf(s,sizeof s,"%02d:%02d",st.t.hour,st.t.minute);
 text(F_STATUS,18,7,16,s,C_INK,0,0);
 int x=462;
 if(!st.hasBatt)snprintf(s,sizeof s,"--");else if(st.batt<0)snprintf(s,sizeof s,"?");else snprintf(s,sizeof s,"%d%%",st.batt);
 x-=text(F_STATUS,x,7,16,s,C_INK,2,0)+4;
 x-=24;battery(x,9,st.hasBatt?st.batt:0,C_INK,st.charging?C_AMBER:psOn?C_PS_T:C_INK);
 if(st.charging){x-=3+iconW(IC_BOLT_9);icon(IC_BOLT_9,x,11,C_AMBER);}
 x-=10;
 fmtFree(s,sizeof s);
 x-=text(F_STATUS,x,7,16,s,C_INK,2,0)+4;
 x-=12;icon(IC_SIMCARD_12,x,9,C_SEC);
 x-=10+13;
 if(st.wlanOn)icon(IC_WIFIHIGH_13,x,8,C_INK);else icon(IC_WIFISLASH_13,x,8,C_TER);
}
void pageTitle(const char*s){text(F_TITLE,18,28,28,T(s),C_INK,0,0);}

// ---- button glyphs and hints ----
void btnGlyph(char k,int x,int y,int size,unsigned disc,unsigned col){
 rrect(x,y,size,size,size/2.f,disc);
 int id=size==15?(k=='x'?IC_BTN_X_15:k=='o'?IC_BTN_O_15:k=='t'?IC_BTN_T_15:IC_BTN_S_15)
                :(k=='x'?IC_BTN_X_13:k=='o'?IC_BTN_O_13:k=='t'?IC_BTN_T_13:IC_BTN_S_13);
 icon(id,x,y,col);
}
unsigned psCol(char k){return k=='x'?C_PS_X:k=='o'?C_PS_O:k=='t'?C_PS_T:C_PS_S;}
// Mini player (v4): cover, song, artist, play/pause; a 2 px amber line along the strip's top edge for progress.
int miniPlayerShown;
static void miniPlayer(void){
 int t=musicCur();miniPlayerShown=0;
 if(t<0||screen==SCR_MUSIC)return;
 miniPlayerShown=1;
 float d=musicDur(),p=d>0?musicPos()/d:0;if(p>1)p=1;
 int pw=(int)(SCR_W*p+.5f);
 rect(0,240,SCR_W,2,stripOnArt?RGBA(255,255,255,40):C_SURF2);
 rect(0,240,pw,2,C_AMBER);
 musicCover(t,8,245,24,4,1);
 text(F_TILE,40,244,14,trackTitle(t),C_INK,0,140);
 text(F_SMALL,40,257,11,trackArtist(t),C_SEC,0,140);
 icon(musicPlaying()?IC_PAUSE_11:IC_PLAY_11,188,251,C_INK);
}
static int keyPill(const char*label,int xr){
 int kw=textW(F_KEY,label)+10,x=xr-kw;
 rrect(x,249,kw,14,4,RGBA(255,255,255,36));
 text(F_KEY,x+5,250,12,label,C_SEC,0,0);
 return kw;
}
void bottomStrip(const Hint*h,int n){
 rect(0,240,SCR_W,32,stripCol);
 miniPlayer();
 int x=464;
 for(int i=n-1;i>=0;i--){
  x-=text(F_HINT,x,248,16,T(h[i].label),C_SEC,2,0)+5;
  if(h[i].btn=='L')x-=keyPill("L R",x);
  else if(h[i].btn=='S')x-=keyPill("START",x);
  else if(h[i].btn=='E')x-=keyPill("SELECT",x);
  else if(h[i].btn=='<'){int kw=26;x-=kw;rrect(x,249,kw,14,4,RGBA(255,255,255,36));
   icon(IC_CARETLEFT_8,x+5,252,C_SEC);icon(IC_CARETRIGHT_8,x+14,252,C_SEC);}
  else{x-=13;btnGlyph(h[i].btn,x,250,13,RGBA(255,255,255,31),psCol(h[i].btn));}
  x-=12;
 }
}
// A song's cover (from its ID3 tag), else a flat square with a note.
void musicCover(int t,int x,int y,int s,float r,int prio){
 const Tex*c=t>=0?imgGet(tracks[t].path,IMG_ID3,s>96?256:64,prio):NULL;
 if(c){int q=c->w<c->h?c->w:c->h;image(c,(c->w-q)/2.f,(c->h-q)/2.f,q,q,x,y,s,s,r,0,0xFFFFFFFF,1);return;}
 rrect(x,y,s,s,r,C_SURF2);
 int ic=s>=120?IC_MUSICNOTES_56:s>=60?IC_MUSICNOTES_34:s>=30?IC_MUSICNOTES_13:IC_MUSICNOTE_12;
 if(t<0||imgMissing(tracks[t].path,IMG_ID3,s>96?256:64))icon(ic,x+(s-iconW(ic))/2,y+(s-iconH(ic))/2,C_TER);
}

int playPill(int xr,int yc,const char*label){
 label=T(label);
 int w=5+15+5+textW(F_BTN,label)+12,x=xr-w,y=yc-11;
 rrect(x,y,w,23,11.5f,C_AMBER);
 btnGlyph('x',x+5,y+4,15,RGBA(29,20,4,36),C_ONAMB);
 text(F_BTN,x+25,y+4,15,label,C_ONAMB,0,0);
 return w;
}
int focusBar(int x,int y,int w,int h,float r,int y0,int y1){
 int a=x<0?0:x,b=x+w>SCR_W?SCR_W:x+w,c=y<y0?y0:y,d=y+h>y1?y1:y+h;
 if(a>=b||c>=d)return 0;
 gfxClip(a,c,b,d);rrect(x,y,w,h,r,C_INK);return 1;
}
void focusRing(const BoxAnim*b,int dx,int dy){
 ring(ri(animVal(&b->x))+dx,ri(animVal(&b->y))+dy,ri(animVal(&b->w)),ri(animVal(&b->h)),b->r,2,C_INK);
}

// ---- toast: a short message that covers the bottom strip for a moment (nothing on the cards is hidden) ----
static char toastMsg[256];static unsigned toastT0;static int toastMs;
void toast(const char*m,int ms){strncpy(toastMsg,T(m),sizeof toastMsg-1);toastT0=nowUs;toastMs=ms;}
void toastDraw(void){
 if(!toastMs)return;
 float t=(nowUs-toastT0)/1000.f;
 if(t>toastMs+180){toastMs=0;return;}
 float a=t<120?ease(t/120):t>toastMs?1-(t-toastMs)/180:1;
 rect(0,240,SCR_W,32,withAlpha(C_SURF,a));
 text(F_TOAST,16,240,32,toastMsg,withAlpha(C_INK,a),0,448);
}

// ---- loading screen: from the press until the game takes over. Its own background under the flat layer,
// its icon, its name, and a small amber bar that keeps moving. a: 0..1 fade in.
void loadingDraw(int e,unsigned ms){
 float a=ms<160?ease(ms/160.f):1;
 unsigned c=withAlpha(0xFFFFFFFF,a);
 rect(0,0,SCR_W,SCR_H,withAlpha(C_GROUND,a));
 const Tex*t=artGet(e,ART_PIC1,9);
 if(t){
  if(t->w==SCR_W&&t->h==SCR_H)image(t,0,0,SCR_W,SCR_H,0,0,SCR_W,SCR_H,0,0,c,0);
  else imageCover(t,0,0,SCR_W,SCR_H,0,0,c);
  rect(0,0,SCR_W,SCR_H,RGBA(9,11,15,(int)(128*a)));
 }
 int y=150+(int)(6*(1-a));
 const Tex*ic=artGet(e,ART_ICON0,9);
 if(ic){float h=40,w=h*ic->w/ic->h;if(w>96)w=96;float sw=ic->h*w/h;
  image(ic,(ic->w-sw)/2,0,sw,ic->h,18,y,(int)w,(int)h,7,0,c,1);}
 text(F_TITLE,18,y+46,28,entries[e].title,withAlpha(C_INK,a),0,444);
 int x=18+text(F_DATE,18,y+79,16,T("Loading"),withAlpha(C_INK,a),0,0)+8;
 rrect(x,y+86,44,3,1.5f,withAlpha(RGBA(255,255,255,56),a));
 float p=(ms%1100)/1100.f;p=p<.5f?p*2:2-p*2;p=p*p*(3-2*p);  // there and back, eased
 rrect(x+(int)(28*p+.5f),y+86,16,3,1.5f,withAlpha(C_AMBER,a));
}

// ---- game helpers ----
const char*typeShort(const Entry*e){
 switch(e->type){case T_HOMEBREW:return "Homebrew";case T_PSN:return "PSN";case T_PS1:return "PS1";case T_ISO:case T_CSO:return "PSP";}
 return T("Game");
}
void gameMeta(const Entry*e,char*o,int n,int withType){
 unsigned last;unsigned played=statePlayed(e->path,&last);
 char a[64],b[64];
 if(last){
  fmtWhen(a,sizeof a,last);
  if(played){fmtDuration(b,sizeof b,played);snprintf(o,n,"%s \xc2\xb7 %s",a,b);}
  else snprintf(o,n,"%s%s%s",withType?typeShort(e):"",withType?" \xc2\xb7 ":"",a);
 }else{fmtSize(b,sizeof b,e->size);snprintf(o,n,"%s \xc2\xb7 %s",typeShort(e),b);}
}
void gameMetaFit(const Entry*e,char*o,int n,int maxw){
 gameMeta(e,o,n,1);
 if(textW(F_META,o)<=maxw)return;
 unsigned last;unsigned played=statePlayed(e->path,&last);
 if(played)fmtDuration(o,n,played);  // just the time played: "3 h 12 min"
 else if(!last)snprintf(o,n,"%s",typeShort(e));  // never played: just "Homebrew"
}
static void flatArt(int x,int y,int w,int h,float r,int bottomSquare,int ic){
 if(bottomSquare){rrect(x,y,w,h,r,C_SURF2);rect(x,y+h-(int)r-1,w,(int)r+1,C_SURF2);}
 else rrect(x,y,w,h,r,C_SURF2);
 icon(ic,x+(w-iconW(ic))/2,y+(h-iconH(ic))/2,C_TER);
}
void gameArt(int e,int x,int y,int w,int h,float r,int bottomSquare,int prio){
 const Tex*t=artGet(e,ART_PIC1,prio);
 if(t){
  if(t->crisp&&t->w>=w&&t->h>=h)image(t,(t->w-w)/2,(int)((t->h-h)*.6f),w,h,x,y,w,h,r,bottomSquare,0xFFFFFFFF,0);  // pixel art: true pixels
  else imageCover(t,x,y,w,h,r,bottomSquare,0xFFFFFFFF);
  return;
 }
 if(!artMissing(e,ART_PIC1))return;  // still loading: the card shows through for a frame or two
 if((t=artGet(e,ART_ICON0,prio))){imageCover(t,x,y,w,h,r,bottomSquare,0xFFFFFFFF);return;}
 if(artMissing(e,ART_ICON0))flatArt(x,y,w,h,r,bottomSquare,IC_GAMECONTROLLER_34);
}
void gameIcon(int e,int x,int y,int s,float r,int prio){
 const Tex*t=artGet(e,ART_ICON0,prio);
 if(t){int q=t->w<t->h?t->w:t->h;image(t,(t->w-q)/2.f,(t->h-q)/2.f,q,q,x,y,s,s,r,0,0xFFFFFFFF,1);return;}
 if(artMissing(e,ART_ICON0))rrect(x,y,s,s,r,C_SURF2);
}
void gameCover(int e,int x,int y,int w,int h,float r,int prio){
 const Tex*t=artGet(e,ART_ICON0,prio);
 if(t){imageCover(t,x,y,w,h,r,0,0xFFFFFFFF);return;}
 if(artMissing(e,ART_ICON0))flatArt(x,y,w,h,r,0,IC_GAMECONTROLLER_22);
 else rrect(x,y,w,h,r,C_GLASS);
}

// ---- controls (v4 Settings) ----
void uiSwitch(int xr,int yc,int on){
 int x=xr-28,y=yc-8;
 rrect(x,y,28,16,8,on?C_AMBER:C_SURF2);
 rrect(on?x+14:x+2,y+2,12,12,6,on?C_ONAMB:RGB(166,170,179));
}
// Segmented control, right-aligned: the chosen segment is a dark pill (or white on a focused row).
int uiSegmented(int xr,int yc,const char*const*opt,int n,int sel,int rowFocused){
 int w[6],tw=4;for(int i=0;i<n;i++){w[i]=textW(F_PILL,T(opt[i]))+18;tw+=w[i];}
 int x=xr-tw,y=yc-10;
 rrect(x,y,tw,20,7,rowFocused?RGBA(0,0,0,26):RGBA(255,255,255,15));
 int cx=x+2;
 for(int i=0;i<n;i++){
  if(i==sel)rrect(cx,y+2,w[i],16,5.5f,rowFocused?C_DARK:RGB(42,45,52));
  text(F_PILL,cx+w[i]/2,y+3,14,T(opt[i]),i==sel?C_INK:(rowFocused?RGB(90,94,102):C_TER),1,0);
  cx+=w[i];
 }
 return tw;
}

// ---- modal dialog (v4 flat, after 03c): title, one grey line, two buttons; opens on the safe choice ----
#define DLG_W 300
static struct{int on,focus,danger;char title[192],b[2][48],line[4][200];int nl;void(*cb)(int);unsigned t0;}dlg;
void dlgOpen(const char*title,const char*body,const char*b0,const char*b1,int focus,int danger,void(*cb)(int)){
 memset(&dlg,0,sizeof dlg);dlg.on=1;dlg.focus=focus;dlg.danger=danger;dlg.cb=cb;dlg.t0=nowUs;
 strncpy(dlg.title,T(title),191);strncpy(dlg.b[0],T(b0),47);if(b1)strncpy(dlg.b[1],T(b1),47);
 // Break the text into lines: at each \n, and at a space (Chinese and Japanese: anywhere) when a line is full.
 int k=0;
 for(const char*p=T(body);*p&&dlg.nl<4;){
  char*l=dlg.line[dlg.nl];const char*sp=NULL;int n=0,spn=0;
  while(*p&&*p!='\n'&&n<194){
   const char*q=p+1;while((*q&0xC0)==0x80&&q-p<4)q++;
   if(*p==' '||(unsigned char)*p>=0xE3){sp=p;spn=n;}
   memcpy(l+n,p,q-p);l[n+(q-p)]=0;
   if(textW(F_META,l)>DLG_W-40&&spn){n=spn;p=sp;break;}
   n+=q-p;p=q;
  }
  l[n]=0;dlg.nl++;while(*p==' ')p++;if(*p=='\n')p++;
  if(++k>8)break;
 }
}
int dlgActive(void){return dlg.on;}
void dlgFrame(int nav,unsigned pressed){
 if(!dlg.on)return;
 int two=dlg.b[1][0]!=0;
 if(two&&nav&(NAV_LEFT|NAV_RIGHT)){dlg.focus^=1;sfx(SFX_MOVE);}
 float a=(nowUs-dlg.t0)/120000.f;if(a>1)a=1;a=ease(a);
 rect(0,0,SCR_W,SCR_H,RGBA(9,11,15,(int)(150*a)));
 int nl=dlg.nl,w=DLG_W,hgt=104+nl*14,x=(SCR_W-w)/2,y=(SCR_H-hgt)/2-4+(int)(6*(1-a));
 rrect(x,y,w,hgt,14,C_SURF);
 text(F_NAME,x+20,y+18,18,dlg.title,C_INK,0,w-40);
 for(int i=0;i<nl;i++)text(F_META,x+20,y+40+i*14,14,dlg.line[i],C_SEC,0,w-40);
 int bw=two?(w-40-8)/2:w-40;
 for(int i=0;i<(two?2:1);i++){
  int bx=x+20+i*(bw+8),by=y+hgt-20-30,f=i==dlg.focus;
  unsigned fill=f?C_INK:C_SURF2,ink=f?C_DARK:C_INK;
  if(i==0&&dlg.danger&&!f)ink=RGB(255,138,138);
  rrect(bx,by,bw,30,9,fill);
  text(F_BTN,bx+bw/2,by+7,16,dlg.b[i],ink,1,bw-8);
 }
 if(pressed&PSP_CTRL_CROSS){dlg.on=0;sfx(SFX_OK);if(dlg.cb)dlg.cb(dlg.focus);}
 else if(pressed&PSP_CTRL_CIRCLE){dlg.on=0;sfx(SFX_BACK);if(dlg.cb)dlg.cb(two?1:0);}
}

// ---- action sheet: a short list of choices for the focused thing (△) ----
#define SH_ROWS 6
static struct{int on,n,focus,first;char title[96],opt[12][48];unsigned col[12];void(*cb)(int);unsigned t0;}sh;
void sheetOpen(const char*title,const char*const*opt,const unsigned*col,int n,void(*cb)(int)){
 memset(&sh,0,sizeof sh);sh.on=1;sh.n=n>12?12:n;sh.cb=cb;sh.t0=nowUs;strncpy(sh.title,T(title),95);
 for(int i=0;i<sh.n;i++){strncpy(sh.opt[i],T(opt[i]),47);sh.col[i]=col?col[i]:C_INK;}
}
void sheetFocus(int i){if(i>=0&&i<sh.n)sh.focus=i;}
int sheetActive(void){return sh.on;}
void sheetFrame(int nav,unsigned pressed){
 if(!sh.on)return;
 if(nav&NAV_UP&&sh.focus>0){sh.focus--;sfx(SFX_MOVE);}
 if(nav&NAV_DOWN&&sh.focus<sh.n-1){sh.focus++;sfx(SFX_MOVE);}
 float a=(nowUs-sh.t0)/120000.f;if(a>1)a=1;a=ease(a);
 rect(0,0,SCR_W,SCR_H,RGBA(9,11,15,(int)(120*a)));
 int vis=sh.n>SH_ROWS?SH_ROWS:sh.n;
 if(sh.focus<sh.first)sh.first=sh.focus;if(sh.focus>=sh.first+vis)sh.first=sh.focus-vis+1;
 int w=196,hgt=40+vis*28+8,x=SCR_W-18-w,y=62+(int)(6*(1-a));
 if(y+hgt>236)y=236-hgt;
 rrect(x,y,w,hgt,12,C_SURF);
 text(F_META,x+14,y+12,14,sh.title,C_SEC,0,w-28);
 rect(x+14,y+34,w-28,1,C_SURF2);
 if(sh.n>vis){int th=vis*28*vis/sh.n;rrect(x+w-5,y+40+(vis*28-th)*sh.first/(sh.n-vis),2,th,1,C_TER);}
 for(int i=sh.first;i<sh.first+vis;i++){
  int ry=y+40+(i-sh.first)*28,f=i==sh.focus;
  if(f)rrect(x+6,ry,w-12,26,8,C_INK);
  text(F_ROW,x+16,ry+4,18,sh.opt[i],f?C_DARK:sh.col[i],0,w-32);
 }
 if(pressed&PSP_CTRL_CROSS){sh.on=0;sfx(SFX_OK);if(sh.cb)sh.cb(sh.focus);}
 else if(pressed&(PSP_CTRL_CIRCLE|PSP_CTRL_TRIANGLE)){sh.on=0;sfx(SFX_BACK);}
}

// Times as m:ss or h:mm:ss.
void fmtClock(char*o,int n,float secs){
 int s=(int)secs;if(s<0)s=0;
 if(s>=3600)snprintf(o,n,"%d:%02d:%02d",s/3600,s/60%60,s%60);else snprintf(o,n,"%d:%02d",s/60,s%60);
}
