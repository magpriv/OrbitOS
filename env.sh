mkdir -p build
export PSPDEV="$HOME/Tools/psp/pspdev"
export PATH="$PSPDEV/bin:$PATH"
export TMPDIR="$PWD/build"
export EMU="${EMU:-$HOME/Tools/psp/ppsspp/PPSSPPSDL.app/Contents/MacOS/PPSSPPSDL}"   # EMU can be set from outside (a second copy, so two sessions do not stop each other)
