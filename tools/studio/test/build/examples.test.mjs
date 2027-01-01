// Every example project builds, as the Studio builds it: gen/ from the
// assets and the runtime, then cc65, ca65 and ld65 in WebAssembly. And the
// Makefile in each builds the same program with a native cc65, when there is
// one (CC65_BIN, or cl65 on the PATH).
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { Toolchain } from '../../../../docs/play/studio/toolchain.js';
import { generate } from '../../../../docs/play/studio/codegen.js';
import { encodeSprite, pictures } from '../../../../docs/play/studio/assets/sprites.js';
import { ENGINE, loadC64 } from '../../../../docs/play/studio/test/machine.mjs';
import { EXAMPLES, exampleFiles } from '../../../../docs/play/studio/examples.js';

const tc = await Toolchain.load();

export async function buildExample(id) {
  const files = await exampleFiles({ id });
  const gen = await generate(files);
  const r = await tc.build({ ...files, ...gen });
  return { files, gen, r };
}

for (const ex of EXAMPLES.filter((e) => e.lang === 'c')) {
  const { id } = ex;
  test(`${id} builds without errors or warnings`, async () => {
    const { r } = await buildExample(id);
    assert.equal(r.ok, true, r.diagnostics.map((d) => `${d.file}:${d.line}: ${d.message}`).join('\n'));
    assert.deepEqual(r.diagnostics, [], 'no warnings either');
    // the C stack's 128 bytes (bb.cfg; no game has needed more than 37), and three times as many over
    assert.ok(r.memory.free > 0x80 + 0x180, `${id} uses ${r.memory.used} bytes`);
  });
}

test('the pictures a game unpacks are as they were drawn, also those under the KERNAL, turned, and with a contour', { skip: !fs.existsSync(ENGINE) && 'needs docs/play/breadbin.wasm' }, async () => {
  const files = await exampleFiles({ id: 'brawler' });
  const sheet = JSON.parse(files['assets/sprites.json']);
  const all = pictures(sheet), first = all.flatMap((p, i) => (p.constName ? [i] : []));
  files['src/main.c'] = `#include <string.h>
#include "bb.h"
#include "assets.h"
#define N ${first.length}
unsigned char seen[N][2][63], edge[63], turned[63], mirror[256], done;
int main(void) {
  static unsigned char d, i;
  static BBPicture at;
  bb_init();
  for (d = 0; d < N; ++d) {
    at.at = bb_pictures[d];
    at.bits = 0;
    for (i = 0; i < 2; ++i) {
      bb_picture(&at, i);
      memcpy(seen[d][i], bb_picture_rows, 63);
    }
  }
  memcpy(edge, seen[N - 1][0], 63);
  bb_picture_edge(edge);
  i = 0;
  do mirror[i] = ~i;
  while (++i);
  bb_spr_load(100, seen[0][0], 0, 1);
  bb_spr_turn(101, 100, mirror);
  asm("sei");
  bb_poke(1, 0x34);
  memcpy(turned, (void *)(0xc000 + 64 * (64 + 101)), 63);
  bb_poke(1, 0x36);
  asm("cli");
  done = 1;
  for (;;) bb_frame();
}
`;
  const gen = await generate(files), r = await tc.build({ ...files, ...gen });
  assert.equal(r.ok, true, r.log);
  assert.match(gen['gen/assets.c'], /bb_picture_high \+/);
  const { w, boot } = await loadC64(), m = boot(r.prg);
  const peek = (at, n) => Array.from({ length: n }, (_, i) => w.bb_machine_peek(m, at + i) & 255);
  for (let i = 0; i < 400 && !peek(r.labels._done, 1)[0]; i++) w.bb_machine_frame(m);
  const drawn = (i) => [...encodeSprite(all[i]).subarray(0, 63)];
  first.forEach((at, d) => [0, 1].forEach((i) => assert.deepEqual(peek(r.labels._seen + (d * 2 + i) * 63, 63), drawn(at + i), `${all[at].constName}, image ${i}`)));
  const last = first.at(-1), [ink, body] = [drawn(last), drawn(last + 1)];
  const bit = (b, x, y) => x >= 0 && x < 24 && y >= 0 && y < 21 && b[y * 3 + (x >> 3)] >> (7 - (x & 7)) & 1;
  const there = (x, y) => bit(body, x & ~1, y) || bit(body, x | 1, y);
  const line = ink.map((_, i) => [...Array(8).keys()].reduce((a, k) => {
    const y = Math.floor(i / 3), x = i % 3 * 8 + k;
    const beside = !there(x, y) && (there(x - 1, y) || there(x + 1, y) || there(x, y - 1) || there(x, y + 1));
    return a | (bit(ink, x, y) || beside ? 128 >> k : 0);
  }, 0));
  assert.notDeepEqual(line, ink);
  assert.deepEqual(peek(r.labels._edge, 63), line, 'a line all around');
  assert.deepEqual(peek(r.labels._turned, 63), drawn(0).map((_, i, b) => b[i - (i % 3) + 2 - (i % 3)] ^ 255));
});

