#!/bin/zsh
# NOTE: PPSSPP opens a VISIBLE window (it cannot run hidden). Warn Sam first; batch the checks; never loop it.
# Build a fake memory stick like Sam's and run the launcher in PPSSPP. Extra args go to PPSSPP (e.g. --debugger=17484).
# NOMEDIA=1: no songs, photos or videos (empty states). FRESH=1 starts with no SETTINGS.TXT (nothing played yet); otherwise Briarwatch is "last played" with 3 h 12 min.
set -e
cd "${0:A:h}"
source env.sh
make -j4 package >/dev/null
S=build/test-settings.txt
if [[ -z "$FRESH" ]]; then
  T=$(( $(date +%s) - 5400 ))
  printf 'last=ms0:/PSP/GAME/Briarwatch/EBOOT.PBP\r\ngame=ms0:/PSP/GAME/Briarwatch/EBOOT.PBP|11520|%d\r\n' $T > $S
else rm -f $S; fi
[[ -d build/media ]] || ./tools/make_test_media.sh build/media >/dev/null
M=build/media; [[ -n "$NOMEDIA" ]] && M=; [[ -n "$KEEP" ]] || MEDIA=$M /usr/bin/python3 -B tools/make_test_ms.py build/ms build/card/PSP/GAME/Capsule ../../briarwatch/build/dist/PSP/GAME/Briarwatch $S
# ASLAUNCHER=1: start it the way ARK does when it is the home screen (ARK_01234/VBOOT.PBP). KEEP=1: use build/ms as it is.
BOOT=PSP/GAME/Capsule/EBOOT.PBP; [[ -n "$ASLAUNCHER" ]] && BOOT=PSP/SAVEDATA/ARK_01234/VBOOT.PBP
exec "$EMU" --memstick "$PWD/build/ms" --no-recent --no-save-config --skip-logo --windowed --xres=480 --yres=272 --resolution-scale=1 --pause-menu-exit "$@" "$PWD/build/ms/$BOOT"
