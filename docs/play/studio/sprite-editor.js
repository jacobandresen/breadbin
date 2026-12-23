// sprite-editor - the SPRITES mode: paint the C64's 24x21 hardware sprites,
// hires or multicolour, or figures of several of them with a black outline
// over the colours, with a live preview at real size and an animation player
// for runs of frames. Saves to assets/sprites.json (sprites.js).
//
// Keys: 1-4 pick the colour slot, P F L R I the tools, H / V flip, arrows
// shift the image, [ ] the previous / next sprite, Ctrl+Z / Ctrl+Y undo.

import { h, toast } from '../ui.js';
import { PaintCanvas, History, colorPicker, toolbar, thumb, shift, flipH, flipV, drawRows, readImage, pickImage, sheetPng, saveBlob, pixelKey } from './pixels.js';
import { blankSprite, convert, resize, withOutline, size, height, images, parts, H } from './assets/sprites.js';
import { cells, spriteFromCell } from './assets/image.js';
import { PALETTE, COLOR_NAMES } from './assets/palette.js';
import { constName } from './codegen.js';

export class SpriteEditor {
  constructor(studio) {
    this.studio = studio;
    this.sheet = null;
    this.index = 0;
    this.history = new History();
    this.slot = '1';
    this.layer = 'rows'; // what is painted: the sprite's 'rows' or its 'outline'
    this.anim = { from: 0, to: 0, fps: 8, timer: 0, frame: 0 };

    this.canvas = new PaintCanvas({
      onBegin: () => this.history.push(this.sheet),
      onChange: (rows, done) => {
        this.sprite[this.layer] = rows;
        this.renderPreview();
        if (done) this.save();
        else this.renderItem(this.index);
      },
      onPick: (v) => this.pickSlot(v),
      onHover: (at) => (this.ui.where.textContent = at ? `x ${at[0] * (this.canvas.multi ? 2 : 1)}, y ${at[1]}` : ''),
    });

    const u = (this.ui = {});
    u.list = h('div.studio-assetitems');
    u.listTools = h('div.studio-listtools', {},
      h('span.studio-group', {},
        h('button.studio-tool', { onclick: () => this.add(), title: 'A new sprite' }, '+ new'),
        h('button.studio-tool', { onclick: () => this.duplicate(), title: 'A copy of this sprite (for the next animation frame)' }, 'copy')),
      h('span.studio-group', {},
      h('button.studio-tool', { onclick: () => this.move(-1), title: 'Move up' }, '↑'),
      h('button.studio-tool', { onclick: () => this.move(1), title: 'Move down' }, '↓'),
      h('button.studio-tool.danger', { onclick: () => this.remove(), title: 'Delete this sprite' }, '×')),
      h('span.studio-group', {},
      h('button.studio-tool', { onclick: () => this.importPng(), title: 'Sprites from a picture: one of the size of this sprite, or a sheet of them' }, '⇧ PNG'),
      h('button.studio-tool', { onclick: () => this.exportPng(), title: 'The sprites of this size as one picture, 8 to a row: edit it elsewhere and import it back' }, '⇩ PNG')));
    u.tools = toolbar(this.canvas);
    u.slots = h('div.studio-slots');
    u.ops = h('div.studio-ops', {},
      h('span.studio-group', {},
      h('button.studio-tool', { onclick: () => this.edit((r) => flipH(r)), title: 'Mirror left-right (H)' }, '⇋ flip'),
      h('button.studio-tool', { onclick: () => this.edit((r) => flipV(r)), title: 'Upside down (V)' }, '⇅ flip')),
      h('span.studio-group', {},
      h('button.studio-tool', { onclick: () => this.edit((r) => shift(r, -1, 0)), title: 'Shift left (←)' }, '←'),
      h('button.studio-tool', { onclick: () => this.edit((r) => shift(r, 1, 0)), title: 'Shift right (→)' }, '→'),
      h('button.studio-tool', { onclick: () => this.edit((r) => shift(r, 0, -1)), title: 'Shift up (↑)' }, '↑'),
      h('button.studio-tool', { onclick: () => this.edit((r) => shift(r, 0, 1)), title: 'Shift down (↓)' }, '↓'),
      h('button.studio-tool', { onclick: () => this.edit((r) => r.map((x) => '.'.repeat(x.length))), title: 'Clear' }, 'clear')),
      h('span.studio-group', {},
      h('button.studio-tool', { onclick: () => this.undo(), title: 'Undo (Ctrl+Z)' }, '↶ undo'),
      h('button.studio-tool', { onclick: () => this.redo(), title: 'Redo (Ctrl+Y)' }, '↷ redo')),
      h('span.studio-group', {},
      h('label.studio-check', {}, h('input', { type: 'checkbox', checked: true, onchange: (e) => ((this.canvas.grid = e.target.checked), this.canvas.draw()) }), ' grid'),
      h('label.studio-check', { title: 'Show the sprite before this one faintly underneath: for drawing the next frame of an animation (O)' },
        (u.onion = h('input', { type: 'checkbox', onchange: () => this.select(this.index) })), ' onion skin')));
    u.where = h('span.studio-where');
    u.name = h('input.studio-input', { type: 'text', spellcheck: false, onchange: (e) => this.rename(e.target.value) });
    u.mode = h('div.studio-seg', {},
      h('button', { onclick: () => this.setMulti(false) }, 'Hires 24×21'),
      h('button', { onclick: () => this.setMulti(true) }, 'Multicolour 12×21'));
    const sizes = (axis, word) => h('select.studio-select', { 'aria-label': `images ${word}`, onchange: (e) => this.setSize(axis, Number(e.target.value)) }, ...[1, 2, 3, 4].map((n) => h('option', { value: n }, `${n}`)));
    u.across = sizes(0, 'across');
    u.down = sizes(1, 'down');
    u.outline = h('input', { type: 'checkbox', onchange: (e) => this.change((s) => withOutline(s, e.target.checked), e.target.checked ? 'outline' : 'rows') });
    u.layer = h('div.studio-seg', {},
      h('button', { onclick: () => this.setLayer('rows') }, 'Colours'),
      h('button', { onclick: () => this.setLayer('outline') }, 'Outline'));
    u.load = h('input', { type: 'checkbox', onchange: (e) => this.setLoad(e.target.checked) });
    u.flip = h('input', { type: 'checkbox', onchange: (e) => (this.history.push(this.sheet), (this.sprite.flip = e.target.checked), this.save()) });
    u.own = colorPicker(1, (c) => this.setColor('color', c));
    u.mc1 = colorPicker(1, (c) => this.setColor('mc1', c));
    u.mc2 = colorPicker(1, (c) => this.setColor('mc2', c));
    u.const = h('code.studio-constname');
    u.preview = h('canvas.studio-preview', { width: 144, height: 84 });
    u.animFrom = h('input.studio-num', { type: 'number', min: 0, value: 0, onchange: () => this.animate() });
    u.animTo = h('input.studio-num', { type: 'number', min: 0, value: 0, onchange: () => this.animate() });
    u.animFps = h('input.studio-num', { type: 'number', min: 1, max: 50, value: 8, onchange: () => this.animate() });
    u.anim = h('canvas.studio-preview.studio-anim', { width: 144, height: 84 });

    this.el = h('div.studio-sprites.studio-editor', { tabIndex: -1 },
      h('aside.studio-assetlist', {}, h('div.studio-listhead', {}, 'Sprites', h('span.studio-count')), u.list, u.listTools),
      h('div.studio-canvasarea', {}, h('div.studio-canvasbar', {}, u.tools, u.slots, u.layer), h('div.studio-canvasbox', {}, this.canvas.el, u.where), h('div.studio-canvasfoot', {}, u.ops)),
      h('aside.studio-props', {},
        h('label.studio-field', {}, h('span', {}, 'Name'), u.name), u.const,
        h('div.studio-field', {}, h('span', {}, 'Pixels'), u.mode),
        h('div.studio-field', { title: 'A bigger figure is several sprites side by side, drawn here as one' }, h('span', {}, 'Size, in sprites'), h('div.studio-animrow', {}, u.across, ' across, ', u.down, ' down')),
        h('label.studio-check', { title: 'A second drawing over the colours, black and always hires: sharp lines over the double-wide pixels' }, u.outline, ' Black outline over it'),
        h('label.studio-check', { title: 'Not one of the 64 images the C64 shows from: kept in the program, and put into one of them by bb_spr_load(). For more pictures than 64.' }, u.load, ' Loaded while playing'),
        h('div.studio-field', {}, h('span', {}, 'Its colour'), u.own),
        h('div.studio-field.studio-mconly', {}, h('span', {}, 'Shared multicolour 2 (all sprites)'), u.mc1),
        h('div.studio-field.studio-mconly', {}, h('span', {}, 'Shared multicolour 3 (all sprites)'), u.mc2),
        h('label.studio-check', { title: 'The C64 can\'t mirror a sprite: this adds a mirrored copy for walking the other way' }, u.flip, ' Also mirrored, as ', h('code.studio-flipname')),
        h('div.studio-field', {}, h('span', {}, 'Real size, 2× and 3×'), u.preview),
        h('div.studio-field', {}, h('span', {}, 'Animation'), u.anim,
          h('div.studio-animrow', {}, 'frames ', u.animFrom, ' to ', u.animTo, ' at ', u.animFps, ' fps'))));
    this.el.addEventListener('keydown', (e) => this.key(e));
  }

