// tunes - the Tunes tab: playtested CSDb favourites grouped by the party they
// were released at, the now-playing card and the visualisers. Each row knows
// its HVSC path, so playing needs no CSDb request; the CSDb details (screenshot,
// real names, compo) are fetched afterwards through the relay.

import * as csdb from './csdb.js';
import { sid } from './hvsc.js';
import { verified } from './catalogue.js';
import { settings, save } from './settings.js';
import { SidPlayer, sidHeader } from './sid.js';
import { Viz, NAMES, DEMO, SCENES } from './viz.js';
import { $, h, toast, fmt, nextChip, pixel, share } from './ui.js';

const RADIO_MAX_MS = 4 * 60e3;
const FADE_MS = 3000;
let player;
let viz;
let rows = [];
let current = null;
let radio = false;
let radioTimer = 0;
let playToken = 0;
let demo = false;
let hudTimer = 0;

/** A tune's own demo scene, which opens Demo mode and rides long: Fairlight's
 *  GoatLight gets the orange juice; a game's sound rip (off the composer and
 *  game shelves) the unicorn sled; the rest none (-1). */
function featured(t) {
  const scene = (name) => SCENES.findIndex((s) => s.startsWith(name));
  if (t.id === 137495) return scene('Orange juice');
  return /^(Scene|Demo)/.test(t.shelf || '') ? -1 : scene('Unicorn sled');
}

/** What Demo mode's scrollers and credits say, in parts (" - "): the tune
 *  first, with where it was released when CSDb knows (a scene tune), then the
 *  demo mode's own release and greetings, worded so neither is taken for the other's. */
function demoText(t, author, info) {
  const compo = info?.compo?.place ? `#${info.compo.place} in the ${info.compo.name} compo` : '';
  return [
    t.name, t.composer || author, t.group, t.year || '',
    info?.event && `released at ${info.event}`, compo, info?.rating && `rated ${info.rating.toFixed(1)} on CSDb`,
    'this demo mode was released in Copenhagen, late 2026',
    'greetings to aklt, kodekunstner, and every coder, musician and graphician on the scene',
  ].filter(Boolean).join(' - ');
}

/** The shelves of tools/playtest/tunes.txt, in its order. */
const byShelf = (tunes) => [...Map.groupBy(tunes, (t) => t.shelf || 'Tunes')];

function tuneRow(t) {
  const row = h('button.tune', { onclick: () => playRow(row) },
    h('span.play', {}, '▶'),
    h('div', {}, h('div.tune-name', {}, t.name), h('div.tune-sub', {}, [t.composer, t.group, t.year || ''].filter(Boolean).join(' · '))),
    h('span.tune-rating', {}, t.rating ? `${t.rating.toFixed(1)}★` : ''));
  row.tune = t;
  return row;
}

