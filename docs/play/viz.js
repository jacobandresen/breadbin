// viz - the Tunes visualisers. The effects are rendered by the Rust engine into
// a 320x200 framebuffer; this blits it with hard pixels inside a border that
// flashes on the beat, and gives the engine the C64's font (PXL 64) as 1-bit
// glyphs, its pixels whole multiples of the look's C64 pixel, as a real C64
// would put them on the screen.

import { visualiser } from './engine.js';

export const NAMES = [
  "Twister · for Censor Design & Oxyron's Comaland",
  "Filled Vectors · for Booze Design's Edge of Disgrace",
  "Char Plasma · for Crest & Oxyron's Deus Ex Machina",
];

/** The visualisers' type: the C64's. */
const FONT = '8px "PXL 64"';

/** The font at 8px, ASCII 32..127, thresholded to 8x10 masks. */
function glyphMasks() {
  const c = new OffscreenCanvas(8, 10);
  const x = c.getContext('2d', { willReadFrequently: true });
  x.font = FONT;
  const masks = new Uint8Array(96 * 80);
  for (let i = 0; i < 96; i++) {
    x.clearRect(0, 0, 8, 10);
    x.fillStyle = '#fff';
    const ch = String.fromCharCode(32 + i);
    x.fillText(ch.toUpperCase(), 0, 8); // (a C64 starts up in capitals)
    const d = x.getImageData(0, 0, 8, 10).data;
    for (let p = 0; p < 80; p++) masks[i * 80 + p] = d[p * 4 + 3] > 110 ? 1 : 0;
  }
  return masks;
}

export class Viz {
  constructor(canvas) {
    this.canvas = canvas;
    this.ctx = canvas.getContext('2d');
    this.fb = new OffscreenCanvas(320, 200);
    this.image = new ImageData(320, 200);
    this.kind = 0;
    this.title = '';
    this.rms = -1;
    this.scope = new Float32Array(1024);
    this.scope160 = new Float32Array(160);
    const glyphs = async () => {
      this.engine.font(glyphMasks());
      await document.fonts?.load(FONT);
      this.engine.font(glyphMasks());
    };
    this.ready = visualiser().then((engine) => {
      this.engine = engine;
      return glyphs();
    });
  }

  /** Feed the output audio (null when idle) and the SID registers. */
  update(analyser, regs) {
    this.regs = regs;
    this.analyser = analyser;
    if (!analyser) {
      this.rms = -1;
      this.engine?.scope(null);
      return;
    }
    analyser.getFloatTimeDomainData(this.scope);
    let sum = 0;
    for (const s of this.scope) sum += s * s;
    this.rms = Math.sqrt(sum / this.scope.length);
    // Rising zero-crossing trigger so the oscilloscope trace locks cleanly
    let start = 0;
    for (let i = 1; i < 512; i++) {
      if (this.scope[i - 1] <= 0 && this.scope[i] > 0) {
        start = i;
        break;
      }
    }
    const stride = (this.scope.length - start) / 160;
    for (let i = 0; i < 160; i++) {
      this.scope160[i] = this.scope[start + Math.floor(i * stride)] || 0;
    }
    this.engine?.scope(this.scope160);
  }

  draw(t) {
    if (!this.engine) return;
    const { pixels, border } = this.engine.frame(this.kind, t, this.rms, this.regs, this.title);
    this.image.data.set(pixels);
    this.fb.getContext('2d').putImageData(this.image, 0, 0);

    const c = this.canvas;
    const dpr = devicePixelRatio || 1;
    const [w, h] = [Math.round(c.clientWidth * dpr), Math.round(c.clientHeight * dpr)];
    if (c.width !== w || c.height !== h) [c.width, c.height] = [w, h];
    const ctx = this.ctx;
    ctx.fillStyle = `#${border.toString(16).padStart(6, '0')}`;
    ctx.fillRect(0, 0, w, h);

    let scale = Math.min(w / 320, h / 200);
    if (scale >= 1) {
      const px = (parseFloat(getComputedStyle(c).getPropertyValue('--px')) || 1) * dpr;
      scale = Math.floor(Math.min(scale, px));
    }
    if (scale <= 0) return;
    ctx.imageSmoothingEnabled = false;
    const sw = Math.round(320 * scale);
    const sh = Math.round(200 * scale);
    const ox = Math.round((w - sw) / 2);
    const oy = Math.round((h - sh) / 2);
    ctx.drawImage(this.fb, ox, oy, sw, sh);
  }

}
