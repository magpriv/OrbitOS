#!/bin/zsh
# Give every video on the card a thumbnail the launcher (and Sony's menu) can show: a 160x120 JPEG named
# <video>.THM beside it, taken 20% of the way in. Capsule can't pull a frame out of an MP4 itself (no H.264
# decoder in the launcher yet), so this runs on the Mac with the card in USB mode.
# Usage: tools/make_video_thumbs.sh /Volumes/<card>/VIDEO      (needs ffmpeg; skips videos that already have one;
#        FORCE=1 redoes them all). It only adds .THM files; it never changes or removes a video.
set -e
DIR=${1:?folder of videos, e.g. /Volumes/PSP/VIDEO}
find "$DIR" -type f \( -iname '*.mp4' -o -iname '*.m4v' -o -iname '*.avi' \) ! -name '._*' | while read -r v; do
  t="${v%.*}.THM"
  [[ -e "$t" && -z "$FORCE" ]] && { echo "has one: ${v:t}"; continue; }
  d=$(ffprobe -v error -show_entries format=duration -of csv=p=0 "$v" 2>/dev/null); d=${d%.*}; (( at = ${d:-10} / 5 ))
  ffmpeg -hide_banner -loglevel error -y -ss $at -i "$v" -frames:v 1 -vf "scale=160:120:force_original_aspect_ratio=increase,crop=160:120" -q:v 3 -f image2 -c:v mjpeg "$t" </dev/null \
    && echo "made: ${t:t}" || echo "FAILED: ${v:t}"
done
