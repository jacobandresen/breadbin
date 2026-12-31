// map-editor - the MAP mode: paint rooms, 40x25 screens of tiles, with the
// tiles from the TILES mode in their real colours. bb_room(ROOM_X) puts a room
// on the C64's screen. Saves to assets/map.json (map.js), and the levels that
// rooms show to the version of assets/levels.md in play (levels.js), or to a
// levels.md that was opened from your disk, such as blip-spec's.
//
// Left button paints the chosen tile, right button paints a space. Keys:
// P pen, R box, F fill, I pick, T type, G grid, [ ] the previous / next room.
// Type: click a cell and type in the font's tiles; the arrows, Enter (the next
// line, where this one began) and Backspace work, Esc is done.

import { h, toast } from '../ui.js';
import { Editor, button, group, undos, listTools, colorPicker, drawRows, flood, line, rect, pickFile } from './pixels.js';
import { roomTiles, charFor, blankRoom, propTable, PROP_KINDS, COLS, ROWS } from './assets/map.js';
import { levelsPath, levelVersions, readLevels, signTiles, useVersion } from './assets/levels.js';
import { FONT, COUNT } from './assets/tiles.js';
import { screenChar } from './assets/font.js';
import { PALETTE } from './assets/palette.js';
import { nextName } from './sprite-editor.js';
import { constName } from './codegen.js';
import { pretty } from './project.js';

const SPACE = 32;
const TOOLS = [
  { id: 'pen', icon: '✎', label: 'Pen', key: 'p' },
  { id: 'rect', icon: '▬', label: 'Box', key: 'r' },
  { id: 'fill', icon: '◧', label: 'Fill', key: 'f' },
  { id: 'pick', icon: '◉', label: 'Pick', key: 'i' },
  { id: 'type', icon: 'A', label: 'Type', key: 't' },
  // a finger's: it has no right button to paint a space with, and covers four cells at once
  { id: 'erase', icon: '×', label: 'Erase', phone: true },
  { id: 'move', icon: '✥', label: 'Move', phone: true },
];
const ZOOMS = [1, 2, 3, 4];
// a tint per flag bit, for the flags overlay
const FLAG_TINT = ['#ff5d73', '#7ab8ff', '#ffd36b', '#5fd3a6', '#d3869b', '#fe8019', '#8ec07c', '#ebdbb2'];

/** The level a new room shows: its own, by its name. */
const levelName = ({ name }) => name[0].toUpperCase() + name.slice(1);

