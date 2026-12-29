// Photos (grid of ms0:/PICTURE, newest first, and a full-screen viewer) and Videos (v4 shelf-videos: the
// newest video as the featured card, the rest as a thumbnail list). Capsule can't decode MP4 yet, so Watch
// hands off to Sony's player with a clear message (see M3-TEST.md for what playback would take).
#include <pspkernel.h>
#include <pspctrl.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
#include "ui.h"
#include "img.h"
#include "fs.h"
#include "sys.h"
#include "music.h"
#include "state.h"
#include "build/font.h"

typedef struct{char path[192];unsigned long long size;u64 mtime;unsigned dur;char thumb[192];}Media;
static int byNewest(const void*a,const void*b){const Media*x=a,*y=b;return x->mtime<y->mtime?1:x->mtime>y->mtime?-1:strcasecmp(x->path,y->path);}
static void scanInto(const char*dir,int depth,Media*m,int*n,int max,int wantKind){
 if(depth>3)return;
 SceUID d=sceIoDopen(dir);if(d<0)return;
 SceIoDirent de;memset(&de,0,sizeof de);char sub[192];
 while(*n<max&&sceIoDread(d,&de)>0){
  if(de.d_name[0]!='.'){
   fsJoin(sub,sizeof sub,dir,de.d_name);
   if(!sub[0]){}
   else if(FIO_S_ISDIR(de.d_stat.st_mode))scanInto(sub,depth+1,m,n,max,wantKind);
   else{
    const char*e=fsExt(de.d_name);
    int ok=wantKind==K_PHOTO?(!strcasecmp(e,".jpg")||!strcasecmp(e,".jpeg")||!strcasecmp(e,".png"))
                            :(!strcasecmp(e,".mp4")||!strcasecmp(e,".avi")||!strcasecmp(e,".pmf"));
    if(ok){Media*x=&m[(*n)++];memset(x,0,sizeof*x);strncpy(x->path,sub,sizeof x->path-1);x->size=de.d_stat.st_size;
     sceRtcGetTick((ScePspDateTime*)&de.d_stat.sce_st_mtime,&x->mtime);}
   }
  }
  memset(&de,0,sizeof de);
 }
 sceIoDclose(d);
}
static const char*baseName(const char*p){const char*s=strrchr(p,'/');return s?s+1:p;}
static void niceTitle(char*o,int n,const char*p){
 strncpy(o,baseName(p),n-1);o[n-1]=0;char*d=strrchr(o,'.');if(d)*d=0;
 for(char*c=o;*c;c++)if(*c=='_')*c=' ';
}

// ================= Photos =================
#define MAX_PHOTOS 300
static Media photos[MAX_PHOTOS];static int nPhotos;static unsigned long long photoBytes;
void photosScan(void){
 nPhotos=0;scanInto("ms0:/PICTURE",0,photos,&nPhotos,MAX_PHOTOS,K_PHOTO);
 qsort(photos,nPhotos,sizeof*photos,byNewest);
 photoBytes=0;for(int i=0;i<nPhotos;i++)photoBytes+=photos[i].size;
}
int photoCount(void){return nPhotos;}
const char*photoPath(int i){return i>=0&&i<nPhotos?photos[i].path:"";}

