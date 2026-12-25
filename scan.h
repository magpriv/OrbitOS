// Scan ms0:/PSP/GAME and ms0:/ISO; read titles from PARAM.SFO (inside EBOOT.PBP, or inside the ISO/CSO image).
#ifndef SCAN_H
#define SCAN_H

enum{T_HOMEBREW,T_PSN,T_PS1,T_ISO,T_CSO,T_OTHER};
static const char*const typeName[]={"Homebrew","PSN / minis","PS1","ISO","CSO","Unknown"};

typedef struct{
 char path[256];   // full path of the EBOOT.PBP or image file
 char title[128];  // PARAM.SFO TITLE, or the file/folder name if that can't be read
 char id[16];      // DISC_ID where present
 char folder[64];  // folder (PSP/GAME) or file name (ISO)
 int type;
 int blocked;      // listed but not launchable in this test (ARK tools, updaters, this app)
 unsigned size;    // file size in bytes (images and EBOOTs)
 unsigned artOff[2],artLen[2];  // ICON0.PNG and PIC1.PNG inside the EBOOT.PBP (0 length: none)
}Entry;
enum{ART_ICON0,ART_PIC1};

#define MAX_ENTRIES 64
extern Entry entries[MAX_ENTRIES];
extern int entryCount;
extern char scanNote[128];
int scanAll(void);
// Read a game's ICON0 (kind ART_ICON0) or PIC1 into a malloc'd buffer. Order: the launcher's own art folder
// (<artDir>/<folder or DISC_ID>/ICON0.PNG), then the EBOOT.PBP, then PSP_GAME/ in an ISO/CSO. 0 on success.
int artRead(const Entry*e,int kind,const char*artDir,unsigned char**out,int*len,int*fromArtDir);
int sfoGet(const unsigned char*sfo,int len,const char*key,void*out,int outLen);
#endif
