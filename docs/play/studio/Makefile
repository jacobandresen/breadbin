# Native command-line builds for all 13 C64 games (without Breadbin Studio):
#
#   make               # build all 13 C64 .prg files (cc65)
#   make <game>        # build examples/<game>/game.prg
#   make native        # build all 13 native executables for this OS (SDL2, no emulator!)
#   make mac           # build all 13 native macOS executables (examples/<game>/game-mac)
#   make linux         # build all 13 native Linux executables (examples/<game>/game-linux)
#   make run-<game>    # build and play <game> natively on Linux or macOS
#   make install-<game>   # <game> among your desktop's applications (~/Applications on macOS, XDG on Linux; uninstall-<game> takes it out)
#   make test-native   # headless smoke-test all 13 native builds (test-mac / test-linux also work)
#   make playtest      # run automated C64 playtester across all 13 games
#   make graphics      # how far each game's pictures are from Blip's, as numbers
#   make look-<game>   # one game: its assets and program made again, its score and its sheet target/graphics/<game>.png
#   make rules         # play every game's rules (games/<game> in the blip-spec repository) on its C code
#   make rules-<game>  # one game's
#   make players-<game> # the program blip-spec's players play the game through (test/players.mjs)
#   make clean         # remove built binaries and object files

GAMES = bubbler bouncer rally serpent adder defender meteors kubo warlock raider orbit brawler coast
PIXEL_GAMES = adder meteors orbit

BLIP      ?= ../../../../blip
# The release of blip-spec the games keep, fetched the first time (BLIP_SPEC=<a checkout of it> plays the rules there).
SPEC_VERSION = v2.1.0
BLIP_SPEC ?= ../../../target/blip-spec/$(SPEC_VERSION)

UNAME_S    := $(shell uname -s)
NATIVE_BIN := $(if $(filter Darwin,$(UNAME_S)),game-mac,game-linux)
NATIVE_TAG := $(if $(filter Darwin,$(UNAME_S)),macOS,Linux)
CL65   ?= $(shell command -v cl65 || echo ../../../target/cc65/bin/cl65)
CC65_H ?= $(abspath $(dir $(CL65))/..)
CC     ?= gcc
SDL_CF := $(shell pkg-config --cflags sdl2 2>/dev/null || sdl2-config --cflags 2>/dev/null)
SDL_LD := $(shell pkg-config --libs sdl2 2>/dev/null || sdl2-config --libs 2>/dev/null)
ifeq ($(strip $(SDL_LD)),)
  ifeq ($(UNAME_S),Darwin)
    BREW_PREFIX := $(shell brew --prefix 2>/dev/null || (test -d /opt/homebrew && echo /opt/homebrew || echo /usr/local))
    SDL_CF := -I$(BREW_PREFIX)/include -I$(BREW_PREFIX)/include/SDL2 -D_THREAD_SAFE
    SDL_LD := -L$(BREW_PREFIX)/lib -lSDL2main -lSDL2 -Wl,-framework,Cocoa
  else
    SDL_LD := -lSDL2
  endif
endif
CL65ABS = $(CC65_H)/bin/cl65
# each game is compiled in a folder of its own, so they can be built at the same time (make -j)
OBJ    := ../../../target/c64
RULES  := ../../../target/specs
KEPT    = $(RULES)/$(notdir $(BLIP_SPEC))

