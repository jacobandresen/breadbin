// games - the Games tab: breadbin's own games, each with its card. A click on
// the card plays the game as it was released (its game.prg, built from
// its source at every deploy: tools/studio/make-games.mjs); Hack opens its source
// in the Studio, where changes are kept in this browser and never touch it.

import { EXAMPLES } from './studio/examples.js';
import { CARD_PATH } from './studio/assets/card.js';
import { launch } from './emulator.js';
import { $, h, art, shelf, footer } from './ui.js';

/** The games on the shelf, in the Studio's order. */
export const GAMES = EXAMPLES.filter((e) => e.group === 'blip').map(({ id, title, about }) => ({
  id, title, about, year: 2026, publisher: 'Blip', prg: `studio/examples/${id}/game.prg`,
}));

export function gameCard(g) {
  return h('div.game', {},
    h('button.card', { onclick: () => launch('game', g), title: g.title },
      art([`studio/examples/${g.id}/${CARD_PATH}`], g.title),
      h('div.card-title', {}, g.title),
      h('div.card-sub', {}, `${g.year} · ${g.publisher}`)),
    h('a.key.pill.game-hack', { href: `#studio/${g.id}`, title: `Open ${g.title} in the Studio`, 'aria-label': `Hack ${g.title}` }, 'Hack'));
}

/** Build the shelf; resolves once it is on screen. */
export async function initGames() {
  const shelves = h('div.shelves');
  $('#games').append(shelves);
  const { ready } = shelf(shelves, 'Games', GAMES, gameCard, { grid: true });
  shelves.after(h('p.blip-link', {}, 'These are C64 versions of the ',
    h('a', { href: 'https://jacobandresen.github.io/blip/', target: '_blank', rel: 'noopener' }, 'Blip games'), ', tributes to the arcade and home computer classics.'), footer());
  return ready;
}
