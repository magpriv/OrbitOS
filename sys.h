// System status: battery, clock, free space on the card (the M0 calls, proven on the PSP-3000), the WLAN switch.
#ifndef SYS_H
#define SYS_H
#include <psprtc.h>
typedef struct{
 int batt,charging,online,hasBatt;  // batt: percent, or <0 if unknown
 ScePspDateTime t;                  // local time
 unsigned long long freeBytes;int freeErr;   // freeErr 1: not known yet
 int wlanOn;                        // the Wi-Fi switch on the side of the PSP
}Status;
extern Status st;
void sysReadPower(void);  // battery, clock, Wi-Fi switch: cheap, call every half second
void sysReadFree(void);   // free space: call after a change
void sysFreeStart(void);  // the first count, in a thread: on a big card the PSP reads the card's whole index for it (1.5 s
                          // on 32 GB) and nothing else can use the card meanwhile, so it waits for a quiet moment
void sysFreeGuess(unsigned mb);  // what it was last time, to show until then
void fmtFree(char*o,int n);      // "24.4 GB", "..." while not known, "?" if it can't be read
void sysFreeWait(void);   // until that count is over: before the card goes to the computer or a game starts
unsigned sysFreeMs(void); // how long it took (0: not finished)
unsigned sysNow(void);    // seconds since 1970 (UTC), for play times
int sysDay(unsigned when);      // the day it was here, counted from 1970
int sysDaysAgo(unsigned when);  // 0 today, 1 yesterday... in local time
void fmtWhen(char*o,int n,unsigned when);          // "Today", "Yesterday", "3 days ago", "12 Dec"
void fmtSize(char*o,int n,unsigned long long b);   // "2.7 GB", "212 MB"
void fmtDuration(char*o,int n,unsigned secs);      // "3 h 12 min", "25 min"
#endif
