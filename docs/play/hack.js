// hack - the Hack tab: the Studio (studio/studio.js), a small game studio
// for the C64: C (cc65) or assembly (ACME), sprites, tiles,
// rooms and SID music, saved in the browser or to a folder on your disk,
// running on the C64 beside the code.
//
// The Studio (with the code editor, half a megabyte) is fetched the first
// time the tab opens, not with the rest of the page.

import { $, h } from './ui.js';

let opened;
/** The Studio, once the tab has opened it. */
const studio = new Promise((resolve) => (opened = resolve));

export async function initHack() {
  const root = $('#hack');
  root.replaceChildren(h('p.studio-loading', {}, 'Opening the Studio…'));
  try {
    const { initStudio } = await import('./studio/studio.js');
    const s = await initStudio(root);
    opened(s);
    return s;
  } catch (e) {
    root.replaceChildren(h('p.studio-loading', {}, `The Studio didn't open: ${e.message}`));
    throw e;
  }
}

/** `files` as a new project in the Hack tab (named `name`), opened and run: Tunes' "Hack". */
export async function openInHack(files, name) {
  location.hash = '#hack';
  const s = await studio;
  await s.openNew(files, name);
  await s.run();
}
