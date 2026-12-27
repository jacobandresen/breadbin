// picker - Projects: the popup that shows every project as its game card
// (assets/card.js). At the top the one that is open and what can be done with
// it; under it yours, the games, the starters and the lessons: a click opens.

import { h, toast, showDialog, closeButton } from '../ui.js';
import { cardCanvas } from './card-editor.js';
import { CARD_PATH, cardOf } from './assets/card.js';
import { EXAMPLES, exampleCard } from './examples.js';
import { LESSONS } from './lessons.js';
import { meta } from './project.js';
import { BrowserStore, FolderStore, browserProjects, canUseFolders, rememberedFolders } from './storage.js';

/** A game card to click on: its picture (rows, or an element), its name. */
const gameCard = (art, name, title, onclick, open = false) => h('button.studio-game', { title, onclick, ...(open && { 'aria-current': 'true' }) }, Array.isArray(art) ? cardCanvas(art) : art, h('b', {}, name));

/** Example `ex`'s card, as you have changed it if you have. */
async function cardOfExample(ex) {
  const mine = await new BrowserStore(ex.id).read().catch(() => null);
  return cardOf({ [CARD_PATH]: mine?.[CARD_PATH] || (await exampleCard(ex)) }, ex.title);
}

/** The cards of `list`, there at once: each picture comes in when it is fetched. */
const exampleCards = (list, onclick, open) => list.map((ex) => {
  const art = h('span.studio-game-folder');
  cardOfExample(ex).then((rows) => art.replaceWith(cardCanvas(rows))).catch(() => {});
  return gameCard(art, ex.title, ex.about, () => onclick(ex), open === `browser:${ex.id}`);
});

const section = (title, ...what) => h('section', {}, h('span.studio-label', {}, title), ...what);
const action = (label, title, onclick, more = {}) => h('button.key.pill', { title, onclick, ...more }, label);

/** Your own projects: those in this browser and the folders worked in before, each with a × to be rid of it. */
async function yours(studio, close) {
  const own = (card, title, remove) => {
    const box = h('div.studio-own', {}, card, h('button.studio-own-x', { title, 'aria-label': title, onclick: async () => (await remove()) !== false && box.remove() }, '×'));
    return box;
  };
  const folders = (canUseFolders() ? await rememberedFolders() : []).filter((f) => f.key !== studio.key).map((f) => own(
    gameCard(h('span.studio-game-folder', {}, '📁'), `${f.handle.name}/`, `Open the project in ${f.handle.name}/ on your disk`, async () => {
      close();
      try {
        const store = new FolderStore(f.handle);
        if (await store.allow(true)) await studio.openStore(store, f.key);
      } catch (e) {
        toast(`Couldn't open ${f.handle.name}/: ${e.message}`);
      }
    }),
    `Forget ${f.handle.name}/ (the folder itself is not touched)`, () => FolderStore.forget(f.key)));
  const ids = (await browserProjects().catch(() => [])).filter((id) => !EXAMPLES.some((e) => e.id === id));
  const kept = await Promise.all(ids.map(async (id) => {
    const store = new BrowserStore(id);
    const files = (await store.read()) || {};
    const { name } = meta(files);
    const key = `browser:${id}`;
    return own(gameCard(await cardOf(files, name), name, `Open ${name}`, () => (close(), studio.openStore(store, key)), key === studio.key),
      `Delete ${name} from this browser`, () => confirm(`Delete ${name} from this browser? (A copy on your disk is not touched.)`) && store.remove());
  }));
  return [...folders, ...kept];
}

