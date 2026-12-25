// Power saving: the rules, shared by OrbitOS and the plugin that runs inside games.
#ifndef PSAVE_H
#define PSAVE_H
#define PS_PCT_DEF 40      // comes on by itself under this battery percentage (0: never)
#define PS_BRIGHT_DEF 1
#define PS_MENU_DEF 1
#define PS_BACK 3          // and goes off again this many points above it, so it doesn't flicker on the edge
typedef struct{
 int manual;               // switched on by hand: stays until switched off
 int muted;                // switched off by hand while the battery was low: stays off until charged
 int pct;
 int bright;               // 0 as is, 1 low, 2 lowest
 int menuCpu;              // 0 as is, 1: 222 MHz, 2: 133 MHz
 int gameCpu;              // 0 as is, 1: 222 MHz
 int old;                  // the brightness to go back to, -1: not changed by us, -2: chosen by hand meanwhile
}PSave;
// was: is it on now. power: on the charger. Returns whether it should be on.
static inline int psaveEval(PSave*p,int was,int batt,int power){
 if(power||(batt>=0&&batt>=p->pct+PS_BACK))p->muted=0;
 if(p->manual)return 1;
 if(!p->pct||p->muted||power||batt<0)return 0;
 return batt<p->pct||(was&&batt<p->pct+PS_BACK);
}
static inline void psaveToggle(PSave*p,int on,int batt){
 if(!on){p->manual=1;p->muted=0;return;}
 p->muted=p->pct&&batt>=0&&(batt<p->pct||(!p->manual&&batt<p->pct+PS_BACK));p->manual=0;
}
// Brightness, in the display's own percent. Set on the display itself, not through Sony's setting: BetterBright takes
// a change of that setting for a press of the display button and moves its own level. Only ever lowered. Call it again
// now and then while power saving is on: after a pause the PSP goes back to its own level, and then it is lowered
// again. Any other brighter level was chosen by hand and is left alone. Returns 1 if p->old changed.
#define PS_LOW 44
#define PS_LOWEST 20
static inline int psaveBright(PSave*p,int on,int(*get)(void),void(*set)(int)){
 int want=on?p->bright==1?PS_LOW:p->bright==2?PS_LOWEST:-1:-1,cur=get(),old=p->old;
 if(cur<0)return 0;
 if(want<0){if(p->old>cur&&cur<=PS_LOW)set(p->old);p->old=-1;}
 else if(p->old==-1){if(cur>want){p->old=cur;set(want);}}
 else if(p->old>=0&&cur!=want){
  if(cur==p->old||cur==PS_LOW||cur==PS_LOWEST){if(p->old>want)set(want);}
  else if(cur>want)p->old=-2;
 }
 return p->old!=old;
}
#endif