export class MapEditor extends Editor {
  constructor(studio) {
    super(studio, 60);
    this.map = null;
    this.room = 0;
    this.tile = 64;
    this.tool = 'pen';
    this.zoom = 1; // (a phone's: the room this many times bigger than its box, which scrolls)
    this.grid = false;
    this.overlay = false;
    this.showFont = false;
    this.cells = null; // the room being edited, as 1000 tile numbers
    this.caret = null; // where the Type tool writes: { x, y, from: the line's first column, fresh: nothing typed yet }
    this.cache = new Map(); // tile -> its 8x8 image
    this.signs = new Map(); // what a level is drawn with: tile -> what it means; empty in a room that shows none
    this.disk = null; // the levels.md on the disk that a version is: { path, handle, text: what it holds }

    const u = (this.ui = {});
    u.list = h('div.studio-assetitems');
    u.levels = h('div.studio-listtools.studio-levels');
    u.listTools = h('div.studio-listtools', {},
      ...listTools('room', { add: () => this.addRoom(), copy: () => this.copyRoom(), move: (d) => this.moveRoom(d), remove: () => this.removeRoom() }));
    u.name = h('input.studio-input', { type: 'text', spellcheck: false, onchange: (e) => this.rename(e.target.value) });
    u.const = h('code.studio-constname');
    u.tools = h('div.studio-tools');
    u.canvas = h('canvas.studio-room', { width: 320, height: 200, tabIndex: 0 });
    u.where = h('span.studio-where');
    u.palette = h('div.studio-tilepalette');
    u.picked = h('div.studio-picked');
    u.fontToggle = h('label.studio-check', {}, h('input', { type: 'checkbox', onchange: (e) => ((this.showFont = e.target.checked), this.renderPalette()) }), ' the font too');
    u.foot = h('div.studio-ops', {},
      group(
        h('label.studio-check', {}, h('input', { type: 'checkbox', onchange: (e) => ((this.grid = e.target.checked), this.draw()) }), ' grid (G)'),
        h('label.studio-check', { title: 'Tint tiles by their flags: solid, ladder...' }, h('input', { type: 'checkbox', onchange: (e) => ((this.overlay = e.target.checked), this.draw()) }), ' flags')),
      undos(this, button('clear', 'Fill the room with spaces', () => this.clearRoom())));
    u.legend = h('div.studio-legendkey');
    u.values = h('div.studio-values');
    u.valuesBox = h('details.studio-valuesbox', {}, h('summary'), u.values);

    this.el = h('div.studio-map.studio-editor', { tabIndex: -1 },
      h('aside.studio-assetlist', {}, h('div.studio-listhead', {}, 'Rooms', h('span.studio-count')), u.list, u.listTools, u.levels),
      h('div.studio-canvasarea', {},
        h('div.studio-canvasbar', {}, u.tools, h('label.studio-field.inline', {}, h('span', {}, 'Name'), u.name), u.const),
        h('div.studio-canvasbox.studio-roombox', {}, u.canvas, u.where),
        h('div.studio-canvasfoot', {}, u.foot)),
      h('aside.studio-props', {}, u.valuesBox, h('div.studio-field', {}, h('span', {}, 'Paint with'), u.picked), u.fontToggle, u.palette, u.legend));

    u.canvas.addEventListener('contextmenu', (e) => e.preventDefault());
    u.canvas.addEventListener('pointerdown', (e) => this.down(e));
    u.canvas.addEventListener('touchstart', (e) => this.tool !== 'move' && e.preventDefault()); // (as in pixels.js)
    u.canvas.addEventListener('pointermove', (e) => this.move(e));
    u.canvas.addEventListener('pointerup', () => this.up());
    u.canvas.addEventListener('pointerleave', () => ((this.hover = null), this.draw(), (u.where.textContent = '')));
    this.el.addEventListener('keydown', (e) => this.key(e));
    new ResizeObserver(() => this.fit()).observe(u.canvas.parentElement);
    this.renderTools();
  }

  get tiles() {
    return this.studio.asset('tiles') || { tiles: [], colors: { bg: 0, mc1: 1, mc2: 2, border: 0 }, flags: [] };
  }

  /** On a phone, one at a time: the room over its tiles, the list (studio.js showPages). */
  pages() {
    return [['work', 'Draw'], ['list', `${this.map?.rooms[this.room]?.name || 'Rooms'} ▾`]];
  }

  load(map) {
    if (!map) return;
    this.map = structuredClone(map);
    this.map.legend ??= { ' ': SPACE };
    this.map.rooms ??= [];
    if (!this.map.rooms.length) this.map.rooms.push(blankRoom(this.map, 'start'));
    this.room = Math.min(this.room, this.map.rooms.length - 1);
    this.cells = null; // what was being edited belongs to the old map
    this.cache.clear(); // the tiles may have changed
    this.renderList();
    this.renderLevels();
    this.renderPalette();
    this.selectRoom(this.room);
  }

  show() {
    requestAnimationFrame(() => this.fit());
  }

  save() {
    // the cells back into the room's text rows, through the legend
    const r = this.map.rooms[this.room];
    r.rows = [...Array(ROWS)].map((_, y) => [...Array(COLS)].map((_, x) => charFor(this.map, this.cells[y * COLS + x])).join(''));
    this.prune();
    this.studio.commit('map', this.map);
    this.toDisk();
  }

  /** Drop legend entries no room uses any more. */
  prune() {
    const used = new Set(this.map.rooms.flatMap((r) => r.rows.join('').split('')));
    for (const ch of Object.keys(this.map.legend)) if (!used.has(ch) && ch !== ' ') delete this.map.legend[ch];
  }

  // ── the levels the rooms show (levels.js) ─────────────────────────────────

