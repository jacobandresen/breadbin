# Bouncer

Bricks, a bat and a ball: catch the falling pickups..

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

Joystick left and right move the bat, two quick taps dash, fire launches the
ball. Steel takes two hits, a bomb takes its neighbours along. Prizes: W a wide
bat, N a narrow one, S a slower ball, M three balls, F fire, L a life.
