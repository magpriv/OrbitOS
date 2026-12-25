// Game scanning. Mirrors how ARK-4's arkMenu classifies things (extras/menus/arkMenu/src/eboot.cpp, iso.cpp):
// an EBOOT's PARAM.SFO CATEGORY says what it is: "MG" homebrew, "EG" PSN/minis, "ME" PS1.
#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <zlib.h>
#include "scan.h"
#ifndef WORDMARK
#define WORDMARK "OrbitOS"
#endif

Entry entries[MAX_ENTRIES];
int entryCount;
char scanNote[128];

static unsigned rd32(const unsigned char*p){return p[0]|p[1]<<8|p[2]<<16|(unsigned)p[3]<<24;}
static unsigned rd16(const unsigned char*p){return p[0]|p[1]<<8;}

int sfoGet(const unsigned char*sfo,int len,const char*key,void*out,int outLen){
 if(len<20||rd32(sfo)!=0x46535000)return -1;
 unsigned keys=rd32(sfo+8),data=rd32(sfo+12),n=rd32(sfo+16);
 for(unsigned i=0;i<n&&20+i*16+16<=(unsigned)len;i++){
  const unsigned char*e=sfo+20+i*16;
  unsigned ko=keys+rd16(e),dl=rd32(e+4),doff=data+rd32(e+12);
  if(ko>=(unsigned)len||doff>=(unsigned)len)continue;
  unsigned kl=strlen(key)+1;if(ko+kl>(unsigned)len||memcmp(sfo+ko,key,kl))continue;
  if(dl>(unsigned)outLen)dl=outLen;
  if(doff+dl>(unsigned)len)dl=len-doff;
  memcpy(out,sfo+doff,dl);
  return dl;
 }
 return -1;
}

static void upper(char*d,const char*s,int n){int i=0;for(;s[i]&&i<n-1;i++)d[i]=toupper((unsigned char)s[i]);d[i]=0;}
// Things we list but never launch from this test: ARK's own tools (loader, cIPL installer), updaters, this app.
static int isBlocked(const Entry*e){
 char f[64],t[128];upper(f,e->folder,64);upper(t,e->title,128);
 if(!strncmp(f,"ARK",3)||!strncmp(t,"ARK",3))return 1;
 if(strstr(f,"CIPL")||strstr(t,"CIPL"))return 1;
 if(!strcmp(f,"UPDATE")||strstr(t,"UPDATE")||strstr(t,"RECOVERY"))return 1;
 char me[64];upper(me,WORDMARK,64);
 if(!strcmp(f,"LAUNCHERTEST")||!strcmp(f,me))return 1;  // the M0 test app and this launcher
 return 0;
}

static void addEbootEntry(const char*folder){
 if(entryCount>=MAX_ENTRIES)return;
 Entry*e=&entries[entryCount];memset(e,0,sizeof*e);
 if(snprintf(e->path,sizeof e->path,"ms0:/PSP/GAME/%s/EBOOT.PBP",folder)>=(int)sizeof e->path)return;
 SceUID fd=sceIoOpen(e->path,PSP_O_RDONLY,0);
 if(fd<0)return;  // folder without an EBOOT.PBP (save data, 1.50 halves, etc.)
 strncpy(e->folder,folder,sizeof e->folder-1);
 strncpy(e->title,folder,sizeof e->title-1);
 e->type=T_OTHER;
 e->size=sceIoLseek32(fd,0,PSP_SEEK_END);sceIoLseek32(fd,0,PSP_SEEK_SET);
 unsigned char h[40];
 if(sceIoRead(fd,h,40)==40&&rd32(h)==0x50425000){
  unsigned po=rd32(h+8),io=rd32(h+12),len=io-po;
  // PBP header: offsets of PARAM.SFO, ICON0, ICON1, PIC0, PIC1, SND0, DATA.PSP, DATA.PSAR.
  e->artOff[ART_ICON0]=io;e->artLen[ART_ICON0]=rd32(h+16)>io?rd32(h+16)-io:0;
  e->artOff[ART_PIC1]=rd32(h+24);e->artLen[ART_PIC1]=rd32(h+28)>rd32(h+24)?rd32(h+28)-rd32(h+24):0;
  if(len>0&&len<=16384){
   unsigned char*sfo=malloc(len);
   if(sfo){
    sceIoLseek32(fd,po,PSP_SEEK_SET);
    if(sceIoRead(fd,sfo,len)==(int)len){
     char cat[4]={0};
     sfoGet(sfo,len,"TITLE",e->title,sizeof e->title-1);
     sfoGet(sfo,len,"DISC_ID",e->id,sizeof e->id-1);
     if(sfoGet(sfo,len,"CATEGORY",cat,2)>=2){
      if(!strncmp(cat,"MG",2))e->type=T_HOMEBREW;
      else if(!strncmp(cat,"EG",2))e->type=T_PSN;
      else if(!strncmp(cat,"ME",2))e->type=T_PS1;
     }
    }
    free(sfo);
   }
  }
 }
 sceIoClose(fd);
 e->blocked=isBlocked(e);
 entryCount++;
}

