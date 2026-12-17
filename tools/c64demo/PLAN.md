# C64 Demo mode: the Tunes demo on the real (emulated) C64

Branch: `c64-demo` (local only, never pushed without an explicit ask).
Goal: every playable PSID tune in the Tunes tab gets a real C64 demo: a 6502
program with the tune inside, run in vc64web, music on the emulator's SID.
"Make it as good as you can"; iterate until the user says stop.

## Architecture

1. **Analyse** (browser, Rust engine `sid.rs`): run init + N minutes of play
   calls without synthesis; record per frame: gate-on onsets per voice, master
   volume, play-routine cycles; the CIA play period after init; and the RAM
   pages the tune touches (reads/writes/executes) => a used-page map.
   Export: `bb_sid_analyse`.
2. **Direct** (JS): tempo tracking from onsets -> beat list, phrase cuts -> a
   compact timeline (scene cuts, beats, per-voice onset events, delta coded).
3. **Plan memory** (JS): free pages = 64K minus tune load range, touched pages,
   I/O, ZP/stack. Choose VIC bank + screen/charset/sprite pages and a code
   region; pass them to ACME as -D symbols. Pick ZP vars the tune doesn't use.
4. **Assemble** (ACME wasm, `docs/play/acme.mjs`): `docs/play/c64demo/*.asm`
   assembled as plain segments.
5. **Link** (JS): BASIC SYS stub at $0801 + a zero-page copier: moves the payload
   to the top of RAM, then copies blocks (sorted by destination) into place
   ($01=$34), then jumps to the demo. Layout proven safe by simulation in JS.
6. **Run**: `launch('tune', {bytes, name})` (emulator.js); music = vc64web's SID.

## C64 side (6502, ACME)
- $01=$35, own IRQ at $FFFE (or $0314 when the tune sits in $E000+).
- Frame-speed tunes: play called from a raster IRQ in the lower border at a
  line chosen from the measured play time. CIA tunes: CIA2 timer NMI at the
  tune's own period.
