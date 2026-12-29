// The screens and what they share.
#ifndef APP_H
#define APP_H
#include "scan.h"

#define APP_VERSION "2.0"
// Launchable games (entries[] indices), ARK tools and this launcher left out. Sorted by title.
extern int games[MAX_ENTRIES],nGames;
extern int asLauncher;         // 1: started as ARK's custom launcher (ARK_01234/VBOOT.PBP), not from PSP/GAME
// Sony's menu (M4.1). While ARK's launcher line is on, quitting only restarts Capsule, so going to Sony's menu
// means: turn the line off, then quit. sonyMenuAsk shows the dialog (title/body NULL: the standard words).
int homeIsCapsule(void);       // 1 while ARK's launcher line is on and we are that launcher
void sonyMenuAsk(const char*title,const char*body,int focus);
void appExit(void);            // leave the main loop and quit
extern char appDir[200];       // this launcher's folder (SETTINGS.TXT, LAUNCH.TXT, ART)
int lastGame(void);            // entry index of the last played game, else the first game, else -1
void launchGame(int entry);    // the M0 launch code; returns only if the launch failed (a toast says why)
int findGame(const char*path); // entry index of a launchable game by its file path, -1 if none
void rescanCard(void);         // after USB mode: games, art, music, pictures and videos read again

// Navigation: bits for the directions this frame (with key repeat), and the buttons just pressed.
enum{NAV_UP=1,NAV_DOWN=2,NAV_LEFT=4,NAV_RIGHT=8};
enum{SCR_HOME,SCR_GAMES,SCR_FILES,SCR_MUSIC,SCR_VIDEOS,SCR_PHOTOS,SCR_VIEWER,SCR_SETTINGS,SCR_ABOUT,SCR_USB,SCR_TEXT,SCR_UPDATE,SCR_POWER,SCR_STATS,SCR_BACKUP};
extern int screen;
void go(int scr);              // switch screen (calls its Enter)
void homeEnter(void);   void homeFrame(int nav,unsigned pressed);
void gamesEnter(void);  void gamesFrame(int nav,unsigned pressed);
void filesEnter(void);  void filesFrame(int nav,unsigned pressed);
void textFrame(int nav,unsigned pressed);
void musicEnter(void);  void musicFrame(int nav,unsigned pressed);
void videosEnter(void); void videosFrame(int nav,unsigned pressed);
void photosEnter(void); void photosFrame(int nav,unsigned pressed);
void photosPick(void);   // choose the Home picture, then back to Settings
void statsEnter(void);  void statsFrame(int nav,unsigned pressed);
void viewerFrame(int nav,unsigned pressed);
void settingsEnter(void);void settingsFrame(int nav,unsigned pressed);
void aboutFrame(int nav,unsigned pressed);
void powerEnter(void);void powerFrame(int nav,unsigned pressed);   // the power saving screen (settings.c)
void usbEnter(int backTo);void usbFrame(int nav,unsigned pressed);
// The volume bar and the HOME (PS button) panel (ps.c).
void volumeFrame(unsigned kernelButtons,int hidden);
void psOpen(void);void psClose(void);int psActive(void);void psFrame(int nav,unsigned pressed);
void usbAfterFrame(int busy);int usbStart(void);void usbStop(void);   // the memory stick on the computer (settings.c); cardLock(1) first
void quickOpen(void);   int quickActive(void); void quickFrame(int nav,unsigned pressed);

// Photos and videos libraries (scanned at start and after USB).
void photosScan(void);
int photoCount(void);
const char*photoPath(int i);
void viewerOpen(const char*dir,const char*name,int backTo);  // view a picture (and its neighbours in dir)
void videosScan(void);
int videoCount(void);
const char*videoThumb(int i);   // path of a thumbnail picture beside the video, "" if none
void videoHandOff(const char*name);  // the "play it in Sony's player" dialog
void textOpen(const char*path);
void filesOpenAt(const char*dir,const char*select);

// Settings that other screens read.
extern int showFps,cpuMhz;
void settingsApply(void);
void accentSet(int i);   // one of the colours in plugin/accent.h
#endif
