// look - a tune's demo built in the page (as "On C64" builds it) from part
// `first`, run in vc64web, screenshots at the given seconds.
//   node tools/c64demo/look.mjs <out prefix> "<tune name>" <first part> <seconds,...>
import { serve, sleep } from '../studio/test/browser/harness.mjs';
import { launch } from './browser.mjs';
const [out, name, first, secs] = process.argv.slice(2);
const server = await serve();
const browser = await launch();
try {
  const page = await browser.newPage();
  const errors = [];
  page.on('pageerror', (e) => errors.push(e.message));
  await page.setViewport({ width: 1200, height: 860 });
  await page.goto(server.url + '#tunes');
  await page.waitForSelector('#tunes .tune', { visible: true, timeout: 20000 });
  await page.evaluate((n) => [...document.querySelectorAll('#tunes .tune')].find((r) => r.querySelector('.tune-name').textContent === n).click(), name);
  await page.waitForFunction(() => !document.querySelector('#btn-c64').disabled, { timeout: 30000 });
  await page.evaluate(async (n, first) => {
    const { sid } = await import('./hvsc.js');
    const { verified } = await import('./catalogue.js');
    const tune = (await verified()).tunes.find((t) => t.name === n);
    const bytes = await sid(tune.hvsc);
    const { demoFor } = await import('./c64demo/index.js');
    const { launch } = await import('./emulator.js');
    const { prg } = await demoFor(bytes, { title: tune.name, author: tune.composer || '', text: 'breadbin c64 demo', first });
    launch('tune', { id: tune.id, title: tune.name, name: 'demo.prg', bytes: prg });
  }, name, Number(first));
  await page.waitForFunction(() => document.querySelector('#emu-stage iframe'), { timeout: 30000 });
  let at = 0;
  for (const s of secs.split(',').map(Number)) {
    await sleep((s - at) * 1000);
    at = s;
    await (await page.$('#emu-stage')).screenshot({ path: `${out}-${s}.png` });
    console.log(`${out}-${s}.png`);
  }
  if (errors.length) console.log('errors:', errors.join(' | '));
} finally {
  await browser.close();
  server.close();
}
