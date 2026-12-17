// emulator - the full-screen emulator view: fetch a game or demo, prepare it
// with the engine and start it in vc64web, with the touch pad on request.
// Launching announces itself with a 'breadbin:launch' event (Tunes pauses).

import * as ia from './ia.js';
import * as emu from './emu.js';
import * as store from './store.js';
import { pick, prepare, patchedKernal, patchedBasic, joinSplit } from './engine.js';
import { createPad } from './touch.js';
import { swapScript } from './drive.js';
import { scroller } from './scroller.js';
import { pollGamepads } from './gamepad.js';
import { settings, save, loadRoms } from './settings.js';
import { $, h, pixel, toast, share } from './ui.js';
import { GameTools } from './tools.js';

let session = null;
let pad = null;
let port = 2; // the joystick port the keys, gamepad and pad drive
let stopGamepads = null;
let swapDisk = null; // puts the next side of a multi-disk release in the drive
let intro = null; // the scroller for a game whose loader breadbin patched
let playing = null; // what runs, as { tab, item }, for the Share button

/** The file to boot from an Internet Archive item. */
async function archiveFile(id, progress) {
  const meta = await ia.metadata(id);
  const names = (meta.files || []).map((f) => f.name);
  const name = await pick(names, meta.metadata?.emulator_start);
  if (!name) throw new Error('this item has no C64 disk, tape or program file');
  const bytes = await ia.download(id, name, progress);
  // the item's other disks are the release's other sides, in name order (Tower
  // Power's ..._Side_A.d64 and ..._Side_B.d64): the Disk button puts them in
  const disks = names.filter((n) => /\.(d64|g64)$/i.test(n)).sort();
  if (!/\.(d64|g64)$/i.test(name) || disks.length < 2) return { name, bytes };
  const sides = await Promise.all(disks.map(async (n) => ({ name: n, bytes: n === name ? bytes : await ia.download(id, n) })));
  return { name, bytes, sides };
}

/**
 * A release spread over several Internet Archive items (`item.parts`), all
 * downloaded: a cartridge EasySplit cut across disks, joined into one (an
 * EasyFlash .crt, which needs no drive), or else the sides of a disk game,
 * starting with the first.
 */
async function releaseParts(item, progress) {
  const disks = [];
  for (const [i, id] of item.parts.entries()) disks.push(await archiveFile(id, (got, total) => progress(got + i * total, total * item.parts.length)));
  try {
    return { name: `${item.title.replace(/[^\w]+/g, '_')}.crt`, bytes: await joinSplit(disks.map((d) => d.bytes)) };
  } catch {
    return { ...disks[0], sides: disks };
  }
}

/**
 * breadbin's free 1541 DOS (tools/drive), for what runs code on the drive:
 * Pascual DOS with the job queue and entry points fast loaders use.
 */
async function freeDrive() {
  return new Uint8Array(await (await fetch(new URL('dos1541.rom', import.meta.url))).arrayBuffer());
}

/** A download that failed, in words: the archive's servers are often just busy. */
function loadError(e) {
  const m = e.message || String(e);
  if (/^(429|5\d\d)\b/.test(m)) return `The Internet Archive is busy right now (${m.split(' ')[0]}). Try again in a minute.`;
  if (/Failed to fetch|NetworkError|Load failed|network/i.test(m)) return 'The download didn\'t come through. Check the connection and try again.';
  return m;
}

/** The scroller for a game whose loader breadbin patched. */
const hackedBy = (title) =>
  `HACKED BY CLAUDE CODE ... ${title.toUpperCase()} HAD ITS LOADER PATCHED TO RUN ON THE FREE MEGA65 OPEN ROMS AND BREADBIN'S VIRTUAL DRIVE, NO COMMODORE ROMS NEEDED ... GREETINGS TO THE MEGA65 TEAM, VICE, EXOMIZER, EASYFLASH AND THE SCENE THAT KEPT THESE GAMES ALIVE ...      `;

/** The program of `item`: { name, bytes, sides? }, downloaded (`progress(got, total)`) unless it came in the link. */
async function fetchProgram(item, progress) {
  if (item.bytes) return { name: item.name, bytes: item.bytes }; // in the link itself (cart.js, the Studio's Share)
  if (item.gb) return { name: item.gb.split('/').pop(), bytes: await ia.gb64Game(item.gb, progress) };
  return item.parts ? releaseParts(item, progress) : archiveFile(item.ia || item.id, progress);
}