  /** Which version of the levels is played, and what can be done with it. */
  renderLevels() {
    const version = this.map.levels?.version ?? '', versions = levelVersions(this.studio.files);
    const shown = this.map.levels ? [
      h('select.studio-select', { 'aria-label': 'Levels', title: 'The levels that are painted here and played', onchange: (e) => this.useLevels(e.target.value) },
        ...['', ...versions].map((v) => h('option', { value: v, selected: v === version }, v ? `Levels: ${v}` : 'Original levels'))),
      group(button('+ version', 'Keep these levels as a version of your own, and paint that', () => this.keepLevels()),
        button('save…', 'These levels as a file, levels.md', () => this.studio.download('levels.md', this.studio.files[levelsPath(version)])))] : [];
    this.ui.levels.replaceChildren(...shown,
      button('open levels…', 'Levels from a file on your disk, such as a levels.md of blip-spec: where the browser can, what you paint is written there', () => this.openLevels()),
      ...(version ? [button('×', `Delete the version ${version}`, () => this.dropLevels(version), '.danger')] : []));
  }

  /** Paint and play version `version`; `files`: what is new for it. */
  useLevels(version, files = {}) {
    const all = { ...this.studio.files, ...files };
    this.studio.applyFiles({ ...files, 'assets/map.json': `${pretty(useVersion(JSON.parse(all['assets/map.json']), all, version))}\n` });
    this.load(this.studio.asset('map'));
  }

  /** A name for a version that there is none of yet, or null. */
  versionName(ask, name) {
    const versions = levelVersions(this.studio.files);
    const said = prompt(ask, versions.includes(name) ? nextName(name, versions) : name)?.trim().replace(/[^\w-]+/g, '-');
    if (said && versions.includes(said)) toast(`There is a version ${said} already.`);
    return said && !versions.includes(said) ? said : null;  }

  keepLevels() {
    const name = this.versionName('A name for your version of the levels:', 'mine');
    if (name) this.useLevels(name, { [levelsPath(name)]: this.studio.files[levelsPath(this.map.levels.version)] });
  }

  dropLevels(version) {
    if (!confirm(`Delete your version ${version} of the levels?`)) return;
    this.useLevels('');
    this.studio.applyFiles({ [levelsPath(version)]: null });
    this.renderLevels();
  }

  /** Levels from the disk: a version that, where the browser can, is written there as it is painted. */
  async openLevels() {
    let file, handle;
    if (globalThis.showOpenFilePicker) {
      [handle] = await showOpenFilePicker({ types: [{ description: 'Levels', accept: { 'text/markdown': ['.md'] } }] }).catch(() => []);
      file = await handle?.getFile();
    } else file = await pickFile('.md');
    const text = await file?.text();
    if (!text) return;
    if (!readLevels(text).drawings.size) return toast(`${file.name} has no levels: a level is a "### name" with a drawing between two lines of \`\`\` under it.`);
    const name = this.map.levels ? this.versionName('A name for these levels:', file.name.replace(/\.md$/, '').replace(/^levels$/, 'disk')) : '';
    if (name === null) return;
    const path = levelsPath(name);
    this.disk = handle && (await handle.requestPermission({ mode: 'readwrite' })) === 'granted' ? { path, handle, text } : null;
    this.useLevels(name, { [path]: text });
    toast(this.disk ? `What you paint is written to ${file.name} on your disk.` : `${file.name} is in the project now; save… gives it back as a file.`);
  }

  /** The opened levels.md on the disk is as they are painted. */
  toDisk() {
    const { disk } = this, text = this.studio.files[disk?.path];
    if (!text || text === disk.text) return;
    disk.text = text;
    disk.written = Promise.resolve(disk.written).then(async () => {
      const out = await disk.handle.createWritable();
      await out.write(text);
      await out.close();
    }).catch((e) => toast(`Couldn't write the levels to your disk: ${e.message}`));
  }

  // ── rooms ─────────────────────────────────────────────────────────────────

  renderList() {
    this.el.querySelector('.studio-count').textContent = `${this.map.rooms.length}`;
    this.ui.list.replaceChildren(...this.map.rooms.map((r, i) => {
      const c = h('canvas.studio-thumb', { width: 80, height: 50 });
      this.drawRoom(c.getContext('2d'), roomTiles(this.map, r), 0.25);
      return h('button.studio-assetitem.studio-roomitem', { 'aria-selected': String(i === this.room), onclick: () => (this.selectRoom(i), this.studio.setPage('work')), title: r.name },
        c, h('span.studio-assetname', {}, r.name || `room ${i}`), h('span.studio-assetidx', {}, `${i}`));
    }));
  }

