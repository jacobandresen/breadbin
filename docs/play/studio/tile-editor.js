// tile-editor - the TILES mode: the 256 characters of the screen, 8x8 each.
// Tiles 0-63 are the font (bb_text writes with them); the rest are yours.
// Each tile has a colour, hires or multicolour pixels and up to 8 flags
// (solid, ladder... - what bb_fget and bb_flags_at report). The screen's
// shared colours are here too. Saves to assets/tiles.json (tiles.js).

import { h, toast } from '../ui.js';
import { Editor, PaintCanvas, colorPicker, toolbar, button, group, flips, shifts, undos, pickNumber, either, drawRows, readImage, pickImage, sheetPng, saveBlob, pixelKey } from './pixels.js';
import { cells, tileFromCell } from './assets/image.js';
import { blankTile, FONT, COUNT } from './assets/tiles.js';
import { PALETTE, COLOR_NAMES } from './assets/palette.js';
import { screenChar } from './assets/font.js';
import { constName } from './codegen.js';

const SHEET = 3; // screen pixels per C64 pixel in the tile sheet

export class TileEditor extends Editor {
  constructor(studio) {
    super(studio);
    this.set = null;
    this.index = FONT;
    this.across = 16; // tiles to a row in the tile set (a phone held upright: 8, each a finger wide)
    this.span = [1, 1]; // how many tiles are painted together, across and down
    this.slot = '1';
    this.canvas = new PaintCanvas({
      onBegin: () => {
        this.history.push(this.set);
        this.ensure();
      },
      onChange: (rows, done) => {
        this.setBlock(rows);
        this.renderPreview();
        if (done) this.save();
      },
      onPick: (v) => this.pickSlot(v),
    });
    this.buildUi();
    this.el.addEventListener('keydown', (e) => this.key(e));
  }

  buildUi() {
    const u = (this.ui = {});
    u.sheet = h('canvas.studio-tilesheet');
    u.sheet.addEventListener('click', (e) => this.sheetClick(e));
    u.sheetInfo = h('div.studio-sheetinfo');
    u.sheetTools = h('div.studio-listtools', {},
      button('⇧ PNG', 'Tiles from a picture, cut into 8x8: into the empty slots from the selected tile on', () => this.importPng()),
      button('⇩ PNG', 'The whole tile set as one picture, 16 to a row', () => this.exportPng()),
      button('+ 16 more', 'More tiles than the 256 the C64 has at once: kept in the program, and put into one of the 256 by bb_tile_load()', () => this.addRow()));
    u.across = pickNumber('tiles across', 8, (n) => this.setSpan(0, n));
    u.down = pickNumber('tiles down', 8, (n) => this.setSpan(1, n));
    u.tools = toolbar(this.canvas);
    u.slots = h('div.studio-slots');
    u.ops = h('div.studio-ops', {},
      flips(this),
      shifts(this),
      group(
        button('copy', 'Copy this tile (Ctrl+C)', () => this.copyTile()),
        button('paste', 'Paste onto this tile (Ctrl+V)', () => this.pasteTile()),
        button('clear', 'Empty this slot', () => this.clearTile())),
      undos(this));
    u.name = h('input.studio-input', { type: 'text', spellcheck: false, placeholder: 'name it to get a TILE_ constant', onchange: (e) => this.change((t) => (t.name = e.target.value.trim())) });
    u.const = h('code.studio-constname');
    u.mode = either('Hires 8×8', 'Multicolour 4×8', (i) => this.setMulti(!!i));
    u.own = colorPicker(1, (c) => this.change((t) => (t.color = t.multi ? c & 7 : c)));
    u.flags = h('div.studio-flags');
    u.bg = colorPicker(0, (c) => this.setShared('bg', c));
    u.mc1 = colorPicker(11, (c) => this.setShared('mc1', c));
    u.mc2 = colorPicker(12, (c) => this.setShared('mc2', c));
    u.border = colorPicker(0, (c) => this.setShared('border', c));
    u.preview = h('canvas.studio-preview', { width: 120, height: 120 });

    this.el = h('div.studio-tiles.studio-editor', { tabIndex: -1 },
      h('aside.studio-sheetbox', {}, h('div.studio-listhead', {}, 'Tile set', h('span.studio-count')), u.sheet, u.sheetInfo, u.sheetTools),
      h('div.studio-canvasarea', {}, h('div.studio-canvasbar', {}, u.tools, u.slots), h('div.studio-canvasbox', {}, this.canvas.el), h('div.studio-canvasfoot', {}, u.ops)),
      h('aside.studio-props', {},
        h('div.studio-tilenum'),
        h('label.studio-field', {}, h('span', {}, 'Name'), u.name), u.const,
        h('div.studio-field', { title: 'A picture made of several tiles, side by side in the tile set, painted as one' },
          h('span', {}, 'Paint together'), h('div.studio-animrow', {}, u.across, ' across, ', u.down, ' down')),
        h('div.studio-field', {}, h('span', {}, 'Pixels'), u.mode),
        h('div.studio-field', {}, h('span', {}, 'Its colour'), u.own),
        h('div.studio-field', {}, h('span', {}, 'Flags (bb_fget, bb_flags_at)'), u.flags),
        h('div.studio-field', {}, h('span', {}, 'Tiled, as on the screen'), u.preview),
        h('details.studio-shared', { open: true }, h('summary', {}, 'Screen colours (all tiles)'),
          h('div.studio-field', {}, h('span', {}, 'Background'), u.bg),
          h('div.studio-field', {}, h('span', {}, 'Multicolour 2'), u.mc1),
          h('div.studio-field', {}, h('span', {}, 'Multicolour 3'), u.mc2),
          h('div.studio-field', {}, h('span', {}, 'Border'), u.border))));
  }

  get state() {
    return this.set;
  }

  get multi() {
    return !!this.tile?.multi;
  }

  get tile() {
    return this.set.tiles[this.index];
  }

  /** On a phone, one at a time: the canvas, the tile set, the rest (studio.js showPages). */
  pages() {
    return [['work', 'Draw'], ['list', `${this.set && this.tile?.name || `Tile ${this.index}`} ▾`], ['setup', 'Colour']];
  }

  /** The slot becomes a tile once painted on. */
  ensure() {
    if (!this.set.tiles[this.index]) this.set.tiles[this.index] = blankTile('', false);
  }

  /** The tiles painted together: the selected one, those right of it and below (the set is 16 across). One alone when they mix hires and multicolour. */
  block() {
    const [w, hgt] = this.span;
    const at = [];
    for (let y = 0; y < hgt; y++) for (let x = 0; x < w; x++) at.push(this.index + y * 16 + x);
    const fits = (this.index % 16) + w <= 16 && at.at(-1) < this.count;
    const kinds = new Set(at.map((i) => this.set.tiles[i]).filter(Boolean).map((t) => !!t.multi));
    return fits && kinds.size < 2 ? { w, h: hgt, at } : { w: 1, h: 1, at: [this.index] };
  }

  /** Their pixels as one picture. */
  blockRows() {
    const b = this.block();
    const blank = blankTile('', !!b.at.map((i) => this.set.tiles[i]).find(Boolean)?.multi).rows;
    return Array.from({ length: b.h * 8 }, (_, y) => Array.from({ length: b.w }, (_, x) => (this.set.tiles[b.at[(y >> 3) * b.w + x]]?.rows || blank)[y & 7]).join(''));
  }

  /** The picture `rows` back into the tiles it is made of. */
  setBlock(rows) {
    const b = this.block();
    const w = rows[0].length / b.w;
    b.at.forEach((i, n) => {
      const x = (n % b.w) * w;
      const y = Math.floor(n / b.w) * 8;
      const part = rows.slice(y, y + 8).map((r) => r.slice(x, x + w));
      if (this.set.tiles[i]) this.set.tiles[i].rows = part;
      else if (part.some((r) => /[^.]/.test(r))) this.set.tiles[i] = { ...blankTile('', w === 4), color: this.tile?.color ?? 1, rows: part };
      this.drawSheetTile(i);
    });
  }

