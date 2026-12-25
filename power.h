// Power saving in OrbitOS (the rules are in plugin/psave.h, which the in-game plugin shares).
#ifndef POWER_H
#define POWER_H
#include "plugin/psave.h"
extern PSave ps;extern int psOn;
extern int ocOn;              // ARK's "overclock": games run at 333 MHz whatever they ask for
int ocToggle(void);            // <0: ARK's file could not be changed
void powerLoad(void);          // from the settings, and what the plugin noted down in a game
void powerTick(void);          // about twice a second, after sysReadPower
void powerApply(void);         // after a setting changed
void powerToggle(void);
void powerRelease(int bright); // before a game or an exit: normal CPU speed again; bright: the brightness as well
#endif