  selectRoom(i) {
    if (this.cells && this.map.rooms[this.room]) this.save();
    this.room = Math.max(0, Math.min(this.map.rooms.length - 1, i));
    const r = this.map.rooms[this.room];
    this.cells = roomTiles(this.map, r);
    this.caret = null;
    for (const [k, el] of [...this.ui.list.children].entries()) el.setAttribute('aria-selected', String(k === this.room));
    this.ui.name.value = r.name;
    this.ui.const.textContent = `${constName('ROOM', r.name, new Set())} = ${this.room}${r.level ? ` · ${r.level}` : ''}`;
    if (!r.level === this.signs.size > 0) this.renderPalette();
    this.history.clear();
    this.renderValues();
    this.draw();
    this.studio.showPages();
  }

  // ── the room's own values (map.js props) ──────────────────────────────────

  renderValues() {
    const room = this.map.rooms[this.room];
    const songs = (this.studio.asset('music')?.songs || []).map((s) => s.name);
    const field = ({ name, kind }) => {
      const v = room.props?.[name];
      const put = (value) => this.setValue(name, value);
      if (kind === 'text') return h('input.studio-input', { type: 'text', value: v ?? '', 'aria-label': name, spellcheck: false, onchange: (e) => put(e.target.value) });
      if (kind === 'color') { // a swatch; its palette opens under it
        const now = h('summary', { style: { background: PALETTE[v ?? 0] }, 'aria-label': `${name}: colour ${v ?? 0}` });
        const box = h('details.studio-swatch', {}, now, colorPicker(v ?? 0, (c) => {
          put(c);
          now.style.background = PALETTE[c];
          now.setAttribute('aria-label', `${name}: colour ${c}`);
          box.open = false;
          now.focus();
        }));
        return box;
      }
      if (kind === 'song') return h('select.studio-select', { 'aria-label': name, onchange: (e) => put(e.target.value) }, ...songs.map((s) => h('option', { value: s, selected: s === v }, s)));
      return h('input.studio-num', { type: 'number', min: 0, max: 65535, value: v ?? 0, 'aria-label': name, onchange: (e) => put(Math.max(0, Math.min(65535, Math.round(Number(e.target.value)) || 0))) });
    };
    const names = (this.map.props || []).map((p) => p.name);
    this.ui.valuesBox.firstChild.textContent = names.length ? `This room's values (${names.length})` : 'Values for each room';
    this.ui.valuesBox.firstChild.title = names.join(', ');
    this.ui.values.replaceChildren(
      ...(this.map.props || []).map((p) => h(`div.studio-field${p.kind === 'text' || p.kind === 'song' ? '' : '.inline'}`, {},
        h('span', { title: `In the code: ${propTable(p.name)}[ROOM_...]` }, p.name, ' ', h('button.studio-tool.danger', { onclick: () => this.removeValue(p.name), title: `Take ${p.name} from every room`, 'aria-label': `Remove ${p.name}` }, '×')), field(p))),
      h('select.studio-select', { 'aria-label': 'Give the rooms a value', title: 'A value each room has its own of: its colour, its song, a number', onchange: (e) => this.addValue(e.target.value) },
        h('option', { value: '' }, '+ a value for each room…'), ...Object.entries(PROP_KINDS).map(([k, word]) => h('option', { value: k }, k === 'text' ? word : `a ${word}`))));
  }

  setValue(name, value) {
    const room = this.map.rooms[this.room];
    room.props = { ...room.props, [name]: value };
    this.save();
  }