  get sprite() {
    return this.sheet.sprites[this.index];
  }

  /** On a phone, one at a time: the canvas, the list, the rest (studio.js showPages). */
  pages() {
    return [['work', 'Draw'], ['list', `${this.sprite?.name || 'Sprites'} ▾`], ['setup', 'Colour']];
  }

  /** Show `sheet` (assets/sprites.json parsed). */
  load(sheet) {
    if (!sheet) return;
    const same = JSON.stringify(sheet) === JSON.stringify(this.sheet);
    this.sheet = structuredClone(sheet);
    this.sheet.sprites ??= [];
    if (!this.sheet.sprites.length) this.sheet.sprites.push(blankSprite('sprite'));
    if (!same) this.history.clear();
    this.index = Math.min(this.index, this.sheet.sprites.length - 1);
    this.renderList();
    this.select(this.index);
  }

  show() {
    requestAnimationFrame(() => this.canvas.fit());
    this.animate();
  }

  save() {
    this.studio.commit('sprites', this.sheet);
  }

  /** Draw `s`, all of it, at x, y. */
  draw(ctx, s, x, y, scale) {
    drawRows(ctx, s.rows, x, y, (s.multi ? 2 : 1) * scale, scale, this.colors(s));
    if (s.outline) drawRows(ctx, s.outline, x, y, scale, scale, OUTLINE);
  }