function diffPixels(a, b) {
  let d = 0;
  for (let i = 0; i < a.length; i += 4) if (a[i] !== b[i] || a[i + 1] !== b[i + 1] || a[i + 2] !== b[i + 2]) d++;
  return d;
}

const HOLD_FRAMES = { orbit: 200, coast: 160, brawler: 110 };

test('every Blip game boots, starts on FIRE, and plays on breadbin.wasm', { skip: !fs.existsSync(ENGINE) && 'needs docs/play/breadbin.wasm' }, async () => {
  const { w, boot } = await loadC64();
  const snap = (m) => new Uint8Array(w.memory.buffer, w.bb_machine_frame(m), 384 * 272 * 4).slice();
  const step = (m, n) => { for (let i = 0; i < n; i++) w.bb_machine_frame(m); };
  for (const ex of EXAMPLES.filter((e) => e.group === 'blip')) {
    const { r } = await buildExample(ex.id);
    const m = boot(r.prg);
    step(m, 60);
    const titleShot = snap(m);
    w.bb_machine_joy(m, 2, 0x10);
    step(m, 4);
    w.bb_machine_joy(m, 2, 0);
    step(m, 35);
    const playShot = snap(m);
    w.bb_machine_joy(m, 2, 0x08 | 0x01 | 0x10);
    step(m, HOLD_FRAMES[ex.id] || 40);
    w.bb_machine_joy(m, 2, 0x04 | 0x02);
    step(m, 15);
    const moveShot = snap(m);
    assert.equal(w.bb_machine_ended(m), 0, `${ex.id} did not crash`);
    assert.ok(diffPixels(titleShot, playShot) > 200, `${ex.id} transitioned from title to play`);
    assert.ok(diffPixels(playShot, moveShot) > 50, `${ex.id} animated during play`);
  }
});

const native = process.env.CC65_BIN || (() => {
  const local = new URL('../../../../target/cc65/bin/', import.meta.url);
  return fs.existsSync(new URL('cl65', local)) ? local.pathname : '';
})();

test('the Makefile builds the same program with a native cc65', { skip: !native && 'no native cc65 (set CC65_BIN)' }, async () => {
  const { files, gen, r } = await buildExample('bubbler');
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'studio-make-'));
  for (const [p, t] of Object.entries({ ...files, ...gen })) {
    fs.mkdirSync(path.dirname(path.join(dir, p)), { recursive: true });
    fs.writeFileSync(path.join(dir, p), t);
  }
  const home = path.resolve(native, '..');
  execFileSync('make', ['-s', '-C', dir], { env: { ...process.env, PATH: `${native}:${process.env.PATH}`, CC65_HOME: home }, stdio: 'pipe' });
  const prg = fs.readFileSync(path.join(dir, 'game.prg'));
  assert.equal(prg.length, r.prg.length, 'the same size');
  assert.ok(Buffer.from(r.prg).equals(prg), 'byte for byte the same program');
  fs.rmSync(dir, { recursive: true, force: true });
});

test("Bubbler's debug info: its lines, its functions, the runtime's C", async () => {
  const { DebugInfo } = await import('../../../../docs/play/studio/debuginfo.js');
  const { files, gen, r } = await buildExample('bubbler');
  const dbg = new DebugInfo(r.debug, { work: '/p' });
  for (const f of ['src/main.c', 'src/player.c', 'gen/bb.c']) assert.ok(dbg.codeLines(f).length > 10, f);
  // main()'s loop: the line after "bb_frame();" is a breakpoint that stops in main()
  const main = files['src/main.c'].split('\n');
  const line = main.findIndex((l) => /^\s+bb_frame\(\);/.test(l)) + 2;
  const [at] = dbg.addrs('src/main.c', line);
  assert.ok(at, `line ${line} made code`);
  assert.equal(dbg.funcAt(at).name, 'main');
  assert.deepEqual(dbg.lineAt(at), { file: 'src/main.c', line });
  // bb_frame() starts on the line after its name, in gen/bb.c
  const bb = gen['gen/bb.c'].split('\n');
  const first = bb.findIndex((l) => /^void bb_frame\(void\)/.test(l)) + 2;
  assert.deepEqual(dbg.lineAt(r.labels._bb_frame), { file: 'gen/bb.c', line: first });
  assert.equal(dbg.funcAt(r.labels._bb_frame).name, 'bb_frame');
  // a step stops at C lines, not at each of the runtime's instructions
  const n = dbg.lineStarts().length;
  assert.ok(n > 200 && n < 3000, `${n} line starts`);
});