  addValue(kind) {
    const name = (prompt(`What is the ${PROP_KINDS[kind]} for? (a name: wall, tune, monsters, says…)`) || '').trim();
    const taken = (this.map.props || []).some((p) => propTable(p.name) === propTable(name));
    if (taken) toast(`The rooms have a ${name} already.`);
    if (/[a-z]/i.test(name) && !taken) {
      (this.map.props ??= []).push({ name, kind });
      if (kind === 'song') for (const r of this.map.rooms) r.props = { ...r.props, [name]: this.studio.asset('music')?.songs?.[0]?.name || '' };
      this.save();
      toast(`${propTable(name)}[ROOM_...] in the code, from the next ▶ Run.`);
    }
    this.renderValues();
  }

  removeValue(name) {
    if (!confirm(`Take ${name} from every room? The code can't use ${propTable(name)} any more.`)) return;
    this.map.props = this.map.props.filter((p) => p.name !== name);
    if (!this.map.props.length) delete this.map.props;
    for (const r of this.map.rooms) if (r.props) delete r.props[name];
    this.save();
    this.renderValues();
  }

  /** A change to the list of rooms, saved: `change(rooms)` returns the room to show. */
  rooms(change) {
    this.save();
    const i = change(this.map.rooms);
    this.cells = null;
    this.renderList();
    this.selectRoom(i);
    this.save();
  }

  addRoom() {
    this.rooms((rs) => {
      const { name, props } = rs[this.room]; // the next in its line, with its values: after "round 3", "round 4"
      const room = blankRoom(this.map, nextName(/\d$/.test(name) ? name : 'room 1', rs.map((r) => r.name)));
      if (rs[this.room].level) room.level = levelName(room);
      rs.splice(this.room + 1, 0, props ? { ...room, props: { ...props } } : room);
      return this.room + 1;
    });
  }

  copyRoom() {
    this.rooms((rs) => {
      const copy = structuredClone(rs[this.room]);
      copy.name = nextName(copy.name, rs.map((r) => r.name));
      if (copy.level) copy.level = levelName(copy);
      rs.splice(this.room + 1, 0, copy);
      return this.room + 1;
    });
  }

  moveRoom(d) {
    const j = this.room + d;
    if (j >= 0 && j < this.map.rooms.length) this.rooms((rs) => (([rs[this.room], rs[j]] = [rs[j], rs[this.room]]), j));
  }

  removeRoom() {
    if (this.map.rooms.length === 1) return toast('A project keeps at least one room.');
    const { name, level } = this.map.rooms[this.room];
    if (!confirm(`Delete the room ${name}${level ? ', and its level' : ''}?`)) return;
    this.map.rooms.splice(this.room, 1);
    this.cells = null;
    this.renderList();
    this.selectRoom(Math.min(this.room, this.map.rooms.length - 1));
    this.prune();
    this.studio.commit('map', this.map);
    this.toDisk();
  }

  rename(name) {
    this.map.rooms[this.room].name = name.trim() || `room ${this.room}`;
    this.save();
    this.renderList();
    this.selectRoom(this.room);
  }

  clearRoom() {
    this.history.push([...this.cells]);
    this.cells.fill(SPACE);
    this.draw();
    this.save();
    this.renderList();
  }

  // ── the tile palette ──────────────────────────────────────────────────────

  /** First what a level is drawn with, by what it means, then the tiles. */
  renderPalette() {
    const set = this.tiles;
    const { signs } = readLevels(this.map.rooms[this.room]?.level && this.studio.files[levelsPath(this.map.levels?.version)]);
    const tileOf = signTiles(signs, set);
    this.signs = new Map(signs.map(([sign, means]) => [tileOf.get(sign), means]));
    const item = (i, name, sign) => {
      const c = h('canvas', { width: 24, height: 24 });
      const ctx = c.getContext('2d');
      ctx.imageSmoothingEnabled = false;
      ctx.drawImage(this.image(i), 0, 0, 24, 24);
      return h(`button.studio-paltile${sign ? '.studio-sign' : ''}`, { 'aria-pressed': String(i === this.tile), title: `${i}${name ? ` · ${name}` : ''}`, onclick: () => this.pickTile(i) }, c, sign && h('span', {}, name));
    };
    const items = this.signs.size ? [h('div.studio-signs', {}, ...[...this.signs].map(([i, means]) => item(i, means, true)))] : [];
    for (let i = this.showFont ? 0 : FONT; i < COUNT; i++) {
      const t = set.tiles[i];
      if ((t || i === SPACE) && !this.signs.has(i)) items.push(item(i, t?.name));
    }
    if (!this.showFont && !items.length) items.push(h('p.studio-small', {}, 'No tiles of your own yet: draw some in TILES (tiles 64 and up).'));
    this.ui.palette.replaceChildren(...items);
    this.renderPicked();
  }