/** Start `item` (a game from GameBase64 or the archive, or a demo). */
export async function launch(kind, item) {
  dispatchEvent(new Event('breadbin:launch'));
  const [stage, status, note] = [$('#emu-stage'), $('#emu-status'), $('#emu-note')];
  $('#emu-title').textContent = pixel(item.title);
  playing = { tab: { game: 'games', tune: 'tunes' }[kind] || 'demos', item };
  const online = $('#emu-online');
  online.hidden = kind !== 'game' || !ia.onlineAt(item);
  if (!online.hidden) online.href = ia.onlineAt(item);
  note.textContent = status.textContent = '';
  const bar = h('i');
  const label = h('div', {}, `SEARCHING FOR ${item.title.toUpperCase()}`);
  stage.replaceChildren(h('div.emu-loading', {}, label, h('div.bar', {}, bar)));
  opener = document.activeElement?.closest?.('.card, .tune, a, button') || opener; // (to give the focus back to on closing)
  $('#emu').hidden = false;
  // a game or a demo starts in fullscreen: the click that started it is the gesture the browser
  // asks for (a link opened cold has none: it starts in the page; ⛶ or Alt+Enter goes full)
  if (!document.fullscreenElement && navigator.userActivation?.isActive !== false) Promise.resolve(goFull?.()).catch(() => {});
  if (!history.state?.emu) history.pushState({ emu: true }, '');
  const progress = (got, total) => {
    label.textContent = 'LOADING';
    bar.style.width = total ? `${Math.round((got / total) * 100)}%` : `${Math.min(95, got / 2000)}%`;
  };
  try {
    const { name, bytes, sides } = await fetchProgram(item, progress);
    bar.style.width = '100%';
    const roms = await loadRoms();
    // a trackmo or a game whose loader runs on the drive gets a real 1541
    if (item.rom1541 && !roms.floppy) roms.floppy = await freeDrive();
    const kernal = roms.kernal ? null : await patchedKernal(store.cachedBytes, !!roms.floppy);
    const basic = kernal && (await patchedBasic(store.cachedBytes));
    const file = { ...(await prepare(name, bytes, { canMount: !!roms.floppy, prefer: item.run || '' })), boot: item.boot, patches: item.patches };
    port = item.port || 2;
    const all = sides || (file.disks.length > 1 && file.disks.map((d) => ({ name: d, zip: [name, bytes] }))) || [];
    setDisks(file, all);
    intro?.stop();
    intro?.el.remove();
    intro = item.patches?.length ? scroller(hackedBy(item.title)) : null;
    if (intro) $('#emu .emu-bar').after(intro.el);
    // the virtual drive also gets the other sides, and turns the disk over itself
    // when a game asks for a file that is on one of them
    if (file.vdrive) file.others = await Promise.all(all.filter((d) => d.name !== file.name).map(async (d) => d.bytes || (await prepare(...d.zip, { prefer: d.name })).bytes));
    if (!item.bytes) store.recordPlay({ kind, id: item.id, item }); // a shared program is in its link, not on a shelf
    session = emu.run(stage, file, {
      roms,
      kernal,
      basic,
      port,
      onState: (s) => (status.textContent = s.running ? (s.warping ? 'warp' : 'running') : 'paused'),
      onDrive: (d) => {
        if (d.event === 'load') status.textContent = `loaded ${d.name}`;
        if (d.event === 'missing') note.textContent = `The program asked the drive for "${d.name}", which isn't on this disk.`;
      },
      // Safari starts vc64web's sound only after a tap inside it: say so
      onAudio: (state) => ($('#emu-sound').hidden = state !== 'suspended'),
      onAlert: (text) => {
        note.textContent = /jammed/.test(text) ? 'The program crashed the C64 (its CPU jammed), so the emulator restarted it.' : text;
      },
    });
    status.textContent = 'starting…';
    tools.attach(session);
    stopGamepads?.();
    stopGamepads = pollGamepads((m) => session?.send(m), () => port);
    setPort(port);
    // a demo is watched, not played: no stick controls, and a note on what to expect
    $('#emu-port').hidden = $('#emu-pad').hidden = kind !== 'game';
    if (kind === 'tune') note.textContent = 'A demo made for this tune, running on the C64: the music is the emulator\'s own SID.';
    if (kind === 'demo') {
      note.textContent = item.rom1541
        ? 'A trackmo loads from the emulated 1541 at real-drive speed: the screen can stay dark for a minute while it does.'
        : 'Sit back: demos run by themselves. SPACE often skips to the next part.';
    }
    setPad(settings.pad && kind === 'game'); // a demo is watched: no pad, and no Pad or Port button for one
    if (item.wip) toast('🚧 Work in progress: this one may not start or play right.');
  } catch (e) {
    stage.replaceChildren(h('div.emu-error', {}, h('b', {}, '?LOAD ERROR'), loadError(e),
      h('button.key.pill.primary', { onclick: () => launch(kind, item) }, 'Try again')));
  }
}

/**
 * With more than one side ({ name, bytes }, or { name, zip: [name, bytes] } for
 * a disk inside the zip), the Disk button puts the next one in drive 8, as a
 * game's "insert side 2" asks: into breadbin's virtual drive, or vc64web's.
 */
