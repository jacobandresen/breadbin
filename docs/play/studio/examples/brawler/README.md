# Brawler

One-on-one martial arts: ten fighters, tricks and supers, a ladder, survival, training and 2P versus.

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

Back guards high, down+back guards low. With fire, the stick says which blow it is:

| Stick | Blow |
|---|---|
| none | quick punch; close by, a throw |
| toward | high kick; from afar, a flying kick |
| back | roundhouse |
| down | low kick |
| down+back | sweep |
| up | hard punch |
| up+toward | uppercut |
| in the air | punch; with the stick to a side, a kick |
| down, toward | the first trick |
| down, back | the second |
| back, down, toward | the third |

A blow unlike the last fills the gauge under your health: full, that trick is a super, at double strength.
On the title screen up and down choose 1P Ladder, 2P Versus, Training or Survival, left and
right the AI: CHILL, SHARP or WICKED. The first opponent is easy on all three. Training shows the
fighter's three tricks and run of blows one after the other, and goes on as each is done.

## Stages

The rooms after `arena` in MAP are the stages. Paint a stage's name in row 3 and
what stands before its sky in rows 4 to 11; the rest is the arena's, which is also
all of the docks. Its values are the colours of the sky (`sky high`,
`sky middle`, `sky low`), the ground, the water or ground behind the people,
what is behind the gauges (`top`), the ground in front and the hills, the
tile that stands at both ends to be thrown against (`end`), and its tune.