#define COLS 4
#define CW 108
#define CH 72
#define PITCH 76
static int pfocus;static BoxAnim pring;static Anim pscroll;
static void pplace(int snap){
 int row=pfocus/COLS;float s=pscroll.to;
 if(row*PITCH<s)s=row*PITCH;if(row*PITCH>s+PITCH)s=(row-1)*PITCH;if(s<0)s=0;
 if(snap)animSet(&pscroll,s);else animTo(&pscroll,s,FOCUS_MS);
 boxTo(&pring,18+(pfocus%COLS)*(CW+4),62+row*PITCH-(int)s,CW,CH,8,snap);
}
static int pick,pickNext;   // choosing the Home picture for Settings
void photosPick(void){pickNext=1;go(SCR_PHOTOS);}
void photosEnter(void){pick=pickNext;pickNext=0;if(pfocus>=nPhotos)pfocus=0;pplace(1);}
// A picture cropped to fill a box (thumbnails), or a flat box while it loads / if it can't be read.
static void thumbCover(const char*p,int x,int y,int w,int h,float r,int prio,int ic){
 const Tex*t=p[0]?imgGet(p,IMG_FILE,128,prio):NULL;
 if(t){imageCover(t,x,y,w,h,r,0,0xFFFFFFFF);return;}
 rrect(x,y,w,h,r,C_SURF);
 if(!p[0]||imgMissing(p,IMG_FILE,128))icon(ic,x+(w-iconW(ic))/2,y+(h-iconH(ic))/2,C_TER);
}
void photosFrame(int nav,unsigned pressed){
 int m=0;
 if(nav&NAV_LEFT&&pfocus%COLS){pfocus--;m=1;}
 if(nav&NAV_RIGHT&&pfocus%COLS<COLS-1&&pfocus+1<nPhotos){pfocus++;m=1;}
 if(nav&NAV_UP&&pfocus>=COLS){pfocus-=COLS;m=1;}
 if(nav&NAV_DOWN){if(pfocus+COLS<nPhotos){pfocus+=COLS;m=1;}else if(pfocus/COLS<(nPhotos-1)/COLS){pfocus=nPhotos-1;m=1;}}
 if(m){pplace(0);sfx(SFX_MOVE);}
 if(pick&&(pressed&PSP_CTRL_CIRCLE||(pressed&PSP_CTRL_CROSS&&nPhotos))){
  if(pressed&PSP_CTRL_CROSS){sfx(SFX_OK);stateSetWall(photos[pfocus].path);toast(T("This photo is now behind the Home screen."),2500);}else sfx(SFX_BACK);
  go(SCR_SETTINGS);return;
 }
 int isWall=nPhotos&&!strcmp(stateWall(),photos[pfocus].path);
 if(!pick&&nPhotos&&pressed&PSP_CTRL_TRIANGLE){
  sfx(SFX_OK);stateSetWall(isWall?"":photos[pfocus].path);isWall=!isWall;
  toast(isWall?T("This photo is now behind the Home screen."):T("Home picture removed."),2500);
 }
 if(pressed&PSP_CTRL_CROSS){sfx(SFX_OK);if(nPhotos){viewerOpen(NULL,photos[pfocus].path,SCR_PHOTOS);return;}usbEnter(SCR_PHOTOS);return;}
 if(pressed&PSP_CTRL_CIRCLE){sfx(SFX_BACK);go(SCR_HOME);return;}
 groundFlat();statusBar();pageTitle(T("Photos"));
 char sz[24],l[128];fmtSize(sz,sizeof sz,photoBytes);
 if(nPhotos==1)snprintf(l,sizeof l,T("1 photo \xc2\xb7 %s"),sz);else snprintf(l,sizeof l,T("%d photos \xc2\xb7 %s"),nPhotos,sz);
 if(nPhotos)text(F_DATE,462,35,18,l,C_SEC,2,0);
 if(!nPhotos){
  rrect(18,62,444,172,12,C_SURF);
  icon(IC_IMAGE_34,240-17,92,C_TER);
  text(F_NAME,240,136,18,T("No photos yet"),C_INK,1,0);
  text(F_META,240,156,14,T("Put JPEG or PNG pictures in the PICTURE folder by USB."),C_SEC,1,0);
  Hint h[]={{'x',T("USB mode")},{'o',T("Back")}};bottomStrip(h,2);return;
 }
 int s=(int)(animVal(&pscroll)+.5f);
 gfxClip(0,58,SCR_W,238);
 for(int i=(s/PITCH)*COLS;i<nPhotos&&i<(s/PITCH+3)*COLS;i++){
  int x=18+(i%COLS)*(CW+4),y=62+(i/COLS)*PITCH-s;
  thumbCover(photos[i].path,x,y,CW,CH,8,i==pfocus?3:1,IC_IMAGE_22);
 }
 gfxClip(0,0,SCR_W,SCR_H);
 // keep the ring inside the visible band
 focusRing(&pring,0,0);
 Hint h[3];int n=0;h[n++]=(Hint){'x',pick?T("Choose"):T("View")};
 if(!pick)h[n++]=(Hint){'t',isWall?T("Remove"):T("Background")};
 h[n++]=(Hint){'o',T("Back")};
 bottomStrip(h,n);
}

