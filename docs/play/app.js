// app - breadbin in the browser: the boot screen, tabs, deep links and search.
// The Games tab has breadbin's own games (games.js); the Demos and Tunes tabs
// (demos.js, tunes.js) offer only what the playtests showed working
// (catalogue.js), fetched on demand and cached by the browser (store.js).

import * as ia from './ia.js';
import { verified, search } from './catalogue.js';
import { initGames, gameCard, GAMES } from './games.js';
import { initDemos, demoCard } from './demos.js';
import { initTunes, filterTunes, playTune } from './tunes.js';
import { launch } from './emulator.js';
import { initStudioTab, hack } from './studio-tab.js';
import { openSettings } from './settings.js';
import { isCart, unpackCart } from './cart.js';
import { $, h, toast, shelf } from './ui.js';

const views = { games: initGames, demos: initDemos, tunes: initTunes, studio: initStudioTab };
const started = new Map();
const terms = {};
let current = '';

// the tape-loader boot screen stays until the first shelf is up
const boot = () => $('#boot').classList.add('done');
setTimeout(boot, 3500);

function selectView(tab) {
  current = tab in views ? tab : 'games';
  // the Studio goes by its own name
  const name = current === 'studio' ? 'Breadbin Studio' : 'Breadbin';
  document.title = name;
  $('.brand-label').textContent = name.toLowerCase();
  for (const v of Object.keys(views)) $(`#${v}`).hidden = v !== current;
  for (const a of document.querySelectorAll('.tab')) a.setAttribute('aria-selected', String(a.dataset.tab === current));
  $('#search').placeholder = { games: 'Search games…', demos: 'Search demos…', tunes: 'Filter tunes…' }[current] || '';
  $('#search').value = terms[current] || '';
  if (!started.has(current)) started.set(current, Promise.resolve(views[current]()).then(boot, boot));
}

function openRouteItem(tab, raw) {
  const id = decodeURIComponent(raw);
  if (tab === 'games' || tab === 'demos') openItem(tab, id);
  else if (tab === 'studio') openInStudio(id);
  else if (tab === 'tunes') started.get('tunes').then(() => playTune(id));
}

function route() {
  // everything after the tab is the id, which may hold a "/" of its own; a
  // trailing "/play" (a shared link, see ui.js share) starts it as well
  const [tab, ...rest] = (location.hash.slice(1) || 'games').split('/');
  // a game made in the Studio, inside the link: #play/<Title>/<data> (cart.js)
  if (tab === 'play') return openCart(rest.join('/'));
  if (rest.length > 1 && rest.at(-1) === 'play') rest.pop(); // (the old form of a link: an item's link starts it anyway)
  const item = rest.join('/');
  if (tab === 'games' && isCart(decodeURIComponent(item))) return openCart(decodeURIComponent(item)); // the old form, #games/prg:<data>/play
  if (tab === 'hack') return location.replace(`#${['studio', ...rest].join('/')}`); // (the Studio tab's name until 2026-12)
  selectView(tab);
  if (item) openRouteItem(current, item);
}

/** #studio/<id>, a game's Hack button: the game in the Studio. */
async function openInStudio(id) {
  // the Studio's own address, so opening it again later leaves the project you were in
  history.replaceState(null, '', '#studio');
  if (!GAMES.some((g) => g.id === id)) return toast(`There is no game called ${id}`);
  await started.get('studio');
  return hack(id);
}

/** Deep link (#games/<id>, #demos/<id>, with or without the old /play): the game
 *  or demo starts. A demo not on the verified list opens too, which is how the
 *  playtests reach new ones. */
async function openItem(tab, id) {
  const item = await findItem(tab, id);
  if (!item) return;
  // the shelf's address, so closing the player leaves the shelf, not a link that starts it again
  history.replaceState(null, '', `#${tab}`);
  launch(tab === 'games' ? 'game' : 'demo', item);
}

