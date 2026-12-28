// demos - the Demos tab: playtested CSDb favourites from the Internet Archive,
// grouped by rating, decade, format, demoparty and scene group.

import * as ia from './ia.js';
import { verified, recentDemos } from './catalogue.js';
import { launch } from './emulator.js';
import { $, h, art, shelf, footer } from './ui.js';

// its most telling capture (tools/playtest picks the biggest), else the sixth: the first are the loading
const cover = (d) => [ia.fileUrl(d.id, `${d.shot || 'screenshot_06'}_thumb.jpg`), ia.thumb(d.id)];
const groupsOf = (d) => (d.group || '').split(/,\s*/).filter(Boolean);
const byRating = (a, b) => (b.rating || 0) - (a.rating || 0) || (b.year || 0) - (a.year || 0);

const RATING_TIERS = [
  ['9.5★+ All-Time Legends', (d) => d.rating >= 9.5],
  ['9.2★ – 9.49★ Masterpieces', (d) => d.rating >= 9.2 && d.rating < 9.5],
  ['9.0★ – 9.19★ Scene Classics', (d) => d.rating >= 9.0 && d.rating < 9.2],
  ['8.5★ – 8.99★ Fan Favourites', (d) => d.rating >= 8.5 && d.rating < 9.0],
  ['More verified demos', (d) => !d.rating || d.rating < 8.5],
];

const DECADES = [2020, 2010, 2000, 1990, 1980];

