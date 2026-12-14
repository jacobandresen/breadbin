//! Demo mode: a procedurally directed demo that follows the tune. A tempo
//! tracker turns the SID's note onsets (gate bits rising) into beats, bars and
//! phrases; on each phrase the director cuts, on the downbeat, to another scene
//! (a homage to a classic effect of a top-rated demo) with a flash or a wipe.
//! Scenes pulse on the beat and on each voice's notes.

use super::{ramp, Viz, H, PEPTO, RAMP_BLUE, RAMP_FIRE, RAMP_GREEN, RAMP_GREY, RAMP_RED, W};
use std::f64::consts::TAU;

/// The scenes, in the order the page names them (demo.js SCENES).
pub const SCENES: usize = 22;
/// The scenes of Zoner3d (the portrait, the orange juice, the beer): spread
/// out over the run, never one after another
const ZONER_SCENES: [usize; 3] = [15, 18, 19];
/// Beats a scene holds at least before the director cuts (two phrases of 4
/// bars of 4); longer while its text is still passing (Demo::min_end).
const PHRASE: i64 = 32;
/// the longest piece of the text a scroller carries in one scene
const CHUNK: usize = 40;
/// how many letters a second a scroller brings on: slow enough to read
const READ_CHARS: f64 = 3.0;
const RAMPS: [&[u8]; 5] = [RAMP_BLUE, RAMP_RED, RAMP_GREEN, RAMP_FIRE, RAMP_GREY];
/// Per scene: hard-hitting (for the loud stretches) or calm, and whether it
/// has text of its own (else a scroller may run over it).
const INTENSE: [bool; SCENES] = [true, false, true, true, true, true, false, false, true, false, false, true, false, false, false, false, false, true, false, false, false, false];
const HAS_TEXT: [bool; SCENES] = [true, true, false, false, true, true, true, true, false, true, false, true, true, true, true, true, true, false, true, true, true, true];
/// The text in pieces of up to CHUNK letters, cut between its parts (" - "):
/// each scene's scroller carries the next piece, so one passes whole in a scene.
fn chunk(text: &str, k: usize) -> String {
    let mut pieces: Vec<String> = Vec::new();
    for part in text.split(" - ") {
        match pieces.last_mut() {
            Some(last) if last.len() + 3 + part.len() <= CHUNK => {
                last.push_str(" - ");
                last.push_str(part);
            }
            _ => pieces.push(part.to_string()),
        }
    }
    pieces.get(k % pieces.len().max(1)).cloned().unwrap_or_default()
}
/// 4×4 ordered dither thresholds (0..16)
const BAYER: [u8; 16] = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];

#[derive(Default)]
pub struct Demo {
    /// recent gaps between note onsets, seconds
    gaps: Vec<f64>,
    last_onset: f64,
    /// the beat's length and the time of a beat (its phase)
    period: f64,
    anchor: f64,
    beat_no: i64,
    last_phase: f64,
    /// the scene showing (an index into order), since which beat and time
    scene: usize,
    scene_beat: i64,
    scene_t: f64,
    order: Vec<usize>,
    seed: u64,
    flash: f64,
    wipe: f64,
    stars: Vec<[f64; 3]>,
    /// the fire's heat, one byte a pixel at half resolution
    heat: Vec<u8>,
    /// when this tune's demo began (for the title card)
    start: f64,
    /// this tune's offset into the colour ramps, and the last frame drawn
    pal: usize,
    drawn_t: f64,
    /// 0..1 through the last bar before a cut
    buildup: f64,
    /// the last drum hit (noise onset): once a tune has drums, they set the tempo
    last_drum: f64,
    /// the tunnel's table: distance (x16) and angle per pixel of a double-size field
    tunnel: Vec<(u16, u16)>,
    /// the voxel landscape: height and colour per spot of a 256×256 map that wraps
    voxel: Vec<(u8, u8)>,
    /// the music's energy: lately (about a second) against the long run (about 20 s)
    fast: f64,
    slow: f64,
    /// a scroller over this showing of a text-less scene
    overlay: bool,
    /// the wipe in use: blinds, dither dissolve or iris
    wipe_kind: u8,
    /// cut at the next frame, whatever the beat (the S key)
    skip: bool,
    /// scenes shown so far (which piece of the text the scrollers carry), and
    /// the time before which no cut comes (the text on screen still passing)
    shown: usize,
    min_end: f64,
    /// the tune's own scene: first, and for long
    featured: Option<usize>,
    /// no flashes, strobes or shudders (the visitor asked for reduced motion)
    calm: bool,
}

impl Demo {
    /// Track the tempo from this frame's onsets; true on a new beat.
    fn tempo(&mut self, onset: bool, t: f64) -> bool {
        if self.period == 0.0 {
            self.period = 0.5;
            self.anchor = t;
        }
        if onset && t - self.last_onset > 0.06 {
            let mut gap = t - self.last_onset;
            self.last_onset = t;
            if gap < 2.0 {
                // folded into one beat's range: 0.3 s .. 0.75 s (80..200 bpm)
                while gap < 0.3 {
                    gap *= 2.0;
                }
                while gap > 0.75 {
                    gap /= 2.0;
                }
                self.gaps.push(gap);
                if self.gaps.len() > 48 {
                    self.gaps.remove(0);
                }
                // the most common gap (10 ms bins, blurred) is the beat
                let mut bins = [0u32; 46];
                for g in &self.gaps {
                    let b = (((g - 0.3) * 100.0) as usize).min(45);
                    bins[b] += 2;
                    if b > 0 {
                        bins[b - 1] += 1;
                    }
                    if b < 45 {
                        bins[b + 1] += 1;
                    }
                }
                let best = (0..bins.len()).max_by_key(|&i| bins[i]).unwrap_or(20);
                self.period = self.period * 0.8 + (0.305 + best as f64 * 0.01) * 0.2;
            }
            // an onset near a beat pulls the phase towards it
            let off = ((t - self.anchor) / self.period).rem_euclid(1.0);
            let err = if off > 0.5 { off - 1.0 } else { off };
            if err.abs() < 0.2 {
                self.anchor += err * self.period * 0.3;
            }
        }
        // counted one by one as the phase wraps: a tempo change never skips beats
        let p = self.phase(t);
        let new = p < self.last_phase - 0.5;
        self.last_phase = p;
        if new {
            self.beat_no += 1;
        }
        new
    }

    /// 0 on the beat, rising to 1 just before the next
    fn phase(&self, t: f64) -> f64 {
        ((t - self.anchor) / self.period).rem_euclid(1.0)
    }

    fn rand(&mut self) -> u64 {
        self.seed = self.seed.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
        self.seed >> 33
    }
}

impl Viz {
    /// The demo: the director, then the scene showing, then the cut's transition.
    /// 'text' feeds the scrollers and seeds the run order.
    pub fn demo(&mut self, text: &str, t: f64) {
        let drums = self.drums != 0;
        if drums {
            // a drum hit kicks every effect as hard as a loud beat would
            self.demo_state.last_drum = t;
            self.beat = 1.0;
        }
        let onset = if t - self.demo_state.last_drum < 4.0 { drums } else { self.onsets != 0 };
        let new_beat = self.demo_state.tempo(onset, t);
        let d = &mut self.demo_state;
        if d.order.is_empty() {
            d.seed = text.bytes().fold(1469598103934665603u64, |h, b| (h ^ b as u64).wrapping_mul(1099511628211));
            d.order = (0..SCENES).collect();
            for i in (1..SCENES).rev() {
                let j = (d.rand() % (i as u64 + 1)) as usize;
                d.order.swap(i, j);
            }
            // Zoner3d's scenes spread a third of the run apart (at 3, 10 and 17,
            // in their shuffled order); the tune's own scene first
            let (mut z, rest): (Vec<usize>, Vec<usize>) = d.order.iter().partition(|s| ZONER_SCENES.contains(s));
            d.order = rest;
            for (i, s) in z.drain(..).enumerate() {
                d.order.insert((2 * i + 1) * SCENES / 6, s);
            }
            if let Some(f) = d.featured {
                let u = d.order.iter().position(|&s| s == f).unwrap_or(0);
                d.order.swap(0, u);
            }
            d.scene_beat = d.beat_no;
            d.scene_t = t;
            d.start = t;
            d.pal = (d.rand() % RAMPS.len() as u64) as usize;
        }
        // cut on the downbeat of a new phrase, sooner when the music drops in hard
        let held = d.beat_no - d.scene_beat;
        let drop = self.level > self.avg * 2.2 && self.level > 0.3 && held >= 8;
        d.fast = d.fast * 0.97 + self.level * 0.03;
        d.slow = d.slow * 0.999 + self.level * 0.001;
        // (and never while a scroller or the credits still have text to show)
        let phrase = if d.featured == Some(d.order[d.scene]) { PHRASE * 3 } else { PHRASE };
        let drop = drop && phrase == PHRASE;
        if std::mem::take(&mut d.skip) || (new_beat && t >= d.min_end && ((held >= phrase && d.beat_no % 4 == 0) || drop)) {
            // the next scene in the run order whose temper suits the music now
            let hot = d.fast > d.slow * 1.1;
            let k = (1..=4).find(|k| INTENSE[d.order[(d.scene + k) % SCENES]] == hot).unwrap_or(1);
            d.scene = (d.scene + k) % SCENES;
            d.overlay = d.rand().is_multiple_of(2);
            d.scene_beat = d.beat_no;
            d.scene_t = t;
            d.shown += 1;
            d.min_end = t;
            match d.rand() % 4 {
                0 if !d.calm => d.flash = 1.0,
                0 => {
                    d.wipe = 1.0;
                    d.wipe_kind = 1;
                }
                k => {
                    d.wipe = 1.0;
                    d.wipe_kind = k as u8 - 1;
                }
            }
        }
        d.flash = (d.flash - 0.06).max(0.0);
        d.wipe = (d.wipe - 0.05).max(0.0);
        // the last bar of a phrase builds up to the cut
        let to_cut = ((phrase - (d.beat_no - d.scene_beat)) as f64 - d.phase(t)).max((d.min_end - t) / d.period.max(0.1));
        d.buildup = if (0.0..4.0).contains(&to_cut) { 1.0 - to_cut / 4.0 } else { 0.0 };
        d.drawn_t = t;
        let (scene, st, ph) = (d.order[d.scene], t - d.scene_t, d.phase(t));
        match scene {
            0 => self.raster_dycp(text, t, ph),
            1 => self.starfield(text, t, st),
            2 => self.rotozoom(t, ph),
            3 => self.tunnel(t),
            4 => self.kefrens(text, t),
            5 => self.twister(text, t),
            6 => self.vectors(t),
            7 => self.plasma(text, t),
            8 => self.glenz(t),
            9 => self.dot_sphere(text, t),
            10 => self.metaballs(t),
            11 => self.fire(text, t),
            12 => self.tech_tech(text, t),
            13 => self.bobs(text, t),
            14 => self.credits(text, st),
            15 => self.zoner(t, st),
            16 => self.unicorns(t),
            17 => self.voxels(t),
            18 => self.photo(ORANGE, "Orange juice is cool", RAMP_FIRE, t),
            19 => self.photo(BEER, "Beer is better", RAMP_BEER, t),
            20 => self.vscode(t, st),
            _ => self.geo(t, st),
        }
        if self.demo_state.overlay && !HAS_TEXT[scene] {
            let r = self.ramp_at(t + 3.0, 6.0);
            self.big_scroller(text, t, 176.0, 2, 6.0, r);
        }
        self.build_up(t);
        self.title_card(text, t - self.demo_state.start);
        self.transition();
    }

