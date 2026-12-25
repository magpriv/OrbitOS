// ID3 tags in MP3 files: title, artist, album and where the cover picture sits (read with seeks, so a big
// cover is never loaded just to list a song). ID3v2.2, 2.3, 2.4 and ID3v1. Text is converted to UTF-8.
#ifndef ID3_H
#define ID3_H
typedef struct{
 char title[96],artist[64],album[64];
 unsigned tagEnd;           // first byte after the ID3v2 tag (where the audio starts); 0 if none
 unsigned picOff,picLen;    // embedded cover (JPEG or PNG bytes), 0 length if none
}Id3;
int id3Read(const char*path,Id3*o);  // 0 on success (the file opened); fields left empty when missing
#endif
