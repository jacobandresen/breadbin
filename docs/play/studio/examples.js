// examples - the projects the Studio starts from. The C ones live next to
// the Studio (examples/<id>/, listed in examples/files.json); the assembly ones
// are classic intros fetched from their authors' GitHub repositories, as the
// Studio tab has always had them.

import { resource, resourceText } from './resource.js';
import * as store from '../store.js';
import { normalise, pretty } from './project.js';
import { CARD_PATH } from './assets/card.js';

const raw = (repo, sha, dir = '') => `https://raw.githubusercontent.com/${repo}/${sha}/${dir}`;

export const EXAMPLES = [
  {
    id: 'bubbler', title: 'Bubbler', group: 'blip', lang: 'c', template: true,
    about: 'Platformer: trap monsters in bubbles and pop them.',
  },
  {
    id: 'bouncer', title: 'Bouncer', group: 'blip', lang: 'c', template: true,
    about: 'Brick breaker with bat, ball and falling pickups.',
  },
  {
    id: 'rally', title: 'Rally', group: 'blip', lang: 'c', template: true,
    about: 'Table tennis, 1P vs CPU or 2P local. First to 7.',
  },
  {
    id: 'serpent', title: 'Serpent', group: 'blip', lang: 'c', template: true,
    about: 'Meadow snake: grow, dodge rocks, catch golden mice.',
  },
  {
    id: 'adder', title: 'Adder', group: 'blip', lang: 'c', template: true,
    about: 'Six vipers in a bitmap pit, 1P or 2P local.',
  },
  {
    id: 'defender', title: 'Defender', group: 'blip', lang: 'c', template: true,
    about: 'Alien waves, crumbling shields, saucers and bosses.',
  },
  {
    id: 'meteors', title: 'Meteors', group: 'blip', lang: 'c', template: true,
    about: 'Split asteroids in bitmap mode with hyperspace.',
  },
  {
    id: 'kubo', title: 'Kubo', group: 'blip', lang: 'c', template: true,
    about: 'Hop cubes to light them gold, 1P or 2P co-op.',
  },
  {
    id: 'warlock', title: 'Warlock', group: 'blip', lang: 'c', template: true,
    about: 'Cellar maze shooter with invisible wraiths, 1P/2P.',
  },
  {
    id: 'raider', title: 'Raider', group: 'blip', lang: 'c', template: true,
    about: 'Carrier fighter sweep with bosses and wingman.',
  },
  {
    id: 'rounds', title: 'Rounds', group: 'blip', lang: 'c', template: true,
    about: 'Dawn paper round on a cargo bike, 1P or 2P.',
  },
  {
    id: 'orbit', title: 'Orbit', group: 'blip', lang: 'c', template: true,
    about: 'Fly the rim of a star tunnel home, 1P or 2P.',
  },
  {
    id: 'brawler', title: 'Brawler', group: 'blip', lang: 'c', template: true,
    about: '6-fighter martial arts: ladder, training & 2P VS.',
  },
  {
    id: 'coast', title: 'Coast', group: 'blip', lang: 'c', template: true,
    about: 'Summer road race with forks, nitrous & 3 stations.',
  },
  {
    id: 'pixels', title: 'Pixels', group: 'starter', lang: 'c', template: true,
    about: 'Bitmap mode demo: lines, circles, blits and peek/poke.',
  },
  {
    id: 'blank', title: 'Empty game', group: 'starter', lang: 'c', template: true,
    about: 'One sprite and one room: the smallest starter.',
  },
  {
    id: 'fairlight', title: 'Fairlight intro', group: 'intro', lang: 'acme',
    about: 'Fairlight\'s classic intro, disassembled and cleaned up by awsm.',
    root: raw('esshahn/c64-fairlight', '5531171c707803bb68a97389521910442f52241f'), entry: 'code/main.asm', url: 'https://github.com/esshahn/c64-fairlight',
  },
  {
    id: 'eaglesoft', title: 'Eaglesoft intro', group: 'intro', lang: 'acme',
    about: 'The Eaglesoft Incorporated intro, disassembled by awsm.',
    root: raw('esshahn/c64-eaglesoft', '6b5dedb05db899831d768b373702e06f94cecde1'), entry: 'code/main.asm', url: 'https://github.com/esshahn/c64-eaglesoft',
  },
  {
    id: 'haz', title: 'Can I Haz Member', group: 'intro', lang: 'acme',
    about: 'A colour-wash intro by awsm of Mayday!, music by Laxity.',
    root: raw('esshahn/c64-prods-by-awsm', 'aa95e1e9b4145839445cf39aa74259e1a7d0f1dd', 'can-i-haz-member/'), entry: 'index.asm', url: 'https://github.com/esshahn/c64-prods-by-awsm',
  },
];

const INCLUDE = /^[ \t]*!(source|src|bin|binary)[ \t]+"([^"]+)"/gim;
const isAsmText = (path) => /\.(asm|a|s|inc|txt)$/i.test(path);

let lists = null; // examples/files.json: each example's files

/** The files of example `ex`: path -> text (or bytes, for an intro's graphics and music). */
export async function exampleFiles(ex) {
  if (ex.root) return fetchIntro(ex);
  lists ??= resourceText('examples/files.json').then(JSON.parse);
  // (one .gitignore does for all the examples here; a project of your own takes it along)
  const files = { '.gitignore': await resource('examples/.gitignore') };
  await Promise.all((await lists)[ex.id].map(async (p) => (files[p] = await resource(`examples/${ex.id}/${p}`))));
  return normalise(files);
}

/** Example `ex`'s card as it comes (a PNG's bytes), or null: an intro has none. */
export const exampleCard = (ex) => (ex.root ? null : resource(`examples/${ex.id}/${CARD_PATH}`).catch(() => null));

/** An ACME intro: its entry file and everything it includes, from GitHub. */
async function fetchIntro(ex) {
  const files = {};
  const todo = [ex.entry];
  while (todo.length) {
    const path = todo.shift();
    if (path in files) continue;
    const bytes = await store.cachedBytes(ex.root + path);
    files[path] = isAsmText(path) ? new TextDecoder('latin1').decode(bytes) : bytes;
    if (isAsmText(path)) for (const [, , inc] of files[path].matchAll(INCLUDE)) todo.push(inc);
  }
  files['project.json'] = `${pretty({ name: ex.title, lang: 'acme', entry: ex.entry, about: ex.about, source: ex.url })}\n`;
  files['README.md'] = `# ${ex.title}\n\n${ex.about}\n\nSource: ${ex.url}\n\nAssembled with ACME (\`acme -f cbm -o intro.prg ${ex.entry}\`).\n`;
  return files;
}
