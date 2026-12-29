// Drawing: GU set-up, flat and rounded shapes (edge pixels anti-aliased by coverage), Manrope text and icons
// from the baked atlas, and RGBA textures (game art) with rounded corners. No gradients, glows or blur anywhere.
#ifndef GFX_H
#define GFX_H

#define SCR_W 480
#define SCR_H 272
// ABGR, as the GU wants it.
#define RGBA(r,g,b,a) ((unsigned)(r)|((unsigned)(g)<<8)|((unsigned)(b)<<16)|((unsigned)(a)<<24))
#define RGB(r,g,b) RGBA(r,g,b,255)
// v4 "Shelf" palette (v4/_source/shelf.py).
#define C_GROUND RGB(13,14,17)      // #0D0E11
#define C_SURF RGB(26,28,33)        // #1A1C21
#define C_SURF2 RGB(42,45,52)       // #2A2D34
#define C_INK RGB(245,245,247)      // #F5F5F7
#define C_SEC RGB(166,170,179)      // #A6AAB3
#define C_TER RGB(127,132,142)      // #7F848E
#define C_AMBER accent              // the one accent: amber #FFB454 unless another colour was chosen (Settings)
#define C_ONAMB accentInk           // text and icons on it
extern unsigned accent,accentInk;
#define C_DARK RGB(13,14,17)
#define C_DIM RGBA(9,11,15,168)     // background option 1: rgba(9,11,15,.66) over the art
#define C_GLASS RGBA(0,0,0,107)     // cards and bottom strip: rgba(0,0,0,.42)
#define C_PS_X RGB(138,184,255)     // PlayStation button colours (v3 glyph())
#define C_PS_O RGB(255,138,138)
#define C_PS_T RGB(111,227,180)
#define C_PS_S RGB(242,163,217)

static inline unsigned withAlpha(unsigned c,float a){
 unsigned al=(unsigned)((c>>24)*a+.5f);if(al>255)al=255;return (c&0xFFFFFF)|(al<<24);}

typedef struct{void*px;short w,h,tbw,pw,ph,crisp,swz;}Tex;  // RGBA8888, rows tbw pixels apart, pw/ph powers of two;
// swz: stored in the GU's own 16-byte by 8-row blocks, much faster to draw from main memory`n// crisp: hand-made pixel art (from the launcher's ART folder), shown at true pixel size in cards

void gfxInit(void);
void gfxBegin(unsigned clear);
void gfxEnd(void);
extern unsigned gfxBusyUs;
extern void(*gfxAfterDraw)(void);  // time the last frame took to build and draw (a frame is 16 667 us at 60 fps)
void gfxClip(int x0,int y0,int x1,int y1);  // scissor; gfxClip(0,0,SCR_W,SCR_H) to reset

void rect(int x,int y,int w,int h,unsigned c);
void rrect(int x,int y,int w,int h,float r,unsigned c);
void disc(float cx,float cy,float r,unsigned c);  // a filled circle at a fractional position
// Outline around (outside) the box x,y,w,h, as CSS box-shadow 0 0 0 t: outer radius r+t.
void ring(int x,int y,int w,int h,float r,int t,unsigned c);

// Text. y is the top of a CSS line box of height lineH (glyphs centred in it as a browser does).
// align: 0 left, 1 centre, 2 right. maxw>0 cuts with "...". Returns the width drawn.
int textW(int set,const char*s);
int text(int set,int x,int y,int lineH,const char*s,unsigned col,int align,int maxw);
void icon(int id,int x,int y,unsigned col);
int iconW(int id);
int iconH(int id);

// Draw the source rectangle (in texels) of t into the destination box, corners rounded by r
// (top corners only if bottomSquare). col's alpha fades it. linear: bilinear filter when scaling.
void image(const Tex*t,float su,float sv,float sw,float sh,int dx,int dy,int dw,int dh,float r,int bottomSquare,unsigned col,int linear);
// Fill the box with the image, cropped to the box's shape (CSS object-fit: cover), centred.
void imageCover(const Tex*t,int dx,int dy,int dw,int dh,float r,int bottomSquare,unsigned col);
#endif
