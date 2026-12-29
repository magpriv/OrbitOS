#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "state.h"
#include "sys.h"

#define MAX_GAMES 64
typedef struct{char path[256];unsigned total,lastStart;}Rec;
typedef struct{char last[256],pending[256];unsigned pendingStart;int n;Rec g[MAX_GAMES];}State;
static State s,undo;
static char file[256],fNew[260];
// Launcher settings (M3): plain key=value lines in the same file. Unknown keys are kept as they are.
#define MAX_KV 48
static struct{char k[24];int v;}kv[MAX_KV];static int nkv;
// Written whole beside the old one, then swapped in: if the power goes, one complete file is always there.
static int bad;static void put(SceUID fd,const char*l,int n){if(sceIoWrite(fd,l,n)!=n)bad=1;}

static Rec*find(const char*p,int make){
 for(int i=0;i<s.n;i++)if(!strcmp(s.g[i].path,p))return &s.g[i];
 if(!make||s.n>=MAX_GAMES)return NULL;
 Rec*r=&s.g[s.n++];memset(r,0,sizeof*r);strncpy(r->path,p,sizeof r->path-1);return r;
}
static char wall[192];
// Seconds played per day: week[0] on day weekDay, week[1] the day before...
static int weekDay;static unsigned week[7];
static void weekTo(int d){  // move on to day d
 if(d<=weekDay&&weekDay-d<7)return;
 int k=d-weekDay;if(k<0||k>7)k=7;   // a clock that went far back starts the week again
 for(int i=6;i>=0;i--)week[i]=i>=k?week[i-k]:0;
 weekDay=d;
}
extern int cardLocked;static int waiting;
static void save(void){
 if(cardLocked){waiting=1;return;}
 SceUID fd=sceIoOpen(fNew,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);bad=0;
 if(fd<0)return;
 char line[400];int n;
 n=snprintf(line,sizeof line,"# OrbitOS settings. Written by the launcher; safe to delete (last played and play times reset).\r\n");put(fd,line,n);
 if(s.last[0]){n=snprintf(line,sizeof line,"last=%s\r\n",s.last);put(fd,line,n);}
 if(s.pending[0]){n=snprintf(line,sizeof line,"pending=%s|%u\r\n",s.pending,s.pendingStart);put(fd,line,n);}
 for(int i=0;i<s.n;i++){n=snprintf(line,sizeof line,"game=%s|%u|%u\r\n",s.g[i].path,s.g[i].total,s.g[i].lastStart);put(fd,line,n);}
 if(wall[0]){n=snprintf(line,sizeof line,"wall=%s\r\n",wall);put(fd,line,n);}
 if(weekDay){n=snprintf(line,sizeof line,"week=%d|%u|%u|%u|%u|%u|%u|%u\r\n",weekDay,week[0],week[1],week[2],week[3],week[4],week[5],week[6]);put(fd,line,n);}
 for(int i=0;i<nkv;i++){n=snprintf(line,sizeof line,"%s=%d\r\n",kv[i].k,kv[i].v);put(fd,line,n);}
 if(sceIoClose(fd)<0)bad=1;
 if(bad){sceIoRemove(fNew);return;}
 sceIoRemove(file);sceIoRename(fNew,file);
}
void stateFlush(void){if(waiting){waiting=0;save();}}
void stateLoad(const char*path){
 strncpy(file,path,sizeof file-1);memset(&s,0,sizeof s);nkv=0;wall[0]=0;weekDay=0;memset(week,0,sizeof week);
 snprintf(fNew,sizeof fNew,"%s",file);{char*d=strrchr(fNew,'.');if(d)strcpy(d,".NEW");}
 {SceIoStat t;if(sceIoGetstat(file,&t)<0&&sceIoGetstat(fNew,&t)>=0)sceIoRename(fNew,file);}   // a swap cut short: the new one is complete
 SceUID fd=sceIoOpen(file,PSP_O_RDONLY,0);if(fd<0)return;
 static char buf[24*1024];int len=sceIoRead(fd,buf,sizeof buf-1);sceIoClose(fd);
 if(len<=0)return;buf[len]=0;
 for(char*l=strtok(buf,"\r\n");l;l=strtok(NULL,"\r\n")){
  if(!strncmp(l,"last=",5))strncpy(s.last,l+5,sizeof s.last-1);
  else if(!strncmp(l,"pending=",8)){char*b=strchr(l+8,'|');if(b){*b=0;strncpy(s.pending,l+8,sizeof s.pending-1);s.pendingStart=strtoul(b+1,NULL,10);}}
  else if(!strncmp(l,"game=",5)){char*b=strchr(l+5,'|');if(!b)continue;*b=0;Rec*r=find(l+5,1);if(!r)continue;
   char*c=strchr(b+1,'|');r->total=strtoul(b+1,NULL,10);if(c)r->lastStart=strtoul(c+1,NULL,10);}
  else if(!strncmp(l,"wall=",5)){if(!strncmp(l+5,"ms0:/",5)&&strlen(l+5)<sizeof wall)strcpy(wall,l+5);}
  else if(!strncmp(l,"week=",5)){char*e;weekDay=strtol(l+5,&e,10);for(int i=0;i<7&&*e=='|';i++){week[i]=strtoul(e+1,&e,10);if(week[i]>86400u*2)week[i]=0;}}
  else{char*e=strchr(l,'=');if(e&&e-l<24&&nkv<MAX_KV&&l[0]!='#'){*e=0;strcpy(kv[nkv].k,l);kv[nkv].v=strtol(e+1,NULL,10);nkv++;}}
 }
}
int statePending(void){return s.pending[0]!=0;}
void stateSettle(void){
 if(!s.pending[0])return;
 unsigned now=sysNow();
 Rec*r=find(s.pending,1);
 if(r&&now>s.pendingStart){unsigned d=now-s.pendingStart;if(d>MAX_SESSION)d=MAX_SESSION;r->total+=d;
  int day=sysDay(s.pendingStart);weekTo(day);if(weekDay-day>=0&&weekDay-day<7)week[weekDay-day]+=d;}
 s.pending[0]=0;s.pendingStart=0;
 save();
}
void stateLaunch(const char*game){
 undo=s;
 unsigned now=sysNow();
 strncpy(s.last,game,sizeof s.last-1);
 strncpy(s.pending,game,sizeof s.pending-1);s.pendingStart=now;
 Rec*r=find(game,1);if(r)r->lastStart=now;
 save();
}
void stateUndoLaunch(void){s=undo;save();}
const char*stateLast(void){return s.last;}
unsigned statePlayed(const char*game,unsigned*lastStart){
 Rec*r=find(game,0);
 if(lastStart)*lastStart=r?r->lastStart:0;
 return r?r->total:0;
}

const char*stateGame(int i,unsigned*total){if(i<0||i>=s.n)return NULL;*total=s.g[i].total;return s.g[i].path;}
void stateWeek(unsigned o[7]){
 int d=sysDay(sysNow())-weekDay;
 for(int i=0;i<7;i++){int k=i-d;o[i]=weekDay&&k>=0&&k<7?week[k]:0;}
}
const char*stateWall(void){return wall;}
void stateSetWall(const char*p){if(strlen(p)<sizeof wall){strcpy(wall,p);save();}}

int stateGet(const char*k,int def){
 for(int i=0;i<nkv;i++)if(!strcmp(kv[i].k,k))return kv[i].v;
 return def;
}
void stateSet(const char*k,int v){
 int i=0;for(;i<nkv;i++)if(!strcmp(kv[i].k,k))break;
 if(i==nkv){if(nkv>=MAX_KV)return;strncpy(kv[i].k,k,23);kv[i].k[23]=0;nkv++;}
 else if(kv[i].v==v)return;
 kv[i].v=v;save();
}