/** Projects, for `studio`; resolves to the dialog. */
export async function openPicker(studio) {
  const dlg = h('dialog.sheet.studio-picker');
  const close = () => dlg.close();
  const folders = canUseFolders();
  const example = EXAMPLES.find((e) => `browser:${e.id}` === studio.key);
  const open = (ex) => (close(), studio.openExample(ex.id));
  const group = (...groups) => exampleCards(EXAMPLES.filter((e) => groups.includes(e.group)), open, studio.key);
  const mine = await yours(studio, close);
  const fileIn = h('input', { type: 'file', accept: '.zip,application/zip', hidden: true, onchange: (e) => e.target.files[0] && (close(), studio.importZip(e.target.files[0])) });
  const history = h('details.studio-picker-history', { ontoggle: async (e) => e.target.open && e.target.lastChild.replaceChildren(await studio.historySection()) },
    h('summary', {}, 'History: a version kept at each Run'), h('div'));
  const face = cardCanvas(await cardOf(studio.files, studio.meta.name));
  dlg.append(
    h('header.studio-picker-head', {}, h('h2', {}, 'Projects'),
      h('div.studio-picker-actions', {},
        action('＋ New game', 'Start from an empty game, or from a copy of one of these', () => (close(), pickTemplate(studio)), { className: 'key pill primary' }),
        action('📂 Folder…', folders ? 'A project folder on your disk, or an empty folder for a new one' : 'Needs Chrome, Edge or Opera', () => (close(), studio.openFolder()), { disabled: !folders }),
        action('⇧ .zip…', 'Import a project from a .zip', () => fileIn.click()), fileIn),
      closeButton(dlg)),
    h('section.studio-picker-now', {},
      studio.meta.lang === 'c' ? h('button.studio-picker-face', { title: 'Draw the card', onclick: () => (close(), studio.setView('work'), studio.setMode('card')) }, face, h('span', {}, '✎')) : face,
      h('div', {},
        h('b', {}, studio.meta.name), h('span.studio-where', {}, studio.store?.kind === 'folder' ? `open now, in ${studio.store.label} on your disk` : 'open now, in this browser'),
        h('div.studio-picker-actions', {},
          folders ? action('💾 Save to a folder…', 'Write the project into a folder on your disk and keep working there', () => (close(), studio.saveToFolder())) : null,
          action('⇩ Export .zip', 'The whole project as one file', () => studio.exportZip()),
          action('⇪ Share & export…', 'A link, a web page that plays offline, a .prg', () => (close(), studio.openExport())),
          example ? action('Reset example', 'Back to the example as it comes', async () => confirm('Throw away your changes to this example?') && (close(), await studio.openExample(example.id, { fresh: true }))) : null),
        history)),
    mine.length ? section('Yours', h('div.studio-games', {}, ...mine)) : '',
    section('Games', h('div.studio-games', {}, ...group('blip'))),
    section('Starters and classic intros', h('div.studio-games', {}, ...group('starter', 'intro'))),
    section('Lessons', h('div.studio-lesson-list', {}, ...LESSONS.map((l) => h('button.studio-lesson-pick', { onclick: () => (close(), studio.startLesson(l.id)) }, h('b', {}, l.title), h('span', {}, `${l.about} ${l.steps.length} steps.`))))),
    h('section', {}, h('button.studio-tool.studio-reset-btn', {
      title: 'Clear all browser projects, history, folders and Studio settings',
      onclick: async () => confirm('Reset Studio? Clears all browser projects, history and settings (disk folders stay untouched).') && (close(), await studio.resetStudio()),
    }, '↺ Reset Studio…')),
  );
  return showDialog(dlg);
}

/** A new project: which one does it start from? In this browser, or (folder) in an empty folder. */
export async function pickTemplate(studio, folder = null) {
  const dlg = h('dialog.sheet.studio-picker');
  const list = EXAMPLES.filter((e) => e.template).sort((a, b) => (b.id === 'blank') - (a.id === 'blank')); // the empty one first
  const cards = exampleCards(list, (ex) => (dlg.close(), studio.newProject(ex.id, { folder })));
  dlg.append(h('header.studio-picker-head', {}, h('h2', {}, folder ? `A new game in ${folder.label}` : 'A new game'), closeButton(dlg)),
    section('Start from a copy of', h('div.studio-games', {}, ...cards)));
  showDialog(dlg);
}