  renderPicked() {
    const t = this.tiles.tiles[this.tile];
    const c = h('canvas', { width: 40, height: 40 });
    const ctx = c.getContext('2d');
    ctx.imageSmoothingEnabled = false;
    ctx.drawImage(this.image(this.tile), 0, 0, 40, 40);
    const flags = (this.tiles.flags || []).filter((_, b) => (t?.flags ?? 0) & (1 << b));
    this.ui.picked.replaceChildren(c, h('div', {}, h('b', {}, this.signs.get(this.tile) || t?.name || (this.tile === SPACE ? 'space' : `tile ${this.tile}`)), h('span', {}, ` #${this.tile}`),
      h('div.studio-small', {}, flags.length ? flags.join(', ') : 'no flags')));
    for (const b of this.ui.palette.querySelectorAll('.studio-paltile')) b.setAttribute('aria-pressed', String(b.title.split(' ')[0] === String(this.tile)));
    this.ui.legend.replaceChildren(h('span.studio-small', {}, 'Right button paints a space.'));
  }

  pickTile(t) {
    this.tile = t;
    if (this.tool === 'pick') {
      this.tool = 'pen';
      this.renderTools();
    }
    this.renderPicked();
  }

  pickTool(id) {
    this.tool = id;
    this.caret = null;
    this.renderTools();
    this.draw();
  }

  renderTools() {
    this.ui.tools.replaceChildren(...TOOLS.map((t) => h(`button.studio-toolbtn${t.phone ? '.studio-phoneonly' : ''}`, {
      'aria-pressed': String(this.tool === t.id), title: t.key ? `${t.label} (${t.key.toUpperCase()})` : t.label, onclick: () => this.pickTool(t.id),
    }, h('span', {}, t.icon), h('small', {}, t.label))),
    h('button.studio-toolbtn.studio-phoneonly', { onclick: () => this.zoomIn(), title: `Zoom (now ${this.zoom}×)`, 'aria-pressed': String(this.zoom > 1) }, h('small', {}, 'Zoom')));
    this.ui.canvas.classList.toggle('moving', this.tool === 'move'); // (the browser scrolls the room then)
  }

  // ── drawing ───────────────────────────────────────────────────────────────

  /** Tile `t` as an 8x8 canvas in the screen's colours. */
  image(t) {
    let c = this.cache.get(t);
    if (c) return c;
    const set = this.tiles;
    c = document.createElement('canvas');
    c.width = 8;
    c.height = 8;
    const ctx = c.getContext('2d');
    const tile = set.tiles[t];
    const col = set.colors || {};
    ctx.fillStyle = PALETTE[col.bg ?? 0];
    ctx.fillRect(0, 0, 8, 8);
    if (tile) drawRows(ctx, tile.rows, [0, 0], [tile.multi ? 2 : 1, 1], { bg: null, own: tile.multi ? tile.color & 7 : tile.color, mc1: col.mc1, mc2: col.mc2 });
    this.cache.set(t, c);
    return c;
  }

  /** The next zoom, round the middle of what shows. */
  zoomIn() {
    const box = this.ui.canvas.parentElement;
    const middle = [(box.scrollLeft + box.clientWidth / 2) / this.zoom, (box.scrollTop + box.clientHeight / 2) / this.zoom];
    this.zoom = ZOOMS[(ZOOMS.indexOf(this.zoom) + 1) % ZOOMS.length];
    this.fit();
    box.scrollTo(middle[0] * this.zoom - box.clientWidth / 2, middle[1] * this.zoom - box.clientHeight / 2);
    this.renderTools();
  }

