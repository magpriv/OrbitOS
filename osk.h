// Sony's on-screen keyboard (for Rename). oskStart, then oskBusy() each frame; the keyboard draws itself
// over our frame through gfxAfterDraw. oskResult: 1 and the new text if the person changed it.
#ifndef OSK_H
#define OSK_H
int oskStart(const char*title,const char*initial);
int oskBusy(void);
int oskResult(char*out,int n);
#endif
