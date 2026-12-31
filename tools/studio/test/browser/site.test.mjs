// breadbin's player site (docs/play) in a browser: the boot screen, the tabs
// and their addresses, Back, search, the cards, at a phone's, a tablet's and a
// desktop's width. Offline: openSite cuts the network but for the test server,
// so the covers fall back to their pictures and nothing is downloaded.
import fs from 'node:fs';
import test from 'node:test';
import assert from 'node:assert/strict';
import { openSite, sleep, setup } from './harness.mjs';

const { server, browser } = await setup();

const TABS = ['games', 'tunes', 'demos', 'studio'];
/** Which view shows, which tab says it is selected, the search's placeholder. */
const state = (page) => page.evaluate(() => ({
  shown: [...document.querySelectorAll('#games, #tunes, #demos, #studio')].filter((v) => !v.hidden).map((v) => v.id),
  selected: [...document.querySelectorAll('.tab[aria-selected="true"]')].map((t) => t.dataset.tab),
  placeholder: document.querySelector('#search').placeholder,
  searchVisible: document.querySelector('#search').checkVisibility(),
  hash: location.hash,
}));

const GAMES = 13;

test('the boot screen gives way to the Games shelf, which has breadbin\'s own games, each with its card and a Hack button', async () => {
  const page = await openSite(browser, server.url);
  await page.waitForSelector('#boot.done', { timeout: 6000 });
  await page.waitForSelector('#games .card', { visible: true, timeout: 10000 });
  const titles = await page.$$eval('#games .card .card-title', (l) => l.map((e) => e.textContent));
  assert.equal(titles.length, GAMES, titles.join(' '));
  assert.equal(await page.$eval('#games .card[title="Defender"]', (c) => c.innerText.trim().split(/\n+/).at(-1)), '2026 · Blip');
  assert.equal((await page.$$('#games .game-hack')).length, GAMES);
  assert.equal(await page.$eval('#games .blip-link a', (a) => a.href), 'https://jacobandresen.github.io/blip/', 'and the way to the Blip games under them');
  await page.waitForFunction((n) => document.querySelectorAll('#games .art img.loaded').length === n, {}, GAMES);
  assert.deepEqual(page.blocked.filter((u) => /archive\.org|libretro/.test(u)), [], 'nothing from outside');
  assert.deepEqual((await state(page)).shown, ['games']);
  assert.deepEqual(page.errors, []);
});

test('the tabs: each shows its view alone, says so, and is an address of its own', async () => {
  const page = await openSite(browser, server.url);
  for (const tab of TABS) {
    await page.click(`.tab[data-tab="${tab}"]`);
    await page.waitForFunction((t) => location.hash === `#${t}` && !document.querySelector(`#${t}`).hidden, {}, tab);
    const s = await state(page);
    assert.deepEqual(s.shown, [tab], `${tab}: only its view`);
    assert.deepEqual(s.selected, [tab], `${tab}: its tab selected`);
    const searched = tab === 'games' || tab === 'demos'; // (the tunes list has a filter of its own)
    assert.equal(s.searchVisible, searched, `${tab}: the search ${searched ? 'there' : 'hidden'}`);
  }
  assert.deepEqual(page.errors, []);
});

test('Back and Forward go through the tabs; an address opens its tab; an unknown one is Games', async () => {
  const page = await openSite(browser, server.url, { hash: 'demos' });
  assert.deepEqual((await state(page)).shown, ['demos']);
  await page.click('.tab[data-tab="tunes"]');
  await page.waitForFunction(() => location.hash === '#tunes');
  await page.goBack();
  await page.waitForFunction(() => !document.querySelector('#demos').hidden);
  assert.deepEqual((await state(page)).selected, ['demos']);
  await page.goForward();
  await page.waitForFunction(() => !document.querySelector('#tunes').hidden);
  await page.evaluate(() => (location.hash = '#nowhere'));
  await page.waitForFunction(() => !document.querySelector('#games').hidden);
  assert.deepEqual((await state(page)).selected, ['games']);
});

