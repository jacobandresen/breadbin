//! The Tunes visualisers: three classic demo effects drawn into a real 320x200
//! framebuffer in the Pepto palette, each a homage to a top demo. The host
//! scales it up with hard pixels inside a border that flashes on the beat
//! (`border`), and supplies the font once as 1-bit glyph masks (`set_font`).

use std::f64::consts::PI;

mod demo;

pub const W: usize = 320;
pub const H: usize = 200;
/// Full CRT raster border height: 20 top lines + 200 screen-aligned lines + 20 bottom lines.
pub const BORDER_TOP: usize = 20;
pub const BORDER_BOT: usize = 20;
pub const BORDER_H: usize = BORDER_TOP + H + BORDER_BOT;
/// Height of the C64 $D011 open-border sprite/scroller strips above and below the 320×200 bitmap.
pub const OPEN_H: usize = 16;
/// Live audio oscilloscope buffer length (downsampled from Web Audio AnalyserNode).
pub const SCOPE_N: usize = 160;

/// The Pepto VIC-II palette as RGBA bytes read little-endian (0xAABBGGRR).
const PEPTO: [u32; 16] = {
    const RGB: [u32; 16] = [
        0x000000, 0xFFFFFF, 0x883932, 0x67B6BD, 0x8B3F96, 0x55A049, 0x40318D, 0xBFCE72, 0x8B5429, 0x574200, 0xB86962, 0x505050,
        0x787878, 0x94E089, 0x7869C4, 0x9F9F9F,
    ];
    let mut out = [0; 16];
    let mut i = 0;
    while i < 16 {
        let c = RGB[i];
        out[i] = 0xff00_0000 | ((c & 0xff) << 16) | (c & 0xff00) | ((c >> 16) & 0xff);
        i += 1;
    }
    out
};

// Luma ramps (dark -> light) built from palette indices, as C64 coders did.
const RAMP_BLUE: &[u8] = &[0, 6, 11, 4, 14, 3, 13, 1];
const RAMP_RED: &[u8] = &[0, 9, 2, 8, 10, 15, 7, 1];
const RAMP_GREEN: &[u8] = &[0, 11, 5, 12, 13, 1];
const RAMP_GREY: &[u8] = &[0, 11, 12, 15, 1];
const RAMP_FIRE: &[u8] = &[0, 9, 2, 8, 10, 7, 1];
const RAMP_CYAN: &[u8] = &[0, 6, 14, 3, 13, 1];
const RAMP_PURPLE: &[u8] = &[0, 6, 4, 10, 15, 1];

/// 4×4 ordered Bayer dither matrix (0..16), for silky 16-colour C64 gradients.
const BAYER: [u8; 16] = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];

fn ramp_index(r: &[u8], v: f64) -> u8 {
    r[(v.clamp(0.0, 0.999) * r.len() as f64) as usize]
}
fn ramp(r: &[u8], v: f64) -> u32 {
    PEPTO[ramp_index(r, v) as usize]
}
/// Ordered 4×4 Bayer-dithered sample along a palette ramp: makes 6-colour
/// C64 ramps read like smooth continuous shading without banding.
fn ramp_dither(r: &[u8], v: f64, x: usize, y: usize) -> u32 {
    let scaled = v.clamp(0.0, 0.9999) * (r.len() - 1) as f64;
    let lo = scaled as usize;
    let hi = (lo + 1).min(r.len() - 1);
    let pick = if (BAYER[(y & 3) * 4 + (x & 3)] as f64) < scaled.fract() * 16.0 { hi } else { lo };
    PEPTO[r[pick] as usize]
}

/// A visible triangle for the filled/Gouraud vector showoff:
/// (average depth, projected corners, per-vertex intensities, flat face intensity).
type Face = (f64, [(f64, f64); 3], [f64; 3], f64);

const GREETINGS: &str = "GREETINGS TO AKLT * KODEKUNSTNER * ";

/// Glyph cells: 8 wide, 10 tall, baseline at row 8; ASCII 32..127.
const GW: usize = 8;
const GH: usize = 10;

pub struct Viz {
    pub fb: Vec<u32>,
    /// Per-scanline $D020 raster border colours (20 top + 200 screen + 20 bottom, RGBA).
    pub border_lines: Vec<u32>,
    /// Open top/bottom border overlays ($D011 RSEL trick, 320×16 RGBA; 0 = transparent).
    pub open_top: Vec<u32>,
    pub open_bot: Vec<u32>,
    font: Vec<u8>,
    /// Live triggered audio waveform (-1..1) fed from the Web Audio analyser.
    scope: [f32; SCOPE_N],
    has_scope: bool,
    playing: bool,
    level: f64,
    avg: f64,
    beat: f64,
    last_beat: f64,
    voices: [f64; 3],
    gates: [bool; 3],
    /// Per-voice normalized log-pitch (0..1), previous 16-bit SID frequency,
    /// pulse width (0..1) and waveform control byte ($D400..$D414).
    voice_freq: [f64; 3],
    prev_freq: [u16; 3],
    voice_pw: [f64; 3],
    voice_wave: [u8; 3],
    /// SID 11-bit filter cutoff (0..1) and 4-bit resonance (0..1).
    filter: f64,
    resonance: f64,
    /// Separated percussion & tonal energy envelopes (0..1).
    kick: f64,
    snare: f64,
    bass: f64,
    lead: f64,
    last_t: f64,
    /// voices whose gate rose this frame (bits 0..2), for the demo's tempo;
    /// drums: those of them playing noise, how SID tunes play their drums;
    /// pitch_hits: gated voices whose pitch jumped (arpeggios / legato notes).
    onsets: u8,
    drums: u8,
    pitch_hits: u8,
    demo_state: demo::Demo,
}

impl Default for Viz {
    fn default() -> Self {
        Viz {
            fb: vec![PEPTO[0]; W * H],
            border_lines: vec![PEPTO[0]; BORDER_H],
            open_top: vec![0; W * OPEN_H],
            open_bot: vec![0; W * OPEN_H],
            font: vec![0; 96 * GW * GH],
            scope: [0.0; SCOPE_N],
            has_scope: false,
            playing: false,
            level: 0.0,
            avg: 0.0,
            beat: 0.0,
            last_beat: 0.0,
            voices: [0.0; 3],
            gates: [false; 3],
            voice_freq: [0.3, 0.5, 0.7],
            prev_freq: [0; 3],
            voice_pw: [0.5; 3],
            voice_wave: [0; 3],
            filter: 0.5,
            resonance: 0.0,
            kick: 0.0,
            snare: 0.0,
            bass: 0.0,
            lead: 0.0,
            last_t: 0.0,
            onsets: 0,
            drums: 0,
            pitch_hits: 0,
            demo_state: demo::Demo::default(),
        }
    }
}

