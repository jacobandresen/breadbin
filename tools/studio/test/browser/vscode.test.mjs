// The Studio tab's code editor, the full one (VS Code for the Web: docs/play/code,
// tools/vscode.sh): it is the code pane, shows the Studio's project, an edit in
// it is an edit in the Studio, its Ctrl+Enter runs the game on the Studio's C64,
// and the Studio's "go there" opens the file in it. Skipped where VS Code isn't
// built (it is not in git: run tools/vscode.sh first).
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { serve, launch, openStudio, sleep } from './harness.mjs';

const built = fs.existsSync(new URL('../../../../docs/play/code/vscode/package.json', import.meta.url));
const skip = !built && 'VS Code for the Web is not built (tools/vscode.sh)';
const server = await serve();
const browser = await launch();
test.after(async () => {
  await browser.close();
  server.close();
});

test('the full editor is the Studio tab\'s code: the same project, an edit goes to the Studio, Ctrl+Enter runs it, the Studio opens files in it', { skip, timeout: 120000 }, async () => {
  const page = await openStudio(browser, server.url);
  assert.ok(await page.$eval('.studio-pane-code', (e) => !e.querySelector('.cm-editor') && !e.querySelector('.studio-files')?.getClientRects().length), 'no other editor, no other file list');
  const frame = await (await page.waitForSelector('.studio-vscode-frame')).contentFrame();
  await frame.waitForSelector('.explorer-folders-view .monaco-list-row', { timeout: 60000 });
  const row = async (name) => {
    for (const r of await frame.$$('.explorer-folders-view .monaco-list-row')) if ((await r.evaluate((e) => e.textContent.trim())) === name) return r;
    throw new Error(`no ${name} in VS Code's explorer`);
  };
  assert.ok(await row('project.json'), 'the Studio\'s project is VS Code\'s folder');
  assert.equal(await frame.evaluate(() => getComputedStyle(document.querySelector('.monaco-workbench .part.statusbar')).backgroundColor), 'rgb(108, 94, 181)', 'in the Classic colours');
  // it opens on the file the Studio has open (Bubbler's src/main.c)
  await frame.waitForFunction(() => document.querySelector('.tabs-container .tab.active')?.textContent.includes('main.c'), { timeout: 20000 });
  await frame.waitForSelector('.monaco-editor .view-lines');
  await page.evaluate(() => (window.breadbinStudio.runOnSave = false)); // (the build below is Ctrl+Enter's, not a save's)
  await sleep(1000);
  await frame.click('.monaco-editor .view-lines');
  await page.keyboard.down('Control');
  await page.keyboard.press('End');
  await page.keyboard.up('Control');
  await page.keyboard.type('\n/* written in VS Code */\n');
  await page.waitForFunction(() => window.breadbinStudio.files['src/main.c'].includes('/* written in VS Code */'), { timeout: 10000 });
  await page.$eval('.studio-buildinfo', (e) => (e.textContent = ''));
  await page.keyboard.down('Control');
  await page.keyboard.press('Enter');
  await page.keyboard.up('Control');
  await page.waitForFunction(() => /^Built in/.test(document.querySelector('.studio-buildinfo').textContent), { timeout: 30000 });
  // the Studio's "go there" (a problem, a stop, the Tune menu) shows the file in the editor
  await page.evaluate(() => window.breadbinStudio.openFile('project.json'));
  await frame.waitForFunction(() => document.querySelector('.tabs-container .tab.active')?.textContent.includes('project.json'), { timeout: 10000 });
  assert.deepEqual(page.errors, []);
});

test('the full editor\'s keyboard: Danish to start with, and any other layout can be picked', { skip, timeout: 120000 }, async () => {
  const page = await openStudio(browser, server.url);
  const frame = await (await page.waitForSelector('.studio-vscode-frame')).contentFrame();
  await frame.waitForSelector('.explorer-folders-view .monaco-list-row', { timeout: 60000 });
  const layout = () => frame.evaluate(() => [...document.querySelectorAll('.statusbar-item')].map((e) => e.textContent.trim()).find((t) => /^Layout:/.test(t)) || '');
  await frame.waitForFunction(() => [...document.querySelectorAll('.statusbar-item')].some((e) => /^Layout: (dk|Danish)/.test(e.textContent.trim())), { timeout: 20000 });
  // F1, Change Keyboard Layout, the picker lists more than Danish: pick another
  await frame.click('.monaco-editor .view-lines').catch(() => {});
  await page.keyboard.press('F1');
  await frame.waitForSelector('.quick-input-widget:not([style*="display: none"]) input', { timeout: 10000 });
  await page.keyboard.type('Change Keyboard Layout');
  await sleep(500);
  await page.keyboard.press('Enter');
  await sleep(800);
  const choices = await frame.evaluate(() => [...document.querySelectorAll('.quick-input-list .monaco-list-row')].map((r) => r.innerText.replace(/\s+/g, ' ').trim()));
  assert.ok(choices.length > 3, `the picker lists the layouts: ${choices.join(' | ')}`);
  await page.keyboard.type('de');
  await sleep(500);
  await page.keyboard.press('Enter');
  await frame.waitForFunction(() => [...document.querySelectorAll('.statusbar-item')].some((e) => /^Layout: (?!dk|Danish)/.test(e.textContent.trim())), { timeout: 10000 });
  assert.doesNotMatch(await layout(), /dk|Danish/, 'another layout now');
});

test('the cheat sheet: a call picked goes into the full editor at the cursor, the cursor between its brackets', { skip, timeout: 120000 }, async () => {
  const page = await openStudio(browser, server.url);
  const frame = await (await page.waitForSelector('.studio-vscode-frame')).contentFrame();
  await frame.waitForSelector('.tab.active[aria-label^="main.c"]', { timeout: 60000 });
  await frame.waitForSelector('.monaco-editor .view-lines');
  await page.evaluate(() => window.breadbinStudio.openHelp());
  await page.waitForSelector('.studio-help[open] .studio-help-sig');
  await page.evaluate(() => [...document.querySelectorAll('.studio-help-sig')].find((b) => b.textContent.includes('bb_spr(')).click());
  await frame.waitForFunction(() => /bb_spr\(\)/.test(document.querySelector('.monaco-editor .view-lines').textContent.replace(/\u00a0/g, ' ')), { timeout: 10000 });
  assert.deepEqual(page.errors, []);
});

test('breakpoints: F9 in the full editor sets one in the Studio (its debugger\'s), and the Studio\'s show in the margin after a reload', { skip, timeout: 120000 }, async () => {
  const page = await openStudio(browser, server.url);
  let frame = await (await page.waitForSelector('.studio-vscode-frame')).contentFrame();
  await frame.waitForSelector('.tab.active[aria-label^="main.c"]', { timeout: 60000 });
  await frame.click('.monaco-editor .view-lines');
  await page.keyboard.press('F9');
  await page.waitForFunction(() => window.breadbinStudio.breaks.get('src/main.c')?.size === 1, { timeout: 10000 });
  await page.reload({ waitUntil: 'domcontentloaded' });
  frame = await (await page.waitForSelector('.studio-vscode-frame')).contentFrame();
  await frame.waitForSelector('.tab.active[aria-label^="main.c"]', { timeout: 60000 });
  await frame.waitForSelector('.codicon-debug-breakpoint', { timeout: 10000 });
  assert.deepEqual(page.errors, []);
});
