#!/bin/zsh
# Test media for the emulator's fake memory stick (M3): songs with and without tags/covers, photos (small, big,
# huge, broken), videos with and without thumbnails, a text file. All invented; the pictures are the v4 stock
# photos. Usage: tools/make_test_media.sh <out dir>   (run from src/; needs ffmpeg)
set -e
OUT=${1:-build/media}; A=../v4/_source/assets
rm -rf $OUT; mkdir -p $OUT/MUSIC/"Low Tide Radio" $OUT/MUSIC/Singles $OUT/PICTURE/Camera $OUT/VIDEO/Films
FF="ffmpeg -hide_banner -loglevel error -y"
tone(){ # out seconds f1 f2 cover title artist album [extra args]
  local o=$1 s=$2 f1=$3 f2=$4 c=$5; shift 5
  local src="sine=f=$f1:d=$s,volume=0.25[a];sine=f=$f2:d=$s,volume=0.18,tremolo=f=3:d=0.6[b];[a][b]amix=inputs=2,aformat=channel_layouts=stereo"
  if [[ -n $c ]]; then
    ${=FF} -f lavfi -i "$src" -i $c -map 0:a -map 1:v -c:a libmp3lame -b:a 128k -c:v mjpeg -id3v2_version 3 -disposition:v attached_pic \
      -metadata title="$1" -metadata artist="$2" -metadata album="$3" "$o"
  else
    ${=FF} -f lavfi -i "$src" -c:a libmp3lame -b:a 128k -id3v2_version 3 -metadata title="$1" -metadata artist="$2" -metadata album="$3" "$o"
  fi
}
tone "$OUT/MUSIC/Low Tide Radio/01 Paper Lanterns.mp3" 245 220 330 $A/art8.jpg "Paper Lanterns" "Halden Row" "Low Tide Radio"
tone "$OUT/MUSIC/Low Tide Radio/02 Glasshouse.mp3" 40 262 392 $A/art6.jpg "Glasshouse" "Halden Row" "Low Tide Radio"
tone "$OUT/MUSIC/Low Tide Radio/03 Pine Road.mp3" 30 196 294 $A/art5.jpg "Pine Road" "Halden Row" "Low Tide Radio"
tone "$OUT/MUSIC/Singles/Snowline.mp3" 30 175 262 $A/art2.jpg "Snowline" "Mara Vey" ""
# no tags at all, mono, 22 kHz (MPEG-2), variable bit rate: the file name is the title
${=FF} -f lavfi -i "sine=f=300:d=25,volume=0.2" -ac 1 -ar 22050 -c:a libmp3lame -q:a 5 -write_xing 1 "$OUT/MUSIC/Singles/voice_memo_0412.mp3"
# photos: the stock pictures, a 4000x3000 upscale (scaled decode), a 2400x1600 PNG (too big for PNG), a broken one
cp $A/art2.jpg "$OUT/PICTURE/Camera/Snowdon.jpg"; cp $A/art5.jpg "$OUT/PICTURE/Camera/Forest road.jpg"
cp $A/art6.jpg "$OUT/PICTURE/Venice.jpg"; cp $A/art8.jpg "$OUT/PICTURE/Lake at dawn.jpg"; cp $A/village.png "$OUT/PICTURE/Briarwatch.png"
${=FF} -i $A/art8.jpg -vf scale=4000:3000 -q:v 3 "$OUT/PICTURE/Camera/Big lake 12MP.jpg"
${=FF} -i $A/art6.jpg -vf scale=2400:1600 "$OUT/PICTURE/Huge palms.png"
head -c 3000 $A/art2.jpg > "$OUT/PICTURE/broken.jpg"
# videos: small H.264 MP4s; two with a .THM picture beside them (what the PSP itself writes)
vid(){ ${=FF} -f lavfi -i "testsrc2=s=320x240:d=${2}:r=15" -f lavfi -i "sine=f=440:d=${2}" -c:v libx264 -preset ultrafast -pix_fmt yuv420p -c:a aac -shortest "$1"; }
vid "$OUT/VIDEO/Films/Snowdon hike.mp4" 20; ${=FF} -i $A/art2.jpg -vf scale=160:120 -f image2 -c:v mjpeg "$OUT/VIDEO/Films/Snowdon hike.THM"
vid "$OUT/VIDEO/Venice Beach.mp4" 12; ${=FF} -i $A/art6.jpg -vf scale=160:120 -f image2 -c:v mjpeg "$OUT/VIDEO/Venice Beach.THM"
vid "$OUT/VIDEO/Forest road.mp4" 8
touch -t 202612101200 "$OUT/VIDEO/Forest road.mp4"; touch -t 202612121200 "$OUT/VIDEO/Venice Beach.mp4"; touch -t 202612161200 "$OUT/VIDEO/Films/Snowdon hike.mp4"
printf 'Notes for the PSP\r\n\r\nThis is a plain text file on the memory stick, opened in Capsule'"'"'s text viewer. Long lines wrap to the width of the screen so nothing runs off the edge, and the L and R buttons turn a page at a time.\r\n\r\n- Briarwatch save: night 6\r\n- Films to copy: two\r\n' > "$OUT/NOTES.TXT"
for i in $(seq 1 40); do echo "Line $i of a longer file, to test scrolling." >> "$OUT/NOTES.TXT"; done
echo "test media at $OUT"
