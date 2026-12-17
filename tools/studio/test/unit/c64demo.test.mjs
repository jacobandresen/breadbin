// The C64 Demo's builder (docs/play/c64demo): the loader's layout, the memory
// planner, the note events, and a whole build of breadbin's own test tune.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { arrange, payload, simulate } from '../../../../docs/play/c64demo/link.js';
import { plan, noteEvents, perFrame, tempo, screenCodes, order, palette, build, SOURCES, ASSETS } from '../../../../docs/play/c64demo/build.js';
import { pack, unpack, convert, render, W, H } from '../../../c64demo/pics.mjs';
import { header } from '../../../../docs/play/c64demo/analyse.js';
import { tinySid } from '../browser/fixtures.mjs';

const DOCS = new URL('../../../../docs/play/', import.meta.url);

test('the loader puts every block in place, whatever the layout', () => {
  // blocks low and high, one right under the top, the payload loading over some of them
  for (const spec of [[[0x400, 3000], [0x1000, 5000], [0xc000, 4096], [0xff00, 250]], [[0x0900, 20000]], [[0x2000, 100], [0x2064, 50], [0xe000, 8000]]]) {
    let seed = 7;
    const blocks = arrange(spec.map(([addr, n], i) => ({ name: `b${i}`, addr, bytes: Array.from({ length: n }, () => (seed = (seed * 75 + 74) % 65537) & 255) })));
    const pay = payload(blocks);
    assert.equal(pay.length % 256, 0, 'whole pages');
    const base = 0x0900;
    const prg = new Uint8Array(2 + (base - 0x801) + pay.length);
    prg.set(pay, 2 + base - 0x801);
    const m = simulate(prg, base, blocks);
    for (const b of blocks) assert.ok(b.bytes.every((v, i) => m[b.addr + i] === v), `${b.name} at $${b.addr.toString(16)}`);
  }
});

test('arrange joins touching blocks and refuses overlaps and the zero page', () => {
  assert.equal(arrange([{ name: 'a', addr: 0x1000, bytes: [1, 2] }, { name: 'b', addr: 0x1002, bytes: [3] }]).length, 1);
  assert.throws(() => arrange([{ name: 'a', addr: 0x1000, bytes: [1, 2] }, { name: 'b', addr: 0x1001, bytes: [3] }]), /overlaps/);
  assert.throws(() => arrange([{ name: 'a', addr: 0x80, bytes: [1] }]), /zero page/);
});

test('the planner keeps off the tune and finds a bank, code room and zero page', () => {
  const busy = new Uint8Array(256);
  busy.fill(1, 0xc0, 0xd0); // a tune at $C000-$CFFF
  const zp = new Uint8Array(256);
  zp.fill(1, 0x02, 0x40);
  const p = plan(busy, zp, 30);
  assert.ok(p.charset >= 0xe000 && p.screen >= 0xe000, `bank 3 above the tune: ${JSON.stringify(p)}`);
  assert.ok(p.code >= 0x400 && p.code + 30 * 256 <= 0xc000);
  assert.ok(p.zp >= 0x40);
  busy.fill(1, 4, 256);
  assert.throws(() => plan(busy, zp, 30), /no 16 KB bank|no room/);
});

test('note events: frames since the last in the high bits, the voices in the low', () => {
  const notes = new Uint8Array(100);
  notes[0] = 1;
  notes[3] = 6;
  notes[80] = 0xf4; // (the volume bits are ignored)
  assert.deepEqual(noteEvents(notes), [1, (3 << 3) | 6, 31 << 3, 31 << 3, (15 << 3) | 4, 0]);
});

test('a multispeed tune\'s notes are gathered per video frame', () => {
  const calls = Uint8Array.from([1, 0, 0, 0, 0, 2, 0, 4]); // four calls a frame
  assert.deepEqual([...perFrame(calls, 19656 / 4)].slice(0, 2), [1, 6]);
  assert.equal(perFrame(calls, 19656), calls, 'once a frame: as is');
});

