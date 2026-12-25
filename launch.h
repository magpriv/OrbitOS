#ifndef LAUNCH_H
#define LAUNCH_H
#include "scan.h"
// Our own error codes (ARK and the kernel return 0x80xxxxxx codes, shown as they are).
#define ARKERR_NOT_FOUND 0x4C540001     // "LT" 1: SystemControl not answering (emulator, or no CFW)
#define ARKERR_BLOCKED 0x4C540002       // listed but blocked in this test
#define ARKERR_UNKNOWN_TYPE 0x4C540003  // EBOOT with no recognised CATEGORY
#define ARKERR_RETURNED 0x4C540004      // LoadExec returned 0 but we're still running
#define ARKERR_EMULATOR 0x4C540005      // PPSSPP: only homebrew EBOOTs are tried there
#define ARKERR_NO_PROGRAM 0x4C540006    // EBOOT.PBP has no program data (broken or a fake test file)
#define ARKERR_NO_FILE 0x4C540007       // the file has gone (card changed since the scan)
extern char logPath[256];
void logLine(const char*s);
int arkCheck(char*msg,int n);
int launchSelf(const char*path);     // start this program again (after an update); returns only on failure
// While the computer has the memory stick (USB) nothing here may write to it: log lines and settings wait in memory.
extern int cardLocked;void cardLock(int on);
int launchEntry(const Entry*e,char*msg,int n);
void logTrim(void);   // a log over 128 KB becomes LAUNCH.OLD and a new one begins
#endif
