// System status: battery, clock, free space on the card (the M0 calls, proven on the PSP-3000), the WLAN switch.
#ifndef SYS_H
#define SYS_H
#include <psprtc.h>
typedef struct{
 int batt,charging,online,hasBatt;  // batt: percent, or <0 if unknown
 ScePspDateTime t;                  // local time
 unsigned long long freeBytes;int freeErr;
 int wlanOn;                        // the Wi-Fi switch on the side of the PSP
}Status;
extern Status st;
void sysReadPower(void);  // battery, clock, Wi-Fi switch: cheap, call every half second
void sysReadFree(void);   // free space: call at start and after a change
unsigned sysNow(void);    // seconds since 1970 (UTC), for play times
int sysDaysAgo(unsigned when);  // 0 today, 1 yesterday... in local time
void fmtWhen(char*o,int n,unsigned when);          // "Today", "Yesterday", "3 days ago", "12 Dec"
void fmtSize(char*o,int n,unsigned long long b);   // "2.7 GB", "212 MB"
void fmtDuration(char*o,int n,unsigned secs);      // "3 h 12 min", "25 min"
#endif