    /// This tune's colour ramp for the stretch of 'secs' seconds holding 't'.
    fn ramp_at(&self, t: f64, secs: f64) -> &'static [u8] {
        RAMPS[((t / secs) as usize + self.demo_state.pal) % RAMPS.len()]
    }

    /// The border in demo mode: the tune's ramp pulsing on the beat, strobing
    /// white on each beat of a build-up. None outside demo mode.
    pub(super) fn demo_border(&self) -> Option<u32> {
        let d = &self.demo_state;
        if self.last_t - d.drawn_t > 0.2 || !self.playing {
            return None;
        }
        let strobe = !d.calm && d.buildup > 0.0 && d.phase(d.drawn_t) < 0.25;
        // (calm: a steady border, no pulse on the beat)
        let pulse = if d.calm { 0.0 } else { self.beat * 0.6 };
        Some(if strobe { PEPTO[1] } else { ramp(self.ramp_at(d.drawn_t, 6.0), 0.3 + pulse) })
    }

    /// The last bar before a cut: the picture shudders harder towards the cut,
    /// each line shifted on a fast sine, as a raster split losing its timing.
    fn build_up(&mut self, t: f64) {
        let b = self.demo_state.buildup;
        if b <= 0.0 || self.demo_state.calm {
            return;
        }
        let amp = b * b * 10.0 * (0.4 + self.beat);
        let mut line = [0u32; W];
        for y in 0..H {
            let shift = ((y as f64 * 0.6 + t * 50.0).sin() * amp) as i32;
            if shift == 0 {
                continue;
            }
            line.copy_from_slice(&self.fb[y * W..y * W + W]);
            for x in 0..W as i32 {
                self.fb[y * W + x as usize] = line[(x - shift).clamp(0, W as i32 - 1) as usize];
            }
        }
    }

    /// The tune's name and composer, big, for its first seconds: rolled in and out
    /// between two raster bars, as a demo's part titles are.
    fn title_card(&mut self, text: &str, age: f64) {
        const SHOW: f64 = 6.0;
        if age > SHOW {
            return;
        }
        // the card opens, holds, and closes: half its height at each moment
        let open = (age / 0.5).min(1.0).min((SHOW - age) / 0.5);
        let half = (open * 34.0) as i32;
        let mut parts = text.split(" - ");
        let (name, by) = (parts.next().unwrap_or(""), parts.next().unwrap_or(""));
        for y in 100 - half..100 + half {
            self.row(y, PEPTO[0]);
        }
        self.row(100 - half - 1, ramp(RAMP_FIRE, 0.8));
        self.row(100 + half, ramp(RAMP_FIRE, 0.8));
        if open < 1.0 {
            return;
        }
        let name: String = name.chars().take(20).collect();
        let scale = if name.chars().count() <= 10 { 3 } else { 2 };
        let x = (W as f64 - (name.chars().count() * 8 * scale) as f64) / 2.0;
        self.big_text(x, 72.0, &name, scale, |_| 0.0, |_, gy| ramp(RAMP_FIRE, 0.4 + gy as f64 / 10.0 * 0.6));
        let by: String = by.chars().take(38).collect();
        let bx = (W as f64 - by.chars().count() as f64 * 8.0) / 2.0;
        self.text(bx, 120.0, &by.to_uppercase(), |_| PEPTO[15]);
    }

    /// The scene showing, as its index in SCENES (for the page's caption).
    pub fn demo_scene(&self) -> u32 {
        self.demo_state.order.get(self.demo_state.scene).copied().unwrap_or(0) as u32
    }

    /// The tempo the demo hears, in beats a minute.
    pub fn demo_bpm(&self) -> u32 {
        // (none until enough notes have been heard to trust it)
        let d = &self.demo_state;
        if d.gaps.len() >= 8 { (60.0 / d.period).round() as u32 } else { 0 }
    }

    /// Cut to the next scene now.
    pub fn demo_skip(&mut self) {
        self.demo_state.skip = true;
    }

    /// A new tune: a fresh run order and tempo. 'featured': a scene of its own
    /// for this tune (the page picks it: the unicorn sled for an 80s game's sound
    /// rip, say), which opens the demo and rides a long time.
    pub fn demo_reset(&mut self, featured: Option<usize>) {
        // (the tables depend on nothing in the tune, the calm on the visitor: keep them)
        let (tunnel, voxel, calm) = (std::mem::take(&mut self.demo_state.tunnel), std::mem::take(&mut self.demo_state.voxel), self.demo_state.calm);
        self.demo_state = Demo { tunnel, voxel, calm, featured: featured.filter(|&s| s < SCENES), ..Demo::default() };
    }

    /// Reduced motion: cuts without flashes, no strobing border, no shudder.
    pub fn demo_calm(&mut self, on: bool) {
        self.demo_state.calm = on;
    }

    fn transition(&mut self) {
        let (flash, wipe) = (self.demo_state.flash, self.demo_state.wipe);
        if flash > 0.0 {
            // the white flash of a cut, giving the picture back in a raster ripple
            let c = ramp(RAMP_GREY, 0.5 + flash * 0.5);
            for y in 0..H {
                if (y as f64 / H as f64) < flash * 1.4 - 0.2 + (y as f64 * 0.3).sin() * 0.1 {
                    self.fb[y * W..y * W + W].fill(c);
                }
            }
        }
        if wipe > 0.0 {
            // black over what the new scene has yet to show
            let r = (1.0 - wipe) * 200.0;
            for y in 0..H {
                for x in 0..W {
                    let hide = match self.demo_state.wipe_kind {
                        // venetian blinds opening
                        0 => (y % 16) as f64 / 16.0 < wipe,
                        // a dissolve through an ordered dither, as a C64 fades a picture in
                        1 => (BAYER[(y % 4) * 4 + x % 4] as f64) < wipe * 16.0,
                        // an iris opening from the middle
                        _ => ((x as f64 - 160.0).powi(2) + ((y as f64 - 100.0) * 1.2).powi(2)).sqrt() > r,
                    };
                    if hide {
                        self.fb[y * W + x] = PEPTO[0];
                    }
                }
            }
        }
    }

    /// Text in glyphs scaled up 'scale' times; 'dy' moves each glyph by its x,
    /// 'color' picks by glyph x and glyph row.
    fn big_text(&mut self, x: f64, top: f64, s: &str, scale: usize, dy: impl Fn(f64) -> f64, color: impl Fn(f64, usize) -> u32) {
        for (i, ch) in s.chars().enumerate() {
            let code = ch.to_ascii_uppercase() as usize;
            let gx0 = x + (i * 8 * scale) as f64;
            if !(33..128).contains(&code) || gx0 < -(8.0 * scale as f64) || gx0 >= W as f64 {
                continue;
            }
            let y0 = (top + dy(gx0)).round() as i32;
            for gy in 0..10 {
                let c = color(gx0, gy);
                for gx in 0..8 {
                    if self.font[(code - 32) * 80 + gy * 8 + gx] == 0 {
                        continue;
                    }
                    for sy in 0..scale {
                        let y = y0 + (gy * scale + sy) as i32;
                        if !(0..H as i32).contains(&y) {
                            continue;
                        }
                        for sx in 0..scale {
                            let px = gx0 as i32 + (gx * scale + sx) as i32;
                            if (0..W as i32).contains(&px) {
                                self.fb[y as usize * W + px as usize] = c;
                            }
                        }
                    }
                }
            }
        }
    }

    /// A big scroller across the screen, each letter bouncing on a sine. It moves
    /// at a reading pace: READ_CHARS letters a second, whatever their size; it
    /// comes on at the right edge as its scene starts, with this scene's piece of
    /// the text, and holds the scene until that has passed.
    fn big_scroller(&mut self, text: &str, t: f64, top: f64, scale: usize, bounce: f64, r: &'static [u8]) {
        let d = &mut self.demo_state;
        let msg = format!("{}  ***  ", chunk(text, d.shown).to_uppercase());
        let span = msg.chars().count() as f64 * 8.0 * scale as f64;
        let speed = READ_CHARS * 8.0 * scale as f64;
        d.min_end = d.min_end.max(d.scene_t + (span + W as f64) / speed);
        let x = W as f64 - ((t - d.scene_t) * speed) % (span + W as f64);
        let beat = self.beat;
        self.big_text(
            x,
            top,
            &msg,
            scale,
            // (a drum lifts the wave a little: much more and the letters jump too far to read)
            |gx| (gx * 0.025 + t * 3.0).sin() * bounce * (1.0 + beat * 0.4),
            |gx, gy| ramp(r, 0.35 + gy as f64 / 14.0 + (gx * 0.01 + t).sin() * 0.15),
        );
    }

    // ── Next Level (Performers): raster bars behind a DYCP scroller ─────────

    fn raster_dycp(&mut self, text: &str, t: f64, ph: f64) {
        let (voices, beat) = (self.voices, self.beat);
        for y in 0..H {
            self.fb[y * W..y * W + W].fill(ramp(RAMP_BLUE, 0.08 + y as f64 / H as f64 * 0.12));
        }
        // 12 copper bars swinging through each other, four per voice
        for i in 0..12 {
            let v = i % 3;
            let cy = 100.0 + (t * (1.1 + v as f64 * 0.23) + i as f64 * 0.52).sin() * (60.0 + voices[v] * 30.0);
            let half = 5.0 + voices[v] * 4.0;
            for y in (cy - half) as i32..(cy + half) as i32 {
                self.row(y, ramp(RAMPS[i % RAMPS.len()], 1.0 - (y as f64 - cy).abs() / half));
            }
        }
        self.big_scroller(text, t, 74.0, 3, 26.0, RAMP_GREY);
        // a pulse line that jumps on the beat
        let y = 182 - ((1.0 - ph) * beat * 8.0) as i32;
        self.row(y, ramp(RAMP_FIRE, 0.5 + beat * 0.5));
    }

    // ── The Lab (Elysium): a 3D starfield and a swinging logo ─────────────

    fn starfield(&mut self, text: &str, t: f64, st: f64) {
        let (level, beat) = (self.level, self.beat);
        let stars = &mut self.demo_state.stars;
        if stars.is_empty() {
            let mut s = 0x2545_F491_4F6C_DD1Du64;
            let mut r = || {
                s ^= s << 13;
                s ^= s >> 7;
                s ^= s << 17;
                (s >> 11) as f64 / (1u64 << 53) as f64
            };
            *stars = (0..420).map(|_| [r() * 2.0 - 1.0, r() * 2.0 - 1.0, r()]).collect();
        }
        let speed = 0.25 + level * 0.9 + beat * 0.6;
        for s in stars.iter_mut() {
            s[2] -= speed / 50.0;
            if s[2] <= 0.02 {
                s[2] += 1.0;
            }
        }
        let pts = stars.clone();
        self.fb.fill(PEPTO[0]);
        let (sr, cr) = ((st * 0.3).sin(), (st * 0.3).cos());
        for [x, y, z] in pts {
            let (x, y) = (x * cr - y * sr, x * sr + y * cr);
            let (px, py) = (160.0 + x / z * 120.0, 100.0 + y / z * 120.0);
            if (0.0..W as f64 - 1.0).contains(&px) && (0.0..H as f64 - 1.0).contains(&py) {
                let c = ramp(RAMP_GREY, 1.0 - z);
                let i = py as usize * W + px as usize;
                self.fb[i] = c;
                if z < 0.35 {
                    self.fb[i + 1] = c;
                    self.fb[i + W] = c;
                    self.fb[i + W + 1] = c;
                }
            }
        }
        // the logo: the tune's name in fat letters, swinging on a sine
        let name: String = text.split(" - ").next().unwrap_or(text).chars().take(10).collect();
        let room = W as f64 - name.chars().count() as f64 * 32.0;
        let x = room / 2.0 + (t * 1.4).sin() * room.abs().max(20.0) / 2.0;
        self.big_text(x, 60.0, &name, 4, |gx| (gx * 0.02 + t * 2.0).sin() * 8.0 * (1.0 + beat), |_, gy| ramp(RAMP_FIRE, 0.3 + gy as f64 / 10.0 * 0.7));
        self.big_scroller(text, t, 170.0, 2, 4.0, RAMP_BLUE);
    }

    // ── Coma Light 13 (Oxyron): a rotozoomer over a checkerboard ────────────

    fn rotozoom(&mut self, t: f64, ph: f64) {
        let (beat, voices) = (self.beat, self.voices);
        let a = t * 0.5 + (t * 0.31).sin();
        let zoom = 0.6 + (t * 0.7).sin() * 0.35 + beat * 0.25;
        let (sa, ca) = (a.sin() * zoom, a.cos() * zoom);
        let r = self.ramp_at(t, 6.0);
        let lift = voices[0] * 0.15;
        let (ox, oy) = (t * 40.0, t * 23.0);
        for y in 0..H {
            let dy = y as f64 - 100.0;
            for x in 0..W {
                let dx = x as f64 - 160.0;
                let u = (dx * ca - dy * sa + ox) as i64;
                let v = (dx * sa + dy * ca + oy) as i64;
                // the XOR texture, every 90s coder's first: u ^ v, as a ramp
                self.fb[y * W + x] = ramp(r, ((u ^ v) & 63) as f64 / 72.0 + 0.08 + lift);
            }
        }
        // a raster bar sweeping down once a beat
        let y = (ph * H as f64) as i32;
        for k in 0..3 {
            self.row(y + k, ramp(RAMP_GREY, 0.9 - k as f64 * 0.2));
        }
    }

    // ── Edge of Disgrace (Booze Design): a tunnel flying into the music ─────

    fn tunnel(&mut self, t: f64) {
        let (beat, level, voices) = (self.beat, self.level, self.voices);
        // the demo coder's way: distance and angle per pixel computed once, for a
        // field twice the screen, which the view then slides across
        let lut = &mut self.demo_state.tunnel;
        if lut.is_empty() {
            *lut = (0..4 * W * H)
                .map(|i| {
                    let (dx, dy) = (((i % (2 * W)) as f64 - W as f64) * 0.83, (i / (2 * W)) as f64 - H as f64);
                    let d = (dx * dx + dy * dy).sqrt().max(1.0);
                    (d.min(4095.0) as u16 * 16, ((dy.atan2(dx) / TAU + 0.5) * 65535.0) as u16)
                })
                .collect();
        }
        let r = self.ramp_at(t, 7.0);
        let (ox, oy) = ((W as f64 / 2.0 - (t * 0.7).sin() * 40.0) as usize, (H as f64 / 2.0 - (t * 0.9).cos() * 25.0) as usize);
        let fly = t * (16.0 + level * 16.0);
        let spin = t * 1.5;
        let lut = std::mem::take(&mut self.demo_state.tunnel);
        for y in 0..H {
            for x in 0..W {
                let (d16, a16) = lut[(y + oy) * 2 * W + x + ox];
                let d = d16 as f64 / 16.0;
                let z = 900.0 / d + fly;
                let a = a16 as f64 / 65535.0 * 16.0 + spin;
                let shade = (d / 170.0).min(1.0);
                // the XOR texture wrapped round the walls, lit by the voice on each side
                let tex = (((z * 4.0) as i64 ^ (a * 8.0) as i64) & 31) as f64 / 31.0;
                let v = 0.15 + tex * (0.55 + voices[(a.floor() as i64).rem_euclid(3) as usize] * 0.3);
                self.fb[y * W + x] = ramp(r, (v + beat * 0.15) * shade);
            }
        }
        self.demo_state.tunnel = lut;
    }

    // ── Mojo (Bonzai & Pretzel Logic): Kefrens bars ─────────────────────────

    fn kefrens(&mut self, text: &str, t: f64) {
        let (beat, voices) = (self.beat, self.voices);
        self.fb.fill(PEPTO[0]);
        // each line repeats the one above plus one more bar: the Kefrens trick
        let mut line = [PEPTO[0]; W];
        for y in 20..H - 20 {
            let k = (y - 20) as f64;
            let x = 160.0 + (k * 0.035 + t * 2.1).sin() * (70.0 + voices[0] * 40.0) + (k * 0.051 - t * 1.3).sin() * (40.0 + voices[1] * 30.0);
            for i in 0..16 {
                let px = x as i32 - 8 + i;
                if (0..W as i32).contains(&px) {
                    // a round shaded bar (a highlight left of centre), each line's in
                    // the next colour of the palette cycle
                    let shine = (1.0 - ((i as f64 - 6.0) / 8.5).powi(2)).max(0.0);
                    line[px as usize] = ramp(RAMPS[(y / 5 + (t * 6.0) as usize) % RAMPS.len()], 0.2 + shine * (0.75 + beat * 0.1));
                }
            }
            self.fb[y * W..y * W + W].copy_from_slice(&line);
        }
        self.row(19, ramp(RAMP_GREY, 0.8));
        self.row(H as i32 - 20, ramp(RAMP_GREY, 0.8));
        self.big_scroller(text, t, 1.0, 2, 1.0, RAMP_GREY);
    }

    // ── 13:37 (Fairlight): a glenz vector, see-through faces mixing ──────────

    fn glenz(&mut self, t: f64) {
        let (beat, level) = (self.beat, self.level);
        // the background: a slow checkerboard in two dark blues
        for y in 0..H {
            for x in 0..W {
                let c = ((x + (t * 20.0) as usize) / 20 + y / 20) & 1;
                self.fb[y * W + x] = PEPTO[if c == 0 { 6 } else { 0 }];
            }
        }
        // a cube with each face split in four: an 8-faceted star look, all faces drawn
        let cube: [[f64; 3]; 8] = [[-1., -1., -1.], [1., -1., -1.], [1., 1., -1.], [-1., 1., -1.], [-1., -1., 1.], [1., -1., 1.], [1., 1., 1.], [-1., 1., 1.]];
        const QUADS: [[usize; 4]; 6] = [[0, 1, 2, 3], [5, 4, 7, 6], [4, 0, 3, 7], [1, 5, 6, 2], [4, 5, 1, 0], [3, 2, 6, 7]];
        let (a, b, c) = (t * 0.9, t * 0.6 + beat * 0.3, t * 0.4);
        let rot = |p: [f64; 3]| {
            let (x, y, z) = (p[0], p[1] * a.cos() - p[2] * a.sin(), p[1] * a.sin() + p[2] * a.cos());
            let (x, z) = (x * b.cos() + z * b.sin(), -x * b.sin() + z * b.cos());
            [x * c.cos() - y * c.sin(), x * c.sin() + y * c.cos(), z]
        };
        let size = 52.0 * (1.0 + beat * 0.2 + level * 0.15);
        let proj = |p: [f64; 3]| {
            let k = 4.0 / (4.0 + p[2]);
            (160.0 + p[0] * size * k, 100.0 + p[1] * size * k)
        };
        // glenz: back faces show through the front ones; each face side alternates
        // between two shades, so the facets read as cut glass
        let (mut back, mut front) = (vec![0u8; W * H], vec![0u8; W * H]);
        for q in QUADS {
            let corners: Vec<[f64; 3]> = q.iter().map(|&i| rot(cube[i])).collect();
            let mid = [0, 1, 2].map(|k| corners.iter().map(|p| p[k]).sum::<f64>() / 4.0);
            let tip = proj([mid[0] * 2.0, mid[1] * 2.0, mid[2] * 2.0]);
            for i in 0..4 {
                let tri = [proj(corners[i]), proj(corners[(i + 1) % 4]), tip];
                let facing = (tri[1].0 - tri[0].0) * (tri[2].1 - tri[0].1) - (tri[1].1 - tri[0].1) * (tri[2].0 - tri[0].0);
                fill_id(if facing < 0.0 { &mut front } else { &mut back }, tri, 1 + (i % 2) as u8);
            }
        }
        let r = self.ramp_at(t, 6.0);
        for i in 0..W * H {
            let (f, b) = (front[i] as f64, back[i] as f64);
            if f > 0.0 || b > 0.0 {
                let v = match (f > 0.0, b > 0.0) {
                    (true, true) => 0.5 + (f - 1.0) * 0.3 + (b - 1.0) * 0.12,
                    (true, false) => 0.7 + (f - 1.0) * 0.25,
                    _ => 0.2 + (b - 1.0) * 0.15,
                };
                self.fb[i] = ramp(r, v);
            }
        }
    }

    // ── The Hat (Fairlight & Genesis Project): a ball of dots breathing with the voices ───────

    fn dot_sphere(&mut self, text: &str, t: f64) {
        let (beat, voices) = (self.beat, self.voices);
        self.fb.fill(PEPTO[0]);
        let n = 700;
        let golden = PI_GOLD;
        let (a, b) = (t * 0.7, t * 0.43);
        let mut dots: Vec<(f64, f64, f64)> = (0..n)
            .map(|i| {
                let y = 1.0 - 2.0 * (i as f64 + 0.5) / n as f64;
                let r = (1.0 - y * y).sqrt();
                let th = golden * i as f64;
                // each voice ripples its own band of latitudes
                let wob = 1.0 + voices[i % 3] * 0.18 * ((y * 6.0 + t * 4.0).sin()) + beat * 0.12;
                let (x, z) = (r * th.cos() * wob, r * th.sin() * wob);
                let y = y * wob;
                let (y, z) = (y * a.cos() - z * a.sin(), y * a.sin() + z * a.cos());
                let (x, z) = (x * b.cos() + z * b.sin(), -x * b.sin() + z * b.cos());
                (x, y, z)
            })
            .collect();
        dots.sort_by(|p, q| q.2.total_cmp(&p.2));
        for (x, y, z) in dots {
            let k = 3.0 / (3.0 + z);
            let (px, py) = (160.0 + x * 80.0 * k, 96.0 + y * 80.0 * k);
            let c = ramp(RAMP_GREEN, 0.95 - (z + 1.0) * 0.4);
            let s = if z < -0.2 { 3 } else if z < 0.4 { 2 } else { 1 };
            for dy in 0..s {
                for dx in 0..s {
                    let (x, y) = (px as i32 + dx, py as i32 + dy);
                    if (0..W as i32).contains(&x) && (0..H as i32).contains(&y) {
                        self.fb[y as usize * W + x as usize] = c;
                    }
                }
            }
        }
        self.big_scroller(text, t, 182.0, 1, 3.0, RAMP_GREEN);
    }

    // ── The Violators (Censor Design): metaballs, one per voice ───────────

    fn metaballs(&mut self, t: f64) {
        let (beat, voices) = (self.beat, self.voices);
        let balls: Vec<(f64, f64, f64)> = (0..4)
            .map(|i| {
                let f = i as f64;
                let v = voices[i % 3];
                (160.0 + (t * (0.7 + f * 0.21) + f * 1.7).sin() * 110.0, 100.0 + (t * (0.9 + f * 0.17) + f).cos() * 70.0, 900.0 * (1.0 + v * 1.2 + beat * 0.4))
            })
            .collect();
        let r = self.ramp_at(t, 6.0);
        // 2x2 blocks: fat pixels, as a C64 multicolour screen would show them
        for by in 0..H / 2 {
            for bx in 0..W / 2 {
                let (x, y) = (bx as f64 * 2.0, by as f64 * 2.0);
                let f: f64 = balls.iter().map(|&(cx, cy, s)| s / ((x - cx).powi(2) + (y - cy).powi(2) + 1.0)).sum();
                // contour bands: the field in rings of colour
                let c = if f > 1.0 { ramp(r, 0.6 + (f * 0.15).min(0.39)) } else if f > 0.7 { ramp(r, 0.3) } else if (f * 12.0) as i64 % 2 == 1 { PEPTO[11] } else { PEPTO[0] };
                for (dx, dy) in [(0, 0), (1, 0), (0, 1), (1, 1)] {
                    self.fb[(by * 2 + dy) * W + bx * 2 + dx] = c;
                }
            }
        }
    }

    // ── Breadbin of Horror (Pretzel Logic, Offence, Lethargy & co): the toaster on fire ──────────────────────────────

    fn fire(&mut self, text: &str, t: f64) {
        let (level, beat) = (self.level, self.beat);
        let (fw, fh) = (W / 2, H / 2);
        let heat = &mut self.demo_state.heat;
        if heat.len() != fw * fh {
            *heat = vec![0; fw * fh];
        }
        // fresh embers along the bottom, hotter with the music
        let mut seed = (t * 1000.0) as u64 | 1;
        for x in 0..fw {
            seed ^= seed << 13;
            seed ^= seed >> 7;
            seed ^= seed << 17;
            // scattered embers, more of them as the music gets louder
            let hot = if seed % 100 < (35.0 + level * 40.0 + beat * 20.0) as u64 { 255.0f64 } else { 0.0 };
            heat[(fh - 1) * fw + x] = hot.min(255.0) as u8;
        }
        // each cell: the average of those below it, cooling as it rises
        for y in 0..fh - 1 {
            for x in 0..fw {
                let below = |dx: i32, dy: usize| heat[((y + dy).min(fh - 1)) * fw + (x as i32 + dx).clamp(0, fw as i32 - 1) as usize] as u32;
                let s = below(-1, 1) + below(0, 1) + below(1, 1) + below(0, 2);
                // (cooling a little only on some rows, so the flames reach up the screen)
                heat[y * fw + x] = (s / 4).saturating_sub(2) as u8;
            }
        }
        let h2 = heat.clone();
        for y in 0..H {
            for x in 0..W {
                self.fb[y * W + x] = ramp(RAMP_FIRE, h2[(y / 2) * fw + x / 2] as f64 / 255.0);
            }
        }
        // the toaster, a slice popping up on each beat
        let (x0, y0, k) = (88.0, 112.0, 1.5);
        let pop = beat * 30.0;
        for dx in [33.0, 81.0] {
            for y in (y0 - 30.0 - pop) as i32..(y0 + 10.0 - pop) as i32 {
                self.span(y, x0 + dx, x0 + dx + 30.0, ramp(RAMP_FIRE, 0.35 + (y as f64 - y0 + 30.0 + pop) / 120.0));
            }
        }
        for y in y0 as i32..(y0 + 48.0 * k) as i32 {
            let f = (y as f64 - y0) / (48.0 * k);
            self.span(y, x0 - 6.0 * (1.0 - f), x0 + 144.0 + 6.0 * (1.0 - f), ramp(RAMP_GREY, 0.8 - f * 0.45));
        }
        for dx in [30.0, 78.0] {
            self.span(y0 as i32 + 1, x0 + dx, x0 + dx + 36.0, PEPTO[0]);
        }
        self.span(y0 as i32 + 30, x0 + 148.0, x0 + 160.0, PEPTO[12]);
        self.big_scroller(text, t, 10.0, 2, 6.0, RAMP_GREY);
    }

    // ── Codeboys & Endians (Booze Design): a tech-tech logo ──────────────

    fn tech_tech(&mut self, text: &str, t: f64) {
        let (beat, voices) = (self.beat, self.voices);
        self.fb.fill(PEPTO[0]);
        // the logo drawn once, big, then each scanline shifted on its own sine
        let name: String = text.split(" - ").next().unwrap_or(text).chars().take(9).collect();
        let n = name.chars().count().max(1) as f64;
        let left = (W as f64 - n * 32.0) / 2.0;
        self.big_text(left, 60.0, &name, 4, |_| 0.0, |_, gy| ramp(RAMP_BLUE, 0.4 + gy as f64 / 10.0 * 0.6));
        let mut line = [0u32; W];
        for y in 56..104 {
            // a gentle sway that the beat and each voice's notes kick
            let amp = 4.0 + voices[(y / 16) % 3] * 8.0 + beat * 10.0;
            let shift = ((y as f64 * 0.09 + t * 4.0).sin() * amp) as i32;
            line.copy_from_slice(&self.fb[y * W..y * W + W]);
            for x in 0..W as i32 {
                let src = x - shift;
                self.fb[y * W + x as usize] = if (0..W as i32).contains(&src) { line[src as usize] } else { PEPTO[0] };
            }
        }
        // mirrored below, in a darker water ramp
        for y in 0..44 {
            let (from, to) = (102 - y, 110 + y);
            let wave = ((y as f64 * 0.4 + t * 6.0).sin() * 3.0) as i32;
            for x in 0..W as i32 {
                let src = (x + wave).clamp(0, W as i32 - 1) as usize;
                let c = self.fb[from * W + src];
                self.fb[to * W + x as usize] = if c == PEPTO[0] { PEPTO[6] } else { ramp(RAMP_BLUE, 0.35) };
            }
        }
        for (i, y) in [50, 108, 156].into_iter().enumerate() {
            self.row(y, ramp(RAMPS[i], 0.6 + voices[i] * 0.4));
        }
        self.big_scroller(text, t, 168.0, 2, 8.0, RAMP_FIRE);
    }

    // ── Vector bobs: shaded balls flying a 3D knot ───────────────────────────

    fn bobs(&mut self, text: &str, t: f64) {
        let (beat, voices) = (self.beat, self.voices);
        // black, with thin raster lines drifting down: depth without a hard split
        self.fb.fill(PEPTO[0]);
        for y in 0..H as i32 {
            if (y + (t * 12.0) as i32).rem_euclid(10) == 0 {
                self.row(y, PEPTO[if y > 100 { 6 } else { 11 }]);
            }
        }
        let r = self.ramp_at(t, 6.0);
        let n = 48;
        let (a, b) = (t * 0.6, t * 0.37);
        let mut balls: Vec<(f64, f64, f64)> = (0..n)
            .map(|i| {
                // a (2,3) torus knot, breathing with the voices
                let u = i as f64 / n as f64 * TAU + t * 0.5;
                let rr = 1.0 + 0.45 * (3.0 * u).cos() * (1.0 + voices[i % 3] * 0.4);
                let (x, y, z) = (rr * (2.0 * u).cos(), rr * (2.0 * u).sin(), 0.45 * (3.0 * u).sin());
                let (y, z) = (y * a.cos() - z * a.sin(), y * a.sin() + z * a.cos());
                let (x, z) = (x * b.cos() + z * b.sin(), -x * b.sin() + z * b.cos());
                (x, y, z)
            })
            .collect();
        balls.sort_by(|p, q| q.2.total_cmp(&p.2));
        for (x, y, z) in balls {
            let k = 4.0 / (4.0 + z);
            let (cx, cy) = (160.0 + x * 62.0 * k, 92.0 + y * 52.0 * k);
            let rad = (5.0 + beat * 2.0) * k * 1.3;
            // a ball: lit from the top left, darker with depth
            for dy in -(rad as i32)..=rad as i32 {
                let w = (rad * rad - (dy * dy) as f64).max(0.0).sqrt();
                for dx in -(w as i32)..=w as i32 {
                    let (px, py) = (cx as i32 + dx, cy as i32 + dy);
                    if (0..W as i32).contains(&px) && (0..H as i32).contains(&py) {
                        let lit = 1.0 - ((dx as f64 + rad * 0.4).powi(2) + (dy as f64 + rad * 0.4).powi(2)).sqrt() / (rad * 1.6);
                        self.fb[py as usize * W + px as usize] = ramp(r, (lit * (1.2 - (z + 1.0) * 0.25)).clamp(0.1, 0.99));
                    }
                }
            }
        }
        self.big_scroller(text, t, 176.0, 2, 3.0, RAMP_GREY);
    }

    // ── The end part: credits rolling up through colour bars ────────────────

    /// ('t' from the scene's start: the roll begins at its first line)
    fn credits(&mut self, text: &str, t: f64) {
        let beat = self.beat;
        self.fb.fill(PEPTO[0]);
        // (a line too wide for the screen goes on over two, or more)
        let mut lines: Vec<String> = Vec::new();
        for part in text.split(" - ") {
            let mut line = String::new();
            for word in part.to_uppercase().split(' ') {
                if !line.is_empty() && line.len() + 1 + word.len() > 38 {
                    lines.push(std::mem::take(&mut line));
                }
                if !line.is_empty() {
                    line.push(' ');
                }
                line.push_str(word);
            }
            lines.push(line);
        }
        lines.extend(
            [""].into_iter().chain(POEM).chain(["", "PORTRAIT: ZONER3D", "", "GREETINGS FLY OUT TO", "", "BOOZE DESIGN", "CENSOR DESIGN", "OXYRON", "FAIRLIGHT", "PERFORMERS", "ELYSIUM", "PRETZEL LOGIC", "GENESIS PROJECT", "CREST", "LETHARGY", "OFFENCE", "ATLANTIS", "", "TERVEISET SUOMEEN:", "FUTURE CREW", "COMPLEX", "BYTERAPERS", "TPOLM", "ORANGE", "", "HILSNER TIL DANMARK:", "BONZAI", "CAMELOT", "VIBRANTS", "VIRUZ", "UPFRONT", "", "AND EVERY SID MUSICIAN", "IN THE HVSC", ""])
                .map(String::from),
        );
        // the roll, from the top, in scene time: the poem slowly, a line a second
        // (and each line some 14 s on screen to read), the greetings quicker;
        // the scene holds until the whole roll has gone by
        let poem_end = lines.iter().position(|l| l.starts_with("PORTRAIT")).unwrap_or(lines.len());
        let (slow, fast) = (14.0, 32.0);
        let slow_px = poem_end as f64 * 14.0 + H as f64 * 0.5;
        let span = lines.len() as f64 * 14.0 + H as f64;
        let d = &mut self.demo_state;
        let (st, calm) = (t, d.calm); // ('t' is scene time here)
        let length = slow_px / slow + (span - slow_px) / fast;
        d.min_end = d.min_end.max(d.scene_t + length);
        let s = st % length;
        let scroll = if s * slow < slow_px { s * slow } else { slow_px + (s - slow_px / slow) * fast };
        for (i, line) in lines.iter().enumerate() {
            let mut y = H as f64 + i as f64 * 14.0 - scroll;
            // the poem hops to the music: on each beat, a wave down the lines
            if i < poem_end && !calm {
                y -= beat * 4.0 * (t * 6.0 - i as f64 * 0.7).sin().abs();
            }
            if !(-10.0..H as f64 + 10.0).contains(&y) {
                continue;
            }
            // each line in its own raster colour, a rainbow bar sweeping through
            let r = RAMPS[i % RAMPS.len()];
            let x = (W as f64 - line.chars().count() as f64 * 8.0) / 2.0;
            let edge = 1.0 - ((y - 100.0).abs() / 100.0).min(1.0);
            let c = ramp(r, 0.3 + edge * 0.65 + beat * 0.05);
            self.text(x, y, line, |_| c);
        }
        // copper bars top and bottom, the frame of every end part
        for (y0, k) in [(0, 1.0), (H as i32 - 12, -1.0)] {
            for d in 0..12 {
                self.row(y0 + d, ramp(RAMP_FIRE, if k > 0.0 { 1.0 - d as f64 / 12.0 } else { d as f64 / 12.0 } * (0.5 + beat * 0.5)));
            }
        }
    }

}