/** Normalise a party name into its recurring series ("X'2016" -> "X Party"). */
function partySeries(party) {
  if (!party) return '';
  if (/^X['’\s]?\d{2,4}\b/i.test(party)) return 'X Party';
  if (/^The Party\b/i.test(party)) return 'The Party';
  if (/^Breakpoint\b/i.test(party)) return 'Breakpoint';
  if (/^Revision\b/i.test(party)) return 'Revision';
  if (/^Forever\b/i.test(party)) return 'Forever';
  if (/^Venlo\b/i.test(party)) return 'Venlo Meeting';
  if (/^Gubbdata\b/i.test(party)) return 'Gubbdata';
  if (/^Zoo\b/i.test(party)) return 'Zoo';
  if (/^LCP\b/i.test(party)) return 'LCP';
  if (/^Transmission64\b/i.test(party)) return 'Transmission64';
  if (/^Datastorm\b/i.test(party)) return 'Datastorm';
  if (/^Nordlicht\b/i.test(party)) return 'Nordlicht';
  return party.replace(/\s+\d{4}$/, '');
}

export function demoCard(d) {
  const tip = [d.title, d.party].filter(Boolean).join(' · ');
  const badge = d.rating ? `${d.rating.toFixed(2)}★` : null;
  const tag = d.rom1541 ? '💾 trackmo' : d.onefile ? '⚡ 1-file' : null;
  return h('button.card', { onclick: () => launch('demo', d), title: tip },
    art(cover(d), d.title, { badge, wip: d.wip, tag }),
    h('div.card-title', {}, d.title),
    h('div.card-sub', {}, [d.group, d.year || ''].filter(Boolean).join(' · ')));
}

function addDecades(parent, demos, opts) {
  for (const decade of DECADES) {
    shelf(parent, `The ${decade}s`, demos.filter((d) => d.year >= decade && d.year < decade + 10), demoCard, opts);
  }
}

function addGroups(parent, demos, minCount, opts) {
  const ranked = [...new Set(demos.flatMap(groupsOf))]
    .map((g) => [g, demos.filter((d) => groupsOf(d).includes(g))])
    .filter(([, list]) => list.length >= minCount)
    .sort((a, b) => b[1].length - a[1].length || (b[1][0]?.rating || 0) - (a[1][0]?.rating || 0));
  for (const [g, theirs] of ranked) shelf(parent, g, theirs, demoCard, opts);
}

function addParties(parent, demos, minCount, opts) {
  const map = new Map();
  for (const d of demos) {
    const p = partySeries(d.party);
    if (!p) continue;
    (map.get(p) ?? map.set(p, []).get(p)).push(d);
  }
  const ranked = [...map.entries()]
    .filter(([, list]) => list.length >= minCount)
    .sort((a, b) => b[1].length - a[1].length || (b[1][0]?.rating || 0) - (a[1][0]?.rating || 0));
  for (const [p, list] of ranked) shelf(parent, p, list, demoCard, opts);
}

function renderGroup(mode, list, { demos, all, recent, opts }) {
  list.replaceChildren();
  if (mode === 'curated') {
    shelf(list, 'Latest watched', recent, demoCard, opts);
    shelf(list, 'Hall of Fame · 9.4★+', demos.filter((d) => d.rating >= 9.4), demoCard, opts);
    shelf(list, '9.0★+ Scene Classics', demos.filter((d) => d.rating >= 9.0 && d.rating < 9.4), demoCard, opts);
    addDecades(list, demos, opts);
    shelf(list, 'Trackmos on the free 1541', demos.filter((d) => d.rom1541), demoCard, opts);
    shelf(list, 'One-file wonders', demos.filter((d) => d.onefile), demoCard, opts);
    addParties(list, demos, 3, opts);
    addGroups(list, demos, 3, opts);
  } else if (mode === 'rating') {
    for (const [label, test] of RATING_TIERS) shelf(list, label, demos.filter(test), demoCard, opts);
  } else if (mode === 'decade') {
    addDecades(list, demos, opts);
  } else if (mode === 'format') {
    shelf(list, 'Trackmos on the free 1541', demos.filter((d) => d.rom1541), demoCard, opts);
    shelf(list, 'One-file wonders', demos.filter((d) => d.onefile), demoCard, opts);
    shelf(list, 'Multi-part & classic disks', demos.filter((d) => !d.rom1541 && !d.onefile), demoCard, opts);
  } else if (mode === 'party') {
    addParties(list, demos, 2, opts);
    shelf(list, 'Standalone & other releases', demos.filter((d) => !d.party), demoCard, opts);
  } else if (mode === 'group') {
    addGroups(list, demos, 2, opts);
  }
  shelf(list, 'Work in progress', all.filter((d) => d.wip), demoCard, opts);
}

const VIEWS = [
  ['curated', 'Featured'],
  ['rating', 'By rating'],
  ['decade', 'By decade'],
  ['format', 'By format'],
  ['party', 'By party'],
  ['group', 'By group'],
];

export async function initDemos() {
  const shelves = h('div.shelves.wide');
  $('#demos').append(shelves);
  const { demos: all } = await verified();
  const demos = all.filter((d) => !d.wip).toSorted(byRating);
  if (!demos.length) return shelves.append(h('p.banner', {}, 'No playtested demos yet: run tools/playtest to build verified.json.'));
  const recent = await recentDemos();
  const years = demos.map((d) => d.year).filter(Boolean);
  const span = years.length ? ` · ${Math.min(...years)}–${Math.max(...years)}` : '';
  const list = h('div.demo-shelves');
  const opts = { wide: true };

  let current = 'curated';
  const buttons = VIEWS.map(([id, label]) => h('button.key.pill.demo-chip', {
    type: 'button',
    'aria-pressed': String(id === current),
    onclick: () => {
      if (current === id) return;
      current = id;
      buttons.forEach((b, i) => b.setAttribute('aria-pressed', String(VIEWS[i][0] === id)));
      renderGroup(id, list, { demos, all, recent, opts });
    },
  }, label));

  const topPool = demos.filter((d) => d.rating >= 9.0);
  const surprise = h('button.key.pill.primary.demo-chip', {
    type: 'button',
    title: 'Launch a random 9.0★+ demo',
    onclick: () => {
      const pool = topPool.length ? topPool : demos;
      launch('demo', pool[Math.floor(Math.random() * pool.length)]);
    },
  }, '🎲 Surprise me');

  const bar = h('div.demo-bar', {},
    h('div.demo-chips', { role: 'group', 'aria-label': 'Group demos' }, ...buttons, surprise),
    h('output.demo-count', {}, `${demos.length} playtested demos${span}`));

  shelves.append(bar, list);
  renderGroup(current, list, { demos, all, recent, opts });
  shelves.after(footer());
}
