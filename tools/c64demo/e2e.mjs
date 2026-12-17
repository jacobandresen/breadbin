// e2e - the whole path in the page: the Tunes tab, a tune played, "On C64",
// the demo built in the page and run in vc64web; screenshots of it.
//   node tools/c64demo/e2e.mjs <out dir> "<tune name>" [seconds,...]
import { serve, sleep } from '../studio/test/browser/harness.mjs';
import { launch } from './browser.mjs';
const [outDir, name, secs = '8'] = process.argv.slice(2);
const server = await serve();
const browser = await launch();
try {
  const page = await browser.newPage();
  const errors = [];
  page.on('pageerror', (e) => errors.push(e.message));
  page.on('console', (m) => m.type() === 'error' && errors.push(m.text()));
  await page.setViewport({ width: 1200, height: 860 });
  await page.evaluateOnNewDocument(() => {
    window.__toasts = [];
    new MutationObserver((ms) => ms.forEach((m) => m.addedNodes.forEach((n) => n.textContent && /toast/.test(n.className || '') && window.__toasts.push(n.textContent)))).observe(document, { childList: true, subtree: true });
  });
  await page.goto(server.url + '#tunes');
  await page.waitForSelector('#tunes .tune', { visible: true, timeout: 20000 });
  await page.evaluate((n) => [...document.querySelectorAll('#tunes .tune')].find((r) => r.querySelector('.tune-name').textContent === n).click(), name);
  await page.waitForFunction(() => !document.querySelector('#btn-c64').disabled, { timeout: 30000 }).catch(async (e) => {
    console.log('never enabled; errors:', errors, await page.evaluate(() => [document.querySelector('.toast')?.textContent, document.querySelector('#now-playing').textContent, document.querySelector('#btn-share').disabled]));
    throw e;
  });
  console.log('playing; building');
  const t0 = Date.now();
  await page.click('#btn-c64');
  await page.waitForFunction(() => document.querySelector('#emu-stage iframe'), { timeout: 30000 }).catch(async (e) => {
    console.log('no emulator; errors:', errors, await page.evaluate(() => [[...document.querySelectorAll('.toast')].map((t) => t.textContent), document.querySelector('#btn-c64').textContent, document.querySelector('#emu').hidden, document.querySelector('#emu-stage').innerHTML.slice(0, 300), window.__toasts]));
    throw e;
  });
  console.log('built and launched in', Date.now() - t0, 'ms');
  let at = 0;
  for (const s of secs.split(',').map(Number)) {
    await sleep((s - at) * 1000);
    at = s;
    const out = `${outDir}/e2e-${s}s.png`;
    await (await page.$('#emu-stage')).screenshot({ path: out });
    console.log(out);
  }
  console.log('errors:', errors.join(' | ') || 'none', '| toast:', await page.evaluate(() => document.querySelector('.toast')?.textContent || ''));
} finally {
  await browser.close();
  server.close();
}