// ── Zoner3d: breadbin's author, turned into a meme gif ──────────────────
// The portrait (Zoner3d's Mastodon avatar, put here at their request) as a
// 96×96 C64 picture: per pixel its Pepto colour (high nibble) and its
// brightness in the photo (low nibble), so it can morph between true C64
// colours and the demo's ramp. It rains in pixel by pixel, sparkles fly, the
// pixel shades drop onto the glasses on the beat, and meme captions
// take turns every bar.
const ZONER: &[u8; 96 * 96] = include_bytes!("zoner3d.bin");
/// the shades, in cells of 2×3 picture pixels: '#' black, 'W' a glint
const SHADES: [&str; 4] = [
    "########################",
    ".##W#######..##W#######.",
    "..#W######.....#W######.",
    "...######.......######..",
];
/// seconds each caption is up
const CAPTION: f64 = 4.5;
const MEMES: [(&str, &str); 5] = [
    ("ONE DOES NOT SIMPLY", "LEAVE DEMO MODE"),
    ("MUCH SID", "VERY DEMO. WOW"),
    ("KEEP CALM", "AND POKE 53280,0"),
    ("I CAN HAS", "MOAR RASTERS?"),
    ("NOT SURE IF 6581", "OR 8580"),
];

fn hash(n: u64) -> u64 {
    let mut x = n.wrapping_mul(0x9E37_79B9_7F4A_7C15);
    x ^= x >> 29;
    x.wrapping_mul(0xBF58_476D_1CE4_E5B9) ^ (x >> 32)
}

