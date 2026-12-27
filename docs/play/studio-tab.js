// studio-tab - the Studio tab: Breadbin Studio (studio/studio.js), a small game studio
// for the C64: C (cc65) or assembly (ACME), sprites, tiles,
// rooms and SID music, saved in the browser or to a folder on your disk,
// running on the C64 beside the code.
//
// The Studio (with the code editor, half a megabyte) is fetched the first
// time the tab opens, not with the rest of the page.

import { $, h, toast } from './ui.js';

let studio = null;

/** Open game `id` in the Studio (its Hack button, #studio/<id>): your copy of it, if you have changed it before. It
 *  starts beside its code; on a phone, where the two take turns, the code comes first and F7 plays it. */
export async function hack(id) {
  if (!studio) return;
  try {
    await studio.openExample(id, { quiet: true });
  } catch (e) {
    toast(`Couldn't open ${id} in the Studio: ${e.message}`);
    return;
  }
  if (studio.root.hasAttribute('data-phone')) {
    studio.stop(); // (the last project's game)
    return studio.setView('work');
  }
  studio.run().catch((e) => toast(`Couldn't start ${id}: ${e.message}`));
}

export async function initStudioTab() {
  const root = $('#studio');
  root.replaceChildren(h('p.studio-loading', {}, 'Opening Breadbin Studio…'));
  try {
    const { initStudio } = await import('./studio/studio.js');
    return (studio = await initStudio(root));
  } catch (e) {
    root.replaceChildren(h('p.studio-loading', {}, `Breadbin Studio didn't open: ${e.message}`));
    throw e;
  }
}
