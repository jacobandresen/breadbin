// card-editor - the CARD mode: the project's game card, 64x64 pixels in any of
// the C64's 16 colours (assets/card.png, card.js). It stands for the project in Projects
// and is the game's icon. Draw it, stamp the game's sprites on it, or start
// from a square of the running game's screen or of any picture.

import { h, toast, showDialog, closeButton } from '../ui.js';
import { PaintCanvas, History, colorPicker, toolbar, shift, flipH, flipV, pickImage, saveBlob, pixelKey, thumb } from './pixels.js';
import { SIZE, CARD_COLORS, autoCard, cardOf, cardPng, cardRows, putSprite } from './assets/card.js';
import { slug } from './project.js';

/** `rows` as a canvas, `scale` screen pixels to each of the card's. */
export const cardCanvas = (rows, scale = 2) => thumb(rows, { colors: CARD_COLORS, scale, checker: false });

export class CardEditor {
  constructor(studio) {
    this.studio = studio;
    this.rows = [];
    this.history = new History();
    this.stamp = null; // the sprite the stamp puts down
    this.canvas = new PaintCanvas({
      onBegin: () => this.history.push(this.rows),
      onChange: (rows, done) => {
        this.rows = rows;
        if (done) this.save();
      },
      onPick: (v) => this.pick(v),
      onHover: (at) => (this.canvas.over = at && this.canvas.tool === 'stamp' ? { rows: this.stamped(at, Array(SIZE).fill('.'.repeat(SIZE))), colors: CARD_COLORS, alpha: 0.75 } : null),
      onStamp: (at) => this.set(this.stamped(at)),
    });
    this.canvas.value = 'e';
    const u = (this.ui = {});
    const button = (label, title, onclick) => h('button.studio-tool', { title, onclick }, label);
    u.tools = toolbar(this.canvas, () => this.marks());
    u.brush = h('select.studio-select', { 'aria-label': 'pen width', title: 'How wide the pen is', onchange: (e) => (this.canvas.brush = Number(e.target.value)) }, ...[1, 2, 3, 4, 6, 8].map((n) => h('option', { value: n }, `${n} wide`)));
    u.stamps = h('div.studio-stamps');
    u.size = h('select.studio-select', { 'aria-label': 'stamp size', title: 'How large the sprite is put down' }, ...[1, 2, 3].map((n) => h('option', { value: n }, `×${n}`)));
    u.size.value = 2;
    u.color = colorPicker(14, (c) => this.pick(c.toString(16)));
    u.clear = h('button.studio-tool', { title: 'Paint see-through (or use the right mouse button): an icon needn\'t be square', onclick: () => this.pick('.') }, 'see-through');
    u.card = h('div.studio-cardlook');
    this.el = h('div.studio-cardedit.studio-editor', { tabIndex: -1 },
      h('aside.studio-sheetbox', {}, h('div.studio-listhead', {}, 'Stamp', u.size), u.stamps,
        h('div.studio-listtools', {},
          button('▣ from the game', 'A square of the running game\'s screen, as it is now', () => this.fromGame()),
          button('⇧ PNG', 'A square of any picture, in the C64\'s colours', () => this.fromFile()),
          button('✦ make one', 'A card made of the project\'s first sprite', () => this.edit(() => this.auto())))),
      h('div.studio-canvasarea', {}, h('div.studio-canvasbar', {}, u.tools, u.brush), h('div.studio-canvasbox', {}, this.canvas.el),
        h('div.studio-canvasfoot', {}, h('div.studio-ops', {},
          h('span.studio-group', {}, button('⇋ flip', 'Mirror (H)', () => this.edit(flipH)), button('⇅ flip', 'Upside down (V)', () => this.edit(flipV))),
          h('span.studio-group', {}, ...[['←', 'left', -1, 0], ['→', 'right', 1, 0], ['↑', 'up', 0, -1], ['↓', 'down', 0, 1]].map(([l, way, dx, dy]) => button(l, `Shift ${way}`, () => this.edit((r) => shift(r, dx, dy))))),
          h('span.studio-group', {}, button('↶ undo', 'Undo (Ctrl+Z)', () => this.undo()), button('↷ redo', 'Redo (Ctrl+Y)', () => this.redo()))))),
      h('aside.studio-props', {},
        h('div.studio-field', {}, h('span', {}, 'Colour'), u.color, u.clear),
        h('div.studio-field', {}, h('span', {}, 'In Projects, and as an icon'), u.card),
        h('div.studio-field', {}, h('span', {}, 'The icon'), button('⇩ PNG, 512×512', 'The card as an icon for a desktop, a web page or a shop', () => this.savePng()))));
    this.el.addEventListener('keydown', (e) => pixelKey(this, e));
  }

  /** On a phone, one at a time: the canvas, the sprites to stamp, the rest (studio.js showPages). */
  pages() {
    return [['work', 'Draw'], ['list', 'Stamp'], ['setup', 'Colour']];
  }

  async load() {
    const { files, meta } = this.studio;
    const rows = await cardOf(files, meta.name);
    if (files !== this.studio.files) return; // (another project by now)
    this.history.clear();
    this.rows = rows;
    this.draw();
  }

  /** Shown: the sprites to stamp as they are now. */
  show() {
    const set = this.studio.asset('sprites');
    const list = (set?.sprites || []).filter((s) => s?.rows?.some((r) => /[^.]/.test(r)));
    if (!list.includes(this.stamp)) this.stamp = null;
    this.ui.stamps.replaceChildren(...list.map((s) => {
      const pic = thumb(s.rows, { multi: s.multi, colors: { bg: null, own: s.color, mc1: set.mc1, mc2: set.mc2 }, scale: 2 });
      const b = h('button.studio-stamp', { title: `Stamp ${s.name || 'this sprite'}: then click on the card`, 'aria-label': s.name || 'sprite', onclick: () => ((this.stamp = s), (this.canvas.tool = 'stamp'), this.marks(), this.studio.setPage('work')) }, pic);
      b.sprite = s;
      return b;
    }));
    this.marks();
  }