  colors(s = this.sprite) {
    return { bg: null, own: s.color, mc1: this.sheet.mc1 ?? 1, mc2: this.sheet.mc2 ?? 2 };
  }

  renderList() {
    this.el.querySelector('.studio-count').textContent = `${this.sheet.sprites.length}`;
    this.ui.list.replaceChildren(...this.sheet.sprites.map((s, i) => this.item(s, i)));
  }

  item(s, i) {
    const small = thumb(s.rows, { multi: s.multi, colors: this.colors(s), scale: Math.max(...size(s)) > 1 ? 1 : 2 });
    if (s.outline) drawRows(small.getContext('2d'), s.outline, 0, 0, small.width / (24 * size(s)[0]), small.height / height(s), OUTLINE);
    return h('button.studio-assetitem', { 'aria-selected': String(i === this.index), onclick: () => (this.select(i), this.studio.setPage('work')), title: s.name },
      small,
      h('span.studio-assetname', {}, s.name || `#${i}`), h('span.studio-assetidx', {}, s.flip ? `${i} ⇋` : `${i}`));
  }

  renderItem(i) {
    const old = this.ui.list.children[i];
    if (old) old.replaceWith(this.item(this.sheet.sprites[i], i));
  }

  select(i) {
    this.index = Math.max(0, Math.min(this.sheet.sprites.length - 1, i));
    const s = this.sprite;
    for (const [k, el] of [...this.ui.list.children].entries()) el.setAttribute('aria-selected', String(k === this.index));
    this.ui.list.children[this.index]?.scrollIntoView({ block: 'nearest' });
    const before = this.sheet.sprites[this.index - 1];
    if (!s.outline) this.layer = 'rows';
    const drawing = (of) => ({ rows: of.rows, multi: of.multi, colors: this.colors(of) });
    const outlined = this.layer === 'outline';
    this.canvas.under = [
      ...(this.ui.onion.checked && before ? [drawing(before)] : []),
      ...(outlined ? [{ ...drawing(s), alpha: 0.75 }] : []),
    ];
    this.canvas.over = s.outline && !outlined ? { rows: s.outline, multi: false, colors: OUTLINE, alpha: 0.75 } : null;
    this.canvas.seams = true;
    if (outlined) this.canvas.set(s.outline, { multi: false, colors: OUTLINE });
    else this.canvas.set(s.rows, { multi: s.multi, colors: this.colors() });
    [this.ui.across.value, this.ui.down.value] = size(s);
    this.ui.outline.checked = !!s.outline;
    this.ui.load.checked = !!s.load;
    this.ui.layer.hidden = !s.outline;
    for (const [k, b] of [...this.ui.layer.children].entries()) b.setAttribute('aria-pressed', String(k === (outlined ? 1 : 0)));
    this.ui.name.value = s.name;
    this.ui.flip.checked = !!s.flip;
    const cname = constName(s.load ? 'PIC' : 'SPR', s.name, new Set());
    this.ui.const.textContent = cname;
    this.el.querySelector('.studio-flipname').textContent = `${cname}_FLIP`;
    for (const [k, b] of [...this.ui.mode.children].entries()) b.setAttribute('aria-pressed', String(k === (s.multi ? 1 : 0)));
    this.el.classList.toggle('multi', !!s.multi);
    this.ui.own.setValue(s.color);
    this.ui.mc1.setValue(this.sheet.mc1 ?? 1);
    this.ui.mc2.setValue(this.sheet.mc2 ?? 2);
    if (!this.canvas.multi && /[23]/.test(this.slot)) this.slot = '1';
    this.canvas.value = this.slot;
    this.renderSlots();
    this.renderPreview();
    this.studio.showPages();
  }