test('the beat: a kick every 24 frames from frame 7, hats between', () => {
  const notes = new Uint8Array(3000);
  for (let i = 7; i < 3000; i += 24) notes[i] |= 1;
  for (let i = 19; i < 3000; i += 24) notes[i] |= 4;
  const t = tempo(notes);
  assert.equal(t.period, 24);
  assert.equal(t.phase, 7);
  assert.equal(t.bpm, 125);
});

test('screen codes: letters, digits and punctuation; accents dropped; the rest a space', () => {
  assert.deepEqual(screenCodes('Ab 1!é€'), [1, 2, 32, 49, 33, 5, 32]);
  assert.deepEqual(screenCodes('Hülsbeck Ø'), screenCodes('Hulsbeck O'));
});

const wasm = fs.existsSync(new URL('breadbin.wasm', DOCS)) && fs.existsSync(new URL('acme.wasm', DOCS));
test('the parts\' order: every part, the unicorns every third, its own per tune', () => {
  const a = order('Commando/Rob Hubbard');
  assert.equal(a.length, 18);
  assert.deepEqual([...new Set(a)].sort((x, y) => x - y), [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12]);
  assert.equal(a[8], 2);
  assert.equal(a[2], 2);
  assert.equal(a[5], 2);
  assert.deepEqual(order('Commando/Rob Hubbard'), a);
  const all = new Set(['Sanxion', 'Wizball', 'Parallax', 'Prince', 'Hat tune', 'Commando'].map((t) => order(t).join()));
  assert.ok(all.size > 2, 'tunes get different orders');
  assert.equal(order('Commando/Rob Hubbard', 2)[0], 2);
  // without the C scenes (no room for them): the rest, the unicorns still every third
  assert.deepEqual([...new Set(order('Commando/Rob Hubbard', undefined, false))].sort((x, y) => x - y), [0, 1, 2, 3, 4, 8, 11]);
  // with the pictures: Copenhagen and Zoner3d too
  assert.deepEqual([...new Set(order('Commando/Rob Hubbard', undefined, true, true))].sort((x, y) => x - y), [...Array(16).keys()]);
  // the flyover early: the second part (the first after the opening one)
  for (const t of ['Sanxion', 'Wizball', 'Commando']) assert.equal(order(t, undefined, true, true)[1], 15);
  assert.ok(!order('Commando', undefined, true, true, false).includes(15), 'no flyover without its world');
});

test('palettes: a tune keeps its own; tunes differ; the tables are whole', () => {
  const a = palette('Commando/Rob Hubbard');
  assert.deepEqual(palette('Commando/Rob Hubbard'), a);
  assert.equal(a.plasmacol.length, 256);
  assert.equal(a.bargrad.length, 80);
  assert.ok([...a.plasmacol, ...a.bargrad].every((c) => c >= 0 && c < 16));
  const all = new Set(['Commando', 'Sanxion', 'Wizball', 'Parallax', 'Prince', 'Hat tune', 'Delta', 'Monty'].map((t) => palette(t).n));
  assert.ok(all.size >= 3, 'tunes get different palettes');
});

