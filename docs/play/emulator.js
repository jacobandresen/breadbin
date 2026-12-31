// emulator - the full-screen emulator view: fetch a game or demo, prepare it
// with the engine and start it in vc64web, with the touch pad on request.
// Launching announces itself with a 'breadbin:launch' event (Tunes pauses).

import * as ia from './ia.js';
import * as emu from './emu.js';
import * as store from './store.js';
import { pick, prepare, patchedKernal, patchedBasic, joinSplit } from './engine.js';
import { createPad, SPACE } from './touch.js';
import { swapScript } from './drive.js';
import { pollGamepads } from './gamepad.js';
import { settings, save, loadRoms } from './settings.js';
import { $, h, pixel, toast, share } from './ui.js';
import { GameTools } from './tools.js';

const TOUCH = matchMedia('(pointer: coarse)');
let session = null;
let pad = null;
let port = 2; // the joystick port the keys, gamepad and pad drive
let stopGamepads = null;
let swapDisk = null; // puts the next side of a multi-disk release in the drive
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

/** One of breadbin's own games (games.js), as this deploy has it. */
async function ownGame(item) {
  const r = await fetch(new URL(item.prg, import.meta.url), { cache: 'no-cache' });
  if (!r.ok) throw new Error(`${item.title} isn't here (${r.status}): run \`make games\``);
  return { name: `${item.id}.prg`, bytes: new Uint8Array(await r.arrayBuffer()) };
}

/** The program of `item`: { name, bytes, sides? }, downloaded (`progress(got, total)`) unless it came in the link. */
async function fetchProgram(item, progress) {
  if (item.bytes) return { name: item.name, bytes: item.bytes }; // in the link itself (cart.js, the Studio's Share)
  if (item.prg) return ownGame(item);
  return item.parts ? releaseParts(item, progress) : archiveFile(item.ia || item.id, progress);
}

async function prepareLaunch(item, progress) {
  const { name, bytes, sides } = await fetchProgram(item, progress);
  const roms = await loadRoms();
  // a trackmo or a game whose loader runs on the drive gets a real 1541
  if (item.rom1541 && !roms.floppy) roms.floppy = await freeDrive();
  const kernal = roms.kernal ? null : await patchedKernal(store.cachedBytes, !!roms.floppy);
  const basic = kernal && (await patchedBasic(store.cachedBytes));
  const file = { ...(await prepare(name, bytes, { canMount: !!roms.floppy, prefer: item.run || '' })), boot: item.boot };
  const all = sides || (file.disks.length > 1 && file.disks.map((d) => ({ name: d, zip: [name, bytes] }))) || [];
  setDisks(file, all);
  // the virtual drive also gets the other sides, and turns the disk over itself
  if (file.vdrive) {
    file.others = await Promise.all(all.filter((d) => d.name !== file.name).map(async (d) => d.bytes || (await prepare(...d.zip, { prefer: d.name })).bytes));
  }
  return { roms, kernal, basic, file };
}

function configurePlayerUi(kind, item, note) {
  tools.attach(session);
  stopGamepads?.();
  stopGamepads = pollGamepads((m) => session?.send(m), () => port);
  setPort(port);
  // a demo is watched, not played: no stick controls, and a note on what to expect
  $('#emu-port').hidden = $('#emu-pad').hidden = kind !== 'game';
  $('#emu-space').hidden = kind !== 'demo';
  if (kind === 'demo') {
    note.textContent = item.rom1541
      ? 'A trackmo loads from the emulated 1541 at real-drive speed: the screen can stay dark for a minute while it does.'
      : 'Sit back: demos run by themselves. SPACE often skips to the next part.';
  }
  setPad(settings.pad && kind === 'game');
  if (item.wip) toast('🚧 Work in progress: this one may not start or play right.');
}