impl Viz {
    /// 96 glyphs (ASCII 32..127) of 8x10 bytes, nonzero = ink.
    pub fn set_font(&mut self, masks: &[u8]) {
        let n = masks.len().min(self.font.len());
        self.font[..n].copy_from_slice(&masks[..n]);
    }

    /// Feed a triggered live audio waveform (-1..1) for oscilloscope & water effects.
    pub fn set_scope(&mut self, samples: &[f32]) {
        if samples.is_empty() {
            self.has_scope = false;
            self.scope.fill(0.0);
            return;
        }
        let n = samples.len().min(SCOPE_N);
        self.scope[..n].copy_from_slice(&samples[..n]);
        if n < SCOPE_N {
            self.scope[n..].fill(0.0);
        }
        self.has_scope = true;
    }

    /// Sample the live audio waveform at normalized position `u` (0..1), falling back
    /// to a SID-synthesized 3-voice waveform when running headless without Web Audio.
    pub(super) fn scope_at(&self, u: f64, t: f64) -> f64 {
        if self.has_scope {
            let pos = u.clamp(0.0, 0.9999) * (SCOPE_N - 1) as f64;
            let i = pos as usize;
            let f = pos.fract();
            let a = self.scope[i] as f64;
            let b = self.scope[(i + 1).min(SCOPE_N - 1)] as f64;
            return (a + (b - a) * f).clamp(-1.0, 1.0);
        }
        // Synthesize a realistic 3-voice SID wave from frequency, pulse width & waveform bits
        let mut sum = 0.0;
        let mut weight = 0.0;
        for v in 0..3 {
            let amp = self.voices[v] * 0.75 + if self.gates[v] { 0.15 } else { 0.0 };
            if amp < 0.02 {
                continue;
            }
            let cycles = 1.5 + self.voice_freq[v] * 6.5;
            let ph = (u * cycles + t * (2.2 + v as f64 * 1.1) * (0.5 + self.voice_freq[v])).rem_euclid(1.0);
            let ctrl = self.voice_wave[v];
            let s = if ctrl & 0x80 != 0 {
                // SID LFSR noise grit
                let h = ((u * 80.0 + t * 120.0) as u64).wrapping_mul(6364136223846793005);
                ((h >> 33) as f64 / (u32::MAX as f64)) * 2.0 - 1.0
            } else if ctrl & 0x40 != 0 {
                // Pulse with real $D402/$D403 duty cycle
                if ph < self.voice_pw[v].clamp(0.12, 0.88) { 0.85 } else { -0.85 }
            } else if ctrl & 0x20 != 0 {
                // Sawtooth
                ph * 2.0 - 1.0
            } else {
                // Triangle / sine
                1.0 - 4.0 * (ph - 0.5).abs()
            };
            sum += s * amp;
            weight += amp;
        }
        if weight > 0.01 {
            (sum / weight.max(1.0) * (0.45 + self.level * 0.65)).clamp(-1.0, 1.0)
        } else {
            ((u * 4.0 * PI + t * 5.0).sin() * self.level * 0.5).clamp(-1.0, 1.0)
        }
    }

    /// Feed one video frame: `rms` of the output audio (None when idle) and the
    /// SID register snapshot ($D400..$D418).
    pub fn update(&mut self, rms: Option<f64>, regs: &[u8], t: f64) {
        let dt = (t - self.last_t).clamp(0.0, 0.1);
        self.last_t = t;
        self.playing = rms.is_some();
        let Some(rms) = rms else {
            self.level *= 0.9;
            self.kick *= 0.85;
            self.snare *= 0.85;
            self.bass *= 0.9;
            self.lead *= 0.9;
            return;
        };
        let prev_level = self.level;
        self.level = (rms / 0.27).min(1.0);
        self.avg = self.avg * 0.95 + self.level * 0.05;
        if self.level > self.avg * 1.28 && self.level > 0.06 && t - self.last_beat > 0.20 {
            self.beat = 1.0;
            self.last_beat = t;
        }
        self.beat *= (-dt * 6.0).exp();
        self.kick *= (-dt * 8.5).exp();
        self.snare *= (-dt * 11.5).exp();
        self.bass *= (-dt * 5.0).exp();
        self.lead *= (-dt * 5.5).exp();

        // per-voice envelopes, 16-bit pitch, pulse width, drums and arpeggio hits
        self.onsets = 0;
        self.drums = 0;
        self.pitch_hits = 0;
        for v in 0..3 {
            let b = v * 7;
            let lo = regs.get(b).copied().unwrap_or(0) as u16;
            let hi = regs.get(b + 1).copied().unwrap_or(0) as u16;
            let freq = lo | (hi << 8);
            let pw_lo = regs.get(b + 2).copied().unwrap_or(0) as u16;
            let pw_hi = (regs.get(b + 3).copied().unwrap_or(0) & 0x0f) as u16;
            let pw = (pw_lo | (pw_hi << 8)) as f64 / 4095.0;
            let ctrl = regs.get(b + 4).copied().unwrap_or(0);
            let gate = ctrl & 1 != 0;
            let noise = ctrl & 0x80 != 0;
            let prev_noise = self.voice_wave[v] & 0x80 != 0;
            let norm_f = if freq > 0 { (((freq as f64).ln() - 6.0) / 5.0).clamp(0.0, 1.0) } else { self.voice_freq[v] };
            self.voice_freq[v] = self.voice_freq[v] * 0.65 + norm_f * 0.35;
            self.voice_pw[v] = self.voice_pw[v] * 0.7 + pw * 0.3;

            let mut hit = false;
            if gate && !self.gates[v] {
                self.voices[v] = 1.0;
                self.onsets |= 1 << v;
                hit = true;
                if noise {
                    self.drums |= 1 << v;
                    if freq < 0x1a00 {
                        self.kick = 1.0;
                    } else {
                        self.snare = 1.0;
                    }
                } else if freq > 0 && freq < 0x1300 {
                    // low bass note onset
                    self.bass = 1.0;
                    if self.level > prev_level * 1.15 && self.level > 0.15 {
                        self.kick = self.kick.max(0.75);
                    }
                } else if freq >= 0x1300 {
                    self.lead = 1.0;
                }
            } else if gate && self.prev_freq[v] > 0 && freq > 0 {
                // C64 hard-kick signature: 1-frame noise burst dropping straight into triangle/pulse
                if prev_noise && !noise && freq < self.prev_freq[v] {
                    self.kick = 1.0;
                    self.drums |= 1 << v;
                }
                // legato note change or arpeggio jump while gate stays high
                let diff = (freq as i32 - self.prev_freq[v] as i32).abs();
                if diff > (self.prev_freq[v] as i32 / 14).max(48) {
                    self.pitch_hits |= 1 << v;
                    self.voices[v] = self.voices[v].max(0.78);
                    hit = true;
                    if freq < 0x1300 {
                        self.bass = self.bass.max(0.75);
                    } else {
                        self.lead = self.lead.max(0.85);
                    }
                }
            }
            if gate && !noise {
                if freq > 0 && freq < 0x1300 {
                    self.bass = self.bass.max(self.voices[v] * 0.8);
                } else if freq >= 0x1300 {
                    self.lead = self.lead.max(self.voices[v] * 0.8);
                }
            }
            if !hit {
                let floor = if gate { (regs.get(b + 6).copied().unwrap_or(0) >> 4) as f64 / 15.0 * 0.6 } else { 0.0 };
                self.voices[v] = (self.voices[v] * (-dt * 4.0).exp()).max(floor);
            }
            self.gates[v] = gate;
            self.prev_freq[v] = freq;
            self.voice_wave[v] = ctrl;
        }
        // SID 11-bit filter cutoff ($D415/$D416) & resonance/routing ($D417/$D418)
        let fc_lo = (regs.get(21).copied().unwrap_or(0) & 7) as u16;
        let fc_hi = regs.get(22).copied().unwrap_or(0) as u16;
        let fc = (fc_lo | (fc_hi << 3)) as f64 / 2047.0;
        let res_filt = regs.get(23).copied().unwrap_or(0);
        let mode_vol = regs.get(24).copied().unwrap_or(0);
        let filt_on = (res_filt & 7) != 0 && (mode_vol & 0x70) != 0;
        let target_fc = if filt_on { fc } else { 0.5 + self.level * 0.35 };
        let target_res = if filt_on { ((res_filt >> 4) & 0x0f) as f64 / 15.0 } else { 0.0 };
        self.filter = self.filter * 0.82 + target_fc * 0.18;
        self.resonance = self.resonance * 0.85 + target_res * 0.15;
        // RMS punch fallback for tunes without explicit noise-drum flags
        if self.level > self.avg * 1.45 && self.level > 0.2 && self.kick < 0.3 {
            self.kick = self.kick.max(0.8);
        }
    }

