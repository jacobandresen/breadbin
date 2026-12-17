// verify - the flyover on a real (emulated) C64 against its JS twin: the
// tune's demo from part 15, run in VICE with the Open ROMs, stopped as each
// picture is done (vox_done); the bitmap's drawn lines, the land's cells'
// colours (screen) and the camera read out, and the same picture made by
// tools/c64demo/vox.mjs frame(): every byte the same, or the first that differs.
//   node tools/c64demo/verify.mjs <tune.sid> [pictures]
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import { start } from '../playtest/vice.mjs';
import { sleep } from '../playtest/c64.mjs';
import { setup, frame, TOP, RR } from './vox.mjs';
const [sid, pictures = 3] = process.argv.slice(2);
const prg = '/tmp/verify-' + process.pid + '.prg';
const made = execFileSync('node', [new URL('make.mjs', import.meta.url).pathname, sid, prg, '15']).toString();
const plan = JSON.parse(made.match(/plan (\{.*\})/)[1]);
const labels = Object.fromEntries(fs.readFileSync(prg.replace(/\.prg$/, '.labels'), 'utf8').split('\n').map((l) => l.split(' ')).map(([a, k]) => [k, parseInt(a, 16)]));
const BITMAP = parseInt(plan.bitmap.slice(1), 16), SCREEN = parseInt(plan.screen.slice(1), 16);
const R = new URL('../../target/open-roms/bin/', import.meta.url).pathname;
const v = await start({ kernal: R + 'kernal_generic.rom', basic: R + 'basic_generic.rom', chargen: R + 'chargen_openroms.rom', warp: true, joystick: false });
const s = setup();
let bad = 0;
try {
  await v.run(3);
  await v.mon('l "' + prg + '" 0', 'break exec ' + labels.vox_done.toString(16));
  const go = async (cmd) => {
    v.buf = '';
    v.sock.write(cmd + '\n');
    for (let i = 0; i < 600 && !/\(C:\$[0-9a-f]{4}\) $/.test(v.buf); i++) await sleep(50);
    if (!/\(C:\$[0-9a-f]{4}\) $/.test(v.buf)) throw new Error('vox_done not reached');
  };
  // memory as the CPU sees it, from the monitor's hex dump: each line's bytes
  // placed by its address (only as many as reach the next line's: the text
  // column after them can look like hex too)
  const peek = async (from, n) => {
    const out = await v.mon('m ' + from.toString(16) + ' ' + (from + n - 1).toString(16));
    const lines = [];
    for (const line of out.split('\n')) {
      const m = /^>C:([0-9a-f]{4})((?:\s+[0-9a-f]{2})+)/.exec(line.trim());
      if (m) lines.push([parseInt(m[1], 16), m[2].trim().split(/\s+/).map((h) => parseInt(h, 16))]);
    }
    const bytes = new Array(n).fill(-1);
    lines.forEach(([at, hex], i) => {
      const len = i + 1 < lines.length ? lines[i + 1][0] - at : n - (at - from);
      hex.slice(0, len).forEach((b, j) => { if (at - from + j < n) bytes[at - from + j] = b; });
    });
    if (bytes.includes(-1)) throw new Error('the monitor left bytes out');
    return bytes;
  };
  for (let k = 0; k < pictures; k++) {
    await go(k ? 'x' : 'g 080d');
    // (camy: 0 since Nyhavn, the camera at a fixed distance; vcamy gone)
    const [cxl, cxh, cyl, cyh] = [...(await peek(labels.vcamx, 2)), ...(labels.vcamy === undefined ? [0, 0] : await peek(labels.vcamy, 2))];
    const camx = cxl | (cxh << 8), camy = cyl | (cyh << 8);
    const mem = await peek(BITMAP + (TOP >> 3) * 320, ((RR * 2) >> 3) * 320);
    const bm = frame(s, camx, camy);
    let diffs = 0, first = null;
    for (let y = 0; y < RR * 2; y++) for (let bc = 0; bc < 40; bc++) {
      const a = mem[(y >> 3) * 320 + bc * 8 + (y & 7)], b = bm[y * 40 + bc];
      if (a !== b) { diffs++; first ??= { line: y, column: bc, c64: a, js: b }; }
    }
    // (the land's colour cells too, when the picture sets them: bm.scr)
    if (bm.scr) {
      const scr = await peek(SCREEN + (TOP >> 3) * 40, bm.scr.length);
      for (let i = 0; i < bm.scr.length; i++) if (scr[i] !== bm.scr[i]) { diffs++; first ??= { cellRow: i / 40 | 0, column: i % 40, c64: scr[i], js: bm.scr[i] }; }
    }
    console.log('picture', k, 'camera', camx.toString(16), camy.toString(16), '(' + mem.length + ' bytes read):', diffs ? diffs + ' differ, the first ' + JSON.stringify(first) : 'the same as the JS');
    if (diffs) bad++;
  }
} finally {
  await v.quit();
  fs.rmSync(prg, { force: true });
}
process.exit(bad ? 1 : 0);
