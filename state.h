// Last played and play time, kept in SETTINGS.TXT beside the launcher's EBOOT (plain text, safe to delete).
// A launch writes "pending=<game>|<start time>". The next time the launcher opens, the time since then is
// added to that game (capped at MAX_SESSION). Until the launcher is the home screen (milestone 5), games
// quit to Sony's menu, so a session also counts the minutes before the launcher is opened again.
#ifndef STATE_H
#define STATE_H
#define MAX_SESSION (8*3600)
void stateLoad(const char*path);
int statePending(void);     // 1: a game was started from here and this is the return from it (before stateSettle)
void stateSettle(void);                 // at start: close the pending session, if any
void stateLaunch(const char*game);      // just before a launch: last played + pending start, saved
void stateUndoLaunch(void);             // the launch failed: put things back as they were
const char*stateLast(void);             // path of the last played game, "" if none
unsigned statePlayed(const char*game,unsigned*lastStart);  // total seconds played (0 if never)
// For the statistics: the i-th game ever started from here (NULL: no more), and the seconds played today, yesterday...
const char*stateGame(int i,unsigned*total);
void stateWeek(unsigned out[7]);
// The picture behind the Home screen: its path, "" if none.
const char*stateWall(void);
void stateSetWall(const char*path);
// Launcher settings (M3), kept in the same file as key=value lines; stateSet saves at once.
int stateGet(const char*key,int def);
void stateSet(const char*key,int v);
#endif