    /// Render effect `kind` (or the READY screen when idle).
    pub fn draw(&mut self, kind: u32, title: &str, t: f64) {
        self.open_top.fill(0);
        self.open_bot.fill(0);
        if !self.playing {
            self.ready_screen(t);
            self.border_lines.fill(PEPTO[0]);
        } else {
            match kind {
                100 => self.demo(title, t),
                0 => {
                    self.twister(title, t);
                    self.fill_solid_border();
                }
                1 => {
                    self.vectors(t);
                    self.fill_solid_border();
                }
                _ => {
                    self.plasma(title, t);
                    self.fill_solid_border();
                }
            }
        }
    }

    fn fill_solid_border(&mut self) {
        let c = PEPTO[ramp_index(RAMP_RED, 0.55 + self.beat * 0.45) as usize];
        self.border_lines.fill(c);
    }

    /// The border colour for this frame, as 0xRRGGBB.
    pub fn border(&self) -> u32 {
        if let Some(c) = self.demo_border() {
            return ((c & 0xff) << 16) | (c & 0xff00) | ((c >> 16) & 0xff);
        }
        // warm: a red ramp flashing on the beat, brown at rest
        let c = if self.playing { PEPTO[ramp_index(RAMP_RED, 0.55 + self.beat * 0.45) as usize] } else { PEPTO[0] };
        ((c & 0xff) << 16) | (c & 0xff00) | ((c >> 16) & 0xff)
    }

    // ── primitives ──────────────────────────────────────────────────────────

    fn row(&mut self, y: i32, c: u32) {
        if (0..H as i32).contains(&y) {
            let y = y as usize;
            self.fb[y * W..y * W + W].fill(c);
        }
    }

    /// Fill scanline `y` with a Bayer-dithered sample along ramp `r` at brightness `v`.
    fn row_dither(&mut self, y: i32, r: &[u8], v: f64) {
        if !(0..H as i32).contains(&y) {
            return;
        }
        let yu = y as usize;
        let scaled = v.clamp(0.0, 0.9999) * (r.len() - 1) as f64;
        let lo = PEPTO[r[scaled as usize] as usize];
        let hi = PEPTO[r[(scaled as usize + 1).min(r.len() - 1)] as usize];
        let thresh = scaled.fract() * 16.0;
        let brow = (yu & 3) * 4;
        let pat = [0, 1, 2, 3].map(|x| if (BAYER[brow + x] as f64) < thresh { hi } else { lo });
        let row = &mut self.fb[yu * W..yu * W + W];
        for (x, px) in row.iter_mut().enumerate() {
            *px = pat[x & 3];
        }
    }

    fn span(&mut self, y: i32, x0: f64, x1: f64, c: u32) {
        if !(0..H as i32).contains(&y) {
            return;
        }
        let (a, b) = (x0.round().max(0.0) as usize, (x1.round() as usize).min(W));
        if a < b {
            let y = y as usize;
            self.fb[y * W + a..y * W + b].fill(c);
        }
    }

    /// Horizontal span filled with ordered 4×4 Bayer dithering along ramp `r`.
    fn span_dither(&mut self, y: i32, x0: f64, x1: f64, r: &[u8], v: f64) {
        if !(0..H as i32).contains(&y) {
            return;
        }
        let (a, b) = (x0.round().max(0.0) as usize, (x1.round() as usize).min(W));
        if a >= b {
            return;
        }
        let yu = y as usize;
        let scaled = v.clamp(0.0, 0.9999) * (r.len() - 1) as f64;
        let lo = PEPTO[r[scaled as usize] as usize];
        let hi = PEPTO[r[(scaled as usize + 1).min(r.len() - 1)] as usize];
        let thresh = scaled.fract() * 16.0;
        let brow = (yu & 3) * 4;
        let pat = [0, 1, 2, 3].map(|x| if (BAYER[brow + x] as f64) < thresh { hi } else { lo });
        let row = &mut self.fb[yu * W..yu * W + W];
        for x in a..b {
            row[x] = pat[x & 3];
        }
    }

