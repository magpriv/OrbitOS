#include "lang.h"
#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include "fs.h"
#include "sys.h"
#include "launch.h"

const char*const kindName[]={"Folder","Game","Disc image","Data","Music","Photo","Video","Text","File"};
static char self[200];

const char*fsExt(const char*n){const char*d=strrchr(n,'.');return d?d:"";}
int fsKind(const char*n,int dir){
 if(dir)return K_FOLDER;
 const char*e=fsExt(n);
 static const struct{const char*e;int k;}t[]={{".pbp",K_GAME},{".prx",K_DATA},{".iso",K_DISC},{".cso",K_DISC},{".zso",K_DISC},
  {".bin",K_DATA},{".dat",K_DATA},{".sfo",K_DATA},{".mp3",K_MUSIC},{".at3",K_MUSIC},{".wav",K_MUSIC},{".m4a",K_MUSIC},
  {".jpg",K_PHOTO},{".jpeg",K_PHOTO},{".png",K_PHOTO},{".bmp",K_PHOTO},{".gif",K_PHOTO},{".mp4",K_VIDEO},{".avi",K_VIDEO},
  {".thm",K_PHOTO},{".txt",K_TEXT},{".ini",K_TEXT},{".cfg",K_TEXT},{".log",K_TEXT},{".md",K_TEXT},{".xml",K_TEXT},{".json",K_TEXT}};
 for(unsigned i=0;i<sizeof t/sizeof*t;i++)if(!strcasecmp(e,t[i].e))return t[i].k;
 return K_FILE;
}
void fsJoin(char*o,int n,const char*dir,const char*name){
 int l=strlen(dir);if(snprintf(o,n,"%s%s%s",dir,l&&dir[l-1]=='/'?"":"/",name)>=n)o[0]=0;
}
static int cmp(const void*a,const void*b){
 const FItem*x=a,*y=b;
 if((x->kind==K_FOLDER)!=(y->kind==K_FOLDER))return x->kind==K_FOLDER?-1:1;
 return strcasecmp(x->name,y->name);
}
int fsList(const char*dir,FItem*out,int max){
 if(!dir[0])return -1;
 SceUID d=sceIoDopen(dir);if(d<0)return d;
 SceIoDirent de;int n=0;
 memset(&de,0,sizeof de);
 while(n<max&&sceIoDread(d,&de)>0){
  if(de.d_name[0]=='.'){memset(&de,0,sizeof de);continue;}
  FItem*f=&out[n++];memset(f,0,sizeof*f);
  strncpy(f->name,de.d_name,sizeof f->name-1);
  int isDir=FIO_S_ISDIR(de.d_stat.st_mode);
  f->kind=fsKind(f->name,isDir);f->size=isDir?0:de.d_stat.st_size;
  f->mtime=*(ScePspDateTime*)&de.d_stat.sce_st_mtime;f->items=-1;
  memset(&de,0,sizeof de);
 }
 sceIoDclose(d);
 qsort(out,n,sizeof*out,cmp);
 return n;
}
int fsCountItems(const char*dir){
 if(!dir[0])return 0;
 SceUID d=sceIoDopen(dir);if(d<0)return 0;
 SceIoDirent de;int n=0;memset(&de,0,sizeof de);
 while(sceIoDread(d,&de)>0){if(de.d_name[0]!='.')n++;memset(&de,0,sizeof de);}
 sceIoDclose(d);return n;
}

