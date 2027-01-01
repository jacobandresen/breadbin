# Breadbin Studio

Breadbin Studio, the **Studio** tab, is a small game studio for the C64:
one project at a time, six modes, and a C64 beside them that runs the game
when you press **▶ Run**.

| Mode | What you make there | Saved as |
|---|---|---|
| **Code** | the game, in C (cc65) or 6502 assembly (ca65, ACME) | `src/*.c`, `*.h`, `*.s` |
| **Sprites** | the C64's 24×21 hardware sprites, hires or multicolour | `assets/sprites.json` |
| **Tiles** | the 256 characters of the screen, with colours and flags | `assets/tiles.json` |
| **Map** | rooms: screens of 40×25 tiles, and the levels drawn in them | `assets/map.json`, `levels.md` |
| **Music** | SID instruments, tracker patterns, songs and sound effects | `assets/music.json` |
| **Card** | the project's picture in Projects, and the game's icon | `assets/card.png` |

![The Studio: Bubbler's code beside the game running on the C64](../../docs/images/shots/studio.png)

Everything runs in the browser: the compiler is cc65 compiled to
WebAssembly, the C64 is vc64web on the free MEGA65 Open ROMs, the music
plays on breadbin's own SID engine. Nothing is installed.

- [Making a game](#making-a-game)
- [Saving to your disk](#saving-to-your-disk)
- [The runtime: bb.h](#the-runtime-bbh)
- [The asset files](#the-asset-files)
- [The game card](#the-game-card)
- [Music and sound effects](#music-and-sound-effects)
- [The C64's limits, and making C fast](#the-c64s-limits-and-making-c-fast)
- [How the Studio works](#how-the-studio-works)
- [Building and testing the Studio](#building-and-testing-the-studio)

## Making a game

Open the Studio tab. The Studio starts on **Bubbler**, a one-screen platformer
(after blip's Bubbler); the projects menu (its card, top left) has all
**13 Blip games** (Bubbler, Bouncer, Rally, Serpent, Adder, Defender, Meteors,
Kubo, Warlock, Raider, Orbit, Brawler, and Coast), **Pixels** (a tour
of the bitmap mode, blits and peek/poke), an **Empty game** to start from, and
three classic intros in ACME assembly. Each example opens as its own copy:
change anything, and **Reset example** (in Projects) brings it back.

Press **▶ Run** (Ctrl+Enter). The Studio writes `gen/` from the assets,
compiles every `.c` and `.s` file, links them with the runtime, and starts the
program on the C64 on the right. The joystick is the cursor keys and space
(click the C64 first). A second Run reloads the running C64 in a second or
so. With **Run on save** ticked, saving (Ctrl+S) runs again too, and so does
saving a file in your own editor when the project is in a folder.

Compiler errors show under the C64 and as red underlines in the code; click
one to go to its line. The bar under the C64 is the memory the program uses,
of the 46 KB it has.

### On a phone

The C64's keyboard is the menu. **F1** to **F6** along the bottom (down the
right side when the phone is held sideways) are CODE, SPRITE, TILES, MAP and
MUSIC and CARD, and **F7** runs the game; while it plays out of sight, F7 says GAME and
goes back to it. The row of tabs at the top has the pages of the mode you are
in, one on the screen at a time: the work itself, the list to pick from (it
carries the picked one's name), and the settings. **←** leaves the Studio.

- **CODE** is an editor of its own (`phone-editor.js`; VS Code needs a bigger
  screen and a real keyboard). While you type, two rows of keys over the
  phone's keyboard have what C needs: `{ } ( ) ; * &`, TAB, UNDO, the cursor.
  Tap a line's number for a breakpoint. The files are listed as a disk's
  directory.
- An error stops at its line, as BASIC says it: `?Error in 24: ';' expected`.
  Tap that for all of them; tap one to go to its line.
- **MAP** has ERASE, and ZOOM with MOVE to get around in it; **MUSIC** has a
  piano under the pattern, and hex digits for the other columns.
- The game's pages are PLAY (the stick and FIRE), TUNE (the debugger, Tuning
  and Variables) and MORE.

A narrow window on a computer gets the same pages, around the full editor.

### Variables and Tuning: tune the game while it plays

While the game runs, **Variables** (under the C64) shows the game's global
variables, read from the C64 four times a second: `px 104`, `lives 3`,
`ex [40,96,152,…]`. A value that just changed flashes, and they stay put when
a breakpoint stops the game. Game feel is found by tuning: Bubbler's jump is
three variables in `main.c` (`jump`, `gravity`, `max_fall`) instead of
`#define`s. A `#define` is compiled into the code, so to tune one, make it a
variable for a while.

**Tuning**, under the C64, has a slider for each of the game's knobs: the
globals declared with a number that the code never changes (assigns,
increments or takes the address of). Bubbler's are `jump`, `gravity` and
`max_fall`; `start_x`, which the game sets at each round, is not one. A
slider changes the running game as it moves, and writes its number into the
declaration when let go. Click a knob's number to go to it.

Click a variable in Variables to **graph** it: its last five seconds, a point per
frame, under the C64 (up to three at once). Graph `py_px` and jump: the arc is
there to see, and to reshape with `gravity` while you watch.

**Slow motion**: the **1×** button at the end of the debugger's bar (or
Shift+F6) runs the whole C64 at 0.5× and then 0.25× speed, to watch a jump,
a hit or a collision box frame by frame; press it again for full speed. (It
is VirtualC64's speed option; the sound slows down with it.)

**Try it again**: **◉** (Shift+F8) marks a moment, say just before the jump
that falls short. Change `jump` or `gravity`, then **↺** (F8) puts the
whole C64 back at that moment, with the Tuning settings as the code has
them now. The same jump, over and over, until it feels right. **▷**
(Alt+F8) goes back too, and plays what you did from there again, by
itself: compare settings, not thumbs. (The mark is a VirtualC64 snapshot.)

**Keep my place** (under the C64, on by default): a Run doesn't start the
game from its title. The runtime keeps a tape of the joystick, frame by
frame, and the seed of its random numbers (`bb_tape` in `bb.c`); the Run
writes that tape into the new build's program and plays it at warp speed,
so the new code is back where you were, or at the marked moment (marked
again there), in a second or two. Edit and continue, for a C64. Games made
on the Studio's runtime only; a game that reads the keyboard or the clock
can take another path on the way.

**▢** over the C64 draws the **collision boxes**: each sprite's box with its slot
number, and the boxes the game tests with `bb_overlap()` (the runtime keeps
the last eight calls' boxes), red where they overlap.

The **frame meter** under the C64 says how much of each frame (1/50 s) the
game's code takes before it waits in `bb_frame()`, from the raster line it
gets there at; over a frame, it counts the frames missed.

**Live editing**: a change in SPRITES or TILES goes into the running game
at once (the images at $D000, the character set, the colours), no Run. A new
or removed sprite needs a Run.

**🔧 Tools** (beside Pad) are the player's: a monitor (memory as hex or code,
Pause, Step, breakpoints at addresses) and a cheat finder (README: Play).

**🎲 sfx…** in MUSIC, by Patterns, makes up a sound effect of a kind (jump,
coin, laser, explosion, power-up, hit, blip): a pattern and its instrument,
played once. Pick it again for another take.

**🎓 Lessons** (in Projects) are short guided changes to the Empty game: a
card under the toolbar says what to do, **Show me** does it, and it moves
on when the step is done. **🕘 History** (in Projects) keeps a version of
the project at each Run that changed something (the last 40), to restore.
The problems list explains cc65's commonest messages in plain words.

**All variables** (folded, under the memory bar) lists every global at once.

**Figures bigger than one sprite.** In SPRITES, *Size* makes a drawing up to
4 by 4 sprites big, painted as one picture; *Black outline over it* adds a
second, sharp layer (switch between **Colours** and **Outline** over the
canvas); *Loaded while playing* keeps it in the program and not among the 64
images, for games with many poses. Brawler's fighters are made of all three:
open `gi kick` and repaint it, and the next kick has your picture.

**Pictures of several tiles.** In TILES, *Paint together* shows, say, 2 by 2
neighbouring tiles as one canvas. **+ 16 more** adds tiles beyond the 256 the
C64 has at once, kept in the program until the game asks for them: the faces
in Brawler are those.

**Levels.** A room in MAP is 40 by 25 tiles, painted; for words and numbers take
the **Type** tool (T), click a cell and type. Open *Values for each
room* over the tiles to give the rooms something of their own: a colour, a
song, a number, a line of text. The code looks them up by room: `room_walls[ROOM_ROUND_1]`.
Bubbler's rounds are all made this way: its ledges, trapdoors, pins and
springs are tiles, a letter is who starts there (A and B the players, W a
walker, H a hopper, G a ghost, C a clever one), and the colours and the song
are the room's values. **copy** the last round, change it, ▶ Run, and the game
has one round more. Warlock's chambers are rooms too, a tile for each square,
with their names and what the warlock says there. So are Kubo's and Coast's
stages, Raider's levels, Orbit's stops and Brawler's stages; each
game's README says what is painted in them.

**Versions of the levels.** The levels of Bubbler, Kubo, Warlock, Serpent, Orbit
and Raider are the drawings of blip-spec, in `assets/levels.md`. MAP paints them
with what they are made of, by name, and saves them there. **+ version** keeps
them as a version of your own, in the project beside the first: the menu picks
the one that is painted and played, and the first stays as it was. **open
levels…** takes a levels.md from your disk as a version, such as one in a
checkout of blip-spec; Chrome and Edge write what you paint back into that file.
**save…** gives the levels in play as a file.

Art made elsewhere comes in with **⇧ PNG** in SPRITES (a picture as big as the
selected sprite, 24×21 or its multiples, or a sheet of them; for a sprite with
an outline, black becomes the outline) and TILES (cut into 8×8): each picture becomes the nearest
colours the C64 can show there. **⇩ PNG** saves the sprites or the tile set as
one picture, to edit in Aseprite or anything else and import back.

| Keys | |
|---|---|
| Ctrl+Enter, Ctrl+R | build and run (Ctrl+Enter works while the C64 has the keyboard, too) |
| Esc (on the C64) | back to the code |
| Ctrl+S | save now (it saves by itself, too) |
| Alt+1 … Alt+6 | Code, Sprites, Tiles, Map, Music, Card |
| ? | the cheat sheet: every call in bb.h; one picked goes into the code at the cursor |
| In the pixel editors | 1-4 colour slot, P F L R I pen fill line box pick, H V flip, arrows shift, [ ] previous/next, O onion skin (sprites: the frame before, faint, underneath), Ctrl+Z undo; the right button erases |

### Your first change: coins to collect

Starting from the **Empty game** (projects menu → New project from… → Empty
game), a few minutes in each mode:

1. **Tiles**: click an empty slot (66, after the ground and the brick), paint
   a coin in yellow, name it `coin`, and tick its `pickup` flag. The code now
   has `TILE_COIN` and `FLAG_PICKUP`.
2. **Map**: pick the coin from the palette on the right and click a few into
   the room, above the ground and the bricks.
3. **Music**: under Patterns, **+ new**, name it `coin`, speed 2, and type a
   quick rising blip: click the first note cell, press `Q`, `E`, `T`, then `1`
   to release (C-5, E-5, G-5). That is `SFX_COIN`.
4. **Code**: in `src/main.c`, a counter at the top (`unsigned char coins;`)
   and, in the loop after the movement:

   ```c
   /* a coin under the hero's middle: take it */
   if (bb_flags_at(x + 12, y + 12) & FLAG_PICKUP) {
     bb_set_tile((x + 12) >> 3, (y + 12) >> 3, 32);   /* a space where it was */
     bb_sfx(SFX_COIN);
     bb_num(34, 1, ++coins, 3, BB_YELLOW);
   }
   ```

5. **▶ Run**, and walk into the coins.

(`tools/studio/test/build/tutorial.test.mjs` does these steps to the Empty
game's files and builds the result, so the tutorial keeps working.)

### The code editor

The code pane is VS Code for the Web (the UI just calls it the editor): the project (the folder `/` in its explorer is
the Studio's, in the browser or in your folder on disk), in breadbin's
Classic colours and the C64's type. What you write there is in the Studio at
once, and an edit in the sprite or map editor shows up in VS Code. Ctrl+Enter
(or ▶ in the editor's title bar, or *Run on Breadbin* in the status bar) builds
and runs it on the C64 beside it, and the build's errors and warnings come
back as squiggles and in VS Code's Problems panel. When the Studio points at a
line (a problem, the CPU stopping, the Tune menu) the editor opens it there.
The keyboard is Danish unless you pick another (F1, *Change Keyboard
Layout*: every other layout is still there, and autodetect): breadbin's VS
Code branch adds Danish for Linux and macOS (Windows had it).

It runs entirely in the browser: VS Code is breadbin's branch of Code - OSS
(MIT), the branch `breadbin` of a fork: a few small commits over a VS Code
release (Danish keyboard layouts for Linux and macOS, a chosen layout kept at
startup, no "Ask @vscode" or VS Code walkthrough), served with breadbin's
files. The breadbin extension (`tools/vscode-ext`) is the wire to the Studio,
over a `BroadcastChannel` (`docs/play/studio/vscode-bridge.js` has the
Studio's end). It isn't in git: `make vscode` (`tools/vscode.sh`) downloads
the pinned build (a release of the fork, SHA-256 checked) into
`docs/play/code/vscode`, as the Pages deploy does. `tools/vscode.sh build`
builds the branch from source (a few minutes, into `~/.cache/breadbin`) and
`tools/vscode.sh pack` makes the archive for a new release (raise `BUILD`,
set `SHA256`). Without it the code pane says to run it.

## Debugging

Click the margin left of a line number (or press F9) to set a breakpoint in a
C file, then ▶ Run. The game stops at that line, which the editor opens, with
the CPU's registers in the bar under the C64. The Variables panel shows the globals as
they are at that moment.

| Key | Does |
| --- | --- |
| F6 | pause at the next line of your code, or run on (F5 also runs on while stopped) |
| F10 | step over: the next line in this function |
| F11 | step into: into the call on this line, the runtime's C (gen/bb.c) too |
| Shift+F11 | step out: back to the line that called this function |

Breakpoints move with their lines as you edit, and each project keeps its own.
How it works: the C64 is VirtualC64, which has its own debugger (RetroShell).
ld65's debug file maps every C line to its addresses (`debuginfo.js`). Each
step sets breakpoints at the lines it could stop at and runs until one is hit
(`debugger.js`). After a one-instruction step, A, X and Y show as `··`, because
only a breakpoint stop reports them.

### Assembly projects

An ACME project (the intros, or your own with `"lang": "acme"` in
project.json) gets all of this as well: breakpoints, the steps, slow
motion, a marked moment, Variables, graphs and Tuning (all but setting
breakpoints: the editor's margin takes those in C files only, for now).
The Studio asks ACME for its symbol list and its report (`-l`, `-r`), and
`asmdebug.js` turns them into what C gets from ld65:

- each line of code becomes a line the debugger can stop on;
- each label on code starts a routine, which is a "function" for step over
  and step out;
- a **variable** is a label on data (`pos !byte 0`, or a label alone with
  its data on the lines under it), or a constant naming a zero-page address
  that the code uses as one (`counter = $fb`, then `inc counter`);
- a **knob** is a label on one number that no instruction writes (no `sta`,
  `inc`, `asl`… to it): `speed !byte 3`. Its slider writes the number back
  into the line, in hex if it was hex.

In a C project's own `.s` files (ca65), `_score` shows the C global `score`.

## Saving to your disk

A project lives in one of three places:

- **This browser** (the default): saved as you type, in IndexedDB. Nothing to
  set up; it stays with this browser.
- **A folder on your disk** (Chrome, Edge, Opera): projects menu → **💾 Save
  to a folder…**, or **📂 Open a folder…** for a project already on disk (or
  an empty folder, for a new one). From then on every save writes the real
  files, and every build writes `game.prg` next to them. The folder is a
  plain project:

  ```
  bubbler/
    project.json      name, language, entry file
    src/              your code
    assets/           sprites.json, tiles.json, map.json, music.json, card.png; levels.md and your versions of it
    gen/              written by every build: the runtime and the assets as C
    Makefile          the same build with a native cc65: `make`
    README.md
    .gitignore        game.prg, game.map
  ```

  **📂 Open a folder…** also opens any folder of C or assembly that isn't a
  Studio project yet: an existing cc65 project builds as plain cc65 (no
  runtime, RAM to $D000), and SPRITES, TILES, MAP or MUSIC offer to start its
  assets, which brings in the runtime.

  Put it in git, edit it in Neovim: the Studio looks at the folder every
  second and a half while its tab is open, and takes in any file changed
  there (and runs it again, with Run on save). The browser remembers the
  folder; on the next visit it asks once to reopen it.

- **A zip** (any browser): **⇩ Export .zip** and **⇧ Import .zip…** carry a
  project in and out. Firefox and Safari have no folder access, so this is
  how a project gets to and from the disk there.

### Share & export

**⇪ Share** (beside the build result, and in the projects menu) takes the
game out of the Studio, in three shapes:

| | |
|---|---|
| **A link** | plays the game in breadbin, on a phone too. It reads as what it is, `…/play/#play/Bubbler/7XsLd…`: the game's name, then the built program, compressed (`docs/play/cart.js`), so nothing is uploaded. Bubbler's link is about 10,900 characters |
| **Web page** | `game.html`: one file, about 450 KB, that plays in any browser (Linux, Windows, Mac, phones), offline too, or on any web host |
| **C64 program** | `game.prg`, for VICE (`x64sc game.prg`), an SD card in a real C64, or anything else that runs PRGs |

The web page doesn't carry an emulator. It carries
breadbin's own small C64 (`crates/breadbin/src/machine.rs`): the 6502, the
VIC-II drawn a raster line at a time (every text and bitmap mode, sprites with
priorities and collisions, the raster interrupt, bad lines), the CIAs with the
joysticks and keyboard, and reSID. It is as much C64 as a Studio program
needs, and no Commodore ROM: the KERNAL is a stub with the interrupt entry and
exit, the screen editor's output and the keyboard buffer (CHROUT, PLOT,
CLRSCR, GETIN, done in Rust when the CPU gets there), and an RTS everywhere
else. So `printf`, cc65's conio (`cprintf`, `gotoxy`, `cgetc`, colours) and
PETSCII art work as well as the runtime, sprites and raster tricks; the
character ROM is the Studio's own font, with its own drawings of the PETSCII
graphics. Disk and tape (LOAD, SAVE) are not there. The
Studio's own C64 stays the place to make the game: the debugger, the live
values and the reload are all there.

The web page is `docs/play/studio/export/player.html` with the engine
(`breadbin.wasm`), the program and a font (the Studio's) written into it,
all in the browser: an export takes a moment and no compiler.

`make` in the folder builds the same program, byte for byte, with a native
cc65 (`cl65 -t c64 -Oirs -Cl`, the files in sorted order, RAM to $C000); the
build tests check that it does.

## The runtime: bb.h

Every C project includes `bb.h` (the runtime) and `assets.h` (the names the
assets get). The smallest game:

```c
#include "bb.h"
#include "assets.h"

int x = 160;

int main(void) {
  bb_init();                      /* screen, tiles, sprites, music interrupt */
  bb_room(ROOM_START);            /* a room from MAP */
  bb_music(SONG_TUNE);            /* a song from MUSIC */
  for (;;) {
    bb_frame();                   /* wait for the next frame: 50 a second */
    if (bb_btn(BB_LEFT)) --x;
    if (bb_btn(BB_RIGHT)) ++x;
    if (bb_btnp(BB_FIRE)) bb_sfx(SFX_BLIP);
    bb_spr(0, SPR_HERO, x, 100);  /* hardware sprite 0, an image from SPRITES */
  }
}
```

| | |
|---|---|
| `bb_init()`, `bb_frame()`, `bb_frames` | start, wait for the next frame, the frame count |
| `bb_again()` | has another frame passed since? A slow game steps again before it draws, and keeps its speed |
| `bb_btn(b)`, `bb_btnp(b)`, `bb_joy()` | joystick held / just pressed (`BB_UP` `BB_DOWN` `BB_LEFT` `BB_RIGHT` `BB_FIRE`, either port) |
| `bb_spr(n, img, x, y)`, `bb_spr_hide(n)`, `bb_spr_color(n, c)` | hardware sprite `n` (0-7) as image `img` (`SPR_...`) at screen pixel x, y |
| `bb_overlap(...)` | do two boxes overlap |
| `bb_room(n)` | draw room `n` (`ROOM_...`) |
| `bb_tile(cx, cy)`, `bb_set_tile(cx, cy, t)` | the tile in a cell, put one there |
| `bb_fget(t)`, `bb_flags_at(x, y)` | a tile's flags (`FLAG_...`), the flags under a pixel |
| `bb_text(cx, cy, s, c)`, `bb_num(cx, cy, n, digits, c)`, `bb_cls(t, c)` | text and numbers in the font tiles |
| `bb_music(n)`, `bb_sfx(n)` | start a song (`SONG_...`, `BB_STOP`), play a pattern as a sound effect (`SFX_...`) |
| `bb_rnd()`, `bb_seed(s)` | random numbers |
| `bb_bitmap(ink, paper)`, `bb_textmode()` | the 320x200 bitmap, and back to tiles and text |
| `bb_pen(m)`, `bb_plot(x, y)`, `bb_pget(x, y)` | pixels, drawn with the pen: `BB_DRAW`, `BB_ERASE`, `BB_FLIP` (draw twice and it's gone), `BB_COPY` |
| `bb_ray(x, y, a, max)` | how far it is free from a pixel on a way, up to `max` |
| `bb_line`, `bb_rect`, `bb_fill`, `bb_circle`, `bb_disc` | shapes |
| `bb_ink(cx, cy, w, h, ink, paper)`, `bb_btext(cx, cy, s)` | the cells' colours; text in the bitmap |
| `bb_blit(x, y, src, wb, h)`, `bb_grab(...)` | copy a picture onto the bitmap a byte (8 pixels) at a time, with the pen; or the bitmap into memory |
| `bb_peek(addr)`, `bb_poke(addr, v)`, `bb_peekw`, `bb_pokew` | read and write the C64's memory and chips |
| `bb_colors(border, bg, mc1, mc2)` | the screen's colours |
| `bb_split(i, cy, ...)`, `bb_split_mc`, `bb_split_text`, `bb_splits_on(n)` | up to 20 bands down the screen, each with its own colours from row `cy` on; `_text` bands are plain hires |
| `bb_split_x(i, x)` | a band's own fine scroll |
| `bb_score(...)`, `bb_bscore(...)` | a number without leading zeros, as text or in the bitmap |
| `bb_sinr(a, r)`, `bb_cosr(a, r)` | the point at angle `a`, distance `r` |
| `bb_room_get(n, to)` | a room's tiles into memory, for a game that draws its levels itself |
| `bb_spr_load(img, ...)` | another picture (63 bytes) into a sprite image while the game runs |
| `bb_spr_turn(to, from, mirror)` | an image mirrored into another |
| `bb_picture(&at, multi)` | the next image of a sprite *Loaded while playing* (at first `at` is `{bb_pictures[PIC_...], 0}`), unpacked into `bb_picture_rows` for `bb_spr_load` |
| `bb_picture_edge(ink)` | a contour round the multicolour picture in `bb_picture_rows`, into the 63 bytes of an outline |
| `bb_tile_load(t, more, n)` | `n` of the tiles beyond the 256 (`MORE_...`) into tile `t` and on |

F1 in the Studio shows all of it with each call's description, read from
`bb.h`'s comments (`runtime/bb.h` is the reference). The asset names are in
`gen/assets.h`: a sprite named `bub walk` is `SPR_BUB_WALK`, with
`SPR_BUB_WALK_FLIP` after it if "also mirrored" is ticked (the C64 can't
mirror a sprite, so the Studio stores the mirror); a tile named `brick` is
`TILE_BRICK`, its flags `FLAG_SOLID`..., a room `ROOM_ROUND_1`, a song
`SONG_THEME`, a pattern `SFX_JUMP`.

**Memory.** The program has $0801-$BFFF (46 KB). The runtime keeps VIC bank 3
for the picture: the screen at $C000 (in bitmap mode, the cells' colours),
the 256 tiles at $C800, up to 64 sprite images at $D000 (in the RAM under the
I/O chips) and the 320x200 bitmap at $E000 (under the KERNAL ROM); the VIC
reads all of it. A game without a bitmap can load 128 sprite images more there
(64 to 191); one with more than 4 KB of pictures *Loaded while playing* has the
last 3.8 KB of them there, over the images from 132 on. A game that is short of
memory has the 1024 bytes of `BB_SPARE` as well (the C64's own text screen), for
the variables between `BB_SPARE_BEGIN` and `BB_SPARE_END`. The pixel code (`gen/bbpixel.c`, `gen/bbdraw.s`) comes with
a project only when its code calls a pixel function: a game of tiles and
sprites stays 4 KB smaller. So do the square root, the angle and long numbers (`gen/bbmath.c`), sine and cosine
(`gen/bbsin.s`), scrolling down (`gen/bbscroll.s`) and boxes that overlap (`gen/bboverlap.s`).
The tape behind **Keep my place** takes 768 bytes (`gen/bbtape.c`); `BB_TAPE(256);` in
the game's code is a shorter one.

**Pixels and blits.** In bitmap mode a plot costs a few hundred cycles; a blit
moves a byte, 8 pixels, for a few dozen. The **Pixels** example races them:
40 balls plotted take 386 frames, blitted 13. A blit's x is a multiple of 8,
so a thing that moves a pixel at a time keeps 8 copies of itself, each
shifted a pixel further: Pixels makes them by drawing a disc and grabbing it
(`bb_grab`), and moves its balls with the flip pen, which needs no saved
background. A raster interrupt at line 250 counts frames and plays the music;
the KERNAL's keyboard scan is off, so games read the joysticks.

## The asset files

All four are JSON, laid out to read and diff well (`project.js` `pretty()`):
pixel rows one per line, as text.

**sprites.json** - `{ "mc1", "mc2", "sprites": [...] }`. A sprite is
`{ "name", "multi", "color", "flip", "rows" }`: 21 rows of 24 hires pixels
(`.` see-through, `1` its colour) or 12 double-wide multicolour pixels (`1`
its colour, `2` and `3` the shared `mc1` and `mc2`).
A bigger figure has `"size": [across, down]` and as many more pixels;
`"outline"` holds the rows of its hires black layer; `"load": true` keeps it
out of the 64 images, and `"load": "more"` has it follow the one before without
a name of its own. Its images follow each other from `SPR_<NAME>` (or
`PIC_<NAME>` in `bb_pictures`, when loaded) on: the outline's, then the
drawing's, each left to right, top to bottom.

**tiles.json** - `{ "colors": { "border", "bg", "mc1", "mc2" }, "flags":
[8 names], "tiles": [256] }`. A tile is `{ "name", "multi", "color", "flags",
"rows" }`: 8 rows of 8 hires pixels (`.` background, `1` its colour) or 4
multicolour ones (`1` its colour, `2` `3` the shared ones). A multicolour
tile's own colour is 0-7: a C64 limit (the build warns otherwise). Tiles 0-63
are the font, in screen-code order (the Studio's own font: no Commodore ROM
is used); `null` is an empty slot. Tiles after the 256th are kept in the
program: `bb_more_tiles[MORE_<NAME>]` and `bb_more_color[MORE_<NAME>]`.

**map.json** - `{ "legend": { "#": 64, ... }, "rooms": [{ "name", "rows" }] }`:
each room is 25 rows of 40 characters, each character a tile through the
legend, like a level written by hand. The editor keeps the legend. With
`"props": [{ "name": "walls", "kind": "color" }]` (or `"number"`, `"song"`, `"text"`)
each room can have `"props": { "walls": 4 }`, in the code as `room_walls[]`.

**levels.md** - the levels as text, as blip-spec draws them (its FORMAT.md): a
table of signs and what they mean, and a `### name` with a drawing for each
level. A room with `"level": "<name>"` shows that drawing, laid over its own
`rows` from the cell that `"levels": { "x": 0, "y": 1 }` in map.json names. A
sign is the tile whose name is what it means (or `map` and that), else the
font's letter. `"version": "mine"` plays `levels-mine.md` instead.

**music.json** - see [Music](#music-and-sound-effects).

The build turns them into `gen/assets.c` (the sprite images, the character
set, tile colours and flags, the rooms packed) and `gen/music.s`.

**card.png** - 64×64 pixels in the C64's 16 colours. Any paint program can
change it too: another size is fitted, another colour becomes the nearest.

## The game card

Every project is a card in Projects. **Card** (or the ✎ on it there) is where
it is drawn: a pen, fill, lines and boxes in all 16 colours, and *see-through*
for an icon that isn't square. Click a sprite under **Stamp**, then on the
card, to put it there one, two or three times its size. **from the game**
takes a square of the running game's screen, **⇧ PNG** of any picture, and
**make one** starts from the project's first sprite, which is also what a
project without a card shows.

The card is the icon of the web page Share & export makes, and **⇩ PNG** saves it
at 512×512. On Linux and macOS it is the native game's window icon, and

    make -C docs/play/studio install-kubo      # uninstall-kubo takes it out again

puts the game among the desktop's applications with it.

## Music and sound effects

The MUSIC mode is a tracker for the SID's three voices.

- An **instrument** is a waveform (triangle, saw, pulse, noise), an envelope
  (attack, decay, sustain, release, 0-15 each), a pulse width and how fast it
  sweeps, a delayed vibrato, a chord (two semitone offsets played a frame each
  after the note: an arpeggio), a constant pitch slide, and "drum": a click of
  noise as the note starts.
- A **pattern** is up to 64 steps of `speed` frames (6 is 125 steps a
  minute). A step reads like a tracker's: `C-4 1 V04` is the note, the
  instrument (0-F) and an effect with its parameter in hex: `U` slide up, `D`
  slide down, `V` vibrato, `C` release after that many frames. `---` is
  nothing new, `===` releases the note.
- A **song** is rows of three patterns, one per voice (or a rest); a row
  lasts as long as its first voice's pattern. It loops back to the row marked
  ↻, or plays once.

The computer keyboard is a piano, as in most trackers: `Z S X D C V G B H N J
M ,` is an octave from C, `Q 2 W 3 E R 5 T 6 Y 7 U I` the one above; `1`
releases, Delete clears, Space plays the pattern, Enter the song.

**⇩ .sid** saves the music as a PSID file, each song a sub-tune, for any SID
player (sidplayfp, VLC, a real C64 with a SID player).

In the game, `bb_music(SONG_THEME)` plays a song and `bb_sfx(SFX_JUMP)` plays a
pattern once on the third voice, which it gives back to the song after.

What the editor plays is what the game plays: the game's player
(`runtime/bbsound.s`) and the music, assembled into a PSID file by the same
WebAssembly ca65 and played by breadbin's SID engine (reSID).

## The C64's limits, and making C fast

The C64 runs at 1 MHz: a frame is about 20,000 cycles, and cc65's C is
roughly ten times slower than hand-written assembly. Bubbler, with six
monsters, first ran at 17 frames a second; these got it to 50:

- **Static locals** (`-Cl`, on in the Studio and the Makefile): local
  variables at fixed addresses instead of on cc65's software stack. The one
  catch: a function can't call itself.
- **The busy calls in assembly**: `bb_spr`, `bb_flags_at`, `bb_overlap`,
  `bb_tile` and `bb_set_tile` are in `runtime/*.s`. Arguments on cc65's
  stack cost hundreds of cycles; these read them directly.
- **Fewer calls**: Bubbler checks touches with a macro (`NEAR` in `game.h`):
  two unsigned compares instead of a function with eight arguments.
- **Spread the work**: each monster thinks every other frame, half of them on
  odd frames, moving twice as far when it does.
- **Avoid signed shifts and 16-bit maths in loops**: `y >> 4` on an `int` is a
  call. Bubbler keeps a monster's height in pixels next to its height in
  16ths.
- `unsigned char` wherever a value fits in 0-255.

Other limits: 8 hardware sprites on the screen at once, 64 sprite images
(mirrors count),
256 tiles (64 of them the font), 3 SID voices (sound effects borrow the
third), 46 KB for code and data.

## How the Studio works

```
docs/play/studio/
  studio.js         the shell: projects, modes, saving, build and run, polling a folder
  vscode-bridge.js  the full editor's wire to the Studio (files, run, problems, go-to-line)
  phone-editor.js   CODE on a phone: a textarea in colours, C's keys, the files and errors
  api.js            bb.h read into the cheat sheet
  picker.js         Projects: every project as its card
  sprite-editor.js  tile-editor.js  map-editor.js  music-editor.js  card-editor.js
  pixels.js         paint canvas, tools, colours, undo, PNG in and out (shared by the pixel editors)
  variables.js      the Variables panel: globals from the linker's labels, sizes from cc65's assembly
  help.js           the cheat sheet
  storage.js        browser (IndexedDB), folder (File System Access), remembered folders
  project.js        the project's files, ordering, the asset files' JSON layout
  zip.js            zip export and import
  builder.js        the page's side of the build: codegen, the worker, ACME
  worker.js         builds off the page's thread
  toolchain.js      cc65, ca65 and ld65 in WebAssembly: build(files) -> PRG, diagnostics, memory, labels
  diagnostics.js    the tools' messages as editor markers (acme-diag.js for ACME)
  codegen.js        gen/: the runtime and the assets as C and assembly
  psid.js           the music as a PSID for the editor's sound
  export.js         Share & export: the web page (export/player.html)
  debugger.js       breakpoints and steps, through VirtualC64's RetroShell (debuginfo.js: lines to addresses)
  asmdebug.js       ACME's symbol list and report as the debugger's lines and the live values' variables
  tuning.js         the Tuning panel: knobs, the settings the code never changes
  graphs.js         a variable over time, under the C64
  tape.js           the joystick tape: Keep my place, ▷ replay
  boxes.js          the ▢ overlay: sprites' and bb_overlap's boxes
  lessons.js        the guided lessons
  sfx.js            made-up sound effects (🎲 in MUSIC)
  examples.js       the examples (and the ACME intros, fetched); resource.js: the Studio's own files
  tar.js            .tar.gz reading: the cc65 sysroot travels as one
  assets/           the formats: sprites.js tiles.js map.js music.js font.js palette.js card.js, image.js (PNG import), png.js
  runtime/          bb.h bb.c bbfast.s bbirq.s bbsound.s: what every game links; bbpixel.c bbdraw.s: the pixels; bbmath.c: square root, angle, long numbers; bbsin.s, bbscroll.s, bboverlap.s: sine, scrolling, boxes that overlap; bbtape.c: the joystick's record; bbpop.h: points that rise; bbgame.h: the score, lives, best score and PRESS FIRE of most games; ai/: a release of blip-ai, unaltered (there: make give)
  examples/         the example projects (their gen/ and lists: tools/studio/make-examples.mjs)
  cc65/             cc65.wasm, ca65.wasm, ld65.wasm and the sysroot (built by tools/studio/cc65.sh)
```

**Building.** `builder.build(files)` runs `codegen.generate()` on the page (the
runtime files and `gen/assets.c`, `gen/assets.h`, `gen/music.s`), then sends
the sources to `worker.js`, which runs `toolchain.js`: cc65 on each `.c`,
ca65 on each `.s`, ld65 with the C64 library. Each tool is an Emscripten
module, instantiated fresh for every call (they keep global state) from a
compiled `WebAssembly.Module` kept for the session; the sysroot (headers, the
library, the linker config: 510 KB gzipped) is unpacked once into each
instance's file system.

**Running.** The first Run starts vc64web in a frame (`../emu.js`, about 7
seconds with breadbin's patched Open ROMs KERNAL). After that, Run resets the
C64, waits for READY, pokes the PRG into RAM, sets BASIC's end-of-program
pointers and types RUN: about a second and a half (`emu.js` `reload()`).

**Saving.** `storage.js` has two stores with the same three methods (`read`,
`write`, `remove`): `BrowserStore` (IndexedDB) and `FolderStore` (a
`FileSystemDirectoryHandle`). The Studio writes changed files 400 ms after the
last edit. `FolderStore.changes()` compares each file's `lastModified` with
what it last read or wrote, which is how edits from outside come in.

## Building and testing the Studio

```sh
make studio              # cc65 to WebAssembly (needs gcc, make, emcc) and the test tools (Node)
make web acme            # breadbin's engine and ACME, which the Studio uses too
make serve-web           # all of it, served on :8064
make examples            # after a change in docs/play/studio/examples/*/assets or src: gen/ and the file lists
```

`tools/studio/cc65.sh` pins the cc65 commit, builds the native tools and the
C64 library (without debug info), compiles cc65, ca65 and ld65 with emcc, and
packs the sysroot. The outputs, like breadbin's other WebAssembly, are not in
git: the Pages workflow builds them.

An example is its C in `docs/play/studio/examples/<id>/src` and its assets in
`assets/`, which are the editors' own files and have no other source: open
the folder in the Studio (Projects → Open folder), change what you like, save,
and run `make examples`, which writes what follows from them (`gen/`, the file
lists).

Tests (`node --test`, in `tools/studio`):

```sh
make test-studio          # unit and build tests: ~100 checks, a few seconds
make test-studio-browser  # the Studio and the games in headless Chromium (CHROME=...)
```

- `test/unit/` - the formats (sprites, tiles, font, rooms, music notation),
  zip, diagnostics, the project layout, codegen, bb.h's help, paint tools and
  undo, and `FolderStore` against an in-memory stand-in for the File System
  Access API.
- `test/build/` - the WebAssembly toolchain (builds, errors at the right
  lines, C and assembly together); the SID player, frame by frame on
  breadbin's SID engine (frequencies, envelopes, slides, vibrato, arpeggios,
  drums, sound effects, previews; needs `make web`); every example builds
  without a warning, and its Makefile builds the same program with a native
  cc65 (when there is one: `target/cc65/bin`, or `CC65_BIN`).
- `test/browser/` - the Studio in Chromium: the editor's colours, errors,
  completion; painting sprites, tiles and rooms; the tracker's keyboard and
  playback; saving to a folder (the origin-private file system stands in for
  a picked folder), edits from outside, zip export and import; every example
  building in the worker. `game.test.mjs` plays the games on vc64web: Bubbler
  runs, jumps and blows bubbles, Bouncer serves, and Run after an edit reloads
  the running C64. It skips when vc64web can't be reached. `vscode.test.mjs`:
  the full editor (an edit reaches the Studio, Ctrl+Enter runs, the keyboard
  layout); skipped when it isn't built. `phone.test.mjs`: every page of every
  mode at four phone sizes (nothing off the screen, keys big enough), then
  typing, drawing, a note, an error and Run with a finger.
- `test/browser/`, breadbin's player site (`openSite` in `harness.mjs` cuts
  the network but for the test server; games, disks and tunes are made byte by
  byte in `fixtures.mjs`, no one else's software): `site` (boot, tabs and
  addresses, Back, search, widths from a phone's to a desktop's, the shelves,
  a missing list), `player` (fullscreen start, every button of the bar, the
  C64 running the downloaded program, two disks, Try again, Esc, the phone's
  pad, a gamepad), `tunes` (play, pause, stop, songs, skip, radio, share, the
  visualiser), `settings` (every control kept, the cache, a wrong ROM, the
  credits), `links` (Studio game links old and new, broken links, toasts, a
  slow line, demos on a phone) and `a11y` (names, alt texts, the keyboard's
  path with a visible focus, dialogs and the focus).
