// Settings: every control does its part and is kept after a reload (in this
// browser's storage); the cache can be cleared; a ROM of the wrong size is
// turned away (made-up bytes: no Commodore ROM in a test); the credits link out.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { openSite, setup } from './harness.mjs';

const { server, browser } = await setup();

const openSettings = async (page) => {
  await page.click('#open-settings');
  await page.waitForFunction(() => document.querySelector('#settings').open);
};
/** The dialog's controls by their label: checkboxes' checked, the others' value. */
const controls = (page) => page.$$eval('#settings label', (l) => Object.fromEntries(l.map((lab) => {
  const i = lab.querySelector('input');
  return i ? [lab.textContent.trim().slice(0, 24), i.type === 'checkbox' ? i.checked : i.value] : null;
}).filter(Boolean)));

test('every setting changed is kept after a reload; scan lines go at once, and before the first paint next time', async () => {
  const page = await openSite(browser, server.url);
  await openSettings(page);
  const before = await controls(page);
  assert.equal(await page.evaluate(() => document.documentElement.hasAttribute('data-no-scanlines')), false, 'scan lines on by default');
  // flip every checkbox, move every slider, type a relay
  await page.$$eval('#settings input[type=checkbox]', (l) => l.forEach((i) => i.click()));
  await page.$$eval('#settings input[type=range]', (l) => l.forEach((i) => { i.value = String(Number(i.max) / 2); i.dispatchEvent(new Event('input', { bubbles: true })); }));
  await page.click('#settings input[type=url]');
  await page.keyboard.type('https://relay.example/?url={url}');
  await page.keyboard.press('Tab');
  assert.equal(await page.evaluate(() => document.documentElement.hasAttribute('data-no-scanlines')), true, 'scan lines off at once');
  const after = await controls(page);
  for (const k of Object.keys(before)) assert.notDeepEqual(after[k], before[k], `${k} changed`);
  await page.reload();
  assert.equal(await page.evaluate(() => document.documentElement.hasAttribute('data-no-scanlines')), true, 'still off after the reload');
  await openSettings(page);
  assert.deepEqual(await controls(page), after, 'every setting as it was left');
  assert.deepEqual(page.errors, []);
});

test('Clear cache says so and closes Settings', async () => {
  const page = await openSite(browser, server.url);
  await openSettings(page);
  const clear = await page.evaluateHandle(() => [...document.querySelectorAll('#settings button')].find((b) => b.textContent === 'Clear cache'));
  await clear.click();
  await page.waitForFunction(() => /Cache cleared/.test(document.querySelector('#toast').textContent) && !document.querySelector('#settings').open);
});

test('your own ROMs: a file of the wrong size is turned away, with its size and the right one', async () => {
  const page = await openSite(browser, server.url);
  await openSettings(page);
  const file = path.join(fs.mkdtempSync(path.join(os.tmpdir(), 'breadbin-')), 'not-a-rom.bin');
  fs.writeFileSync(file, Buffer.alloc(1234, 0xea)); // (made-up bytes)
  const input = await page.$('#settings .rom-row input[type=file]');
  await input.uploadFile(file);
  await page.waitForFunction(() => /not-a-rom\.bin is 1234 bytes; a .+ is \d+/.test(document.querySelector('#toast').textContent), { timeout: 5000 });
  fs.rmSync(path.dirname(file), { recursive: true });
});

test('the credits: every one links out, in a new tab, with no opener', async () => {
  const page = await openSite(browser, server.url);
  await openSettings(page);
  const links = await page.$$eval('#settings .credits a', (l) => l.map((a) => ({ href: a.href, target: a.target, rel: a.rel })));
  assert.ok(links.length >= 10, `${links.length} credits`);
  for (const a of links) {
    assert.match(a.href, /^https:\/\//);
    assert.equal(a.target, '_blank');
    assert.match(a.rel, /noopener/);
  }
});
