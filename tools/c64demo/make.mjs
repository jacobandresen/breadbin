// make - build a tune's C64 demo in Node, as the page does (for the dev loop:
// then shot.mjs). Starting from part `first` when given.
//   node tools/c64demo/make.mjs <tune.sid> <out.prg> [first part] [song]
import fs from 'node:fs';
import { build, SOURCES, ASSETS } from '../../docs/play/c64demo/build.js';

const DOCS = new URL('../../docs/play/', import.meta.url);
const [sidPath, out, first, song] = process.argv.slice(2);
const env = { host_peek: () => 0, host_poke() {}, host_event() {} };
const { instance } = await WebAssembly.instantiate(fs.readFileSync(new URL('breadbin.wasm', DOCS)), { env });
const createAcme = (await import(new URL('acme.mjs', DOCS))).default;
const bin = fs.readFileSync(new URL('acme.wasm', DOCS));
const acme = (o) => createAcme({ ...o, instantiateWasm: (imports, ok) => (WebAssembly.instantiate(bin, imports).then((r) => ok(r.instance, r.module)), {}) });
const sources = Object.fromEntries([...SOURCES.map((f) => [f, fs.readFileSync(new URL(`c64demo/${f}`, DOCS), 'utf8')]), ...ASSETS.map((f) => [f, fs.readFileSync(new URL(`c64demo/${f}`, DOCS))])]);
const { Toolchain } = await import('../../docs/play/studio/toolchain.js');
const cc = await Toolchain.load();
const r = await build({ sid: fs.readFileSync(sidPath), song: Number(song || 0), engine: instance.exports, acme, cc, sources, text: 'breadbin c64 demo', first: first === undefined ? undefined : Number(first), pix: !process.env.NOPIX });
fs.writeFileSync(out, r.prg);
fs.writeFileSync(out.replace(/\.prg$/, '.labels'), Object.entries(r.labels).sort((a, b) => a[1] - b[1]).map(([k, v]) => `${v.toString(16)} ${k}`).join('\n'));
const hx = (n) => '$' + n.toString(16);
console.log(out, r.prg.length, 'bytes; plan', JSON.stringify(Object.fromEntries(Object.entries(r.plan).filter(([k]) => k !== 'czp').map(([k, v]) => [k, typeof v === 'number' && v > 255 ? hx(v) : v]))));
