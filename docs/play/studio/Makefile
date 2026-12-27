# Native command-line builds for all 14 C64 games (without Breadbin Studio):
#
#   make               # build all 14 C64 .prg files (cc65)
#   make <game>        # build examples/<game>/game.prg
#   make linux         # build all 14 native Linux executables (SDL2, no emulator!)
#   make linux-<game>  # build examples/<game>/game-linux
#   make run-<game>    # build and play <game> natively on Linux
#   make install-<game>   # <game> among your desktop's applications, its card as the icon (uninstall-<game> takes it out)
#   make test-linux    # headless smoke-test all 14 native Linux builds
#   make playtest      # run automated C64 playtester across all 14 games
#   make graphics      # how far each game's pictures are from Blip's, as numbers
#   make look-<game>   # one game: its assets and program made again, its score and its sheet target/graphics/<game>.png
#   make rules         # play every game's rules (<game>.spec in the blip-spec repository) on its C code
#   make rules-<game>  # one game's
#   make clean         # remove built binaries and object files

GAMES = bubbler bouncer rally serpent adder defender meteors kubo warlock raider rounds orbit brawler coast
PIXEL_GAMES = adder meteors orbit
MATH_GAMES  = meteors raider

BLIP      ?= ../../../../blip
BLIP_SPEC ?= ../../../../blip-spec

CL65   ?= $(shell command -v cl65 || echo ../../../target/cc65/bin/cl65)
CC65_H ?= $(abspath $(dir $(CL65))/..)
CC     ?= gcc
SDL_CF := $(shell pkg-config --cflags sdl2 2>/dev/null)
SDL_LD := $(shell pkg-config --libs sdl2 2>/dev/null || echo -lSDL2)
CL65ABS = $(CC65_H)/bin/cl65
# each game is compiled in a folder of its own, so they can be built at the same time (make -j)
OBJ    := ../../../target/c64
RULES  := ../../../target/specs

RT_BASE  = runtime/bb.c runtime/bbfast.s runtime/bbirq.s runtime/bbsound.s
RT_PIXEL = $(RT_BASE) runtime/bbpixel.c runtime/bbdraw.s

.PHONY: $(addprefix look-,bubbler bouncer rally serpent adder defender meteors kubo warlock raider rounds orbit brawler coast) all c64 linux test-linux playtest graphics rules clean $(GAMES) $(addprefix rules-,$(GAMES)) $(addprefix linux-,$(GAMES)) $(addprefix run-,$(GAMES)) $(addprefix install-,$(GAMES)) $(addprefix uninstall-,$(GAMES))

all: c64
c64: $(GAMES)

$(GAMES):
	@RT_SRCS="$(if $(filter $@,$(PIXEL_GAMES)),$(RT_PIXEL),$(RT_BASE)) $(if $(filter $@,$(MATH_GAMES)),runtime/bbmath.c)"; \
	C64_SRCS=$$(ls examples/$@/src/*.c examples/$@/src/*.s examples/$@/gen/*.s examples/$@/gen/*.c 2>/dev/null | grep -v 'linux\.c$$' | sort); \
	rm -rf $(OBJ)/$@ && mkdir -p $(OBJ)/$@ && cp examples/$@/src/*.[chs] examples/$@/gen/*.[chs] runtime/*.[chs] $(OBJ)/$@ 2>/dev/null; \
	OUT=$$PWD/examples/$@; cd $(OBJ)/$@ && CC65_HOME=$(CC65_H) $(CL65ABS) -t c64 -Oirs -Cl \
	  -Wl -D,__HIMEM__=0xC000,-D,__STACKSIZE__=0x400 -m $$OUT/game.map -o $$OUT/game.prg $$(basename -a $$C64_SRCS $$RT_SRCS)
	@echo "C64   examples/$@/game.prg ($$(wc -c < examples/$@/game.prg) bytes)"

linux: $(addprefix linux-,$(GAMES))

$(addprefix linux-,$(GAMES)): linux-%:
	@$(CC) -O2 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -I examples/$*/src -I examples/$*/gen -I runtime \
	  $(SDL_CF) -o examples/$*/game-linux examples/$*/src/*.c examples/$*/gen/assets.c examples/$*/gen/linux.c runtime/bb_linux.c $(SDL_LD) -lm
	@echo "Linux examples/$*/game-linux"

$(addprefix run-,$(GAMES)): run-%: linux-%
	@./examples/$*/game-linux

$(addprefix install-,$(GAMES)): install-%: linux-%
	@node ../../../tools/studio/linux-app.mjs $*

$(addprefix uninstall-,$(GAMES)): uninstall-%:
	@node ../../../tools/studio/linux-app.mjs $* remove

test-linux: linux
	@for g in $(GAMES); do \
	  SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy BB_HEADLESS_FRAMES=90 ./examples/$$g/game-linux || exit 1; \
	  echo "OK    $$g (native Linux, 90 frames)"; \
	done

playtest: c64
	@node test/playtest.mjs

graphics: c64
	@BLIP=$(BLIP) python3 test/graphics.py

# One game while its looks are worked on: its assets, its program, its score and its sheet (target/graphics/<game>.png)
$(addprefix look-,$(GAMES)): look-%:
	@node ../../../tools/studio/make-examples.mjs $* >/dev/null
	@$(MAKE) -s $*
	@BLIP=$(BLIP) python3 test/graphics.py $*

# Every game that has its rules connected is played, also after one that breaks a rule; the others are named.
RULED = $(patsubst examples/%/test/rules.c,%,$(wildcard examples/*/test/rules.c))
rules:
	@$(MAKE) -s -k $(addprefix rules-,$(RULED))
	@echo "not connected to a spec yet: $(filter-out $(RULED),$(GAMES))"

$(addprefix rules-,$(GAMES)): rules-%:
	@mkdir -p $(RULES)
	@$(CC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -funsigned-char -DBB_TEST \
	  -I test -I runtime -I examples/$*/src -I examples/$*/gen $(SDL_CF) -o $(RULES)/$* \
	  test/spec.c examples/$*/test/rules.c examples/$*/gen/assets.c examples/$*/gen/linux.c runtime/bb_linux.c $(SDL_LD) -lm
	@$(RULES)/$* $(BLIP_SPEC)/$*.spec

clean:
	@for g in $(GAMES); do rm -f examples/$$g/game.prg examples/$$g/game.map examples/$$g/game-linux examples/$$g/src/*.o examples/$$g/gen/*.o; done
	@rm -rf $(OBJ)