  fit() {
    const parent = this.ui.canvas.parentElement;
    if (!parent.clientWidth) return;
    // room for the canvas and its border, inside the box's padding
    const css = getComputedStyle(parent);
    const round = 2 * (parseFloat(css.paddingLeft) + this.ui.canvas.clientLeft) + 4;
    const scale = Math.max(0.5, Math.min((parent.clientWidth - round) / 320, (parent.clientHeight - round) / 200));
    const s = (scale >= 2 ? Math.floor(scale) : scale) * this.zoom; // whole pixels when there is room
    this.scale = s;
    const dpr = devicePixelRatio || 1;
    this.ui.canvas.style.width = `${320 * s}px`;
    this.ui.canvas.style.height = `${200 * s}px`;
    this.ui.canvas.width = Math.round(320 * s * dpr);
    this.ui.canvas.height = Math.round(200 * s * dpr);
    this.ui.canvas.style.borderColor = PALETTE[this.tiles.colors?.border ?? 0];
    this.draw();
  }

  drawRoom(ctx, cells, scale) {
    ctx.imageSmoothingEnabled = false;
    for (let i = 0; i < COLS * ROWS; i++) ctx.drawImage(this.image(cells[i]), (i % COLS) * 8 * scale, Math.floor(i / COLS) * 8 * scale, 8 * scale, 8 * scale);
  }

  draw() {
    if (!this.cells) return;
    const c = this.ui.canvas;
    const ctx = c.getContext('2d');
    const k = c.width / 320;
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    this.drawRoom(ctx, this.preview || this.cells, k);
    if (this.overlay) {
      const set = this.tiles;
      for (let i = 0; i < COLS * ROWS; i++) {
        const f = set.tiles[(this.preview || this.cells)[i]]?.flags ?? 0;
        if (!f) continue;
        const bit = Math.log2(f & -f);
        ctx.fillStyle = `${FLAG_TINT[bit]}66`;
        ctx.fillRect((i % COLS) * 8 * k, Math.floor(i / COLS) * 8 * k, 8 * k, 8 * k);
      }
    }
    if (this.grid) {
      ctx.strokeStyle = 'rgb(255 255 255 / 0.12)';
      ctx.lineWidth = 1;
      ctx.beginPath();
      for (let x = 0; x <= COLS; x++) (ctx.moveTo(Math.round(x * 8 * k) + 0.5, 0), ctx.lineTo(Math.round(x * 8 * k) + 0.5, c.height));
      for (let y = 0; y <= ROWS; y++) (ctx.moveTo(0, Math.round(y * 8 * k) + 0.5), ctx.lineTo(c.width, Math.round(y * 8 * k) + 0.5));
      ctx.stroke();
    }
    if (this.caret) {
      ctx.fillStyle = '#ffd36b99';
      ctx.fillRect(this.caret.x * 8 * k, this.caret.y * 8 * k, 8 * k, 8 * k);
    }
    if (this.hover) {
      const [x, y] = this.hover;
      ctx.strokeStyle = '#ffd36b';
      ctx.lineWidth = Math.max(1, k * 0.75);
      ctx.strokeRect(x * 8 * k, y * 8 * k, 8 * k, 8 * k);
    }
  }

  cellAt(e) {
    // inside the border: the drawn screen is the canvas's content box
    const c = this.ui.canvas;
    const r = c.getBoundingClientRect();
    const x = Math.floor(((e.clientX - r.left - c.clientLeft) / c.clientWidth) * COLS);
    const y = Math.floor(((e.clientY - r.top - c.clientTop) / c.clientHeight) * ROWS);
    return x >= 0 && y >= 0 && x < COLS && y < ROWS ? [x, y] : null;
  }

  down(e) {
    const at = this.tool !== 'move' && this.cellAt(e);
    if (!at) return;
    this.ui.canvas.setPointerCapture(e.pointerId);
    const t = e.button === 2 || this.tool === 'erase' ? SPACE : this.tile;
    if (this.tool === 'pick') return this.pickTile(this.cells[at[1] * COLS + at[0]]);
    if (this.tool === 'type') return this.typeAt(at, e.pointerType === 'touch');
    this.history.push([...this.cells]);
    this.stroke = { from: at, last: at, t };
    this.paint(at);
  }

