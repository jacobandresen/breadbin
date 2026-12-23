# Brawler

One-on-one martial arts fighter with 6 fighters, specials, ladder, training and 2P versus..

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

Back guards high, down+back guards low, fire punches, down+fire kicks low,
up+fire kicks high, forward+fire throws a fireball. Choose 1P Ladder, 2P Versus or Training.

## Stages

The rooms after `arena` in MAP are the stages. Paint a stage's name in row 3 and
what stands before its sky in rows 4 to 11; the rest is the arena's, and so is
the harbour on the docks. Its values are the colours of the sky (`sky high`,
`sky middle`, `sky low`), the ground, the water or ground behind the people,
what is behind the gauges (`top`), the ground in front and the hills, and its
tune.