RT_BASE  = runtime/bb.c runtime/bbfast.s runtime/bbirq.s runtime/bbsound.s
RT_PIXEL = $(RT_BASE) runtime/bbpixel.c runtime/bbdraw.s
# made into a library, of which a game gets the files it calls
PARTS = bbtape.c bbmath.c bbpicture.s bbsin.s bbscroll.s bboverlap.s $(notdir $(wildcard runtime/ai/*.c))

.PHONY: $(addprefix look-,$(GAMES)) all c64 native mac linux test-native test-mac test-linux playtest graphics rules clean $(GAMES) $(addprefix build-,$(GAMES)) $(addprefix rules-,$(GAMES)) $(addprefix players-,$(GAMES)) $(addprefix native-,$(GAMES)) $(addprefix mac-,$(GAMES)) $(addprefix linux-,$(GAMES)) $(addprefix run-,$(GAMES)) $(addprefix install-,$(GAMES)) $(addprefix uninstall-,$(GAMES))

all: c64
c64: $(GAMES)

ifneq ($(filter rules%,$(MAKECMDGOALS)),)
ifeq ($(origin BLIP_SPEC)$(wildcard $(BLIP_SPEC)/games),file)
$(shell git -c advice.detachedHead=false clone -q --depth 1 -b $(SPEC_VERSION) https://github.com/jacobandresen/blip-spec $(BLIP_SPEC))
endif
ifeq ($(wildcard $(BLIP_SPEC)/games),)
$(error no specs in $(BLIP_SPEC))
endif
endif

# A game's own pages, and those that all may share.
spec_of = $(wildcard $(BLIP_SPEC)/games/$1/*.md $(BLIP_SPEC)/shared/*.md)
# What a game is made of; a program is built again when one of them is newer.
RUNTIME = $(wildcard runtime/*.[chs] runtime/bb.cfg runtime/ai/*.[ch])
AI = -I runtime/ai $(wildcard runtime/ai/*.c)
game_src = $(wildcard examples/$1/src/*.[chs] examples/$1/gen/*.[chs])

$(GAMES): %: examples/%/game.prg

.SECONDEXPANSION:
$(patsubst %,examples/%/game.prg,$(GAMES)): examples/%/game.prg: $$(call game_src,$$*) $(RUNTIME) Makefile
	@$(MAKE) -s build-$*

$(addprefix build-,$(GAMES)): build-%:
	@RT_SRCS="$(if $(filter $*,$(PIXEL_GAMES)),$(RT_PIXEL),$(RT_BASE))"; \
	C64_SRCS=$$(ls examples/$*/src/*.c examples/$*/src/*.s examples/$*/gen/*.s examples/$*/gen/*.c 2>/dev/null | grep -v 'linux\.c$$' | sort); \
	rm -rf $(OBJ)/$* && mkdir -p $(OBJ)/$* && cp examples/$*/src/*.[chs] examples/$*/gen/*.[chs] $(RUNTIME) $(OBJ)/$* 2>/dev/null; \
	OUT=$$PWD/examples/$*; export CC65_HOME=$(CC65_H); cd $(OBJ)/$* && $(CL65ABS) -t c64 -Oirs -Cl -c $(PARTS) && $(CC65_H)/bin/ar65 r parts.lib $(addsuffix .o,$(basename $(PARTS))) && \
	$(CL65ABS) -t c64 -C bb.cfg -Oirs -Cl \
	  -m $$OUT/game.map -o $$OUT/game.prg $$(basename -a $$C64_SRCS $$RT_SRCS) parts.lib
	@echo "C64   examples/$*/game.prg ($$(wc -c < examples/$*/game.prg) bytes)"

define build_native
	@$(CC) -O2 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -funsigned-char -I examples/$1/src -I examples/$1/gen -I runtime $(AI) \
	  $(SDL_CF) -o examples/$1/$2 examples/$1/src/*.c examples/$1/gen/assets.c examples/$1/gen/linux.c runtime/bb_linux.c $(SDL_LD) -lm
	@echo "$3 examples/$1/$2"
endef

native: $(addprefix native-,$(GAMES))
$(addprefix native-,$(GAMES)): native-%:
	$(call build_native,$*,$(NATIVE_BIN),$(NATIVE_TAG))

mac: $(addprefix mac-,$(GAMES))
$(addprefix mac-,$(GAMES)): mac-%:
	$(call build_native,$*,game-mac,macOS)

linux: $(addprefix linux-,$(GAMES))
$(addprefix linux-,$(GAMES)): linux-%:
	$(call build_native,$*,game-linux,Linux)

$(addprefix run-,$(GAMES)): run-%: native-%
	@./examples/$*/$(NATIVE_BIN)

$(addprefix install-,$(GAMES)): install-%: native-%
	@node ../../../tools/studio/linux-app.mjs $*

$(addprefix uninstall-,$(GAMES)): uninstall-%:
	@node ../../../tools/studio/linux-app.mjs $* remove

test-native: native
	@for g in $(GAMES); do \
	  SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy BB_HEADLESS_FRAMES=90 ./examples/$$g/$(NATIVE_BIN) || exit 1; \
	  echo "OK    $$g (native $(NATIVE_TAG), 90 frames)"; \
	done

test-mac: mac
	@for g in $(GAMES); do \
	  SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy BB_HEADLESS_FRAMES=90 ./examples/$$g/game-mac || exit 1; \
	  echo "OK    $$g (native macOS, 90 frames)"; \
	done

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

# Every game that has its rules connected is played, also after one that breaks a rule; the others are named. A game that
# kept its rules is played again only when its code, its rules.c, the runner, the runtime or its spec is newer (all: make -B rules).
# Its assets/levels.md is the spec's (BLIP_SPEC=... node tools/studio/make-examples.mjs takes it from there).
RULED = $(patsubst examples/%/test/rules.c,%,$(wildcard examples/*/test/rules.c))
rules:
	@$(MAKE) -s -k $(addprefix rules-,$(RULED))
	@echo "rules: every other game is as it was when it kept them$(if $(filter-out $(RULED),$(GAMES)),; not connected to a spec: $(filter-out $(RULED),$(GAMES)))"

# A game under test, for this computer: its code, its rules.c and the stage it runs on.
STAGE = test/stage.c test/stage.h test/spec.h
stage_src = $(call game_src,$1) examples/$1/test/rules.c $(RUNTIME) $(STAGE)
staged = $(CC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -funsigned-char -DBB_TEST \
  -I test -I runtime $(AI) -I examples/$1/src -I examples/$1/gen $(SDL_CF) test/stage.c examples/$1/test/rules.c \
  examples/$1/gen/assets.c examples/$1/gen/linux.c runtime/bb_linux.c

$(addprefix players-,$(GAMES)): players-%: $(RULES)/%-play
$(patsubst %,$(RULES)/%-play,$(GAMES)): $(RULES)/%-play: $$(call stage_src,$$*) test/play.c
	@mkdir -p $(RULES)
	@$(call staged,$*) test/play.c -o $@ $(SDL_LD) -lm

$(addprefix rules-,$(GAMES)): rules-%: $(KEPT)/%.kept

$(patsubst %,$(KEPT)/%.kept,$(GAMES)): $(KEPT)/%.kept: $$(call stage_src,$$*) test/spec.c \
  $$(call spec_of,$$*)
	@mkdir -p $(KEPT)
	@$(call staged,$*) test/spec.c -o $(RULES)/$* $(SDL_LD) -lm
	@$(RULES)/$* $(BLIP_SPEC)/games/$*
	@$(if $(wildcard examples/$*/assets/levels.md),cmp $(BLIP_SPEC)/games/$*/levels.md examples/$*/assets/levels.md)
	@touch $@

clean:
	@for g in $(GAMES); do rm -f examples/$$g/game.prg examples/$$g/game.map examples/$$g/game-linux examples/$$g/game-mac examples/$$g/src/*.o examples/$$g/gen/*.o; done
	@rm -rf $(OBJ)
