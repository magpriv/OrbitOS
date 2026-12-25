# make            the real plugin (kernel, for ARK-4)
# make TEST=8000  a user-mode build for PPSSPP that presses HOME by itself after 8 s
TARGET = orbithome
OBJS = home.o
BUILD_PRX = 1
LIBDIR = lib
PRX_EXPORTS = exports.exp
CFLAGS = -Os -G0 -Wall -std=gnu11 -fno-builtin-printf
LDFLAGS = -nostartfiles
ifdef TEST
CFLAGS += -DSELFTEST=$(TEST)
ifdef TESTLANG
CFLAGS += -DTESTLANG=$(TESTLANG)
endif
LIBS = -lpsppower -lpsprtc
else
USE_KERNEL_LIBC = 1
USE_KERNEL_LIBS = 1
LIBS = -lpspsystemctrl_kernel -lpsppower_driver -lpsprtc_driver
endif
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
home.o: font.h