// ---- viewer ----
static char vlist[MAX_PHOTOS][192];static int vn,vi,vback=SCR_PHOTOS;static unsigned vT0,vShown;
void viewerOpen(const char*dir,const char*name,int backTo){
 vn=0;vi=0;vback=backTo;
 if(!dir){for(int i=0;i<nPhotos;i++){strcpy(vlist[vn],photos[i].path);if(!strcmp(photos[i].path,name))vi=vn;vn++;}}
 else{
  static FItem it[256];int n=fsList(dir,it,256);
  for(int i=0;i<n&&vn<MAX_PHOTOS;i++){const char*e=fsExt(it[i].name);
   if(it[i].kind==K_PHOTO&&(!strcasecmp(e,".jpg")||!strcasecmp(e,".jpeg")||!strcasecmp(e,".png")||!strcasecmp(e,".thm"))){
    fsJoin(vlist[vn],192,dir,it[i].name);if(!vlist[vn][0])continue;if(!strcasecmp(it[i].name,name))vi=vn;vn++;}}
 }
 vT0=nowUs;vShown=nowUs;
 screen=SCR_VIEWER;
}
void viewerFrame(int nav,unsigned pressed){
 if(nav|pressed)vT0=nowUs;
 if(nav&NAV_LEFT||pressed&PSP_CTRL_LTRIGGER){if(vi>0){vi--;vShown=nowUs;sfx(SFX_MOVE);}}
 if(nav&NAV_RIGHT||pressed&PSP_CTRL_RTRIGGER){if(vi<vn-1){vi++;vShown=nowUs;sfx(SFX_MOVE);}}
 if(pressed&PSP_CTRL_CIRCLE){sfx(SFX_BACK);screen=vback;if(vback==SCR_PHOTOS)photosEnter();return;}
 rect(0,0,SCR_W,SCR_H,RGB(0,0,0));
 const char*p=vn?vlist[vi]:"";
 const Tex*t=imgGet(p,IMG_FILE,480,4);
 if(vi+1<vn)imgGet(vlist[vi+1],IMG_FILE,480,1);  // the next one, ready before you get there
 if(vi>0)imgGet(vlist[vi-1],IMG_FILE,480,0);
 const Tex*show=t?t:imgGet(p,IMG_FILE,128,5);  // the thumbnail, scaled up, until the full picture is ready
 if(show){
  float k=480.f/show->w;if(show->h*k>272)k=272.f/show->h;
  int w=(int)(show->w*k+.5f),h=(int)(show->h*k+.5f);
  image(show,0,0,show->w,show->h,(480-w)/2,(272-h)/2,w,h,0,0,0xFFFFFFFF,1);
 }else if(imgMissing(p,IMG_FILE,480)||imgMissing(p,IMG_FILE,128)){
  icon(IC_IMAGE_34,240-17,96,C_TER);
  text(F_NAME,240,138,18,T("Can't show this picture"),C_INK,1,0);
  text(F_META,240,158,14,T("It may be damaged, or too big: PNGs up to 2.5 megapixels, JPEGs up to about 30."),C_SEC,1,440);
 }
 // name and place, then they get out of the way
 float since=(nowUs-vT0)/1e6f,a=since<2.5f?1:since<2.8f?1-(since-2.5f)/.3f:0;
 if(a>0){
  rect(0,0,SCR_W,30,RGBA(0,0,0,(int)(150*a)));
  text(F_TILE,16,8,16,baseName(p),withAlpha(C_INK,a),0,330);
  char c[48];snprintf(c,sizeof c,T("%d of %d"),vi+1,vn);text(F_DATE,464,7,18,c,withAlpha(C_SEC,a),2,0);
  rect(0,240,SCR_W,32,RGBA(0,0,0,(int)(150*a)));
  int x=464;x-=text(F_HINT,x,248,16,T("Back"),withAlpha(C_SEC,a),2,0)+5;
  x-=13;rrect(x,250,13,13,6.5f,RGBA(255,255,255,(int)(31*a)));icon(IC_BTN_O_13,x,250,withAlpha(C_PS_O,a));
  x-=12;x-=text(F_HINT,x,248,16,T("Next"),withAlpha(C_SEC,a),2,0)+5;
  x-=26;rrect(x,249,26,14,4,RGBA(255,255,255,(int)(36*a)));icon(IC_CARETLEFT_8,x+5,252,withAlpha(C_SEC,a));icon(IC_CARETRIGHT_8,x+14,252,withAlpha(C_SEC,a));
 }
}

// ================= Videos =================
#define MAX_VIDEOS 64
static Media videos[MAX_VIDEOS];static int nVideos;static unsigned long long videoBytes;
static unsigned be32(const unsigned char*b){return (unsigned)b[0]<<24|b[1]<<16|b[2]<<8|b[3];}
// MP4 length from moov/mvhd (walks the top-level boxes with seeks; the film data itself is never read).
static unsigned mp4Duration(const char*p){
 SceUID fd=sceIoOpen(p,PSP_O_RDONLY,0);if(fd<0)return 0;
 long long size=sceIoLseek(fd,0,PSP_SEEK_END),pos=0;unsigned d=0;
 for(int guard=0;pos+8<=size&&guard<64;guard++){
  unsigned char h[16];sceIoLseek(fd,pos,PSP_SEEK_SET);if(sceIoRead(fd,h,16)<8)break;
  long long len=be32(h);int hl=8;
  if(len==1){len=(long long)be32(h+8)<<32|be32(h+12);hl=16;}else if(len==0)len=size-pos;
  if(len<8)break;
  if(!memcmp(h+4,"moov",4)){
   long long q=pos+hl,end=pos+len;
   for(int g2=0;q+8<=end&&g2<64;g2++){
    unsigned char b[32];sceIoLseek(fd,q,PSP_SEEK_SET);if(sceIoRead(fd,b,32)<32)break;
    unsigned l=be32(b);if(l<8)break;
    if(!memcmp(b+4,"mvhd",4)){
     if(b[8]==0){unsigned ts=be32(b+20),du=be32(b+24);if(ts)d=du/ts;}
     else{unsigned char e[16];sceIoLseek(fd,q+28,PSP_SEEK_SET);if(sceIoRead(fd,e,12)==12){unsigned ts=be32(e);unsigned long long du=(unsigned long long)be32(e+4)<<32|be32(e+8);if(ts)d=du/ts;}}
     break;
    }
    q+=l;
   }
   break;
  }
  pos+=len;
 }
 sceIoClose(fd);return d;
}
static volatile int vidRun;
static int vidThread(SceSize a,void*b){(void)a;(void)b;
 for(int i=0;i<nVideos;i++){
  Media*v=&videos[i];
  if(!strcasecmp(fsExt(v->path),".mp4"))v->dur=mp4Duration(v->path);
  // a thumbnail beside it: same name .THM (what the PSP writes) or .JPG / .PNG
  static const char*const ext[]={".THM",".thm",".JPG",".jpg",".PNG",".png"};
  for(int k=0;k<6&&!v->thumb[0];k++){char t[192];strncpy(t,v->path,sizeof t-1);t[sizeof t-1]=0;char*d=strrchr(t,'.');
   if(d&&d-t+5<(int)sizeof t){strcpy(d,ext[k]);SceIoStat s;if(sceIoGetstat(t,&s)>=0)strcpy(v->thumb,t);}}
 }
 vidRun=0;sceKernelExitDeleteThread(0);return 0;
}
void videosScan(void){
 nVideos=0;scanInto("ms0:/VIDEO",0,videos,&nVideos,MAX_VIDEOS,K_VIDEO);
 qsort(videos,nVideos,sizeof*videos,byNewest);
 videoBytes=0;for(int i=0;i<nVideos;i++)videoBytes+=videos[i].size;
 if(vidRun)return;vidRun=1;
 SceUID th=sceKernelCreateThread("vid",vidThread,0x34,0x4000,PSP_THREAD_ATTR_USER,0);
 if(th>=0)sceKernelStartThread(th,0,0);else vidRun=0;
}
int videoCount(void){return nVideos;}
const char*videoThumb(int i){return i>=0&&i<nVideos?videos[i].thumb:"";}

void videoHandOff(const char*name){
 char t[240];snprintf(t,sizeof t,T("Watch %s"),name);
 sonyMenuAsk(t,T(WORDMARK " can't play video yet, so Sony's player does.\n" WORDMARK " closes; in Sony's menu choose\nVideo, then Memory Stick."),1);
}

