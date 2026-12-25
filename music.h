// Music: the library (every MP3 under ms0:/MUSIC, tags read in the background) and the player, which decodes
// with the PSP's own MP3 hardware (sceMp3) on its own thread, so it keeps playing while you use other screens.
// Also the button sounds, on a second audio channel.
#ifndef MUSIC_H
#define MUSIC_H
typedef struct{char path[192],title[80],artist[56],album[56],folder[48];volatile unsigned char tagged;}Track;
#define MAX_TRACKS 400
extern Track tracks[MAX_TRACKS];
extern volatile int nTracks,libState;     // libState: 0 scanning, 1 ready
extern char musicErr[96];                  // why the player can't start, "" if fine
void musicInit(void);
void musicRescan(void);                    // after USB mode (stops playback)
int musicAddFile(const char*path);         // a song from elsewhere on the card (opened in Files): its index

int musicCur(void);                        // track being played or paused, -1 if none
int musicPlaying(void);
float musicPos(void);                      // seconds into the song
float musicDur(void);                      // its length in seconds (estimated from the MP3 headers), 0 if unknown
void musicPlay(int track);                 // from the start
void musicToggle(void);                    // play/pause (starts the first song if nothing was chosen)
void musicNext(void);
void musicPrev(void);                      // to the start of the song, or the one before if near the start
extern int musicShuffle,musicRepeat;       // repeat: 0 off, 1 all, 2 one
void musicSetShuffle(int on);
void musicSetRepeat(int r);
int musicUpNext(void);                     // the next track, -1 if none
int musicQueuePos(int*total);
int musicOrder(int q);                     // the track at place q in the queue, -1 if none              // 1-based place of the current song in the queue
void musicSuspend(void);                   // USB mode: pause and let go of the card
const char*trackTitle(int i);              // tag title, else the file name without .mp3
const char*trackArtist(int i);             // tag artist, else "Unknown artist"

enum{SFX_MOVE,SFX_OK,SFX_BACK};
extern int sfxOn;
void sfx(int kind);
#endif
