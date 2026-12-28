// The Studio on a phone (its @layer phone, and phone-editor.js): every mode at
// the sizes phones have, worked with a finger. The C64's keyboard is the menu:
// F1 to F6 are the modes, F7 runs.
import test from 'node:test';
import assert from 'node:assert/strict';
import { setup, openStudio, online, c64, sleep } from './harness.mjs';

const offline = !(await online()) && 'the Open ROMs (on the internet) are not reachable';
const { server, browser } = await setup();

/** The Studio on a phone of this size, on the empty game. */
async function phone(width = 390, height = 844, opts = {}) {
  const page = await openStudio(browser, server.url, { width, height, touch: true, ...opts });
  await page.evaluate(() => (localStorage.setItem('breadbin.studio.welcomed', 'true'), window.breadbinStudio.openExample('blank', { quiet: true })));
  await page.$eval('.studio-banner', (b) => (b.hidden = true));
  return page;
}
const fkey = (page, id) => page.tap(`.studio-fkey[data-key=${id}]`);
const pageTab = (page, n) => page.tap(`.studio-page:nth-child(${n})`);
const visible = (page, sel) => page.evaluate((s) => !!document.querySelector(s)?.offsetParent, sel);
const file = (page, path) => page.evaluate((p) => window.breadbinStudio.files[p], path);
const mode = (page) => page.$eval('.studio', (e) => [e.dataset.view, e.dataset.page, e.querySelector('.studio-fkey[aria-pressed=true]')?.dataset.key]);

/** What a finger can't use on the screen as it is: [] when all is well. */
const audit = (page) => page.evaluate(() => {
  const out = [];
  if (document.documentElement.scrollWidth > innerWidth) out.push(`the page is ${document.documentElement.scrollWidth} wide`);
  const root = document.querySelector('dialog[open]') ?? document.querySelector('.studio');
  const clipped = (e, y) => {
    let p = e.parentElement;
    while (p && (getComputedStyle(p).overflowY === 'visible' || (y > p.getBoundingClientRect().top && y < p.getBoundingClientRect().bottom))) p = p.parentElement;
    return p ? /hidden|clip/.test(getComputedStyle(p).overflowY) : y > innerHeight;
  };
  const check = (e) => {
    const r = e.getBoundingClientRect();
    if (!r.width || !e.checkVisibility({ visibilityProperty: true })) return;
    const name = `${e.className || e.tagName} "${(e.textContent || e.title).trim().slice(0, 16)}"`;
    if (r.left < -1 || r.right > innerWidth + 1) out.push(`${name}: off the screen`);
    if (r.height < 43.5 || r.width < 36) out.push(`${name}: ${Math.round(r.width)}x${Math.round(r.height)}`);
    if (e.matches('button') && e.scrollWidth > e.clientWidth + 1) out.push(`${name}: its label cut`);
    if (e.matches('input, textarea, select') && parseFloat(getComputedStyle(e).fontSize) < 16) out.push(`${name}: iOS zooms in on type under 16px`);
    if (clipped(e, (r.top + r.bottom) / 2)) out.push(`${name}: out of reach`);
  };
  root.querySelectorAll('button, a, select, summary, textarea, input:not([type=checkbox], [type=range])').forEach(check);
  return out;
});

