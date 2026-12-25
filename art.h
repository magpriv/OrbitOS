// Game art streaming. A low-priority thread reads ICON0/PIC1 PNGs and decodes them into textures while the
// main thread keeps drawing at 60 fps. The main thread asks for art every frame it wants it (artGet); the
// loader does the newest, most important request first. Every ICON0 is kept (about 46 KB each); at most
// PIC1_KEEP backgrounds (about 520 KB each) stay in memory, the least recently used is dropped.
#ifndef ART_H
#define ART_H
#include "gfx.h"
#include "scan.h"

#define PIC1_KEEP 6
void artStart(const char*artDir);  // after scanAll(); artDir is the launcher's own ART folder (sidecar art)
// The texture if it is loaded, else NULL (and the load is queued). prio: bigger first.
const Tex*artGet(int entry,int kind,int prio);
// 1 if the art is known to be missing or unreadable (so the caller can use its fallback straight away).
int artMissing(int entry,int kind);
void artFrame(void);               // once per frame: drop old backgrounds beyond PIC1_KEEP
void artPause(int on);  // on: finish the current decode, then read nothing (USB mode)
void artReset(void);     // while paused: forget all art (before a rescan)
#endif
