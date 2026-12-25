// Updates installed by OrbitOS itself. The computer never touches a program in use: it only drops a package in
// ms0:/ORBIT_UPDATE, and once the USB cable's session is over OrbitOS checks it and swaps the files in.
#ifndef UPDATE_H
#define UPDATE_H
void updateRecover(void);              // at start: finish or undo a swap cut short by a power loss
void updateEnter(void);
void updateFrame(int nav,unsigned pressed);
int updateLocked(void);                // 1 while nothing else may run (USB session, checking, installing)
#endif