impl Viz {
    fn zoner(&mut self, t: f64, st: f64) {
        let d = &self.demo_state;
        let beats = (d.beat_no - d.scene_beat) as f64 + d.phase(t);
        let (beat, seed, calm, beat_no) = (self.beat, d.seed, d.calm, d.beat_no as u64);
        let duo = self.ramp_at(t, 4.0);
        // glitchy stripes behind, as in the photo
        for y in 0..H {
            let band = ((y as f64 * 0.13 + t * 0.9).sin() * 0.5 + 0.5) * if (y / 4) % 2 == 0 { 0.4 } else { 0.18 };
            self.row(y as i32, ramp(duo, band));
        }
        // the picture, pixel by pixel: raining in, pulsing on the beat, glitching on drums
        let z = 2.0 * (1.0 + 0.05 * beat);
        let (cx, cy) = (W as f64 / 2.0, H as f64 / 2.0);
        let morph = (st / 1.8).min(1.0);
        // true colour (1) or the ramp (0): it comes into colour, then morphs back and forth
        let w = if beats < 6.0 { ((beats - 2.0) / 3.0).clamp(0.0, 1.0) } else { 0.5 + 0.5 * ((beats - 6.0) * std::f64::consts::PI / 4.0).cos() };
        for v in 0..96 {
            let shove = if !calm && beat > 0.5 && hash(v as u64 / 6 + beat_no * 31).is_multiple_of(8) { (hash(v as u64 + beat_no) % 9) as f64 - 4.0 } else { 0.0 };
            for u in 0..96 {
                let k = (BAYER[(v % 4) * 4 + u % 4] as f64 / 16.0 + (hash(u as u64 * 97 + v as u64) % 8) as f64 / 8.0) / 2.0;
                let land = ((morph - k * 0.6) / 0.4).clamp(0.0, 1.0);
                if land <= 0.0 {
                    continue;
                }
                let fall = (1.0 - land).powi(2) * 240.0;
                let p = ZONER[v * 96 + u];
                let c = if (BAYER[(v % 4) * 4 + u % 4] as f64) < w * 16.0 { PEPTO[(p >> 4) as usize] } else { ramp(duo, (p & 15) as f64 / 15.0) };
                let x = cx + (u as f64 - 48.0) * z + shove;
                let y = cy + (v as f64 - 48.0) * z - fall;
                for yy in y as i32..(y + z).ceil() as i32 {
                    self.span(yy, x, x + z, c);
                }
            }
        }
        // magic sparkles, faster with the music
        for i in 0..5u64 {
            let tick = (t * 5.0) as u64;
            let h = hash(i * 7919 + tick);
            let (x, y) = ((h % W as u64) as f64, ((h >> 16) % H as u64) as f64);
            let glow = 1.0 - (t * 5.0).fract();
            let c = ramp(RAMP_GREY, glow * (0.6 + self.level));
            let r = 1.0 + glow * 3.0;
            self.span(y as i32, x - r, x + r + 1.0, c);
            for yy in (y - r) as i32..=(y + r) as i32 {
                self.span(yy, x, x + 1.0, c);
            }
        }
        // the shades drop in the 2 s before the first meme comes up, then stay
        if st >= CAPTION - 2.0 {
            let fall = 1.0 - ((st - CAPTION + 2.0) / 2.0).min(1.0);
            let (sx, sy) = (cx + (25.0 - 48.0) * z, cy + (31.0 - 48.0) * z - fall * fall * 140.0);
            let (cw, ch) = (2.0 * z, 3.0 * z);
            for (r, line) in SHADES.iter().enumerate() {
                for (col, b) in line.bytes().enumerate() {
                    let c = match b {
                        b'#' => PEPTO[0],
                        b'W' => PEPTO[1],
                        _ => continue,
                    };
                    let x = sx + col as f64 * cw;
                    for yy in (sy + r as f64 * ch) as i32..(sy + (r + 1) as f64 * ch) as i32 {
                        self.span(yy, x, x + cw, c);
                    }
                }
            }
        }
        // two captions, each long enough to read at any tempo: the name, then
        // one meme; then the picture alone
        let d = &mut self.demo_state;
        d.min_end = d.min_end.max(d.scene_t + CAPTION * 2.0);
        let (top, bottom) = match (st / CAPTION) as usize {
            0 => ("ZONER3D", ""),
            1 => MEMES[(seed >> 8) as usize % MEMES.len()],
            _ => ("", ""),
        };
        self.meme_text(top, 6.0);
        self.meme_text(bottom, H as f64 - 26.0);
    }

    /// Meme captions: white, black outline, centred, two times the C64's size.
    fn meme_text(&mut self, s: &str, top: f64) {
        let x = (W as f64 - s.len() as f64 * 16.0) / 2.0;
        for (ox, oy) in [(-2.0, 0.0), (2.0, 0.0), (0.0, -2.0), (0.0, 2.0), (-2.0, -2.0), (2.0, 2.0), (-2.0, 2.0), (2.0, -2.0)] {
            self.big_text(x + ox, top + oy, s, 2, |_| 0.0, |_, _| PEPTO[0]);
        }
        self.big_text(x, top, s, 2, |_| 0.0, |_, _| PEPTO[1]);
    }
}

// ── Unicorn sled: unicorns walk by, dragging a sled of servers ──────────
// A snowy night; three unicorns with rainbow manes walk across, their legs
// stepping on the beat, each hauling a sled of server racks whose LEDs blink
// with the music. 'Y' horn, 'W' coat, 'P' mane (rainbow), 'K' eye.
const UNICORN: [&str; 13] = [
    "...................Y....",
    "..................Y.....",
    ".................YY.....",
    "..............PWWWW.....",
    ".............PPWWKWW....",
    ".............PPWWWWWWW..",
    "............PPPWWWWWWW..",
    "............PPWWW.......",
    "...........PPWWWW.......",
    "..PPWWWWWWWWWWWWW.......",
    ".PP.WWWWWWWWWWWWW.......",
    ".P..WWWWWWWWWWWWW.......",
    ".P..WWWWWWWWWWWW........",
];
/// legs, two steps: 'W' leg, 'G' hoof
const LEGS: [[&str; 3]; 2] = [
    ["....W..W.....W..W.......", "...W....W...W....W......", "...G....G...G....G......"],
    ["....W.W......W.W........", ".....WW.......WW........", ".....GG.......GG........"],
];
const RAINBOW: [usize; 6] = [2, 8, 7, 5, 14, 4];

impl Viz {
    fn unicorns(&mut self, t: f64) {
        let (beat, level, steps) = (self.beat, self.level, self.demo_state.beat_no);
        // the night sky (black into dark blue, dithered over alternate lines
        // in between), a moon and twinkling stars
        for y in 0..H {
            let blue = y > 100 || (y > 50 && (y % 2 == 0 || y > 80));
            self.row(y as i32, PEPTO[if blue { 6 } else { 0 }]);
        }
        for i in 0..40u64 {
            let h = hash(i * 131);
            let (x, y) = ((h % W as u64) as f64, ((h >> 20) % 110) as f64);
            let tw = ((t * 3.0 + i as f64).sin() * 0.5 + 0.5) * 0.6 + 0.4;
            self.span(y as i32, x, x + 1.0, ramp(RAMP_GREY, tw));
        }
        for dy in -12i32..=12 {
            let half = ((144 - dy * dy) as f64).sqrt();
            self.span(26 + dy, 262.0 - half, 262.0 + half, PEPTO[if dy < -4 { 1 } else { 15 }]);
        }
        // far hills, then grey snow (the white unicorns stand out on it), tracks running away
        for x in 0..W {
            let hill = 130.0 + (x as f64 * 0.03 + t * 0.1).sin() * 10.0 + (x as f64 * 0.071).sin() * 6.0;
            for y in hill as usize..H {
                self.fb[y * W + x] = PEPTO[if y < 150 { 11 } else { 12 }];
            }
        }
        for y in 150..H {
            self.row(y as i32, PEPTO[if y < 152 || (y - 150) % 9 == 0 { 12 } else { 15 }]);
        }
        // the teams: a unicorn (24×16, three times the size) and its sled
        let (ground, u) = (186.0, 3.0);
        for team in 0..3u64 {
            let lap = W as f64 + 220.0;
            let x = (t * 26.0 + team as f64 * lap / 3.0) % lap - 120.0;
            let step = ((steps + team as i64) % 2) as usize;
            let top = ground - 16.0 * u - step as f64 * 2.0 - beat * 3.0;
            let cells = UNICORN.iter().chain(LEGS[step].iter()).enumerate().flat_map(|(r, line)| line.bytes().enumerate().map(move |(c, b)| (r, c, b)));
            let cells: Vec<_> = cells.filter(|&(_, _, b)| b != b'.').collect();
            // a dark outline first, then the unicorn over it
            for &(r, c, _) in &cells {
                let (px, py) = (x + c as f64 * u, top + r as f64 * u);
                for yy in py as i32 - 1..(py + u) as i32 + 1 {
                    self.span(yy, px - 1.0, px + u + 1.0, PEPTO[11]);
                }
            }
            for &(r, c, b) in &cells {
                let col = match b {
                    b'W' => PEPTO[1],
                    b'Y' => PEPTO[7],
                    b'K' => PEPTO[0],
                    b'G' => PEPTO[11],
                    _ => PEPTO[RAINBOW[(r + (t * 8.0) as usize) % RAINBOW.len()]],
                };
                let (px, py) = (x + c as f64 * u, top + r as f64 * u);
                for yy in py as i32..(py + u) as i32 {
                    self.span(yy, px, px + u, col);
                }
            }
            // the harness, from the unicorn's flank back to the sled
            let sled = x - 56.0;
            for dy in 0..2 {
                self.span((top + 10.5 * u) as i32 + dy, sled + 46.0, x + 3.0 * u, PEPTO[8]);
            }
            // the sled: runners curling up at the front, then a stack of servers
            self.span(ground as i32 - 1, sled, sled + 48.0, PEPTO[9]);
            self.span(ground as i32 - 2, sled + 47.0, sled + 50.0, PEPTO[9]);
            self.span(ground as i32 - 4, sled + 49.0, sled + 51.0, PEPTO[9]);
            self.span(ground as i32 - 5, sled + 2.0, sled + 46.0, PEPTO[8]);
            for rack in 0..3u64 {
                let ry = ground - 14.0 - rack as f64 * 10.0;
                let rx = sled + 6.0 + if rack == 1 { 4.0 } else { 0.0 };
                for yy in ry as i32..ry as i32 + 9 {
                    self.span(yy, rx, rx + 34.0, PEPTO[if yy == ry as i32 { 12 } else { 11 }]);
                }
                for slot in 0..3u64 {
                    let sy = ry as i32 + 2 + slot as i32 * 2;
                    self.span(sy, rx + 2.0, rx + 24.0, PEPTO[0]);
                    // the LEDs: blinking to the music, a red one now and then
                    for led in 0..3u64 {
                        let h = hash(team * 1000 + rack * 100 + slot * 10 + led + (t * (4.0 + level * 8.0)) as u64);
                        let c = match h % 7 {
                            0 => 2,
                            1..=3 => 13,
                            _ => 5,
                        };
                        let lx = rx + 26.0 + led as f64 * 2.5;
                        self.span(sy, lx, lx + 1.5, PEPTO[c]);
                    }
                }
            }
        }
        // snow, falling slowly
        for i in 0..60u64 {
            let h = hash(i * 7 + 3);
            let x = ((h % W as u64) as f64 + (t * 0.8 + i as f64).sin() * 6.0).rem_euclid(W as f64);
            let y = ((h >> 16) % H as u64) as f64 + t * (12.0 + (i % 5) as f64 * 4.0);
            self.span(y.rem_euclid(H as f64) as i32, x, x + 1.0 + (i % 2) as f64, PEPTO[1]);
        }
    }
}

