# Breadbin

**A Commodore 64 in a browser tab.** Play its games, hack them, hear the SID
greats, or make your own. Nothing to install, no Commodore ROMs needed.

### [▶ Play now](https://jacobandresen.github.io/breadbin/play/)

[![The Games shelf: fourteen games, each with its card and a Hack button](docs/images/shots/shelf.png)](https://jacobandresen.github.io/breadbin/play/)

Named after the case that sat on a million bedroom desks, Breadbin looks the
way a C64 draws: the light blue border round the blue screen, its 8x8 type,
every picture in its 16 colours. Type anywhere and it searches.

## Play

**14 games** of breadbin's own, Bubbler to Coast. Click a card to
play; **Hack** opens the game's source in the Studio, and your changes stay yours.
**134 demos** (130 playtested and passing), from 1980s intros to 2020s one-filers and trackmos like
Edge of Disgrace, Comaland 100% and Unboxed, running on a free 1541 DOS — grouped
by rating, decade, format, demoparty and scene group. Click a card and it starts, or
click a picture below.

[![The Demos shelf: handpicked greats and trackmos on the free 1541](docs/images/shots/demos.png)](https://jacobandresen.github.io/breadbin/play/#demos)

A game starts full screen. On a phone the player grows an arcade stick and a
big red button.

**🔧 Tools** opens a drawer beside the C64, the way an Action Replay cartridge
did it:
- a **cheat finder**: start a search, lose a life, press *Went down*, and
  after a few rounds you are left with the address of the lives;
- a **trainer**: *freeze* holds that byte at its value, and *who writes?*
  lists the code that changes it, so you can *patch out* that code with NOPs;
- a **monitor**: memory as hex or code, Pause, one-instruction Step,
  breakpoints at addresses, and the CPU's registers.

[![Bubbler, made in the Studio, in landscape on a phone between the stick and the fire button](docs/images/shots/phone.png)](https://jacobandresen.github.io/breadbin/play/#studio)

## Listen

**834 SID tunes** on shelves: the game classics by Hubbard, Galway, Daglish,
Hülsbeck, Follin and friends, and CSDb's top rated scene music. Each one
playtested in breadbin's own SID player.

**✦ Demo** turns the Tunes tab into a demo that follows the music, full screen
and on Radio: it hears the beat in the SID's notes and drums, and cuts on the
phrase between 22 effects, most a salute to a top demo on CSDb (Next Level,
The Lab, Coma Light 13, Edge of Disgrace, Mojo, 13:37, The Hat, The Violators,
Breadbin of Horror, Codeboys & Endians, Comaland, Deus Ex Machina), with vector
bobs, and an end part where the credits roll, Zoner3d's portrait turned meme
gif, unicorns dragging a sled of servers through the snow, a voxel landscape flight
for Future Crew's Second Reality, two photos pixelised on the beat
(orange juice is cool; beer is better), and a modern VS Code that warps back
into a 1985 C64 assembler, which types the border-raster loop and runs it,
and the Earth: a globe that dives into Copenhagen, unrolls into WGS 84 and
warps into Web Mercator (Tissot's circles, Greenland as big as Africa), then
dives home and pulls back out of a 1702 monitor on a breadbin.
Demo mode was released at the Septima offices in Copenhagen, late 2026. Share it
as [#tunes/demo](https://jacobandresen.github.io/breadbin/play/#tunes/demo).

[![The Tunes tab: the all-time greats and the SID player](docs/images/shots/tunes.png)](https://jacobandresen.github.io/breadbin/play/#tunes)

## Make

The **Studio** tab is Breadbin Studio, a game studio for the C64. Write C, paint sprites and
tiles, lay out rooms, compose for the SID, and press **▶ Run**: the game
starts on the C64 beside the code, built in a third of a second.

[![The Studio: Bubbler's C in the code editor, the game running beside it](docs/images/shots/studio.png)](https://jacobandresen.github.io/breadbin/play/#studio)

| | |
|:---:|:---:|
| [![Painting a multicolour sprite](docs/images/shots/studio-sprites.png)](https://jacobandresen.github.io/breadbin/play/#studio) | [![The tile set, with flags for the code](docs/images/shots/studio-tiles.png)](https://jacobandresen.github.io/breadbin/play/#studio) |
| *Sprites* | *Tiles* |
| [![A round of Bubbler in the map editor](docs/images/shots/studio-map.png)](https://jacobandresen.github.io/breadbin/play/#studio) | [![The SID tracker](docs/images/shots/studio-music.png)](https://jacobandresen.github.io/breadbin/play/#studio) |
| *Rooms* | *Music* |

- **Real tools**: the cc65 C compiler, compiled to WebAssembly.
- **Your disk**: work in a folder, edit in your own editor, commit to git; a
  native `make` builds the same program, byte for byte.
- **All 14 Blip games ready to play and hack**: Bubbler, Bouncer, Rally,
  Serpent, Adder, Defender, Meteors, Kubo, Warlock, Raider, Rounds, Orbit,
  Brawler and Coast — at 50 frames a second, with local 2-player support where
  it fits — plus **Pixels**, a tour of lines, circles and blits.
- **Peek, poke and pixels**: a 320x200 bitmap with blits thirty times faster
  than plotting.
- **Tune it while it plays**: sliders under the C64 change the game's
  settings while it runs.
- **On a phone too**: code and game take turns on the screen, and the
  editors' canvases fit a finger.
- **The code editor is VS Code for the Web**, from
  [breadbin's fork](https://github.com/jacobandresen/vscode) (Code - OSS, MIT;
  `make vscode` downloads its prebuilt release), in the Classic colours, with a
  Danish keyboard by default: Ctrl+Enter runs the game beside it, the build's
  errors show as squiggles.
- **Share** a link with the whole game inside it, or **export** it: a web page
  that plays offline in any browser, with breadbin's own small C64 inside.

The [Studio guide](tools/studio/README.md) has a first tutorial, the runtime
and how it all works.

## Share

Every game, demo and tune has a **Share** link that starts it for whoever
opens it: the phone's share sheet, or copied on a computer.

## Playtested, honestly

A robot plays everything before you do. `tools/playtest` runs each title in
headless Chromium and checks that demos move and make sound, and tunes stay
audible. Anything not yet passing stays on the shelf with a **WIP** badge and the reason. The Studio has
its own tests, from the SID player's registers to robots playing its games,
and browser tests for the whole site (`make test-studio`,
`make test-studio-browser`).

```sh
make serve-web &               # build everything, serve docs/ on :8064
cd tools/playtest && npm install
node playtest.mjs demos        # also: tunes; --ids <substring> to filter
node playtest.mjs write        # results.json -> docs/play/verified.json
node links.mjs                 # every Share link starts what it names
```

`make serve-web` needs Rust's `wasm32-unknown-unknown` target, emscripten and
Node. See [`tools/playtest`](tools/playtest/README.md) for how a pass is decided.

## How it works

- **Emulator**: [vc64web](https://vc64web.github.io/) (VirtualC64 in
  WebAssembly; breadbin serves a pinned copy, `make vc64web`) on the free [MEGA65 Open ROMs](https://github.com/MEGA65/open-roms).
  Own the Commodore ROMs? Add them under Settings; they stay in your browser.
- **Disks**: a virtual drive answers the KERNAL's LOAD straight from the D64.
  Trackmos, whose loaders run code in the drive, get an emulated 1541 with
  [Pascual DOS](https://github.com/Pascual-Candel-Palazon/Pascual_DOS-1541)
  and breadbin's patch for fast loaders (`tools/drive`).
- **Engine**: the virtual drive, disk images, visualisers and SID player (reSID
  on a small cycle-counted C64) are Rust compiled to WebAssembly
  (`crates/breadbin`). JavaScript (`docs/play`) does the page.
- **Studio**: cc65, ca65 and ld65 built to WebAssembly (`tools/studio`),
  VS Code for the Web (`tools/vscode.sh`, `docs/play/code`), and a small C64 runtime with a SID player
  (`docs/play/studio/runtime`).
- **Look**: `docs/play/themes/classic.css`; its type is built from a free C64
  font by `tools/pxlfont.py`.
- **Data**: the games are built from their source here at every deploy
  (`make games`). Demos and tunes are not bundled: they load from the Internet
  Archive and its copy of HVSC 79. The only ROM breadbin ships is its own build of the free
  1541 DOS.
- **CSDb**: tune details go through a relay
  ([r.jina.ai](https://jina.ai/reader/) by default, or your own:
  `docs/play/relay/worker.js` is a Cloudflare Worker for it).

## Credits

Breadbin runs on free software, each under its own licence:

- [vc64web](https://github.com/vc64web/virtualc64web) by mithrendal, on
  [VirtualC64](https://github.com/dirkwhoffmann/virtualc64) by Dirk W. Hoffmann:
  the emulator (GPL-3.0), served by breadbin at a pinned commit of its site.
- [MEGA65 Open ROMs](https://github.com/MEGA65/open-roms): the free KERNAL,
  BASIC and character set (LGPL-3.0), patched in the browser
  (`crates/breadbin/src/rom.rs`).
- [Pascual DOS](https://github.com/Pascual-Candel-Palazon/Pascual_DOS-1541) by
  Pascual Candel Palazón: the free 1541 DOS (MIT), with breadbin's patch.
- [resid-rs](https://github.com/digitalstreamio/resid-rs), the Rust port of
  Dag Lem's reSID: the SID (GPL-3.0).
- The [PXL font](https://github.com/MEGA65/open-roms) by Retrofan, from the
  MEGA65 Open ROMs: the Classic look's type (LGPL-3.0).
- [Exomizer](https://bitbucket.org/magli143/exomizer) by Magnus Lind: its
  decruncher, ported to Rust for EasySplit files (zlib-style licence).
- [EasyFlash](https://skoe.de/easyflash/) by Thomas Giesel: the cartridge and
  EasySplit formats.
- [cc65](https://cc65.github.io/): the C compiler, assembler, linker and C64
  library of the Studio (zlib licence).
- [ACME](https://github.com/meonwax/acme) by Marco Baye: the Studio's assembler
  for the classic intros (GPL-2.0).
- [VS Code](https://github.com/microsoft/vscode) (Code - OSS) by Microsoft: the
  code editor (MIT), as [breadbin's fork](https://github.com/jacobandresen/vscode).
- [blip-spec](https://github.com/jacobandresen/blip-spec): the rules of the
  Blip games, which the C64 versions are tested against, game by game.
- [blip-deck](https://github.com/jacobandresen/blip-deck): the touch pad's
  arcade stick and FIRE button (MIT), loaded from jsDelivr at a pinned tag.
- [Noto Emoji](https://fonts.google.com/noto/specimen/Noto+Emoji) from Google
  Fonts: the emoji (SIL Open Font License).

The demos and music are the work of their coders, musicians and graphicians,
credited on every card from the scene's own records: the
[Internet Archive](https://archive.org/details/softwarelibrary_c64),
[CSDb](https://csdb.dk/) and the
[High Voltage SID Collection](https://www.hvsc.de/).
Thanks to everyone who keeps the C64 preserved.
