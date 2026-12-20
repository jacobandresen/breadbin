// sticks.mjs - how the joystick is moved in each game by playtest.mjs and shots.mjs (joystick bits for frame f).

export const UP = 1, DOWN = 2, LEFT = 4, RIGHT = 8, FIRE = 16;
export const SCRIPTS = {
  bubbler:  (f) => (f % 40 < 20 ? RIGHT : LEFT) | (f % 25 === 0 ? UP : 0) | (f % 18 === 0 ? FIRE : 0),
  bouncer:  (f) => (f < 10 ? FIRE : (f % 40 < 20 ? RIGHT : LEFT)),
  rally:    (f) => (f % 36 < 18 ? UP : DOWN),
  serpent:  (f) => [RIGHT, DOWN, LEFT, UP][Math.floor(f / 28) & 3],
  adder:    (f) => (f % 30 < 12 ? RIGHT : (f % 30 < 24 ? LEFT : 0)),
  defender: (f) => (f % 40 < 20 ? RIGHT : LEFT) | (f % 10 < 2 ? FIRE : 0),
  meteors:  (f) => (f % 30 < 10 ? RIGHT : LEFT) | (f % 20 < 8 ? UP : 0) | (f % 12 < 2 ? FIRE : 0),
  kubo:     (f) => [RIGHT, DOWN, RIGHT, DOWN, UP, LEFT][Math.floor(f / 20) % 6],
  warlock:  (f) => ([RIGHT, DOWN, LEFT, UP][Math.floor(f / 24) & 3]) | (f % 14 < 2 ? FIRE : 0),
  raider:   (f) => (f % 36 < 18 ? RIGHT : LEFT) | UP | (f % 8 < 2 ? FIRE : 0),
  rounds:   (f) => (f % 30 < 15 ? RIGHT : LEFT) | UP | (f % 16 === 0 ? FIRE : 0),
  orbit:    (f) => (f % 40 < 20 ? RIGHT : LEFT) | (f % 10 < 2 ? FIRE : 0),
  brawler:  (f) => (f % 30 < 15 ? RIGHT : LEFT) | (f % 14 < 2 ? FIRE : 0),
  coast:    (f) => UP | (f % 50 < 25 ? RIGHT : LEFT) | (f === 40 ? FIRE : 0),
};