test('a whole build: the test tune and the demo in one program that loads at $0801', { skip: !wasm && 'make web and make acme first' }, async () => {
  const env = { host_peek: () => 0, host_poke() {}, host_event() {} };
  const { instance } = await WebAssembly.instantiate(fs.readFileSync(new URL('breadbin.wasm', DOCS)), { env });
  const createAcme = (await import(new URL('acme.mjs', DOCS))).default;
  const bin = fs.readFileSync(new URL('acme.wasm', DOCS));
  const acme = (o) => createAcme({ ...o, instantiateWasm: (imports, ok) => (WebAssembly.instantiate(bin, imports).then((r) => ok(r.instance, r.module)), {}) });
  const sources = Object.fromEntries([...SOURCES.map((f) => [f, fs.readFileSync(new URL(`c64demo/${f}`, DOCS), 'utf8')]), ...ASSETS.map((f) => [f, fs.readFileSync(new URL(`c64demo/${f}`, DOCS))])]);
  const { Toolchain } = await import('../../../../docs/play/studio/toolchain.js');
  const cc = await Toolchain.load(); // the Studio's cc65, for the scenes in C
  const sid = tinySid({ songs: 1 });
  const r = await build({ sid, engine: instance.exports, acme, cc, sources, text: 'hello' });
  assert.deepEqual([...r.prg.subarray(0, 2)], [0x01, 0x08]);
  const h = header(sid);
  assert.equal(r.analysis.period, 19656);
  // nothing of the demo where the tune is
  const tune = [h.load >> 8, (h.end - 1) >> 8];
  // the pictures fit with the test tune: a bitmap in the VIC's bank, the packed pictures in a run of their own
  assert.ok(r.plan.pix && r.plan.bitmap && r.plan.pics, JSON.stringify(r.plan));
  assert.equal(r.plan.bitmap >> 14, r.plan.bank);
  for (const at of [r.plan.code, r.plan.cscenes, r.plan.notes, r.plan.screen, r.plan.charset, r.plan.sprites, r.plan.bitmap, r.plan.pics]) assert.ok(at >> 8 < tune[0] || at >> 8 > tune[1], `$${at.toString(16)}`);
  // the C block has a place of its own, and the demo calls its jump table there
  assert.ok(r.plan.cscenes >= 0x400);
  assert.notEqual(r.plan.cscenes, r.plan.code);
  await assert.rejects(build({ sid: Uint8Array.from([...Buffer.from('RSID'), ...sid.subarray(4)]), engine: instance.exports, acme, cc, sources }), /RSID/);
});

test('the pictures\' packing: what pack makes, unpack (and demo.asm) gives back', () => {
  let seed = 3;
  const noisy = Array.from({ length: 5000 }, () => (seed = (seed * 75 + 74) % 65537) & 7);
  for (const bytes of [new Uint8Array(0), new Uint8Array(7360), Uint8Array.from(noisy), Uint8Array.from({ length: 900 }, (_, i) => (i % 3 ? 5 : i & 255))]) {
    const p = pack(bytes);
    assert.equal(p.at(-1), 0x7f, 'the end marker');
    assert.deepEqual([...unpack(p).bytes], [...bytes]);
  }
  assert.ok(pack(new Uint8Array(7360)).length < 200, 'runs pack small');
});

test('a picture\'s conversion: each cell three colours and its lines\' background, as the C64 shows it', () => {
  const rgb = Array.from({ length: W * H }, (_, i) => [(i % W) * 1.5, (Math.floor(i / W)) * 1.3, 90]);
  const pic = convert(rgb, { dither: 0 });
  assert.equal(pic.bitmap.length, 7360);
  assert.equal(pic.screen.length, 920);
  assert.equal(pic.bg.length, H);
  assert.equal(render(pic).length, 320 * H * 3);
});

test('the planner finds a bitmap for the pictures in the VIC\'s bank, away from the tune', () => {
  const busy = new Uint8Array(256);
  busy.fill(1, 0x10, 0x20); // a tune at $1000-$1FFF
  const p = plan(busy, new Uint8Array(256), 30, 2, 20, undefined, 36);
  assert.ok(p.pix, JSON.stringify(p));
  assert.equal(p.bitmap >> 14, p.bank, 'in the VIC\'s bank');
  assert.equal(p.bitmap & 0x1fff, 0, 'on an 8 KB boundary');
  for (const [a, n] of [[p.charset, 8], [p.screen, 4], [p.sprites, 4], [p.code, 30], [p.pics, 36]]) assert.ok(a + n * 256 <= p.bitmap || a >= p.bitmap + 29 * 256, `$${a.toString(16)} clear of the bitmap`);
  // no room for a bitmap: no pictures, the rest as before
  const full = new Uint8Array(256);
  for (let b = 0; b < 4; b++) full.fill(1, b * 64 + 8, b * 64 + 40);
  const q = plan(full, new Uint8Array(256), 4, 0, 0, undefined, 36);
  assert.equal(q.pix, false);
});