  renderSlots() {
    const s = this.sprite;
    const slots = this.canvas.multi ? ['.', '1', '2', '3'] : ['.', '1'];
    const names = { '.': 'see-through', 1: `its colour (${COLOR_NAMES[s.color]})`, 2: `multicolour 2 (${COLOR_NAMES[this.sheet.mc1 ?? 1]})`, 3: `multicolour 3 (${COLOR_NAMES[this.sheet.mc2 ?? 2]})` };
    if (this.layer === 'outline') names[1] = 'black, over the colours';
    const col = { '.': null, 1: this.layer === 'outline' ? 0 : s.color, 2: this.sheet.mc1 ?? 1, 3: this.sheet.mc2 ?? 2 };
    this.ui.slots.replaceChildren(...slots.map((v, i) => h('button.studio-slot', {
      'aria-pressed': String(v === this.slot), title: `${names[v]} (${i + 1}; right button erases)`,
      style: { background: col[v] == null ? undefined : PALETTE[col[v]] }, className: `studio-slot${v === '.' ? ' clear' : ''}`,
      onclick: () => this.pickSlot(v),
    }, h('span', {}, String(i + 1)))));
  }

  pickSlot(v) {
    if (!this.canvas.multi && /[23]/.test(v)) return;
    this.slot = v;
    this.canvas.value = v;
    if (this.canvas.tool === 'pick') {
      this.canvas.tool = 'pen';
      this.ui.tools.render();
    }
    this.renderSlots();
  }

  renderPreview() {
    const s = this.sprite;
    const bg = this.studio.asset('tiles')?.colors?.bg ?? 0;
    const p = this.ui.preview;
    const ctx = p.getContext('2d');
    ctx.fillStyle = PALETTE[bg];
    ctx.fillRect(0, 0, p.width, p.height);
    let x = 4;
    const [across, down] = size(s);
    for (const scale of [1, 2, 3].filter((n) => n * down <= 4 || n === 1)) {
      this.draw(ctx, s, x, 4, scale);
      x += 24 * across * scale + 6;
    }
    p.width !== x && ((p.width = x), this.renderPreview());
  }

