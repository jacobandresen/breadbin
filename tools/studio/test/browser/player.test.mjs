// The player: a game or a demo started from its card plays in fullscreen
// (the click is the browser's go-ahead), and closing the player leaves it.
// Nothing is downloaded here: fullscreen comes before the game is fetched.
import test from 'node:test';
import assert from 'node:assert/strict';
import { openSite, online, setup, EMULATOR, fakeArchive, onScreen, c64, sleep } from './harness.mjs';
import { tinyPrg, tinyD64 } from './fixtures.mjs';

// (asked before any test is declared: an await between declarations lets the first ones run and end)
const offline = !(await online()) && 'the Open ROMs (on the internet) are not reachable';
const { server, browser } = await setup();

for (const tab of ['games', 'demos']) {
  test(`a card in ${tab} starts in fullscreen; closing the player leaves it`, { timeout: 60000 }, async () => {
    const ctx = await browser.createBrowserContext();
    const page = await ctx.newPage();
    await page.setRequestInterception(true);
    // (no game downloads in a test: archive.org and friends stay out of it)
    page.on('request', (r) => (new URL(r.url()).hostname === '127.0.0.1' || /fonts\.(googleapis|gstatic)/.test(r.url()) ? r.continue() : r.abort()));
    await page.goto(`${server.url}#${tab}`);
    // (the shelf draws itself again as its list comes in: a click on a card that was redrawn is retried)
    for (let i = 0; ; i++) {
      try {
        await (await page.waitForSelector(`#${tab} .card, [data-tab="${tab}"] .card, .view:not([hidden]) .card`, { visible: true, timeout: 20000 })).click();
        break;
      } catch (e) {
        if (i > 5) throw e;
        await new Promise((r) => setTimeout(r, 500));
      }
    }
    await page.waitForFunction(() => document.fullscreenElement?.id === 'emu', { timeout: 5000 });
    await page.click('#emu-close');
    await page.waitForFunction(() => !document.fullscreenElement, { timeout: 5000 });
    await ctx.close();
  });
}

// a game that really plays: Defender's card, its program answered with breadbin's own tiny BASIC
// one (fixtures.mjs), on the real emulator (vc64web, on the internet: skipped without it) with
// the MEGA65 project's free Open ROMs (no Commodore ROMs)
const fakeGame = [[/\/defender\/game\.prg$/, tinyPrg()]];

test('the player bar: Port, Pad, Tools, Share, ⛶ and close each do their part', { skip: offline, timeout: 90000 }, async () => {
  const page = await openSite(browser, server.url, { hash: 'games', fake: fakeGame, allow: EMULATOR });
  await page.evaluate(() => (navigator.clipboard.writeText = async (t) => (window.__copied = t)));
  await (await page.waitForSelector('#games .card[title="Defender"]', { visible: true })).click();
  await page.waitForFunction(() => document.fullscreenElement?.id === 'emu');
  await page.waitForSelector('#emu-stage iframe', { timeout: 30000 });
  await new Promise((r) => setTimeout(r, 3000));
  assert.equal(await page.$('#emu-stage .emu-error'), null, `the fake download loaded: ${await page.$eval('#emu-stage', (e) => e.textContent.slice(0, 120))}; blocked: ${page.blocked.slice(0, 3)}`);
  // Port: 2 and 1, in turn
  const port = () => page.$eval('#emu-port', (b) => b.textContent);
  const p0 = await port();
  await page.click('#emu-port');
  assert.notEqual(await port(), p0, 'Port changes');
  await page.click('#emu-port');
  assert.equal(await port(), p0, 'and back');
  // one file: no Disk button
  assert.ok(await page.$eval('#emu-disk', (b) => b.hidden), 'no other sides, no Disk button');
  // Pad: the on-screen joystick, on and off
  const pad = () => page.$eval('#emu-pad', (b) => b.getAttribute('aria-pressed'));
  const pad0 = await pad();
  await page.click('#emu-pad');
  assert.notEqual(await pad(), pad0);
  assert.equal(await page.$eval('#emu', (e) => e.classList.contains('touch')), pad0 !== 'true');
  await page.click('#emu-pad');
  // Tools: the drawer beside the C64
  await page.click('#emu-tools');
  assert.equal(await page.$eval('#emu-tools', (b) => b.getAttribute('aria-pressed')), 'true');
  await page.click('#emu-tools');
  assert.equal(await page.$eval('#emu-tools', (b) => b.getAttribute('aria-pressed')), 'false');
  // ⛶ leaves fullscreen and goes back in
  await page.click('#emu-full');
  await page.waitForFunction(() => !document.fullscreenElement);
  await page.click('#emu-full');
  await page.waitForFunction(() => document.fullscreenElement?.id === 'emu');
  // Share: a link to this game
  await page.click('#emu-share');
  await page.waitForFunction(() => window.__copied || document.querySelector('dialog[open]'), { timeout: 5000 });
  // close: the shelf again, out of fullscreen
  await page.keyboard.press('Escape').catch(() => {});
  await page.click('#emu-close');
  await page.waitForFunction(() => document.querySelector('#emu').hidden && !document.fullscreenElement);
  assert.deepEqual(page.errors, []);
});