static int vfocus;static BoxAnim vring;static Anim vscroll;  // vfocus 0: featured card; 1..: list rows (last: Add videos)
#define VROW 52
static int rows(void){return nVideos?nVideos:0;}  // list rows: videos 1.. plus T("Add videos")
static void vplace(int snap){
 if(vfocus==0){boxTo(&vring,18,62,236,172,12,snap);return;}
 int r=vfocus-1;float s=vscroll.to;
 if(r*VROW<s)s=r*VROW;if(r*VROW>s+2*VROW)s=(r-2)*VROW;if(s<0)s=0;
 if(snap)animSet(&vscroll,s);else animTo(&vscroll,s,FOCUS_MS);
 boxTo(&vring,268,62+r*VROW-(int)s,72,41,7,snap);
}
void videosEnter(void){vfocus=0;animSet(&vscroll,0);vplace(1);}
static void vthumb(int i,int x,int y,int w,int h,float r,int bottomSquare,int prio){
 const char*p=videos[i].thumb;
 const Tex*t=p[0]?imgGet(p,IMG_FILE,w>100?256:128,prio):NULL;
 if(t){imageCover(t,x,y,w,h,r,bottomSquare,0xFFFFFFFF);return;}
 if(bottomSquare){rrect(x,y,w,h,r,C_SURF2);rect(x,y+h-(int)r-1,w,(int)r+1,C_SURF2);}else rrect(x,y,w,h,r,C_SURF2);
 int ic=w>100?IC_FILMSLATE_34:IC_FILMSLATE_22;
 icon(ic,x+(w-iconW(ic))/2,y+(h-iconH(ic))/2,C_TER);
}
static void vmeta(int i,char*o,int n){
 char a[16],b[24];fmtSize(b,sizeof b,videos[i].size);
 if(videos[i].dur){fmtClock(a,sizeof a,videos[i].dur);snprintf(o,n,"%s \xc2\xb7 %s",a,b);}else snprintf(o,n,"%s",b);
}
void videosFrame(int nav,unsigned pressed){
 int total=rows();  // list rows = (nVideos-1) videos + 1 T("Add videos")
 int listN=nVideos?nVideos:1;
 int m=0;
 if(vfocus==0){if(nav&NAV_RIGHT&&nVideos){vfocus=1;m=1;}}
 else{
  if(nav&NAV_LEFT){vfocus=0;m=1;}
  if(nav&NAV_UP&&vfocus>1){vfocus--;m=1;}
  if(nav&NAV_DOWN&&vfocus<listN){vfocus++;m=1;}
 }
 (void)total;
 if(m){vplace(0);sfx(SFX_MOVE);}
 if(pressed&PSP_CTRL_CIRCLE){sfx(SFX_BACK);go(SCR_HOME);return;}
 if(pressed&PSP_CTRL_CROSS){
  sfx(SFX_OK);
  int addRow=nVideos?listN:0;
  if(!nVideos||vfocus==addRow){usbEnter(SCR_VIDEOS);return;}
  char t[96];niceTitle(t,sizeof t,videos[vfocus].path);videoHandOff(t);
 }
 groundFlat();statusBar();pageTitle(T("Videos"));
 char sz[24],l[128];fmtSize(sz,sizeof sz,videoBytes);
 if(nVideos){if(nVideos==1)snprintf(l,sizeof l,T("1 video \xc2\xb7 %s"),sz);else snprintf(l,sizeof l,T("%d videos \xc2\xb7 %s"),nVideos,sz);text(F_DATE,462,35,18,l,C_SEC,2,0);}

 // featured: the newest video
 rrect(18,62,236,172,12,C_SURF);
 if(nVideos){
  vthumb(0,18,62,236,124,12,1,vfocus==0?3:2);
  char t[96],mm[64];niceTitle(t,sizeof t,videos[0].path);vmeta(0,mm,sizeof mm);
  int pw=playPill(244,62+124+24,T("Watch"));
  text(F_NAME,28,62+124+8,17,t,C_INK,0,236-pw-28);
  text(F_META,28,62+124+25,13,mm,C_SEC,0,236-pw-28);
 }else{
  icon(IC_FILMSLATE_34,136-17,100,C_TER);
  text(F_NAME,136,146,18,T("No videos yet"),C_INK,1,0);
  text(F_META,136,166,14,T("MP4s go in the VIDEO folder"),C_SEC,1,0);
 }
 // the list
 int s=(int)(animVal(&vscroll)+.5f);
 gfxClip(260,58,SCR_W,238);
 for(int r=0;r<listN;r++){
  int y=62+r*VROW-s;if(y>238||y+VROW<58)continue;
  int i=r+1;
  if(nVideos&&i<nVideos){
   vthumb(i,268,y,72,41,7,0,vfocus==r+1?2:1);
   char t[96],mm[64];niceTitle(t,sizeof t,videos[i].path);vmeta(i,mm,sizeof mm);
   text(F_TILE,350,y+5,16,t,C_INK,0,112);
   text(F_META,350,y+22,13,mm,C_SEC,0,112);
  }else{
   rrect(268,y,72,41,7,C_SURF);
   icon(IC_PLUS_15,268+29,y+13,C_SEC);
   text(F_TILE,350,y+5,16,T("Add videos"),C_SEC,0,112);
   text(F_META,350,y+22,13,T("MP4s to VIDEO, by USB"),C_TER,0,112);
  }
 }
 gfxClip(0,0,SCR_W,SCR_H);
 if(nVideos)focusRing(&vring,0,0);
 int onAdd=nVideos&&vfocus==listN;
 Hint h[]={{'x',!nVideos||onAdd?T("USB mode"):T("Watch")},{'o',T("Back")}};
 bottomStrip(h,2);
}