export async function initTunes() {
  player = new SidPlayer();
  viz = new Viz($('#viz'));
  await viz.ready;
  viz.kind = settings.viz;
  const sel = $('#viz-kind');
  // (the effect and the demo it salutes, short enough to show whole; who made that demo in the tooltip)
  sel.append(...NAMES.map((n, i) => h('option', { value: i, title: n }, n.replace(/ · for .*'s /, ' · '))));
  sel.value = settings.viz;
  sel.addEventListener('change', () => save({ viz: (viz.kind = Number(sel.value)) }));
  $('#btn-demo').addEventListener('click', () => setDemo(!demo));
  $('#demo-next').addEventListener('click', next);
  $('#demo-exit').addEventListener('click', () => setDemo(false));
  // a tap on the demo brings the caption (and, on a touch screen, its buttons) back
  $('#viz').addEventListener('pointerdown', showHud);
  addEventListener('keydown', demoKeys);
  $('#btn-pause').addEventListener('click', () => player.setPaused(!player.paused));
  $('#btn-stop').addEventListener('click', stop);
  $('#btn-skip').addEventListener('click', next);
  $('#btn-share').addEventListener('click', () => current && share('tunes', current.tune.id, current.tune.name));
  $('#btn-c64').addEventListener('click', onC64);
  $('#btn-c64-hack').addEventListener('click', onHack);
  $('#btn-radio').addEventListener('click', () => {
    radio = !radio;
    $('#btn-radio').setAttribute('aria-pressed', String(radio));
    toast(radio ? 'Radio on: shuffling through the list.' : 'Radio off.');
    if (radio && !player.playing) next();
  });
  player.addEventListener('ended', next);
  player.addEventListener('state', updateButtons);
  addEventListener('breadbin:launch', () => player.setPaused(true));
  addEventListener('breadbin:sound', () => {
    player.setWidth(settings.width);
    player.setVolume(settings.volume);
  });
  updateButtons();
  renderNowPlaying(null);
  animate();

  const { tunes } = await verified();
  const list = $('#tune-list');
  for (const [shelf, items] of byShelf(tunes)) {
    const section = items.map(tuneRow);
    const head = h('h3.tune-section', { style: { borderLeftColor: nextChip() } }, pixel(shelf), h('span.count', {}, `${items.length} tunes`));
    head.rows = section;
    heads.push(head);
    rows.push(...section);
    list.append(head, ...section);
  }
  list.prepend(filterBar(tunes));
  if (!rows.length) list.append(h('p.banner', {}, 'No playtested tunes yet: run tools/playtest to build verified.json.'));
  apply();
}

// ── finding a tune: words, a shelf, a decade ──────────────────────────────
// Every word typed must be somewhere in the tune's name, composer, group,
// year, party or shelf; a shelf (picked) and a decade (a chip, let go when
// pressed again) narrow it further. Skip and Radio play only what shows.

const filter = { term: '', shelf: '', era: '' };
const heads = [];
let bar;
const decade = (year) => (parseInt(year) ? `${String(Math.floor(parseInt(year) / 10) * 10).slice(2)}s` : '');

function filterBar(tunes) {
  const chip = (value, n) =>
    h('button.key.pill.tune-chip', { type: 'button', 'aria-pressed': 'false', 'data-value': value, title: `${n} tunes from the ${value}`, onclick: () => {
      filter.era = filter.era === value ? '' : value;
      apply();
    } }, value);
  const count = (pick) => Map.groupBy(tunes, pick);
  const shelves = count((t) => t.shelf || 'Tunes');
  const eras = count((t) => decade(t.year));
  const search = h('input.tune-search', { type: 'search', placeholder: 'Name, composer, year…', 'aria-label': 'Find a tune', oninput: () => {
    filter.term = search.value;
    apply();
  } });
  const shelf = h('select.select.tune-shelf', { 'aria-label': 'Shelf', onchange: () => {
    filter.shelf = shelf.value;
    apply();
  } }, h('option', { value: '' }, `All shelves · ${tunes.length}`), ...[...shelves].map(([s, items]) => h('option', { value: s }, `${s.replace(/:.*/, '')} · ${items.length}`)));
  bar = h('div.tune-filter', {},
    search,
    shelf,
    h('div.tune-chips', { role: 'group', 'aria-label': 'Decades' }, ...['80s', '90s', '00s', '10s', '20s'].filter((e) => eras.has(e)).map((e) => chip(e, eras.get(e).length)), h('output.tune-count', { 'aria-live': 'polite' })),
    h('p.tune-empty', { hidden: true }, 'No tune matches all of that. ', h('button.key.pill', { type: 'button', onclick: clearFilter }, 'Clear the filters')));
  Object.assign(bar, { search, shelf });
  return bar;
}

function clearFilter() {
  Object.assign(filter, { term: '', shelf: '', era: '' });
  apply();
}

/** Show the rows that match the filter; the shelves, the chips and the count follow. */
function apply() {
  if (!bar) return;
  const words = filter.term.toLowerCase().split(/\s+/).filter(Boolean);
  for (const r of rows) {
    const t = r.tune;
    r.haystack ??= [t.name, t.composer, t.group, t.year, t.party, t.shelf].join(' ').toLowerCase();
    r.hidden = (filter.shelf && t.shelf !== filter.shelf) || (filter.era && decade(t.year) !== filter.era) || !words.every((w) => r.haystack.includes(w));
  }
  for (const head of heads) {
    const shown = head.rows.filter((r) => !r.hidden).length;
    head.hidden = !shown;
    head.querySelector('.count').textContent = shown === head.rows.length ? `${shown} tunes` : `${shown} of ${head.rows.length}`;
  }
  const shown = rows.filter((r) => !r.hidden).length;
  bar.querySelector('.tune-count').textContent = shown === rows.length ? `${shown} tunes` : `${shown} of ${rows.length} tunes`;
  bar.querySelector('.tune-empty').hidden = shown > 0;
  if (bar.search.value !== filter.term) bar.search.value = filter.term;
  bar.shelf.value = filter.shelf;
  for (const c of bar.querySelectorAll('.tune-chip')) c.setAttribute('aria-pressed', String(filter.era === c.dataset.value));
}

/** A shared link (#tunes/<id>/play): play that tune; #tunes/demo: Demo mode.
 *  Most browsers let a page make sound (and go full screen) only after a tap or
 *  a key, so if the audio is held back the visitor is asked for one, and the
 *  tune starts with it. */
export function playTune(id) {
  let row;
  if (id === 'demo') {
    setDemo(true); // starts Radio, so a tune is current
    row = current;
  } else {
    row = rows.find((r) => String(r.tune.id) === id);
    if (!row) return toast(`That tune isn't on the list: ${id}`);
    playRow(row); // creates the player's AudioContext on its first run
  }
  // a context the browser allowed is running by now; a held one stays suspended
  setTimeout(() => {
    if (player.ctx?.state !== 'suspended' || current !== row) return;
    toast(`▶ Tap anywhere to play ${row.tune.name}`, 10000);
    const go = () => {
      removeEventListener('pointerdown', go, true);
      removeEventListener('keydown', go, true);
      player.ctx.resume();
      if (demo) $('#viz-stage').requestFullscreen?.().catch(() => {});
      $('#toast').classList.remove('show');
    };
    addEventListener('pointerdown', go, true);
    addEventListener('keydown', go, true);
  }, 500);
}

/** The header's search, on the Tunes tab: the same words as the list's own. */
export function filterTunes(term) {
  filter.term = term;
  apply();
}

/** The tune on a phone's lock screen and in its media controls, with pause and skip. */
function showOnLockScreen(tune) {
  if (!('mediaSession' in navigator)) return;
  navigator.mediaSession.metadata = new MediaMetadata({ title: tune.name, artist: tune.composer || '', album: 'breadbin · SID' });
  const toggle = () => $('#btn-pause').click();
  for (const [action, fn] of [['play', toggle], ['pause', toggle], ['nexttrack', next], ['stop', stop]]) {
    try {
      navigator.mediaSession.setActionHandler(action, fn);
    } catch {} // an action this browser doesn't know
  }
}

async function playRow(row, song = 0) {
  const token = ++playToken;
  current?.classList.remove('current');
  current = row;
  row.classList.add('current', 'loading');
  updateButtons();
  row.scrollIntoView({ block: 'nearest' });
  clearTimeout(radioTimer);
  try {
    await player.init();
    const bytes = await sid(row.tune.hvsc);
    if (token !== playToken) return;
    row.bytes = bytes;
    updateButtons();
    await player.play(bytes, song, { hq: settings.hq });
    player.setWidth(settings.width);
    player.setVolume(settings.volume);
    const header = sidHeader(bytes);
    row.song = song || header.startSong;
    viz.title = row.tune.name;
    viz.demoText = demoText(row.tune, header.author);
    viz.engine.reset(featured(row.tune));
    showHud();
    renderNowPlaying(row, null, header);
    showOnLockScreen(row.tune);
    // CSDb details exist for scene releases (numeric ids), not for game tunes (HVSC paths)
    if (typeof row.tune.id === 'number') csdb.release(row.tune.id).then((info) => {
      if (token !== playToken) return;
      renderNowPlaying(row, info, header);
      viz.demoText = demoText(row.tune, header.author, info);
    }).catch(() => {});
    if (radio) radioTimer = setTimeout(fadeToNext, RADIO_MAX_MS - FADE_MS);
    const following = nextRow();
    if (following && !radio) sid(following.tune.hvsc).catch(() => {}); // warm the cache
  } catch (e) {
    if (token !== playToken) return;
    toast(`${row.tune.name}: ${e.message}`);
  } finally {
    row.classList.remove('loading');
  }
}

/** "On C64": the current tune's demo, built for the C64 and run in the emulator (which pauses the tune here). */
async function onC64() {
  const row = current;
  if (!row) return;
  const button = $('#btn-c64');
  button.disabled = true;
  button.textContent = 'Building…';
  try {
    row.bytes ??= await sid(row.tune.hvsc); // (pressed while the tune was still on its way)
    const [{ demoFor }, { launch }] = await Promise.all([import('./c64demo/index.js'), import('./emulator.js')]);
    const header = sidHeader(row.bytes);
    const { prg } = await demoFor(row.bytes, { song: row.song, title: row.tune.name, author: row.tune.composer || header.author, text: demoText(row.tune, header.author) });
    launch('tune', { id: row.tune.id, title: row.tune.name, name: `${row.tune.name.replace(/[^\w]+/g, '_')}.prg`, bytes: prg });
  } catch (e) {
    toast(`${row.tune.name} on the C64: ${e.message}`);
  } finally {
    button.textContent = '▶ On C64';
    button.disabled = !current;
  }
}

/** "Hack": the current tune's C64 demo as a project in the Hack tab, its asm and C to change and run there. */
async function onHack() {
  const row = current;
  if (!row) return;
  const button = $('#btn-c64-hack');
  button.disabled = true;
  try {
    row.bytes ??= await sid(row.tune.hvsc);
    const [{ projectFor }, { openInHack }] = await Promise.all([import('./c64demo/index.js'), import('./hack.js')]);
    const header = sidHeader(row.bytes);
    const files = await projectFor(row.bytes, { song: row.song, title: row.tune.name, author: row.tune.composer || header.author, text: demoText(row.tune, header.author) });
    player.setPaused(true);
    await openInHack(files, `${row.tune.name} · C64 demo`);
  } catch (e) {
    toast(`${row.tune.name} in the Hack tab: ${e.message}`);
  } finally {
    updateButtons();
  }
}

function nextRow() {
  const live = rows.filter((r) => !r.hidden);
  if (!live.length) return null;
  if (radio) return live[Math.floor(Math.random() * live.length)];
  return live[(live.indexOf(current) + 1) % live.length];
}

/** Radio's time is up: the tune fades out, then the next starts (at full volume, playRow). */
function fadeToNext() {
  const from = settings.volume;
  const start = performance.now();
  const step = () => {
    const k = (performance.now() - start) / FADE_MS;
    if (k >= 1) return next();
    player.setVolume(from * (1 - k));
    radioTimer = setTimeout(step, 50);
  };
  step();
}

function next() {
  const row = nextRow();
  if (row) playRow(row);
}

function stop() {
  player.stop();
  clearTimeout(radioTimer);
  current?.classList.remove('current');
  current = null;
  updateButtons();
  renderNowPlaying(null);
}

function updateButtons() {
  $('#btn-pause').textContent = player.paused ? 'Resume' : 'Pause';
  $('#btn-pause').disabled = !player.playing;
  $('#btn-stop').disabled = !player.playing;
  $('#btn-share').disabled = !current;
  // a tune that runs its own interrupts (an RSID, or a PSID without a play routine) can't share the C64 with a demo
  const own = current?.bytes && (sidHeader(current.bytes).magic === 'RSID' || !((current.bytes[0x0c] << 8) | current.bytes[0x0d]));
  $('#btn-c64').disabled = $('#btn-c64-hack').disabled = !current || own;
  $('#btn-c64').title = own ? 'This tune runs its own interrupts, so it has the C64 to itself: no demo for it' : 'This tune\'s own demo, built for and run on the C64 (the music on its SID)';
}

/** The card above the visualiser: CSDb details when known, else the SID header. */
function renderNowPlaying(row, info, header) {
  const np = $('#now-playing');
  const sub = $('#subtune');
  if (!row) {
    np.replaceChildren(h('p.np-idle', {}, h('b', {}, 'Pick a tune'), ' to start the SID chip, or press ', h('b', {}, 'Radio'), ' and let it play.'));
    sub.hidden = true;
    return;
  }
  const t = row.tune;
  const m = info?.musicians?.[0];
  const artist = m
    ? `${info.musicians.map((x) => x.handle).join(' & ')}${m.realName ? ` (${m.realName})` : ''}${m.country ? ` · ${m.country}` : ''}`
    : t.composer || header.author;
  const where = info ? [info.event, info.eventPlace].filter(Boolean).join(' · ') + (info.compo?.place ? ` · #${info.compo.place} in the ${info.compo.name} compo` : '') : t.party;
  const stats = [
    (info?.rating || t.rating) ? `★ ${(info?.rating || t.rating).toFixed(2)}` : '',
    [info?.sidModel || header.model, info?.clock || header.clock].filter(Boolean).join(' '),
    info?.downloads ? `${fmt.format(info.downloads)} downloads` : header.songs > 1 ? `${header.songs} songs` : '',
  ];
  const g = info?.group;
  np.replaceChildren(
    h('div.np-shot', {}, info?.screenshot ? h('img', { src: info.screenshot, alt: '', referrerPolicy: 'no-referrer' }) : sidArt(header)),
    h('div', {},
      h('h2.np-title', {}, pixel(t.name)),
      h('p.np-artist', {}, artist),
      where && h('p.np-meta', {}, where),
      h('p.np-stats', {}, stats.filter(Boolean).join(' · ')),
      g && h('p.np-group', {}, `${g.name}${g.short ? ` (${g.short})` : ''}${g.founded ? ` · since ${g.founded}` : ''}`, g.slogan && h('br'), g.slogan && `“${g.slogan}”`)));

  sub.hidden = header.songs <= 1;
  if (header.songs > 1) {
    $('#sub-label').textContent = `Song ${row.song} of ${header.songs}`;
    $('#sub-prev').onclick = () => playRow(row, row.song > 1 ? row.song - 1 : header.songs);
    $('#sub-next').onclick = () => playRow(row, row.song < header.songs ? row.song + 1 : 1);
  }
}

/** Stand-in "screenshot": the SID header as a card in breadbin's colours. */
function sidArt(header) {
  const c = h('canvas', { width: 320, height: 200, style: { width: '100%', height: '100%', imageRendering: 'pixelated' } });
  const x = c.getContext('2d');
  x.fillStyle = '#1b1729';
  x.fillRect(0, 0, 320, 200);
  x.fillStyle = '#c4622d';
  x.fillRect(0, 186, 320, 14);
  x.font = '8px "PXL 64"';
  const lines = [['#ffd36b', header.name], ['#f4ead8', header.author], ['#b2a8c6', header.released], ['', ''], ['#f2a23c', `${header.model || 'SID'} ${header.clock}`.trim()]];
  lines.forEach(([c, l], i) => ((x.fillStyle = c || '#000'), x.fillText(l.slice(0, 38), 12, 40 + i * 18)));
  return c;
}

/** Demo mode: the visualiser full screen, a demo directed by the music, Radio on. */
function setDemo(on) {
  demo = on;
  const stage = $('#viz-stage');
  stage.classList.toggle('demo', on);
  $('#btn-demo').setAttribute('aria-pressed', String(on));
  viz.kind = on ? DEMO : settings.viz;
  // no flashing for those who ask their system for less motion
  viz.engine.calm(matchMedia('(prefers-reduced-motion: reduce)').matches);
  if (on) {
    stage.requestFullscreen?.().catch(() => {}); // (the stage fills the window anyway)
    if (!radio) $('#btn-radio').click();
    else if (!player.playing) next();
    showHud();
  } else if (document.fullscreenElement) document.exitFullscreen();
}

function demoKeys(e) {
  if (!demo || e.ctrlKey || e.metaKey || e.altKey) return;
  const act = {
    // (in full screen the browser takes the first Esc for itself: the demo goes on in the window)
    Escape: () => setDemo(false),
    f: () => (document.fullscreenElement ? document.exitFullscreen() : $('#viz-stage').requestFullscreen?.().catch(() => {})),
    n: next,
    s: () => viz.engine.skip(),
    ' ': () => player.setPaused(!player.paused),
  }[e.key.length === 1 ? e.key.toLowerCase() : e.key];
  if (!act) return;
  e.preventDefault();
  act();
  showHud();
}

/** The demo's caption: the tune and the scene, shown for a while after each change. */
function showHud() {
  if (!demo) return;
  const t = current?.tune;
  $('#demo-hud .demo-now').textContent = t ? [t.name, t.composer, t.year].filter(Boolean).join(' · ') : 'Tuning in…';
  const bpm = viz.engine.bpm();
  $('#demo-hud .demo-scene').textContent = [SCENES[viz.engine.scene()], bpm && `♩ ${bpm} bpm`].filter(Boolean).join(' · ');
  $('#demo-hud').classList.add('shown');
  clearTimeout(hudTimer);
  hudTimer = setTimeout(() => $('#demo-hud').classList.remove('shown'), 4000);
}

function animate() {
  let scene = -1;
  const tick = (ms) => {
    if (!$('#tunes').hidden && !document.hidden) {
      viz.update(player.playing && !player.paused ? player.analyser : null, player.regs);
      viz.elapsed = player.playing ? player.elapsed : -1;
      viz.draw(ms / 1000);
      if (demo && viz.engine.scene() !== scene) {
        scene = viz.engine.scene();
        showHud();
      }
    }
    requestAnimationFrame(tick);
  };
  requestAnimationFrame(tick);
}