  /** Play frames from..to of the sheet, at fps, in the animation box. */
  animate() {
    clearInterval(this.anim.timer);
    const n = this.sheet?.sprites.length || 0;
    if (!n) return;
    const from = Math.max(0, Math.min(n - 1, Number(this.ui.animFrom.value) || 0));
    const to = Math.max(from, Math.min(n - 1, Number(this.ui.animTo.value) || from));
    const fps = Math.max(1, Math.min(50, Number(this.ui.animFps.value) || 8));
    let f = from;
    const draw = () => {
      if (!this.el.isConnected || this.el.closest('[hidden]')) return;
      const s = this.sheet.sprites[f] || this.sprite;
      const c = this.ui.anim;
      const ctx = c.getContext('2d');
      ctx.fillStyle = PALETTE[this.studio.asset('tiles')?.colors?.bg ?? 0];
      ctx.fillRect(0, 0, c.width, c.height);
      const [w, hgt] = [24 * size(s)[0], height(s)];
      const scale = Math.max(1, Math.floor(Math.min(c.width / w, c.height / hgt, 3)));
      this.draw(ctx, s, (c.width - w * scale) / 2, (c.height - hgt * scale) / 2, scale);
      f = f >= to ? from : f + 1;
    };
    draw();
    this.anim.timer = setInterval(draw, 1000 / fps);
  }

  // ── changes ───────────────────────────────────────────────────────────────

  edit(fn) {
    this.history.push(this.sheet);
    this.sprite[this.layer] = fn(this.sprite[this.layer]);
    this.canvas.set(this.sprite[this.layer]);
    this.renderItem(this.index);
    this.renderPreview();
    this.save();
  }

  rename(name) {
    this.history.push(this.sheet);
    this.sprite.name = name.trim() || `sprite ${this.index}`;
    this.renderItem(this.index);
    this.select(this.index);
    this.save();
  }

  setMulti(multi) {
    if (multi !== !!this.sprite.multi) this.change((s) => convert(s, multi));
  }

  /** The sprite becomes `fn(sprite)`, if its images still fit; then `layer` is painted. */
  change(fn, layer = this.layer) {
    const before = this.sprite;
    const undo = structuredClone(this.sheet);
    this.sheet.sprites[this.index] = fn(before);
    if (tooMany(this.sheet) && imageCount(this.sheet) > imageCount(undo)) {
      this.sheet.sprites[this.index] = before;
      this.select(this.index);
      return toast(`That is more than the ${MAX_IMAGES} sprite images the C64 has room for: tick "Loaded while playing" for pictures it need not have at once.`);
    }
    this.history.push(undo);
    this.layer = layer;
    this.renderItem(this.index);
    this.select(this.index);
    this.save();
  }

  setSize(axis, n) {
    const to = [...size(this.sprite)];
    to[axis] = n;
    this.change((s) => resize(s, ...to));
  }

  setLayer(layer) {
    this.layer = layer;
    this.select(this.index);
  }

  setLoad(on) {
    this.change(({ load: _, ...s }) => (on ? { ...s, load: true } : s));
  }

  setColor(which, c) {
    this.history.push(this.sheet);
    if (which === 'color') this.sprite.color = c;
    else this.sheet[which] = c;
    if (which === 'color') this.renderItem(this.index);
    else this.renderList();
    this.select(this.index);
    this.save();
  }

  /** A change to the list of sprites, undoable and saved: `change(list)` returns the sprite to show (none: no change). */
  sprites(change) {
    const before = structuredClone(this.sheet);
    const i = change(this.sheet.sprites);
    if (i === undefined) return;
    this.history.push(before);
    this.renderList();
    this.select(i);
    this.save();
  }

  add() {
    this.sprites((list) => {
      // like the one before it: its size, colour and layers
      const s = this.sprite;
      const blank = { ...blankSprite(`sprite ${list.length}`, s?.multi ?? true), color: s?.color ?? 1, ...(s?.load && { load: true }) };
      list.splice(this.index + 1, 0, s ? withOutline(resize(blank, ...size(s)), !!s.outline) : blank);
      if (!tooMany(this.sheet)) return this.index + 1;
      list.splice(this.index + 1, 1);
      toast(`${MAX_IMAGES} sprite images (mirrors count too) fill the C64's sprite memory: tick "Loaded while playing" for pictures it need not have at once.`);
    });
  }

  duplicate() {
    this.sprites((list) => {
      const copy = structuredClone(this.sprite);
      copy.name = nextName(copy.name, list.map((s) => s.name));
      list.splice(this.index + 1, 0, copy);
      return this.index + 1;
    });
  }

  move(d) {
    const j = this.index + d;
    if (j < 0 || j >= this.sheet.sprites.length) return;
    this.sprites((list) => (([list[this.index], list[j]] = [list[j], list[this.index]]), j));
    toast('Moved: sprite numbers changed, the SPR_ names did not.');
  }