  setSpan(axis, n) {
    this.span[axis] = n;
    this.select(this.index);
    if (this.block().at.length < this.span[0] * this.span[1]) toast('These tiles are painted one at a time: they run over the edge of the set, or mix hires and multicolour.');
  }

  addRow() {
    this.history.push(this.set);
    for (let i = 0; i < 16; i++) this.set.tiles.push(null);
    this.drawSheet();
    this.select(this.count - 16);
    this.save();
  }

  load(set) {
    if (!set) return;
    this.set = structuredClone(set);
    this.set.tiles ??= [];
    while (this.set.tiles.length < COUNT) this.set.tiles.push(null);
    this.set.colors ??= { border: 0, bg: 0, mc1: 11, mc2: 12 };
    this.set.flags ??= ['solid', 'ladder', 'hurt', 'pickup', 'flag4', 'flag5', 'flag6', 'flag7'];
    this.drawSheet();
    this.select(this.index);
  }

  show() {
    requestAnimationFrame(() => this.canvas.fit());
    this.drawSheet();
  }

  get count() {
    return Math.max(COUNT, this.set.tiles.length);
  }

  save() {
    this.studio.commit('tiles', this.set);
  }

  colors(t = this.tile) {
    const c = this.set.colors;
    return { bg: c.bg, own: t ? (t.multi ? t.color & 7 : t.color) : 1, mc1: c.mc1, mc2: c.mc2 };
  }

  drawSheet() {
    this.across = matchMedia('(max-width: 560px)').matches ? 8 : 16;
    this.ui.sheet.width = this.across * (8 * SHEET + 1) - 1;
    this.ui.sheet.height = Math.ceil(this.count / this.across) * (8 * SHEET + 1) - 1;
    const ctx = this.ui.sheet.getContext('2d');
    ctx.fillStyle = '#0b0912';
    ctx.fillRect(0, 0, this.ui.sheet.width, this.ui.sheet.height);
    for (let i = 0; i < this.count; i++) this.drawSheetTile(i);
    const more = this.count - COUNT;
    this.el.querySelector('.studio-count').textContent = `${this.set.tiles.slice(FONT, COUNT).filter(Boolean).length} of ${COUNT - FONT} used${more ? `, ${more} more` : ''}`;
  }

  drawSheetTile(i) {
    const ctx = this.ui.sheet.getContext('2d');
    const x = (i % this.across) * (8 * SHEET + 1);
    const y = Math.floor(i / this.across) * (8 * SHEET + 1);
    const t = this.set.tiles[i];
    ctx.fillStyle = t ? PALETTE[this.set.colors.bg] : i < COUNT ? '#16131f' : '#1b2416'; // (greenish: kept in the program)
    ctx.fillRect(x, y, 8 * SHEET, 8 * SHEET);
    if (t) drawRows(ctx, t.rows, [x, y], [(t.multi ? 2 : 1) * SHEET, SHEET], { ...this.colors(t), bg: null });
    if (i === this.index) {
      ctx.strokeStyle = '#ffd36b';
      ctx.lineWidth = 2;
      ctx.strokeRect(x + 1, y + 1, 8 * SHEET - 2, 8 * SHEET - 2);
    }
  }

  sheetClick(e) {
    const r = this.ui.sheet.getBoundingClientRect();
    const sx = this.ui.sheet.width / r.width;
    const x = Math.floor(((e.clientX - r.left) * sx) / (8 * SHEET + 1));
    const y = Math.floor(((e.clientY - r.top) * sx) / (8 * SHEET + 1));
    if (x >= 0 && x < this.across && y >= 0 && y * this.across + x < this.count) (this.select(y * this.across + x), this.studio.setPage('work'));
  }

