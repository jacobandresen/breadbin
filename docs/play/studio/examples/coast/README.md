# Coast

OutRun-style summer road trip along an imaginary coast with 5 radio stations, forks and nitrous..

Made with the Breadbin Studio: open it in the Studio tab of
https://jacobandresen.github.io/breadbin/play/#studio, or build it here with
`make` and a native cc65.

## Files

- `src/`: the game, in C (cc65)
- `assets/sprites.json`, `tiles.json`, `map.json`, `music.json`: the
  SPRITES, TILES, MAP and MUSIC editors' work, as text
- `assets/card.png`: the game's card in Projects and its icon, from the CARD editor
- `gen/`: written by every build (the runtime `bb.h` and the assets as C)
- `Makefile`: the same build with a native cc65
- `game.prg`: the program, written by every build when the project is in a
  folder on your disk (it is in `.gitignore`)

## Playing

On the title screen up and down tune the radio, left and right choose the AI: CHILL, SHARP
or WICKED. Left and right steer, up is gas, down brakes, fire fires nitrous. Keep left or right at forks to choose your route.

## Stages

The 15 stages are painted in MAP, six to a room, each in a block of 20 x 8
tiles: its name, the road as `-`, `/` and `\` (in the middle row straight,
above it bending right, below it left), and its numbers down the side. From the
top: the stages its left and right forks lead to, length (10 m), time (1/10 s),
traffic, the slowest and the fastest car (km/h), sea to the left and right (`W`)
with sand between (`S`), then how far down the coast it is and its postcards.
Paint a block more and send a fork there: that is a stage more.
