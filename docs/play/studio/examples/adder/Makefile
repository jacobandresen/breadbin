# Builds Adder with a native cc65 (https://cc65.github.io), the same way
# the Breadbin Studio builds it in the browser:
#
#   make            # -> game.prg; run it with x64sc game.prg, or any C64 emulator
#   make run        # -> native SDL2 build (macOS or Linux, no emulator needed)
#
# The Studio writes gen/ (the runtime and the assets as C) on every build;
# when run inside docs/play/studio/examples/<name>/, it falls back to ../../runtime
# and the repo's local target/cc65 toolchain automatically.

CL65   ?= $(shell command -v cl65 2>/dev/null || echo ../../../../../target/cc65/bin/cl65)
CC65_H ?= $(abspath $(dir $(CL65))/..)
RT      = $(if $(wildcard gen/bb.c),gen,../../runtime)
RT_SRCS = $(if $(wildcard gen/bb.c),,$(RT)/bb.c $(RT)/bbfast.s $(RT)/bbirq.s $(RT)/bbsound.s $(RT)/bbpixel.c $(RT)/bbdraw.s $(RT)/ai/ai_way.c $(RT)/ai/ai_steer.c)

# (sorted: the order the Studio links them in, so both make the same program)
SOURCES = $(sort $(filter-out gen/linux.c,$(wildcard src/*.c src/*.s gen/*.c gen/*.s))) $(RT_SRCS)

game.prg: $(SOURCES) $(wildcard src/*.h gen/*.h $(RT)/*.h)
	CC65_HOME=$(CC65_H) $(CL65) -t c64 -Oirs -Cl -I src -I gen -I $(RT) -I $(RT)/ai -Wl -D,__HIMEM__=0xC000,-D,__STACKSIZE__=0x400 -m game.map -o $@ $(SOURCES) && rm -f src/*.o gen/*.o $(RT)/*.o $(RT)/ai/*.o

UNAME_S    := $(shell uname -s)
NATIVE_BIN := $(if $(filter Darwin,$(UNAME_S)),game-mac,game-linux)
CC         ?= gcc
SDL_CF     := $(shell pkg-config --cflags sdl2 2>/dev/null || sdl2-config --cflags 2>/dev/null)
SDL_LD     := $(shell pkg-config --libs sdl2 2>/dev/null || sdl2-config --libs 2>/dev/null)
ifeq ($(strip $(SDL_LD)),)
  ifeq ($(UNAME_S),Darwin)
    BREW_PREFIX := $(shell brew --prefix 2>/dev/null || (test -d /opt/homebrew && echo /opt/homebrew || echo /usr/local))
    SDL_CF := -I$(BREW_PREFIX)/include -I$(BREW_PREFIX)/include/SDL2 -D_THREAD_SAFE
    SDL_LD := -L$(BREW_PREFIX)/lib -lSDL2main -lSDL2 -Wl,-framework,Cocoa
  else
    SDL_LD := -lSDL2
  endif
endif

native: $(NATIVE_BIN)
mac: game-mac
linux: game-linux

game-mac game-linux: $(wildcard src/*.c gen/assets.c gen/linux.c $(RT)/bb_linux.c $(RT)/ai/*.c) $(wildcard src/*.h gen/*.h $(RT)/*.h $(RT)/ai/*.h)
	$(CC) -O2 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -funsigned-char -I src -I gen -I $(RT) -I $(RT)/ai $(SDL_CF) -o $@ src/*.c gen/assets.c gen/linux.c $(RT)/bb_linux.c $(wildcard $(RT)/ai/*.c) $(SDL_LD) -lm

run: $(NATIVE_BIN)
	./$(NATIVE_BIN)

clean:
	rm -f game.prg game.map game-linux game-mac src/*.o gen/*.o $(RT)/*.o $(RT)/ai/*.o

.PHONY: clean native mac linux run