    /// 8×10 text with a crisp 1px dark drop-shadow for instant readability over busy art.
    fn text_shadow(&mut self, x: f64, base_y: f64, s: &str, color: impl Fn(f64) -> u32) {
        self.text(x + 1.0, base_y + 1.0, s, |_| PEPTO[0]);
        self.text(x, base_y, s, color);
    }

    fn text(&mut self, x: f64, base_y: f64, s: &str, color: impl Fn(f64) -> u32) {
        let (mut x, top) = (x.round() as i32, base_y.round() as i32 - 8);
        for ch in s.chars() {
            let code = ch as usize;
            if (33..128).contains(&code) && x > -(GW as i32) && x < W as i32 {
                let c = color(x as f64);
                let g = &self.font[(code - 32) * GW * GH..][..GW * GH];
                for gy in 0..GH {
                    let y = top + gy as i32;
                    for gx in 0..GW {
                        let px = x + gx as i32;
                        if g[gy * GW + gx] != 0 && (0..H as i32).contains(&y) && (0..W as i32).contains(&px) {
                            self.fb[y as usize * W + px as usize] = c;
                        }
                    }
                }
            }
            x += GW as i32;
        }
    }

    /// Plot a pixel into the $D011 open top or bottom border strip (320×16).
    fn open_pixel(&mut self, bot: bool, x: i32, y: i32, c: u32) {
        if (0..W as i32).contains(&x) && (0..OPEN_H as i32).contains(&y) {
            let buf = if bot { &mut self.open_bot } else { &mut self.open_top };
            buf[y as usize * W + x as usize] = c;
        }
    }

    /// Draw crisp outlined 8×10 text directly inside the $D011 open border strip,
    /// clipped cleanly to `clip = (min_x, max_x)` so it never collides with edge meters.
    fn open_text(&mut self, bot: bool, x: f64, top_y: i32, clip: (i32, i32), s: &str, color: impl Fn(f64, usize) -> u32) {
        let mut x0 = x.round() as i32;
        let (min_x, max_x) = clip;
        let font = &self.font;
        let buf = if bot { &mut self.open_bot } else { &mut self.open_top };
        let put = |buf: &mut [u32], px: i32, py: i32, c: u32| {
            if px >= min_x && px < max_x && (0..W as i32).contains(&px) && (0..OPEN_H as i32).contains(&py) {
                buf[py as usize * W + px as usize] = c;
            }
        };
        for ch in s.chars() {
            let code = ch.to_ascii_uppercase() as usize;
            if (33..128).contains(&code) && x0 > -(GW as i32) && x0 < W as i32 {
                let g = &font[(code - 32) * GW * GH..][..GW * GH];
                for gy in 0..GH {
                    let y = top_y + gy as i32;
                    for gx in 0..GW {
                        if g[gy * GW + gx] == 0 {
                            continue;
                        }
                        let px = x0 + gx as i32;
                        for &(ox, oy) in &[(1, 1), (-1, 0), (1, 0), (0, -1), (0, 1)] {
                            put(buf, px + ox, y + oy, PEPTO[0]);
                        }
                    }
                }
                for gy in 0..GH {
                    let y = top_y + gy as i32;
                    let c = color(x0 as f64, gy);
                    for gx in 0..GW {
                        if g[gy * GW + gx] != 0 {
                            put(buf, x0 + gx as i32, y, c);
                        }
                    }
                }
            }
            x0 += GW as i32;
        }
    }

    /// Draw a glowing live audio oscilloscope ribbon across the screen (`W` pixels wide).
    fn draw_scope_ribbon(&mut self, cy: f64, amp: f64, r: &[u8], t: f64) {
        let mut prev_y: Option<i32> = None;
        let boost = 0.72 + self.beat * 0.25 + self.kick * 0.2;
        for x in 0..W {
            let u = x as f64 / (W - 1) as f64;
            let s = self.scope_at(u, t);
            let y = (cy - s * amp).round() as i32;
            let y0 = prev_y.unwrap_or(y).min(y);
            let y1 = prev_y.unwrap_or(y).max(y);
            // outer glow halo
            let halo = ramp(r, (0.42 + s.abs() * 0.3).min(0.85));
            let core = ramp(r, (0.78 + s.abs() * 0.22 * boost).min(0.99));
            for yy in (y0 - 1)..=(y1 + 1) {
                if (0..H as i32).contains(&yy) {
                    self.fb[yy as usize * W + x] = halo;
                }
            }
            for yy in y0..=y1 {
                if (0..H as i32).contains(&yy) {
                    self.fb[yy as usize * W + x] = if s.abs() > 0.55 { PEPTO[1] } else { core };
                }
            }
            prev_y = Some(y);
        }
    }

    /// Draw a glowing X-Y Lissajous phase oscilloscope using quadrature taps of the audio waveform.
    fn draw_lissajous(&mut self, cx: f64, cy: f64, rx: f64, ry: f64, r: &[u8], t: f64) {
        const STEPS: usize = 96;
        let mut prev: Option<(i32, i32)> = None;
        for i in 0..=STEPS {
            let u = i as f64 / STEPS as f64;
            let sx = self.scope_at(u, t);
            let sy = self.scope_at((u + 0.25).rem_euclid(1.0), t);
            // blend gentle circular orbit so quiet passages still read as a glowing CRT ring
            let ang = u * 2.0 * PI + t * 2.4;
            let px = (cx + (sx * 0.85 + ang.cos() * 0.22) * rx).round() as i32;
            let py = (cy + (sy * 0.85 + ang.sin() * 0.22) * ry).round() as i32;
            let c = ramp(r, (0.55 + (sx * sx + sy * sy).sqrt() * 0.45).min(0.99));
            if let Some((x0, y0)) = prev {
                let steps = (px - x0).abs().max((py - y0).abs()).max(1);
                for k in 0..=steps {
                    let x = x0 + (px - x0) * k / steps;
                    let y = y0 + (py - y0) * k / steps;
                    if (0..W as i32).contains(&x) && (0..H as i32).contains(&y) {
                        self.fb[y as usize * W + x as usize] = c;
                    }
                }
            }
            prev = Some((px, py));
        }
    }

