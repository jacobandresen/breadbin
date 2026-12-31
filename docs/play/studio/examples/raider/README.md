# Raider

Carrier-launched vertical fighter sweep with throttle, stall, ammo crates and boss, 1P or 2P wingman..

Made with the Breadbin Studio: open it in the Studio tab of
https://jacobandresen.github.io/breadbin/play/#studio, or build it here with
`make` and a native cc65.

## Files

- `src/`: the game, in C (cc65)
- `assets/sprites.json`, `tiles.json`, `map.json`, `music.json`: the
  SPRITES, TILES, MAP and MUSIC editors' work, as text
- `assets/levels.md`: the levels, drawn as text; MAP paints them, and keeps versions of your own beside them
- `assets/card.png`: the game's card in Projects and its icon, from the CARD editor
- `gen/`: written by every build (the runtime `bb.h` and the assets as C)
- `Makefile`: the same build with a native cc65
- `game.prg`: the program, written by every build when the project is in a
  folder on your disk (it is in `.gitignore`)

## Playing

Left and right steer, up and down set throttle (do not stall!), fire
shoots. Catch parachute crates for ammo and bring down the end-of-stage bomber.

## Levels

Each level is a room in MAP, from `level 1` on: paint the giant's guns and
lasers (`map gun`, `map laser`) where they sit on it, up to 12. Its values are
the giant's name (8 letters), the planes to shoot down before it comes, the
hits it takes, the rounds in its bursts, and 1 for each way it fires in:
fans, aims, sweeps, curtains. A room more is a level more.
