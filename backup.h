// Copies of the saved games: ms0:/PSP/SAVEDATA/<save> to ms0:/ORBIT_BACKUP/<date time>/<save>, and back.
// ARK's own folder lives in SAVEDATA too: it is never copied, replaced or deleted (fsProtected says which).
#ifndef BACKUP_H
#define BACKUP_H
void backupOpen(int backTo);
void backupFrame(int nav,unsigned pressed);
int backupBusy(void);      // a copy is being made: no leaving the screen, no USB, no sleep
void backupRecover(void);  // at start: a restore cut short by a flat battery is put right
#endif