    /// Filled triangle with true per-vertex Gouraud shading (linearly interpolated
    /// intensity across every pixel) and ordered 4×4 Bayer dithering. When `split_x`
    /// is `Some(sx)`, pixels left of `sx` show `flat_lit` and pixels right of `sx`
    /// show smooth Gouraud shading for a live side-by-side comparison wipe!
    fn triangle_gouraud(&mut self, p: [(f64, f64); 3], lits: [f64; 3], flat_lit: f64, split_x: Option<f64>, r: &[u8]) {
        let area = (p[1].0 - p[0].0) * (p[2].1 - p[0].1) - (p[1].1 - p[0].1) * (p[2].0 - p[0].0);
        if area.abs() < 1e-4 {
            return;
        }
        let inv = 1.0 / area;
        let min_x = p[0].0.min(p[1].0).min(p[2].0).floor().max(0.0) as usize;
        let max_x = p[0].0.max(p[1].0).max(p[2].0).ceil().min(W as f64 - 1.0) as usize;
        let min_y = p[0].1.min(p[1].1).min(p[2].1).floor().max(0.0) as usize;
        let max_y = p[0].1.max(p[1].1).max(p[2].1).ceil().min(H as f64 - 1.0) as usize;
        for py in min_y..=max_y {
            let fy = py as f64 + 0.5;
            for px in min_x..=max_x {
                let fx = px as f64 + 0.5;
                let w0 = ((p[1].0 - fx) * (p[2].1 - fy) - (p[1].1 - fy) * (p[2].0 - fx)) * inv;
                let w1 = ((p[2].0 - fx) * (p[0].1 - fy) - (p[2].1 - fy) * (p[0].0 - fx)) * inv;
                let w2 = 1.0 - w0 - w1;
                if w0 < -1e-4 || w1 < -1e-4 || w2 < -1e-4 {
                    continue;
                }
                let lit = if let Some(sx) = split_x {
                    if (fx - sx).abs() < 1.1 {
                        self.fb[py * W + px] = PEPTO[1];
                        continue;
                    }
                    if fx < sx {
                        flat_lit
                    } else {
                        w0 * lits[0] + w1 * lits[1] + w2 * lits[2]
                    }
                } else {
                    w0 * lits[0] + w1 * lits[1] + w2 * lits[2]
                };
                self.fb[py * W + px] = ramp_dither(r, lit.clamp(0.04, 0.999), px, py);
            }
        }
    }

    // ── idle: the toaster warming up ────────────────────────────────────────

    fn ready_screen(&mut self, t: f64) {
        self.fb.fill(PEPTO[0]);
        // three heating coils glowing under the text: wavy elements that warm
        // from red through light red to orange, each a beat behind the one above
        for (k, base) in [138.0, 156.0, 174.0].into_iter().enumerate() {
            let heat = 0.5 + 0.5 * (t * 1.3 - k as f64 * 0.9).sin();
            let c = if heat > 0.66 { PEPTO[8] } else if heat > 0.33 { PEPTO[10] } else { PEPTO[2] };
            for x in (16..W as i32 - 16).step_by(2) {
                let y = base + ((x as f64) * 0.09 + t * 1.8 + k as f64).sin() * 3.0;
                for dy in 0..3 {
                    self.span(y as i32 + dy, x as f64, x as f64 + 2.0, c);
                }
            }
        }
        let lines = [("breadbin sid player", PEPTO[7]), ("", 0), ("pick a tune, or press radio", PEPTO[15]), ("the chip is warming up", PEPTO[12])];
        for (i, (l, c)) in lines.iter().enumerate() {
            let x = (W as f64 - l.len() as f64 * GW as f64) / 2.0;
            self.text(x, 40.0 + i as f64 * 12.0, l, |_| *c);
        }
        if (t * 1.6) as i64 % 2 == 0 {
            let y0 = 40 + lines.len() as i32 * 12;
            for y in y0..y0 + 8 {
                self.span(y, W as f64 / 2.0 - 4.0, W as f64 / 2.0 + 4.0, PEPTO[8]);
            }
        }
    }

    // ── 1. Twister, for Censor Design & Oxyron's Comaland ───────────────────

    fn twister(&mut self, title: &str, t: f64) {
        let (level, beat, kick, voices, freqs, filter) = (self.level, self.beat, self.kick, self.voices, self.voice_freq, self.filter);
        // subtle deep midnight dithered backdrop
        for y in 0..H - 18 {
            let v = 0.04 + 0.12 * (1.0 - ((y as f64 - 90.0) / 96.0).abs()).max(0.0);
            self.row_dither(y as i32, RAMP_BLUE, v);
        }
        // dithered copper bars behind the twister, driven by each SID voice's pitch & level
        for (v, r) in [RAMP_RED, RAMP_GREEN, RAMP_CYAN].iter().enumerate() {
            let pitch_y = 148.0 - freqs[v] * 105.0;
            let cy = pitch_y * 0.45 + (92.0 + (t * (0.95 + v as f64 * 0.31) + v as f64 * 2.1).sin() * 58.0) * 0.55;
            let half = 6.0 + voices[v] * 10.0 + kick * 2.5;
            for y in (cy - half).max(0.0) as i32..((cy + half) as i32).min(H as i32 - 18) {
                let d = (1.0 - (y as f64 - cy).abs() / half).powf(1.3);
                self.row_dither(y, r, d * (0.45 + voices[v] * 0.52));
            }
        }
        // a 4-sided bar twisting with Bayer-dithered metallic shading & crisp dark edges
        let faces = [RAMP_FIRE, RAMP_CYAN, RAMP_PURPLE, RAMP_GREY];
        let r = 30.0 + beat * 8.0 + kick * 6.0;
        let twist = 1.15 + level * 2.1 + filter * 0.9;
        for y in 0..H as i32 - 18 {
            let yf = y as f64;
            let a = t * 1.35 + (yf * 0.012 + t * 0.85).sin() * twist;
            let cx = 160.0 + (yf * 0.017 + t * 0.65).sin() * (22.0 + level * 44.0);
            for (i, face) in faces.iter().enumerate() {
                let x0 = cx + r * (a + i as f64 * PI / 2.0).sin();
                let x1 = cx + r * (a + (i + 1) as f64 * PI / 2.0).sin();
                if x1 > x0 + 0.5 {
                    let w = x1 - x0;
                    let base_lit = 0.22 + (w / (2.0 * r)) * 0.72 + kick * 0.08;
                    let xa = x0.floor() as i32;
                    let xb = x1.ceil() as i32;
                    // crisp 1px dark rim at the outer silhouettes for pop
                    self.span(y, (xa - 1) as f64, xa as f64, PEPTO[0]);
                    self.span(y, xb as f64, (xb + 1) as f64, PEPTO[0]);
                    for x in xa.max(0)..xb.min(W as i32) {
                        // subtle horizontal specular sheen across the face
                        let u = (x as f64 - x0) / w;
                        let spec = (1.0 - ((u - 0.38) * 2.1).abs()).max(0.0).powi(2) * 0.28;
                        self.fb[y as usize * W + x as usize] = ramp_dither(face, (base_lit + spec).min(0.99), x as usize, y as usize);
                    }
                }
            }
        }
        // sleek framed bottom scroller ribbon with 2px copper split
        for y in H - 18..H {
            self.row(y as i32, PEPTO[0]);
        }
        self.row_dither(H as i32 - 19, RAMP_FIRE, 0.45 + beat * 0.4);
        self.row_dither(H as i32 - 18, RAMP_FIRE, 0.85 + beat * 0.14);
        let msg = format!("NOW PLAYING: {}  ***  {GREETINGS}", title.to_uppercase());
        self.sine_scroller(&msg, t, H as f64 - 5.0);
    }

