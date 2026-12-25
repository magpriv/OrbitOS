// Pictures that aren't game art: photos (JPEG/PNG), MP3 covers (from the ID3 tag) and video thumbnails.
// Same pattern as art.c: ask every frame you want one (imgGet); a low-priority thread decodes the newest,
// most important request first, scaled down to fit maxDim (at most 512, the GU's texture limit). JPEGs are
// decoded at 1/2, 1/4 or 1/8 size straight away (libjpeg), so a big photo never needs its full size in memory.
// Least recently used pictures are dropped beyond IMG_BUDGET bytes.
#ifndef IMG_H
#define IMG_H
#include "gfx.h"
enum{IMG_FILE,IMG_ID3};
#define IMG_BUDGET (7*1024*1024)
const Tex*imgGet(const char*path,int kind,int maxDim,int prio);
int imgMissing(const char*path,int kind,int maxDim);  // 1 if it can't be shown (missing, too big, broken)
void imgStart(void);
void imgSetCacheDir(const char*dir);  // M4: where small pictures made from big sources are kept (<launcher>/CACHE)
void imgFrame(void);
void imgPause(int on);  // on: finish the current decode, then read nothing more from the card (USB mode)
void imgFlush(void);    // forget everything (after USB mode: files may have changed)
#endif
