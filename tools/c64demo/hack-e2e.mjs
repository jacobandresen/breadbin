// hack-e2e - Tunes' "Hack": a tune's C64 demo opened as a Studio project in
// the Hack tab, built there and run on the Studio's C64; then a broken line in
// demo.asm and in scenes.c, to see the errors land on the right files.
//   node tools/c64demo/hack-e2e.mjs <out dir> "<tune name>"
import { serve, sleep } from '../studio/test/browser/harness.mjs';
import { launch } from './browser.mjs';
const [outDir, name] = process.argv.slice(2);
const server = await serve();
const browser = await launch();
try {
  const page = await browser.newPage();
  const errors = [];
  page.on('pageerror', (e) => errors.push(e.message));
  page.on('console', (m) => m.type() === 'error' && errors.push(m.text()));
  await page.setViewport({ width: 1400, height: 900 });
  await page.goto(server.url + '#tunes');
  await page.waitForSelector('#tunes .tune', { visible: true, timeout: 20000 });
  await page.evaluate((n) => [...document.querySelectorAll('#tunes .tune')].find((r) => r.querySelector('.tune-name').textContent === n).click(), name);
  await page.waitForFunction(() => !document.querySelector('#btn-c64-hack').disabled, { timeout: 30000 });
  const t0 = Date.now();
  await page.click('#btn-c64-hack');
  await page.waitForFunction(() => window.breadbinStudio?.lastBuild, { timeout: 90000 });
  const r = await page.evaluate(() => {
    const s = window.breadbinStudio;
    return { ok: s.lastBuild.ok, lang: s.meta.lang, name: s.meta.name, files: Object.keys(s.files), diag: s.diagnostics, info: s.ui.buildInfo.textContent };
  });
  console.log('built in the Hack tab in', Date.now() - t0, 'ms:', JSON.stringify(r));
  await sleep(9000);
  await page.screenshot({ path: outDir + '/hack-run.png' });
  // a mistake in the asm, then in the C: each error on its own file and line
  for (const [path, broken] of [['src/demo.asm', '        lda #nosuchlabel\n'], ['src/scenes.c', 'int broken = ;\n']]) {
    const d = await page.evaluate(async (path, broken) => {
      const s = window.breadbinStudio;
      const was = s.files[path];
      s.files[path] = broken + was;
      const b = await s.build();
      s.files[path] = was;
      return { ok: b.ok, diag: s.diagnostics.slice(0, 2) };
    }, path, broken);
    console.log(path, 'broken:', JSON.stringify(d));
  }
  console.log('errors:', errors.join(' | ') || 'none');
} finally {
  await browser.close();
  server.close();
}
