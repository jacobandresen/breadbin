// c64demo - the Tunes tab's "On C64": a tune's own C64 demo, built in the
// page (build.js) from the engine, ACME and the sources next to this file;
// and "Hack": the same demo as a Studio project (lang "c64demo"), its asm
// and C editable in the Hack tab, built by build.js from the project's files.

import { engineBytes } from '../engine.js';
import { build, SOURCES, ASSETS } from './build.js';

let sources = null;
let engine = null;
let cc = null;

const NO_HOST = { env: { host_peek: () => 0, host_poke() {}, host_event() {} } };

/** The c64demo files by name, fetched once (the pictures as bytes). */
const ownSources = () => (sources ??= Promise.all([...SOURCES, ...ASSETS].map(async (f) => {
  const r = await fetch(new URL(f, import.meta.url));
  if (!r.ok) throw new Error(`c64demo/${f} is missing`);
  return [f, ASSETS.includes(f) ? new Uint8Array(await r.arrayBuffer()) : await r.text()];
})).then(Object.fromEntries));

/** Build with `src` (the c64demo files by name): { prg, plan, header, analysis, labels }. */
async function buildWith(src, sid, opts) {
  engine ??= engineBytes().then((b) => WebAssembly.instantiate(b.slice(0), NO_HOST)).then((r) => r.instance.exports);
  // the Studio's cc65 (docs/play/studio, WebAssembly) for the scenes in C
  cc ??= import('../studio/toolchain.js').then((m) => m.Toolchain.load());
  const acme = (await import('../acme.mjs')).default;
  return build({ sid, ...opts, engine: await engine, acme, cc: await cc, sources: src });
}

/** The demo for `sid` (bytes) as a PRG: { prg, plan, header, analysis }. */
export async function demoFor(sid, { song = 0, text = '', title = '', author = '', first } = {}) {
  return buildWith(await ownSources(), sid, { song, text, title, author, first });
}

/** Where a c64demo file goes in a Studio project: the code in src/, the pictures in assets/. */
const projectPath = (f) => (ASSETS.includes(f) ? `pics/${f}` : `src/${f}`);

/**
 * The demo for `sid` as a Studio project (path -> text or bytes): the
 * sources, the pictures, the tune, and project.json saying how to build it.
 */
export async function projectFor(sid, { song = 0, text = '', title = '', author = '' } = {}) {
  const src = await ownSources();
  const files = Object.fromEntries(Object.entries(src).map(([f, d]) => [projectPath(f), d]));
  files['tune.sid'] = sid;
  files['project.json'] = JSON.stringify({ name: `${title} · C64 demo`, lang: 'c64demo', entry: 'src/demo.asm', tune: 'tune.sid', song, title, author, text }, null, 2) + '\n';
  files['README.md'] = `# ${title}: its C64 demo\n\nbreadbin's demo for ${title}${author ? ` by ${author}` : ''}, the tune played on the C64's SID.\n\n` +
    '- `src/demo.asm`: the demo (ACME): the interrupts, the music, the asm parts, the order\n' +
    '- `src/scenes.c`: the parts in C (cc65), called through `src/cstart.s`\n' +
    '- `src/stub.asm`: the loader that moves everything into place\n' +
    '- `pics/`: the pictures (multicolour bitmaps, packed)\n' +
    '- `tune.sid`: the tune\n\n' +
    '▶ Run builds it all as the Tunes tab does: the tune analysed, the memory planned around it, ACME and cc65, linked into one program.\n';
  return files;
}

/** Build a c64demo Studio project (`files`, `m` its project.json): the Studio's build result. */
export async function buildProject(files, m) {
  const src = {};
  for (const f of [...SOURCES, ...ASSETS]) {
    const d = files[projectPath(f)];
    if (d === undefined) throw new Error(`${projectPath(f)} is missing`);
    src[f] = d;
  }
  const sid = files[m.tune || 'tune.sid'];
  if (!sid || typeof sid === 'string') throw new Error(`${m.tune || 'tune.sid'} is missing`);
  // (project.json's "first": the part to start from, for working on one)
  return buildWith(src, sid, { song: m.song || 0, text: m.text || '', title: m.title || '', author: m.author || '', first: m.first });
}

export { projectPath };
