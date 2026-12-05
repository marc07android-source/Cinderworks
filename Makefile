TARGET = cinderworks
OBJS = src/data.o src/sim.o src/gfx.o src/render.o src/app.o src/save.o src/planner.o src/plat_psp.o

CFLAGS = -O2 -G0 -Wall -Isrc -ffast-math -fsingle-precision-constant
CXXFLAGS = $(CFLAGS)
ASFLAGS = $(CFLAGS)
LIBDIR =
LDFLAGS =
LIBS = -lpspgu -lpspdisplay -lpspge -lpspctrl -lpsppower -lpsprtc -lm

BUILD_PRX = 1
PSP_LARGE_MEMORY = 0

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Cinderworks
PSP_EBOOT_ICON = ICON0.PNG
PSP_EBOOT_PIC1 = PIC1.PNG

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
