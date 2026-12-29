// ARK's own settings file (ARK_01234/SETTINGS.TXT), and the two lines in it we ever change:
//   always, launcher, on|off     "Autoboot Launcher": on = ARK starts VBOOT.PBP in place of Sony's menu,
// at power-on and every time a game quits. See INSTALL-AS-LAUNCHER.md.
// The rules for writing it: only that line's value changes, every other byte is kept; the new file is written
// whole beside it and checked, then swapped in by renames; the old one is kept as SETTINGS.BAK; and if a
// swap was ever cut short, arkCfgRecover() (called at start) puts the file back.
#ifndef ARKCFG_H
#define ARKCFG_H
const char*arkCfgDir(void);          // ARK's folder, no slash at the end
void arkCfgInit(const char*arkDir);   // "" or NULL: ms0:/PSP/SAVEDATA/ARK_01234
void arkCfgRecover(void);             // SETTINGS.TXT missing but SETTINGS.BAK or .NEW there: rename it back
int arkGet(const char*name);          // any "always, <name>, on|off" line: "launcher", or "overclock" (games at 333 MHz)
int arkSet(const char*name,int on);
struct ARKConfig;
int arkConfig(struct ARKConfig*c);    // which ARK: 4, 5 or 0 (none), and what it says of itself
int arkOcGet(void);                   // games at 333 MHz, under either of its names: 1, 0, <0 unreadable
int arkOcSet(int on);
int arkLauncherGet(void);             // 1 on, 0 off (or no such line), <0: the file can't be read
int arkLauncherSet(int on);           // 0 done (or already so), <0 failed and the file is as it was
#endif
