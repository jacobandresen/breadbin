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

/** Demo mode's kind, and its scenes (crates/breadbin/src/viz/demo.rs), each for the demo it salutes. */
export const DEMO = 100;
export const SCENES = [
  "Raster bars & DYCP · for Performers' Next Level",
  "Starfield & logo swing · for Elysium's The Lab",
  "Rotozoomer · for Oxyron's Coma Light 13",
  "Tunnel · for Booze Design's Edge of Disgrace",
  "Kefrens bars · for Bonzai & Pretzel Logic's Mojo",
  "Twister · for Censor Design & Oxyron's Comaland",
  "Filled vectors · for Booze Design's Edge of Disgrace",
  "Char plasma · for Crest & Oxyron's Deus Ex Machina",
  "Glenz vector · for Fairlight's 13:37",
  "Dot sphere · for Fairlight & Genesis Project's The Hat",
  "Metaballs · for Censor Design's The Violators",
  "Toaster fire · for Breadbin of Horror (Pretzel Logic & friends)",
  "Tech-tech logo · for Booze Design's Codeboys & Endians",
  'Vector bobs · a scene staple since the 80s',
  'End part · robotic AI mainframe & credits roll',
  'Zoner3d · the portrait turned meme gif',
  'Unicorn sled · the servers ride in style',
  "Voxel landscape · for Future Crew's Second Reality",
  'Orange juice · pixels sharpening on the beat',
  'Beer · the answer, bubbles and all',
  'VS Code to 1985 · the editor warps back',
  'Coordinates · globe, Web Mercator, Utah teapot, home to Copenhagen',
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
      return;
    }
    analyser.getFloatTimeDomainData(this.scope);
    let sum = 0;
    for (const s of this.scope) sum += s * s;
    this.rms = Math.sqrt(sum / this.scope.length);
  }

  draw(t) {
    if (!this.engine) return;
    const { pixels, border } = this.engine.frame(this.kind, t, this.rms, this.regs, this.kind === DEMO ? this.demoText || this.title : this.title);
    this.image.data.set(pixels);
    this.fb.getContext('2d').putImageData(this.image, 0, 0);

    const c = this.canvas;
    const dpr = devicePixelRatio || 1;
    const [w, h] = [Math.round(c.clientWidth * dpr), Math.round(c.clientHeight * dpr)];
    if (c.width !== w || c.height !== h) [c.width, c.height] = [w, h];
    const ctx = this.ctx;
    ctx.fillStyle = `#${border.toString(16).padStart(6, '0')}`;
    ctx.fillRect(0, 0, w, h);
    // (no margin: what the screen leaves is the border)
    let scale = Math.min(w / 320, h / 200);
    if (scale >= 1) {
      // whole screen pixels to a C64 pixel, as big as the look's own where they fit
      const px = (parseFloat(getComputedStyle(c).getPropertyValue('--px')) || 1) * dpr;
      // (the demo: as big as whole pixels fit, or the whole width on a small screen,
      // where whole pixels would leave much of it empty)
      scale = this.kind === DEMO ? (Math.floor(scale) / scale > 0.85 ? Math.floor(scale) : scale) : Math.floor(Math.min(scale, px));
    }
    if (scale <= 0) return;
    ctx.imageSmoothingEnabled = false;
    ctx.drawImage(this.fb, Math.round((w - 320 * scale) / 2), Math.round((h - 200 * scale) / 2), 320 * scale, 200 * scale);
  }

}