    fn sine_scroller(&mut self, msg: &str, t: f64, base_y: f64) {
        let chars: Vec<char> = msg.chars().collect();
        let span = chars.len() as f64 * 8.0;
        let offset = (t * 62.0) % span;
        let amp = 2.0 + self.lead * 1.4;
        for (i, ch) in chars.iter().enumerate() {
            for x in [i as f64 * 8.0 - offset, i as f64 * 8.0 - offset + span] {
                if (-8.0..W as f64).contains(&x) {
                    let y = base_y + (x * 0.042 + t * 4.2).sin() * amp;
                    let c = ramp(RAMP_FIRE, 0.55 + 0.44 * ((x * 0.025 + t * 2.4).sin() * 0.5 + 0.5));
                    self.text_shadow(x, y, &ch.to_string(), |_| c);
                }
            }
        }
    }

    // ── 2. Filled vectors, for Booze Design's Edge of Disgrace ──────────────

    fn vectors(&mut self, t: f64) {
        let (level, beat, kick, bass, filter) = (self.level, self.beat, self.kick, self.bass, self.filter);
        // silky single-ramp Bayer-dithered twilight sky rising seamlessly into a luminous horizon
        const SKY_RAMP: &[u8] = &[0, 6, 4, 14, 3, 15, 1];
        let horizon = 112usize;
        for y in 0..horizon {
            let f = y as f64 / horizon as f64;
            self.row_dither(y as i32, SKY_RAMP, (0.04 + f.powf(1.55) * (0.86 + bass * 0.1)).min(0.99));
        }
        // subtle stars in the upper night sky
        for i in 0..36usize {
            let sx = (i * 97 + 19) % W;
            let sy = 16 + (i * 43 + 7) % 62;
            let tw = ((t * 2.3 + i as f64 * 1.7).sin() * 0.5 + 0.5) * 0.65 + 0.3;
            self.fb[sy * W + sx] = ramp(RAMP_GREY, tw);
        }
        // glowing horizon seam
        self.row_dither(horizon as i32 - 1, RAMP_CYAN, 0.7 + kick * 0.28);
        self.row_dither(horizon as i32, RAMP_BLUE, 0.45 + kick * 0.35);

        // perspective checkerboard floor scrolling towards us, fading smoothly into horizon fog
        let floor_speed = 115.0 + level * 55.0 + kick * 35.0;
        let bank = (t * 0.55).sin() * 14.0 * (0.4 + filter * 0.6);
        for y in horizon + 1..H {
            let dy = (y - horizon) as f64;
            let z = 2200.0 / (dy + 5.0);
            let fog = (dy / (H - horizon) as f64).powf(0.65);
            let row = ((z + t * floor_speed) / 26.0).floor() as i64;
            for x in 0..W {
                let wx = (x as f64 - 160.0 + bank) * z / 160.0;
                let light_tile = ((wx / 26.0).floor() as i64 + row) & 1 == 0;
                let v = if light_tile { 0.18 + fog * 0.62 } else { 0.08 + fog * 0.38 };
                self.fb[y * W + x] = ramp_dither(if light_tile { RAMP_CYAN } else { RAMP_BLUE }, v, x, y);
            }
        }

        // Showoff cycle (15 s loop):
        //   0..5 s  -> live FLAT | GOURAUD split-beam comparison on classic icosahedron
        //   5..10 s -> full 80-face geodesic Gouraud sphere with dual orbiting lights
        //   10..15s -> vertex-lit Gouraud icosahedron with glowing sample vertices
        let cycle = t.rem_euclid(15.0);
        let mode = if cycle < 5.0 { 0 } else if cycle < 10.0 { 1 } else { 2 };
        let split_x = if mode == 0 {
            Some(160.0 + ((cycle / 5.0 * PI * 2.0 - PI * 0.5).sin()) * 62.0)
        } else {
            None
        };

        // Base icosahedron (12 verts, 20 faces), optionally 1× subdivided to an 80-face geodesic solid!
        let g = (1.0 + 5f64.sqrt()) / 2.0;
        let norm3 = |p: [f64; 3]| -> [f64; 3] {
            let l = (p[0] * p[0] + p[1] * p[1] + p[2] * p[2]).sqrt().max(1e-9);
            [p[0] / l, p[1] / l, p[2] / l]
        };
        let base_verts: [[f64; 3]; 12] = [
            [-1.0, g, 0.0], [1.0, g, 0.0], [-1.0, -g, 0.0], [1.0, -g, 0.0], [0.0, -1.0, g], [0.0, 1.0, g],
            [0.0, -1.0, -g], [0.0, 1.0, -g], [g, 0.0, -1.0], [g, 0.0, 1.0], [-g, 0.0, -1.0], [-g, 0.0, 1.0],
        ]
        .map(norm3);
        const BASE_FACES: [[usize; 3]; 20] = [
            [0, 11, 5], [0, 5, 1], [0, 1, 7], [0, 7, 10], [0, 10, 11], [1, 5, 9], [5, 11, 4], [11, 10, 2], [10, 7, 6], [7, 1, 8],
            [3, 9, 4], [3, 4, 2], [3, 2, 6], [3, 6, 8], [3, 8, 9], [4, 9, 5], [2, 4, 11], [6, 2, 10], [8, 6, 7], [9, 8, 1],
        ];
        let (verts, faces): (Vec<[f64; 3]>, Vec<[usize; 3]>) = if mode == 1 {
            // 1× midpoint subdivision on unit sphere -> 42 vertices, 80 triangles for silky Gouraud gradients
            let mut vs = base_verts.to_vec();
            let mut mid_cache: Vec<((usize, usize), usize)> = Vec::new();
            let mut mid_of = |a: usize, b: usize, vs: &mut Vec<[f64; 3]>| -> usize {
                let key = if a < b { (a, b) } else { (b, a) };
                if let Some(&(_, idx)) = mid_cache.iter().find(|&&(k, _)| k == key) {
                    return idx;
                }
                let (pa, pb) = (vs[a], vs[b]);
                let m = norm3([pa[0] + pb[0], pa[1] + pb[1], pa[2] + pb[2]]);
                let idx = vs.len();
                vs.push(m);
                mid_cache.push((key, idx));
                idx
            };
            let mut fs = Vec::with_capacity(80);
            for [a, b, c] in BASE_FACES {
                let ab = mid_of(a, b, &mut vs);
                let bc = mid_of(b, c, &mut vs);
                let ca = mid_of(c, a, &mut vs);
                fs.push([a, ab, ca]);
                fs.push([b, bc, ab]);
                fs.push([c, ca, bc]);
                fs.push([ab, bc, ca]);
            }
            (vs, fs)
        } else {
            (base_verts.to_vec(), BASE_FACES.to_vec())
        };

        let (ax, ay, az) = (t * 0.72 + kick * 0.30, t * 0.48 + filter * 0.65, (t * 0.3).sin() * 0.35);
        let (sx, cx, sy, cy, sz, cz) = (ax.sin(), ax.cos(), ay.sin(), ay.cos(), az.sin(), az.cos());
        let world: Vec<[f64; 3]> = verts
            .iter()
            .map(|p| {
                let (y, z) = (p[1] * cx - p[2] * sx, p[1] * sx + p[2] * cx);
                let (x, z) = (p[0] * cy + z * sy, -p[0] * sy + z * cy);
                [x * cz - y * sz, x * sz + y * cz, z]
            })
            .collect();
        let size = 47.0 * (1.0 + beat * 0.14 + kick * 0.12 + level * 0.08);
        let bob = (t * 1.8).sin() * 8.0 - kick * 3.5;
        let project = |p: [f64; 3]| {
            let k = 4.6 / (4.6 + p[2]);
            (160.0 + p[0] * size * k, 85.0 + bob + p[1] * size * k)
        };

        // Orbiting primary key light + secondary cool fill light for rich Gouraud shading
        let la = t * 1.15;
        let light1 = norm3([la.cos() * 0.78, -0.58 + (la * 0.6).sin() * 0.2, -0.68]);
        let light2 = norm3([-la.cos() * 0.65, 0.38, -0.62]);
        let half1 = norm3([light1[0], light1[1], light1[2] - 1.0]);
        let shade_normal = |n: [f64; 3]| -> f64 {
            let d1 = (n[0] * light1[0] + n[1] * light1[1] + n[2] * light1[2]).max(0.0);
            let d2 = (n[0] * light2[0] + n[1] * light2[1] + n[2] * light2[2]).max(0.0);
            let spec = (n[0] * half1[0] + n[1] * half1[1] + n[2] * half1[2]).max(0.0).powi(10) * (0.48 + kick * 0.28);
            (0.08 + d1 * 0.62 + d2 * (0.16 + self.lead * 0.12) + spec).clamp(0.05, 0.999)
        };
        // Per-vertex Gouraud intensities (for a unit polyhedron, smooth vertex normal == world[i]!)
        let vert_lit: Vec<f64> = world.iter().map(|&n| shade_normal(n)).collect();

        let face_ramp = [RAMP_CYAN, RAMP_FIRE, RAMP_PURPLE, RAMP_GREEN][(t / 5.0) as usize % 4];
        let mut visible: Vec<Face> = faces
            .iter()
            .filter_map(|&[ia, ib, ic]| {
                let [a, b, c] = [world[ia], world[ib], world[ic]];
                let u = [b[0] - a[0], b[1] - a[1], b[2] - a[2]];
                let v = [c[0] - a[0], c[1] - a[1], c[2] - a[2]];
                let n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
                let len = (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]).sqrt().max(1e-9);
                if n[2] / len > 0.0 {
                    return None;
                }
                let fn_unit = [n[0] / len, n[1] / len, n[2] / len];
                let flat_lit = shade_normal(fn_unit);
                Some((a[2] + b[2] + c[2], [project(a), project(b), project(c)], [vert_lit[ia], vert_lit[ib], vert_lit[ic]], flat_lit))
            })
            .collect();
        visible.sort_by(|a, b| b.0.total_cmp(&a.0));