- Parts sequenced by the baked timeline, cut on phrase downbeats; beat flashes.
- Effects (C64-native homages to the browser demo's scenes): raster bars,
  DYCP scroller, smooth 1x1 scroller, big-char logo, starfield, char plasma,
  tech-tech, Kefrens bars, FLD bounce, sprite bobs/multiplexer, open borders,
  VU meters from onsets, dot sphere/vector dots (precomputed), credits.

## Testing
- Dev loop: native `acme` + VICE x64sc with ONLY the MEGA65 Open ROMs
  (`-directory` pointing at a dir holding just those; no drive ROM) for fast
  screenshots. Never Commodore ROMs.
- Browser test (tools/studio/test/browser): build for breadbin's own fixture
  PSID, run in vc64web, check the screen changes and the SID gets written.
- Unit tests: linker simulation, memory planner, timeline.

## Status / log
- 2026-12-15 16:52 UTC: plan written; branch created.
- 17:05 UTC: pipeline works end to end. `bb_sid_analyse` (sid.rs, tested),
  analyse.js, build.js (plan + ACME + link), link.js, stub.asm (ZP copier),
  demo.asm v1 (titles, VU meters from the note events, 1x1 scroller, music by
  raster IRQ or CIA2 NMI). 11 HVSC dev tunes all build; Commando runs in
  vc64web with music. Dev tools: tools/c64demo/shot.mjs (screenshots),
  probe.mjs (sample memory). Sources are .asm (the Read tool takes .a for binary).
- 17:40 UTC: raster bars fixed (the per-line loop must stay short: colours are
  worked out into coltab once a frame; the loop only loads and stores).
  Copper bars: 5 gradient bars on sine paths. "▶ On C64" button in the Tunes
  tab (tunes.js onC64 -> c64demo/index.js demoFor -> emulator launch('tune')):
  works end to end (tools/c64demo/e2e.mjs; ~5 s from click to demo).
  Unit tests: tools/studio/test/unit/c64demo.test.mjs (6 pass).

- 17:46 UTC: tried Enter Planet Dust (4x multispeed, NMI), Times of Lore (CIA),
  Sanxion ($E000 charset), Parallax: all start. Notes now gathered per frame
  for CIA/multispeed tunes (perFrame). PROBLEM: Enter Planet Dust shows no bars
  (NMI play every 4913 cycles: check the IRQ chain survives NMIs). Parallax VUs
  stay flat at 8 s (check notes; probe $D41B/$D41C to prove the SID plays).

- 17:47 UTC: probe shows the frame counter only ~10 after 6 s in every demo:
  headless Chromium runs vc64web far below 50 fps in the dev scripts (rAF
  throttling?). Next: launch with --disable-background-timer-throttling
  --disable-renderer-backgrounding --disable-backgrounding-occluded-windows,
  measure fps, then re-judge Enter Planet Dust / Parallax.

- 18:30 UTC: full speed in dev (browser.mjs flags: 50 fps). Bars indexed by
  raster line with the next colour preloaded: clean edges, NMI-proof (an NMI
  blacks out the lines it takes). Parallax was fine (sparse intro).
  Built every SID in tools/playtest/cache: 841 / 1179 ok; 250 PSIDs without a
  play routine and 86 RSIDs (own interrupts), 1 too big, 1 whole zero page.
  The button is disabled (with a reason) for own-interrupt tunes.

- 19:16 UTC: parts system + plasma; fixed a beat bug (an anonymous "+" label
  added between a branch and its target ran the flash code every frame: use
  named labels in irq code). Note: vc64web in headless Chromium sometimes
  stays at READY (no RUN typed): rerun before suspecting the demo.

- 20:09 UTC (user: "more varied, more scenes, I like the unicorns"): five
  parts now. 2 = the unicorn sled (sprites.js: the browser demo's unicorn as
  a hires body + rainbow mane sprite, a multicolour sled of servers with LEDs
  on the beat, the moon; aurora in the raster colours, twinkling stars,
  snow, black hills on a glowing horizon); 3 = deep space (3-layer pixel
  starfield through chars 64-71, a snake of 8 shaded balls on a Lissajous
  figure-eight, kicked by the beat); 4 = big scroller (title and composer in
  8x8-block letters, a rainbow down the rows, white on the beat). Director:
  order(title/author) shuffles parts 0,1,3,4 per tune with the unicorns
  every third (order.asm). Coverage 838/1179: Katakis, R-Type and
  sid-255873 lost room to the bigger code (31-39 pages).

- 20:48 UTC: code room won back: one sine table for all (psine, bary,
  ballx/y derived), an 8-byte rainbow; the notes and the sprite shapes are
  linked as blocks of their own (the notes go in any free gap: the code
  needs one run less). Coverage 841/1179 again (R-Type, Katakis, Last
  Ninja 2 fit now; sid-255873 (18 pages) and Bionic Commando (whole zero
  page) don't). Accents folded in screenCodes (Hülsbeck). The big scroller
  gets a unicorn + sled trotting under the letters (uni_y, walk, team
  shared with part 2). EEEEEEE glitch not seen in today's part-0 shots.

- 21:35 UTC (user: "use a mix of C and asm"): scenes can be C now, with the
  Hack tab's cc65 (docs/play/studio/cc65, Toolchain.build gained a `config`
  option: an ld65 layout of the caller's own). scenes.c (+ demo.h, cstart.s:
  jump table at CSCENES, BSS zeroed, a 128-byte C stack, no KERNAL crt0) is
  linked as its own block where the planner finds room; its 26 zp bytes in
  a zp run of their own. demo.asm keeps the IRQs, raster, music. First C
  part: 5, the unicorn stampede (4 double-size unicorns over a sunset
  meadow, leaping on the beat). Lesson: 8 sprites on a line steal the
  raster loop's cycles: keep coltab one colour where sprites run. When the
  C block or its zp doesn't fit (Wizball), the demo goes without it
  (HAVE_C=0, part 5 left out of the order). Page build with cc65 in e2e:
  8.5 s for Commando.

- 22:15 UTC: build() retries without the C scenes when the whole is too
  big for one program (Last Ninja 2). Second C part: 6, the rainbow bridge
  (a six-band arc in characters, worked out once with squares added up;
  colours roll on each beat; three unicorns walk up over it; stars, moon).
  Order: [a, b, 2, c, d, 2, e, f, 2] over parts 0,1,3,4,5,6.

- 23:48 UTC: frame budget measured: demo.asm counts `missed` (the IRQ
  counts ticks up; more than one waiting = the part fell behind). Commando,
  ~100 frames a sample: bars/sled/space/big 0, stampede/bridge 1 (set-up
  only), plasma ~10 -> 0 (ycur folded into the table address, self-
  modified: ldy/lda/sta a cell), flight ~37 -> 0 (10 moving rows, not
  15; pointers stepped, no * 40: a multiply is a call in cc65).
  Lessons for C scenes: no * or % in per-frame loops; spread big repaints
  over frames; memmove (asm) for block moves.

  With a multispeed tune (Enter Planet Dust, play in NMIs): bridge/flight
  0 after set-up, plasma ~9 per 100 frames (a slight stutter).

- 00:31 UTC: part 8, a DYCP scroller (asm): 40 two-character columns
  (chars 176-255: the reversed glyphs nobody uses), a 16-byte strip each,
  cleared and the letter drawn at its height every frame; the work waits
  for the beam to pass the rows (else the VIC shows half-drawn strips:
  first try showed only the right columns). Lesson: x*2 ORA 176 is not an
  add. Order: asm parts 0,1,3,4,8 + C parts 5,6,7, the sled every third.

- 01:13 UTC: part 9, the unicorn carousel (C): four unicorns round a pole
  under a striped canopy, sorted by depth each frame (nearest = sprites
  0-1); front: double size, facing right, over the pole; back: small,
  facing left (mirrored shapes 7-10 in sprites.js), behind it ($d01b).
  C gets demo.asm's sine (SINE define). 10 parts: asm 0,1,2,3,4,8; C 5,6,7,9.

- 01:55 UTC: tech-tech on the big scroller (irq_bars with barson = 2: the
  same per-line loop storing $d016 instead of $d021, coltab a sine of fine
  scrolls). Part 10, unicorns in space (C): three unicorns on Lissajous
  loops, facing the way they drift, over deep space's starfield, which C
  calls in demo.asm (stars_init/stars_frame via STARS_INIT/STARS_FRAME
  defines: a mix both ways). 11 parts: asm 0,1,2,3,4,8; C 5,6,7,9,10.

- 02:45 UTC: the bridge's arc kept as mirrored spans per row and band
  (180 bytes) instead of a cell list (1080): C block 7.9 KB -> 6.8 KB;
  tunes without C 11 -> 9 (coverage 841). Of the 9: 5 lack zero page (the
  biggest free zp run 38-52: the demo's 32 + cc65's 26 need two runs), 4
  lack memory (Last Ninja 2, R-Type, Tour de Force, Rubicon).

- 04:56 UTC: part 11, Kefrens bars (asm): each middle row draws a shaded
  3-column bar (two sines, a small step a row) into xbuf, never cleared on
  the way down: the staircase. Colours from the palette ramp, edges from
  kdark. 12 parts: asm 0,1,2,3,4,8,11; C 5,6,7,9,10. No missed frames.

- 05:41 UTC: part 12, the hurdle race (C): a unicorn leaps rainbow
  hurdles that come in on the beat; meadow and hurdles scroll smoothly
  (barson = 2 with coltab one $d016 value, 38 columns; memmove a column each
  8 pixels). 13 parts: asm 0,1,2,3,4,8,11; C 5,6,7,9,10,12. No missed frames.

- 06:31 UTC: Kefrens without black holes (black -> dark grey, dark edges
  keep their colour). Coverage with the hurdle race: 841 ok, 6 without C
  (was 4: the C block grew ~1 KB). Next: trim the C block again.

- 06:47 UTC (user: "make it obvious that they are pulling servers"): the
  sled is a rack of six 1U servers (faceplates, drive slots, LEDs) and a
  storage shelf, its LEDs blinking (a second shape, SPR_SLED_B, every 8
  frames); traces from the rack's foot run unbroken into the unicorn's flank
  (sled 34 px behind, the unicorn's sprite in front); the runners on the
  hooves' line; the caption "unicorns hauling servers to the cloud" in the
  snow's last row.

- 2026-12-16 18:35 UTC (user: "a Hack button per demo, hack it there, C and
  asm"): Tunes has ✎ Hack beside ▶ On C64: the tune's demo as a Studio
  project (lang "c64demo": src/*.asm/.c/.h/.s, pics/*.pic, tune.sid,
  project.json with title/author/text/song/first), opened in the Hack tab and
  run there; the Studio's builder builds it with c64demo/build.js; ACME and
  cc65 errors land on their files and lines (tools/c64demo/hack-e2e.mjs).

- 18:55 UTC (user: "make them look real, Copenhagen scenes, Zoner3d putting
  on sunglasses"): pictures. tools/c64demo/pics.mjs paints Nyhavn at sunset
  (houses, Christiansborg, Vor Frelsers' spiral, the Marble Church, harbour
  reflections) and takes Zoner3d's portrait from zoner3d.bin; converts to
  multicolour bitmaps (per cell the best three colours, per line its own
  background: $D021 changed by irq_pix each line, so skies get gradients),
  packs them (a tiny LZ; demo.asm unpack). Bitmap rows 0-22, text from the
  scroller's row (the last picture line in an invalid mode: black, so the
  switch is clean). The planner puts an 8 KB bitmap in the VIC's bank when
  there is room (else no pictures; when too big, pictures go before C).
  Part 13 Copenhagen: READY, LOAD"COPENHAGEN",8,1 typed, SEARCHING, LOADING
  with loader stripes (the bitmap unpacks behind a blank screen), READY, RUN,
  the picture: gulls (sprites), the harbour's lines glinting. Part 14
  Zoner3d: the portrait between copper bars, "ZONER3D" in big outlined
  letters, the pixel shades drop onto the glasses on the third beat (flash),
  then a meme's two captions (one of five per tune). Two phrases each
  (partlen). Lessons: a BIT-skip ($2c) only swallows a 2-byte instruction;
  shot.mjs's direct launch fails in vc64web now: use look.mjs (built in the
  page, from part N) or VICE (Open ROMs: target/open-roms/bin).

## Next steps (scenes)
- [ ] pictures: nicer portrait conversion; a voxel flyover of Copenhagen?
- [ ] coverage with the pictures (how many tunes get them)
- [x] 03:30 UTC: cc65's zero page scattered: build.js writes czp.s, which
      exports c_sp, sreg, regsave, ptr1-4, tmp1-4, regbank at bytes the
      planner picks piece by piece, so lib's zeropage.o is never linked.
      Wizball and Flamboyant gain the C scenes (no C: 9 -> 7; 3 still zp-short:
      sid-214896, Justinblue tune 5, Lift Off; next: let the demo's own 32 zp
      bytes split into two runs too)
- [x] 04:12 UTC: the demo's zero page in two runs (ZP: 20 bytes, C reads
      frame/flash/beats there; ZP2: 12) and cc65's spare pieces (regbank,
      regsave, tmp3, tmp4: scenes.c never uses them) left out when the probe
      links without them: C's zp 26 -> 14 bytes, all 46 the demo needs now.
      The 3 zp-short tunes get the C scenes; left without C: the 4 big tunes
- [x] plasma on multispeed tunes: split over two frames (waves + rows 0-7,
      then rows 8-14): 0 missed with Enter Planet Dust (the waves at half speed)
- [x] coverage with the too-big retry: 841/1179 (measured just before the bridge)
- [x] coverage after the flight commit: 841/1179; 833 with the C scenes, 8
      without (no room for C: they play the asm parts only)
- [x] the black line at the bottom of coltab: irq_bars now waits for the next
      line before black (it stored mid-line)
- 23:00 UTC: third C part: 7, the rainbow flight (a big unicorn on a wave,
  a trail of rainbow stardust (sparkles in a checker, not a solid band:
  our own look), memmove scrolling the middle rows every other frame).
  order(): a 2 (the sled) after every second part, whatever the count.
- [ ] more C scenes (cheap to write now): a rainbow bridge the unicorns
      cross, unicorns in space, a sprite scroller; move unicorn sled logic to C?
- [ ] confirm or close the stray EEEEEEE glitch (row 20, part 0)
- [ ] more scenes: DYCP scroller, Kefrens bars, tech-tech, unicorn
      variants (a stampede of small unicorns, a rainbow bridge)
- [x] palette seeded per tune: build.js palette() picks rainbow, fire,
      ocean, emerald or purple haze by a hash of title/composer; makes
      palette.asm (plasmacol, bargrad)

## Next steps (original)
- [ ] bb_sid_analyse in sid.rs/lib.rs (+ cargo test)
- [ ] memory planner + linker (JS, unit-tested)
- [ ] demo.asm v1: IRQ music, raster bars, scroller, logo
- [ ] VICE dev loop script (tools/c64demo/run.sh)
- [ ] Tunes UI button "▶ on C64"
- [ ] browser test

- 2026-12-16 19:05: part 15, Copenhagen from the air: a voxel flyover in 6502 (chunky
  40x46 pixels from a fixed multicolour pattern; the 64x64 map and the projection, fog and
  sky tables in cphvox.bin, made by pics.mjs voxel()); the sun's path glints on the sea.
  The Zoner3d shades nod on every beat. The planner tries with the pictures first and
  falls back without them (13 tunes had none before: Platoon, Comic Bakery, Katakis…).
- 2026-12-16 19:18: the planner picks a picture set: all three scenes, or the two pictures
  alone, the C scenes beside them first. Coverage (1179 cached tunes): 837 build, 824 with
  the pictures, 813 with the C scenes (before the flyover: 824 and 808). The flyover says
  COPENHAGEN over its sky.
- 2026-12-16 20:16: by request, the flyover comes early: always the second part (order()).
- 2026-12-16 20:56: the flyover in 160x200 multicolour (by request): 160 columns, 72 rows
  of 2 lines, 18 depths as copies of a self-modifying block; the 9 near ones sampled once
  a byte column (whole bytes), the 9 far ones per column; checkered material codes; the
  ground's colours fixed per cell row, the backgrounds per line (irq_split: a raster
  split only where the colour changes, not a busy wait). tools/c64demo/vox.mjs is the JS
  twin (and writes cphvox.bin); tools/c64demo/bench.mjs times a label in VICE.
  Commando, frames a picture: 108 (first) → 44 (splits) → 27.75 (LOD) → 28.3 (with the
  far half of each cell a texture variant). The sky: painted in C64 colours, no
  conversion. Tried and dropped: interlaced half updates (15 frames, but streaks), a
  counted span fill (slower). The 13 nearest depths a sample a byte (was 9): 23.5 frames,
  the same look. The copy to the bitmap unrolled (21.5); the far columns ored into one
  byte column, no merge (19.9); 16 near depths (16.8). Coverage: 834 build, 821 with the
  pictures, 811 with the C scenes (3 fewer: the bigger code).
- 2026-12-16 21:19: the flyover's camera higher and wider (D0 5, DMAX 64): smaller blocks,
  more city; the horizon glows, the far city in a pink haze. The flyover's code only with
  its world (HAVE_VOX); a tune with no room for the code plans again without it.
  Coverage: 839 build (the most yet), 821 with the pictures, 812 with the C scenes.
- 2026-12-16 21:30: the copy absolute,x for columns 0-31 (15 frames). The flyover in the web
  scene's colours (green slopes, the city inland, the sea on the line backgrounds, the sun
  low over the city). The map 128 x 16 (2K less): Wizball and Sanxion get the flyover again
  (697 of 839 had it at 128 x 32). 14.6 frames. The column parity in the tables (14.4).
  tools/c64demo/verify.mjs: each picture on the C64 (VICE) byte for byte against vox.mjs
  frame(): the same (Commando, Wizball, Sanxion). No flyover in the plan: planned again with
  its code out. Coverage: 839 build, 809 with the C scenes, 824 with the pictures, 732 with
  the flyover. The camera further out (x 53), no bridge, fewer turbines.
- 2026-12-16 21:49: the flyover's two knobs for the Hack tab's Tuning: vox_speed (the camera's
  speed) and vox_sway. The Studio's asm knobs: a store on a line with its own label (+, -,
  .local) counts (vva showed as a knob).
- 21:55: span toggle an immediate (14.4); the first picture drawn before the screen comes on;
  clouds as dusk silhouettes lit from below; COPENHAGEN over the sky (a 4 x 5 font of its
  own); camera height 12 (was 16): the towers cut the skyline, and 13.4 frames a picture.
  Coverage after: 839 ok, 805 c, 824 pix, 733 vox.
- 22:04, tried and dropped: the far sea graded into the near over 16 lines (an ordered dither
  of line backgrounds): 8 more splits cost about 4% (each split, or line waited in irq_split,
  about 0.5%), for a subtle look. Left as ideas, each 1-2%: vcomb entered past the sky rows
  (both pictures' tops), a ladder of stores for long spans, vnrow/vymin in zero page.
- 2026-12-17 05:40: full 160 across tried (VOX_NEAR 1; 0 divides by zero in VB_SIZE): 36.7
  frames a picture (NEAR 4: 29.7, NEAR 8: 22.9, NEAR 16: 13.4), and side by side nearly the
  same picture: the blockiness is the world's cells, not the sampling. Kept 16. Realism
  instead, free in time: colours by distance (far pale and pink, near dark green and red;
  per cell, the levels dithered by cell so no seam); fields green and red (ploughed), not
  green and the sea's blue; grass rising away from the camera in shade (turned from the low
  sun); glints only far (glitter; near ones were big grey squares); no turbines, boats or
  Opera (grey slabs at this scale).
- 05:52: the world in cells half the size: 256 x 32 (8 KB), a byte a cell: material (3 bits,
  8 materials) | height (5 bits, 32 levels): smooth hills, a finer city (4 x 4 lots, thin
  streets, a round dome). The 6502: a row a page, x wraps by itself (6 cycles a sample less,
  paying for the 5th lsr): 13.4 frames still. build.js: the world a block of its own, and the
  planner tries other orders of its runs when the first leaves one out. Coverage: 839 ok,
  831 c (805), 824 pix, 486 vox (733): the 8 KB costs 247 tunes their flyover.
- 05:56: a hires mock (scratchpad hires.mjs): 320 across, 2 colours a cell: finer edges, but
  the horizon's line-by-line glow and sea gradient go (no shared background in hires), cells
  where land, sea and roofs meet clash, and the 6502 would have to pick each cell's two
  colours every picture. Not built: the user's call.
- 06:16: hires built (user: "build the hires. focus on realism"). The land 320 across, a bit
  a pixel (light / dark); each material and distance a level (4 x 2 ordered dither, the
  second line of a row rotated a pixel: 1 x 1, not stripes); each cell's two colours by
  what covers its middle row (the stored spans recorded; vfind), every picture; one dark
  per row of cells for all materials (purple far, blue near) so they share it where they
  meet; the glow above the land in patterns; a raster split to hires at the land (bit 7
  of a split's colour). 20.0 frames a picture. verify.mjs now checks the land's colour
  cells too. The flyover's code now goes with its world (!pseudopc VOX_CODE, cut off the
  output by build.js): the demo's run 13 pages smaller, so it shares a gap with the C
  scenes (Commando: flyover and C scenes both). Verdict on the C64 screen: noisier and
  blockier than multicolour (colour in 8 x 8 cells, the detail only in light/dark).
- 06:25: back to multicolour (user), keeping the smaller cells and the code with its world.
  The city reads: it runs down to the quay (no green slopes in front), streets dark gaps
  (the dusk's blue), roofs red or (a block in four) green copper, buildings' fronts and
  sides walls (facade: near dark brick, far lit windows sparkling), the camera at x 98
  (the city ahead left, the harbour right). 12.9 frames a picture.
- 06:42: the flyover's code after the demo's ran ACME's count past $ffff when the demo's
  code sits high ($e000: 11 tunes, "Produced too much code"): the output's count now starts
  at $0200, the demo's code at CODE by !pseudopc too. (Deflektor crashes to READY at start:
  so it did before today too, 559e156; a separate bug, to look into.)
  Coverage: 839 ok, 831 c, 824 pix, 499 vox.
- 07:18: the data compacted: the map 256 x 16 (4 KB; a cell half a step across, a whole one
  deep: the 18 depths sample no finer deep, the row's half bit the variant, via lsr / ror):
  700 vox. The flyover's code a run of its own, apart from its world (the planner places
  each where it fits): 785 vox (733 before the finer world). Rendering: the span fill
  counted down in X (14 cycles a row, not 18): 12.9 -> 12.7 frames; the OR loop counted:
  no gain (far spans are short). Left: interrupts (~20%: the tune's player, ~12 background
  splits for the horizon's glow, each ~0.5%); the copy entered past the sky rows (~2%).
- 15:42: no red blob in the harbour: the quay's wiggle (±5 cells) jutted the city's tall
  waterfront out over the water near the camera; the quay now gentle (±1.5), the blocks
  lower towards it (the last 10 cells step down).
- 15:53: textures: a near span of a wall or a tower drawn from a strip (a byte a row, from
  the span's top: lit windows in floors, ashlar courses), not a flat checker; the fog byte
  $80 | the strip flags it (vtspan). Roofs and copper stay flat (textured: busy). 288 bytes
  of strips; 13.55 frames (12.7).
- 16:05: speed back, details dropped (the user: "feel free to drop details if it helps the
  rendering"). Measured: the textures cost ~0.3% (13.50 -> 13.54); the 0.8 frames since
  12.7 came from the harbour fix (lower waterfront: more of the city shows). The lots'
  heights cost nothing (span count isn't the cost: the sampling is). One far depth fewer
  (17: the far ones sample each pixel): 12.26 frames. Two fewer: no further gain. The fog
  table 8 materials a depth (was 16, half unused): 288 bytes, the strips' room.
  The texture test moved from each block into vspan (X >= $c0): 130 bytes, the flyover's
  code 12 pages again (17 bytes over: 768 vox), 12.4 frames. Coverage: 785 vox again.
- 16:27: the scenery from reference photos (Wikimedia Commons, CC: "Aerial view of
  Copenhagen Harbour at dusk (2020)", "... Inner Harbour ... with bridges (2020)",
  "Copenhagen-from-above", "Christianshavn aerial"; kept in the scratchpad only): flat land
  (no hills), whole blocks of an even height (5-6 floors; courtyards a cell wide came out
  all walls), red tiles, a block in eight copper, parks; the harbour a channel ahead (the
  camera over it, x 118, high: CAMH 56, a drone's view of the roofs); the new town across,
  flat grey roofs, taller; two low bridges; copper spires and a gold one; the dome copper.
  Tried: water rippled by a strip (spans a few rows each: a grid), warm yellow windows (the
  quays and bridges share the code: all yellow). 12.4 frames.
  Then: the farthest cells' bright code light grey, not white (the photos' hazy horizon).
  Tried: the banks' lights as glint near (scattered blocks; a band: reads as more quay).
  The new town's roofs solid light grey (a checker: noise); boats in the channel (on the
  kept, odd rows, clear of the bridges'). Coverage: 839 ok, 831 c, 824 pix, 795 vox.
- 16:46: near roofs and brick orange (the photos' terracotta; dark red read as blood);
  parks lumpy with trees. Tried: ripples as line backgrounds (fixed on the screen while the
  world moves: scanlines, and ~6% in interrupts).
- 16:51: compared with the photos brought down to the C64 (160 x 92, its 16 colours,
  dithered): the framing, the water and the walls were off. The horizon high (H0 3: the
  land and water fill the frame, looking down); the water light (grey far, the sky in it,
  light blue, darker near); the walls light, their windows lit warm (code 1); the sky the
  blue hour (blue, light blue, grey; no black, no wide pink: a thin glow at the horizon).
  12.3 frames.
- 16:55: roofs light red throughout (orange came out brown, the near ones muddy), copper
  solid (its checker: noise near), the sky's clouds in banks; the water's bands as meant
  (the table: where each ends): grey far (the sky in it), light blue, darker blue the
  nearest third, as the photos'. 12.3 frames.
- 17:06: the user: one reference photo at a time, readable, instantly Copenhagen, a
  landmark. Nyhavn ("Classic Nyhavn I", Commons, CC BY-SA 2.0): the canal ahead, the north
  row's fronts each a colour (yellow, red, white, orange: textured, windows a row each
  floor), terracotta ridges over them (a voxel is one colour, top and sides: a house's body
  its front's colour, its ridge raised, red, so the roofline shows over the fronts); the
  rows behind roofs; the south quay open (the photo's foreground); hulls; a day's sky.
  Colours terracotta, yellow, light grey; the camera low (CAMH 14, H0 14). 10.4 frames.
  Then: the cafés' awnings a band under the fronts (white on shade), the hulls and masts
  wood (terracotta; white masts read as towers).
- 17:45: Nyhavn as the photo sees it: across the canal, the camera gliding along it (the
  travel in x, camx = pt * vox_speed; the sway in y, nearer and further, vox_sway 2: more,
  the roofs leave the top). The world turned: water, ships (wooden hulls, masts), the quay
  (dark: the crowd), the awnings (white), the fronts side by side (8 cells a house, a colour,
  5-7 floors, windows), gabled roofs (a triangle over each: the sawtooth roofline). Rows
  one deep the depths' samples can skip (the gables, the awnings vanished in some
  pictures): two rows each. Tried: a narrower field of view (only widens), the nearest
  depth nearer (the projection scales with it: nothing bigger, the masts huge). 9.8 frames.
  Then: houses 6-7 cells wide (five windows, as the photo's), hulls and masts dark, the
  sky clear; the awnings two rows (one: skipped by the samples as the camera sways, it blinked).
  Then: framed as the photo, the horizon high (H0 12, CAMH 10): the roofs at the sky's
  foot, more canal below. (The awnings' band: as thick as the depth samples make it, two
  of them between the quay and the fronts.)
  Then: the sway off (vox_sway 0): the camera at a fixed distance, the rows its depths
  sample fixed (5, 6, 8, 9, 11, 13, 15, ...): the world's rows laid on them, each one deep:
  the ships (6), the quay in shade (8, dark), the awnings (9: a thin white line), the
  fronts (11), the gables (13).
  Then: eye level low (H0 24, CAMH 7: from the far quay, the houses rising over it), the
  houses 4-6 floors, the gables steep (15 at most: higher, over the drawn area's top, cut
  flat), one in four slate; the hulls low.
  Then: the drawn area 80 rows (VOX_RR 80; the sky's picture 3 cells: the caption and a
  sliver of sky): the houses up to the top, as the photo. 10.4 frames.
  Then: windows white on the coloured fronts (the photo's frames; the glass, 00, changed
  colour at the horizon: a line across every front), dark glass on the white fronts.
  Coverage: 839 ok, 831 c, 824 pix, 795 vox.
- 18:35: the screen's rows show fixed rows of the world (the camera at a fixed distance), so the
  canal's cell rows (14 on) get a palette of their own: black, brown, white. The ships: a
  row of them along the quay, long black hulls (bow and stern raised), a white cabin, one or
  two dark masts; the quay behind them the crowd in shade (black and blue dithered).
  Then: the crowd a floor high (the quay 4): the awnings over it a thin white line, as the photo's.
  Then: the line backgrounds light blue down to the awnings (line 98), dark blue below: the
  orange fronts (a terracotta/yellow checker) became light blue ones (00, the line colour,
  white windows), as the photo's blue house; the white fronts' glass one colour.
  Then: the windows tall (two rows of four), as the old houses'; the canal grey-blue (the
  water dithered with dark grey, the canal rows' second colour; brown: muddy).
  Then: the houses 3-5 floors, the roofs over them big: most eaved (a band of tiles, the
  roof rows 3 over the front), one in three gabled; as the photo's.
  Then: the yellow fronts' windows the sky's blue (white on yellow: lost on the C64).
  Then: a mast a ship (two on the longest): fewer columns through the row. (White masts:
  solid columns, too strong.)
  Tried: a cyan sky (3): mint on the C64, further from the photo's blue than light blue (14).
  Then: the canal's palette from cell row 13 (line 104): the crowd under the awnings all in
  shade, no pink line. (Roofs all terracotta tried: one mass; the slate ones part the houses.)
  Then: the shortest ships white motorboats with a dark cabin, no mast (the photo's right).
  Then (ny1, the row seen flat-on as ours, a reference too): the eaved roofs notched at each
  house's ends (the houses parted), the gables lower (4 over the front at most).
- 18:47: the roofs in the fronts' textures: the strip runs from a span's top, whatever the
  depth, so its first 6 rows are the roof (terracotta tiles, a white dormer a cell, its glass
  the sky's), then a white cornice, then the floors. One cell, two colours: the roof on the
  front at no cost. The roof rows behind hidden (their gables: blank terracotta towers).
  Now as ny1 (the row flat-on): roofs, dormers, cornices, the sky over them.
  Then: the houses a floor taller again (4-6 floors, the roof in them), as ny1's.
  Then: a fifth strip (VOX_TEXC 5, vtspan's index and #7): 'roof' textured, the ships' hulls
  a white rail on black (the back roofs a white cornice on terracotta).
  Then: a sixth strip, the crowd: the camera at a fixed distance, depth 3 sees only the
  quay's row, so 'quay' there (CROWD_D) is textured: the awnings' scalloped valance, people
  (white, grey, black, the shade between), legs in shade. As ny1's quay. 10.4 frames.
  Then: a seventh strip, the masts (depth 2 sees only the ships' row, its 'quay' the masts):
  a pixel wide, a yard near the top. (The byte's other pixels: the line colour, a strip has
  no see-through: a narrow gap behind each mast.)
  Then: the strips packed, each as long as its longest span (TEXLEN 32 28 24 36 20 28 72, 240
  bytes, not 7 x 72; vox.mjs throws if a span outgrows its strip; vtexl/vtexh the offsets):
  coverage back to 795 vox (785 with 7 x 72). 839 ok, 831 c, 824 pix.
  Then: an eighth strip, the boats: white (the motorboats, the cabins; depth 2's 'mast') with a
  row of portholes.
- 19:35: ny1's sky: the sky's picture 5 cells again (VOX_RR 72, H0 20: the scene 8 lines lower,
  the canal's palette from cell row 14, the line colours' change at 66), a field of clouds
  (value noise, two octaves, wide; white, the undersides light grey), thinning to none by the
  picture's foot (no edge where the scene's sky begins; and fewer bytes). The world's bin is
  counted in pages: 6243 bytes (25) lost 10 tunes, 6101 (24) none. Strips re-packed (TEXLEN
  32 28 24 32 20 24 64 20). 9.9 frames; 839 ok, 831 c, 824 pix, 795 vox.
- 19:38: the masts see-through: their strip a marker (VOX_MASTX): above the deck nothing is drawn
  (the houses behind are), below it the hull; once the byte is done, vmastor ors the mast's
  pixel (01) in down to the deck, and a yard. No gap behind a mast; the strip's 64 bytes gone.
  10.1 frames.
- 19:49: the ships' rigging: the masts on the screen found once a picture (depth 2's samples,
  the map byte VOX_MASTCELL), then each byte ors in the stays near a mast (vrig): a line each
  way from the top to the deck, VOX_RIG (20) pixels off, its rows a table in the masts' strip
  (21 bytes). A mast out of the whole byte's reach skipped. 11.5 frames (10.1 without).
  The rigging's cost: the flyover's code 3046 -> 3327 bytes, 12 pages -> 13 (trimmed to fit 13:
  the masts' list in xbuf, vrsub = vfrac, the yard a loop): 10 tunes without the flyover
  (785 vox; 839 ok, 831 c, 824 pix). Back to 12 pages would need ~255 bytes out: the rigging
  itself. Kept: the rigged masts are ny0's.
- 20:17: the flyover's code back to 12 pages (3327 -> 3064 bytes), rigging kept: the sway gone
  (vox_sway, its sine and multiply: Nyhavn's scene needs the distance fixed; camy, vcamy gone,
  verify.mjs reads 0), camx multiplied in place, the masts' pre-pass reading depth 2's block,
  vbyte in coltab (idle in the flyover; part_reset clears it after, 8 bytes of the main code's
  10 spare). 795 vox again (839 ok, 831 c, 824 pix). 11.5 frames.
  Then: a ninth strip (vtspan's and #15), the canal's ripples: the water as depths 0-2 see it,
  dashes of dark grey and a glint (8 rows). Code 3066 (12 pages), world 6066 (24).
- 20:28: the windows one a byte (pixels 1-2, the wall either side): 5-7 across a house, as ny1's
  (two a byte: 12, a grid of slits).