/** A Studio game from its link (#play/<Title>/<data>): it starts, over the games shelf. */
async function openCart(id) {
  history.replaceState(null, '', '#games');
  route();
  try {
    const { title, prg } = await unpackCart(id);
    launch('game', { id, title: title || 'A Studio game', bytes: prg, name: `${(title || 'game').toLowerCase().replace(/[^a-z0-9]+/g, '-')}.prg`, cart: true });
  } catch (e) {
    toast(`Couldn't open the game in this link: ${e.message}`);
  }
}

async function findItem(tab, id) {
  if (tab === 'games') return GAMES.find((g) => g.id === id) || toast(`${id} isn't on the Games shelf`);
  try {
    const v = await verified();
    const query = new URLSearchParams(location.search);
    const boot = query.get('boot') || '';
    // ?parts= lists the items of a demo split across several (see emulator.js),
    // ?rom1541=1 asks for a real drive: playtests of new titles
    const extras = { ...(query.get('parts') && { parts: query.get('parts').split(',') }), ...(query.get('rom1541') && { rom1541: 1 }) };
    const listed = v.demos.find((x) => x.id === id);
    // the query overrides a listed demo's file and parts, so playtests can try others
    if (listed) return { ...listed, ...(boot && { boot }), ...extras };
    const m = (await ia.metadata(id)).metadata;
    if (!m) throw new Error('no such item');
    const first = (x) => (Array.isArray(x) ? x[0] : x);
    const title = ia.displayTitle(String(first(m.title) || id));
    return { id, ia: id, boot, title, group: String(first(m.csdb_group) || '').replace(/,\s*$/, ''), publisher: String(first(m.creator) || ''), ...extras };
  } catch (e) {
    toast(`Couldn't open ${id}: ${e.message}`);
  }
}


// ── search ───────────────────────────────────────────────────────────────────

let searchTimer = 0;
// Enter puts the phone keyboard away; the results are already showing
$('#search').addEventListener('keydown', (e) => e.key === 'Enter' && e.target.blur());
// "/" goes to the search from anywhere it isn't a character (a field, the Studio, the player), as on most sites with one;
// in a look that says --type-to-search: 1 (Classic: a C64 puts what you type straight on the screen), any letter does
addEventListener('keydown', (e) => {
  if (e.ctrlKey || e.metaKey || e.altKey || current === 'studio' || $('#emu').checkVisibility()) return;
  if (e.target.closest?.('input, textarea, select, button, [contenteditable], dialog')) return;
  if (e.key === '/') {
    e.preventDefault();
    $('#search').focus();
  } else if (/^[\p{L}\p{N}]$/u.test(e.key) && getComputedStyle(document.documentElement).getPropertyValue('--type-to-search').trim() === '1') {
    $('#search').focus(); // (the key's character lands in it)
  }
});
$('#search').addEventListener('input', (e) => {
  clearTimeout(searchTimer);
  const term = (terms[current] = e.target.value.trim());
  searchTimer = setTimeout(() => runSearch(current, term), current === 'tunes' ? 100 : 250);
});

async function runSearch(tab, term) {
  if (tab === 'tunes') return filterTunes(term);
  const root = $(`#${tab}`);
  root.querySelector('.results')?.remove();
  root.querySelector('.shelves').hidden = !!term;
  if (!term) return;
  const hits = search(tab === 'games' ? GAMES : (await verified()).demos, term);
  const results = h(`div.results${tab === 'demos' ? '.wide' : ''}`);
  root.prepend(results);
  if (!hits.length) return results.append(h('p.banner', {}, `Nothing here matches “${term}”.`));
  shelf(results, `Results for “${term}”`, hits, tab === 'games' ? gameCard : demoCard, { wide: tab === 'demos' })?.expand();
}

// ── the rest of the page ─────────────────────────────────────────────────────

$('#open-settings').addEventListener('click', openSettings);
for (const dlg of document.querySelectorAll('dialog')) dlg.addEventListener('click', (e) => e.target === dlg && dlg.close());
addEventListener('hashchange', route);
route();
