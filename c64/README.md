# Native C64 & Linux Builds (`./c64`)

All 14 Blip Arcade games live here as standalone C projects sharing the
`runtime/` library (`bb.h`, `bb.c`, `bbfast.s`, `bbirq.s`, `bbsound.s`,
`bbpixel.c`, `bbdraw.s`, and the native Linux SDL2 backend `bb_linux.c`).

They compile directly on the command line — no Breadbin Studio required — to
either real **Commodore 64 `.prg`** binaries (via `cc65`) or **native Linux
executables** (via `gcc` + `SDL2`, with no C64 emulator).

## Build for Commodore 64 (`.prg`)

```sh
make -C c64                 # build all 14 games -> c64/games/<name>/game.prg
make -C c64 bubbler         # build a single game
x64sc c64/games/bubbler/game.prg   # run in VICE or on real C64 hardware
```

Uses `cl65` from your `PATH`, or falls back to `../target/cc65/bin/cl65`.

## Build & Play Natively on Linux (No Emulator!)

```sh
make -C c64 linux           # compile all 14 games natively with gcc + SDL2
make -C c64 run-coast       # build and launch Coast natively on Linux
make -C c64 test-linux      # headless 90-frame smoke test of all 14 games
```

### Linux Controls (1P & Local 2P)

| Action | Player 1 (C64 Port 2) | Player 2 (C64 Port 1) |
|---|---|---|
| Move | Arrow keys | `W` `A` `S` `D` |
| Fire | `Space` / `Enter` / `Right Shift` | `F` / `Q` / `Left Shift` |
| Quit | `Esc` or close window | |

## Automated C64 Playtesting

```sh
make -C c64 playtest        # playtest all 14 C64 .prg binaries on breadbin.wasm
```

Inspired by Blip's `fun_report.mjs`, `c64/playtest.mjs` boots every `.prg` on
Breadbin's cycle-accurate PAL 6502 + VIC-II + reSID emulator and checks boot,
title-to-play transition, active-vs-idle control responsiveness, live frame
motion, simultaneous C64 colour count, audible SID output, and local 2-player
Port 1 controls.

## The games' rules

```sh
make -C c64 rules           # every game that is connected to its spec; or one: make -C c64 rules-kubo
```

What each game does is written in `<game>.spec` in the `blip-spec` repository, which Blip's Rust games are held to as well.
Check it out beside this repository, or set `BLIP_SPEC` to where it is. `games/<game>/test/rules.c` connects a spec's
words to the C code, which is compiled for this computer and plays every rule.

## How far the graphics are from Blip's

```sh
make -C c64 graphics        # all games; or: python3 c64/graphics.py kubo raider
```

`c64/graphics.py` plays each game in Blip and on the C64, photographs both ten times and scores the distance: 0 is the
best a C64 could show of Blip's pictures, 100 is a black screen. The score is the mean of four parts: colour, layout,
detail and fill. It also says which colours are missing or too many, and `target/graphics/<game>.png` shows where the
pictures differ. The two games are not at the same moment when photographed, so a few points either way mean nothing;
look at the sheet before believing a number. Needs numpy, Pillow, `xvfb-run` and a built Blip (`BLIP=` says where).

## C64 Hardware Tricks & Credits

All 14 games target stock **Commodore 64 (MOS 6510 @ 0.985 MHz PAL, VIC-II 6569,
SID 6581/8580)** hardware using classic 1980s game & demoscene techniques
(credited to the C64 community, [C64-Wiki](https://www.c64-wiki.com/), and
[Codebase64](https://codebase64.org/)):

| Trick | Where | What it achieves |
|---|---|---|
| **VIC-II `$D012` Raster Splits** | `runtime/bbirq.s`, Coast, Brawler, Raider, Rounds, Defender, Kubo, Serpent, Rally | Chains up to 8 raster IRQs per frame (~28 cycles each) to change `$D021`/`$D020` mid-frame for OutRun sunset skies, harbour backdrops, and HUD bars. |
| **Self-Modifying Code (SMC)** | `runtime/bbfast.s` (`bb_scroll_down`) | Patches `LDA abs,X` / `STA abs,X` operands directly in RAM (~30% faster than indirect `(zp),Y` for full-screen scrolling). |
| **Charset Animation** | `runtime/bbfast.s` (`bb_char_scroll_down`, `bb_char_scroll_left`), Raider, Rounds, Coast, Brawler | Rotates an 8-byte tile definition in Charset RAM (`$C800 + t*8`) in ~65–90 cycles, smoothly animating every copy of that tile on screen at 50 fps. |
| **RLE Charset & Room Compression** | `codegen.js`, `runtime/bb.c` (`unpack_rle`) | Run-length encodes the 2 KB charset and all 40×25 rooms (`$FF, count, value`), shrinking every `.prg` binary by ~1.2 KB of C64 RAM. |
| **Lookup-Table (LUT) Math** | `runtime/bbfast.s` (`bb_sin`/`bb_cos`), Orbit (`sq[]`), Adder, Meteors, Coast | 16-cycle 256-byte signed trig LUT and square LUTs eliminate slow 16-bit 6502 multiplies in hot loops. |
| **320×200 Hires Bitmap + Per-Cell Ink & `BB_FLIP` Blits** | `runtime/bbdraw.s`, Adder, Meteors, Orbit | Full 320×200 hires sharpness with per-8×8-cell 16-colour ink (`BB_SCREEN`) and XOR `BB_FLIP` blits (~30× faster than plotting) for 12 splitting rocks and 6 coloured viper trails. |
| **Hardware 2× Sprite Scaling** | `runtime/bbfast.s` (`bb_spr_size`), Brawler, Coast, Rally, Defender, Raider | VIC-II `$D01D`/`$D017` double-width/height scaling yields 48×42 fighters and bosses at zero extra sprite slots. |
| **Direct Screen/Colour RAM Rendering** | Coast (`draw_road`), Adder, Orbit | Bypasses C call overhead to write 14-row pseudo-3D curving roads (blue sea left, green grass right) directly into `$C000`/`$D800` at 50 fps. |
| **Mixed Hires / Multicolour Char Mode** | Serpent, Warlock, Rounds, Defender, Kubo | Combines 4-colour shaded multicolour terrain tiles with razor-sharp 8×8 hires text/details on the same screen. |

Game designs, levels, and musical themes are adapted from [Blip Arcade](https://github.com/jacobandresen/blip).
Built with [cc65](https://cc65.github.io/) for C64 and [SDL2](https://www.libsdl.org/) for native Linux.
