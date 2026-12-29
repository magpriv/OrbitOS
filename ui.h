// Shared v4 "Shelf" pieces: background (option 1: the focused game's art, dimmed flat, crossfading),
// status bar, page title, bottom strip with button hints, the amber Play pill, focus ring, toast, motion.
#ifndef UI_H
#define UI_H
#include "gfx.h"
#include "scan.h"
#include "lang.h"

#ifndef WORDMARK
#define WORDMARK "OrbitOS"   // placeholder name; set once in the Makefile (NAME)

// ---- M3 ----
extern int clock12,dimLevel,miniPlayerShown;
void groundFlat(void);                 // Files, Settings, Videos, Photos: the flat v4 ground (cleared by gfxBegin)
void groundTint(unsigned c);           // Music: one flat colour from the cover
void musicCover(int track,int x,int y,int s,float r,int prio);
void uiSwitch(int xRight,int yCentre,int on);
int uiSegmented(int xRight,int yCentre,const char*const*opt,int n,int sel,int rowFocused);
// Modal dialog: two buttons (b1 may be NULL), starts on focus; danger tints button 0. cb gets the button.
// ○ counts as button 1 (the safe one).
void dlgOpen(const char*title,const char*body,const char*b0,const char*b1,int focus,int danger,void(*cb)(int));
int dlgActive(void);
void dlgFrame(int nav,unsigned pressed);
void sheetOpen(const char*title,const char*const*opt,const unsigned*col,int n,void(*cb)(int));
void sheetFocus(int i);   // right after sheetOpen: start on this one
int sheetActive(void);
void sheetFrame(int nav,unsigned pressed);
void btnGlyph(char k,int x,int y,int size,unsigned disc,unsigned col);  // 13 or 15 px
unsigned psCol(char k);
void fmtClock(char*o,int n,float secs);
#endif
#define FOCUS_MS 120         // focus and scroll moves, ease-out
#define FADE_MS 200          // background crossfade

extern unsigned nowUs;       // this frame's time (microseconds)

// Motion: ease-out cubic from wherever it is now towards a new target.
typedef struct{float from,to;unsigned t0;int ms;}Anim;
float animVal(const Anim*a);
void animTo(Anim*a,float to,int ms);
void animSet(Anim*a,float v);
typedef struct{Anim x,y,w,h;float r;}BoxAnim;
void boxTo(BoxAnim*b,int x,int y,int w,int h,float r,int snap);

// Background: entry index of the game whose art fills the screen (-1: plain ground).
void bgWant(int entry);
// M4: the focused Home tile drives the background too. A picture on the card (kind: IMG_FILE or IMG_ID3;
// the flat colour shows if it can't be read), or one flat colour (the drawn tiles' ground).
void bgWantImg(const char*path,int kind,unsigned fallback);
void bgWantFlat(unsigned col);
void loadingDraw(int entry,unsigned ms);  // the game loading screen, ms since the press
void bgDraw(void);

void statusBar(void);
void pageTitle(const char*s);
typedef struct{char btn;const char*label;}Hint;  // btn: 'x','o','t','s'; keys: 'L' L R, 'S' START, 'E' SELECT, '<' left/right
void bottomStrip(const Hint*h,int n);
int playPill(int xRight,int yCentre,const char*label);  // right-aligned; returns its width
// The white bar that slides behind a list's texts: clips to the bar (inside y0..y1) and draws it. The caller draws the
// rows twice, first light, then dark if this returns 1, so the texts stay where they are and only the bar moves.
int focusBar(int x,int y,int w,int h,float r,int y0,int y1);
void focusRing(const BoxAnim*b,int dx,int dy);
void toast(const char*msg,int ms);
void toastDraw(void);

// Game helpers shared by Home and Games.
const char*typeShort(const Entry*e);           // "Homebrew", "PSN", "PS1", "PSP"
void gameMeta(const Entry*e,char*o,int n,int withType);  // "Today · 3 h 12 min" or "Homebrew · 5 MB"
void gameMetaFit(const Entry*e,char*o,int n,int maxw);   // the same, shortened to "3 h 12 min" if too wide
// Card art: PIC1 scaled to cover the card (our own pixel art at true pixel size, centre crop), else ICON0
// scaled to cover, else a flat card + icon.
void gameArt(int entry,int x,int y,int w,int h,float r,int bottomSquare,int prio);
void gameIcon(int entry,int x,int y,int s,float r,int prio);  // small square icon (ICON0 centre)
void gameCover(int entry,int x,int y,int w,int h,float r,int prio); // ICON0 scaled to cover

// ---- M3 ----
extern int clock12,dimLevel,miniPlayerShown;
void groundFlat(void);                 // Files, Settings, Videos, Photos: the flat v4 ground (cleared by gfxBegin)
void groundTint(unsigned c);           // Music: one flat colour from the cover
void musicCover(int track,int x,int y,int s,float r,int prio);
void uiSwitch(int xRight,int yCentre,int on);
int uiSegmented(int xRight,int yCentre,const char*const*opt,int n,int sel,int rowFocused);
// Modal dialog: two buttons (b1 may be NULL), starts on focus; danger tints button 0. cb gets the button.
// ○ counts as button 1 (the safe one).
void dlgOpen(const char*title,const char*body,const char*b0,const char*b1,int focus,int danger,void(*cb)(int));
int dlgActive(void);
void dlgFrame(int nav,unsigned pressed);
void sheetOpen(const char*title,const char*const*opt,const unsigned*col,int n,void(*cb)(int));
void sheetFocus(int i);   // right after sheetOpen: start on this one
int sheetActive(void);
void sheetFrame(int nav,unsigned pressed);
void btnGlyph(char k,int x,int y,int size,unsigned disc,unsigned col);  // 13 or 15 px
unsigned psCol(char k);
void fmtClock(char*o,int n,float secs);
#endif
