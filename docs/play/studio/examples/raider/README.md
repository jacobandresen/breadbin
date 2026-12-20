# Raider

Carrier-launched vertical fighter sweep with throttle, stall, ammo crates and boss, 1P or 2P wingman. After blip's Raider.

Made with the breadbin Studio: open it in the Hack tab of
https://jacobandresen.github.io/breadbin/play/#hack, or build it here with
`make` and a native cc65.

## Files

- `src/`: the game, in C (cc65)
- `assets/sprites.json`, `tiles.json`, `map.json`, `music.json`: the
  SPRITES, TILES, MAP and MUSIC editors' work, as text
- `gen/`: written by every build (the runtime `bb.h` and the assets as C)
- `Makefile`: the same build with a native cc65
- `game.prg`: the program, written by every build when the project is in a
  folder on your disk (it is in `.gitignore`)

## Playing

Left and right steer, up and down set throttle (do not stall!), fire
shoots. Catch parachute crates for ammo and bring down the end-of-stage bomber.