for (const [width, height] of [[360, 640], [390, 844], [412, 915], [844, 390]]) {
  test(`a phone, ${width}x${height}: every page of every mode fits, and a finger can hit its keys`, { timeout: 120000 }, async () => {
    const page = await phone(width, height);
    const bad = [];
    for (const id of ['code', 'sprites', 'tiles', 'map', 'music', 'card']) {
      await fkey(page, id);
      const pages = await page.$$eval('.studio-page', (p) => p.length);
      assert.ok(pages >= 2, `${id} has its pages`);
      for (let n = 1; n <= pages; n++) {
        await pageTab(page, n);
        await sleep(100);
        assert.equal((await mode(page))[2], id);
        bad.push(...(await audit(page)).map((x) => `${id}, page ${n}: ${x}`));
      }
    }
    // a lesson over the code, in a project with a long name
    const lesson = await page.evaluate(async () => {
      const { LESSONS } = await import('./studio/lessons.js');
      await window.breadbinStudio.startLesson(LESSONS[0].id);
      document.querySelector('.studio-project-name').textContent = 'A game with quite a long name';
      const top = (s) => document.querySelector(s).getBoundingClientRect().top;
      return { shown: !!document.querySelector('.studio-lesson').offsetParent, oneLine: top('.studio-helpbtn') === top('.studio-back') };
    });
    assert.deepEqual(lesson, { shown: true, oneLine: true });
    bad.push(...(await audit(page)).map((x) => `the lesson: ${x}`));
    for (const open of ['openPicker', 'openHelp']) {
      await page.evaluate((o) => void window.breadbinStudio[o](), open);
      await page.waitForSelector('dialog[open]');
      bad.push(...(await audit(page)).map((x) => `${open}: ${x}`));
      await page.tap('dialog[open] .close');
      await page.waitForFunction(() => !document.querySelector('dialog[open]'));
    }
    assert.deepEqual(bad, []);
    assert.deepEqual(page.errors, []);
  });
}

