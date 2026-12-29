# OrbitOS Installer. Built in a folder that also holds OrbitOS's shared files (see installer/build.ps1).
TARGET = OrbitInstaller
OBJS = main.o stub.o gfx.o ui.o lang.o sys.o arkcfg.o
BUILD_PRX = 1
PSP_FW_VERSION = 660
INCDIR =
LIBDIR = vendor/ark/lib
CFLAGS = $(TESTFLAGS) -O2 -G0 -Wall -std=gnu11 -D_GNU_SOURCE -DWORDMARK=\"OrbitOS\" -Wno-format-truncation -Wno-stringop-truncation -Wno-misleading-indentation
ASFLAGS = $(CFLAGS)
LIBS = -lpspgu -lpsppower -lpsprtc -lpspwlan -lpsputility -lm -lpspkubridge -lpspsystemctrl_user
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = OrbitOS Installer
PSP_EBOOT_ICON = build/ICON0.PNG
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak