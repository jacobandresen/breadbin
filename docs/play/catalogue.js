// catalogue - what the Demos and Tunes shelves offer: verified.json, the demos and
// tunes the playtests (tools/playtest) showed working, best rated first.

import * as store from './store.js';

let list = null;

export function verified() {
  list ??= fetch(new URL('./verified.json', import.meta.url), { cache: 'no-cache' })
    .then((r) => (r.ok ? r.json() : {}))
    .catch(() => ({}))
    .then(({ demos = [], tunes = [] }) => ({ demos, tunes }));
  return list;
}

/** Recently played demos still on the list. */
export async function recentDemos() {
  const ok = new Set((await verified()).demos.map((x) => x.id));
  return store.recentPlays('demo').filter((p) => ok.has(p.item.id)).map((p) => p.item);
}

/** Items whose text contains every word of `term`. */
export function search(items, term) {
  const words = term.toLowerCase().split(/\s+/).filter(Boolean);
  return items.filter((x) => {
    const hay = `${x.title} ${x.publisher || ''} ${x.group || ''} ${x.about || ''} ${x.party || ''}`.toLowerCase();
    return words.every((w) => hay.includes(w));
  });
}