// ---- protection ----
void fsSetSelf(const char*d){strncpy(self,d,sizeof self-1);}
static int prefix(const char*p,const char*pre){int l=strlen(pre);return !strncasecmp(p,pre,l)&&(p[l]==0||p[l]=='/');}
int fsProtected(const char*p,char*why,int n){
 if(strncasecmp(p,"ms0:",4)){snprintf(why,n,T("The name or its folders are too long to work on here."));return 1;}
 if(!strncasecmp(p,"ms0:",4)&&(!p[4]||!strcmp(p+4,"/"))){snprintf(why,n,T("The memory stick itself can't be changed here."));return 1;}
 if(prefix(p,"ms0:/PSP/SYSTEM")){snprintf(why,n,T("PSP/SYSTEM belongs to the PSP's own software."));return 1;}
 if(prefix(p,"ms0:/SEPLUGINS")){snprintf(why,n,T("SEPLUGINS holds the plugins ARK loads at start."));return 1;}
 if(self[0]&&prefix(p,self)){snprintf(why,n,T("This is " WORDMARK "'s own folder."));return 1;}
 // ARK's launcher file and the copy of its original, wherever they are (M4.1)
 {const char*b=strrchr(p,'/');b=b?b+1:p;
  if(!strcasecmp(b,"VBOOT.PBP")||!strcasecmp(b,"VBOOT.ARK.PBP")){snprintf(why,n,T("This file is the home screen ARK starts."));return 1;}}
 // any part of the path that is an ARK folder
 const char*s=p;
 while((s=strchr(s,'/'))){s++;if(!strncasecmp(s,"ARK_",4)||(!strncasecmp(s,"ARK",3)&&(s[3]==0||s[3]=='/'))){
  snprintf(why,n,T("ARK folders keep the custom firmware working."));return 1;}}
 return 0;
}
#ifndef WORDMARK
#define WORDMARK "OrbitOS"
#endif

static int survey(const char*path,int depth,int*files,int*folders,unsigned long long*bytes,char*why,int n){
 if(fsProtected(path,why,n))return 1;
 SceIoStat s;if(sceIoGetstat(path,&s)<0)return 0;
 if(!FIO_S_ISDIR(s.st_mode)){(*files)++;*bytes+=s.st_size;return 0;}
 (*folders)++;
 if(depth>14)return 0;
 SceUID d=sceIoDopen(path);if(d<0)return 0;
 SceIoDirent de;memset(&de,0,sizeof de);int prot=0;
 static char sub[16][256];  // one path buffer per depth (recursion without big stack frames)
 while(!prot&&sceIoDread(d,&de)>0){
  if(de.d_name[0]!='.'){fsJoin(sub[depth],256,path,de.d_name);prot=survey(sub[depth],depth+1,files,folders,bytes,why,n);}
  memset(&de,0,sizeof de);
 }
 sceIoDclose(d);
 return prot;
}
int fsSurvey(const char*path,int*files,int*folders,unsigned long long*bytes,char*why,int n){
 *files=*folders=0;*bytes=0;why[0]=0;
 return survey(path,0,files,folders,bytes,why,n);
}

