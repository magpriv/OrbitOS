// The few things only the kernel can tell us: the HOME and volume buttons, the volume, USB charging.
// Reached with sctrlHENFindFunction + kuKernelCall, the same way ARK-4's own arkMenu does it, so there is no
// module of ours in the kernel. Where a function isn't found (the emulator) the calls do nothing.
#ifndef KERN_H
#define KERN_H
#define VOL_MAX 30
#define KBTN_HOME 0x10000
#define KBTN_VOLUP 0x100000
#define KBTN_VOLDOWN 0x200000
void kernInit(void);
int kernPadOk(void);            // 1: HOME can be read, so our own HOME panel can replace Sony's question
unsigned kernButtons(void);     // HOME and volume buttons held now (only those bits)
int kernVolume(void);           // 0..30, <0 unknown
int kernMuted(void);
void kernVolumeSet(int v);
int kernBright(void);           // screen brightness in percent, <0 unknown
void kernBrightSet(int v);
void kernClock(int mhz);        // 333, 222, 133: also when ARK keeps the clock fixed
void homePopup(int sony);       // 1: HOME shows Sony's question (as normal), 0: HOME is ours
// Make the PSP forget what it remembers of the card's file tables (the computer may have changed them). Refused to
// normal programs (0x800200D1), so it is asked for from the kernel side.
int cardCacheDrop(void);
// USB charging. Call chargeTick about twice a second.
extern int chargeOn;            // the setting
void chargeTick(int usbMode);
void chargeStop(void);          // before a launch, an exit or USB mode: give the USB port back
int usbActivateCharging(int pid);  // sceUsbActivate, asking for charging too; falls back to the plain call
#endif
