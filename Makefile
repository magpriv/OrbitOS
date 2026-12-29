# Capsule launcher, milestone 4 (tile art, loading screen; Home, Games, Files, Music, Videos, Photos, Settings, USB, quick menu). Build: source env.sh && make -j4 package
# NAME is the one place the placeholder name lives: the folder on the card, the XMB title, the ICON0 wordmark.
NAME = OrbitOS
TARGET = $(NAME)
OBJS = main.o gfx.o ui.o home.o games.o art.o scan.o launch.o sys.o state.o \
       arkcfg.o fs.o img.o id3.o music.o osk.o files.o musicscr.o media.o settings.o quick.o kern.o ps.o update.o debug.o boot.o lang.o power.o stats.o backup.o
BUILD_PRX = 1
PSP_FW_VERSION = 660
INCDIR =
LIBDIR = vendor/ark/lib
CFLAGS = $(TESTFLAGS) -O2 -G0 -Wall -std=gnu11 -DWORDMARK=\"$(NAME)\" -Wno-format-truncation -Wno-stringop-truncation -Wno-misleading-indentation
ASFLAGS = $(CFLAGS)
LIBS = -ljpeg -lpspgu -lpsppower -lpsprtc -lpspwlan -lpsputility -lpspmp3 -lpspaudio -lpspusb -lpspusbstor -lpspkubridge -lz -lm -lpspsystemctrl_user
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = $(NAME)
PSP_EBOOT_ICON = build/ICON0.PNG
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak

PY = /usr/bin/python3 -B
build/font.h build/ICON0.PNG: tools/font_bake.py $(wildcard assets/icons/*.png)
	$(PY) tools/font_bake.py build $(NAME)
build/lang.h: tools/lang_table.py lang/strings.txt
	$(PY) tools/lang_table.py build
build/fontpages.bin: build/font.h
build/tiles.h: tools/tiles_bake.py $(wildcard assets/tiles/*.png)
	$(PY) tools/tiles_bake.py build
home.o: build/tiles.h
gfx.o: gfx.c gfx.h lang.h build/font.h build/fontpages.bin
lang.o: lang.c lang.h build/lang.h
sys.o launch.o: lang.h
ui.o: ui.c ui.h gfx.h art.h sys.h state.h build/font.h
home.o: home.c app.h ui.h build/font.h
games.o: games.c app.h ui.h art.h build/font.h
kern.o: kern.c kern.h
main.o update.o debug.o boot.o settings.o: kern.h update.h debug.h boot.h
power.o main.o ps.o quick.o settings.o debug.o: power.h plugin/psave.h app.h kern.h state.h
settings.o: plugin/accent.h
backup.o main.o games.o settings.o: backup.h
stats.o backup.o: state.h sys.h
main.o: main.c app.h ui.h art.h launch.h scan.h sys.h state.h
art.o: art.c art.h scan.h gfx.h
scan.o: scan.c scan.h
launch.o: launch.c launch.h scan.h
arkcfg.o: arkcfg.c arkcfg.h launch.h
$(filter-out gfx.o art.o scan.o launch.o sys.o state.o,$(OBJS)): app.h ui.h lang.h gfx.h build/font.h music.h img.h fs.h
EBOOT.PBP: build/ICON0.PNG

# The build for the card: the EBOOT plus the launcher's own art folder (sidecar art for Briarwatch).
OUT = build/card/PSP/GAME/$(NAME)
.PHONY: package
package: EBOOT.PBP
	mkdir -p $(OUT)
	cp EBOOT.PBP $(OUT)/
	if [ -d art ]; then rm -rf $(OUT)/ART && cp -R art $(OUT)/ART; fi