  tileConstLabel(t) {
    if (this.index < FONT) return 'bb_text() draws it';
    const more = this.index >= COUNT;
    const n = t?.name ? constName(more ? 'MORE' : 'TILE', t.name, new Set()) : '';
    const no = more ? this.index - COUNT : this.index;
    return n ? `${n} = ${no}` : more ? `bb_more_tiles[${no}]` : `tile ${no}`;
  }

  select(i) {
    const old = this.index;
    this.index = Math.max(0, Math.min(this.count - 1, i));
    if (old < this.count) this.drawSheetTile(old);
    this.drawSheetTile(this.index);
    const t = this.tile;
    const multi = !!t?.multi;
    const b = this.block();
    this.canvas.set(this.blockRows(), { multi: !!b.at.map((k) => this.set.tiles[k]).find(Boolean)?.multi, colors: this.colors(t) });
    [this.ui.across.value, this.ui.down.value] = this.span;
    const subtitle = this.index < FONT ? `· the font's “${screenChar(this.index)}”` : t ? '' : '· empty: paint to use it';
    this.el.querySelector('.studio-tilenum').replaceChildren(h('b', {}, `Tile ${this.index}`), ' ', h('span', {}, subtitle));
    this.ui.name.value = t?.name || '';
    this.ui.name.disabled = this.index < FONT;
    this.ui.const.textContent = this.tileConstLabel(t);
    this.ui.mode.setValue(multi);
    this.ui.own.replaceWith((this.ui.own = colorPicker(t?.color ?? 1, (c) => this.change((x) => (x.color = x.multi ? c & 7 : c)), { only8: multi })));
    this.el.classList.toggle('multi', multi);
    this.renderFlags();
    for (const k of ['bg', 'mc1', 'mc2', 'border']) this.ui[k].setValue(this.set.colors[k]);
    if (!multi && /[23]/.test(this.slot)) this.slot = '1';
    this.canvas.value = this.slot;
    this.renderSlots();
    this.renderPreview();
    const kind = this.index < FONT ? 'font' : this.index < COUNT ? 'yours' : 'kept in the program, for bb_tile_load()';
    this.ui.sheetInfo.textContent = `${kind} · click a tile to edit it`;
    this.studio.showPages();
  }

  renderFlags() {
    const t = this.tile;
    this.ui.flags.replaceChildren(...this.set.flags.map((name, bit) => h('label.studio-flag', { title: `FLAG_${name.toUpperCase()} = ${1 << bit}` },
      h('input', { type: 'checkbox', checked: !!((t?.flags ?? 0) & (1 << bit)), disabled: !t, onchange: (e) => this.change((x) => (x.flags = e.target.checked ? (x.flags | (1 << bit)) : (x.flags & ~(1 << bit)))) }),
      h('input.studio-flagname', { value: name, spellcheck: false, title: 'Rename this flag (for every tile)', onchange: (e) => this.renameFlag(bit, e.target.value) }))));
  }

  renderSlots() {
    const c = this.colors();
    const names = { '.': `background (${COLOR_NAMES[c.bg]})`, 1: `its colour (${COLOR_NAMES[c.own]})`, 2: `multicolour 2 (${COLOR_NAMES[c.mc1]})`, 3: `multicolour 3 (${COLOR_NAMES[c.mc2]})` };
    this.showSlots(names, { '.': c.bg, 1: c.own, 2: c.mc1, 3: c.mc2 });
  }

  renderPreview() {
    const p = this.ui.preview;
    const ctx = p.getContext('2d');
    const t = this.tile;
    ctx.fillStyle = PALETTE[this.set.colors.bg];
    ctx.fillRect(0, 0, p.width, p.height);
    if (!t) return;
    for (let y = 0; y < 5; y++) for (let x = 0; x < 5; x++) drawRows(ctx, t.rows, [x * 24, y * 24], [(t.multi ? 2 : 1) * 3, 3], { ...this.colors(t), bg: null });
  }

  // ── changes ───────────────────────────────────────────────────────────────