  remove() {
    if (this.sheet.sprites.length === 1) return toast('A project keeps at least one sprite.');
    if (!confirm(`Delete the sprite ${this.sprite.name}? Code that uses its SPR_ name won't build until you change it.`)) return;
    this.sprites((list) => (list.splice(this.index, 1), this.index));
  }

  /** Sprites from a picture: each cell of the selected sprite's size with something in it, after that one and like it (loaded, outlined). */
  async importPng() {
    const file = await pickImage();
    if (!file) return;
    try {
      const img = await readImage(file);
      const like = this.sprite;
      const [cw, ch] = [24 * size(like)[0], height(like)];
      const found = cells(img.rgba, img.width, img.height, cw, ch);
      if (!found.length) return toast(`Nothing to import: ${file.name} needs to be at least ${cw}x${ch} (the selected sprite's size), with something in it.`);
      const each = parts(like).length;
      const room = like.load ? Infinity : Math.max(0, Math.floor((MAX_IMAGES - imageCount(this.sheet)) / each));
      const base = file.name.replace(/\.\w+$/, '').toLowerCase().replace(/[^a-z0-9]+/g, ' ').trim() || 'sprite';
      const added = found.slice(0, room).map((c, i) => spriteFromCell(c.rgba, { mc1: this.sheet.mc1 ?? 0, mc2: this.sheet.mc2 ?? 1 }, found.length > 1 ? `${base} ${i + 1}` : base, { size: size(like), outline: !!like.outline }))
        .map((s) => (like.load ? { ...s, load: true } : s));
      this.history.push(this.sheet);
      this.sheet.sprites.splice(this.index + 1, 0, ...added);
      this.renderList();
      this.select(this.index + 1);
      this.save();
      toast(`${added.length} sprite${added.length > 1 ? 's' : ''} from ${file.name}${found.length > room ? ` (${found.length - room} more didn't fit: ${MAX_IMAGES} images is the most)` : ''}. Colours went to the nearest the C64 has.`);
    } catch (e) {
      toast(`Couldn't read ${file.name}: ${e.message}`);
    }
  }

  async exportPng() {
    const [across, down] = size(this.sprite);
    const items = this.sheet.sprites.filter((s) => String(size(s)) === String([across, down])).map((s) => ({ rows: s.rows, multi: s.multi, colors: this.colors(s), outline: s.outline }));
    saveBlob(await sheetPng(items, { w: 24 * across, h: H * down, perRow: 8 }), 'sprites.png');
  }

  undo() {
    const s = this.history.undo(this.sheet);
    if (s) this.restore(s);
  }

  redo() {
    const s = this.history.redo(this.sheet);
    if (s) this.restore(s);
  }

  restore(s) {
    this.sheet = s;
    this.renderList();
    this.select(Math.min(this.index, s.sprites.length - 1));
    this.save();
  }

  key(e) {
    pixelKey(this, e, {
      keys: {
        arrowleft: () => this.edit((r) => shift(r, -1, 0)),
        arrowright: () => this.edit((r) => shift(r, 1, 0)),
        arrowup: () => this.edit((r) => shift(r, 0, -1)),
        arrowdown: () => this.edit((r) => shift(r, 0, 1)),
        '[': () => this.select(this.index - 1),
        ']': () => this.select(this.index + 1),
        o: () => ((this.ui.onion.checked = !this.ui.onion.checked), this.select(this.index)),
      },
    });
  }
}

/** The most sprite images the runtime has room for: 64 x 64 bytes at $D000 (bb.h). */
const MAX_IMAGES = 64;
/** The images a sheet makes: each sprite's, and its mirror's when "flip" is ticked. */
const imageCount = (sheet) => images(sheet).length;
const tooMany = (sheet) => imageCount(sheet) > MAX_IMAGES;
/** The outline layer's colour. */
const OUTLINE = { bg: null, own: 0 };

/** "walk 1" -> "walk 2", "hero" -> "hero 2", avoiding `taken`. */
export function nextName(name, taken) {
  const m = /^(.*?)(\d+)$/.exec(name || '');
  let base = m ? m[1] : `${name} `;
  let n = m ? Number(m[2]) + 1 : 2;
  if (!m && base === ' ') base = 'sprite ';
  while (taken.includes(`${base}${n}`)) n++;
  return `${base}${n}`;
}