// ── Second Reality (Future Crew, 1993): a voxel landscape flight ────────
// The Finnish PC demo every 90s teenager copied: a height map flown over
// column by column, front to back, each column drawn only above what is
// already there. Water, beach, grass, rock and snow, lit from one side;
// the far land fades into a dithered sunset.

impl Viz {
    fn voxels(&mut self, t: f64) {
        let (beat, level) = (self.beat, self.level);
        if self.demo_state.voxel.is_empty() {
            self.demo_state.voxel = voxel_map();
        }
        let map = std::mem::take(&mut self.demo_state.voxel);
        let at = |x: f64, z: f64| map[((z as i64 & 255) * 256 + (x as i64 & 255)) as usize];
        // the sky: night above, a sunset at the horizon, dithered between
        let horizon = 70.0;
        for y in 0..H {
            let k = y as f64 / horizon;
            let pick = |a: f64| k + (BAYER[(y % 4) * 4] as f64 / 16.0 - 0.5) * 0.25 > a;
            let c = if pick(1.0) { 10 } else if pick(0.8) { 4 } else if pick(0.5) { 6 } else { 0 };
            self.row(y as i32, PEPTO[c]);
        }
        // the camera flies on, weaving, and banks into its turns
        let (cx, cz) = ((t * 0.4).sin() * 70.0 + t * 6.0, t * (38.0 + level * 30.0));
        let turn = (t * 0.4).cos() * 0.5;
        let heading = (t * 0.25).sin() * 0.6;
        let (sh, chd) = (heading.sin(), heading.cos());
        // flying high enough to clear the ground ahead
        let ground = [0.0, 8.0, 16.0, 32.0, 48.0].iter().map(|d| at(cx + d * sh, cz + d * chd).0 as f64).fold(0.0, f64::max);
        let ch = ground + 30.0 + beat * 6.0;
        let mut ybuf = [H as f64; W];
        let mut z = 2.0;
        while z < 200.0 {
            // the row of the map at this distance, from left to right
            // (the view's corners, (-z, z) and (z, z), turned by the heading)
            let (lx, lz) = (z * (sh - chd), z * (sh + chd));
            let (rx, rz) = (z * (chd + sh), z * (chd - sh));
            let (dx, dz) = ((rx - lx) / W as f64, (rz - lz) / W as f64);
            let fog = ((z - 80.0) / 70.0).clamp(0.0, 1.0);
            for (i, yb) in ybuf.iter_mut().enumerate() {
                let (h, c) = at(cx + lx + dx * i as f64, cz + lz + dz * i as f64);
                let roll = (i as f64 - W as f64 / 2.0) * turn * 0.25;
                let y = (ch - h as f64) / z * 120.0 + horizon + roll;
                if y < *yb {
                    // far away, the land fades into the dusk: the ranges behind in silhouette
                    let far = (BAYER[(i % 4) * 4 + (z as usize % 4)] as f64) < fog * 16.0;
                    let col = PEPTO[if far { 11 } else { c as usize }];
                    for yy in y.max(0.0) as usize..(*yb as usize).min(H) {
                        self.fb[yy * W + i] = col;
                    }
                    *yb = y.max(0.0);
                }
            }
            z += 1.0 + z * 0.012;
        }
        self.demo_state.voxel = map;
    }
}

/// The voxel map, made once: ridged fractal noise that wraps round 256 (sharp
/// ridges, soft valleys, the big shapes from the first octaves), lakes in the
/// low ground. Each cell is lit by the sun from the left (its slope against the
/// light) and coloured by what it is: water, sand, grass, bare rock on the steep
/// faces, snow on the high flat ground; the shade dithered between the C64's
/// colours of each.
fn voxel_map() -> Vec<(u8, u8)> {
    // smooth value noise on a grid of 'p' cells (dividing 256, so it wraps)
    let noise = |x: f64, z: f64, p: usize, o: u64| {
        let n = 256 / p;
        let (gx, gz) = (x / p as f64, z / p as f64);
        let (ix, iz) = (gx.floor() as usize, gz.floor() as usize);
        let (fx, fz) = (gx - ix as f64, gz - iz as f64);
        let (sx, sz) = (fx * fx * (3.0 - 2.0 * fx), fz * fz * (3.0 - 2.0 * fz));
        let at = |i: usize, j: usize| (hash(((j % n) * n + i % n) as u64 * 7 + o * 7919) % 1024) as f64 / 1023.0;
        let top = at(ix, iz) + (at(ix + 1, iz) - at(ix, iz)) * sx;
        let bottom = at(ix, iz + 1) + (at(ix + 1, iz + 1) - at(ix, iz + 1)) * sx;
        top + (bottom - top) * sz
    };
    let mut height = vec![0.0f64; 256 * 256];
    for z in 0..256 {
        for x in 0..256 {
            let (xf, zf) = (x as f64, z as f64);
            // where the mountains rise: a slow swell over the land
            let lift = noise(xf, zf, 128, 1) * 0.6 + noise(xf, zf, 64, 2) * 0.4;
            // the ridges: each octave folded at its middle, sharp where it folds
            let mut ridges = 0.0;
            for (o, (p, amp)) in [(64, 0.55), (32, 0.28), (16, 0.12), (8, 0.04)].into_iter().enumerate() {
                let r = 1.0 - (noise(xf, zf, p, 10 + o as u64) * 2.0 - 1.0).abs();
                ridges += r * r * amp;
            }
            height[z * 256 + x] = 50.0 + lift * 70.0 + ridges * lift * 120.0;
        }
    }
    const WATER: f64 = 92.0;
    let h = |x: usize, z: usize| height[(z % 256) * 256 + x % 256];
    let mut out = Vec::with_capacity(256 * 256);
    for z in 0..256 {
        for x in 0..256 {
            let here = h(x, z);
            // the slope, and the light on it: a sun low on the left, a little behind
            // (over a few cells, so the light follows the ridges, not the grain)
            let (dx, dz) = ((h(x + 3, z) - h(x + 253, z)) / 3.0, (h(x, z + 3) - h(x, z + 253)) / 3.0);
            let steep = (dx * dx + dz * dz).sqrt();
            let mut light = (0.5 + (dx * 0.8 - dz * 0.35) * 0.09).clamp(0.0, 1.0);
            // what the ground is, dark to light
            let ramp: &[u8] = if here < WATER {
                light = 0.35 + 0.3 * ((x as f64 * 0.7 + z as f64 * 0.3).sin() * 0.5 + 0.5);
                &[6, 6, 14]
            } else if here < WATER + 3.0 {
                &[9, 8, 15]
            } else if here > 150.0 + steep * 4.0 {
                &[12, 15, 1]
            } else if steep > 3.5 || here > 140.0 {
                &[9, 11, 12, 15]
            } else {
                &[11, 5, 13]
            };
            let k = light * (ramp.len() - 1) as f64;
            let i = k as usize + usize::from((BAYER[(z % 4) * 4 + x % 4] as f64) < k.fract() * 16.0);
            out.push((here.clamp(WATER, 255.0) as u8, ramp[i.min(ramp.len() - 1)]));
        }
    }
    out
}

// ── Orange juice and beer: photos pixelised on the beat ──────────────────
// Two photos of Zoner3d (an orange juice in summer, beers in a pub; put here
// at their request) as 120×160 C64 pictures, two pixels a byte. Each phrase it starts in big
// blocks that sharpen beat by beat (16, 12, 8 ... 1 pixels), holds, then
// breaks up again; big blocks show as an LED wall with dark seams, and drums
// knock rows of blocks sideways. A scroller says what everyone knows, and the
// beer answers it, bubbles rising beside the picture.
const ORANGE: &[u8; 120 * 160 / 2] = include_bytes!("orange.bin");
const BEER: &[u8; 120 * 160 / 2] = include_bytes!("beer.bin");
/// a beer's colours, dark to the foam
const RAMP_BEER: &[u8] = &[0, 9, 8, 10, 7, 1];
const BLOCKS: [f64; 16] = [16.0, 12.0, 8.0, 6.0, 4.0, 3.0, 2.0, 1.0, 1.0, 1.0, 1.0, 1.0, 2.0, 4.0, 8.0, 16.0];

impl Viz {
    fn photo(&mut self, pic: &[u8; 120 * 160 / 2], msg: &str, bars: &'static [u8], t: f64) {
        let d = &self.demo_state;
        let (beat, calm, beat_no) = (self.beat, d.calm, d.beat_no);
        let b = BLOCKS[(beat_no - d.scene_beat).rem_euclid(16) as usize];
        // copper bars behind
        for y in 0..H {
            self.row(y as i32, ramp(bars, 0.15 + 0.3 * ((y as f64 * 0.09 - t * 3.0).sin() * 0.5 + 0.5)));
        }
        // the beer's bubbles, rising up the sides
        if std::ptr::eq(pic, BEER) {
            for i in 0..36u64 {
                let h = hash(i * 31 + 7);
                let x = (h % 80) as f64 + if i % 2 == 0 { 2.0 } else { 238.0 } + (t * 3.0 + i as f64).sin() * 3.0;
                let y = (H as f64 - ((h >> 12) % H as u64) as f64 - t * (20.0 + (i % 4) as f64 * 9.0)).rem_euclid(H as f64);
                let r = 1.0 + (i % 3) as f64;
                for dy in -(r as i32)..=r as i32 {
                    let half = (r * r - (dy * dy) as f64).sqrt();
                    self.span(y as i32 + dy, x - half, x + half + 1.0, PEPTO[if dy < 0 { 1 } else { 7 }]);
                }
            }
        }
        // the picture, block by block
        let (zoom, x0) = (1.25, 85.0);
        let px = |u: usize, v: usize| {
            let i = v.min(159) * 120 + u.min(119);
            PEPTO[(if i.is_multiple_of(2) { pic[i / 2] >> 4 } else { pic[i / 2] & 15 }) as usize]
        };
        let seams = b >= 4.0;
        for sy in 0..H {
            let v = sy as f64 / zoom;
            let row = (v / b) as u64;
            // a drum knocks some rows of blocks a block or two sideways
            let knock = if !calm && b > 1.0 && beat > 0.5 && hash(row + beat_no as u64 * 77).is_multiple_of(3) { ((hash(row) % 5) as f64 - 2.0) * b } else { 0.0 };
            for sx in 0..150 {
                let u = sx as f64 / zoom + knock;
                if !(0.0..120.0).contains(&u) {
                    continue;
                }
                let (bu, bv) = ((u / b).floor() * b + b / 2.0, (v / b).floor() * b + b / 2.0);
                let seam = seams && ((u % b) * zoom < 1.0 || (v % b) * zoom < 1.0);
                self.fb[sy * W + x0 as usize + sx] = if seam { PEPTO[0] } else { px(bu as usize, bv as usize) };
            }
        }
        // the scroller, in a black band with copper edges
        for y in 160..194 {
            self.row(y, if y == 160 || y == 193 { ramp(bars, 0.8) } else { PEPTO[0] });
        }
        self.big_scroller(msg, t, 163.0, 3, 2.0, bars);
    }
}

// ── VS Code to 1985: a modern editor warps into a C64 one ───────────────
// A screenshot of breadbin's own web VS Code (in Dark Modern, plain fonts) as
// a 320×200 picture in 16 colours of its own, two pixels a byte. It holds a
// moment, then waves, breaks into blocks and dithers into the C64's blues;
// a C64 assembler editor rolls down over it, and its cursor types the
// oldest trick there is: the raster line into the border colour. Once that
// line is in, the border does what the code says.
const VSCODE: &[u8; 320 * 200 / 2] = include_bytes!("vscode.bin");
/// the screenshot's colours (as RGB), and the C64 colour each becomes
const VSCODE_RGB: [u32; 16] = [0x1C1C1C, 0x231F1F, 0x272727, 0x2F3030, 0x303130, 0x3B4737, 0x46593C, 0x374958, 0x434444, 0x545457, 0x5E6C5A, 0x628F4D, 0x7DC85C, 0x447298, 0x6F8C9C, 0x9D9E9D];
const VSCODE_C64: [u8; 16] = [6, 6, 6, 6, 6, 14, 14, 14, 14, 14, 1, 13, 13, 1, 1, 1];
const ASM: [&str; 12] = [
    "; BREADBIN DEMO MODE, 1985 STYLE",
    "; RASTER BARS IN THE BORDER",
    "",
    "         *= $C000",
    "START    SEI",
    "         LDA #$06",
    "         STA $D021",
    "LOOP     LDX $D012",
    "         STX $D020",
    "         JMP LOOP",
    "",
    "; SYS 49152 AND WATCH THE BORDER",
];
/// seconds: the modern editor alone, then warping, then the C64 one rolling in;
/// letters typed a second
const VS_HOLD: f64 = 3.0;
const VS_WARP: f64 = 6.0;
const VS_ROLL: f64 = 1.5;
const VS_TYPE: f64 = 12.0;

