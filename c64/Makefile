# Native command-line builds for all 14 C64 games (without Breadbin Studio):
#
#   make               # build all 14 C64 .prg files (cc65)
#   make <game>        # build c64/games/<game>/game.prg
#   make linux         # build all 14 native Linux executables (SDL2, no emulator!)
#   make linux-<game>  # build c64/games/<game>/game-linux
#   make run-<game>    # build and play <game> natively on Linux
#   make test-linux    # headless smoke-test all 14 native Linux builds
#   make playtest      # run automated C64 playtester across all 14 games
#   make graphics      # how far each game's pictures are from Blip's, as numbers
#   make rules         # play every game's rules (<game>.spec in the blip-spec repository) on its C code
#   make rules-<game>  # one game's
#   make clean         # remove built binaries and object files

GAMES = bubbler bouncer rally serpent adder defender meteors kubo warlock raider rounds orbit brawler coast

BLIP ?= ../../blip
# The rules of the games, shared with Blip: a repository of their own
BLIP_SPEC ?= ../../blip-spec

.PHONY: all c64 linux test-linux playtest graphics rules clean $(GAMES) $(addprefix rules-,$(GAMES)) $(addprefix linux-,$(GAMES)) $(addprefix run-,$(GAMES))

all: c64
c64: $(GAMES)

$(GAMES):
	@$(MAKE) -s -C games/$@ game.prg
	@echo "C64   games/$@/game.prg ($$(wc -c < games/$@/game.prg) bytes)"

linux: $(addprefix linux-,$(GAMES))

$(addprefix linux-,$(GAMES)): linux-%:
	@$(MAKE) -s -C games/$* game-linux
	@echo "Linux games/$*/game-linux"

$(addprefix run-,$(GAMES)): run-%: linux-%
	@./games/$*/game-linux

test-linux: linux
	@for g in $(GAMES); do \
	  SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy BB_HEADLESS_FRAMES=90 ./games/$$g/game-linux || exit 1; \
	  echo "OK    $$g (native Linux, 90 frames)"; \
	done

playtest: c64
	@node playtest.mjs

graphics: c64
	@BLIP=$(BLIP) python3 graphics.py

# Every game that has its rules connected is played, also after one that breaks a rule; the others are named.
RULED = $(patsubst games/%/test/rules.c,%,$(wildcard games/*/test/rules.c))
rules:
	@$(MAKE) -s -k $(addprefix rules-,$(RULED))
	@echo "not connected to a spec yet: $(filter-out $(RULED),$(GAMES))"

SDL_CF := $(shell pkg-config --cflags sdl2 2>/dev/null)
SDL_LD := $(shell pkg-config --libs sdl2 2>/dev/null || echo -lSDL2)
RULES  := ../target/specs

$(addprefix rules-,$(GAMES)): rules-%:
	@mkdir -p $(RULES)
	@$(CC) -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -funsigned-char -DBB_TEST \
	  -I test -I runtime -I games/$*/src -I games/$*/gen $(SDL_CF) -o $(RULES)/$* \
	  test/spec.c games/$*/test/rules.c games/$*/gen/assets.c games/$*/gen/music_linux.c runtime/bb_linux.c $(SDL_LD) -lm
	@$(RULES)/$* $(BLIP_SPEC)/$*.spec

clean:
	@for g in $(GAMES); do $(MAKE) -s -C games/$$g clean; done
	@rm -f runtime/*.o