  change(fn) {
    this.history.push(this.set);
    this.ensure();
    fn(this.tile);
    this.drawSheetTile(this.index);
    this.select(this.index);
    this.save();
  }

  edit(fn) {
    if (!this.tile) return;
    this.change(() => this.setBlock(fn(this.blockRows())));
  }

  setMulti(multi) {
    this.change((t) => {
      if (multi === !!t.multi) return;
      t.multi = multi;
      t.rows = t.rows.map((r) => (multi
        ? [0, 1, 2, 3].map((i) => (r[2 * i] !== '.' || r[2 * i + 1] !== '.' ? '1' : '.')).join('')
        : [...r].map((p) => (p === '.' ? '..' : '11')).join('')));
      if (multi) t.color &= 7;
    });
  }

  setShared(which, c) {
    this.history.push(this.set);
    this.set.colors[which] = c;
    this.drawSheet();
    this.select(this.index);
    this.save();
  }

  renameFlag(bit, name) {
    const n = name.trim().toLowerCase().replace(/[^a-z0-9_]+/g, '_') || `flag${bit}`;
    this.history.push(this.set);
    this.set.flags[bit] = n;
    this.renderFlags();
    this.save();
    toast(`Flag ${bit} is FLAG_${n.toUpperCase()} in the code now.`);
  }

  copyTile() {
    this.clip = this.tile ? structuredClone(this.tile) : null;
    if (this.clip) toast(`Tile ${this.index} copied.`);
  }

  pasteTile() {
    if (!this.clip) return;
    this.history.push(this.set);
    this.set.tiles[this.index] = { ...structuredClone(this.clip), name: this.tile?.name || '' };
    this.drawSheetTile(this.index);
    this.select(this.index);
    this.save();
  }

  clearTile() {
    if (this.index < FONT) return toast('The font tiles stay: bb_text() needs them. Paint them instead.');
    this.history.push(this.set);
    this.set.tiles[this.index] = null;
    this.drawSheet();
    this.select(this.index);
    this.save();
  }

  /** Tiles from a picture: each 8x8 cell with something in it, into empty slots (64 and up) from the selected one. */
  async importPng() {
    const file = await pickImage();
    if (!file) return;
    try {
      const img = await readImage(file);
      const found = cells(img.rgba, img.width, img.height, 8, 8);
      if (!found.length) return toast(`Nothing to import from ${file.name}.`);
      this.history.push(this.set);
      let slot = Math.max(FONT, this.index);
      let n = 0;
      for (const c of found) {
        while (slot < this.count && this.set.tiles[slot]) slot++;
        if (slot >= this.count) break;
        this.set.tiles[slot] = tileFromCell(c.rgba, this.set.colors, '');
        n++;
      }
      this.drawSheet();
      this.select(this.index);
      this.save();
      toast(`${n} tile${n === 1 ? '' : 's'} from ${file.name}${n < found.length ? ` (${found.length - n} more didn't fit)` : ''}, in the screen's colours. Name the ones the code needs.`);
    } catch (e) {
      toast(`Couldn't read ${file.name}: ${e.message}`);
    }
  }

  async exportPng() {
    const items = this.set.tiles.map((t) => (t ? { rows: t.rows, multi: t.multi, colors: this.colors(t) } : { rows: Array(8).fill('........'), multi: false, colors: { bg: this.set.colors.bg } }));
    saveBlob(await sheetPng(items, { w: 8, h: 8, perRow: 16 }), 'tiles.png');
  }

  restore(s) {
    this.set = s;
    this.drawSheet();
    this.select(this.index);
    this.save();
  }

  key(e) {
    pixelKey(this, e, {
      ctrl: { c: () => this.copyTile(), v: () => this.pasteTile() },
      keys: {
        arrowleft: () => this.select(this.index - 1),
        arrowright: () => this.select(this.index + 1),
        arrowup: () => this.select(this.index - this.across),
        arrowdown: () => this.select(this.index + this.across),
      },
    });
  }
}