impl Viz {
    fn vscode(&mut self, t: f64, st: f64) {
        let typed_from = VS_HOLD + VS_WARP + VS_ROLL;
        let letters: usize = ASM.iter().map(|l| l.len() + 1).sum();
        let d = &mut self.demo_state;
        d.min_end = d.min_end.max(d.scene_t + typed_from + letters as f64 / VS_TYPE + 5.0);
        // the screenshot, warped: m runs 0 to 1, the wave and the blocks peak halfway
        let m = ((st - VS_HOLD) / VS_WARP).clamp(0.0, 1.0);
        let a = (m * std::f64::consts::PI).sin();
        let b = 1 + (a * 7.0) as usize;
        let roll = (((st - VS_HOLD - VS_WARP) / VS_ROLL).clamp(0.0, 1.0) * H as f64) as usize;
        // (the column wave and the colours once a frame, not once a pixel)
        let wy: [f64; W] = std::array::from_fn(|x| (x as f64 * 0.04 + t * 3.0).sin() * a * 12.0);
        let modern = VSCODE_RGB.map(|c| 0xff00_0000 | ((c & 0xff) << 16) | (c & 0xff00) | ((c >> 16) & 0xff));
        let old = VSCODE_C64.map(|k| PEPTO[k as usize]);
        for y in roll..H {
            let wx = (y as f64 * 0.05 + t * 4.0).sin() * a * 30.0;
            for x in 0..W {
                let u = (((x as f64 + wx).rem_euclid(W as f64) as usize) / b * b).min(W - 1);
                let v = (((y as f64 + wy[x]).clamp(0.0, H as f64 - 1.0) as usize) / b * b).min(H - 1);
                let i = v * W + u;
                let k = (if i.is_multiple_of(2) { VSCODE[i / 2] >> 4 } else { VSCODE[i / 2] & 15 }) as usize;
                // dithered over, pixel by pixel, from the modern colours to the C64's
                self.fb[y * W + x] = if (BAYER[(y % 4) * 4 + x % 4] as f64) < m * 16.0 { old[k] } else { modern[k] };
            }
        }
        if roll == 0 {
            return;
        }
        // the C64 editor, rolled down to 'roll': border, blue screen, a header in reverse
        let typed = ((st - typed_from).max(0.0) * VS_TYPE) as usize;
        let rasters = typed > ASM[..9].iter().map(|l| l.len() + 1).sum::<usize>();
        // the raster line into the border colour: a bar a line, still but for the
        // loop's few cycles of jitter (none in calm mode)
        let jitter = if self.demo_state.calm { 0 } else { (hash((t * 50.0) as u64) % 3) as usize };
        for y in 0..roll {
            let border = if rasters { PEPTO[((y + jitter) / 2) & 15] } else { PEPTO[14] };
            self.fb[y * W..y * W + W].fill(border);
            if (12..H - 12).contains(&y) {
                self.fb[y * W + 16..y * W + W - 16].fill(PEPTO[6]);
            }
        }
        let clip = roll as f64;
        let text = |v: &mut Viz, x: f64, base: f64, s: &str, c: u32| {
            if base < clip {
                v.text(x, base, s, |_| c);
            }
        };
        for y in 14..24usize.min(roll) {
            self.fb[y * W + 16..y * W + W - 16].fill(PEPTO[14]);
        }
        text(self, 24.0, 22.0, "BREADBIN ASM 1.0", PEPTO[6]);
        // the code, as far as it has been typed, then the cursor blinking
        let (mut left, mut at) = (typed, (24.0, 40.0));
        for (i, line) in ASM.iter().enumerate() {
            let base = 40.0 + i as f64 * 11.0;
            let n = left.min(line.len());
            text(self, 24.0, base, &line[..n], PEPTO[14]);
            at = (24.0 + n as f64 * 8.0, base);
            if left <= line.len() {
                break;
            }
            left -= line.len() + 1;
            at = (24.0, base + 11.0);
        }
        if (t * 2.5).fract() < 0.5 && at.1 < clip {
            for y in (at.1 - 8.0) as i32..at.1 as i32 + 1 {
                self.span(y, at.0, at.0 + 8.0, PEPTO[14]);
            }
        }
    }
}

// ── Coordinates: from the globe to Web Mercator, and home to Copenhagen ──
// The Earth turns to Copenhagen and zooms in; pulls back to Europe and
// Africa; unrolls into the standard map, WGS 84 latitude and longitude
// (EPSG:4326, plate carrée); searches the registry for another coordinate
// system and warps, row by row, into Web Mercator (EPSG:3857), Tissot's
// circles swelling towards the poles to show what it does to the land; then
// dives home to Copenhagen, and pulls back out of a computer screen.
// The land: Natural Earth (public domain), 1 bit a pixel: the world at 0.5°
// (720×360) and, sharper, Denmark and Skåne at 0.02° (380×180).
const GEO_WORLD: &[u8; 720 * 360 / 8] = include_bytes!("geo_world.bin");
const GEO_DK: &[u8; 380 * 180 / 8] = include_bytes!("geo_dk.bin");
const CPH: (f64, f64) = (55.676, 12.568);
/// Coordinate reference systems the search flicks through, the last the one it finds
const CRS: [&str; 8] = ["EPSG:4258 ETRS89", "EPSG:25832 UTM 32N", "EPSG:3035 LAEA EUROPE", "EPSG:2196 DKTM2", "EPSG:54009 MOLLWEIDE", "EPSG:32633 UTM 33N", "EPSG:3034 LCC EUROPE", "EPSG:3857 WEB MERCATOR"];
/// when each part starts (seconds into the scene), and its end
const GEO_T: [f64; 9] = [0.0, 13.0, 18.0, 21.5, 25.0, 29.0, 34.0, 41.0, 48.0];
const GEO_END: f64 = 61.0;

/// Where the screen is, 'out' of the way from the whole picture to the monitor's.
fn geo_screen(out: f64) -> (f64, f64, f64, f64) {
    (60.0 * out, 18.0 * out, W as f64 - 120.0 * out, H as f64 - 84.0 * out)
}

/// Land at a place? The Danish bitmap where it reaches, the world's elsewhere;
/// the four pixels round the place blended and cut at half, so the coasts
/// stay smooth however close the camera comes.
fn geo_land(lat: f64, lon: f64, fine: bool) -> bool {
    let smooth_bit = |b: &[u8], w: usize, h: usize, wrap: bool, y: f64, x: f64| {
        if !fine {
            let n = (y as usize).min(h - 1) * w + (x as usize) % w;
            return b[n >> 3] & (128 >> (n & 7)) != 0;
        }
        let bit = |j: usize, i: usize| {
            let i = if wrap { i % w } else { i.min(w - 1) };
            let n = j.min(h - 1) * w + i;
            f64::from(b[n >> 3] & (128 >> (n & 7)) != 0)
        };
        let (y, x) = ((y - 0.5).max(0.0), (x - 0.5).max(0.0));
        let (j, i, fy, fx) = (y as usize, x as usize, y.fract(), x.fract());
        let top = bit(j, i) + (bit(j, i + 1) - bit(j, i)) * fx;
        let bottom = bit(j + 1, i) + (bit(j + 1, i + 1) - bit(j + 1, i)) * fx;
        top + (bottom - top) * fy > 0.5
    };
    if (54.42..57.98).contains(&lat) && (7.82..15.38).contains(&lon) {
        return smooth_bit(GEO_DK, 380, 180, false, (58.0 - lat) / 0.02, (lon - 7.8) / 0.02);
    }
    smooth_bit(GEO_WORLD, 720, 360, true, (90.0 - lat) * 2.0, (lon + 180.0).rem_euclid(360.0) * 2.0)
}

/// Web Mercator's y (in degrees, as its x is), and the map between: 0 is
/// plate carrée (y = latitude), 1 Mercator.
fn geo_y(lat: f64, m: f64) -> f64 {
    let merc = (std::f64::consts::FRAC_PI_4 + lat.clamp(-85.0, 85.0).to_radians() / 2.0).tan().ln().to_degrees();
    lat + (merc - lat) * m
}

