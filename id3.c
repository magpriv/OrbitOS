#include <pspiofilemgr.h>
#include <string.h>
#include "id3.h"

static unsigned syncsafe(const unsigned char*b){return (b[0]&0x7F)<<21|(b[1]&0x7F)<<14|(b[2]&0x7F)<<7|(b[3]&0x7F);}
static unsigned be32(const unsigned char*b){return (unsigned)b[0]<<24|b[1]<<16|b[2]<<8|b[3];}

// Copy an ID3 text value (first byte = encoding) into UTF-8.
static void putUtf8(char*o,int*k,int n,unsigned cp){
 if(cp<0x80){if(*k<n-1)o[(*k)++]=cp;}
 else if(cp<0x800){if(*k<n-2){o[(*k)++]=0xC0|cp>>6;o[(*k)++]=0x80|(cp&0x3F);}}
 else if(*k<n-3){o[(*k)++]=0xE0|cp>>12;o[(*k)++]=0x80|(cp>>6&0x3F);o[(*k)++]=0x80|(cp&0x3F);}
}
static void text(const unsigned char*b,int len,char*o,int n){
 int k=0;if(len<1){o[0]=0;return;}
 int enc=b[0];b++;len--;
 if(enc==1||enc==2){
  int le=enc==1?1:0,i=0;
  if(len>=2&&b[0]==0xFF&&b[1]==0xFE){le=1;i=2;}else if(len>=2&&b[0]==0xFE&&b[1]==0xFF){le=0;i=2;}
  for(;i+1<len;i+=2){unsigned c=le?b[i]|b[i+1]<<8:b[i]<<8|b[i+1];if(!c)break;putUtf8(o,&k,n,c>=0xD800&&c<0xE000?'?':c);}
 }else if(enc==3){for(int i=0;i<len&&b[i];i++)if(k<n-1)o[k++]=b[i];}
 else for(int i=0;i<len&&b[i];i++)putUtf8(o,&k,n,b[i]);
 o[k]=0;
 while(k>0&&o[k-1]==' ')o[--k]=0;
}

int id3Read(const char*path,Id3*o){
 memset(o,0,sizeof*o);
 SceUID fd=sceIoOpen(path,PSP_O_RDONLY,0);if(fd<0)return -1;
 unsigned char h[10];
 if(sceIoRead(fd,h,10)==10&&!memcmp(h,"ID3",3)&&h[3]>=2&&h[3]<=4){
  int ver=h[3];unsigned size=syncsafe(h+6),pos=10,end=10+size;
  o->tagEnd=end+(h[5]&0x10?10:0);
  if(h[5]&0x40&&ver>=3){  // extended header: skip it
   unsigned char e[4];sceIoRead(fd,e,4);pos+=ver==4?syncsafe(e):be32(e)+4;
  }
  int hl=ver==2?6:10;
  while(pos+hl<=end){
   unsigned char fh[10];sceIoLseek32(fd,pos,PSP_SEEK_SET);
   if(sceIoRead(fd,fh,hl)!=hl||!fh[0])break;
   unsigned fl=ver==2?(fh[3]<<16|fh[4]<<8|fh[5]):ver==4?syncsafe(fh+4):be32(fh+4);
   unsigned body=pos+hl;
   if(fl>end-body)break;
   char id[5]={0};memcpy(id,fh,ver==2?3:4);
   char*dst=NULL;int dn=0;
   if(!strcmp(id,"TIT2")||!strcmp(id,"TT2")){dst=o->title;dn=sizeof o->title;}
   else if(!strcmp(id,"TPE1")||!strcmp(id,"TP1")){dst=o->artist;dn=sizeof o->artist;}
   else if(!strcmp(id,"TALB")||!strcmp(id,"TAL")){dst=o->album;dn=sizeof o->album;}
   if(dst&&fl<1024&&!dst[0]){unsigned char b[1024];if(sceIoRead(fd,b,fl)==(int)fl)text(b,fl,dst,dn);}
   else if((!strcmp(id,"APIC")||!strcmp(id,"PIC"))&&!o->picLen&&fl>16){
    // encoding, mime (or 3-char format), picture type, description, then the picture
    unsigned char b[300];int n=fl<sizeof b?fl:sizeof b;
    if(sceIoRead(fd,b,n)==n){
     int enc=b[0],i=1;
     if(ver==2)i=4;else{while(i<n&&b[i])i++;i++;}
     i++;  // picture type
     if(enc==1||enc==2){while(i+1<n&&(b[i]||b[i+1]))i+=2;i+=2;}else{while(i<n&&b[i])i++;i++;}
     if(i<n){o->picOff=body+i;o->picLen=fl-i;}
    }
   }
   pos=body+fl;
  }
 }
 if(!o->title[0]){  // ID3v1 at the end
  int sz=sceIoLseek32(fd,0,PSP_SEEK_END);unsigned char t[128];
  if(sz>128&&sceIoLseek32(fd,sz-128,PSP_SEEK_SET)>=0&&sceIoRead(fd,t,128)==128&&!memcmp(t,"TAG",3)){
   unsigned char b[32];b[0]=0;
   memcpy(b+1,t+3,30);text(b,31,o->title,sizeof o->title);
   memcpy(b+1,t+33,30);text(b,31,o->artist,sizeof o->artist);
   memcpy(b+1,t+63,30);text(b,31,o->album,sizeof o->album);
  }
 }
 sceIoClose(fd);
 return 0;
}
