# Kubo

Hop over fourteen boards of cubes and light them all, for one or two..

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

Push the stick into a corner to hop that way; one way alone hops to the next
corner clockwise. Fire stomps, once a stage, and stuns what is near. A balloon
takes you back to the top. Fire on the other joystick lets a second player in at any time.