// ---- ISO / CSO sector reader ----
typedef struct{SceUID fd;int cso;unsigned blockSize,align,ver,total;unsigned char*buf,*zbuf;int cached;}Img;
static int imgOpen(Img*m,const char*path){
 memset(m,0,sizeof*m);m->cached=-1;
 m->fd=sceIoOpen(path,PSP_O_RDONLY,0);if(m->fd<0)return -1;
 unsigned char h[24];
 if(sceIoRead(m->fd,h,24)!=24)return -1;
 if(!memcmp(h,"CISO",4)){
  m->cso=1;m->blockSize=rd32(h+16);m->ver=h[20];m->align=h[21];
  m->total=(unsigned)(rd32(h+8)/ (m->blockSize?m->blockSize:2048));
  if(m->align>15)return -1;
  if(m->blockSize!=2048&&m->blockSize!=4096&&m->blockSize!=8192)return -1;
  m->buf=malloc(m->blockSize);m->zbuf=malloc(m->blockSize*2+64);
  if(!m->buf||!m->zbuf)return -1;
 }
 return 0;
}
static void imgClose(Img*m){if(m->fd>=0)sceIoClose(m->fd);free(m->buf);free(m->zbuf);}
// Read one 2048-byte ISO sector.
static int imgSector(Img*m,unsigned lba,unsigned char*out){
 if(!m->cso){
  if(sceIoLseek(m->fd,(SceOff)lba*2048,PSP_SEEK_SET)<0)return -1;
  return sceIoRead(m->fd,out,2048)==2048?0:-1;
 }
 unsigned per=m->blockSize/2048,blk=lba/per,off=(lba%per)*2048;
 if(blk>=m->total)return -1;
 if((int)blk!=m->cached){
  unsigned char ix[8];m->cached=-1;
  sceIoLseek32(m->fd,24+blk*4,PSP_SEEK_SET);
  if(sceIoRead(m->fd,ix,8)!=8)return -1;
  unsigned i0=rd32(ix),i1=rd32(ix+4);
  unsigned pos=(i0&0x7FFFFFFF)<<m->align,end=(i1&0x7FFFFFFF)<<m->align,len=end-pos;
  int plain=(i0&0x80000000)!=0;
  if(m->ver>=2)plain=len>=m->blockSize;
  sceIoLseek32(m->fd,pos,PSP_SEEK_SET);
  if(plain){if(sceIoRead(m->fd,m->buf,m->blockSize)!=(int)m->blockSize)return -1;}
  else{
   if(len>m->blockSize*2+64)return -1;
   if(sceIoRead(m->fd,m->zbuf,len)!=(int)len)return -1;
   z_stream z;memset(&z,0,sizeof z);
   if(inflateInit2(&z,-15)!=Z_OK)return -1;
   z.next_in=m->zbuf;z.avail_in=len;z.next_out=m->buf;z.avail_out=m->blockSize;
   int r=inflate(&z,Z_FINISH);inflateEnd(&z);
   if(r!=Z_STREAM_END&&z.avail_out!=0)return -1;
  }
  m->cached=blk;
 }
 memcpy(out,m->buf+off,2048);return 0;
}
// Find a name in an ISO9660 directory; returns its LBA and size.
static int isoFind(Img*m,unsigned lba,unsigned size,const char*name,unsigned*outLba,unsigned*outSize){
 unsigned char sec[2048];int nl=strlen(name);
 for(unsigned s=0;s*2048<size&&s<64;s++){
  if(imgSector(m,lba+s,sec))return -1;
  for(unsigned o=0;o<2048;){
   unsigned rl=sec[o];if(rl<34||o+rl>2048)break;   // the end of this sector's names, or damaged
   unsigned fl=sec[o+32];if(33+fl>rl)break;const char*fn=(const char*)sec+o+33;
   if((int)fl>=nl&&!strncasecmp(fn,name,nl)&&((int)fl==nl||fn[nl]==';')){
    *outLba=rd32(sec+o+2);*outSize=rd32(sec+o+10);return 0;}
   o+=rl;
  }
 }
 return -1;
}
static void readImageTitle(Entry*e){
 Img m;
 if(imgOpen(&m,e->path)==0){
  unsigned char pvd[2048];unsigned l,s;
  if(!imgSector(&m,16,pvd)&&!memcmp(pvd+1,"CD001",5)&&
     !isoFind(&m,rd32(pvd+156+2),rd32(pvd+156+10),"PSP_GAME",&l,&s)&&
     !isoFind(&m,l,s,"PARAM.SFO",&l,&s)&&s<=8192){
   unsigned char*sfo=malloc((s+2047)&~2047u);
   if(sfo){
    int ok=1;for(unsigned i=0;i*2048<s;i++)if(imgSector(&m,l+i,sfo+i*2048)){ok=0;break;}
    if(ok){sfoGet(sfo,s,"TITLE",e->title,sizeof e->title-1);sfoGet(sfo,s,"DISC_ID",e->id,sizeof e->id-1);}
    free(sfo);
   }
  }
 }
 imgClose(&m);
}

