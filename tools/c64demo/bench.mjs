// bench - how long one call of a demo routine takes on a real (emulated)
// C64: the tune's demo built from part `first`, run in VICE with the Open
// ROMs, the clock read at each call of `label` (so the time between calls:
// the routine, the interrupts, the main loop). Frames: PAL, 19656 cycles.
//   node tools/c64demo/bench.mjs <tune.sid> <first part> <label> [calls]
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import { start } from '../playtest/vice.mjs';
import { sleep } from '../playtest/c64.mjs';
const [sid, first, label, calls = 8] = process.argv.slice(2);
const prg = '/tmp/bench-' + process.pid + '.prg';
execFileSync('node', [new URL('make.mjs', import.meta.url).pathname, sid, prg, first], { stdio: 'ignore' });
const labels = Object.fromEntries(fs.readFileSync(prg.replace(/\.prg$/, '.labels'), 'utf8').split('\n').map((l) => l.split(' ')).map(([a, k]) => [k, parseInt(a, 16)]));
if (!(label in labels)) throw new Error('no label ' + label);
const R = new URL('../../target/open-roms/bin/', import.meta.url).pathname;
const v = await start({ kernal: R + 'kernal_generic.rom', basic: R + 'basic_generic.rom', chargen: R + 'chargen_openroms.rom', warp: true, joystick: false });
try {
  await v.run(3);
  // the breakpoint set first, then go (each stop: the monitor's prompt again)
  await v.mon('l "' + prg + '" 0', 'break exec ' + labels[label].toString(16));
  const go = async (cmd) => {
    v.buf = '';
    v.sock.write(cmd + '\n');
    for (let i = 0; i < 400 && !/\(C:\$[0-9a-f]{4}\) $/.test(v.buf); i++) await sleep(50);
    if (!/\(C:\$[0-9a-f]{4}\) $/.test(v.buf)) throw new Error(label + ' not reached');
  };
  const clocks = [];
  for (let i = 0; i <= calls; i++) {
    await go(i ? 'x' : 'g 080d');
    // the register line: ... LIN CYC  STOPWATCH (its last number)
    const r = await v.mon('r');
    clocks.push(Number(/(\d+)\s*$/m.exec(r.trim())[1]));
  }
  const d = clocks.slice(1).map((c, i) => c - clocks[i]);
  console.log(label, 'cycles a call:', d.join(' '), '| mean', Math.round(d.reduce((a, b) => a + b) / d.length), '=', (d.reduce((a, b) => a + b) / d.length / 19656).toFixed(2), 'frames');
} finally {
  await v.quit();
  fs.rmSync(prg, { force: true });
}
