#include "lang.h"
#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <pspaudio.h>
#include <psputility.h>
#include <pspmp3.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "music.h"
#include "id3.h"
#include "fs.h"
#include "launch.h"

Track tracks[MAX_TRACKS];
volatile int nTracks,libState;
char musicErr[96];
int musicShuffle,musicRepeat;
static int order[MAX_TRACKS],qpos;

// ---- library ----
static int byPath(const void*a,const void*b){return strcasecmp(((const Track*)a)->path,((const Track*)b)->path);}
static void scanDir(const char*dir,int depth,int*n){
 if(depth>4)return;
 SceUID d=sceIoDopen(dir);if(d<0)return;
 SceIoDirent de;memset(&de,0,sizeof de);
 char sub[192];
 while(*n<MAX_TRACKS&&sceIoDread(d,&de)>0){
  if(de.d_name[0]!='.'){
   fsJoin(sub,sizeof sub,dir,de.d_name);
   if(!sub[0]){}
   else if(FIO_S_ISDIR(de.d_stat.st_mode))scanDir(sub,depth+1,n);
   else if(!strcasecmp(fsExt(de.d_name),".mp3")){
    Track*t=&tracks[*n];memset(t,0,sizeof*t);strncpy(t->path,sub,sizeof t->path-1);
    const char*f=strrchr(dir,'/');strncpy(t->folder,f?f+1:dir,sizeof t->folder-1);
    (*n)++;
   }
  }
  memset(&de,0,sizeof de);
 }
 sceIoDclose(d);
}
static void resetOrder(void){for(int i=0;i<nTracks;i++)order[i]=i;}
static volatile int libRun;
static int libThread(SceSize a,void*b){(void)a;(void)b;
 int n=0;scanDir("ms0:/MUSIC",0,&n);
 qsort(tracks,n,sizeof*tracks,byPath);
 nTracks=n;resetOrder();libState=1;
 for(int i=0;i<n;i++){
  Id3 t;if(!id3Read(tracks[i].path,&t)){
   strncpy(tracks[i].title,t.title,sizeof tracks[i].title-1);strncpy(tracks[i].artist,t.artist,sizeof tracks[i].artist-1);
   strncpy(tracks[i].album,t.album,sizeof tracks[i].album-1);}
  tracks[i].tagged=1;
 }
 libRun=0;sceKernelExitDeleteThread(0);return 0;
}
static void libStart(void){
 if(libRun)return;libRun=1;libState=0;nTracks=0;
 SceUID th=sceKernelCreateThread("lib",libThread,0x33,0x8000,PSP_THREAD_ATTR_USER,0);
 if(th>=0)sceKernelStartThread(th,0,0);else libRun=0;
}
const char*trackTitle(int i){
 static char b[80];if(i<0||i>=nTracks)return "";
 if(tracks[i].title[0])return tracks[i].title;
 const char*s=strrchr(tracks[i].path,'/');strncpy(b,s?s+1:tracks[i].path,sizeof b-1);b[sizeof b-1]=0;
 char*d=strrchr(b,'.');if(d)*d=0;return b;
}
const char*trackArtist(int i){return i>=0&&i<nTracks&&tracks[i].artist[0]?tracks[i].artist:T("Unknown artist");}
int musicAddFile(const char*p){
 for(int i=0;i<nTracks;i++)if(!strcasecmp(tracks[i].path,p))return i;
 if(nTracks>=MAX_TRACKS||!libState)return -1;
 Track*t=&tracks[nTracks];memset(t,0,sizeof*t);strncpy(t->path,p,sizeof t->path-1);
 char dir[192];strncpy(dir,p,sizeof dir-1);dir[sizeof dir-1]=0;char*s=strrchr(dir,'/');if(s)*s=0;
 s=strrchr(dir,'/');strncpy(t->folder,s?s+1:dir,sizeof t->folder-1);
 Id3 id;if(!id3Read(p,&id)){strncpy(t->title,id.title,79);strncpy(t->artist,id.artist,55);strncpy(t->album,id.album,55);}
 t->tagged=1;order[nTracks]=nTracks;
 return nTracks++;
}