test('the player is a step in the history: Back closes it', { skip: offline, timeout: 60000 }, async () => {
  const page = await openSite(browser, server.url, { hash: 'games', fake: fakeGame, allow: EMULATOR });
  await (await page.waitForSelector('#games .card[title="Defender"]', { visible: true })).click();
  await page.waitForFunction(() => !document.querySelector('#emu').hidden);
  await page.goBack();
  await page.waitForFunction(() => document.querySelector('#emu').hidden);
  assert.equal(await page.evaluate(() => location.hash), '#games');
});

test('the game really runs: the C64 prints what the downloaded program says', { skip: offline, timeout: 90000 }, async () => {
  const page = await openSite(browser, server.url, { hash: 'games', fake: fakeGame, allow: EMULATOR });
  await (await page.waitForSelector('#games .card[title="Defender"]', { visible: true })).click();
  const c = await c64(page, '#emu-stage');
  await c.until(async () => (await onScreen(c, 'BREADBIN TEST')) >= 0, 45000);
});

test('a demo on two disks: the Disk button shows 1/2 and turns the disk over', { skip: offline, timeout: 90000 }, async () => {
  const fake = fakeArchive({ 'game_side_a.d64': tinyD64(tinyPrg(), { label: 'SIDE A' }), 'game_side_b.d64': tinyD64(tinyPrg(), { label: 'SIDE B' }) });
  const page = await openSite(browser, server.url, { hash: 'demos', fake, allow: EMULATOR });
  await (await page.waitForSelector('#demos .card:not(.skeleton)', { visible: true })).click();
  await page.waitForFunction(() => !document.querySelector('#emu-disk').hidden, { timeout: 30000 });
  assert.match(await page.$eval('#emu-disk', (b) => b.textContent), /Disk 1\/2/);
  await page.click('#emu-disk');
  await page.waitForFunction(() => /Disk 2\/2/.test(document.querySelector('#emu-disk').textContent));
  await page.click('#emu-disk');
  await page.waitForFunction(() => /Disk 1\/2/.test(document.querySelector('#emu-disk').textContent));
  assert.deepEqual(page.errors, []);
});

test('a failed download, then the network back: Try again loads the game', { skip: offline, timeout: 90000 }, async () => {
  const fake = [];
  const page = await openSite(browser, server.url, { hash: 'games', fake, allow: EMULATOR });
  await page.evaluate(() => { const real = window.fetch; window.fetch = (u, o) => (window.__up || !/defender\/game\.prg/.test(u) ? real(u, o) : Promise.reject(new TypeError('Failed to fetch'))); });
  await (await page.waitForSelector('#games .card[title="Defender"]', { visible: true })).click();
  await page.waitForSelector('#emu-stage .emu-error button', { timeout: 20000 });
  fake.push(...fakeGame);
  await page.evaluate(() => (window.__up = true));
  await page.click('#emu-stage .emu-error button');
  const c = await c64(page, '#emu-stage');
  await c.until(async () => (await onScreen(c, 'BREADBIN TEST')) >= 0, 45000);
  assert.equal(await page.$('#emu-stage .emu-error'), null);
});

