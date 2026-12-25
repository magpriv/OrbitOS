// Host shim for tools/hosttest: the few PSP file calls arkcfg.c uses, on top of POSIX, so the byte-level editing
// of ARK's SETTINGS.TXT can be tested on the Mac with no emulator. Rename fails if the target exists, as on the PSP's FAT.
#ifndef SHIM_H
#define SHIM_H
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <sys/stat.h>
typedef int SceUID;typedef struct stat SceIoStat;
#define PSP_O_RDONLY O_RDONLY
#define PSP_O_WRONLY O_WRONLY
#define PSP_O_CREAT O_CREAT
#define PSP_O_TRUNC O_TRUNC
#define PSP_SEEK_END SEEK_END
#define PSP_SEEK_SET SEEK_SET
extern int shimFailRename;  // test hook: the Nth rename from now fails (0: none)
static inline SceUID sceIoOpen(const char*p,int f,int m){int r=open(p,f,0644);(void)m;return r<0?-1:r;}
static inline int sceIoLseek32(SceUID f,int o,int w){return (int)lseek(f,o,w);}
static inline int sceIoRead(SceUID f,void*b,int n){return (int)read(f,b,n);}
static inline int sceIoWrite(SceUID f,const void*b,int n){return (int)write(f,b,n);}
static inline int sceIoClose(SceUID f){return close(f);}
static inline int sceIoRemove(const char*p){return unlink(p)?-1:0;}
static inline int sceIoGetstat(const char*p,SceIoStat*s){return stat(p,s)?-1:0;}
static inline int sceIoRename(const char*a,const char*b){struct stat s;if(shimFailRename&&--shimFailRename==0)return -1;if(!stat(b,&s))return -1;return rename(a,b)?-1:0;}
#endif