// ---- player thread ----
#define OUT_N 1152
static volatile int cur=-1,playing,wantSeq,haveSeq,wantTrack=-1,suspendReq,suspended;
static volatile unsigned posSamples,rate=44100;static volatile float dur;
static SceUID fd=-1;static int h=-1,chans=2,srcRate;
static unsigned char mp3Buf[16*1024] __attribute__((aligned(64)));
static short pcmBuf[16*1024/2] __attribute__((aligned(64)));
static short out[OUT_N*2] __attribute__((aligned(64)));static int outN;
static int modOk;

static void closeTrack(void){
 if(h>=0){sceMp3ReleaseMp3Handle(h);h=-1;}
 if(fd>=0){sceIoClose(fd);fd=-1;}
}
// Length from the first frame: a Xing/Info or VBRI frame count if there is one, else constant bit rate.
static float estimate(unsigned start,unsigned end){
 unsigned char b[2048];sceIoLseek32(fd,start,PSP_SEEK_SET);int n=sceIoRead(fd,b,sizeof b);
 static const int br1[16]={0,32,40,48,56,64,80,96,112,128,160,192,224,256,320,0},br2[16]={0,8,16,24,32,40,48,56,64,80,96,112,128,144,160,0};
 static const int sr[3]={44100,48000,32000};
 for(int i=0;i+4<n;i++){
  if(b[i]!=0xFF||(b[i+1]&0xE0)!=0xE0)continue;
  int ver=(b[i+1]>>3)&3,lay=(b[i+1]>>1)&3,bri=b[i+2]>>4,sri=(b[i+2]>>2)&3,mono=(b[i+3]>>6)==3;
  if(ver==1||lay!=1||bri==0||bri==15||sri==3)continue;
  int mpeg1=ver==3,rateHz=sr[sri]>>(ver==3?0:ver==2?1:2),spf=mpeg1?1152:576;
  int xo=i+4+(mpeg1?(mono?17:32):(mono?9:17));
  if(xo+12<n&&(!memcmp(b+xo,"Xing",4)||!memcmp(b+xo,"Info",4))&&(b[xo+7]&1)){
   unsigned fr=b[xo+8]<<24|b[xo+9]<<16|b[xo+10]<<8|b[xo+11];return (float)fr*spf/rateHz;}
  if(i+36+18<n&&!memcmp(b+i+36,"VBRI",4)){unsigned fr=b[i+50]<<24|b[i+51]<<16|b[i+52]<<8|b[i+53];return (float)fr*spf/rateHz;}
  int kbps=mpeg1?br1[bri]:br2[bri];
  return kbps?(float)(end-start)*8/(kbps*1000.f):0;
 }
 return 0;
}
static int feed(void){
 if(sceMp3CheckStreamDataNeeded(h)<=0)return 0;
 SceUChar8*dst;SceInt32 tw,pos;
 if(sceMp3GetInfoToAddStreamData(h,&dst,&tw,&pos)<0)return -1;
 int r=0;
 if(tw>0){
  sceIoLseek32(fd,pos,PSP_SEEK_SET);r=sceIoRead(fd,dst,tw);
  if(r<0){  // the card went away for a moment (sleep): open it again once
   sceIoClose(fd);fd=sceIoOpen(tracks[cur].path,PSP_O_RDONLY,0);if(fd<0)return -1;
   sceIoLseek32(fd,pos,PSP_SEEK_SET);r=sceIoRead(fd,dst,tw);if(r<0)return -1;}
 }
 return sceMp3NotifyAddStreamData(h,r);
}
static int openTrack(int i){
 closeTrack();
 cur=i;posSamples=0;dur=0;outN=0;
 if(!modOk){playing=0;return -1;}
 Id3 t;id3Read(tracks[i].path,&t);
 fd=sceIoOpen(tracks[i].path,PSP_O_RDONLY,0);
 if(fd<0){snprintf(musicErr,sizeof musicErr,T("Can't open this song (0x%08X)"),(unsigned)fd);playing=0;return -1;}
 unsigned size=sceIoLseek32(fd,0,PSP_SEEK_END),end=size;
 {unsigned char tg[3];if(size>128){sceIoLseek32(fd,size-128,PSP_SEEK_SET);if(sceIoRead(fd,tg,3)==3&&!memcmp(tg,"TAG",3))end=size-128;}}
 SceMp3InitArg a;memset(&a,0,sizeof a);
 a.mp3StreamStart=t.tagEnd;a.mp3StreamEnd=end;a.mp3Buf=mp3Buf;a.mp3BufSize=sizeof mp3Buf;a.pcmBuf=(SceUChar8*)pcmBuf;a.pcmBufSize=sizeof pcmBuf;
 h=sceMp3ReserveMp3Handle(&a);
 if(h<0){snprintf(musicErr,sizeof musicErr,"MP3 decoder busy (0x%08X)",(unsigned)h);closeTrack();playing=0;return -1;}
 dur=estimate(t.tagEnd,end);
 if(feed()<0){closeTrack();playing=0;return -1;}
 int r=sceMp3Init(h);
 if(r<0){snprintf(musicErr,sizeof musicErr,T("Not a song the PSP can play (0x%08X)"),(unsigned)r);closeTrack();playing=0;return -1;}
 rate=sceMp3GetSamplingRate(h);chans=sceMp3GetMp3ChannelNum(h);if(chans<1)chans=2;
 if((int)rate!=srcRate){if(srcRate)sceAudioSRCChRelease();sceAudioSRCChReserve(OUT_N,rate,2);srcRate=rate;}
 musicErr[0]=0;
 return 0;
}
static int nextInQueue(int wrap){
 if(!nTracks)return -1;
 int q=qpos+1;if(q>=nTracks){if(!wrap)return -1;q=0;}
 return order[q];
}
static void syncQpos(int t){for(int q=0;q<nTracks;q++)if(order[q]==t){qpos=q;return;}}
static int playerThread(SceSize a,void*b){(void)a;(void)b;
 while(1){
  if(suspendReq){closeTrack();suspended=1;suspendReq=0;}
  if(wantSeq!=haveSeq){haveSeq=wantSeq;suspended=0;if(wantTrack>=0&&openTrack(wantTrack)==0)playing=1;}
  if(!playing||h<0||suspended){sceKernelDelayThread(10000);continue;}
  if(feed()<0){playing=0;continue;}
  SceShort16*pcm;int bytes=sceMp3Decode(h,&pcm);
  if(bytes<=0){
   // End of the song (or an unreadable frame): the next one, as the queue and repeat say.
   if(outN){memset(out+outN*2,0,(OUT_N-outN)*4);sceAudioSRCOutputBlocking(PSP_AUDIO_VOLUME_MAX,out);outN=0;}
   // Songs that give no sound at all, one after another (once each at most): stop, instead of going round for ever.
   static int dud;dud=posSamples?0:dud+1;
   if(dud&&dud>=(musicRepeat==2?1:nTracks)){dud=0;playing=0;snprintf(musicErr,sizeof musicErr,T("Not a song the PSP can play (0x%08X)"),(unsigned)bytes);continue;}
   if(dud)sceKernelDelayThread(20000);
   int nx=musicRepeat==2?cur:nextInQueue(musicRepeat==1);
   if(nx<0){int c=cur;openTrack(c);playing=0;}  // end of the list: back to the start of this song, paused
   else{syncQpos(nx);if(openTrack(nx))playing=0;}
   continue;
  }
  int n=bytes/(2*chans);posSamples+=n;
  for(int i=0;i<n;i++){
   short l=pcm[i*chans],r=chans>1?pcm[i*chans+1]:l;
   out[outN*2]=l;out[outN*2+1]=r;
   if(++outN==OUT_N){sceAudioSRCOutputBlocking(PSP_AUDIO_VOLUME_MAX,out);outN=0;}
  }
 }
 return 0;
}

