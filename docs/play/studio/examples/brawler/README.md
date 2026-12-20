# Brawler

One-on-one martial arts fighter with 6 fighters, specials, ladder, training and 2P versus. After blip's Brawler.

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

Back guards high, down+back guards low, fire punches, down+fire kicks low,
up+fire kicks high, forward+fire throws a fireball. Choose 1P Ladder, 2P Versus or Training.