test('Hack opens the game in the Studio, and its address too; a game that isn\'t there says so', async () => {
  const page = await openSite(browser, server.url);
  await (await page.waitForSelector('.game-hack[href="#studio/defender"]', { visible: true })).click();
  await page.waitForFunction(() => window.breadbinStudio?.key === 'browser:defender', { timeout: 30000 });
  assert.deepEqual((await state(page)).shown, ['studio']);
  assert.equal((await state(page)).hash, '#studio');
  await page.waitForFunction(() => /^Built/.test(document.querySelector('.studio-buildinfo').textContent), { timeout: 60000 }); // it starts by itself
  await page.evaluate(() => (location.hash = '#studio/kubo'));
  await page.waitForFunction(() => window.breadbinStudio.key === 'browser:kubo');
  await page.evaluate(() => (location.hash = '#studio/nothing'));
  await page.waitForFunction(() => /no game called nothing/.test(document.querySelector('#toast').textContent));
  assert.deepEqual(page.errors, []);
});

test('a link to a game that is gone from the shelf says so', async () => {
  const page = await openSite(browser, server.url, { hash: 'games/no-such-game/play' });
  await page.waitForFunction(() => /isn't on the Games shelf/.test(document.querySelector('#toast').textContent));
  assert.ok(await page.$eval('#emu', (e) => e.hidden));
});

test('search: the placeholder fits the tab; words narrow the games; nothing found says so; empty is the shelf again', async () => {
  const page = await openSite(browser, server.url);
  await page.waitForSelector('#games .card', { visible: true });
  assert.equal((await state(page)).placeholder, 'Search games…');
  await page.click('#search');
  await page.keyboard.type('defen');
  await page.waitForSelector('#games .results .card', { visible: true });
  const hits = await page.$$eval('#games .results .card-title', (l) => l.map((e) => e.textContent));
  assert.deepEqual(hits, ['Defender']);
  assert.ok(await page.$eval('#games .shelves', (e) => e.hidden), 'the shelf steps aside');
  await page.click('#search', { count: 3 });
  await page.keyboard.type('zzqx nothing');
  await page.waitForFunction(() => /Nothing here matches/.test(document.querySelector('#games .results')?.textContent || ''));
  await page.click('#search', { count: 3 });
  await page.keyboard.press('Backspace');
  await page.waitForFunction(() => !document.querySelector('#games .results') && !document.querySelector('#games .shelves').hidden);
  // each tab keeps its own term
  await page.keyboard.type('brutal');
  await page.click('.tab[data-tab="demos"]');
  await page.waitForFunction(() => document.querySelector('#search').placeholder === 'Search demos…');
  assert.equal(await page.$eval('#search', (e) => e.value), '');
  await page.click('.tab[data-tab="games"]');
  await page.waitForFunction(() => document.querySelector('#search').value === 'brutal');
  assert.deepEqual(page.errors, []);
});

test('search from the keyboard: "/" goes to it, and in Classic so does any letter; Enter leaves it with the results', async () => {
  const page = await openSite(browser, server.url, { hash: 'demos' });
  await page.waitForSelector('#demos .card', { visible: true });
  await page.keyboard.press('/');
  assert.ok(await page.evaluate(() => document.activeElement.id === 'search'), '"/" focuses the search');
  await page.keyboard.press('Escape');
  await page.evaluate(() => document.activeElement.blur());
  await page.keyboard.type('brutal');
  await page.waitForSelector('#demos .results .card', { visible: true });
  assert.equal(await page.$eval('#search', (e) => e.value), 'brutal', 'the letters went into it');
  await page.keyboard.press('Enter');
  assert.ok(await page.evaluate(() => document.activeElement.id !== 'search'), 'Enter puts it away');
  assert.ok(await page.$('#demos .results .card'), 'the results stay');
});

for (const [name, width, height, touch] of [['a phone', 390, 844, true], ['a tablet', 768, 1024, true], ['a desktop', 1500, 920, false]]) {
  test(`at ${name}'s width (${width}): every tab shows, nothing wider than the screen, no errors`, async () => {
    const page = await openSite(browser, server.url, { width, height, touch });
    for (const tab of TABS) {
      await page.evaluate((t) => (location.hash = `#${t}`), tab);
      await page.waitForFunction((t) => !document.querySelector(`#${t}`).hidden, {}, tab);
      if (tab !== 'studio') await page.waitForFunction((t) => document.querySelector(`#${t}`).textContent.trim().length > 0, { timeout: 10000 }, tab);
      await sleep(300);
      const over = await page.evaluate(() => document.scrollingElement.scrollWidth - innerWidth);
      assert.ok(over <= 1, `${tab}: the page is ${over}px wider than the screen`);
      // (the Studio on a phone has the whole screen: its ← key goes back to the tabs)
      if (tab === 'studio' && width <= 900) {
        await page.waitForSelector('.studio-back', { visible: true });
        await page.tap('.studio-back');
        await page.waitForFunction(() => !document.querySelector('#games').hidden);
      }
      const tabsShown = await page.$$eval('.tab', (l) => l.every((t) => t.getBoundingClientRect().width > 0));
      assert.ok(tabsShown, `${tab}: all four tabs on screen`);
    }
    assert.deepEqual(page.errors, []);
  });
}

test('a shelf with more than it shows: Show All lays out every card, Show Less folds it back', async () => {
  const page = await openSite(browser, server.url, { hash: 'demos' });
  const shelf = await page.waitForSelector('#demos .shelf:has(.shelf-head .key.pill:not([hidden]))', { timeout: 10000 });
  const count = () => shelf.evaluate((s) => s.querySelectorAll('.card:not(.skeleton)').length);
  const before = await count();
  const toggle = await shelf.$('.shelf-head .key.pill');
  assert.match(await toggle.evaluate((b) => b.textContent), /Show All \(\d+\)/);
  await toggle.click();
  await page.waitForFunction((s) => s.querySelector('.grid') && /Show Less/.test(s.querySelector('.shelf-head .key.pill').textContent), {}, shelf);
  assert.ok((await count()) >= before, `no card lost: ${before} -> ${await count()}`);
  await toggle.click();
  await page.waitForFunction((s) => s.querySelector('.row'), {}, shelf);
});

test('from the keyboard: Tab reaches a card, Enter starts it in fullscreen; offline it says why and offers Try again; closing gives the focus back', async () => {
  const page = await openSite(browser, server.url, { hash: 'demos' });
  await page.waitForSelector('#demos .card:not(.skeleton)', { visible: true });
  for (let i = 0; i < 40 && !(await page.evaluate(() => document.activeElement?.matches('#demos .card'))); i++) await page.keyboard.press('Tab');
  const title = await page.evaluate(() => document.activeElement?.matches('#demos .card') && document.activeElement.title);
  assert.ok(title, 'Tab reached a card');
  await page.keyboard.press('Enter');
  await page.waitForFunction(() => !document.querySelector('#emu').hidden && document.fullscreenElement?.id === 'emu', { timeout: 5000 });
  assert.equal(await page.$eval('#emu-title', (e) => e.textContent.toUpperCase().replace(/\s+/g, ' ').trim().length > 0), true, 'the title in the bar');
  // the network is cut off in the tests: the download fails, and the player says so
  await page.waitForSelector('#emu-stage .emu-error', { timeout: 20000 });
  assert.match(await page.$eval('#emu-stage .emu-error', (e) => e.textContent), /LOAD ERROR/);
  assert.ok(await page.$('#emu-stage .emu-error button'), 'Try again');
  assert.ok(page.blocked.length > 0, 'it did try to fetch the demo');
  await page.click('#emu-close');
  await page.waitForFunction(() => document.querySelector('#emu').hidden && !document.fullscreenElement);
  await page.waitForFunction((t) => document.activeElement?.title === t, { timeout: 2000 }, title);
  assert.deepEqual(page.errors, []);
});

test('a link to a demo (#demos/<id>) starts it; closing it leaves the Demos shelf, not the link', async () => {
  const page = await openSite(browser, server.url, { hash: 'demos/Brutal_III_1990-12_Light' });
  await page.waitForFunction(() => !document.querySelector('#emu').hidden, { timeout: 10000 });
  assert.match(await page.$eval('#emu-title', (e) => e.textContent), /brutal/i);
  assert.equal(await page.evaluate(() => location.hash), '#demos', 'the address is the shelf\'s');
  await page.click('#emu-close');
  await page.waitForFunction(() => document.querySelector('#emu').hidden);
  assert.deepEqual((await state(page)).shown, ['demos']);
});

test('without the playtested list (verified.json not there) the shelves say so, the boot screen still goes, the tabs still work', async () => {
  const page = await openSite(browser, server.url, { missing: /verified\.json$/ });
  await page.waitForSelector('#boot.done', { timeout: 6000 });
  await page.click('.tab[data-tab="tunes"]');
  await page.waitForFunction(() => !document.querySelector('#tunes').hidden);
  await page.click('.tab[data-tab="games"]');
  await page.waitForFunction(() => !document.querySelector('#games').hidden);
  const text = await page.$eval('#games', (e) => e.textContent);
  assert.ok(!/undefined|NaN|\[object/.test(text), `no garbage on the shelf: ${text.slice(0, 200)}`);
});

test('Tunes: the playtested tunes on shelves; words, a shelf and a decade narrow them, the count says how many, and Clear gives them all back', async () => {
  const page = await openSite(browser, server.url, { hash: 'tunes' });
  await page.waitForSelector('#tunes .tune', { visible: true, timeout: 10000 });
  const visible = () => page.$$eval('#tunes .tune', (l) => l.filter((r) => !r.hidden).map((r) => r.textContent));
  const count = () => page.$eval('.tune-count', (e) => e.textContent);
  const { tunes } = JSON.parse(fs.readFileSync(new URL('../../../../docs/play/verified.json', import.meta.url), 'utf8'));
  assert.equal((await visible()).length, tunes.length, 'every playtested tune');
  assert.equal(await count(), `${tunes.length} tunes`);
  assert.equal(await page.$eval('.search', (e) => getComputedStyle(e).display), 'none', 'one search on the Tunes tab: its own');
  // a shelf: an option each (and All), and only its tunes then
  const shelves = [...new Set(tunes.map((t) => t.shelf))];
  assert.equal(await page.$$eval('.tune-shelf option', (o) => o.length), shelves.length + 1, 'an option per shelf, and All');
  await page.select('.tune-shelf', shelves.at(-1));
  const onShelf = tunes.filter((t) => t.shelf === shelves.at(-1)).length;
  await page.waitForFunction((n) => [...document.querySelectorAll('#tunes .tune')].filter((r) => !r.hidden).length === n, {}, onShelf);
  assert.equal(await count(), `${onShelf} of ${tunes.length} tunes`);
  assert.equal(await page.$$eval('.tune-section', (h) => h.filter((e) => !e.hidden).length), 1, 'the other shelves fold away');
  await page.select('.tune-shelf', '');
  // words: every one must match; a decade narrows them more, and pressed again lets go
  await page.type('.tune-search', 'hubbard');
  await page.waitForFunction((n) => [...document.querySelectorAll('#tunes .tune')].filter((r) => !r.hidden).length < n, {}, tunes.length);
  // (the party counts too: "Was that Rob Hubbard? Compo" finds its tunes)
  const hubbard = tunes.filter((t) => [t.name, t.composer, t.group, t.year, t.party, t.shelf].join(' ').toLowerCase().includes('hubbard'));
  assert.equal((await visible()).length, hubbard.length, 'the tunes that say Hubbard somewhere');
  await page.$$eval('.tune-chip', (c) => c.find((e) => e.textContent === '80s').click());
  assert.equal(await page.$eval('.tune-chip[aria-pressed=true]', (e) => e.textContent), '80s');
  const eighties = hubbard.filter((t) => /^198/.test(String(t.year)));
  assert.equal((await visible()).length, eighties.length, 'only the 80s');
  // nothing matches: it says so, and Clear gives every tune back
  await page.type('.tune-search', ' zzzz');
  await page.waitForSelector('.tune-empty:not([hidden])');
  await page.click('.tune-empty button');
  await page.waitForFunction((n) => [...document.querySelectorAll('#tunes .tune')].filter((r) => !r.hidden).length === n, {}, tunes.length);
  assert.equal(await page.$eval('.tune-search', (e) => e.value), '');
  assert.equal(await page.$$eval('.tune-chip[aria-pressed=true]', (c) => c.length), 0);
  assert.deepEqual(page.errors, []);
});

test('Settings opens from the top bar and closes with Esc or a click outside it', async () => {
  const page = await openSite(browser, server.url);
  await page.waitForSelector('#games .card:not(.skeleton)', { visible: true });
  const open = () => page.$eval('#settings', (d) => d.open);
  await page.click('#open-settings');
  await page.waitForFunction(() => document.querySelector('#settings').open);
  await page.keyboard.press('Escape');
  await page.waitForFunction(() => !document.querySelector('#settings').open);
  await page.click('#open-settings');
  await page.waitForFunction(() => document.querySelector('#settings').open);
  // outside the dialog's box: its backdrop
  const box = await page.$eval('#settings', (d) => { const r = d.getBoundingClientRect(); return { x: r.left, y: r.top }; });
  await page.mouse.click(Math.max(2, box.x - 10), Math.max(2, box.y - 10));
  await page.waitForFunction(() => !document.querySelector('#settings').open);
  assert.equal(await open(), false);
  assert.deepEqual(page.errors, []);
});
