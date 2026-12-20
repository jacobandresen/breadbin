// examples - the projects the Studio starts from. The C ones live next to
// the Studio (examples/<id>/, listed in its files.json); the assembly ones
// are classic intros fetched from their authors' GitHub repositories, as the
// Hack tab has always had them.

import { resource } from './resource.js';
import * as store from '../store.js';
import { pretty } from './project.js';

const raw = (repo, sha, dir = '') => `https://raw.githubusercontent.com/${repo}/${sha}/${dir}`;

export const EXAMPLES = [
  {
    id: 'bubbler', title: 'Bubbler', group: 'blip', lang: 'c', icon: '◍', color: 'linear-gradient(135deg, #5fd3a6, #2a7f62)', template: true,
    about: 'Platformer: trap monsters in bubbles and pop them.',
  },
  {
    id: 'bouncer', title: 'Bouncer', group: 'blip', lang: 'c', icon: '▬', color: 'linear-gradient(135deg, #ff8a5c, #c4622d)', template: true,
    about: 'Brick breaker with bat, ball and falling pickups.',
  },
  {
    id: 'rally', title: 'Rally', group: 'blip', lang: 'c', icon: '║', color: 'linear-gradient(135deg, #4cc9f0, #2b59c3)', template: true,
    about: 'Table tennis, 1P vs CPU or 2P local. First to 7.',
  },
  {
    id: 'serpent', title: 'Serpent', group: 'blip', lang: 'c', icon: '∿', color: 'linear-gradient(135deg, #80ed99, #2d8a4e)', template: true,
    about: 'Meadow snake: grow, dodge rocks, catch golden mice.',
  },
  {
    id: 'adder', title: 'Adder', group: 'blip', lang: 'c', icon: '⟿', color: 'linear-gradient(135deg, #38b6ff, #1d3557)', template: true,
    about: 'Six vipers in a bitmap pit, 1P or 2P local.',
  },
  {
    id: 'defender', title: 'Defender', group: 'blip', lang: 'c', icon: '⍾', color: 'linear-gradient(135deg, #a3e635, #3f6212)', template: true,
    about: 'Alien waves, crumbling shields, saucers and bosses.',
  },
  {
    id: 'meteors', title: 'Meteors', group: 'blip', lang: 'c', icon: '☄', color: 'linear-gradient(135deg, #cbd5e1, #334155)', template: true,
    about: 'Split asteroids in bitmap mode with hyperspace.',
  },
  {
    id: 'kubo', title: 'Kubo', group: 'blip', lang: 'c', icon: '◆', color: 'linear-gradient(135deg, #fbbf24, #b45309)', template: true,
    about: 'Hop cubes to light them gold, 1P or 2P co-op.',
  },
  {
    id: 'warlock', title: 'Warlock', group: 'blip', lang: 'c', icon: '✦', color: 'linear-gradient(135deg, #c084fc, #581c87)', template: true,
    about: 'Cellar maze shooter with invisible wraiths, 1P/2P.',
  },
  {
    id: 'raider', title: 'Raider', group: 'blip', lang: 'c', icon: '✈', color: 'linear-gradient(135deg, #38bdf8, #0369a1)', template: true,
    about: 'Carrier fighter sweep with bosses and wingman.',
  },
  {
    id: 'rounds', title: 'Rounds', group: 'blip', lang: 'c', icon: '🚲', color: 'linear-gradient(135deg, #f97316, #9a3412)', template: true,
    about: 'Dawn paper round on a cargo bike, 1P or 2P.',
  },
  {
    id: 'orbit', title: 'Orbit', group: 'blip', lang: 'c', icon: '◎', color: 'linear-gradient(135deg, #22d3ee, #312e81)', template: true,
    about: 'Fly the rim of a star tunnel home, 1P or 2P.',
  },
  {
    id: 'brawler', title: 'Brawler', group: 'blip', lang: 'c', icon: '⚡', color: 'linear-gradient(135deg, #f43f5e, #881337)', template: true,
    about: '6-fighter martial arts: ladder, training & 2P VS.',
  },
  {
    id: 'coast', title: 'Coast', group: 'blip', lang: 'c', icon: '🌴', color: 'linear-gradient(135deg, #fb923c, #0284c7)', template: true,
    about: 'Summer road race with forks, nitrous & 3 stations.',
  },
  {
    id: 'pixels', title: 'Pixels', group: 'starter', lang: 'c', icon: '◐', color: 'linear-gradient(135deg, #d3869b, #6f3d86)', template: true,
    about: 'Bitmap mode demo: lines, circles, blits and peek/poke.',
  },
  {
    id: 'blank', title: 'Empty game', group: 'starter', lang: 'c', icon: '✦', color: 'linear-gradient(135deg, #7ab8ff, #4a4fb0)', template: true,
    about: 'One sprite and one room: the smallest starter.',
  },
  {
    id: 'fairlight', title: 'Fairlight intro', group: 'intro', lang: 'acme', icon: '❖', color: 'linear-gradient(135deg, #b8acff, #5b4b9a)',
    about: 'Fairlight\'s classic intro, disassembled and cleaned up by awsm.',
    root: raw('esshahn/c64-fairlight', '5531171c707803bb68a97389521910442f52241f'), entry: 'code/main.asm', url: 'https://github.com/esshahn/c64-fairlight',
  },
  {
    id: 'eaglesoft', title: 'Eaglesoft intro', group: 'intro', lang: 'acme', icon: '❖', color: 'linear-gradient(135deg, #ffd36b, #b8862d)',
    about: 'The Eaglesoft Incorporated intro, disassembled by awsm.',
    root: raw('esshahn/c64-eaglesoft', '6b5dedb05db899831d768b373702e06f94cecde1'), entry: 'code/main.asm', url: 'https://github.com/esshahn/c64-eaglesoft',
  },
  {
    id: 'haz', title: 'Can I Haz Member', group: 'intro', lang: 'acme', icon: '❖', color: 'linear-gradient(135deg, #ff5d73, #8a2a4a)',
    about: 'A colour-wash intro by awsm of Mayday!, music by Laxity.',
    root: raw('esshahn/c64-prods-by-awsm', 'aa95e1e9b4145839445cf39aa74259e1a7d0f1dd', 'can-i-haz-member/'), entry: 'index.asm', url: 'https://github.com/esshahn/c64-prods-by-awsm',
  },
];

const INCLUDE = /^[ \t]*!(source|src|bin|binary)[ \t]+"([^"]+)"/gim;
const isAsmText = (path) => /\.(asm|a|s|inc|txt)$/i.test(path);

/** The files of example `ex`: path -> text (or bytes, for an intro's graphics and music). */
export async function exampleFiles(ex) {
  if (ex.root) return fetchIntro(ex);
  const list = JSON.parse(new TextDecoder().decode(await resource(`examples/${ex.id}/files.json`)));
  const files = {};
  await Promise.all(list.map(async (p) => (files[p] = new TextDecoder().decode(await resource(`examples/${ex.id}/${p}`)))));
  return files;
}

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