function setDisks(file, sides) {
  const button = $('#emu-disk');
  let at = Math.max(0, sides.findIndex((d) => d.name === file.name));
  button.hidden = sides.length < 2;
  const show = () => (button.textContent = `💾 Disk ${at + 1}/${sides.length}`);
  show();
  swapDisk = async () => {
    at = (at + 1) % sides.length;
    show();
    const side = sides[at];
    const bytes = side.bytes || (await prepare(...side.zip, { canMount: true, prefer: side.name })).bytes;
    // pressed early: the side goes in once the first is in (and breadbin's drive with it)
    const own = session;
    while (own && own === session && !own.started) await new Promise((r) => setTimeout(r, 200));
    if (at !== sides.indexOf(side) || own !== session) return; // turned again meanwhile, or closed
    if (file.vdrive) session?.send({ cmd: 'script', script: swapScript(bytes) });
    else session?.send({ cmd: 'load', file_name: side.name, file: bytes });
  };
}

/** Show or hide the on-screen joystick for the running session. */
function setPad(on) {
  pad?.destroy();
  pad = null;
  $('#emu').classList.toggle('touch', on);
  $('#emu-pad').setAttribute('aria-pressed', String(on));
  if (on && session) pad = createPad($('#emu'), (m) => session.send(m), { port });
}

/** Point the keys, gamepad and pad at joystick port `n`. */
function setPort(n) {
  port = n;
  session?.send({ bbport: n });
  pad?.setPort(n);
  $('#emu-port').textContent = `Port ${n}`;
  $('#emu-note').textContent = `Joystick in port ${n}: cursor keys + space, a gamepad or the pad. Doesn't respond? Try Port ${3 - n}.`;
}

$('#emu-port').addEventListener('click', () => {
  setPort(3 - port);
  session?.frame.focus();
});
$('#emu-disk').addEventListener('click', () => {
  swapDisk?.();
  session?.frame.focus();
});
// 🔧 Tools: the cheat finder, the trainer, the monitor (tools.js), in a drawer beside the C64
// (the stage and the drawer side by side in a row; on a phone, one above the other)
const tools = new GameTools();
const emuMain = h('div.emu-main');
$('#emu-stage').before(emuMain);
emuMain.append($('#emu-stage'), tools.el);
tools.onToggle = (on) => $('#emu-tools').setAttribute('aria-pressed', String(on));
$('#emu-tools').addEventListener('click', () => {
  tools.toggle();
  session?.frame.focus();
});
$('#emu-share').addEventListener('click', () => playing && share(playing.item.cart ? 'play' : playing.tab, playing.item.id, playing.item.title));
$('#emu-pad').addEventListener('click', () => {
  const on = !$('#emu').classList.contains('touch');
  save({ pad: on });
  setPad(on);
});
/** Stop the session and hide the player. */
function closeEmu() {
  intro?.stop();
  intro?.el.remove();
  intro = null;
  setPad(false);
  stopGamepads?.();
  stopGamepads = null;
  session?.stop();
  session = null;
  tools.attach(null);
  $('#emu').hidden = true;
  $('#emu-sound').hidden = true;
  if (document.fullscreenElement) document.exitFullscreen();
  // the focus back where the game was started from (its card), so the keys carry on from there
  // (and again once the page has settled: leaving the history entry can drop the focus to the shelf behind)
  const back = opener;
  const refocus = () => back?.isConnected && document.activeElement?.matches('body, .view') && back.focus({ preventScroll: true });
  refocus();
  setTimeout(refocus, 300);
  opener = null;
}
let opener = null;
// Esc closes the player (while the page has the keys; inside the C64 they are the game's), as it closes a sheet
addEventListener('keydown', (e) => {
  if (e.key !== 'Escape' || $('#emu').hidden || document.querySelector('dialog[open]') || document.fullscreenElement) return;
  if (e.target.closest?.('.emu-tools input, .emu-tools textarea')) return;
  $('#emu-close').click();
});
// the player is a step in the history, so Back (a swipe on a phone) closes it
$('#emu-close').addEventListener('click', () => (history.state?.emu ? history.back() : closeEmu()));
addEventListener('popstate', () => $('#emu').hidden || closeEmu());
// iPhone Safari has no fullscreen for pages (the player fills the screen
// anyway); iPad Safari has it with the webkit prefix
const emuEl = $('#emu');
const goFull = emuEl.requestFullscreen?.bind(emuEl) || emuEl.webkitRequestFullscreen?.bind(emuEl);
$('#emu-full').hidden = !goFull;
$('#emu-full').addEventListener('click', () => {
  const exit = document.exitFullscreen?.bind(document) || document.webkitExitFullscreen?.bind(document);
  if (document.fullscreenElement || document.webkitFullscreenElement) exit();
  else Promise.resolve(goFull()).then(() => session?.frame.focus());
});
