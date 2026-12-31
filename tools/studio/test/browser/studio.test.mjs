// The Studio in a real browser (headless Chromium): the code editor, the
// asset editors, saving to a folder and to a zip, and building. The games
// themselves run in game.test.mjs (they need vc64web, on the internet).
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { serve, launch, openStudio, run, setCode, sleep, online, sharedLink } from './harness.mjs';

// (the tests that run the C64 need the Open ROMs, on the internet)
const offline = !(await online()) && 'the Open ROMs (on the internet) are not reachable';
const server = await serve();
const browser = await launch();
// the tests of the Studio's CodeMirror editor, kept while the full editor is the only one shown
test.after(async () => {
  await browser.close();
  server.close();
});

test('opens on Bubbler, at its main.c', async () => {
  const page = await openStudio(browser, server.url);
  assert.equal(await page.$eval('.studio-project-name', (e) => e.textContent), 'Bubbler');
  assert.equal(await page.evaluate(() => window.breadbinStudio.path), 'src/main.c');
  assert.deepEqual(page.errors, []);
});

test('the first visit says what to try; once is enough', async () => {
  const page = await openStudio(browser, server.url);
  await page.waitForSelector('.studio-banner:not([hidden])');
  assert.match(await page.$eval('.studio-banner', (e) => e.textContent), /Welcome to Breadbin Studio/);
  await page.click('.studio-banner .studio-tool'); // got it
  assert.ok(await page.$eval('.studio-banner', (e) => e.hidden));
  await page.reload({ waitUntil: 'domcontentloaded' });
  await page.waitForFunction(() => window.breadbinStudio?.files?.['project.json']);
  await sleep(300);
  assert.ok(await page.$eval('.studio-banner', (e) => e.hidden), 'not again');
});

test('the layout: the C64 panel\'s handle, its width kept; a double-click puts it back; the C64 full screen', async () => {
  const page = await openStudio(browser, server.url, { width: 1400, height: 860 });
  const width = (sel) => page.$eval(sel, (e) => Math.round(e.getBoundingClientRect().width));
  const drag = async (sel, dx) => {
    const b = await page.$eval(sel, (e) => { const r = e.getBoundingClientRect(); return { x: r.x + r.width / 2, y: r.y + r.height / 2 }; });
    await page.mouse.move(b.x, b.y);
    await page.mouse.down();
    await page.mouse.move(b.x + dx, b.y, { steps: 6 });
    await page.mouse.up();
  };
  const side = await width('.studio-side');
  await drag('.studio-main > .studio-split', -150);
  assert.ok(Math.abs((await width('.studio-side')) - (side + 150)) <= 3, 'the C64 panel is 150 wider');
  // the same after a reload
  await page.reload({ waitUntil: 'domcontentloaded' });
  await page.waitForFunction(() => window.breadbinStudio?.files?.['project.json']);
  assert.ok(Math.abs((await width('.studio-side')) - (side + 150)) <= 3);
  // a double-click puts the handle back
  await page.$eval('.studio-main > .studio-split', (e) => e.dispatchEvent(new MouseEvent('dblclick', { bubbles: true })));
  assert.ok(Math.abs((await width('.studio-side')) - side) <= 3);
  // the C64's screen full screen, and back
  await page.click('.studio-screen .studio-fullbtn');
  await page.waitForFunction(() => document.fullscreenElement?.classList.contains('studio-screen'));
  await page.evaluate(() => document.exitFullscreen());
  assert.deepEqual(page.errors, []);
});

