// Memory Stick file work for Files, Music, Photos and Videos: listing, file kinds, the protected-folder rule,
// recursive delete (on a worker thread), rename, and the storage breakdown (a background walk of the card).
#ifndef FS_H
#define FS_H
#include <psprtc.h>
enum{K_FOLDER,K_GAME,K_DISC,K_DATA,K_MUSIC,K_PHOTO,K_VIDEO,K_TEXT,K_FILE};
extern const char*const kindName[];
typedef struct{
 char name[256];   // as long as the card allows: a shortened name could be another file's
 unsigned long long size;
 ScePspDateTime mtime;
 short kind,items;   // items: folders only, -1 until counted
}FItem;
int fsKind(const char*name,int isDir);
const char*fsExt(const char*name);                // ".mp3" etc, "" if none
int fsList(const char*dir,FItem*out,int max);     // folders first, then files, by name; <0 on error
int fsCountItems(const char*dir);
void fsJoin(char*o,int n,const char*dir,const char*name);  // "" if it doesn't fit: never a shortened path

// Protected: PSP/SYSTEM, anything in an ARK folder (ARK_01234, ARK_Loader...), SEPLUGINS, and this launcher's
// own folder. A folder that holds any of them is protected too. why gets a sentence for the screen.
void fsSetSelf(const char*dir);
int fsProtected(const char*path,char*why,int n);
// Walk a file or folder: counts and bytes, and whether anything inside is protected. Returns 1 if protected.
int fsSurvey(const char*path,int*files,int*folders,unsigned long long*bytes,char*why,int n);

// Delete on a worker thread (the screen keeps drawing). fsJob(): 1 while running; done/total for progress.
int fsDeleteStart(const char*path);
int fsJob(int*done,int*total,int*result);
int fsRename(const char*path,const char*newName);  // <0 on error

typedef struct{volatile int ready;unsigned long long games,video,music,photos,other,total,freeB;}Storage;
extern Storage storage;
void fsStorageStart(void);  // (re)count in the background; storage.ready becomes 1
#endif
