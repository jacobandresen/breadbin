# Kubo

Hop over fourteen boards of cubes and light them all, for one or two. After blip's Kubo.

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

Push the stick into a corner to hop that way; one way alone hops to the next
corner clockwise. Fire stomps, once a stage, and stuns what is near. A balloon
takes you back to the top. Fire in port 1 lets a second player in at any time.
