// cc -I. -o /tmp/t test_arkcfg.c ../../arkcfg.c && /tmp/t <empty dir> <real ARK SETTINGS.TXT>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pspkernel.h"
#include "../../arkcfg.h"
int shimFailRename;
void logLine(const char*s){printf("   log: %s\n",s);}
static char dir[512];static int fails;
static char*slurp(const char*name,long*n){char p[600];snprintf(p,sizeof p,"%s/%s",dir,name);FILE*f=fopen(p,"rb");if(!f){*n=-1;return NULL;}
 fseek(f,0,SEEK_END);*n=ftell(f);rewind(f);char*b=malloc(*n+1);fread(b,1,*n,f);b[*n]=0;fclose(f);return b;}
static void put(const char*name,const char*b,long n){char p[600];snprintf(p,sizeof p,"%s/%s",dir,name);FILE*f=fopen(p,"wb");fwrite(b,1,n,f);fclose(f);}
static void del(const char*name){char p[600];snprintf(p,sizeof p,"%s/%s",dir,name);remove(p);}
static void ok(int c,const char*what){printf("%s %s\n",c?"ok  ":"FAIL",what);if(!c)fails++;}
// expect: the file equals `before` with exactly the bytes old -> new swapped once
static int swapped(const char*before,long bn,const char*old,const char*new){
 long n;char*now=slurp("SETTINGS.TXT",&n);if(!now)return 0;
 const char*at=strstr(before,old);if(!at)return 0;
 long ol=strlen(old),nl=strlen(new);char*want=malloc(bn+nl+1);
 memcpy(want,before,at-before);memcpy(want+(at-before),new,nl);memcpy(want+(at-before)+nl,at+ol,bn-(at-before)-ol);
 int r=n==bn-ol+nl&&!memcmp(now,want,n);free(want);free(now);return r;
}
int main(int c,char**v){
 strcpy(dir,v[1]);arkCfgInit(dir);
 FILE*f=fopen(v[2],"rb");fseek(f,0,SEEK_END);long rn=ftell(f);rewind(f);char*real=malloc(rn+1);fread(real,1,rn,f);real[rn]=0;fclose(f);
 long n;char*b;
 puts("1. ARK's real file (launcher off)");
 put("SETTINGS.TXT",real,rn);
 ok(arkLauncherGet()==0,"reads as off");
 ok(arkLauncherSet(1)==0&&arkLauncherGet()==1,"set on");
 ok(swapped(real,rn,"always, launcher, off","always, launcher, on"),"only that line's value changed, every other byte kept");
 b=slurp("SETTINGS.BAK",&n);ok(b&&n==rn&&!memcmp(b,real,rn),"SETTINGS.BAK is the file as it was");free(b);
 b=slurp("SETTINGS.NEW",&n);ok(!b,"no temp file left");
 ok(arkLauncherSet(1)==0,"set on again: nothing to do");
 ok(arkLauncherSet(0)==0&&arkLauncherGet()==0,"set off");
 b=slurp("SETTINGS.TXT",&n);ok(b&&n==rn&&!memcmp(b,real,rn),"off again is byte-identical to the original");free(b);
 puts("2. Windows line ends, odd spacing and case, a per-game launcher line that must not be touched");
 const char*w="always, usbcharge, on\r\nULUS10041, launcher, on\r\nAlways ,  Launcher ,OFF\r\n# always, launcher, on\r\nalways, noled, off\r\n";
 put("SETTINGS.TXT",w,strlen(w));
 ok(arkLauncherGet()==0,"reads as off");
 ok(arkLauncherSet(1)==0&&swapped(w,strlen(w),",OFF\r\n",",on\r\n"),"value swapped in place, CRLF and the other lines kept");
 puts("3. No launcher line at all, file without a final newline");
 const char*m="always, usbcharge, on\nalways, noled, off";
 put("SETTINGS.TXT",m,strlen(m));
 ok(arkLauncherGet()==0,"reads as off");
 ok(arkLauncherSet(1)==0,"set on");
 b=slurp("SETTINGS.TXT",&n);ok(b&&!strcmp(b,"always, usbcharge, on\nalways, noled, off\nalways, launcher, on\n"),"line added at the end, the rest kept");free(b);
 puts("4. File missing: never created from nothing");
 del("SETTINGS.TXT");del("SETTINGS.BAK");
 ok(arkLauncherGet()<0&&arkLauncherSet(1)<0,"refused");b=slurp("SETTINGS.TXT",&n);ok(!b,"still no file");
 puts("5. The second rename fails (card error): the old file is put straight back");
 put("SETTINGS.TXT",real,rn);shimFailRename=2;
 ok(arkLauncherSet(1)<0,"reports failure");shimFailRename=0;
 b=slurp("SETTINGS.TXT",&n);ok(b&&n==rn&&!memcmp(b,real,rn),"SETTINGS.TXT is the original, present");free(b);
 b=slurp("SETTINGS.NEW",&n);ok(!b,"no temp file left");
 puts("6. Power lost between the two renames: only SETTINGS.BAK and SETTINGS.NEW exist at the next start");
 del("SETTINGS.TXT");put("SETTINGS.BAK",real,rn);put("SETTINGS.NEW","always, launcher, on\n",21);
 arkCfgRecover();
 b=slurp("SETTINGS.TXT",&n);ok(b&&n==rn&&!memcmp(b,real,rn),"start-up check brings the old file back");free(b);
 printf(fails?"\n%d FAILED\n":"\nall passed\n",fails);return fails!=0;
}
