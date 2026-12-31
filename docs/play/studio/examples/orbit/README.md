# Orbit

Tube shooter on the rim of a 3D star tunnel, 100 light-hours home, 1P or 2P co-op..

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

Left and right orbit the rim, fire shoots inward, down fires the charge
cannon when ready. Clear every swirl to make the 100 light-hours home.

## Stops

Each stop is a room in MAP, `stop 1` to `stop 8`: its three waves are painted, a
row each, with the ways its four swirls fly in (`map spiral`, `map loop`,
`map eight`, `map edge`). Its values are its name, its card's words and planet,
when the swirls, rocks and gates come (in 1/50 s; none: they don't), 1 for
`mirror`, `narrow` and `dust`, and what the friend wants and gives:

- `wish`: 1 whole swirls, 2 at most so many rocks hit, 3 gates, 4 no ship lost,
  5 full cannons; `wish count` says how many
- `gift`: 1 a shield, 2 double shot, 3 a full cannon, 4 a slower wave