// ---- button sounds: short soft ticks, made once ----
int sfxOn=1;
#define SFX_N 1536
static short sfxBuf[3][SFX_N*2] __attribute__((aligned(64)));
static volatile int sfxReq=-1;
static int sfxThread(SceSize a,void*b){(void)a;(void)b;
 int ch=sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL,256,PSP_AUDIO_FORMAT_STEREO);
 if(ch<0)return 0;
 while(1){
  int k=sfxReq;
  if(k<0){sceKernelDelayThread(4000);continue;}
  sfxReq=-1;
  for(int i=0;i<SFX_N/256;i++){sceAudioOutputPannedBlocking(ch,PSP_AUDIO_VOLUME_MAX,PSP_AUDIO_VOLUME_MAX,sfxBuf[k]+i*512);if(sfxReq>=0)break;}
 }
 return 0;
}
void sfx(int k){if(sfxOn)sfxReq=k;}

void musicInit(void){
 int r1=sceUtilityLoadModule(PSP_MODULE_AV_AVCODEC),r2=sceUtilityLoadModule(PSP_MODULE_AV_MP3);
 int r3=sceMp3InitResource();
 char line[128];snprintf(line,sizeof line,"music: avcodec 0x%08X, mp3 0x%08X, init 0x%08X",(unsigned)r1,(unsigned)r2,(unsigned)r3);logLine(line);
 modOk=r3>=0;
 if(!modOk)snprintf(musicErr,sizeof musicErr,"MP3 decoder didn't start (0x%08X)",(unsigned)r3);
 // ticks: a 2.4 kHz move, a 1.6 kHz confirm, a falling back; each about 25 ms with a quick decay
 static const float f0[3]={2400,1600,1300},f1[3]={2400,1900,900},amp[3]={.10f,.14f,.11f};
 for(int k=0;k<3;k++)for(int i=0;i<SFX_N;i++){
  float t=i/44100.f,len=k?.035f:.022f,e=t<.002f?t/.002f:expf(-(t-.002f)/(len/3));
  float f=f0[k]+(f1[k]-f0[k])*(t/len>1?1:t/len);
  short v=(short)(sinf(6.2831853f*f*t)*e*amp[k]*32767);sfxBuf[k][i*2]=v;sfxBuf[k][i*2+1]=v;}
 SceUID th=sceKernelCreateThread("player",playerThread,0x12,0x8000,PSP_THREAD_ATTR_USER,0);if(th>=0)sceKernelStartThread(th,0,0);
 th=sceKernelCreateThread("sfx",sfxThread,0x13,0x2000,PSP_THREAD_ATTR_USER,0);if(th>=0)sceKernelStartThread(th,0,0);
 libStart();
}
void musicRescan(void){playing=0;wantTrack=-1;suspendReq=1;while(suspendReq)sceKernelDelayThread(2000);cur=-1;libStart();}
int musicCur(void){return cur;}
int musicPlaying(void){return playing;}
float musicPos(void){return rate?(float)posSamples/rate:0;}
float musicDur(void){return dur;}
void musicPlay(int t){if(t<0||t>=nTracks)return;syncQpos(t);wantTrack=t;playing=0;wantSeq++;}
void musicToggle(void){
 if(cur<0||suspended){if(nTracks)musicPlay(cur>=0?cur:order[0]);return;}
 playing=!playing;
}
void musicNext(void){if(cur<0)return;int n=nextInQueue(1);if(n>=0)musicPlay(n);}
void musicPrev(void){
 if(cur<0)return;
 if(musicPos()>3||qpos==0){musicPlay(cur);return;}
 musicPlay(order[qpos-1]);
}
void musicSetShuffle(int on){
 musicShuffle=on;
 resetOrder();
 if(on&&nTracks>1){
  for(int i=nTracks-1;i>0;i--){int j=rand()%(i+1),t=order[i];order[i]=order[j];order[j]=t;}
  if(cur>=0)for(int q=0;q<nTracks;q++)if(order[q]==cur){order[q]=order[0];order[0]=cur;break;}
 }
 if(cur>=0)syncQpos(cur);else qpos=0;
}
void musicSetRepeat(int r){musicRepeat=r;}
int musicUpNext(void){if(cur<0)return nTracks?order[0]:-1;return musicRepeat==2?cur:nextInQueue(musicRepeat==1);}
int musicQueuePos(int*total){*total=nTracks;return qpos+1;}
void musicSuspend(void){playing=0;suspendReq=1;while(suspendReq)sceKernelDelayThread(2000);}
int musicOrder(int q){return q>=0&&q<nTracks?order[q]:-1;}