test('a compile error shows in the problems list; fixed, it builds', async () => {
  const page = await openStudio(browser, server.url);
  await page.evaluate(() => window.breadbinStudio.openFile('src/main.c'));
  const text = await page.evaluate(() => window.breadbinStudio.files['src/main.c']);
  await setCode(page, text.replace('  bb_init();', '  bb_init();\n  oops = 1;'));
  assert.match(await run(page), /Didn't build: 1 error/);
  const problem = await page.$eval('.studio-problem.error', (e) => e.textContent);
  assert.match(problem, /main\.c:\d+.*Undeclared identifier 'oops'/);
  // fixed, it builds, and the memory meter fills in
  await setCode(page, text);
  assert.match(await run(page), /^Built in \d+ ms · no problems/);
  assert.match(await page.$eval('.studio-meter', (e) => e.textContent), /KB of 46\.0 KB used/);
  // gen/ was written
  assert.ok(await page.evaluate(() => 'gen/assets.h' in window.breadbinStudio.files));
});

test('SPRITES: painting a pixel changes sprites.json; undo puts it back', async () => {
  const page = await openStudio(browser, server.url);
  await page.click('.studio-mode[data-mode=sprites]');
  await page.waitForSelector('.studio-sprites .studio-paint');
  const before = await page.evaluate(() => window.breadbinStudio.files['assets/sprites.json']);
  const box = await page.$eval('.studio-sprites .studio-paint', (c) => { const r = c.getBoundingClientRect(); return { x: r.x, y: r.y, w: r.width, h: r.height }; });
  // the top-left pixel: see-through in bub stand; paint it with the sprite's colour (slot 2)
  await page.keyboard.press('2');
  await page.mouse.click(box.x + 3, box.y + 3);
  await sleep(100);
  const after = JSON.parse(await page.evaluate(() => window.breadbinStudio.files['assets/sprites.json']));
  assert.equal(after.sprites[0].rows[0][0], '1');
  assert.notEqual(JSON.stringify(after), JSON.stringify(JSON.parse(before)));
  await page.focus('.studio-sprites');
  await page.keyboard.down('Control');
  await page.keyboard.press('z');
  await page.keyboard.up('Control');
  await sleep(100);
  assert.equal(JSON.parse(await page.evaluate(() => window.breadbinStudio.files['assets/sprites.json'])).sprites[0].rows[0][0], '.');
  // O: the onion skin shows the sprite before this one underneath
  await page.keyboard.press(']');
  await page.keyboard.press('o');
  assert.deepEqual(await page.evaluate(() => window.breadbinStudio.editors.sprites.canvas.under[0]?.rows), JSON.parse(before).sprites[0].rows);
});

test('SPRITES: export the sheet as a PNG, import it back: the same pixels', async () => {
  const page = await openStudio(browser, server.url);
  await page.evaluate(() => { // (eight sprites, so there is room for as many again)
    const s = window.breadbinStudio;
    const sheet = JSON.parse(s.files['assets/sprites.json']);
    s.commit('sprites', { ...sheet, sprites: sheet.sprites.slice(0, 8) });
  });
  await page.click('.studio-mode[data-mode=sprites]');
  await page.waitForSelector('.studio-sprites .studio-paint');
  // the export, as the ⇩ PNG button makes it
  const png = await page.evaluate(async () => {
    const { sheetPng } = await import('./studio/pixels.js');
    const ed = window.breadbinStudio.editors.sprites;
    const blob = await sheetPng(ed.sheet.sprites.map((s) => ({ rows: s.rows, multi: s.multi, colors: { ...ed.colors(s), bg: null } })), { w: 24, h: 21, perRow: 8 });
    return [...new Uint8Array(await blob.arrayBuffer())];
  });
  const file = path.join(os.tmpdir(), `studio-sprites-${process.pid}.png`);
  fs.writeFileSync(file, Buffer.from(png));
  const before = JSON.parse(await page.evaluate(() => window.breadbinStudio.files['assets/sprites.json'])).sprites;
  const [chooser] = await Promise.all([page.waitForFileChooser(), page.click('.studio-sprites .studio-listtools button[title^="Sprites from a picture"]')]);
  await chooser.accept([file]);
  await page.waitForFunction((n) => JSON.parse(window.breadbinStudio.files['assets/sprites.json']).sprites.length === 2 * n, {}, before.length);
  const after = JSON.parse(await page.evaluate(() => window.breadbinStudio.files['assets/sprites.json'])).sprites;
  const imported = after.slice(1, 1 + before.length); // in after the selected (first) one
  for (let i = 0; i < before.length; i++) assert.deepEqual(imported[i].rows, before[i].rows, `${before[i].name} came back the same`);
  fs.rmSync(file);
});

test('TILES: ticking a flag and renaming it changes tiles.json and the constant', async () => {
  const page = await openStudio(browser, server.url);
  await page.click('.studio-mode[data-mode=tiles]');
  await page.waitForSelector('.studio-flags input[type=checkbox]');
  // tile 64's flags, and flag 2 too
  const flags = await page.evaluate(() => JSON.parse(window.breadbinStudio.files['assets/tiles.json']).tiles[64].flags);
  await page.$$eval('.studio-flags input[type=checkbox]', (els) => els[2].click());
  const set = JSON.parse(await page.evaluate(() => window.breadbinStudio.files['assets/tiles.json']));
  assert.equal(set.tiles[64].flags, flags ^ 4);
  await page.$$eval('.studio-flagname', (els) => {
    els[2].value = 'slippery';
    els[2].dispatchEvent(new Event('change'));
  });
  await run(page);
  assert.match(await page.evaluate(() => window.breadbinStudio.files['gen/assets.h']), /#define FLAG_SLIPPERY 0x04/);
});

test('MAP: a level is painted by what things mean, in levels.md; a version of your own leaves the first as it was', async () => {
  const page = await openStudio(browser, server.url);
  const files = () => page.evaluate(() => window.breadbinStudio.files);
  const paint = async (x, y) => {
    const box = await page.$eval('.studio-room', (c) => { const r = c.getBoundingClientRect(); return { x: r.x + c.clientLeft, y: r.y + c.clientTop, w: c.clientWidth, h: c.clientHeight }; });
    await page.mouse.click(box.x + ((x + 0.5) / 40) * box.w, box.y + ((y + 0.5) / 25) * box.h);
    await sleep(100);
  };
  const row = (text, y) => text.split('### Round 1:')[1].split('```')[1].split('\n')[1 + y];
  await page.click('.studio-mode[data-mode=map]');
  await page.waitForSelector('.studio-room');
  await page.$$eval('.studio-roomitem', (els) => els[1].click()); // round 1
  await page.$$eval('.studio-sign', (els) => els.find((e) => e.textContent === 'platform').click());
  const first = await files();
  await paint(20, 5); // empty in round 1, whose drawing begins in the second row
  let now = await files();
  assert.equal(row(now['assets/levels.md'], 4), `#${' '.repeat(19)}=${' '.repeat(4)}#`);
  assert.equal(now['assets/map.json'], first['assets/map.json']);

  page.once('dialog', (d) => d.accept('mine'));
  await page.$$eval('.studio-levels button', (els) => els.find((e) => e.textContent === '+ version').click());
  await page.waitForFunction(() => window.breadbinStudio.files['assets/levels-mine.md']);
  await paint(21, 5);
  now = await files();
  assert.match(row(now['assets/levels-mine.md'], 4), /^# {19}==/);
  assert.match(row(now['assets/levels.md'], 4), /^# {19}= /);
  assert.equal(JSON.parse(now['assets/map.json']).levels.version, 'mine', 'and it is the one that is played');
  assert.deepEqual(page.errors, []);
});

test("MAP: a levels.md opened from the disk is written there as it is painted", async () => {
  const page = await openStudio(browser, server.url);
  await page.click('.studio-mode[data-mode=map]');
  await page.waitForSelector('.studio-room');
  await page.evaluate(() => {
    const text = window.breadbinStudio.files['assets/levels.md'].replace('### Round 14: Grand Plushie Finale', '### Round 14: Another');
    window.disk = [text];
    const handle = { getFile: async () => new File([window.disk[0]], 'levels.md'), requestPermission: async () => 'granted', createWritable: async () => ({ write: async (t) => window.disk.push(t), close: async () => {} }) };
    window.showOpenFilePicker = async () => [handle];
  });
  // no name: nothing is opened, and the first version is as it was
  const open = () => page.$$eval('.studio-levels button', (els) => els.find((e) => e.textContent === 'open levels…').click());
  const first = await page.evaluate(() => window.breadbinStudio.files['assets/levels.md']);
  page.once('dialog', (d) => d.accept(''));
  await open();
  await sleep(300);
  assert.equal(await page.evaluate(() => window.breadbinStudio.files['assets/levels.md']), first);
  page.once('dialog', (d) => d.accept(d.defaultValue()));
  await open();
  await page.waitForFunction(() => window.breadbinStudio.files['assets/levels-disk.md']);
  assert.equal(await page.$$eval('.studio-roomitem', (els) => els.at(-1).title), 'round 14', 'a room for the level that is new');
  await page.$$eval('.studio-roomitem', (els) => els[1].click());
  await page.$$eval('.studio-sign', (els) => els.find((e) => e.textContent === 'pins').click());
  const box = await (await page.$('.studio-room')).boundingBox();
  await page.mouse.click(box.x + box.width / 4, box.y + box.height / 4);
  await page.waitForFunction(() => window.disk.length === 2);
  assert.deepEqual(await page.evaluate(() => [window.disk[1] === window.breadbinStudio.files['assets/levels-disk.md'], window.disk[1].split('^').length - window.disk[0].split('^').length]), [true, 1]);
  assert.deepEqual(page.errors, []);
});

test('MAP: the Type tool writes in the font; a value\'s swatch opens its palette', async () => {
  const page = await openStudio(browser, server.url);
  await page.click('.studio-mode[data-mode=map]');
  await page.waitForSelector('.studio-room');
  await page.$$eval('.studio-roomitem', (els) => els[1].click()); // round 1
  const box = await page.$eval('.studio-room', (c) => { const r = c.getBoundingClientRect(); return { x: r.x + c.clientLeft, y: r.y + c.clientTop, w: c.clientWidth, h: c.clientHeight }; });
  const room = () => page.evaluate(() => { const m = window.breadbinStudio.asset('map'); return m.rooms[1].rows.map((r) => [...r].map((ch) => m.legend[ch])); });
  const before = await room();
  await page.click('.studio-toolbtn[title="Type (T)"]');
  await page.mouse.click(box.x + (20.5 / 40) * box.w, box.y + (5.5 / 25) * box.h);
  await page.keyboard.type('gx');
  await page.keyboard.press('Backspace');
  await page.keyboard.type('o!');
  await page.keyboard.press('Enter');
  await page.keyboard.type('42'); // (no tool's or room's key while typing)
  const after = await room();
  assert.deepEqual(after[5].slice(20, 23), [7, 15, 33]);
  assert.deepEqual(after[6].slice(20, 22), [52, 50]);
  await page.keyboard.press('Escape');
  await page.keyboard.down('Control');
  await page.keyboard.press('z');
  await page.keyboard.up('Control');
  assert.deepEqual(await room(), before, 'one undo takes back all that was typed');
  await page.click('.studio-valuesbox > summary');
  await page.click('.studio-swatch > summary');
  await page.click('.studio-swatch[open] .studio-color[title="13"]');
  assert.equal(await page.$('.studio-swatch[open]'), null, 'it closes');
  const [prop, value] = await page.evaluate(() => { const m = window.breadbinStudio.asset('map'); const p = m.props.find((x) => x.kind === 'color').name; return [p, m.rooms[1].props[p]]; });
  assert.equal(value, 13, prop);
  assert.deepEqual(page.errors, []);
});

test('MUSIC: the keyboard piano writes notes into the pattern, and Space plays it', async () => {
  const page = await openStudio(browser, server.url);
  await page.click('.studio-mode[data-mode=music]');
  await page.waitForSelector('.studio-tracker');
  await page.click('.studio-tracker .studio-cell.note');
  await page.keyboard.press('Delete'); // step 0 empty, the cursor on step 1
  await page.keyboard.press('ArrowUp');
  await page.keyboard.press('q'); // C, an octave up from the octave shown (4): C-5
  await sleep(100);
  const music = JSON.parse(await page.evaluate(() => window.breadbinStudio.files['assets/music.json']));
  assert.equal(music.patterns[0].steps[0], 'C-5 0 ...');
  await page.focus('.studio-tracker');
  await page.keyboard.press(' ');
  await page.waitForFunction(() => window.breadbinStudio.sid.playing, { timeout: 20000 });
  await page.keyboard.press(' ');
  await page.waitForFunction(() => !window.breadbinStudio.sid.playing);
  // a quick double press stops it too, even before the sound has started
  await page.keyboard.press(' ');
  await page.keyboard.press(' ');
  await sleep(1500);
  assert.equal(await page.evaluate(() => window.breadbinStudio.sid.playing), false);
});

test('MUSIC: ⇩ .sid saves the songs as a PSID file', async () => {
  const page = await openStudio(browser, server.url);
  await page.click('.studio-mode[data-mode=music]');
  await page.waitForSelector('.studio-sidout');
  const file = await page.evaluate(async () => {
    const got = new Promise((resolve) => {
      const orig = URL.createObjectURL;
      URL.createObjectURL = (b) => (b.arrayBuffer().then((a) => resolve([...new Uint8Array(a)])), orig(b));
    });
    document.querySelector('.studio-sidout').click();
    return got;
  });
  const text = (a, n) => String.fromCharCode(...file.slice(a, a + n)).replace(/\0.*$/, '');
  assert.equal(text(0, 4), 'PSID');
  assert.equal(text(0x16, 32), 'Bubbler');
  assert.equal((file[14] << 8) | file[15], await page.evaluate(() => JSON.parse(window.breadbinStudio.files['assets/music.json']).songs.length), 'all its songs');
  assert.ok(file.length > 0x7c + 1000);
});

test('save to a folder: the files go to disk, edits follow, and changes made there come back', async () => {
  const page = await openStudio(browser, server.url);
  await page.evaluate(() => (window.__pickName = 'bubbler-on-disk'));
  page.on('dialog', (d) => d.accept());
  await page.evaluate(() => window.breadbinStudio.saveToFolder());
  await page.waitForFunction(() => window.breadbinStudio.store?.kind === 'folder');
  assert.match(await page.$eval('.studio-saved', (e) => e.textContent), /bubbler-on-disk\//);
  const onDisk = (path) => page.evaluate(async (p) => {
    let dir = await (await navigator.storage.getDirectory()).getDirectoryHandle('bubbler-on-disk');
    const parts = p.split('/');
    for (const d of parts.slice(0, -1)) dir = await dir.getDirectoryHandle(d);
    return (await (await dir.getFileHandle(parts.at(-1))).getFile()).text();
  }, path);
  assert.match(await onDisk('src/main.c'), /Bubbler/);
  assert.match(await onDisk('Makefile'), /cl65/);
  // an edit in the Studio is saved to the folder
  await page.evaluate(() => window.breadbinStudio.openFile('src/main.c'));
  await page.evaluate(() => window.breadbinStudio.applyFiles({ 'src/main.c': `/* edited in the Studio */\n${window.breadbinStudio.files['src/main.c']}` }));
  await page.evaluate(() => window.breadbinStudio.saveNow());
  assert.match(await onDisk('src/main.c'), /^\/\* edited in the Studio \*\//);
  // another program changes a file: the Studio takes it in
  await page.evaluate(async () => {
    const dir = await (await (await navigator.storage.getDirectory()).getDirectoryHandle('bubbler-on-disk')).getDirectoryHandle('src');
    const w = await (await dir.getFileHandle('extra.c', { create: true })).createWritable();
    await w.write('/* from my own editor */\n');
    await w.close();
  });
  await page.waitForFunction(() => window.breadbinStudio.files['src/extra.c']?.includes('own editor'), { timeout: 10000 });
  // and after a reload, the folder is the project again
  await page.reload({ waitUntil: 'domcontentloaded' });
  await page.waitForFunction(() => window.breadbinStudio?.store?.kind === 'folder', { timeout: 30000 });
  assert.ok(await page.evaluate(() => 'src/extra.c' in window.breadbinStudio.files));
  // saved to the same folder again: still remembered once
  await page.evaluate(() => (window.__pickName = 'bubbler-on-disk'));
  await page.evaluate(() => window.breadbinStudio.saveToFolder());
  await page.waitForFunction(() => window.breadbinStudio.store?.kind === 'folder');
  const remembered = await page.evaluate(async () => (await (await import('./studio/storage.js')).rememberedFolders()).map((f) => f.handle.name));
  assert.deepEqual(remembered, ['bubbler-on-disk']);
  // another project now; the projects menu offers the folder to go back to
  await page.evaluate(() => window.breadbinStudio.openExample('blank'));
  await page.waitForFunction(() => window.breadbinStudio.store?.kind === 'browser');
  await page.click('.studio-project');
  await page.waitForSelector('.studio-picker[open]');
  const folderButton = await page.waitForSelector('.studio-own .studio-game[title*="bubbler-on-disk"]');
  await folderButton.click();
  await page.waitForFunction(() => window.breadbinStudio.store?.kind === 'folder' && window.breadbinStudio.meta.name === 'Bubbler');
});

test('Share: a link with the game in it starts it in breadbin\'s player', async () => {
  const page = await openStudio(browser, server.url);
  assert.match(await run(page), /^Built in/);
  // the link goes to the clipboard (caught here)
  const link = await sharedLink(page, server.url);
  // readable up to the data: #play/<Title>/<data>
  assert.match(link, /#play\/Bubbler\/[A-Za-z0-9_-]+$/);
  // a friend opens it, in another browser profile: the player starts with the game
  const friend = await (await browser.createBrowserContext()).newPage();
  await friend.goto(link, { waitUntil: 'domcontentloaded' });
  await friend.waitForFunction(() => !document.querySelector('#emu').hidden, { timeout: 30000 });
  assert.equal(await friend.$eval('#emu-title', (e) => e.textContent), 'Bubbler');
  await friend.waitForSelector('#emu-stage iframe', { timeout: 30000 });
  // a link of the old form (#games/prg:<gzip of title and PRG>/play) still opens
  const old = await friend.evaluate(async () => {
    const prg = new Uint8Array([1, 8, 0x60]);
    const title = new TextEncoder().encode('Old Game');
    const raw = new Uint8Array([title.length, ...title, ...prg]);
    const gz = new Uint8Array(await new Response(new Blob([raw]).stream().pipeThrough(new CompressionStream('gzip'))).arrayBuffer());
    return `prg:${btoa(String.fromCharCode(...gz)).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '')}`;
  });
  await friend.evaluate(() => document.querySelector('#emu-close').click());
  await friend.evaluate((id) => (location.hash = `#games/${encodeURIComponent(id)}/play`), old);
  await friend.waitForFunction(() => document.querySelector('#emu-title').textContent === 'OLD GAME' || document.querySelector('#emu-title').textContent === 'Old Game', { timeout: 30000 });
  await friend.close();
});

test('without folder access (Firefox, Safari): zips instead, said so, nothing broken', async () => {
  const page = await openStudio(browser, server.url, { folder: false });
  assert.equal(await page.evaluate(() => typeof window.showDirectoryPicker), 'undefined');
  // the welcome offers no folder
  assert.doesNotMatch(await page.$eval('.studio-banner', (e) => e.textContent), /folder/i);
  await page.click('.studio-project');
  await page.waitForSelector('.studio-picker[open]');
  const picker = await page.$eval('.studio-picker', (e) => e.textContent);
  assert.doesNotMatch(picker, /Save to a folder/);
  assert.ok(await page.$eval('.studio-picker button[title="Needs Chrome, Edge or Opera"]', (b) => b.disabled), 'Open a folder is off');
  // Export .zip downloads
  const blobs = await page.evaluate(() => {
    const made = [];
    const orig = URL.createObjectURL;
    URL.createObjectURL = (b) => (made.push(b.size), orig(b));
    [...document.querySelectorAll('.studio-picker button')].find((b) => /Export \.zip/.test(b.textContent)).click();
    return made;
  });
  assert.equal(blobs.length, 1);
  assert.ok(blobs[0] > 20000, `a zip of ${blobs[0]} bytes`);
  assert.deepEqual(page.errors, []);
});

test('a plain cc65 project from disk: opens, builds, and can start the assets', async () => {
  const page = await openStudio(browser, server.url);
  // a folder with a C file in it, and no project.json
  await page.evaluate(async () => {
    const dir = await (await navigator.storage.getDirectory()).getDirectoryHandle('hello', { create: true });
    const w = await (await dir.getFileHandle('hello.c', { create: true })).createWritable();
    await w.write('#include <stdio.h>\n\nint main(void) {\n  puts("HELLO");\n  return 0;\n}\n');
    await w.close();
    window.__pickName = 'hello';
  });
  await page.evaluate(() => window.breadbinStudio.openFolder());
  await page.waitForFunction(() => window.breadbinStudio.meta.name === 'hello' && window.breadbinStudio.path === 'hello.c');
  assert.match(await run(page), /^Built in/);
  assert.ok(!(await page.evaluate(() => 'gen/bb.h' in window.breadbinStudio.files)), 'no runtime for plain cc65');
  // the sprite editor offers to start the assets
  await page.click('.studio-mode[data-mode=sprites]');
  await page.waitForSelector('.studio-noassets button');
  await page.click('.studio-noassets button');
  await page.waitForSelector('.studio-sprites:not([hidden]) .studio-paint');
  assert.ok(await page.evaluate(() => ['assets/sprites.json', 'assets/tiles.json', 'assets/map.json', 'assets/music.json'].every((p) => p in window.breadbinStudio.files)));
  assert.match(await run(page), /^Built in/);
  assert.ok(await page.evaluate(() => 'gen/bb.h' in window.breadbinStudio.files), 'now with the runtime');
});

test('export and import a zip', async () => {
  const page = await openStudio(browser, server.url);
  const bytes = await page.evaluate(async () => {
    const { zip } = await import('./studio/zip.js');
    return [...zip(window.breadbinStudio.files)];
  });
  await page.evaluate(async (b) => {
    const files = new File([new Uint8Array(b)], 'bubbler.zip');
    // a renamed copy, so it is a project of its own
    const { unzip, zip } = await import('./studio/zip.js');
    const f = await unzip(new Uint8Array(await files.arrayBuffer()));
    f['project.json'] = new TextEncoder().encode(JSON.stringify({ name: 'Imported', lang: 'c', entry: 'src/main.c' }));
    await window.breadbinStudio.importZip(new File([zip(f)], 'imported.zip'));
  }, bytes);
  await page.waitForFunction(() => window.breadbinStudio.meta.name === 'Imported');
  assert.ok(await page.evaluate(() => Object.keys(window.breadbinStudio.files).length > 10));
});

test('the projects menu and the cheat sheet open', async () => {
  const page = await openStudio(browser, server.url);
  await page.click('.studio-project');
  await page.waitForSelector('.studio-picker[open]');
  const cards = await page.$$eval('.studio-picker .studio-game b', (els) => els.map((e) => e.textContent));
  assert.deepEqual(cards.slice(0, 4), ['Bubbler', 'Bouncer', 'Rally', 'Serpent']);
  assert.ok(await page.$$eval('.studio-picker .studio-game', (els) => els.every((e) => e.querySelector('canvas')?.width)), 'each with its picture');
  await page.keyboard.press('Escape');
  await page.keyboard.press('F1');
  await page.waitForSelector('.studio-help[open]');
  assert.match(await page.$eval('.studio-help', (e) => e.textContent), /bb_spr\(unsigned char n/);
});

test('CARD: drawn on, stamped with a sprite, kept as a PNG and shown in Projects', async () => {
  const page = await openStudio(browser, server.url);
  const color = () => page.evaluate(async () => {
    const { decode } = await import('./studio/assets/png.js');
    const { rgba } = await decode(window.breadbinStudio.files['assets/card.png']);
    return [...rgba.slice((3 * 64 + 3) * 4, (3 * 64 + 3) * 4 + 4)];
  });
  await page.click('.studio-project');
  await (await page.waitForSelector('.studio-picker[open] .studio-picker-face')).click();
  await page.waitForSelector('.studio-cardedit .studio-stamp');
  await page.click('.studio-cardedit .studio-color:nth-child(2)'); // white
  const at = await page.$eval('.studio-cardedit .studio-paint', (c) => { const r = c.getBoundingClientRect(); return { x: r.x, y: r.y, cell: r.width / 64 }; });
  const click = (x, y) => page.mouse.click(at.x + (x + 0.5) * at.cell, at.y + (y + 0.5) * at.cell);
  await click(3, 3);
  assert.deepEqual(await color(), [255, 255, 255, 255]);
  const before = await page.evaluate(() => window.breadbinStudio.editors.card.rows.join('\n'));
  await page.click('.studio-cardedit .studio-stamp');
  await click(32, 32);
  assert.notEqual(await page.evaluate(() => window.breadbinStudio.editors.card.rows.join('\n')), before, 'stamped');
  await page.evaluate(() => window.breadbinStudio.editors.card.undo());
  assert.equal(await page.evaluate(() => window.breadbinStudio.editors.card.rows.join('\n')), before, 'and undone');
  await page.evaluate(() => window.breadbinStudio.saveNow());
  await page.click('.studio-project');
  await page.waitForSelector('.studio-picker[open] .studio-game[aria-current]');
  await page.waitForSelector('.studio-picker .studio-game[aria-current] canvas'); // (the pictures come in after the cards)
  assert.deepEqual(await page.$eval('.studio-picker .studio-game[aria-current] canvas', (c) => [...c.getContext('2d').getImageData(3 * c.width / 64, 3 * c.width / 64, 1, 1).data]), [255, 255, 255, 255]);
});

test('a copy of an example from before the cards shows the example\'s own', async () => {
  const page = await openStudio(browser, server.url);
  const same = await page.evaluate(async () => {
    const [{ BrowserStore }, { exampleCard }] = await Promise.all([import('./studio/storage.js'), import('./studio/examples.js')]);
    const old = { ...window.breadbinStudio.files };
    delete old['assets/card.png'];
    await new BrowserStore('kubo').write(old);
    await window.breadbinStudio.openExample('kubo');
    return String(window.breadbinStudio.files['assets/card.png']) === String(await exampleCard({ id: 'kubo' }));
  });
  assert.ok(same);
});

test('Reset Studio clears custom browser projects, edits and Studio settings', async () => {
  const page = await openStudio(browser, server.url);
  await page.evaluate(async () => {
    window.confirm = () => true;
    localStorage.setItem('breadbin.studio.sideWidth', '512');
    await window.breadbinStudio.openNew({ ...window.breadbinStudio.files }, 'Custom Game');
  });
  await page.waitForFunction(() => window.breadbinStudio.meta.name === 'Custom Game');
  await page.click('.studio-project');
  await page.waitForSelector('.studio-picker[open] .studio-reset-btn');
  await page.click('.studio-reset-btn');
  await page.waitForFunction(() => window.breadbinStudio.meta.name === 'Bubbler');
  const state = await page.evaluate(async () => {
    const { browserProjects } = await import('./studio/storage.js');
    return {
      projects: await browserProjects(),
      sideWidth: localStorage.getItem('breadbin.studio.sideWidth'),
    };
  });
  assert.deepEqual(state.projects, ['bubbler']);
  assert.equal(state.sideWidth, null);
  assert.deepEqual(page.errors, []);
});

test('every example builds in the browser\'s worker', async () => {
  const page = await openStudio(browser, server.url);
  for (const id of ['bouncer', 'blank', 'bubbler']) {
    await page.evaluate((id) => window.breadbinStudio.openExample(id), id);
    assert.match(await run(page), /^Built in/, id);
    await page.evaluate(() => window.breadbinStudio.stop());
  }
  assert.deepEqual(page.errors, []);
});

test('Share & export: the web page is one file that plays the game without the Studio', async () => {
  const page = await openStudio(browser, server.url);
  await page.evaluate(() => (window.breadbinStudio.download = (name, bytes) => (window.__dl = { name, text: new TextDecoder().decode(bytes) })));
  await page.click('.studio-share');
  await page.waitForSelector('.studio-export[open] .studio-card');
  const cards = await page.$$eval('.studio-export .studio-card b', (b) => b.map((x) => x.textContent));
  assert.deepEqual(cards, ['A link', 'Web page', 'C64 program']);
  await (await page.$$('.studio-export .studio-card'))[1].click();
  const dl = await (await page.waitForFunction(() => window.__dl, { timeout: 30000 })).jsonValue();
  assert.equal(dl.name, 'bubbler.html');
  // opened on its own, away from the Studio: the game's title screen
  const p2 = await (await browser.createBrowserContext()).newPage();
  const errors = [];
  p2.on('pageerror', (e) => errors.push(e.message));
  await p2.setContent(dl.text);
  assert.equal(await p2.title(), 'Bubbler');
  await p2.click('.start');
  // the title's yellow-green BUBBLER (colour 7) is on the canvas
  await p2.waitForFunction(() => {
    const d = document.querySelector('canvas').getContext('2d').getImageData(0, 0, 384, 272).data;
    for (let i = 0; i < d.length; i += 4) if (d[i] === 0xb8 && d[i + 1] === 0xc7 && d[i + 2] === 0x6f) return true;
    return false;
  }, { timeout: 15000 });
  assert.deepEqual(errors, []);
  await p2.close();
});

test('a lesson: the jump made a setting, run, tuned higher, step by step', { skip: offline, timeout: 120000 }, async () => {
  const page = await openStudio(browser, server.url);
  await page.evaluate(() => window.breadbinStudio.startLesson('jump'));
  await page.waitForSelector('.studio-lesson:not([hidden])');
  const n = () => page.$eval('.studio-lesson-n', (e) => e.textContent);
  const next = async () => {
    await page.waitForSelector('.studio-lesson.done .studio-lesson-next:not([disabled])', { timeout: 60000 });
    await page.click('.studio-lesson-next');
  };
  assert.equal(await n(), '1 / 3');
  await page.evaluate(() => [...document.querySelectorAll('.studio-lesson button')].find((b) => b.textContent === 'Show me').click());
  await next();
  assert.equal(await n(), '2 / 3');
  assert.match(await run(page), /^Built in/);
  await next();
  assert.equal(await n(), '3 / 3');
  await page.waitForSelector('.studio-tuning input[aria-label=jump]', { timeout: 60000 });
  await page.$eval('.studio-tuning input[aria-label=jump]', (i) => {
    i.value = -10;
    i.dispatchEvent(new Event('input'));
    i.dispatchEvent(new Event('change'));
  });
  await next();
  await page.waitForFunction(() => /That's the lesson/.test(document.querySelector('.studio-lesson').textContent));
  assert.match(await page.evaluate(() => window.breadbinStudio.files['src/main.c']), /^signed char jump = -10;/m);
  assert.deepEqual(page.errors, []);
});

test('History: each Run keeps a version; restore puts the project back as it was', { timeout: 120000 }, async () => {
  const page = await openStudio(browser, server.url);
  await page.evaluate(() => window.breadbinStudio.openExample('blank'));
  assert.match(await run(page), /^Built in/);
  const before = await page.evaluate(() => window.breadbinStudio.files['src/main.c']);
  await page.evaluate(() => window.breadbinStudio.edited('src/main.c', window.breadbinStudio.files['src/main.c'].replace('int y = 100;', 'int y = 90;')));
  assert.match(await run(page), /^Built in/);
  await page.evaluate(() => window.breadbinStudio.openPicker());
  await page.waitForSelector('.studio-picker-history summary');
  await page.click('.studio-picker-history summary');
  await page.waitForFunction(() => document.querySelectorAll('.studio-history-row').length >= 2, { timeout: 10000 });
  assert.match(await page.$eval('.studio-history-row', (r) => r.textContent), /main\.c/);
  page.on('dialog', (d) => d.accept());
  await page.evaluate(() => [...document.querySelectorAll('.studio-history-row')][1].querySelector('button').click());
  await page.waitForFunction((b) => window.breadbinStudio.files['src/main.c'] === b, { timeout: 10000 }, before);
  assert.deepEqual(page.errors, []);
});

test('the cheat sheet: a call tapped goes into the code at the cursor', async () => {
  const page = await openStudio(browser, server.url);
  await page.evaluate(() => window.breadbinStudio.openFile('src/main.c', { line: 1 }));
  await page.evaluate(() => (window.breadbinStudio.vscode.insert = (s) => (window.__inserted = s)));
  await page.evaluate(() => window.breadbinStudio.openHelp());
  await page.waitForSelector('.studio-help[open] .studio-help-sig');
  await page.evaluate(() => [...document.querySelectorAll('.studio-help-sig')].find((b) => b.textContent.includes('bb_spr(')).click());
  assert.equal(await page.evaluate(() => window.__inserted), 'bb_spr($0)', 'name(), the cursor between the brackets');
  assert.equal(await page.$('.studio-help[open]'), null, 'the sheet closed');
  assert.deepEqual(page.errors, []);
});

test('the look: Classic, always, before the first paint; Settings has no look to pick; a ?look= in a link changes nothing', async () => {
  const page = await openStudio(browser, server.url);
  const look = () => page.evaluate(() => ({
    theme: document.documentElement.dataset.theme,
    page: getComputedStyle(document.body).backgroundColor,
    code: getComputedStyle(document.querySelector('.studio-vscode-frame')).backgroundColor,
    font: getComputedStyle(document.body).fontFamily,
  }));
  const classic = await look();
  assert.equal(classic.theme, 'classic');
  assert.equal(classic.page, 'rgb(53, 40, 121)', 'the C64\'s blue screen');
  assert.equal(classic.code, 'rgb(53, 40, 121)', 'the code on it too');
  assert.match(classic.font, /PXL 64/);
  assert.ok(await page.evaluate(() => document.fonts.ready.then(() => document.fonts.check('16px "PXL 64"'))), 'the C64 type loaded');
  await page.click('#open-settings');
  assert.equal(await page.$('.theme-picker, .theme-choice'), null, 'no look to pick');
  await page.keyboard.press('Escape');
  await page.evaluate(() => localStorage.setItem('breadbin.settings', JSON.stringify({ theme: 'bakery' }))); // (saved by an older breadbin)
  await page.goto(`${server.url}?look=bakery#demos`, { waitUntil: 'domcontentloaded' });
  await page.waitForSelector('#demos .shelf-head');
  assert.equal(await page.evaluate(() => document.documentElement.dataset.theme), 'classic', 'an old saved look or a link\'s ?look: still Classic');
  assert.deepEqual(page.errors, []);
});


test('the editors fit a narrower window: Music\'s transport over its columns, the tile\'s canvas big enough to paint, the mode tabs named', async () => {
  for (const width of [1100, 1400]) {
    const page = await openStudio(browser, server.url, { width, height: 760 });
    await page.evaluate(() => window.breadbinStudio.setMode('music'));
    const [bar, cols] = await page.evaluate(() => ['.studio-transport', '.studio-musiccols'].map((s) => { const b = document.querySelector(s).getBoundingClientRect(); return { x: b.x, y: b.y, w: b.width, bottom: b.bottom }; }));
    assert.ok(cols.y >= bar.bottom - 1 && cols.w >= bar.w - 1, `at ${width}: the transport above the columns, as wide`);
    await page.evaluate(() => window.breadbinStudio.setMode('tiles'));
    await page.waitForFunction(() => document.querySelector('.studio-tiles .studio-canvasbox canvas')?.getBoundingClientRect().width >= 100, { timeout: 5000 }); // (an 8×8 tile: 12px a cell or more)
    assert.ok(await page.$$eval('.studio-mode', (ms) => ms.every((m) => m.textContent.trim() && m.getBoundingClientRect().width > 30)), `at ${width}: every mode tab shows its name`);
    assert.deepEqual(page.errors, []);
    await page.close();
  }
});

/** In the page: contrast(element), its text's colour against what is under it. */
function addContrast() {
  const lum = (c) => c.match(/[\d.]+/g).slice(0, 3).map((v) => v / 255).map((v) => (v <= 0.03928 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4)).reduce((s, v, i) => s + v * [0.2126, 0.7152, 0.0722][i], 0);
  const opaque = (c) => (c.match(/[\d.]+/g)[3] ?? 1) > 0.5;
  const under = (e) => { for (; e; e = e.parentElement) { const c = getComputedStyle(e).backgroundColor; if (opaque(c)) return c; } return 'rgb(0, 0, 0)'; };
  window.contrast = (e) => {
    const a = lum(getComputedStyle(e).color), b = lum(under(e));
    return (Math.max(a, b) + 0.05) / (Math.min(a, b) + 0.05);
  };
}

test('every editor reads: its text at 4.5:1 or more on its background, no smaller than 11px, no button cutting its label (1100 and 1400 wide)', async () => {
  const problems = [];
  for (const width of [1100, 1400]) {
    const page = await openStudio(browser, server.url, { width, height: 820 });
    await page.evaluate(addContrast);
    for (const mode of ['code', 'sprites', 'tiles', 'map', 'music', 'card']) {
      await page.evaluate((m) => window.breadbinStudio.setMode(m), mode);
      await sleep(500);
      problems.push(...(await page.evaluate((where) => {
        const shown = (e) => { const r = e.getBoundingClientRect(); return r.width > 0 && r.top < innerHeight && r.bottom > 0 && r.left < innerWidth && r.right > 0 && !e.closest('[hidden], [disabled], :disabled'); };
        const out = [];
        const studio = document.querySelector('.studio');
        const texts = document.createTreeWalker(studio, NodeFilter.SHOW_TEXT, { acceptNode: (n) => (n.textContent.trim() ? NodeFilter.FILTER_ACCEPT : NodeFilter.FILTER_REJECT) });
        for (let n; (n = texts.nextNode());) {
          const e = n.parentElement;
          // (a tracker's empty cell is a faint placeholder, on purpose)
          if (!shown(e) || e.closest('.studio-mconly, .studio-help, dialog, .studio-files, .studio-cell.empty')) continue;
          const s = getComputedStyle(e);
          if (s.opacity < 1 || e.closest('[style*="opacity"]')) continue;
          const ratio = window.contrast(e);
          const label = `${where} "${n.textContent.trim().slice(0, 24)}"`;
          if (ratio < 4.5) out.push(`${label}: contrast ${ratio.toFixed(1)}`);
          if (parseFloat(s.fontSize) < 11) out.push(`${label}: ${s.fontSize}`);
        }
        for (const b of studio.querySelectorAll('button, .studio-mode')) if (shown(b) && b.textContent.trim() && b.scrollWidth > b.clientWidth + 1) out.push(`${where} "${b.textContent.trim()}": its label cut`);
        return out;
      }, `${width} ${mode}`)));
    }
    // also audit the Projects and Help dialogs for font size >= 11px and readable contrast
    for (const [label, open] of [['projects', () => page.click('.studio-project')], ['help', () => page.keyboard.press('F1')]]) {
      await open();
      await page.waitForSelector('dialog[open]');
      problems.push(...(await page.evaluate((where) => {
        const dlg = document.querySelector('dialog[open]');
        const out = [];
        const texts = document.createTreeWalker(dlg, NodeFilter.SHOW_TEXT, { acceptNode: (n) => (n.textContent.trim() ? NodeFilter.FILTER_ACCEPT : NodeFilter.FILTER_REJECT) });
        for (let n; (n = texts.nextNode());) {
          const e = n.parentElement;
          const r = e.getBoundingClientRect();
          if (!r.width || !r.height || e.closest('[hidden], .studio-card-art')) continue;
          const s = getComputedStyle(e);
          if (parseFloat(s.fontSize) < 11) out.push(`${where} "${n.textContent.trim().slice(0, 24)}": ${s.fontSize}`);
          const ratio = window.contrast(e);
          if (ratio < 4.5) out.push(`${where} "${n.textContent.trim().slice(0, 24)}": contrast ${ratio.toFixed(1)}`);
        }
        return out;
      }, `${width} ${label}`)));
      await page.keyboard.press('Escape');
    }
  }
  assert.deepEqual([...new Set(problems)], []);
});

test('⛶ Full screen: the code editor takes the whole screen, the bar over it; again, Esc or another mode comes back', async () => {
  const page = await openStudio(browser, server.url, { width: 1400, height: 860 });
  const box = () => page.$eval('.studio-vscode-frame', (f) => { const r = f.getBoundingClientRect(); return { w: r.width, h: r.height, side: !!document.querySelector('.studio-side')?.offsetParent }; });
  const before = await box();
  await page.click('.studio-codefull');
  await page.waitForFunction(() => document.querySelector('.studio').hasAttribute('data-codefull'));
  const full = await box();
  assert.ok(full.w > 1300 && full.h > before.h, `the editor ${before.w}x${before.h} -> ${full.w}x${full.h}`);
  assert.equal(full.side, false, 'the C64 panel is out of the way');
  assert.ok(await page.$eval('.studio-run', (b) => b.getBoundingClientRect().height > 0), 'Run is still there');
  assert.equal(await page.$eval('.studio-codefull', (b) => b.getAttribute('aria-pressed')), 'true');
  // again: back as it was
  await page.click('.studio-codefull');
  assert.deepEqual(await box(), before);
  // another mode leaves it too
  await page.click('.studio-codefull');
  await page.evaluate(() => window.breadbinStudio.setMode('sprites'));
  assert.equal(await page.$eval('.studio', (s) => s.hasAttribute('data-codefull')), false);
  // and the browser's own way out (Esc ends its full screen)
  await page.evaluate(() => window.breadbinStudio.setMode('code'));
  await page.click('.studio-codefull');
  await page.waitForFunction(() => document.fullscreenElement === document.querySelector('.studio'), { timeout: 5000 });
  await page.evaluate(() => document.exitFullscreen());
  await page.waitForFunction(() => !document.querySelector('.studio').hasAttribute('data-codefull'), { timeout: 5000 });
  assert.deepEqual(page.errors, []);
});