        // soft dithered shadow on the floor (shrinks subtly as the vector rises)
        let lift = (1.0 - (bob + 14.0) / 80.0).clamp(0.65, 1.15);
        let (rx, ry) = (size * 0.85 * lift, size * 0.13 * lift);
        for y in (154.0 - ry).ceil() as i32..=(154.0 + ry) as i32 {
            if !(horizon as i32 + 1..H as i32).contains(&y) {
                continue;
            }
            let dy = (y as f64 - 154.0) / ry;
            let hw = rx * (1.0 - dy * dy).max(0.0).sqrt();
            let xa = (160.0 - hw).max(0.0) as usize;
            let xb = (160.0 + hw).min(W as f64) as usize;
            for x in xa..xb {
                let dx = (x as f64 - 160.0) / rx;
                let density = (1.0 - (dx * dx + dy * dy)).clamp(0.0, 1.0);
                if (BAYER[(y as usize & 3) * 4 + (x & 3)] as f64) < density * 14.0 {
                    self.fb[y as usize * W + x] = PEPTO[0];
                }
            }
        }
        for (_, pts, lits, flat_lit) in &visible {
            self.triangle_gouraud(*pts, *lits, *flat_lit, split_x, face_ramp);
        }

        // Mode-specific showoff overlays (pure visuals, no explanatory labels):
        //  mode 0: subtle split laser beam sweeping across flat vs smooth shading
        //  mode 1: orbiting key-light sparkle star
        //  mode 2: glowing vertex intensity sample dots at visible front vertices
        if let Some(sx) = split_x {
            let ix = sx.round() as i32;
            for y in 20..150 {
                if (y % 4) < 2 && (0..W as i32).contains(&ix) {
                    self.fb[y as usize * W + ix as usize] = PEPTO[3];
                }
            }
        } else if mode == 1 {
            let lx = (160.0 + light1[0] * 110.0) as i32;
            let ly = (85.0 + light1[1] * 60.0) as i32;
            if (4..W as i32 - 4).contains(&lx) && (18..H as i32 - 18).contains(&ly) {
                self.span(ly, (lx - 4) as f64, (lx + 5) as f64, PEPTO[7]);
                for dy in -4..=4 {
                    self.span(ly + dy, lx as f64, (lx + 1) as f64, PEPTO[7]);
                }
                self.span(ly, (lx - 1) as f64, (lx + 2) as f64, PEPTO[1]);
            }
        } else {
            for (i, &wp) in world.iter().enumerate() {
                if wp[2] < 0.15 {
                    let (px, py) = project(wp);
                    let ix = px.round() as i32;
                    let iy = py.round() as i32;
                    let c = ramp(RAMP_FIRE, (0.45 + vert_lit[i] * 0.54).min(0.99));
                    for dy in -1..=1 {
                        self.span(iy + dy, (ix - 1) as f64, (ix + 2) as f64, c);
                    }
                    if (0..W as i32).contains(&ix) && (0..H as i32).contains(&iy) {
                        self.fb[iy as usize * W + ix as usize] = PEPTO[1];
                    }
                }
            }
        }