/** Start `item` (one of breadbin's games, one from a link, or a demo). */
export async function launch(kind, item) {
  dispatchEvent(new Event('breadbin:launch'));
  const [stage, status, note] = [$('#emu-stage'), $('#emu-status'), $('#emu-note')];
  $('#emu-title').textContent = pixel(item.title);
  playing = { tab: { game: 'games', tune: 'tunes' }[kind] || 'demos', item, kind };
  note.textContent = status.textContent = '';
  const shelf = playing.tab[0].toUpperCase() + playing.tab.slice(1);
  Object.assign($('#emu-close'), { textContent: `← ${shelf}`, title: `Back to the ${playing.tab} (Esc)` });
  const bar = h('i');
  const label = h('div', {}, `SEARCHING FOR ${item.title.toUpperCase()}`);
  stage.replaceChildren(h('div.emu-loading', {}, label, h('div.bar', {}, bar)));
  opener = document.activeElement?.closest?.('.card, .tune, a, button') || opener;
  $('#emu').hidden = false;
  if (!document.fullscreenElement && navigator.userActivation?.isActive !== false) Promise.resolve(goFull?.()).catch(() => {});
  if (!history.state?.emu) history.pushState({ emu: true }, '');
  const progress = (got, total) => {
    label.textContent = 'LOADING';
    bar.style.width = total ? `${Math.round((got / total) * 100)}%` : `${Math.min(95, got / 2000)}%`;
  };
  try {
    const { roms, kernal, basic, file } = await prepareLaunch(item, progress);
    bar.style.width = '100%';
    port = 2;
    if (!item.bytes) store.recordPlay({ kind, id: item.id, item });
    session = emu.run(stage, file, {
      roms, kernal, basic, port, border: !item.prg,
      onState: (s) => (status.textContent = s.running ? (s.warping ? 'warp' : 'running') : 'paused'),
      onDrive: (d) => {
        if (d.event === 'load') status.textContent = `loaded ${d.name}`;
        if (d.event === 'missing') note.textContent = `The program asked the drive for "${d.name}", which isn't on this disk.`;
      },
      onSilent: (waits) => ($('#emu-sound').hidden = !waits),
      onPlayerKey: playerAct,
      onAlert: (text) => (note.textContent = /jammed/.test(text) ? 'The program crashed the C64 (its CPU jammed), so the emulator restarted it.' : text),
    });
    status.textContent = 'starting…';
    configurePlayerUi(kind, item, note);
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
  if (on && session) pad = createPad($('#emu'), (m) => session.send(m), { port, keys: !playing.item.prg }); // (our own games need the joystick alone)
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
$('#emu-space').addEventListener('click', () => {
  const own = session;
  own?.send({ bbkey: [...SPACE, 1] });
  setTimeout(() => own?.send({ bbkey: [...SPACE, 0] }), 100);
  own?.frame.focus();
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
// a phone's bar has the way back, Share and Fullscreen; the rest is behind More
const showMore = (on) => {
  $('.emu-bar').classList.toggle('all', on);
  $('#emu-more').setAttribute('aria-expanded', String(on));
};
$('#emu-more').addEventListener('click', () => showMore(!$('.emu-bar').classList.contains('all')));

// a call, another app, the phone turned round: a game on a phone waits, and goes on when you say so
let leftAt = 0;
const canWait = () => TOUCH.matches && playing?.kind === 'game' && session?.started && !tools.stop && $('#emu-paused').hidden;
function setPaused(on) {
  $('#emu-paused').hidden = !on;
  session?.pause(on);
  if (on) $('#emu-paused').focus();
  else session?.frame.focus();
}
$('#emu-paused').addEventListener('click', () => setPaused(false));
document.addEventListener('visibilitychange', () => {
  if (document.hidden) {
    if (!canWait()) return;
    leftAt = Date.now();
    setPaused(true);
  } else if (Date.now() - leftAt < 1000 && !$('#emu-paused').hidden) setPaused(false); // (an iPad is "away" for a moment as it goes fullscreen)
});

matchMedia('(orientation: landscape)').addEventListener('change', () => canWait() && setPaused(true));
// a long press or two quick taps on the player are play, not a menu, a selection or a zoom
for (const type of ['contextmenu', 'selectstart', 'dblclick', 'gesturestart']) {
  $('#emu').addEventListener(type, (e) => TOUCH.matches && !e.target.closest('input, textarea, .emu-tools') && e.preventDefault());
}

/** Stop the session and hide the player. */
function closeEmu() {
  setPad(false);
  showMore(false);
  $('#emu-paused').hidden = true;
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
// Esc closes the player, as it closes a sheet (from fullscreen it leaves that first); Alt+Enter goes in and
// out of fullscreen. Pressed inside the C64 they come by onPlayerKey.
function playerAct(key) {
  if (key === 'fullscreen') $('#emu-full').click();
  else if (!document.fullscreenElement) $('#emu-close').click();
}
addEventListener('keydown', (e) => {
  const key = emu.playerKey(e);
  if (!key || $('#emu').hidden || document.querySelector('dialog[open]')) return;
  if (e.target.closest?.('.emu-tools input, .emu-tools textarea')) return;
  e.preventDefault();
  playerAct(key);
});
// the player is a step in the history, so Back (a swipe on a phone) closes it
$('#emu-close').addEventListener('click', () => (history.state?.emu ? history.back() : closeEmu()));
addEventListener('popstate', () => $('#emu').hidden || closeEmu());
// iPhone Safari has no fullscreen for pages (the player fills the screen
// anyway); iPad Safari has it with the webkit prefix
const emuEl = $('#emu');
const goFull = emuEl.requestFullscreen?.bind(emuEl) || emuEl.webkitRequestFullscreen?.bind(emuEl);
$('#emu-full').hidden = !goFull;
emuEl.classList.toggle('always-full', !goFull);
$('#emu-full').addEventListener('click', () => {
  const exit = document.exitFullscreen?.bind(document) || document.webkitExitFullscreen?.bind(document);
  if (document.fullscreenElement || document.webkitFullscreenElement) exit();
  else Promise.resolve(goFull()).then(() => session?.frame.focus());
});