  move(e) {
    const at = this.cellAt(e);
    this.hover = at;
    if (at) {
      const t = this.cells[at[1] * COLS + at[0]];
      const name = this.tiles.tiles[t]?.name;
      this.ui.where.textContent = `cell ${at[0]}, ${at[1]} · pixel ${at[0] * 8}, ${at[1] * 8} · tile ${t}${name ? ` (${name})` : ''}`;
    }
    if (this.stroke && at) this.paint(at);
    else this.draw();
  }

  up() {
    if (!this.stroke) return;
    if (this.preview) this.cells = this.preview;
    this.preview = null;
    this.stroke = null;
    this.draw();
    this.save();
    this.renderList();
  }

  paint(at) {
    const s = this.stroke;
    if (this.tool === 'pen' || this.tool === 'erase') {
      for (const [x, y] of line(...s.last, ...at)) this.cells[y * COLS + x] = s.t;
    } else if (this.tool === 'rect') {
      this.preview = Uint8Array.from(this.cells);
      for (const [x, y] of rect(...s.from, ...at, true)) this.preview[y * COLS + x] = s.t;
    } else if (this.tool === 'fill') {
      const grid = [...Array(ROWS)].map((_, y) => [...this.cells.subarray(y * COLS, y * COLS + COLS)]);
      flood(grid, at[0], at[1], s.t);
      this.cells = Uint8Array.from(grid.flat());
    }
    s.last = at;
    this.draw();
  }

  // ── typing (the Type tool) ────────────────────────────────────────────────

  typeAt([x, y], touch) {
    this.caret = { x, y, from: x, fresh: true };
    this.ui.canvas.focus({ preventScroll: true });
    this.draw();
    if (!touch) return;
    for (const ch of prompt('Write here:') || '') this.type(ch); // (a finger has no keys)
    this.typed();
  }

  /** Done typing. */
  typed() {
    this.caret = null;
    this.draw();
    this.renderList();
  }

  /** One key at the caret; false if it does nothing there. */
  type(key) {
    const c = this.caret;
    const put = (t) => {
      if (c.fresh) this.history.push([...this.cells]); // (one undo takes back all of it)
      c.fresh = false;
      this.cells[c.y * COLS + c.x] = t;
      this.save();
    };
    const go = (x, y) => ((c.x = Math.max(0, Math.min(COLS - 1, x))), (c.y = Math.max(0, Math.min(ROWS - 1, y))));
    const t = key.length === 1 ? [...Array(FONT).keys()].find((n) => screenChar(n) === key.toUpperCase()) : undefined;
    if (t !== undefined) (put(t), go(c.x + 1, c.y));
    else if (key === 'Backspace') (go(c.x - 1, c.y), put(SPACE));
    else if (key === 'Delete') put(SPACE);
    else if (key === 'Enter') go(c.from, c.y + 1);
    else if (key === 'ArrowLeft') go(c.x - 1, c.y);
    else if (key === 'ArrowRight') go(c.x + 1, c.y);
    else if (key === 'ArrowUp') go(c.x, c.y - 1);
    else if (key === 'ArrowDown') go(c.x, c.y + 1);
    else return false;
    this.draw();
    return true;
  }

  get state() {
    return [...this.cells];
  }

  restore(cells) {
    this.cells = Uint8Array.from(cells);
    this.draw();
    this.save();
  }

  handleShortcut(k) {
    const tool = TOOLS.find((t) => t.key === k);
    if (tool) return (this.pickTool(tool.id), true);
    const acts = { g: () => ((this.grid = !this.grid), this.draw()), '[': () => this.selectRoom(this.room - 1), ']': () => this.selectRoom(this.room + 1) };
    if (!acts[k]) return false;
    acts[k]();
    return true;
  }

  key(e) {
    if (e.target.matches('input, select, textarea')) return;
    const k = e.key.toLowerCase();
    const mod = e.ctrlKey || e.metaKey;
    if (mod && (k === 'z' || k === 'y')) return (e.preventDefault(), k === 'y' || e.shiftKey ? this.redo() : this.undo());
    if (mod || e.altKey) return;
    if (this.caret) {
      if (e.key === 'Escape') this.typed();
      else if (!this.type(e.key)) return;
      return (e.stopPropagation(), e.preventDefault());
    }
    if (this.handleShortcut(k)) e.preventDefault();
  }
}