  /** Which tool is on: a sprite, or one of the toolbar's. */
  marks() {
    this.canvas.over = null;
    this.ui.tools.render();
    for (const b of this.ui.stamps.children) b.setAttribute('aria-pressed', String(this.canvas.tool === 'stamp' && b.sprite === this.stamp));
  }

  auto() {
    return autoCard(this.studio.meta.name, this.studio.asset('sprites'));
  }

  /** `rows` with the stamp's middle at `at`. */
  stamped([x, y], rows = this.rows) {
    const s = this.stamp;
    if (!s) return rows;
    const k = Number(this.ui.size.value);
    const w = s.rows[0].length * (s.multi ? 2 : 1);
    return putSprite(rows, this.studio.asset('sprites'), s, x - ((w * k) >> 1), y - ((s.rows.length * k) >> 1), k);
  }

  /** Paint with colour `v` ('.' see-through); from the stamp or the picker back to the pen. */
  pick(v) {
    this.canvas.value = v;
    if (this.canvas.tool === 'stamp' || this.canvas.tool === 'pick') this.canvas.tool = 'pen';
    this.ui.color.setValue(v === '.' ? -1 : parseInt(v, 16));
    this.ui.clear.setAttribute('aria-pressed', String(v === '.'));
    this.marks();
  }

  draw() {
    this.canvas.set(this.rows, { multi: false, colors: CARD_COLORS });
    this.look();
  }

  /** The card as Projects shows it, and as an icon in its usual sizes. */
  look() {
    this.ui.card.replaceChildren(h('span.studio-game', {}, cardCanvas(this.rows), h('b', {}, this.studio.meta.name)),
      ...[48, 32].map((px) => {
        const c = cardCanvas(this.rows, 1);
        c.style.width = `${px}px`;
        return c;
      }));
  }

  set(rows) {
    this.rows = rows;
    this.draw();
    this.save();
  }

  save() {
    this.look();
    this.studio.commit('card', cardPng(this.rows));
  }

  edit(fn) {
    this.history.push(this.rows);
    this.set(fn(this.rows));
  }

  undo() {
    const rows = this.history.undo(this.rows);
    if (rows) this.set(rows);
  }

  redo() {
    const rows = this.history.redo(this.rows);
    if (rows) this.set(rows);
  }

  async fromGame() {
    const shot = await this.studio.screenshot();
    if (!shot) return toast('Run the game first: the card is taken from its screen.');
    this.cut(shot, 64);
  }

  async fromFile() {
    const file = await pickImage();
    if (!file) return;
    try {
      const bmp = await createImageBitmap(file);
      this.cut(bmp, Math.min(bmp.width, bmp.height));
    } catch {
      toast(`Couldn't read ${file.name} as a picture.`);
    }
  }

  /** Choose a square of `picture` (`side` pixels wide to begin with): it becomes the card. */
  cut(picture, side) {
    const most = Math.min(picture.width, picture.height);
    const take = ([x, y]) => {
      const c = h('canvas', { width: SIZE, height: SIZE });
      const ctx = c.getContext('2d', { willReadFrequently: true });
      ctx.imageSmoothingEnabled = side > SIZE * 4; // (a photo is averaged; pixels stay pixels)
      ctx.imageSmoothingQuality = 'high';
      ctx.drawImage(picture, x, y, side, side, 0, 0, SIZE, SIZE);
      this.edit(() => cardRows(ctx.getImageData(0, 0, SIZE, SIZE).data));
    };
    if (most <= SIZE) return ((side = most), take([0, 0]));
    let at = [(picture.width - side) >> 1, (picture.height - side) >> 1];
    const view = h('canvas.studio-cut', { width: picture.width, height: picture.height });
    const ctx = view.getContext('2d');
    const draw = () => {
      ctx.drawImage(picture, 0, 0);
      ctx.fillStyle = 'rgb(0 0 0 / 0.6)';
      ctx.beginPath();
      ctx.rect(0, 0, view.width, view.height);
      ctx.rect(...at, side, side);
      ctx.fill('evenodd');
    };
    const move = (e) => {
      const r = view.getBoundingClientRect();
      const to = (v, whole) => Math.round(Math.max(0, Math.min(whole - side, v - side / 2)));
      at = [to(((e.clientX - r.left) / r.width) * view.width, view.width), to(((e.clientY - r.top) / r.height) * view.height, view.height)];
      draw();
    };
    view.addEventListener('pointermove', move);
    const dlg = h('dialog.sheet.studio-cutter');
    view.addEventListener('click', (e) => (move(e), take(at), dlg.close()));
    const size = h('input', { type: 'range', min: Math.min(32, most), max: most, value: side, 'aria-label': 'size of the square', oninput: (e) => {
      const old = side;
      side = Number(e.target.value);
      at = at.map((v, i) => Math.round(Math.max(0, Math.min([view.width, view.height][i] - side, v + (old - side) / 2))));
      draw();
    } });
    dlg.append(h('header.studio-picker-head', {}, h('h2', {}, 'Which square?'), closeButton(dlg)), view, h('label.studio-field', {}, h('span', {}, 'How large; click on the picture to take it'), size));
    draw();
    showDialog(dlg);
  }

  savePng() {
    cardCanvas(this.rows, 8).toBlob((blob) => saveBlob(blob, `${slug(this.studio.meta.name)}.png`), 'image/png');
  }
}
