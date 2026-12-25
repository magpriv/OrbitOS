// ui.c is shared with OrbitOS; the installer has no games, music or pictures to show.
#include "app.h"
#include "ui.h"
#include "art.h"
#include "img.h"
#include "music.h"
#include "power.h"
#include "state.h"
#include <stddef.h>
Entry entries[MAX_ENTRIES];int screen,psOn;Track tracks[MAX_TRACKS];
const Tex*artGet(int e,int k,int p){(void)e;(void)k;(void)p;return NULL;}
int artMissing(int e,int k){(void)e;(void)k;return 1;}
const Tex*imgGet(const char*p,int k,int m,int q){(void)p;(void)k;(void)m;(void)q;return NULL;}
int imgMissing(const char*p,int k,int m){(void)p;(void)k;(void)m;return 1;}
int musicCur(void){return -1;}int musicPlaying(void){return 0;}float musicPos(void){return 0;}float musicDur(void){return 0;}
const char*trackTitle(int i){(void)i;return "";}const char*trackArtist(int i){(void)i;return "";}
void sfx(int k){(void)k;}
int stateGet(const char*k,int d){(void)k;return d;}void stateSet(const char*k,int v){(void)k;(void)v;}
unsigned statePlayed(const char*g,unsigned*l){(void)g;if(l)*l=0;return 0;}