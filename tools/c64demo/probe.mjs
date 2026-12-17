// probe - run one PRG in vc64web and sample memory/registers over time (dev aid)
//   node tools/c64demo/probe.mjs file.prg addr[,addr...] [samples]
import fs from 'node:fs';
import { serve, sleep } from '../studio/test/browser/harness.mjs';
import { launch } from './browser.mjs';
const [f, addrs, n = 20] = process.argv.slice(2);
const server = await serve();
const browser = await launch();
try {
  const page = await browser.newPage();
  await page.goto(server.url + '#tunes');
  await page.waitForSelector('#tunes');
  await page.evaluate(async (bytes) => (await import('./emulator.js')).launch('demo', { title: 'probe', name: 'probe.prg', bytes: Uint8Array.from(bytes) }), [...fs.readFileSync(f)]);
  let frame;
  while (!(frame = page.frames().find((fr) => fr.url().includes('vc64web')))) await sleep(100);
  await sleep(6000);
  const list = addrs.split(',').map((a) => parseInt(a, 16));
  for (let i = 0; i < n; i++) {
    const v = await frame.evaluate((l) => l.map((a) => wasm_peek(a)), list);
    console.log(v.map((x) => x.toString(16).padStart(2, '0')).join(' '));
    await sleep(Number(process.env.GAP || 37));
  }
} finally {
  await browser.close();
  server.close();
}