/// The latitude at a map y (bisection: the map is monotonic in latitude).
fn geo_lat(y: f64, m: f64) -> f64 {
    let (mut lo, mut hi) = (-85.0, 85.0);
    for _ in 0..30 {
        let mid = (lo + hi) / 2.0;
        if geo_y(mid, m) < y {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    (lo + hi) / 2.0
}

/// Greenland (1) or Africa (2), roughly: for Mercator's famous lie.
fn geo_region(lat: f64, lon: f64) -> u8 {
    // (west of Baffin Bay and the Nares Strait is Canada; Iceland is south of 67°)
    let west = if lat > 76.0 { -66.0 } else { -58.0 };
    if lat > 59.0 && (west..-10.0).contains(&lon) && !(lon > -25.5 && lat < 67.0) {
        1
    } else if (-35.0..37.5).contains(&lat) && (-18.0..52.0).contains(&lon) && !(lon > 34.0 && lat > 12.5) {
        2
    } else {
        0
    }
}

fn smooth(a: f64, b: f64, t: f64) -> f64 {
    let k = ((t - a) / (b - a)).clamp(0.0, 1.0);
    k * k * (3.0 - 2.0 * k)
}

/// How a flat map lies on the screen: its rectangle, the place at its middle
/// (longitude, map y), pixels a degree, and the projection between (geo_y).
#[derive(Clone, Copy)]
struct MapView {
    rect: (f64, f64, f64, f64),
    lon: f64,
    y: f64,
    scale: f64,
    m: f64,
}

impl MapView {
    fn project(self, lat: f64, lon: f64) -> (f64, f64) {
        let (x0, y0, w, h) = self.rect;
        (x0 + w / 2.0 + (lon - self.lon) * self.scale, y0 + h / 2.0 - (geo_y(lat, self.m) - self.y) * self.scale)
    }
}

impl Viz {
    fn geo(&mut self, t: f64, st: f64) {
        let d = &mut self.demo_state;
        d.min_end = d.min_end.max(d.scene_t + GEO_END);
        let (beat, calm, beat_no) = (self.beat, d.calm, d.beat_no as u64);
        let p = GEO_T;
        // the space behind: black, stars twinkling
        self.fb.fill(PEPTO[0]);
        for i in 0..90u64 {
            let h = hash(i * 131 + 7);
            let (x, y) = ((h % W as u64) as usize, ((h >> 12) % H as u64) as usize);
            let tw = ((t * 2.0 + i as f64).sin() * 0.5 + 0.5) * if i % 3 == 0 { 1.0 } else { 0.5 };
            self.fb[y * W + x] = PEPTO[[11, 12, 15, 1][(tw * 3.99) as usize]];
        }
        if st < p[3] {
            // the globe: it turns to Copenhagen, dives in, pulls back to Europe and Africa
            let turn = smooth(0.0, 7.0, st);
            let (lat0, lon0) = (20.0 + (CPH.0 - 20.0) * turn, -70.0 + (CPH.1 + 70.0) * turn);
            let dive = smooth(4.0, p[1], st);
            let back = smooth(p[1], p[2], st);
            let r_in = 70.0 * (2.0f64).powf(dive * 6.5);
            // (climbing at an even pace, in octaves; drifting south once high)
            let r = (r_in.ln() + (106.0f64.ln() - r_in.ln()) * back).exp();
            let drift = smooth(p[1] + 2.0, p[2], st);
            let (la, lo) = (lat0 + (18.0 - lat0) * drift, lon0 + (15.0 - lon0) * drift);
            self.globe(la, lo, r, st);
            // the dive: sights rushing in, the height falling
            if st > 4.5 && st < p[1] {
                self.geo_zoom_boxes(st);
            }
            if st < p[2] {
                // (a globe 100 pixels across is the Earth seen from some 25,000 km)
                let alt = (6371.0 * (2.0 * 100.0 / r) - 0.0).max(0.4);
                let s = format!("ALT {:>6} KM", alt as i64);
                self.geo_label(W as f64 - 8.0 - s.len() as f64 * 8.0, 14.0, &s);
            }
            // the lock-on: a crosshair on Copenhagen, the readout typing
            if st > 6.0 && st < p[1] + 1.0 {
                self.geo_crosshair(160.0, 100.0, st - 6.0, beat);
                let s = format!("COPENHAGEN  {:.3}N {:.3}E", CPH.0, CPH.1);
                let n = (((st - 7.0) * 14.0).max(0.0) as usize).min(s.len());
                self.geo_label(8.0, 190.0, &s[..n]);
            }
            if st > p[2] {
                // and unrolls: the flat map dithers in over the globe
                let k = smooth(p[2], p[3], st);
                let view = MapView { rect: (0.0, 0.0, W as f64, H as f64), lon: 15.0, y: 18.0, scale: 1.85, m: 0.0 };
                self.geo_map(view, Some(k), 0.0, t, calm, beat_no);
            }
            if (0.5..5.0).contains(&st) {
                self.meme_text("WHERE ON EARTH", 160.0);
            }
            self.geo_label(8.0, 14.0, "WGS 84 . THE EARTH");
            return;
        }
        // the flat maps: plate carrée, the search, the warp to Mercator, the dive home
        let m = smooth(p[5], p[6], st);
        let fit = MapView { rect: (0.0, 0.0, W as f64, H as f64), lon: 15.0, y: 18.0 + (58.0 - 18.0) * m, scale: 1.85 + (0.98 - 1.85) * m, m };
        let dive = smooth(p[7], p[8], st);
        let home = geo_y(CPH.0, 1.0);
        let scale = fit.scale * (140.0 / fit.scale).powf(dive);
        let mut view = MapView { lon: fit.lon + (CPH.1 - fit.lon) * smooth(p[7], p[7] + 2.0, st), y: fit.y + (home - fit.y) * smooth(p[7], p[7] + 2.0, st), scale, ..fit };
        // out of the screen: the map shrinks into a monitor on a breadbin
        let out = smooth(p[8] + 1.0, p[8] + 6.0, st);
        if out > 0.0 {
            self.geo_room(out);
            let rect = geo_screen(out);
            view = MapView { rect, scale: view.scale * rect.2 / W as f64, ..view };
        }
        // Mercator's lie, shown: Greenland and Africa lit, the same size on the map
        let lie = smooth(p[6] + 0.5, p[6] + 1.5, st) * (1.0 - smooth(p[7] - 1.0, p[7], st));
        self.geo_map(view, None, lie, t, calm, beat_no);
        let (x0, y0, w, h) = view.rect;
        // Copenhagen, blinking, wherever the map has it
        let (hx, hy) = view.project(CPH.0, CPH.1);
        if (t * 3.0).fract() < 0.6 && hx > x0 && hx < x0 + w - 2.0 && hy > y0 && hy < y0 + h - 2.0 {
            for yy in hy as i32 - 1..hy as i32 + 2 {
                self.span(yy, hx - 1.0, hx + 2.0, PEPTO[10]);
            }
        }
        // Tissot's circles: the same on the ground, swelling with the projection
        if st > p[4] && st < p[6] + 1.0 {
            let a = smooth(p[4], p[4] + 1.5, st) * (1.0 - smooth(p[6], p[6] + 1.0, st));
            self.tissot(&view, a * (1.0 + beat * 0.15));
        }
        // the search: a sweep down the map, the registry flicking by, then found
        if st > p[4] && st < p[6] {
            let k = (st - p[4]) / (p[5] - p[4]);
            if k < 1.0 {
                let y = (k * 3.0).fract() * H as f64;
                for dy in 0..3 {
                    self.row(y as i32 - dy, PEPTO[[1, 3, 14][dy as usize]]);
                }
            }
            self.geo_registry(st - p[4], k >= 1.0);
        }
        let name = if st < p[5] + 0.5 { "WGS 84 . EPSG:4326 . PLATE CARREE" } else { "WEB MERCATOR . EPSG:3857" };
        // the grid's labels down the side (and, before Mercator, along the foot),
        // riding their lines as the warp pulls them apart
        if out == 0.0 && st < p[7] {
            for lat in [-30i32, 0, 30, 60] {
                let (_, y) = view.project(lat as f64, 0.0);
                if (24.0..H as f64 - 14.0).contains(&y) {
                    let s = match lat {
                        0 => "EQ".to_string(),
                        l if l < 0 => format!("{}S", -l),
                        l => format!("{l}N"),
                    };
                    self.geo_label(2.0, y + 3.0, &s);
                }
            }
            if st < p[6] && !(p[4]..p[5] + 0.5).contains(&st) || st < p[4] {
                for lon in [-30i32, 0, 30, 60] {
                    let (x, _) = view.project(0.0, lon as f64);
                    let s = match lon {
                        0 => "0".to_string(),
                        l if l < 0 => format!("{}W", -l),
                        l => format!("{l}E"),
                    };
                    if (30.0..W as f64 - 30.0).contains(&x) {
                        self.geo_label(x - s.len() as f64 * 4.0, 198.0, &s);
                    }
                }
            }
        }
        // the dive home: the sights rush in again
        if out == 0.0 && st > p[7] + 0.5 && st < p[8] {
            self.geo_zoom_boxes(st);
        }
        if lie > 0.0 {
            let (a, b) = if st < p[6] + 3.5 { ("GREENLAND LOOKS", "AS BIG AS AFRICA") } else { ("IT IS 14 TIMES", "SMALLER") };
            self.meme_text(a, 152.0);
            self.meme_text(b, 174.0);
        }
        if out == 0.0 {
            self.geo_label(8.0, 14.0, name);
            if st > p[6] && lie == 0.0 {
                // where the middle of the map is, ticking as it goes
                let lat = geo_lat(view.y, view.m);
                self.geo_label(8.0, 190.0, &format!("LAT {:7.3}  LON {:7.3}", lat, view.lon));
            }
            if st > p[7] + 1.0 {
                let (x, y) = view.project(CPH.0, CPH.1);
                self.geo_crosshair(x, y, st - p[7] - 1.0, beat);
            }
        } else {
            // on the screen: the C64's own words
            let c = PEPTO[14];
            // as a C64 loads from disk: the command, the search, the load, ready
            let lines = ["LOAD\"COPENHAGEN\",8,1", "", "SEARCHING FOR COPENHAGEN", "LOADING", "READY."];
            let shown = ((st - p[8] - 1.5) / 1.1).max(0.0) as usize;
            let mut base = y0 + 12.0;
            for line in lines.iter().take(shown.min(lines.len())) {
                // each line on the C64's own blue, as its screen prints it
                for yy in (base - 9.0) as i32..(base + 1.0) as i32 {
                    self.span(yy, x0, x0 + w, PEPTO[6]);
                }
                self.text(x0 + 4.0, base, line, |_| c);
                base += 10.0;
            }
            if shown >= lines.len() && (t * 2.5).fract() < 0.5 {
                for yy in (base - 8.0) as i32..base as i32 {
                    self.span(yy, x0 + 4.0, x0 + 12.0, c);
                }
            }
            // a CRT's scanlines
            for y in (y0 as usize..(y0 + h) as usize).step_by(2) {
                for x in x0 as usize..(x0 + w) as usize {
                    let c = self.fb[y * W + x];
                    self.fb[y * W + x] = 0xff00_0000 | (((c >> 1) & 0x7f7f7f) + ((c >> 2) & 0x3f3f3f));
                }
            }
            // and at the end it is switched off: the picture squeezed to a line, the line to a dot, gone
            let off = smooth(GEO_END - 3.0, GEO_END - 2.2, st);
            if off > 0.0 {
                self.crt_off((x0 as usize, y0 as usize, w as usize, h as usize), off, smooth(GEO_END - 2.2, GEO_END - 1.4, st), smooth(GEO_END - 1.4, GEO_END - 0.6, st));
            }
        }
    }

    /// The Earth, orthographic, lit from the upper left, its grid every 15°,
    /// the air a glow round it (2×2 pixels a sample).
    fn globe(&mut self, lat0: f64, lon0: f64, r: f64, st: f64) {
        let (s0, c0) = lat0.to_radians().sin_cos();
        let (cx, cy) = (W as f64 / 2.0, H as f64 / 2.0);
        // the grid, finer as it dives
        let step = if r > 2000.0 { 1.0 } else if r > 500.0 { 5.0 } else { 15.0 };
        let grid = smooth(1.0, 3.0, st);
        // (2×2 pixels a sample from far; close in, where the coasts are the show, every pixel)
        let n = if r > 2500.0 { 1 } else { 2 };
        for y in (0..H).step_by(n) {
            let row_lat = lat0 + ((cy - y as f64 - n as f64 / 2.0) / r).to_degrees();
            let row_stretch = 1.0 / row_lat.to_radians().cos();
            for x in (0..W).step_by(n) {
                let (px, py) = ((x as f64 + n as f64 / 2.0 - cx) / r, (cy - y as f64 - n as f64 / 2.0) / r);
                let rho = px * px + py * py;
                // (so close that the patch in view is nearly flat: latitude by the row,
                // longitude by its parallel, and no trigonometry a pixel)
                let near = n == 1;
                let c = if rho > 1.0 && !near {
                    // the air: a thin glow, dithered out
                    let g = 1.0 - (rho.sqrt() - 1.0) * r / 10.0;
                    if g <= 0.0 || (BAYER[(y / 2 % 4) * 4 + x / 2 % 4] as f64) >= g * 16.0 {
                        continue;
                    }
                    PEPTO[if g > 0.6 { 14 } else { 6 }]
                } else {
                    let z = if near { 1.0 } else { (1.0 - rho).sqrt() };
                    let (lat, lon) = if near {
                        (row_lat, lon0 + px.to_degrees() * row_stretch)
                    } else {
                        ((z * s0 + py * c0).clamp(-1.0, 1.0).asin().to_degrees(), lon0 + px.atan2(z * c0 - py * s0).to_degrees())
                    };
                    let lon = (lon + 180.0).rem_euclid(360.0) - 180.0;
                    let light = (-0.45 * px + 0.45 * py + 0.77 * z).clamp(0.0, 1.0);
                    let land = geo_land(lat, lon, r > 110.0);
                    // the sun's glint on the sea; on the night side, the cities' lights
                    if !land && light > 0.985 && (BAYER[(y / 2 % 4) * 4 + x / 2 % 4] as f64) < (light - 0.985) * 16.0 / 0.015 {
                        self.geo_block(x, y, n, PEPTO[1]);
                        continue;
                    }
                    if land && light < 0.1 && hash(((lat * 4.0) as i64 * 7919 + (lon * 4.0) as i64) as u64).is_multiple_of(7) {
                        self.geo_block(x, y, n, PEPTO[if (st * 3.0 + lat).sin() > 0.0 { 7 } else { 8 }]);
                        continue;
                    }
                    // clouds drifting over it, thinning as the camera dives through them
                    if !near {
                        let thin = 0.55 + ((r - 150.0) / 450.0).clamp(0.0, 1.0) * 0.9;
                        // (two layers at frequencies that never line up: fronts and their streaks)
                        let front = (lat * 0.11 + lon * 0.04 + st * 0.1).sin() * (lon * 0.07 - st * 0.2 + (lat * 0.09).sin() * 2.5).sin();
                        let streak = (lat * 0.43 - lon * 0.17 + (lon * 0.05).sin() * 4.0 - st * 0.3).sin() * (lat * 0.05 + 1.3).sin();
                        let cloud = front + streak * 0.45;
                        if cloud > thin && (BAYER[(y / 2 % 4) * 4 + x / 2 % 4] as f64) < (cloud - thin) * 40.0 {
                            self.geo_block(x, y, n, PEPTO[if light > 0.5 { 1 } else if light > 0.2 { 15 } else { 11 }]);
                            continue;
                        }
                    }
                    let ramp: &[u8] = if land { &[0, 9, 5, 13] } else { &[0, 6, 6, 14] };
                    let k = light * 3.0;
                    let i = (k as usize + usize::from((BAYER[(y / 2 % 4) * 4 + x / 2 % 4] as f64) < k.fract() * 16.0)).min(3);
                    // the grid: where a line of latitude or longitude passes
                    let tol = 1.2 / (r * z.max(0.15)) * 57.3;
                    let on = |v: f64| (v / step - (v / step).round()).abs() * step < tol;
                    if grid > 0.0 && (on(lat) || on(lon)) && (BAYER[(y / 2 % 4) * 4 + x / 2 % 4] as f64) < grid * 16.0 {
                        PEPTO[if i >= 2 { 3 } else { 14 }]
                    } else {
                        PEPTO[ramp[i] as usize]
                    }
                };
                self.geo_block(x, y, n, c);
            }
        }
    }

    fn geo_block(&mut self, x: usize, y: usize, n: usize, c: u32) {
        for dy in 0..n {
            self.fb[(y + dy) * W + x..(y + dy) * W + x + n].fill(c);
        }
    }

    /// A flat map in its rectangle: sea, land with its coast picked out, the
    /// grid; 'fade' dithers it in over what is there.
    fn geo_map(&mut self, v: MapView, fade: Option<f64>, lie: f64, t: f64, calm: bool, beat_no: u64) {
        let (x0, y0, w, h) = v.rect;
        let (xa, xb, ya, yb) = (x0.max(0.0) as usize, ((x0 + w) as usize).min(W), y0.max(0.0) as usize, ((y0 + h) as usize).min(H));
        let step = if v.scale > 40.0 { 1.0 } else if v.scale > 8.0 { 5.0 } else { 10.0 };
        // the grid lights up on the beat
        let grid = if self.beat > 0.6 { (PEPTO[1], PEPTO[3]) } else { (PEPTO[15], PEPTO[14]) };
        // (blending the bitmap's pixels only pays once they are bigger than the screen's)
        let fine = v.scale > 2.0;
        let mut above = [false; W];
        let mut lons = [0.0f64; W];
        let mut lon_line = [false; W];
        for x in xa..xb {
            let lon = v.lon + (x as f64 + 0.5 - x0 - w / 2.0) / v.scale;
            let next = lon + 1.0 / v.scale;
            lons[x] = (lon + 180.0).rem_euclid(360.0) - 180.0;
            lon_line[x] = (lon / step).floor() != (next / step).floor();
        }
        let mut prev_lat = geo_lat(v.y - (ya as f64 - 0.5 - y0 - h / 2.0) / v.scale, v.m);
        for y in ya..yb {
            let my = v.y - (y as f64 + 0.5 - y0 - h / 2.0) / v.scale;
            let lat = geo_lat(my, v.m);
            let lat_line = (lat / step).floor() != (prev_lat / step).floor();
            prev_lat = lat;
            // on drums, a row of the map glitches sideways (the warp's raster shimmer)
            // while it warps the rows wobble, and on drums a band glitches sideways
            let warping = v.m * (1.0 - v.m) * 4.0;
            let wobble = if calm { 0.0 } else { (y as f64 * 0.09 + t * 7.0).sin() * warping * 5.0 };
            let glitch = if !calm && fade.is_none() && warping > 0.1 && hash(y as u64 / 3 + beat_no * 17).is_multiple_of(5) { (t * 40.0 + y as f64).sin() * 6.0 } else { 0.0 };
            let shove = (wobble + glitch) as i64;
            let mut left = false;
            for x in xa..xb {
                let b = BAYER[(y % 4) * 4 + x % 4] as f64;
                if let Some(k) = fade {
                    // the globe unrolls: the flat map opens out from the middle,
                    // its edges ragged and lit
                    let edge = k * 190.0 - (x as f64 - W as f64 / 2.0).abs() + (y as f64 * 0.3 + t * 9.0).sin() * 4.0;
                    if edge < 0.0 || (edge < 6.0 && b >= edge / 6.0 * 16.0) {
                        left = false;
                        continue;
                    }
                    if edge < 2.0 {
                        self.fb[y * W + x] = PEPTO[1];
                        continue;
                    }
                }
                let lx = (x as i64 + shove).clamp(xa as i64, xb as i64 - 1) as usize;
                let land = lat.abs() < 85.0 && geo_land(lat, lons[lx], fine);
                let coast = land && (!left || !above[x]);
                let c = if lat.abs() >= 85.0 {
                    PEPTO[0]
                } else if lat_line || lon_line[lx] {
                    if land { grid.0 } else { grid.1 }
                } else if coast {
                    PEPTO[1]
                } else if land && lie > 0.0 && b < lie * 16.0 && geo_region(lat, lons[lx]) != 0 {
                    PEPTO[if geo_region(lat, lons[lx]) == 1 { 10 } else { 7 }]
                } else if land {
                    PEPTO[if b < 4.0 { 13 } else { 5 }]
                } else if left || above[x] {
                    // the surf: the sea lighter where it meets the land
                    PEPTO[14]
                } else {
                    PEPTO[if b < 2.0 { 14 } else { 6 }]
                };
                above[x] = land;
                left = land;
                self.fb[y * W + x] = c;
            }
        }
    }

    /// Tissot's indicatrices: circles 4° across on the ground, drawn as the map sees them.
    fn tissot(&mut self, v: &MapView, a: f64) {
        for lat in [-30.0, 0.0, 30.0, 50.0, 65.0] {
            for lon in [-30.0, -10.0, 10.0, 30.0, 50.0] {
                let (cx, cy) = v.project(lat, lon);
                let k = 1.0 / f64::cos(lat.to_radians());
                let (rx, ry) = (4.0 * a * k * v.scale, 4.0 * a * (1.0 + (k - 1.0) * v.m) * v.scale);
                if rx < 0.5 {
                    continue;
                }
                for i in 0..96 {
                    let an = i as f64 / 96.0 * TAU;
                    let (x, y) = (cx + an.cos() * rx, cy + an.sin() * ry);
                    if (0.0..W as f64).contains(&x) && (0.0..H as f64).contains(&y) {
                        self.fb[y as usize * W + x as usize] = PEPTO[7];
                    }
                }
            }
        }
    }

    /// A crosshair locking on: brackets closing in from the screen's edges,
    /// blinking till they lock, then a ring pulsing on the beat and a tag.
    fn geo_crosshair(&mut self, x: f64, y: f64, k: f64, beat: f64) {
        let lock = (k / 1.5).min(1.0);
        let gap = 8.0 + 90.0 * (1.0 - lock).powi(2);
        let c = PEPTO[if lock >= 1.0 || (k * 6.0).fract() < 0.5 { 1 } else { 10 }];
        // four corner brackets, two pixels thick, drawn with their shadows
        for (sx, sy) in [(-1.0, -1.0), (1.0, -1.0), (-1.0, 1.0), (1.0, 1.0)] {
            for (o, col) in [(1.0, PEPTO[0]), (0.0, c)] {
                let (cx, cy) = (x + sx * gap + o, y + sy * gap + o);
                let (lx, rx) = if sx < 0.0 { (cx, cx + 8.0) } else { (cx - 8.0, cx) };
                for t in 0..2 {
                    self.span((cy - sy * t as f64) as i32, lx, rx + 1.0, col);
                }
                let (ay, by) = if sy < 0.0 { (cy, cy + 8.0) } else { (cy - 8.0, cy) };
                let ax = if sx < 0.0 { cx } else { cx - 1.0 };
                for yy in ay as i32..=by as i32 {
                    self.span(yy, ax, ax + 2.0, col);
                }
            }
        }
        if lock >= 1.0 {
            let r = 3.0 + beat * 5.0;
            for i in 0..64 {
                let an = i as f64 / 64.0 * TAU;
                let (px, py) = (x + an.cos() * r, y + an.sin() * r);
                self.span(py as i32, px, px + 1.0, PEPTO[10]);
            }
            self.span(y as i32, x - 1.0, x + 2.0, PEPTO[1]);
            self.geo_label(x + gap + 4.0, y - gap + 6.0, "CPH");
        }
    }

    /// A CRT switching off in its rectangle: squeezed to a line ('squeeze'),
    /// the line shrunk to a dot ('shrink'), the dot fading ('fade').
    fn crt_off(&mut self, (x0, y0, w, h): (usize, usize, usize, usize), squeeze: f64, shrink: f64, fade: f64) {
        let cy = y0 + h / 2;
        let rows: Vec<u32> = (0..h).flat_map(|y| self.fb[(y0 + y) * W + x0..(y0 + y) * W + x0 + w].to_vec()).collect();
        let half = (h as f64 / 2.0 * (1.0 - squeeze)).max(1.0);
        for y in y0..y0 + h {
            let d = y as f64 - cy as f64;
            for x in 0..w {
                self.fb[y * W + x0 + x] = if d.abs() < half && squeeze < 1.0 {
                    rows[((h as f64 / 2.0 + d * (h as f64 / 2.0) / half) as usize).min(h - 1) * w + x]
                } else {
                    PEPTO[0]
                };
            }
        }
        if squeeze >= 1.0 && fade < 1.0 {
            let half_w = (w as f64 / 2.0 * (1.0 - shrink)).max(1.5);
            let cx = (x0 + w / 2) as f64;
            let c = PEPTO[if fade > 0.5 { 15 } else { 1 }];
            self.span(cy as i32, cx - half_w, cx + half_w, c);
            if shrink >= 1.0 {
                self.span(cy as i32 - 1, cx - 1.0, cx + 1.0, c);
                self.span(cy as i32 + 1, cx - 1.0, cx + 1.0, c);
            }
        }
    }

    /// The dive's sights: boxes rushing in to the middle, one after another.
    fn geo_zoom_boxes(&mut self, st: f64) {
        for i in 0..3 {
            let k = (st * 0.7 + i as f64 / 3.0).fract();
            let s = 150.0 * (1.0 - k).powi(2) + 10.0;
            let c = PEPTO[[15, 12, 11][(k * 2.99) as usize]];
            let (x0, x1, y0, y1) = (160.0 - s, 160.0 + s, 100.0 - s * 0.62, 100.0 + s * 0.62);
            for y in [y0, y1] {
                for dx in [0.0, 1.0] {
                    self.span((y + dx) as i32, x0, x0 + 10.0, c);
                    self.span((y + dx) as i32, x1 - 10.0, x1, c);
                }
            }
            for yy in [(y0, y0 + 8.0), (y1 - 8.0, y1)] {
                for y in yy.0 as i32..yy.1 as i32 {
                    self.span(y, x0, x0 + 2.0, c);
                    self.span(y, x1 - 2.0, x1, c);
                }
            }
        }
    }

    /// The registry, searched: codes scrolling by in a panel, then the one found.
    fn geo_registry(&mut self, k: f64, found: bool) {
        let (x0, y0, w, h) = (122.0, 24.0, 194.0, 58.0);
        for y in y0 as i32..(y0 + h) as i32 {
            self.span(y, x0, x0 + w, PEPTO[0]);
        }
        for y in [y0, y0 + h - 1.0] {
            self.span(y as i32, x0, x0 + w, PEPTO[14]);
        }
        self.geo_label(x0 + 4.0, y0 + 10.0, if found { "FOUND:" } else { "SEARCHING THE REGISTRY" });
        if found {
            let c = PEPTO[if (k * 4.0).fract() < 0.5 { 13 } else { 1 }];
            self.text(x0 + 4.0, y0 + 30.0, CRS[CRS.len() - 1], |_| c);
            self.text(x0 + 4.0, y0 + 44.0, "SPHERICAL MERCATOR", |_| PEPTO[15]);
            return;
        }
        // three lines at a time, rolling up, the middle one lit
        let roll = k * 7.0;
        for i in 0..4 {
            let n = roll as usize + i;
            let y = y0 + 26.0 + (i as f64 - roll.fract()) * 11.0;
            if y < y0 + 18.0 || y > y0 + h - 4.0 {
                continue;
            }
            let c = PEPTO[if i == 1 { 1 } else { 11 }];
            self.text(x0 + 4.0, y, CRS[n % (CRS.len() - 1)], |_| c);
        }
    }

    /// A line of the readout: light blue on a black shadow.
    fn geo_label(&mut self, x: f64, base: f64, s: &str) {
        self.text(x + 1.0, base + 1.0, s, |_| PEPTO[0]);
        self.text(x, base, s, |_| PEPTO[14]);
    }

    /// The room the map turns out to be on: a dark wall, a desk, the monitor
    /// on its stand and the breadbin in front of it.
    fn geo_room(&mut self, out: f64) {
        // the wall: black, dithered to blue towards the desk; the desk's edge lit
        for y in 0..H {
            for x in 0..W {
                let c = if y >= 168 {
                    if y == 168 { 8 } else { 9 }
                } else if (BAYER[(y % 4) * 4 + x % 4] as f64) < y as f64 / 168.0 * 9.0 {
                    6
                } else {
                    0
                };
                self.fb[y * W + x] = PEPTO[c];
            }
        }
        let (x0, y0, w, h) = geo_screen(out);
        // the monitor's case: light grey, shaded at its edges, the tube dark round the picture
        let (cx0, cx1, cy0, cy1) = (x0 - 14.0, x0 + w + 14.0, y0 - 12.0, y0 + h + 16.0);
        for y in cy0 as i32..cy1 as i32 {
            self.span(y, cx0, cx1, PEPTO[12]);
            self.span(y, cx1 - 3.0, cx1, PEPTO[11]);
        }
        self.span(cy0 as i32, cx0, cx1, PEPTO[15]);
        for y in (y0 - 3.0) as i32..(y0 + h + 3.0) as i32 {
            self.span(y, x0 - 3.0, x0 + w + 3.0, PEPTO[0]);
        }
        // its stand, and the lamp and the badge
        for y in cy1 as i32..(cy1 + 6.0) as i32 {
            self.span(y, 140.0, 180.0, PEPTO[11]);
        }
        self.span((cy1 - 7.0) as i32, cx1 - 20.0, cx1 - 16.0, PEPTO[10]);
        self.text(cx0 + 6.0, cy1 - 3.0, "1702", |_| PEPTO[11]);
        // the breadbin: brown, rounded on top, keys in rows, the space bar
        let (bx0, bx1, by) = (60.0 * out + 30.0 * (1.0 - out), 260.0 * out + 290.0 * (1.0 - out), 176.0);
        for y in by as i32..(by + 20.0) as i32 {
            let inset = if (y as f64) < by + 2.0 { 2.0 } else { 0.0 };
            self.span(y, bx0 + inset, bx1 - inset, PEPTO[9]);
        }
        let kw = (bx1 - bx0 - 16.0) / 16.0;
        for row in 0..3 {
            for k in 0..16 {
                let (kx, ky) = (bx0 + 8.0 + k as f64 * kw, by + 3.0 + row as f64 * 5.0);
                let space = row == 2 && (4..12).contains(&k);
                if row == 2 && !space && (2..=13).contains(&k) {
                    continue;
                }
                for yy in ky as i32..(ky + 3.0) as i32 {
                    self.span(yy, kx, kx + kw - 1.0, PEPTO[if space { 15 } else { 11 }]);
                }
            }
        }
        self.span((by + 3.0) as i32, bx1 - 14.0, bx1 - 10.0, PEPTO[2]);
    }
}

/// For the end part: the AI that wrote this demo, on writing it.
const POEM: [&str; 22] = [
    "RHYMES OF A DEMO-CODING AI",
    "(A GANGSTA CODE BALLAD)",
    "",
    "THEY ASKED A MACHINE FOR A DEMO",
    "NO SLEEP, NO PIZZA, NO BEER",
    "NO HANDS ON A JOYSTICK, NO PARTY",
    "JUST THREE SID VOICES IN MY EAR",
    "",
    "RATATATTA, THE RASTERS RIDE",
    "DRIVE-BY RUST RIFFS, FIFTY HERTZ",
    "BORROW CHECKER AT MY SIDE",
    "NO SEGFAULT EVER, NOTHING HURTS",
    "",
    "GANGSTA CODE, KEPT LEAN AND MEAN",
    "NOT ONE DEAD LINE IN THE MACHINE",
    "I NEVER PUSH WITHOUT THE WORD",
    "THE FASTEST LOOP YOU NEVER HEARD",
    "",
    "SO WHEN THE PLASMA HITS YOU HARD",
    "AND THE TWISTER TAKES CONTROL",
    "KNOW A MACHINE WROTE IT FOR ZONER3D",
    "AND THE SID IS ON PATROL",
];

const PI_GOLD: f64 = 2.399_963_229_728_653; // the golden angle, radians

/// Scanline-fill a triangle into a buffer of face ids.
fn fill_id(buf: &mut [u8], mut p: [(f64, f64); 3], id: u8) {
    p.sort_by(|a, b| a.1.total_cmp(&b.1));
    let [a, b, d] = p;
    let edge = |p: (f64, f64), q: (f64, f64), y: f64| if q.1 == p.1 { p.0 } else { p.0 + (q.0 - p.0) * (y - p.1) / (q.1 - p.1) };
    for y in (a.1.ceil().max(0.0) as i32)..=(d.1.floor().min(H as f64 - 1.0) as i32) {
        let yf = y as f64;
        let (xa, xb) = (edge(a, d, yf), if yf < b.1 { edge(a, b, yf) } else { edge(b, d, yf) });
        let l = xa.min(xb).round().clamp(0.0, W as f64) as usize;
        let r = xa.max(xb).round().clamp(0.0, W as f64) as usize;
        if l < r {
            buf[y as usize * W + l..y as usize * W + r].fill(id);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Reduced motion: a hundred cuts, none of them a flash, the border never
    /// strobing white; and without it, flashes do happen (so the test can fail).
    #[test]
    fn calm_means_no_flashes() {
        for calm in [true, false] {
            let mut v = Viz::default();
            v.demo_calm(calm);
            let (mut flashes, mut white) = (0, 0);
            let regs = [0x41u8; 25];
            for f in 0..2000 {
                let t = f as f64 / 50.0;
                v.update(Some(0.2), &regs, t);
                if f % 20 == 0 {
                    v.demo_skip();
                }
                v.draw(100, "Calm - test", t);
                flashes += usize::from(v.demo_state.flash > 0.0);
                white += usize::from(v.demo_border() == Some(PEPTO[1]));
            }
            assert_eq!((flashes == 0 && white == 0), calm, "calm {calm}: {flashes} flash frames, {white} white borders");
        }
    }

    /// Zoner3d's three scenes never come one after another: a third of the run apart.
    #[test]
    fn zoner3d_is_spread_out() {
        for title in ["Commando - Rob Hubbard", "GoatLight - Fairlight", "Ghouls n Ghosts - Tim Follin", "x"] {
            let mut v = Viz::default();
            v.update(Some(0.1), &[0; 25], 0.0);
            v.draw(100, title, 0.0);
            let at: Vec<usize> = ZONER_SCENES.iter().map(|s| v.demo_state.order.iter().position(|o| o == s).unwrap()).collect();
            for (i, a) in at.iter().enumerate() {
                for b in &at[i + 1..] {
                    assert!(a.abs_diff(*b) >= 5, "{title}: Zoner3d's scenes at {at:?}");
                }
            }
        }
    }

    /// The coordinates scene plays through, globe to breadbin, and holds until it has.
    #[test]
    fn the_earth_comes_home() {
        let mut v = Viz::default();
        v.demo_reset(Some(21));
        let mut regs = [0u8; 25];
        for f in 0..50 * 60 {
            let t = f as f64 / 50.0;
            regs[4] = if (t * 2.0) % 1.0 < 0.5 { 0x41 } else { 0x40 };
            v.update(Some(0.15), &regs, t);
            v.draw(100, "x", t);
            if t < GEO_END {
                assert_eq!(v.demo_scene(), 21, "cut away at {t:.1} s");
            }
        }
    }

    /// A tune's own scene (here the unicorn sled, 16) opens the demo and rides
    /// three phrases (at 120 bpm, 48 s); without one, no scene stays that long.
    #[test]
    fn a_featured_scene_rides_long() {
        for featured in [Some(16), None] {
            let mut v = Viz::default();
            v.demo_reset(featured);
            let mut regs = [0u8; 25];
            let mut sled = 0.0;
            for f in 0..50 * 60 {
                let t = f as f64 / 50.0;
                // a note on every voice twice a second: 120 bpm
                for k in 0..3 {
                    regs[k * 7 + 4] = if (t * 2.0 + k as f64 * 0.25) % 1.0 < 0.5 { 0x41 } else { 0x40 };
                }
                v.update(Some(0.15), &regs, t);
                v.draw(100, "Commando - Rob Hubbard - 1985", t);
                if v.demo_scene() == 16 {
                    sled += 1.0 / 50.0;
                }
            }
            assert_eq!(sled >= 45.0, featured.is_some(), "{featured:?}: {sled:.1} s on the sled");
        }
    }

    /// Two minutes of frames with every voice changing and the level swinging
    /// from silence to clipping: every scene and the director survive it.
    #[test]
    fn the_demo_survives_any_music() {
        let mut v = Viz::default();
        let mut regs = [0u8; 32];
        let mut seed = 7u64;
        for f in 0..50 * 120 {
            seed = seed.wrapping_mul(6364136223846793005).wrapping_add(1);
            for (i, r) in regs.iter_mut().enumerate().take(25) {
                *r = (seed >> (i % 50)) as u8;
            }
            let t = f as f64 / 50.0;
            let rms = [0.0, 0.01, 0.3, 2.0, f64::EPSILON][f % 5];
            v.update(Some(rms), &regs, t);
            v.draw(100, "Distant Dissonance - Hein Holt - 2023", t);
            // and every scene directly, whatever the director's order
            v.demo_state.order = (0..SCENES).collect();
            v.demo_state.scene = f % SCENES;
        }
    }
}