static void scanIsoDir(const char*dir,int depth){
 SceUID d=sceIoDopen(dir);if(d<0)return;
 SceIoDirent de;
 while(entryCount<MAX_ENTRIES){
  memset(&de,0,sizeof de);
  if(sceIoDread(d,&de)<=0)break;
  if(de.d_name[0]=='.')continue;
  char full[256];if(snprintf(full,sizeof full,"%s/%s",dir,de.d_name)>=(int)sizeof full)continue;
  if(FIO_S_ISDIR(de.d_stat.st_mode)){if(depth==0)scanIsoDir(full,1);continue;}
  const char*dot=strrchr(de.d_name,'.');if(!dot)continue;
  int t=!strcasecmp(dot,".iso")?T_ISO:!strcasecmp(dot,".cso")?T_CSO:-1;
  if(t<0)continue;
  Entry*e=&entries[entryCount];memset(e,0,sizeof*e);
  strncpy(e->path,full,sizeof e->path-1);
  strncpy(e->folder,de.d_name,sizeof e->folder-1);
  strncpy(e->title,de.d_name,sizeof e->title-1);
  e->type=t;e->size=(unsigned)de.d_stat.st_size;
  readImageTitle(e);
  entryCount++;
 }
 sceIoDclose(d);
}

static int cmpEntry(const void*a,const void*b){
 const Entry*x=a,*y=b;
 if(x->blocked!=y->blocked)return x->blocked-y->blocked;  // ARK tools sink to the bottom
 return strcasecmp(x->title,y->title);
}

int scanAll(void){
 entryCount=0;scanNote[0]=0;
 int games=0,isos=0;
 SceUID d=sceIoDopen("ms0:/PSP/GAME");
 if(d>=0){
  SceIoDirent de;
  while(entryCount<MAX_ENTRIES){
   memset(&de,0,sizeof de);
   if(sceIoDread(d,&de)<=0)break;
   if(de.d_name[0]=='.'||!FIO_S_ISDIR(de.d_stat.st_mode))continue;
   int before=entryCount;addEbootEntry(de.d_name);games+=entryCount-before;
  }
  sceIoDclose(d);
 }else snprintf(scanNote,sizeof scanNote,"Can't open ms0:/PSP/GAME (0x%08X)",(unsigned)d);
 int before=entryCount;scanIsoDir("ms0:/ISO",0);isos=entryCount-before;
 qsort(entries,entryCount,sizeof(Entry),cmpEntry);
 if(!scanNote[0])snprintf(scanNote,sizeof scanNote,"%d in PSP/GAME, %d in ISO",games,isos);
 return entryCount;
}

// ---- art (ICON0.PNG / PIC1.PNG) ----
static int readFile(const char*path,unsigned off,unsigned n,unsigned char**out,int*len){
 SceUID fd=sceIoOpen(path,PSP_O_RDONLY,0);if(fd<0)return -1;
 if(!n){n=sceIoLseek32(fd,0,PSP_SEEK_END);off=0;}
 if(n==0||n>2*1024*1024){sceIoClose(fd);return -1;}
 unsigned char*b=malloc(n);
 if(!b){sceIoClose(fd);return -1;}
 sceIoLseek32(fd,off,PSP_SEEK_SET);
 int r=sceIoRead(fd,b,n);sceIoClose(fd);
 if(r!=(int)n){free(b);return -1;}
 *out=b;*len=n;return 0;
}
int artRead(const Entry*e,int kind,const char*artDir,unsigned char**out,int*len,int*fromArtDir){
 static const char*const names[2]={"ICON0.PNG","PIC1.PNG"};
 char p[256];
 *fromArtDir=1;
 if(artDir){
  snprintf(p,sizeof p,"%s/%s/%s",artDir,e->folder,names[kind]);
  if(!readFile(p,0,0,out,len))return 0;
  if(e->id[0]){snprintf(p,sizeof p,"%s/%s/%s",artDir,e->id,names[kind]);if(!readFile(p,0,0,out,len))return 0;}
 }
 *fromArtDir=0;
 if(e->type<=T_PS1||e->type==T_OTHER){
  if(e->artLen[kind]&&!readFile(e->path,e->artOff[kind],e->artLen[kind],out,len))return 0;
  return -1;
 }
 // ISO / CSO: PSP_GAME/ICON0.PNG or PIC1.PNG inside the image.
 int rc=-1;Img m;
 if(imgOpen(&m,e->path)==0){
  unsigned char pvd[2048];unsigned l,s;
  if(!imgSector(&m,16,pvd)&&!memcmp(pvd+1,"CD001",5)&&
     !isoFind(&m,rd32(pvd+156+2),rd32(pvd+156+10),"PSP_GAME",&l,&s)&&
     !isoFind(&m,l,s,names[kind],&l,&s)&&s&&s<=1024*1024){
   unsigned char*b=malloc((s+2047)&~2047u);
   if(b){
    int ok=1;for(unsigned i=0;i*2048<s;i++)if(imgSector(&m,l+i,b+i*2048)){ok=0;break;}
    if(ok){*out=b;*len=s;rc=0;}else free(b);
   }
  }
 }
 imgClose(&m);
 return rc;
}