        // sleek dark header bar with copper underside trim
        self.fb[..13 * W].fill(PEPTO[0]);
        self.row_dither(13, face_ramp, 0.75 + beat * 0.24);
        self.text_shadow(10.0, 10.0, "BREADBIN * FILLED VECTORS", |x| ramp(face_ramp, 0.62 + (x * 0.015 + t).sin() * 0.25));
    }

    // ── 3. Char plasma, for Crest & Oxyron's Deus Ex Machina ────────────────

    fn plasma(&mut self, title: &str, t: f64) {
        // 8x8 PETSCII-style halftone dither steps (smoother than 5 coarse levels)
        const PATTERNS: [[u8; 8]; 7] = [
            [0x00; 8],
            [0x80, 0x00, 0x08, 0x00, 0x80, 0x00, 0x08, 0x00],
            [0x88, 0x00, 0x22, 0x00, 0x88, 0x00, 0x22, 0x00],
            [0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55],
            [0x77, 0xFF, 0xDD, 0xFF, 0x77, 0xFF, 0xDD, 0xFF],
            [0x7F, 0xFF, 0xF7, 0xFF, 0x7F, 0xFF, 0xF7, 0xFF],
            [0xFF; 8],
        ];
        // luma-ordered symmetric cycles for rich, flicker-free C64 colour flow
        const CYCLES: [&[u8]; 3] = [
            &[0, 6, 4, 14, 3, 13, 1, 13, 3, 14, 4, 6],
            &[0, 9, 2, 8, 10, 7, 1, 7, 10, 8, 2, 9],
            &[0, 6, 11, 5, 13, 7, 1, 7, 13, 5, 11, 6],
        ];
        let (level, beat, kick, freqs, filter) = (self.level, self.beat, self.kick, self.voice_freq, self.filter);
        let cycle = CYCLES[(t / 10.0) as usize % CYCLES.len()];
        let (mx, my) = (20.0 + (t * 0.65).sin() * 13.0, 12.5 + (t * 0.85).cos() * 8.0);
        let (m2x, m2y) = (20.0 + (t * 0.42 + 2.0).cos() * 14.0, 12.5 + (t * 0.58 + 1.0).sin() * 7.0);
        let freq_shift = (freqs[0] + freqs[1] + freqs[2]) * 0.35;
        let phase_spd = t * 1.45 + filter * 2.2 + kick * 0.35;
        for cy in 0..25 {
            for cx in 0..40 {
                let (x, y) = (cx as f64, cy as f64);
                let d1 = ((x - mx).powi(2) + (y - my).powi(2)).sqrt();
                let d2 = ((x - m2x).powi(2) + (y - m2y).powi(2)).sqrt();
                let v = (x * (0.15 + freq_shift * 0.04) + t).sin()
                    + (y * 0.21 - t * 1.25).sin()
                    + ((x + y) * 0.11 + t * 0.7).sin()
                    + (d1 * (0.28 + level * 0.22) - t * 2.1).sin()
                    + (d2 * 0.24 + t * 1.6).cos() * 0.6;
                let v = (v / 9.2 + 0.5).clamp(0.0, 0.999);
                let pos = v * cycle.len() as f64 * 1.45 + phase_spd;
                let fg = PEPTO[cycle[(pos as usize + 1) % cycle.len()] as usize];
                let bg = PEPTO[cycle[pos as usize % cycle.len()] as usize];
                let pat = &PATTERNS[(pos.fract() * PATTERNS.len() as f64) as usize];
                for (row, bits) in pat.iter().enumerate() {
                    let base = (cy * 8 + row) * W + cx * 8;
                    for bit in 0..8 {
                        self.fb[base + bit] = if bits & (0x80 >> bit) != 0 { fg } else { bg };
                    }
                }
            }
        }
        // glowing live oscilloscope beam slicing smoothly across the plasma field
        self.draw_scope_ribbon(104.0, 18.0 + beat * 8.0 + kick * 6.0, RAMP_CYAN, t);
        // sleek copper top title bar & bottom voice-reactive meter bar (keeps the plasma unobstructed)
        self.fb[..13 * W].fill(PEPTO[0]);
        self.row_dither(13, RAMP_FIRE, 0.72 + beat * 0.26);
        self.row_dither(14, RAMP_FIRE, 0.35 + beat * 0.3);
        let label = title.to_uppercase();
        let tw = label.chars().count() as f64 * 8.0;
        let x = if tw < W as f64 - 16.0 { (W as f64 - tw) / 2.0 } else { 8.0 - ((t * 36.0) % (tw + 40.0)) };
        self.text_shadow(x, 10.0, &label, |gx| ramp(RAMP_FIRE, 0.62 + (gx * 0.02 + t * 2.0).sin() * 0.25 + beat * 0.12));

        // 3 slim SID voice activity bars along the very bottom frame
        for y in H - 5..H {
            self.row(y as i32, PEPTO[0]);
        }
        self.row_dither(H as i32 - 6, RAMP_CYAN, 0.55 + kick * 0.4);
        for (v, r) in [RAMP_FIRE, RAMP_CYAN, RAMP_GREEN].iter().enumerate() {
            let x0 = 14.0 + v as f64 * 100.0;
            let w = (self.voices[v] * 92.0).clamp(2.0, 92.0);
            for y in H as i32 - 4..H as i32 - 1 {
                self.span_dither(y, x0, x0 + w, r, 0.55 + self.voices[v] * 0.42);
            }
        }
    }
}
