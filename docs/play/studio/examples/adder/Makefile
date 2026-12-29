# Builds Adder with a native cc65 (https://cc65.github.io), the same way
# the Breadbin Studio builds it in the browser:
#
#   make            # -> game.prg; run it with x64sc game.prg, or any C64 emulator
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

clean:
	rm -f game.prg game.map src/*.o gen/*.o $(RT)/*.o $(RT)/ai/*.o

.PHONY: clean
