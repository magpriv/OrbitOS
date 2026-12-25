#!/bin/zsh
# The launcher-mode checks that need the emulator, batched into ONE sitting: two emulator starts, back to back
# (the second is needed because "Open Sony's menu" really quits). About 40 seconds in all.
# !! PPSSPP opens a VISIBLE window each start. It cannot run hidden (SDL's offscreen and dummy video drivers were
# !! tried on 17 Dec: it exits at once). Warn Sam before running this, and never run it in a loop.
# Shots go to build/card/shots/3x-*.png; the pass/fail lines are printed at the end.
set -e
cd "${0:A:h}/.."; source env.sh
SHOTS=build/card/shots; ARK=build/ms/PSP/SAVEDATA/ARK_01234; REAL=../../the ARK-4 release folder ARK_01234/SETTINGS.TXT; LOG=build/ms/PSP/GAME/Capsule/LAUNCH.TXT
cap(){ (cd $SHOTS && PORT=17485 uv run -q --with websockets --with pillow python3 ../../src/tools/capture.py "$@" 2>&1 | grep saved || true) }
stop(){ P=$(pgrep -f "debugger=17485" || true); [[ -n "$P" ]] && kill ${=P}; sleep 1 }
# Start 1 (fresh fake card, started as ARK_01234/VBOOT.PBP): Settings > Home screen > Capsule; Files shows VBOOT.PBP
# locked; quick menu > Sony's menu > Open (Capsule turns the line off and quits by itself).
ASLAUNCHER=1 ./run.sh --debugger=17485 > build/emu-m4.log 2>&1 &
sleep 7
cap 1 right right right right right right cross 0.6 down down down down right 0.6 @30-home-screen-capsule \
    circle 0.5 left cross 0.8 down cross 0.5 down cross 0.5 cross 0.6 @31-files-ark-folder triangle 0.5 @32-files-vboot-options circle circle 0.3 \
    start 0.5 down down down down down cross 0.5 @33-open-sony-dialog cross 2
stop
A1=$(grep -c "always, launcher, off" $ARK/SETTINGS.TXT || true); Q1=$(grep -c "opening Sony's menu" $LOG || true)
# Start 2 (same card, KEEP=1): coming back through "Custom Launcher" turns the line on again by itself;
# then Settings > Home screen > Sony turns it off for good.
KEEP=1 ASLAUNCHER=1 ./run.sh --debugger=17485 >> build/emu-m4.log 2>&1 &
sleep 7
cap 1 @34-back-in-capsule
A2=$(grep -c "always, launcher, on" $ARK/SETTINGS.TXT || true)
cap right right right right right right cross 0.6 down down down down left 0.6 @35-home-screen-sony
stop
print "1. Open Sony's menu turned the line off and quit:   $([[ $A1 = 1 && $Q1 = 1 ]] && echo PASS || echo FAIL)"
print "2. Next start as the launcher turned it on again:   $([[ $A2 = 1 ]] && echo PASS || echo FAIL)"
print "3. Settings > Sony leaves ARK's file byte-identical: $(cmp -s $ARK/SETTINGS.TXT $REAL && echo PASS || echo FAIL)"
print "4. Capsule's own files stayed out of ARK's folder:   $([[ $(ls $ARK | grep -cv 'SETTINGS.TXT\|SETTINGS.BAK\|VBOOT') = 0 ]] && echo PASS || echo FAIL)"
grep "ark settings\|running as\|back from\|opening" $LOG