test('a phone: typing C, with the keyboard up: the keys for its signs, a new line indented, the line in sight', async () => {
  const page = await phone();
  await page.tap('.studio-code-text');
  await page.waitForSelector('.studio-code-keys', { visible: true });
  assert.equal(await visible(page, '.studio-fkeys'), false, 'the menu makes room');
  await page.$eval('.studio-code-text', (t) => { const at = t.value.indexOf('  for (;;) {') + 12; t.setSelectionRange(at, at); });
  await page.setViewport({ width: 390, height: 844 - 330, isMobile: true, hasTouch: true }); // (what the keyboard leaves)
  await page.keyboard.press('Enter');
  await page.keyboard.type('if');
  for (const k of ['(', ')', '{']) await page.tap(`.studio-code-keys [data-key="${k}"]`);
  await page.keyboard.press('Enter');
  await page.tap('.studio-code-keys [data-key="}"]');
  assert.match(await file(page, 'src/main.c'), / {2}for \(;;\) \{\n {4}if\(\)\{\n {4}\}\n/, 'typed, indented, the } a step back out');
  const [line, over, under] = await page.evaluate(() => {
    const n = window.breadbinStudio.files['src/main.c'].split('\n').findIndex((l) => l.includes('if(){'));
    const row = document.querySelector('.studio-code-lines').children[n + 1].getBoundingClientRect();
    return [row.top, document.querySelector('.studio-bar').getBoundingClientRect().bottom, document.querySelector('.studio-code-keys').getBoundingClientRect().top - row.height];
  });
  assert.ok(line >= over && line <= under, `the line at ${line}, between ${over} and ${under}`);
  assert.deepEqual(await audit(page), []);
  await page.tap('.studio-code-keys [data-key="UNDO"]');
  assert.doesNotMatch(await file(page, 'src/main.c'), /if\(\)\{\n {4}\}/, 'UNDO takes it back');
  await page.tap('.studio-code-keys [data-key="DONE"]');
  await page.waitForSelector('.studio-fkeys', { visible: true, timeout: 5000 }); // the menu again
  assert.deepEqual(page.errors, []);
});

test('a phone: an error shows on its line, as BASIC says it; the list has them all, and goes to them', { timeout: 120000 }, async () => {
  const page = await phone();
  await page.evaluate(() => window.breadbinStudio.applyFiles({ 'src/main.c': window.breadbinStudio.files['src/main.c'].replace('bb_init();', 'bb_init()') }));
  await fkey(page, 'run');
  await page.waitForSelector('.studio-code-problem:not([hidden])', { timeout: 60000 });
  assert.match(await page.$eval('.studio-code-problem', (e) => e.textContent), /^\?Error in \d+: ';' expected/);
  assert.deepEqual(await mode(page), ['work', 'work', 'code'], 'at the code, not the C64');
  const seen = () => page.evaluate(() => { const l = document.querySelector('.studio-code-lines .error')?.getBoundingClientRect(); return !!l && l.top > 90 && l.bottom < innerHeight - 100; });
  await page.waitForFunction(() => document.querySelector('.studio-code-scroll').scrollTop > 0);
  assert.ok(await seen(), 'the line in sight');
  await page.tap('.studio-code-problem');
  await page.$eval('.studio-code-scroll', (s) => (s.scrollTop = 0));
  await page.tap('.studio-problem.error');
  await page.waitForFunction(() => document.querySelector('.studio-code-scroll').scrollTop > 0);
  assert.ok(await seen(), 'and from the list');
  assert.deepEqual(page.errors, []);
});

test('a phone: a finger draws a sprite and a tile, paints and erases the map, and the page stays put', async () => {
  const page = await phone();
  const drag = async (sel, from, to) => {
    const at = await page.$eval(sel, (c, pts) => { const r = c.getBoundingClientRect(); return pts.map(([x, y]) => [r.left + x * r.width, r.top + y * r.height]); }, [from, to]);
    await page.touchscreen.touchStart(...at[0]);
    for (let i = 1; i <= 8; i++) await page.touchscreen.touchMove(at[0][0] + ((at[1][0] - at[0][0]) * i) / 8, at[0][1] + ((at[1][1] - at[0][1]) * i) / 8);
    await page.touchscreen.touchEnd(); // (a quick stroke: the tap after it still counts)
  };
  for (const [id, sel, asset] of [['sprites', '.studio-sprites .studio-paint', 'sprites'], ['tiles', '.studio-tiles .studio-paint', 'tiles'], ['map', '.studio-map .studio-room', 'map']]) {
    await fkey(page, id);
    await page.waitForFunction((s) => document.querySelector(s)?.getBoundingClientRect().width > 300, { timeout: 5000 }, sel);
    const before = await file(page, `assets/${asset}.json`);
    await drag(sel, [0.1, 0.2], [0.8, 0.3]);
    const drawn = await file(page, `assets/${asset}.json`);
    assert.notEqual(drawn, before, `${id}: drawn`);
    assert.deepEqual(await page.evaluate(() => [scrollX, scrollY]), [0, 0], `${id}: nothing scrolled`);
  }
  const drawn = await file(page, 'assets/map.json');
  const erase = await page.evaluateHandle(() => [...document.querySelectorAll('.studio-map .studio-toolbtn')].find((b) => /erase/i.test(b.textContent)));
  await erase.tap();
  await drag('.studio-map .studio-room', [0.1, 0.2], [0.8, 0.3]);
  assert.notEqual(await file(page, 'assets/map.json'), drawn, 'ERASE takes tiles away');
  assert.deepEqual(page.errors, []);
});

test('a phone: a note from the piano under the pattern', async () => {
  const page = await phone();
  await fkey(page, 'music');
  const before = await file(page, 'assets/music.json');
  const key = await page.evaluateHandle(() => [...document.querySelectorAll('.studio-padkeys button')].find((b) => b.textContent.trim() === 'F'));
  await key.tap();
  await page.waitForFunction((b) => window.breadbinStudio.files['assets/music.json'] !== b, {}, before);
  assert.match(await page.$eval('.studio-tracker', (t) => t.textContent), /F-\d/);
  assert.deepEqual(page.errors, []);
});

test('a phone: F7 runs the game with the stick and FIRE under it; F1 is the code again, F7 the game', { skip: offline, timeout: 120000 }, async () => {
  const page = await phone();
  await fkey(page, 'run');
  await page.waitForFunction(() => window.breadbinStudio.session?.started, { timeout: 60000 });
  const c = await c64(page);
  await c.until(async () => /HELLO/.test(await c.row(1)));
  assert.deepEqual(await mode(page), ['game', 'work', 'run']);
  assert.ok(await visible(page, '.studio-deck blip-deck'));
  assert.equal(await visible(page, '.studio-work'), false);
  for (const n of [1, 2, 3]) {
    await pageTab(page, n);
    await sleep(100);
    assert.deepEqual(await audit(page), [], `the C64, page ${n}`);
  }
  await fkey(page, 'code');
  assert.ok(await visible(page, '.studio-code-text'));
  assert.equal(await visible(page, '.studio-stage'), false);
  assert.match(await page.$eval('.studio-fkey[data-key=run]', (e) => e.textContent), /Game/, 'it still runs');
  await fkey(page, 'run');
  assert.deepEqual((await mode(page))[0], 'game');
  assert.deepEqual(page.errors, []);
});

test('a phone: Hack on another game puts its code in front, the last one stopped', { timeout: 120000 }, async () => {
  const page = await phone();
  await fkey(page, 'run');
  await page.waitForFunction(() => document.querySelector('.studio').dataset.view === 'game', { timeout: 60000 });
  await page.evaluate(() => (location.hash = '#studio/bouncer'));
  await page.waitForFunction(() => window.breadbinStudio.key === 'browser:bouncer' && document.querySelector('.studio').dataset.view === 'work');
  assert.ok(await visible(page, '.studio-code-text'));
  assert.equal(await page.evaluate(() => !!window.breadbinStudio.session), false);
  await page.waitForFunction(() => /bat_speed/.test(document.querySelector('.studio-code-lines .at')?.textContent) && document.querySelector('.studio-code-scroll').scrollTop > 0); // at a number to change
});

test('a phone: a line number tapped is a breakpoint; the game stops there, at the debugger; the code shows the line', { skip: offline, timeout: 120000 }, async () => {
  const page = await phone();
  const line = await page.evaluate(() => {
    const s = window.breadbinStudio;
    const n = s.files['src/main.c'].split('\n').findIndex((l) => l.includes('bb_frame();')) + 1;
    s.openFile('src/main.c', { line: n });
    return n;
  });
  await page.waitForFunction(() => document.querySelector('.studio-code-scroll').scrollTop > 0);
  const row = `.studio-code-lines > :nth-child(${line})`;
  const at = await page.$eval(row, (e) => { const r = e.getBoundingClientRect(); return [r.left + 16, r.top + 10]; });
  await page.touchscreen.tap(...at);
  await page.waitForSelector(`${row}.break`);
  await fkey(page, 'run');
  await page.waitForFunction((n) => document.querySelector('.studio-dbg-where').textContent.includes(`main.c:${n}`), { timeout: 60000 }, line);
  assert.deepEqual(await mode(page), ['game', 'setup', 'run']);
  assert.deepEqual(await audit(page), []);
  await page.tap('.studio-dbg-where');
  await page.waitForSelector(`${row}.at`, { visible: true });
  assert.deepEqual(page.errors, []);
});

test('a narrow window with a mouse: the same pages, around the full editor, which leaves them in sight', { timeout: 120000 }, async () => {
  for (const [width, height] of [[700, 800], [844, 390]]) {
    const page = await phone(width, height, { touch: false });
    // the workbench takes the focus a few seconds in (that used to scroll the view to it)
    await page.waitForFunction(() => document.activeElement?.classList.contains('studio-vscode-frame'), { timeout: 60000 });
    await sleep(1500);
    assert.equal(await page.$eval('#studio', (v) => v.scrollTop), 0);
    assert.equal(await visible(page, '.studio-code'), false);
    const [bar, keys, editor] = await page.evaluate(() => ['.studio-bar', '.studio-fkeys', '.studio-vscode'].map((s) => document.querySelector(s).getBoundingClientRect().toJSON()));
    assert.ok(bar.top >= 0 && keys.bottom <= height && keys.right <= width, 'the bar and the keys in sight');
    assert.ok(editor.height > height / 2, `the editor ${editor.height} high`);
    assert.deepEqual(page.errors, []);
    await page.close();
  }
});