test('Esc closes the player when it isn\'t fullscreen (in fullscreen, Esc leaves fullscreen first)', { skip: offline, timeout: 60000 }, async () => {
  const page = await openSite(browser, server.url, { hash: 'games', fake: fakeGame, allow: EMULATOR });
  await (await page.waitForSelector('#games .card[title="Defender"]', { visible: true })).click();
  await page.waitForFunction(() => document.fullscreenElement?.id === 'emu');
  await page.click('#emu-full');
  await page.waitForFunction(() => !document.fullscreenElement);
  await page.focus('#emu-close');
  await page.evaluate(() => document.activeElement.blur());
  await page.keyboard.press('Escape');
  await page.waitForFunction(() => document.querySelector('#emu').hidden, { timeout: 5000 });
});

test('Esc goes back to the games while the game has the keys, and so does ← Games', { skip: offline, timeout: 90000 }, async () => {
  const page = await openSite(browser, server.url, { hash: 'games', fake: fakeGame, allow: EMULATOR });
  await (await page.waitForSelector('#games .card[title="Defender"]', { visible: true })).click();
  const c = await c64(page, '#emu-stage');
  await c.until(async () => (await onScreen(c, 'BREADBIN TEST')) >= 0, 45000);
  assert.equal(await page.$eval('#emu-close', (b) => b.textContent), '← Games');
  // fullscreen is the game alone, as high as the screen; Alt+Enter goes out of it and in
  assert.equal(await page.$eval('.emu-frame', (f) => Math.round(f.getBoundingClientRect().height) === innerHeight), true);
  await page.focus('.emu-frame');
  const altEnter = async () => { await page.keyboard.down('Alt'); await page.keyboard.press('Enter'); await page.keyboard.up('Alt'); };
  await altEnter();
  await page.waitForFunction(() => !document.fullscreenElement);
  await altEnter();
  await page.waitForFunction(() => document.fullscreenElement?.id === 'emu');
  await page.click('#emu-full');
  await page.waitForFunction(() => !document.fullscreenElement && document.activeElement.matches('.emu-bar *, body, .emu-frame'));
  await page.focus('.emu-frame');
  await page.keyboard.press('Escape');
  await page.waitForFunction(() => document.querySelector('#emu').hidden && location.hash === '#games', { timeout: 5000 });
});

test('on a phone the on-screen pad is there from the start (Pad on): the deck alone, all of it on the screen, upright and sideways', { skip: offline, timeout: 60000 }, async () => {
  const page = await openSite(browser, server.url, { hash: 'games', fake: fakeGame, allow: EMULATOR, width: 320, height: 568, touch: true });
  await (await page.waitForSelector('#games .card[title="Defender"]', { visible: true })).tap();
  await page.waitForSelector('#emu.touch .pad', { timeout: 30000 });
  assert.equal(await page.$eval('#emu-pad', (b) => b.getAttribute('aria-pressed')), 'true');
  assert.equal((await page.$$('#emu .pad .pad-key')).length, 0, 'no C64 keys: our own games need none');
  const fits = () => page.evaluate(() => ['.pad blip-deck', '.emu-frame'].map((s) => document.querySelector(`#emu ${s}`).getBoundingClientRect())
    .every((r) => r.width > 0 && r.left >= 0 && r.top >= 0 && r.right <= innerWidth + 1 && r.bottom <= innerHeight + 1));
  assert.ok(await fits(), 'upright, the deck and the picture are on the screen');
  await page.setViewport({ width: 740, height: 360, hasTouch: true, isMobile: true });
  await page.waitForFunction(() => document.querySelector('#emu blip-deck').getAttribute('layout') === 'landscape');
  assert.ok(await fits(), 'and sideways');
  assert.ok(await page.$eval('.emu-frame', (f) => f.getBoundingClientRect().height > 330), 'where the picture is as high as the phone');
});

