// shot - the C64 Demo's dev loop: run PRGs in breadbin's own vc64web (the
// page's emulator, Open ROMs) and save a screenshot of each after a while.
//   node tools/c64demo/shot.mjs <out dir> <seconds> file.prg...
import fs from 'node:fs';
import path from 'node:path';
import { serve, sleep } from '../studio/test/browser/harness.mjs';
import { launch } from './browser.mjs';

const [outDir, secs, ...prgs] = process.argv.slice(2);
const server = await serve();
const browser = await launch();
try {
  for (const f of prgs) {
    const page = await browser.newPage();
    const errors = [];
    page.on('pageerror', (e) => errors.push(e.message));
    await page.setViewport({ width: 1000, height: 760 });
    await page.goto(server.url + '#tunes');
    await page.waitForSelector('#tunes', { timeout: 20000 });
    const bytes = [...fs.readFileSync(f)];
    await page.evaluate(async (bytes, name) => {
      const m = await import('./emulator.js');
      m.launch('tune', { id: name, title: name, name: name + '.prg', bytes: Uint8Array.from(bytes) });
    }, bytes, path.basename(f, '.prg'));
    let frame;
    for (let i = 0; i < 200 && !frame; i++) {
      frame = page.frames().find((fr) => fr.url().includes('vc64web'));
      if (!frame) await sleep(100);
    }
    const shots = String(secs).split(',').map(Number);
    let at = 0;
    for (const s of shots) {
      await sleep((s - at) * 1000);
      at = s;
      const out = path.join(outDir, path.basename(f, '.prg') + '-' + s + 's.png');
      const stage = await page.$('#emu-stage');
      await stage.screenshot({ path: out });
      const regs = await frame.evaluate(() => [wasm_peek(0xd020), wasm_peek(0xd011), wasm_peek(0xd018), wasm_peek(0xdd00), wasm_peek(0xd01a)].map((v) => v.toString(16)));
      console.log(out, 'regs d020/d011/d018/dd00/d01a', regs.join(' '), errors.join(' | '));
    }
    await page.close();
  }
} finally {
  await browser.close();
  server.close();
}