// ---- delete worker ----
static char jobPath[256];static volatile int jobRun,jobDone,jobTotal,jobResult;
static void logDel(const char*k,const char*p,int r){char l[320];snprintf(l,sizeof l,"delete %s %s: 0x%08X",k,p,(unsigned)r);logLine(l);}
static int rmTree(const char*path,int depth){
 SceIoStat s;if(sceIoGetstat(path,&s)<0)return -1;
 char why[8];if(fsProtected(path,why,sizeof why))return -2;  // belt and braces: checked again per file
 if(!FIO_S_ISDIR(s.st_mode)){int r=sceIoRemove(path);jobDone++;logDel("file",path,r);return r;}
 if(depth>16)return -3;
 static char sub[18][256];
 // Read one name at a time and start again after each delete (deleting while a listing is open is unsafe).
 while(1){
  SceUID d=sceIoDopen(path);if(d<0)return d;
  SceIoDirent de;memset(&de,0,sizeof de);int found=0;
  while(sceIoDread(d,&de)>0){if(de.d_name[0]!='.'){found=1;fsJoin(sub[depth],256,path,de.d_name);break;}memset(&de,0,sizeof de);}
  sceIoDclose(d);
  if(!found)break;
  int r=rmTree(sub[depth],depth+1);if(r<0)return r;
 }
 int r=sceIoRmdir(path);jobDone++;logDel("folder",path,r);return r;
}
static int jobThread(SceSize a,void*b){(void)a;(void)b;
 jobResult=rmTree(jobPath,0);jobRun=0;sysReadFree();
 sceKernelExitDeleteThread(0);return 0;
}
int fsDeleteStart(const char*path){
 char why[96];int f,d;unsigned long long by;
 if(jobRun||fsSurvey(path,&f,&d,&by,why,sizeof why))return -1;
 strncpy(jobPath,path,sizeof jobPath-1);jobDone=0;jobTotal=f+d;jobResult=0;jobRun=1;
 SceUID th=sceKernelCreateThread("rm",jobThread,0x28,0x4000,PSP_THREAD_ATTR_USER,0);
 if(th<0){jobRun=0;return th;}
 sceKernelStartThread(th,0,0);return 0;
}
int fsJob(int*done,int*total,int*result){*done=jobDone;*total=jobTotal;*result=jobResult;return jobRun;}
int fsRename(const char*path,const char*nn){
 char why[96];if(fsProtected(path,why,sizeof why))return -1;
 if(!nn[0]||strchr(nn,'/')||strchr(nn,':'))return -2;
 char np[256];strncpy(np,path,sizeof np-1);np[sizeof np-1]=0;
 char*sl=strrchr(np,'/');if(!sl)return -2;
 int room=np+sizeof np-sl-1;if(snprintf(sl+1,room,"%s",nn)>=room)return -2;
 SceIoStat s;if(sceIoGetstat(np,&s)>=0)return -3;  // a file with that name is already there
 return sceIoRename(path,np);
}

// ---- storage: what the card holds, counted in the background ----
Storage storage;
static unsigned long long walk(const char*path,int depth){
 if(depth>12||!path[0])return 0;
 SceUID d=sceIoDopen(path);if(d<0)return 0;
 SceIoDirent de;memset(&de,0,sizeof de);unsigned long long t=0;
 static char sub[14][256];
 while(sceIoDread(d,&de)>0){
  if(de.d_name[0]!='.'){
   if(FIO_S_ISDIR(de.d_stat.st_mode)){fsJoin(sub[depth],256,path,de.d_name);t+=walk(sub[depth],depth+1);}
   else t+=de.d_stat.st_size;
  }
  memset(&de,0,sizeof de);
 }
 sceIoDclose(d);return t;
}
static volatile int walking;
static int storageThread(SceSize a,void*b){(void)a;(void)b;
 Storage s;memset(&s,0,sizeof s);
 struct{unsigned maxClusters,freeClusters,maxSectors,sectorSize,sectorCount;}info;void*p=&info;memset(&info,0,sizeof info);
 sceIoDevctl("ms0:",0x02425818,&p,sizeof p,NULL,0);
 unsigned long long cl=(unsigned long long)info.sectorSize*info.sectorCount;
 s.total=info.maxClusters*cl;s.freeB=info.freeClusters*cl;
 s.games=walk("ms0:/PSP/GAME",0)+walk("ms0:/ISO",0)+walk("ms0:/PSP/SAVEDATA",0);
 s.video=walk("ms0:/VIDEO",0);s.music=walk("ms0:/MUSIC",0);s.photos=walk("ms0:/PICTURE",0);
 unsigned long long used=s.total>s.freeB?s.total-s.freeB:0,known=s.games+s.video+s.music+s.photos;
 s.other=used>known?used-known:0;
 s.ready=1;storage=s;walking=0;
 sceKernelExitDeleteThread(0);return 0;
}
void fsStorageStart(void){
 if(walking)return;walking=1;
 SceUID th=sceKernelCreateThread("du",storageThread,0x32,0x4000,PSP_THREAD_ATTR_USER,0);
 if(th<0){walking=0;return;}
 sceKernelStartThread(th,0,0);
}
