# Standalone CLI build for Meteors (C64 .prg and native Linux binary)
RT      = ../../runtime
CL65   ?= $(shell command -v cl65 || echo ../../../target/cc65/bin/cl65)
CC65_H ?= $(abspath $(dir $(CL65))/..)
CC     ?= gcc
SDL_CF := $(shell pkg-config --cflags sdl2 2>/dev/null)
SDL_LD := $(shell pkg-config --libs sdl2 2>/dev/null || echo -lSDL2)

C64_SRCS = $(sort $(wildcard src/*.c src/*.s gen/*.s) $(filter-out gen/music_linux.c,$(wildcard gen/*.c))) $(RT)/bb.c $(RT)/bbfast.s $(RT)/bbirq.s $(RT)/bbsound.s $(RT)/bbpixel.c $(RT)/bbdraw.s
LIN_SRCS = $(sort $(wildcard src/*.c)) gen/assets.c gen/music_linux.c $(RT)/bb_linux.c

.PHONY: all c64 linux run clean

all: game.prg
c64: game.prg

game.prg: $(C64_SRCS) $(wildcard src/*.h gen/*.h $(RT)/*.h)
	CC65_HOME=$(CC65_H) $(CL65) -t c64 -Oirs -Cl -I src -I gen -I $(RT) -Wl -D,__HIMEM__=0xC000 -m game.map -o $@ $(C64_SRCS)

linux: game-linux

game-linux: $(LIN_SRCS) $(wildcard src/*.h gen/*.h $(RT)/*.h)
	$(CC) -O2 -Wall -Wextra -Wno-unused-parameter -I src -I gen -I $(RT) $(SDL_CF) -o $@ $(LIN_SRCS) $(SDL_LD) -lm

run: game-linux
	./game-linux

clean:
	rm -f game.prg game.map game-linux src/*.o gen/*.o $(RT)/*.o