test('a gamepad is the joystick: its stick and button reach the C64 (its CIA, the joystick port\'s bits)', { skip: offline, timeout: 90000 }, async () => {
  const page = await openSite(browser, server.url, { hash: 'games', fake: fakeGame, allow: EMULATOR });
  // a gamepad the test holds: window.__pad's axes and buttons
  await page.evaluateOnNewDocument(() => {
    window.__pad = { axes: [0, 0], buttons: Array.from({ length: 16 }, () => ({ pressed: false, value: 0 })), connected: true, id: 'test pad', index: 0 };
    navigator.getGamepads = () => [window.__pad];
  });
  await page.reload();
  await (await page.waitForSelector('#games .card[title="Defender"]', { visible: true })).click();
  const c = await c64(page, '#emu-stage');
  await c.until(async () => (await onScreen(c, 'BREADBIN TEST')) >= 0, 45000);
  // the port the player uses for this game (1: CIA 1 port B $DC01; 2: port A $DC00)
  const reg = (await page.$eval('#emu-port', (b) => b.textContent)).includes('1') ? 0xdc01 : 0xdc00;
  const bits = async () => (await c.peek(reg))[0] & 0x1f;
  const idle = await bits();
  await page.evaluate(() => (window.__pad.axes = [1, 0]));
  await c.until(async () => ((await bits()) & 0x08) === 0, 5000); // right
  await page.evaluate(() => { window.__pad.axes = [0, 0]; window.__pad.buttons[0].pressed = true; });
  await c.until(async () => ((await bits()) & 0x18) === 0x08, 5000); // fire, not right
  await page.evaluate(() => (window.__pad.buttons[0].pressed = false));
  await c.until(async () => (await bits()) === idle, 5000);
});

test('a lone player\'s Space is fire in port 2 only: player 2 does not join', { skip: offline, timeout: 90000 }, async () => {
  const page = await openSite(browser, server.url, { hash: 'games', allow: EMULATOR });
  await (await page.waitForSelector('#games .card[title="Orbit"]', { visible: true })).click();
  const c = await c64(page, '#emu-stage');
  // in the game's own hands: the frame interrupt is on the raster (bb_init is done)
  await c.until(async () => (await c.peek(0xd01a))[0] & 1, 45000);
  await sleep(1000);
  const frame = await (await page.$('.emu-frame')).contentFrame();
  await frame.evaluate(() => {
    window.fires = [0, 0];
    setInterval(() => [0xdc00, 0xdc01].forEach((a, i) => (window.fires[i] += !(wasm_peek(a) & 0x10))), 2);
  });
  await page.focus('.emu-frame');
  for (const key of ['Space', 'KeyF', 'Space', 'Space']) {
    await page.keyboard.down(key);
    await sleep(120);
    await page.keyboard.up(key);
    await sleep(120);
  }
  const [two, one] = await frame.evaluate(() => window.fires);
  assert.ok(two > 0, 'Space fires');
  assert.equal(one, 0, 'and never in port 1');
});

test('a click plays the game as this deploy has it, whatever the Studio made of your copy', { skip: offline, timeout: 90000 }, async () => {
  const page = await openSite(browser, server.url, { hash: 'games', allow: EMULATOR });
  const asked = [];
  page.on('request', (r) => /\.prg$/.test(r.url()) && asked.push(new URL(r.url()).pathname));
  // (your copy of Defender in this browser, as the Studio keeps it, is broken)
  await page.evaluate(async () => {
    const { BrowserStore } = await import('./studio/storage.js');
    await new BrowserStore('defender').write({ 'project.json': '{"name":"Mine"}', 'src/main.c': 'not C' });
  });
  await (await page.waitForSelector('#games .card[title="Defender"]', { visible: true })).click();
  await page.waitForSelector('#emu-stage iframe', { timeout: 30000 });
  assert.deepEqual(asked, ['/play/studio/examples/defender/game.prg']);
  assert.equal(await page.$('#emu-stage .emu-error'), null);
  assert.deepEqual(page.errors, []);
});
