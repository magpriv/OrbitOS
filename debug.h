// Debug from the computer, on while USB mode is on. The computer leaves ms0:/ORBIT_DEBUG/TEST.TXT and ejects; once the
// USB session is over the test runs here (button presses, screenshots, measurements), the results are written beside
// it and USB mode comes back by itself, so the computer can read them.
#ifndef DEBUG_H
#define DEBUG_H
extern int dbgActive;           // a test is running: the buttons come from it
int dbgPending(void);           // a test is waiting on the card (only ask while the card is ours)
void dbgStart(void);
#ifndef AUTOTEST_DEF
#define AUTOTEST_DEF 0
#endif
int dbgAuto(void);              // Settings > Automatic tests: may a test left by the computer run by itself?
unsigned dbgPad(void);          // the buttons held by the test (HOME and volume included)
void dbgFrame(unsigned realPressed,int fps);  // once a frame, after the frame is on screen
void dbgBadge(void);
void dbgPower(void);   // a test can pretend a battery level ("batt 39")
int dbgShot(const char*name);     // the picture on screen, as ms0:/ORBIT_DEBUG/<name>.BMP
#endif
