// shots.mjs - pictures of a C64 game being played, for graphics.py: RGBA, 320x200 (the screen without its border), one
// after the other, to standard output.
//
//   node c64/shots.mjs <game> <how many> <frames between> > game.rgba

import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { SCRIPTS, FIRE } from './sticks.mjs';

const here = path.dirname(fileURLToPath(import.meta.url));
const [, , id, count, every] = process.argv;
const { instance } = await WebAssembly.instantiate(
  fs.readFileSync(path.join(here, '../docs/play/breadbin.wasm')),
  { env: { host_peek: () => 0, host_poke() {}, host_event() {} } },
);
const w = instance.exports;
const put = (b) => {
  const p = w.bb_alloc(b.length);
  new Uint8Array(w.memory.buffer, p, b.length).set(b);
  return [p, b.length];
};
const m = w.bb_machine_new(...put(fs.readFileSync(path.join(here, 'games', id, 'game.prg'))), ...put(new Uint8Array(4096)), 44100);
const run = (frames, bits) => {
  let p;
  w.bb_machine_joy(m, 2, bits);
  for (let i = 0; i < frames; i++) p = w.bb_machine_frame(m);
  return p;
};
run(60, 0);
run(4, FIRE);
run(40, 0);
for (let f = 1; f <= count * every; f++) {
  // now and then a press: past a game over, or the next ball
  const p = run(1, f % 150 < 3 ? FIRE : SCRIPTS[id](f));
  if (f % every) continue;
  const px = new Uint8Array(w.memory.buffer, p, 384 * 272 * 4);
  for (let y = 36; y < 236; y++) fs.writeSync(1, px.subarray((y * 384 + 32) * 4, (y * 384 + 352) * 4));
}
