// coverage - build the demo for every PSID in tools/playtest/cache (or the
// first N): how many build, with the C scenes, with the pictures, with the flyover.
//   node tools/c64demo/coverage.mjs [N]
import fs from 'node:fs';
import { build, SOURCES, ASSETS } from '../../docs/play/c64demo/build.js';

const DOCS = new URL('../../docs/play/', import.meta.url);
const CACHE = new URL('../playtest/cache/', import.meta.url);
const env = { host_peek: () => 0, host_poke() {}, host_event() {} };
const { instance } = await WebAssembly.instantiate(fs.readFileSync(new URL('breadbin.wasm', DOCS)), { env });
const createAcme = (await import(new URL('acme.mjs', DOCS))).default;
const bin = fs.readFileSync(new URL('acme.wasm', DOCS));
const acme = (o) => createAcme({ ...o, instantiateWasm: (imports, ok) => (WebAssembly.instantiate(bin, imports).then((r) => ok(r.instance, r.module)), {}) });
const sources = Object.fromEntries([...SOURCES.map((f) => [f, fs.readFileSync(new URL(`c64demo/${f}`, DOCS), 'utf8')]), ...ASSETS.map((f) => [f, fs.readFileSync(new URL(`c64demo/${f}`, DOCS))])]);
const { Toolchain } = await import('../../docs/play/studio/toolchain.js');
const cc = await Toolchain.load();
const files = fs.readdirSync(CACHE).filter((f) => f.endsWith('.sid')).sort().slice(0, Number(process.argv[2] || 1e9));
const tally = { ok: 0, c: 0, pix: 0, vox: 0, failed: {} };
const noPix = [];
for (const f of files) {
  try {
    const r = await build({ sid: fs.readFileSync(new URL(f, CACHE)), engine: instance.exports, acme, cc, sources });
    tally.ok++;
    if (r.plan.c) tally.c++;
    if (r.plan.pix) tally.pix++;
    if (r.plan.pix && r.plan.picSet === 0) tally.vox++;
    else noPix.push(f);
  } catch (e) {
    const why = e.message.split('\n')[0].replace(/\d+/g, 'N');
    tally.failed[why] = (tally.failed[why] || 0) + 1;
  }
}
console.log(files.length, 'tunes:', JSON.stringify(tally, null, 1));
console.log('without pictures:', noPix.slice(0, 30).join(' '));
