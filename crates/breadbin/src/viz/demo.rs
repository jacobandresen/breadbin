//! Demo mode: a procedurally directed demo that follows the tune. A tempo
//! tracker turns the SID's note onsets (gate bits rising) into beats, bars and
//! phrases; on each phrase the director cuts, on the downbeat, to another scene
//! (a homage to a classic effect of a top-rated demo) with a flash or a wipe.
//! Scenes pulse on the beat and on each voice's notes.

use super::{
    ramp, ramp_dither, Viz, BAYER, BORDER_H, BORDER_TOP, H, OPEN_H, PEPTO, RAMP_BLUE, RAMP_CYAN, RAMP_FIRE, RAMP_GREEN, RAMP_GREY, RAMP_PURPLE, RAMP_RED, W,
};
use std::f64::consts::TAU;

/// The scenes, in the order the page names them (viz.js SCENES).
pub const SCENES: usize = 24;
/// The scenes of Zoner3d (the portrait, the orange juice, the beer): spread
/// out over the run, never one after another
const ZONER_SCENES: [usize; 3] = [15, 18, 19];
/// Beats a scene holds at least before the director cuts (two phrases of 4
/// bars of 4); longer while its text is still passing (Demo::min_end).
const PHRASE: i64 = 32;
/// the longest piece of the text a scroller carries in one scene
const CHUNK: usize = 44;
/// how many letters a second a scroller brings on: slow enough to read
const READ_CHARS: f64 = 3.2;
const RAMPS: [&[u8]; 7] = [RAMP_BLUE, RAMP_RED, RAMP_GREEN, RAMP_FIRE, RAMP_CYAN, RAMP_PURPLE, RAMP_GREY];
/// Per-scene energy tier for the energy-aware director:
/// 0 = atmospheric / breakdown, 1 = balanced groove, 2 = high-energy drop.
const ENERGY: [u8; SCENES] = [
    2, // 0: raster_dycp
    0, // 1: starfield
    2, // 2: rotozoom
    2, // 3: tunnel
    2, // 4: kefrens
    2, // 5: twister
    0, // 6: vectors (Gouraud showoff)
    1, // 7: plasma
    2, // 8: glenz
    0, // 9: dot_sphere
    1, // 10: metaballs
    2, // 11: fire
    1, // 12: tech_tech
    1, // 13: bobs
    0, // 14: credits (AI mainframe)
    1, // 15: zoner
    0, // 16: unicorns
    1, // 17: Copenhagen voxel flyover
    0, // 18: orange juice
    0, // 19: beer
    0, // 20: vscode
    0, // 21: geo (Utah teapot -> Copenhagen)
    0, // 22: Copenhagen parallax skyline
    2, // 23: Raytraced Boing Ball + reflective floor
];
/// Whether a scene has text/framing of its own (else an overlay scroller may run over it).
const HAS_TEXT: [bool; SCENES] = [
    true, true, false, false, true, true, true, true, false, true, false, true, true, true, true, true, true, false, true, true, true, true, true,
    true,
];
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
    /// the 512×512 Greater Copenhagen & Øresund voxel elevation + material map
    voxel: Vec<VoxelCell>,
    /// the Utah teapot's 3D mesh (cached once for the coordinates scene)
    teapot: Vec<TeapotTri>,
    /// the music's energy: lately (about a second) against the long run (about 20 s)
    fast: f64,
    slow: f64,
    /// energy-aware song-section tracker: 0 = breakdown/calm, 1 = groove, 2 = drop/peak
    section: u8,
    /// transient pulse (0..1) fired when the tune breaks into a drop
    drop_pulse: f64,
    /// rolling history of recently shown scene indices so energy picks never ping-pong
    recent: Vec<usize>,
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
    /// accented pulse on beat 0 of every 4-beat bar (0..1, decays smoothly)
    downbeat: f64,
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

    /// 0..1 across the current 4-beat bar
    fn bar_phase(&self, t: f64) -> f64 {
        ((self.beat_no.rem_euclid(4) as f64 + self.phase(t)) / 4.0).clamp(0.0, 1.0)
    }

    /// Current 4-beat bar index since the scene began
    fn scene_bar(&self) -> i64 {
        (self.beat_no - self.scene_beat).max(0) / 4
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
        // Prefer drums when present; otherwise use gate onsets or melodic pitch jumps
        // so legato & arpeggiated SID tunes still lock tightly to the groove.
        let onset = if t - self.demo_state.last_drum < 4.0 { drums } else { (self.onsets | self.pitch_hits) != 0 };
        let new_beat = self.demo_state.tempo(onset, t);
        if new_beat && self.demo_state.beat_no.rem_euclid(4) == 0 {
            self.demo_state.downbeat = 1.0;
        } else {
            self.demo_state.downbeat = (self.demo_state.downbeat - 0.055).max(0.0);
        }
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
        // Energy-aware director: tracks composite musical energy (level, active SID
        // voices, percussion & filter cutoff) to classify Breakdown / Groove / Drop.
        let held = d.beat_no - d.scene_beat;
        let active_v = self.gates.iter().filter(|&&g| g).count() as f64 / 3.0;
        let inst_energy = (self.level * 0.45 + active_v * 0.25 + self.kick.max(self.snare) * 0.18 + self.filter * 0.12).clamp(0.0, 1.0);
        d.fast = if d.fast == 0.0 { inst_energy } else { d.fast * 0.96 + inst_energy * 0.04 };
        d.slow = if d.slow == 0.0 { inst_energy } else { d.slow * 0.997 + inst_energy * 0.003 };
        let prev_section = d.section;
        d.section = if d.fast > d.slow * 1.16 && inst_energy > 0.30 {
            2
        } else if d.fast < d.slow * 0.85 || (active_v < 0.35 && self.level < 0.20) {
            0
        } else {
            1
        };
        if prev_section < 2 && d.section == 2 && !d.calm && t - d.start > 2.5 {
            d.drop_pulse = 1.0;
        } else {
            d.drop_pulse = (d.drop_pulse - 0.045).max(0.0);
        }
        let drop = ((self.level > self.avg * 2.1 && self.level > 0.3) || (prev_section == 0 && d.section == 2)) && held >= 10;
        // (and never while a scroller or the credits still have text to show)
        let phrase = if d.featured == Some(d.order[d.scene]) { PHRASE * 3 } else { PHRASE };
        let drop = drop && phrase == PHRASE;
        if std::mem::take(&mut d.skip) || (new_beat && t >= d.min_end && ((held >= phrase && d.beat_no % 4 == 0) || drop)) {
            // Pick the next scene matching the current song section (breakdown / groove / drop),
            // avoiding scenes shown recently so every scene still gets screen time.
            let target = d.section;
            let k = (1..=6)
                .find(|&k| {
                    let s = d.order[(d.scene + k) % SCENES];
                    ENERGY[s] == target && !d.recent.contains(&s)
                })
                .or_else(|| {
                    (1..=6).find(|&k| {
                        let s = d.order[(d.scene + k) % SCENES];
                        ENERGY[s].abs_diff(target) <= 1 && !d.recent.contains(&s)
                    })
                })
                .unwrap_or(1);
            d.scene = (d.scene + k) % SCENES;
            let picked = d.order[d.scene];
            d.recent.push(picked);
            if d.recent.len() > 6 {
                d.recent.remove(0);
            }
            d.overlay = d.rand().is_multiple_of(2);
            d.scene_beat = d.beat_no;
            d.scene_t = t;
            d.shown += 1;
            d.min_end = t;
            match d.rand() % 7 {
                0 if !d.calm => d.flash = 1.0,
                0 => {
                    d.wipe = 1.0;
                    d.wipe_kind = 1;
                }
                k => {
                    d.wipe = 1.0;
                    d.wipe_kind = (k as u8 - 1) % 6;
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
            21 => self.geo(t, st),
            22 => self.cph_skyline(text, t, st),
            _ => self.boing_ball(t),
        }
        if self.demo_state.overlay && !HAS_TEXT[scene] {
            let r = self.ramp_at(t + 3.0, 6.0);
            self.framed_scroller(text, t, 174.0, 2, 4.0, r);
        }
        // Subtle neon oscilloscope burst when the tune hits a musical drop
        if self.demo_state.drop_pulse > 0.25 && !self.demo_state.calm {
            let amp = (self.demo_state.drop_pulse - 0.25) * 34.0;
            self.draw_scope_ribbon(100.0, amp, RAMP_CYAN, t);
        }
        self.build_up(t);
        let age = t - self.demo_state.start;
        let decrunching = self.decruncher_intro(age);
        if !decrunching {
            self.title_card(text, age);
        }
        self.transition();
        if !decrunching {
            self.render_border_lines(scene, t);
            self.render_open_border(scene, t, st, age);
        }
    }

    /// This tune's colour ramp for the stretch of 'secs' seconds holding 't'.
    fn ramp_at(&self, t: f64, secs: f64) -> &'static [u8] {
        RAMPS[((t / secs) as usize + self.demo_state.pal) % RAMPS.len()]
    }

    /// The border in demo mode: the tune's ramp pulsing on kick/beat/downbeat,
    /// strobing white on each beat of a build-up. None outside demo mode.
    pub(super) fn demo_border(&self) -> Option<u32> {
        let d = &self.demo_state;
        if self.last_t - d.drawn_t > 0.2 || !self.playing {
            return None;
        }
        let strobe = !d.calm && d.buildup > 0.0 && d.phase(d.drawn_t) < 0.25;
        // (calm: a steady border, no pulse on the beat)
        let pulse = if d.calm { 0.0 } else { (self.beat * 0.45 + self.kick * 0.3 + d.downbeat * 0.15).min(0.65) };
        Some(if strobe { PEPTO[1] } else { ramp(self.ramp_at(d.drawn_t, 6.0), 0.25 + pulse) })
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

    /// Authentic C64 fastloader + Exomizer/ByteBoozer decruncher intro (`SYS 2064`)
    /// with frantically flashing $D020 multicolor border stripes and sweeping PETSCII
    /// memory-unpack flicker. Skipped automatically when reduced motion (`calm`) is active.
    fn decruncher_intro(&mut self, age: f64) -> bool {
        if self.demo_state.calm || !(0.0..1.55).contains(&age) {
            return false;
        }
        let frame = (age * 50.0) as u64;
        if age < 0.48 {
            // C64 BASIC V2 fastloader boot screen
            self.fb.fill(PEPTO[6]);
            self.border_lines.fill(PEPTO[14]);
            // Subtle fastloader horizontal loader-bar shimmer near top border when loading
            if age > 0.22 {
                for y in 0..BORDER_H {
                    let h = hash(frame * 131 + (y / 3) as u64 * 17);
                    if h.is_multiple_of(5) {
                        self.border_lines[y] = PEPTO[[6, 14, 3, 1][((h >> 8) % 4) as usize]];
                    }
                }
            }
            let lines = [
                (0.00, 16.0, "  **** COMMODORE 64 BASIC V2 ****"),
                (0.03, 32.0, " 64K RAM SYSTEM  38911 BASIC BYTES FREE"),
                (0.08, 52.0, "READY."),
                (0.14, 64.0, "LOAD\"BREADBIN\",8,1"),
                (0.22, 80.0, "SEARCHING FOR BREADBIN"),
                (0.28, 92.0, "LOADING"),
                (0.36, 108.0, "READY."),
                (0.40, 120.0, "SYS 2064"),
            ];
            for (show_at, y, s) in lines {
                if age >= show_at {
                    self.text(4.0, y, s, |_| PEPTO[14]);
                }
            }
            if age < 0.44 {
                // Blinking C64 cursor block aligned cleanly beside active BASIC line
                let (cx, cy) = if age < 0.14 {
                    (4.0, 56)
                } else if age < 0.40 {
                    (4.0, 112)
                } else {
                    (68.0, 113)
                };
                for dy in 0..8 {
                    self.span(cy + dy, cx, cx + 8.0, PEPTO[14]);
                }
            }
            return true;
        }
        if age < 1.42 {
            // Exomizer / ByteBoozer decrunch burst: frantic $D020 multicolor border bars +
            // top-to-bottom 8×8 character RAM decompression sweep over the emerging scene!
            let p = ((age - 0.48) / 0.94).clamp(0.0, 1.0);
            let sweep_row = (p * 26.0) as usize;
            let decrunch_cols: [usize; 10] = [0, 1, 2, 3, 4, 5, 6, 7, 10, 14];
            let mut by = 0;
            while by < BORDER_H {
                let h = hash(frame * 997 + by as u64 * 37 + 11);
                let thick = 1 + (h % 5) as usize;
                let col = PEPTO[decrunch_cols[((h >> 12) as usize) % decrunch_cols.len()]];
                for dy in 0..thick {
                    if by + dy < BORDER_H {
                        self.border_lines[by + dy] = col;
                    }
                }
                by += thick;
            }
            // Character-cell (8×8) color-RAM & PETSCII decompression frontier
            for cy in 0..25 {
                if cy + 2 < sweep_row {
                    continue; // Already unpacked — reveal real scene underneath!
                }
                for cx in 0..40 {
                    let h = hash(frame * 419 + (cy * 40 + cx) as u64 * 19);
                    let active_frontier = cy <= sweep_row + 1;
                    let bg = PEPTO[if active_frontier { decrunch_cols[(h % 10) as usize] } else { [0, 6, 11, 2, 4][(h % 5) as usize] }];
                    let fg = PEPTO[decrunch_cols[((h >> 8) % 10) as usize]];
                    let pat = (h >> 16) as u8;
                    for py in 0..8 {
                        let y = cy * 8 + py;
                        let bits = pat.rotate_left((py as u32) ^ ((h >> 24) as u32 & 7));
                        for px in 0..8 {
                            let x = cx * 8 + px;
                            self.fb[y * W + x] = if (bits >> px) & 1 != 0 { fg } else { bg };
                        }
                    }
                }
            }
            return true;
        }
        // 1.42..1.55s: crisp white raster snap as the decrunched demo launches
        let k = ((1.55 - age) / 0.13).clamp(0.0, 1.0);
        let flash_col = ramp(RAMP_GREY, (0.45 + k * 0.55).min(0.99));
        self.border_lines.fill(flash_col);
        for y in 0..H {
            if ((y as f64 * 0.25 + age * 40.0).sin() * 0.5 + 0.5) < k {
                self.fb[y * W..y * W + W].fill(flash_col);
            }
        }
        true
    }

    /// Per-scanline $D020 raster border (240 lines: 20 top + 200 screen + 20 bottom).
    /// Extends scene raster bars and sky gradients seamlessly out into the CRT border!
    fn render_border_lines(&mut self, scene: usize, t: f64) {
        let d = &self.demo_state;
        if d.calm {
            let base = ramp(self.ramp_at(t, 6.0), 0.22);
            self.border_lines.fill(base);
            return;
        }
        let strobe = d.buildup > 0.0 && d.phase(t) < 0.25;
        if strobe {
            self.border_lines.fill(PEPTO[1]);
            return;
        }
        // Scenes whose scanline background naturally bleeds seamlessly into $D020 border:
        // 0 = raster_dycp, 4 = kefrens: copy center-free raster bands
        // 17 = Copenhagen voxel flyover, 22 = Copenhagen skyline: silky sunset + harbour blue raster gradient
        if matches!(scene, 17 | 22) {
            const SKY: &[u8] = &[0, 6, 4, 2, 8, 10, 7];
            const SEA_BORDER: &[u8] = &[0, 6, 6, 4, 14];
            let hor = if scene == 17 { 74 } else { 146 };
            for y in 0..BORDER_TOP {
                self.border_lines[y] = PEPTO[0];
            }
            for y in 0..H {
                self.border_lines[BORDER_TOP + y] = if y < hor {
                    let f = y as f64 / hor as f64;
                    ramp(SKY, f.powf(1.38) * 0.92)
                } else {
                    let d = (y - hor) as f64 / (H - hor) as f64;
                    ramp(SEA_BORDER, (0.68 - d * 0.45 + self.kick * 0.12).clamp(0.15, 0.92))
                };
            }
            for y in BORDER_TOP + H..BORDER_H {
                self.border_lines[y] = PEPTO[0];
            }
            let pulse = (0.48 + self.beat * 0.35 + self.kick * 0.17).min(0.99);
            let accent = ramp(RAMP_FIRE, pulse);
            self.border_lines[BORDER_TOP - 1] = accent;
            self.border_lines[BORDER_TOP + H] = accent;
        } else if matches!(scene, 0 | 4) {
            let top_c = PEPTO[6];
            let bot_c = PEPTO[0];
            for y in 0..BORDER_TOP {
                self.border_lines[y] = top_c;
            }
            for y in 0..H {
                // Sample clean scanline colour avoiding 1-pixel Bayer checker toggle on edge col 0
                let c0 = self.fb[y * W];
                let c1 = self.fb[y * W + 1];
                self.border_lines[BORDER_TOP + y] = if c0 == c1 { c0 } else { c1 };
            }
            for y in BORDER_TOP + H..BORDER_H {
                self.border_lines[y] = bot_c;
            }
            let pulse = (0.45 + self.beat * 0.35 + self.kick * 0.2).min(0.99);
            let accent = ramp(self.ramp_at(t, 6.0), pulse);
            self.border_lines[BORDER_TOP - 1] = accent;
            self.border_lines[BORDER_TOP + H] = accent;
        } else if scene == 21 {
            // Coordinates / Utah teapot scene: deep C64 blue border with gentle horizon glow
            let pulse = (self.beat * 0.22 + self.kick * 0.15).min(0.45);
            for y in 0..BORDER_H {
                let f = y as f64 / BORDER_H as f64;
                let glow = (1.0 - (f - 0.5).abs() * 2.0).max(0.0).powf(2.0);
                self.border_lines[y] = ramp(RAMP_BLUE, (0.14 + glow * 0.24 + pulse * 0.4).min(0.85));
            }
        } else {
            // Classic C64 $D020 raster bars undulating in the border, driven by the 3 SID voices
            let r = self.ramp_at(t, 6.0);
            let r2 = RAMPS[((t / 6.0) as usize + d.pal + 2) % RAMPS.len()];
            let base_v = (0.14 + self.beat * 0.18 + self.kick * 0.16 + d.downbeat * 0.10).min(0.55);
            for y in 0..BORDER_H {
                self.border_lines[y] = ramp(r, base_v);
            }
            for v in 0..3 {
                let cy = (BORDER_H as f64 * 0.5)
                    + (t * (1.35 + v as f64 * 0.45) + v as f64 * 2.1).sin() * (86.0 + self.voices[v] * 22.0);
                let half = 7.0 + self.voices[v] * 6.0 + self.kick * 3.0;
                let bar_r = if v == 1 { r2 } else { r };
                let y0 = (cy - half).max(0.0) as usize;
                let y1 = ((cy + half) as usize).min(BORDER_H - 1);
                for y in y0..=y1 {
                    let s = (1.0 - (y as f64 - cy).abs() / half).max(0.0);
                    self.border_lines[y] = ramp(bar_r, (0.28 + s * (0.55 + self.voices[v] * 0.16)).min(0.95));
                }
            }
        }
        // Drop shockwave racing down all 240 border lines when the music drops!
        if d.drop_pulse > 0.05 {
            let wave_y = ((1.0 - d.drop_pulse) * BORDER_H as f64) as i32;
            for dy in -6..=6 {
                let yy = wave_y + dy;
                if (0..BORDER_H as i32).contains(&yy) {
                    let s = 1.0 - (dy.abs() as f64 / 7.0);
                    self.border_lines[yy as usize] = ramp(RAMP_CYAN, (0.45 + s * 0.54).min(0.99));
                }
            }
        }
    }

    /// Open top & bottom border sprites and scroller ($D011 RSEL hardware trick).
    /// Top border: 8 bobbing multicolor C64 hardware sprites pulsing to the 3 SID voices.
    /// Bottom border: crisp outlined 1× open-border mini-scroller + live audio edge meters.
    fn render_open_border(&mut self, scene: usize, t: f64, st: f64, age: f64) {
        if !self.demo_state.calm && age < 1.55 {
            return;
        }
        // Keep the final CRT power-off blackout of the Coordinates scene totally dark
        if scene == 21 && st > GEO_END - 1.3 {
            return;
        }
        let r = self.ramp_at(t, 6.0);
        let beat = self.beat;
        let kick = self.kick;
        let voices = self.voices;

        // ── Top open border: 8 classic C64 multicolor sprites (9×9 glowing diamonds/stars)
        const SPRITE: [&str; 9] = [
            "....#....",
            "...#W#...",
            "..#WWW#..",
            ".#WW1WW#.",
            "#WW111WW#",
            ".#WW1WW#.",
            "..#WWW#..",
            "...#W#...",
            "....#....",
        ];
        for i in 0..8 {
            let phase = t * 1.45 + i as f64 * (TAU / 8.0);
            let cx = 160.0 + phase.sin() * 136.0 + (phase * 0.5).cos() * 14.0;
            let v = voices[i % 3];
            let cy = 7.5 + (t * 2.8 + i as f64 * 0.9).sin() * (2.6 + v * 1.1);
            let x0 = cx.round() as i32 - 4;
            let y0 = cy.round() as i32 - 4;
            let c_mid = ramp(r, (0.58 + v * 0.35).min(0.96));
            let c_core = if kick > 0.55 || beat > 0.7 { PEPTO[1] } else { ramp(RAMP_CYAN, 0.85) };
            for (sy, row) in SPRITE.iter().enumerate() {
                for (sx, ch) in row.bytes().enumerate() {
                    let col = match ch {
                        b'#' => PEPTO[0],
                        b'W' => c_mid,
                        b'1' => c_core,
                        _ => continue,
                    };
                    self.open_pixel(false, x0 + sx as i32, y0 + sy as i32, col);
                }
            }
        }

        // ── Bottom open border: authentic $D011 open-border mini-scroller + live scope meters
        const OPEN_MSG: &str =
            "$D011 OPEN BORDER  *  BREADBIN C64 DEMO  *  GREETS TO AKLT & KODEKUNSTNER  *  COPENHAGEN  *  ";
        let span = OPEN_MSG.len() as f64 * 8.0;
        let speed = 38.0;
        let scroll_x = -((t * speed).rem_euclid(span));
        for rep in 0..2 {
            let bx = scroll_x + rep as f64 * span;
            if bx < W as f64 && bx + span > 0.0 {
                self.open_text(true, bx, 3, (25, W as i32 - 25), OPEN_MSG, |gx, gy| {
                    let sheen = 1.0 - ((gy as f64 - 4.0) / 4.8).abs();
                    ramp(r, (0.45 + sheen * 0.45 + (gx * 0.02 + t * 2.0).sin() * 0.1 + beat * 0.12).clamp(0.3, 0.99))
                });
            }
        }
        // Compact live audio oscilloscope edge bars on left & right of bottom open border
        for side in 0..2 {
            let x_start = if side == 0 { 2 } else { W as i32 - 22 };
            for dx in 0..20 {
                let u = if side == 0 { dx as f64 / 20.0 } else { 0.5 + dx as f64 / 40.0 };
                let s = self.scope_at(u, t).abs();
                let h_bar = ((s * 12.0 + kick * 2.0).clamp(1.0, 12.0)) as i32;
                let col = ramp(RAMP_CYAN, (0.48 + s * 0.5).min(0.99));
                // Clear small dark backing behind edge meter so scroller never collides
                for y in 1..OPEN_H as i32 - 1 {
                    self.open_pixel(true, x_start + dx, y, PEPTO[0]);
                }
                let cy = OPEN_H as i32 / 2;
                for dy in -(h_bar / 2)..=(h_bar / 2) {
                    self.open_pixel(true, x_start + dx, cy + dy, col);
                }
            }
        }
    }

    /// The tune's name, composer and year, framed cleanly between glowing copper
    /// rails: rolls open, holds with subtle animated stars and metallic type, then closes.
    fn title_card(&mut self, text: &str, age: f64) {
        let offset = if self.demo_state.calm { 0.0 } else { 1.45 };
        let age = age - offset;
        const SHOW: f64 = 4.6;
        if !(0.0..=SHOW).contains(&age) {
            return;
        }
        // smooth ease-out open and ease-in close
        let k = (age / 0.48).min(1.0).min((SHOW - age) / 0.48).clamp(0.0, 1.0);
        let open = k * k * (3.0 - 2.0 * k);
        let half = (open * 40.0) as i32;
        let mut parts = text.split(" - ");
        let name = parts.next().unwrap_or("").trim();
        let by = parts.next().unwrap_or("").trim();
        let extra = parts.next().unwrap_or("").trim();
        let top_y = 100 - half;
        let bot_y = 100 + half;

        // dark blue-black starry backdrop inside the card (completely occludes scene behind)
        for y in top_y..bot_y {
            let v = 0.14 * (1.0 - ((y - 100).abs() as f64 / 42.0).min(1.0));
            self.row_dither(y, RAMP_BLUE, v);
        }
        for i in 0..26u64 {
            let h = hash(i * 997 + 13);
            let sx = ((h % W as u64) as f64 + age * (8.0 + (i % 4) as f64 * 5.0)).rem_euclid(W as f64);
            let sy = top_y + 4 + ((h >> 16) as i32).rem_euclid((bot_y - top_y - 8).max(1));
            if sy > top_y + 2 && sy < bot_y - 2 {
                self.span(sy, sx, sx + 1.0, PEPTO[if i % 3 == 0 { 14 } else { 11 }]);
            }
        }
        // glowing 4px copper border rails top and bottom
        let pulse = 0.12 * self.beat;
        for (edge, dir) in [(top_y - 3, 1), (bot_y, -1)] {
            for d in 0..4 {
                let s = 1.0 - (d as f64 - 1.5).abs() / 2.2;
                let y = if dir > 0 { edge + d } else { edge + (3 - d) };
                self.row_dither(y, RAMP_FIRE, (0.35 + s * 0.6 + pulse).min(0.99));
            }
        }
        if open < 0.92 {
            return;
        }
        // fit the tune title cleanly without ugly mid-word truncation
        let (scale, max_chars) = if name.chars().count() <= 11 {
            (3, 11)
        } else if name.chars().count() <= 18 {
            (2, 18)
        } else {
            (1, 36)
        };
        let shown_name: String = name.chars().take(max_chars).collect();
        let title_w = (shown_name.chars().count() * 8 * scale) as f64;
        let tx = (W as f64 - title_w) / 2.0;
        let ty = match scale {
            3 => 68.0,
            2 => 72.0,
            _ => 80.0,
        };
        let beat = self.beat;
        let shimmer = age * 2.4;
        self.big_text_outlined(
            tx,
            ty,
            &shown_name,
            scale,
            |gx| (gx * 0.025 - shimmer).sin() * (1.2 + beat * 1.6),
            |gx, gy| {
                let glint = ((gx * 0.02 - shimmer * 1.4).sin() * 0.14).max(0.0);
                ramp(RAMP_FIRE, (0.42 + gy as f64 / 10.0 * 0.52 + glint + beat * 0.08).min(0.99))
            },
        );
        // subtle tapered horizontal rule under the title
        let rule_half = (title_w * 0.42).clamp(48.0, 128.0);
        let ry = if scale == 3 { 104 } else { 98 };
        self.span_dither(ry, 160.0 - rule_half, 160.0 + rule_half, RAMP_CYAN, 0.7 + beat * 0.25);

        let by_line = if !extra.is_empty() && extra.len() <= 8 && by.len() + extra.len() + 3 <= 36 {
            format!("{by} ({extra})")
        } else {
            by.to_string()
        };
        let by_shown: String = by_line.chars().take(38).collect();
        let bx = (W as f64 - by_shown.chars().count() as f64 * 8.0) / 2.0;
        self.text_shadow(bx, ry as f64 + 16.0, &by_shown.to_uppercase(), |x| {
            ramp(RAMP_CYAN, 0.65 + (x * 0.02 + age * 2.0).sin() * 0.2)
        });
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
        let (tunnel, voxel, teapot, calm) = (
            std::mem::take(&mut self.demo_state.tunnel),
            std::mem::take(&mut self.demo_state.voxel),
            std::mem::take(&mut self.demo_state.teapot),
            self.demo_state.calm,
        );
        self.demo_state = Demo { tunnel, voxel, teapot, calm, featured: featured.filter(|&s| s < SCENES), ..Demo::default() };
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
            let kind = self.demo_state.wipe_kind;
            // Kind 4: horizontal scanline shatter (even lines slide left, odd right)
            if kind == 4 {
                let shift = (wipe * wipe * W as f64) as usize;
                let mut line = [0u32; W];
                for y in 0..H {
                    line.copy_from_slice(&self.fb[y * W..y * W + W]);
                    let even = (y / 4) % 2 == 0;
                    for x in 0..W {
                        let dst = if even { x.checked_sub(shift) } else { (x + shift < W).then_some(x + shift) };
                        self.fb[y * W + x] = dst.map_or(PEPTO[0], |i| line[i]);
                    }
                }
                return;
            }
            let r = (1.0 - wipe) * 200.0;
            let cur = (1.0 - wipe) * (W as f64 / 2.0);
            for y in 0..H {
                for x in 0..W {
                    let (hide, edge) = match kind {
                        // 0: venetian blinds with a crisp copper rim
                        0 => {
                            let f = (y % 16) as f64 / 16.0;
                            (f < wipe, (f - wipe).abs() < 0.07)
                        }
                        // 1: ordered 4×4 Bayer dissolve
                        1 => ((BAYER[(y % 4) * 4 + x % 4] as f64) < wipe * 16.0, false),
                        // 2: iris opening from the middle with a glowing ring
                        2 => {
                            let d = ((x as f64 - 160.0).powi(2) + ((y as f64 - 100.0) * 1.2).powi(2)).sqrt();
                            (d > r, (d - r).abs() < 2.2)
                        }
                        // 3: vertical curtains parting from center with bright copper rails
                        3 => {
                            let d = (x as f64 - 160.0).abs();
                            (d > cur, (d - cur).abs() < 2.0)
                        }
                        // 5: diagonal diamond tiles closing/opening across the screen
                        _ => {
                            let tx = ((x % 16) as f64 - 7.5).abs();
                            let ty = ((y % 16) as f64 - 7.5).abs();
                            let cell = ((x / 16) as f64 / 20.0 + (y / 16) as f64 / 13.0) * 0.45;
                            let k = (wipe * 1.45 - cell).clamp(0.0, 1.0);
                            (tx + ty < k * 16.0, false)
                        }
                    };
                    if edge {
                        self.fb[y * W + x] = PEPTO[14];
                    } else if hide {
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

    /// Demoscene headline/scroller glyphs: crisp dark outline + 3D drop shadow
    /// beneath the raster-shaded glyphs, so text pops over any busy effect.
    fn big_text_outlined(&mut self, x: f64, top: f64, s: &str, scale: usize, dy: impl Fn(f64) -> f64, color: impl Fn(f64, usize) -> u32) {
        let d = (scale as f64 * 0.65).clamp(1.0, 2.0);
        // drop shadow + subtle outline offsets
        for &(ox, oy) in &[(d + 1.0, d + 1.0), (d, 0.0), (-d, 0.0), (0.0, d), (0.0, -d)] {
            self.big_text(x + ox, top + oy, s, scale, &dy, |_, _| PEPTO[0]);
        }
        self.big_text(x, top, s, scale, dy, color);
    }

    /// A big scroller across the screen, each letter bouncing on a sine. It moves
    /// at a reading pace: READ_CHARS letters a second, whatever their size; it
    /// comes on at the right edge as its scene starts, with this scene's piece of
    /// the text, and holds the scene until that has passed.
    fn big_scroller(&mut self, text: &str, t: f64, top: f64, scale: usize, bounce: f64, r: &'static [u8]) {
        let d = &mut self.demo_state;
        // Wait for the opening decruncher + title card to close so the first scene's
        // scroller never bleeds behind or above the title card.
        let card_done = if d.calm { 5.6 } else { 6.1 };
        let scroll_from = d.scene_t.max(d.start + card_done);
        let msg = format!("{}  ***  ", chunk(text, d.shown).to_uppercase());
        let span = msg.chars().count() as f64 * 8.0 * scale as f64;
        let speed = READ_CHARS * 8.0 * scale as f64;
        d.min_end = d.min_end.max(scroll_from + (span + W as f64) / speed);
        if t < scroll_from {
            return;
        }
        let x = W as f64 - ((t - scroll_from) * speed) % (span + W as f64);
        let beat = self.beat;
        let lead = self.lead;
        self.big_text_outlined(
            x,
            top,
            &msg,
            scale,
            // kick lifts the wave gently without bouncing letters out of readability
            |gx| (gx * 0.024 + t * 3.1).sin() * bounce * (1.0 + beat * 0.35 + lead * 0.15),
            |gx, gy| {
                // bright metallic sheen running across the glyph rows
                let sheen = 1.0 - ((gy as f64 - 4.2) / 4.8).abs();
                ramp(r, (0.38 + sheen * 0.48 + (gx * 0.015 + t * 1.4).sin() * 0.14).clamp(0.25, 0.99))
            },
        );
    }

    /// A big scroller framed in a sleek dark ribbon with glowing copper top/bottom
    /// trim — keeps text crisp and prevents collisions with foreground geometry.
    fn framed_scroller(&mut self, text: &str, t: f64, top: f64, scale: usize, bounce: f64, r: &'static [u8]) {
        let pad = (bounce + 3.0) as i32;
        let y0 = (top as i32 - pad).max(0);
        let y1 = (top as i32 + (10 * scale) as i32 + pad).min(H as i32 - 1);
        for y in y0..=y1 {
            // darken underlying pixels cleanly (half-black scanline band)
            if y == y0 || y == y1 {
                self.row_dither(y, r, 0.72 + self.beat * 0.25);
            } else {
                self.row(y, PEPTO[0]);
            }
        }
        self.big_scroller(text, t, top, scale, bounce, r);
    }

    // ── Next Level (Performers): raster bars behind a DYCP scroller ─────────

    fn raster_dycp(&mut self, text: &str, t: f64, ph: f64) {
        let (voices, freqs, beat, kick) = (self.voices, self.voice_freq, self.beat, self.kick);
        // smooth Bayer-dithered twilight sky backdrop
        for y in 0..H {
            let f = y as f64 / H as f64;
            let v = 0.04 + (1.0 - (f * 2.0 - 1.0).abs()).powf(1.4) * 0.22;
            self.row_dither(y as i32, RAMP_BLUE, v);
        }
        // subtle drifting background stars
        for i in 0..42u64 {
            let h = hash(i * 613 + 9);
            let sx = ((h % W as u64) as f64 - t * (10.0 + (i % 4) as f64 * 8.0)).rem_euclid(W as f64);
            let sy = ((h >> 16) % (H as u64 - 28) + 8) as i32;
            self.span(sy, sx, sx + 1.0, PEPTO[if i % 3 == 0 { 14 } else { 11 }]);
        }
        // 9 silky Bayer-dithered copper bars (3 per SID voice), vertically influenced by voice pitch
        let bar_ramps = [RAMP_FIRE, RAMP_CYAN, RAMP_PURPLE, RAMP_GREEN, RAMP_RED, RAMP_BLUE];
        for i in 0..9 {
            let v = i % 3;
            let pitch_bias = (0.5 - freqs[v]) * 38.0;
            let cy = 94.0 + pitch_bias * 0.55 + (t * (1.05 + v as f64 * 0.27) + i as f64 * 0.72).sin() * (46.0 + voices[v] * 26.0);
            let half = 6.5 + voices[v] * 5.0 + kick * 2.0;
            let r = bar_ramps[i % bar_ramps.len()];
            for y in (cy - half).max(0.0) as i32..((cy + half) as i32).min(H as i32 - 20) {
                let d = (1.0 - (y as f64 - cy).abs() / half).max(0.0).powf(1.15);
                self.row_dither(y, r, (0.18 + d * (0.68 + voices[v] * 0.16)).min(0.99));
            }
        }
        // bold outlined 3x DYCP scroller cutting cleanly across the copper bars
        self.big_scroller(text, t, 72.0, 3, 22.0, RAMP_FIRE);
        // bottom SID voice equalizer strip + live glowing audio oscilloscope ribbon
        for y in H - 22..H {
            self.row(y as i32, PEPTO[0]);
        }
        let split_y = 177 - ((1.0 - ph) * (beat * 4.0 + kick * 3.0)) as i32;
        self.row_dither(split_y, RAMP_FIRE, 0.85 + beat * 0.14);
        self.row_dither(split_y + 1, RAMP_RED, 0.45 + beat * 0.35);
        for (v, r) in [RAMP_FIRE, RAMP_CYAN, RAMP_GREEN].iter().enumerate() {
            let cx = 56.0 + v as f64 * 104.0;
            let hw = (voices[v] * 44.0 + kick * 4.0).clamp(4.0, 46.0);
            for dy in 0..4 {
                let lit = 1.0 - (dy as f64 - 1.5).abs() / 2.2;
                self.span_dither(194 + dy, cx - hw, cx + hw, r, (0.35 + lit * 0.62).min(0.99));
            }
        }
        self.draw_scope_ribbon(186.0, 7.5 + beat * 2.5, RAMP_CYAN, t);
    }

    // ── The Lab (Elysium): a 3D starfield and a swinging logo ─────────────

    fn starfield(&mut self, text: &str, t: f64, st: f64) {
        let (level, beat, kick, snare, filter) = (self.level, self.beat, self.kick, self.snare, self.filter);
        let stars = &mut self.demo_state.stars;
        if stars.is_empty() {
            let mut s = 0x2545_F491_4F6C_DD1Du64;
            let mut r = || {
                s ^= s << 13;
                s ^= s >> 7;
                s ^= s << 17;
                (s >> 11) as f64 / (1u64 << 53) as f64
            };
            *stars = (0..460).map(|_| [r() * 2.0 - 1.0, r() * 2.0 - 1.0, r()]).collect();
        }
        let speed = 0.28 + level * 0.85 + kick * 0.75 + snare * 0.35;
        for s in stars.iter_mut() {
            s[2] -= speed / 50.0;
            if s[2] <= 0.025 {
                s[2] += 1.0;
            }
        }
        let pts = stars.clone();
        // subtle deep space radial dusk backdrop
        for y in 0..H {
            let d = ((y as f64 - 88.0) / 100.0).abs().min(1.0);
            self.row_dither(y as i32, RAMP_BLUE, (1.0 - d).powi(2) * (0.14 + filter * 0.08));
        }
        let rot = st * 0.28 + (t * 0.5).sin() * 0.12;
        let (sr, cr) = (rot.sin(), rot.cos());
        let trail_boost = 0.02 + kick * 0.045 + snare * 0.035;
        for (idx, [x, y, z]) in pts.into_iter().enumerate() {
            let (rx, ry) = (x * cr - y * sr, x * sr + y * cr);
            let (px, py) = (160.0 + rx / z * 124.0, 88.0 + ry / z * 116.0);
            if !(0.0..W as f64 - 2.0).contains(&px) || !(0.0..H as f64 - 28.0).contains(&py) {
                continue;
            }
            let r_star = if idx % 5 == 0 { RAMP_CYAN } else if idx % 7 == 0 { RAMP_FIRE } else { RAMP_GREY };
            let bright = (1.05 - z).clamp(0.15, 0.99);
            let c = ramp(r_star, bright);
            // warp streak towards center on close stars and drum hits
            if z < 0.55 {
                let zp = (z + trail_boost).min(1.0);
                let (ox, oy) = (160.0 + rx / zp * 124.0, 88.0 + ry / zp * 116.0);
                let steps = ((px - ox).abs().max((py - oy).abs()) as i32).clamp(1, 10);
                let c_tail = ramp(r_star, bright * 0.55);
                for k in 1..=steps {
                    let f = k as f64 / steps as f64;
                    let tx = (px + (ox - px) * f) as i32;
                    let ty = (py + (oy - py) * f) as i32;
                    if (0..W as i32).contains(&tx) && (0..H as i32 - 26).contains(&ty) {
                        self.fb[ty as usize * W + tx as usize] = c_tail;
                    }
                }
            }
            let i = py as usize * W + px as usize;
            self.fb[i] = c;
            if z < 0.36 {
                self.fb[i + 1] = c;
                self.fb[i + W] = c;
                self.fb[i + W + 1] = c;
            }
        }
        // the logo: auto-fitted so it NEVER clips offscreen, bold 3D outline + fire sheen
        let raw_name = text.split(" - ").next().unwrap_or(text).trim();
        let (scale, max_c) = if raw_name.chars().count() <= 8 {
            (4, 8)
        } else if raw_name.chars().count() <= 11 {
            (3, 11)
        } else {
            (2, 17)
        };
        let name: String = raw_name.chars().take(max_c).collect();
        let logo_w = (name.chars().count() * 8 * scale) as f64;
        let margin = 10.0;
        let sway = ((W as f64 - logo_w) / 2.0 - margin).max(0.0);
        let x = (W as f64 - logo_w) / 2.0 + (t * 1.35).sin() * sway;
        let y_top = 56.0 + (4 - scale) as f64 * 6.0 - kick * 4.0;
        self.big_text_outlined(
            x,
            y_top,
            &name,
            scale,
            |gx| (gx * 0.022 + t * 2.2).sin() * (6.0 + beat * 4.5 + kick * 3.0),
            |gx, gy| {
                let glint = ((gx * 0.018 - t * 2.5).sin() * 0.16).max(0.0);
                ramp(RAMP_FIRE, (0.38 + gy as f64 / 10.0 * 0.52 + glint + beat * 0.08).min(0.99))
            },
        );
        // live audio oscilloscope horizon ribbon pulsing across deep space
        self.draw_scope_ribbon(146.0, 14.0 + beat * 6.0 + kick * 5.0, RAMP_CYAN, t);
        self.framed_scroller(text, t, 173.0, 2, 3.0, RAMP_CYAN);
    }

    // ── Coma Light 13 (Oxyron): a rotozoomer over a beveled geometric mosaic ─

    fn rotozoom(&mut self, t: f64, ph: f64) {
        let (beat, kick, voices, filter) = (self.beat, self.kick, self.voices, self.filter);
        let a = t * 0.48 + (t * 0.29).sin() * 0.9;
        let zoom = 0.55 + (t * 0.65).sin() * 0.25 + filter * 0.25 + kick * 0.22;
        let (sa, ca) = (a.sin() * zoom, a.cos() * zoom);
        let r = self.ramp_at(t, 6.0);
        let lift = voices[0] * 0.12 + kick * 0.1;
        let (ox, oy) = (t * 36.0, t * 22.0);
        let pulse_ring = (t * 2.5).sin() * 0.12;
        for y in 0..H {
            let dy = y as f64 - 100.0;
            for x in 0..W {
                let dx = x as f64 - 160.0;
                let u = dx * ca - dy * sa + ox;
                let v = dx * sa + dy * ca + oy;
                // 32×32 beveled geometric emblem tiles with jewel centers & cross filigree
                let tu = u.rem_euclid(32.0);
                let tv = v.rem_euclid(32.0);
                let checker = (((u / 32.0).floor() as i64 + (v / 32.0).floor() as i64) & 1) == 0;
                let cu = (tu - 16.0).abs() / 16.0;
                let cv = (tv - 16.0).abs() / 16.0;
                let bevel = (1.0 - cu.max(cv)).clamp(0.0, 1.0);
                let jewel = (1.0 - (cu * cu + cv * cv).sqrt() * 1.45).clamp(0.0, 1.0).powf(1.4);
                let filigree = if (cu < 0.14 || cv < 0.14) && cu.max(cv) < 0.72 { 0.22 } else { 0.0 };
                let border = if cu > 0.91 || cv > 0.91 { -0.28 } else { 0.0 };
                let val = if checker {
                    0.22 + bevel * 0.32 + jewel * 0.44 + pulse_ring + lift + border
                } else {
                    0.06 + (1.0 - bevel) * 0.18 + filigree + jewel * 0.2 + lift * 0.5 + border
                };
                self.fb[y * W + x] = ramp_dither(r, val.clamp(0.02, 0.99), x, y);
            }
        }
        // glowing Bayer-dithered raster split sweeping down once a beat
        let y = (ph * H as f64) as i32;
        for k in -2..=2 {
            let s = 1.0 - (k as f64).abs() / 3.0;
            self.row_dither(y + k, RAMP_FIRE, (0.35 + s * (0.55 + beat * 0.15)).min(0.99));
        }
    }

    // ── Edge of Disgrace (Booze Design): a luminous tunnel flying into the music ─────

    fn tunnel(&mut self, t: f64) {
        let (beat, kick, level, voices, filter) = (self.beat, self.kick, self.level, self.voices, self.filter);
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
        let (ox, oy) = ((W as f64 / 2.0 - (t * 0.72).sin() * 42.0) as usize, (H as f64 / 2.0 - (t * 0.92).cos() * 26.0) as usize);
        let fly = t * (18.0 + level * 14.0) + kick * 1.4;
        let spin = t * 1.2 + filter * 1.8;
        let pulse_z = (t * 4.0).fract();
        let lut = std::mem::take(&mut self.demo_state.tunnel);
        for y in 0..H {
            for x in 0..W {
                let (d16, a16) = lut[(y + oy) * 2 * W + x + ox];
                let d = d16 as f64 / 16.0;
                let z = 780.0 / d + fly;
                let a = a16 as f64 / 65535.0 * 12.0 + spin;
                // sleek paneled sci-fi tunnel ribs + glowing ring pulses racing forward on beats
                let zf = z.rem_euclid(4.0) / 4.0;
                let af = a.rem_euclid(1.0);
                let panel = if ((z as i64) + (a.floor() as i64)) & 1 == 0 { 0.62 } else { 0.34 };
                let seam = if zf < 0.09 || af < 0.08 { 0.28 } else { 0.0 };
                let ring = (1.0 - ((zf - pulse_z).abs() * 5.0).min(1.0)) * (0.25 + kick * 0.45);
                let sector = voices[(a.floor() as i64).rem_euclid(3) as usize];
                let depth_fade = (d / 135.0).clamp(0.0, 1.0);
                // luminous vanishing-point core glow (instead of a dead black circle)
                let core_glow = (1.0 - (d / 34.0).min(1.0)).powi(2) * (0.55 + self.bass * 0.35 + kick * 0.25);
                let wall = (panel * (0.55 + sector * 0.42) + seam + ring + beat * 0.1) * depth_fade;
                let v = (wall + core_glow).clamp(0.0, 0.99);
                self.fb[y * W + x] = ramp_dither(if core_glow > wall { RAMP_CYAN } else { r }, v, x, y);
            }
        }
        self.demo_state.tunnel = lut;
        // Luminous live X-Y Lissajous phase oscilloscope locked onto the tunnel's vanishing vortex
        let vx = 160.0 + (t * 0.72).sin() * 42.0;
        let vy = 100.0 + (t * 0.92).cos() * 26.0;
        let rad = 24.0 + beat * 9.0 + kick * 7.0 + self.bass * 6.0;
        self.draw_lissajous(vx, vy, rad * 1.15, rad, RAMP_CYAN, t);
    }

    // ── Mojo (Bonzai & Pretzel Logic): Kefrens metallic copper bars ──────────

    fn kefrens(&mut self, text: &str, t: f64) {
        let (beat, kick, voices, freqs, filter) = (self.beat, self.kick, self.voices, self.voice_freq, self.filter);
        // subtle deep midnight backdrop with faint stars
        for y in 24..H - 12 {
            self.row_dither(y as i32, RAMP_BLUE, 0.05 + 0.08 * (1.0 - ((y as f64 - 106.0) / 90.0).abs()).max(0.0));
        }
        let r_main = self.ramp_at(t, 8.0);
        let r_alt = RAMPS[((t / 8.0) as usize + self.demo_state.pal + 2) % RAMPS.len()];
        // each scanline carries over the one above plus one shaded metallic column
        let mut line = [0u32; W];
        let mut has_bar = [false; W];
        let freq_mod = 0.032 + freqs[1] * 0.014;
        for y in 25..H - 12 {
            let k = (y - 25) as f64;
            let x = 160.0
                + (k * freq_mod + t * 2.0).sin() * (68.0 + voices[0] * 36.0 + kick * 12.0)
                + (k * 0.053 - t * 1.35 + filter * 1.5).sin() * (38.0 + voices[1] * 28.0);
            let r = if ((y / 14 + (t * 4.0) as usize) & 1) == 0 { r_main } else { r_alt };
            for i in 0..20 {
                let px = x as i32 - 10 + i;
                if (0..W as i32).contains(&px) {
                    let u = (i as f64 - 9.5) / 10.0;
                    // glossy cylindrical shading with bright left-of-center specular ridge
                    let cyl = (1.0 - u * u).max(0.0).sqrt();
                    let spec = (1.0 - ((u + 0.28) * 2.5).abs()).max(0.0).powi(2) * 0.35;
                    let v = (0.14 + cyl * 0.62 + spec + beat * 0.1).min(0.99);
                    line[px as usize] = ramp_dither(r, v, px as usize, y);
                    has_bar[px as usize] = true;
                }
            }
            for x in 0..W {
                if has_bar[x] {
                    self.fb[y * W + x] = line[x];
                }
            }
        }
        // sleek framed bottom copper rail & framed top scroller
        for y in H - 12..H {
            self.row(y as i32, PEPTO[0]);
        }
        self.row_dither(H as i32 - 13, r_main, 0.85 + beat * 0.14);
        self.row_dither(H as i32 - 12, r_alt, 0.45 + beat * 0.3);
        self.framed_scroller(text, t, 4.0, 2, 1.5, RAMP_CYAN);
    }

    // ── 13:37 (Fairlight): a cut-glass glenz vector with Bayer refraction ────

    fn glenz(&mut self, t: f64) {
        let (beat, kick, level, filter) = (self.beat, self.kick, self.level, self.filter);
        // subtle depth-shaded scrolling diamond backdrop (low contrast so the crystal star glows)
        let sx = (t * 18.0) as i32;
        let sy = (t * 10.0) as i32;
        for y in 0..H {
            let vign = 1.0 - ((y as f64 - 100.0) / 115.0).abs().min(1.0);
            for x in 0..W {
                let c = (((x as i32 + sx).div_euclid(20) + (y as i32 + sy).div_euclid(20)) & 1) == 0;
                let v = if c { 0.16 + vign * 0.14 } else { 0.03 + vign * 0.05 };
                self.fb[y * W + x] = ramp_dither(RAMP_BLUE, v, x, y);
            }
        }
        // orbiting background sparkles synced to lead/snare
        for i in 0..18u64 {
            let ang = t * 0.6 + i as f64 * TAU / 18.0;
            let rad = 72.0 + (t * 1.4 + i as f64).sin() * 24.0 + self.lead * 12.0;
            let px = (160.0 + ang.cos() * rad * 1.35) as i32;
            let py = (100.0 + ang.sin() * rad * 0.8) as i32;
            if (1..W as i32 - 1).contains(&px) && (1..H as i32 - 1).contains(&py) {
                self.fb[py as usize * W + px as usize] = PEPTO[if i % 2 == 0 { 3 } else { 14 }];
            }
        }
        // proportioned 8-faceted crystal star (never clips offscreen)
        let cube: [[f64; 3]; 8] = [[-1., -1., -1.], [1., -1., -1.], [1., 1., -1.], [-1., 1., -1.], [-1., -1., 1.], [1., -1., 1.], [1., 1., 1.], [-1., 1., 1.]];
        const QUADS: [[usize; 4]; 6] = [[0, 1, 2, 3], [5, 4, 7, 6], [4, 0, 3, 7], [1, 5, 6, 2], [4, 5, 1, 0], [3, 2, 6, 7]];
        let (a, b, c) = (t * 0.85, t * 0.58 + kick * 0.28 + filter * 0.5, t * 0.38);
        let rot = |p: [f64; 3]| {
            let (x, y, z) = (p[0], p[1] * a.cos() - p[2] * a.sin(), p[1] * a.sin() + p[2] * a.cos());
            let (x, z) = (x * b.cos() + z * b.sin(), -x * b.sin() + z * b.cos());
            [x * c.cos() - y * c.sin(), x * c.sin() + y * c.cos(), z]
        };
        let size = 37.0 * (1.0 + beat * 0.14 + kick * 0.12 + level * 0.1);
        let proj = |p: [f64; 3]| {
            let k = 4.4 / (4.4 + p[2]);
            (160.0 + p[0] * size * k, 100.0 + p[1] * size * k)
        };
        let tip_scale = 1.78 + self.bass * 0.26;
        let (mut back, mut front) = (vec![0u8; W * H], vec![0u8; W * H]);
        for q in QUADS {
            let corners: Vec<[f64; 3]> = q.iter().map(|&i| rot(cube[i])).collect();
            let mid = [0, 1, 2].map(|k| corners.iter().map(|p| p[k]).sum::<f64>() / 4.0);
            let tip = proj([mid[0] * tip_scale, mid[1] * tip_scale, mid[2] * tip_scale]);
            for i in 0..4 {
                let tri = [proj(corners[i]), proj(corners[(i + 1) % 4]), tip];
                let facing = (tri[1].0 - tri[0].0) * (tri[2].1 - tri[0].1) - (tri[1].1 - tri[0].1) * (tri[2].0 - tri[0].0);
                fill_id(if facing < 0.0 { &mut front } else { &mut back }, tri, 1 + (i % 2) as u8);
            }
        }
        let r = self.ramp_at(t, 6.0);
        for y in 0..H {
            for x in 0..W {
                let i = y * W + x;
                let (f, b) = (front[i] as f64, back[i] as f64);
                if f > 0.0 || b > 0.0 {
                    // cut-glass Bayer shading with glowing highlight on front-only facets
                    let v = match (f > 0.0, b > 0.0) {
                        (true, true) => 0.44 + (f - 1.0) * 0.28 + (b - 1.0) * 0.14 + kick * 0.1,
                        (true, false) => 0.66 + (f - 1.0) * 0.26 + kick * 0.08,
                        _ => 0.22 + (b - 1.0) * 0.16,
                    };
                    self.fb[i] = ramp_dither(r, v.clamp(0.05, 0.99), x, y);
                }
            }
        }
    }

    // ── The Hat (Fairlight & Genesis Project): morphing 3D dot sculptures ────

    fn dot_sphere(&mut self, text: &str, t: f64) {
        let (beat, kick, voices, filter) = (self.beat, self.kick, self.voices, self.filter);
        let bar = self.demo_state.scene_bar() as usize;
        let bp = self.demo_state.bar_phase(t);
        // smooth morph across 4 distinct 3D point-cloud shapes on bar boundaries
        let shape_a = (bar / 2) % 4;
        let shape_b = (shape_a + 1) % 4;
        let morph = if bar % 2 == 1 && bp > 0.65 { smooth(0.65, 1.0, bp) } else { 0.0 };

        // subtle dark space gradient backdrop
        for y in 0..H - 22 {
            let v = 0.08 * (1.0 - ((y as f64 - 84.0) / 96.0).abs()).max(0.0);
            self.row_dither(y as i32, RAMP_BLUE, v);
        }

        let n = 640;
        let golden = PI_GOLD;
        let (a, b) = (t * 0.68, t * 0.44 + filter * 0.6);
        let (sa, ca, sb, cb) = (a.sin(), a.cos(), b.sin(), b.cos());
        let sample_shape = |kind: usize, i: usize| -> (f64, f64, f64) {
            let fi = i as f64;
            let u = (fi + 0.5) / n as f64;
            match kind {
                0 => {
                    // Fibonacci sphere rippling with voice bands
                    let y = 1.0 - 2.0 * u;
                    let r = (1.0 - y * y).sqrt();
                    let th = golden * fi;
                    let wob = 1.0 + voices[i % 3] * 0.18 * (y * 6.0 + t * 4.0).sin() + kick * 0.14;
                    (r * th.cos() * wob, y * wob, r * th.sin() * wob)
                }
                1 => {
                    // 3D Torus pulsing on bass & kick
                    let ring = (i % 32) as f64 / 32.0 * TAU;
                    let tube = (i / 32) as f64 / (n / 32) as f64 * TAU;
                    let rr = 0.78 + 0.36 * tube.cos() * (1.0 + self.bass * 0.25);
                    (rr * ring.cos(), 0.36 * tube.sin() * (1.0 + kick * 0.3), rr * ring.sin())
                }
                2 => {
                    // Double-helix DNA spiral twisting to the melody
                    let strand = if i.is_multiple_of(2) { 0.0 } else { std::f64::consts::PI };
                    let y = (u - 0.5) * 2.0;
                    let ang = u * TAU * 3.0 + strand + t * 1.4;
                    let r = if i % 8 < 2 { (u * 13.0).sin().abs() * 0.55 } else { 0.62 + voices[i % 3] * 0.16 };
                    (r * ang.cos(), y, r * ang.sin())
                }
                _ => {
                    // Starburst harmonic shell
                    let y = 1.0 - 2.0 * u;
                    let r0 = (1.0 - y * y).sqrt();
                    let th = golden * fi;
                    let star = 0.82 + 0.32 * (th * 4.0 + t * 2.0).cos() * (y * 3.0).cos() + kick * 0.16;
                    (r0 * th.cos() * star, y * star, r0 * th.sin() * star)
                }
            }
        };

        let mut dots: Vec<(f64, f64, f64)> = (0..n)
            .map(|i| {
                let p0 = sample_shape(shape_a, i);
                let (x, y, z) = if morph > 0.0 {
                    let p1 = sample_shape(shape_b, i);
                    (p0.0 + (p1.0 - p0.0) * morph, p0.1 + (p1.1 - p0.1) * morph, p0.2 + (p1.2 - p0.2) * morph)
                } else {
                    p0
                };
                let (y, z) = (y * ca - z * sa, y * sa + z * ca);
                let (x, z) = (x * cb + z * sb, -x * sb + z * cb);
                (x, y, z)
            })
            .collect();
        dots.sort_by(|p, q| q.2.total_cmp(&p.2));
        let r_col = self.ramp_at(t, 8.0);
        for (x, y, z) in dots {
            let k = 3.2 / (3.2 + z);
            let (px, py) = (160.0 + x * 66.0 * k, 84.0 + y * 62.0 * k);
            let bright = (0.96 - (z + 1.1) * 0.38 + beat * 0.08).clamp(0.12, 0.99);
            let c = ramp(r_col, bright);
            let ix = px as i32;
            let iy = py as i32;
            if z < -0.35 && (1..W as i32 - 1).contains(&ix) && (1..H as i32 - 22).contains(&iy) {
                // crisp glowing cross-sparkle for closest front particles
                self.fb[iy as usize * W + ix as usize] = PEPTO[1];
                self.fb[iy as usize * W + (ix - 1) as usize] = c;
                self.fb[iy as usize * W + (ix + 1) as usize] = c;
                self.fb[(iy - 1) as usize * W + ix as usize] = c;
                self.fb[(iy + 1) as usize * W + ix as usize] = c;
            } else {
                let s = if z < 0.35 { 2 } else { 1 };
                for dy in 0..s {
                    for dx in 0..s {
                        let (xx, yy) = (ix + dx, iy + dy);
                        if (0..W as i32).contains(&xx) && (0..H as i32 - 22).contains(&yy) {
                            self.fb[yy as usize * W + xx as usize] = c;
                        }
                    }
                }
            }
        }
        self.framed_scroller(text, t, 181.0, 1, 2.0, r_col);
    }

    // ── The Violators (Censor Design): liquid-chrome Bayer metaballs ─────────

    fn metaballs(&mut self, t: f64) {
        let (beat, kick, voices, freqs, filter) = (self.beat, self.kick, self.voices, self.voice_freq, self.filter);
        // 5 well-proportioned balls orbiting with voice pitch & amplitude
        let balls: [(f64, f64, f64); 5] = std::array::from_fn(|i| {
            let f = i as f64;
            let v = voices[i % 3];
            let pf = freqs[i % 3];
            let cx = 160.0 + (t * (0.68 + f * 0.19) + f * 1.45 + pf * 0.6).sin() * (88.0 + (i % 2) as f64 * 24.0);
            let cy = 100.0 + (t * (0.82 + f * 0.15) + f * 1.1).cos() * (56.0 + (i % 3) as f64 * 8.0);
            let strength = 410.0 * (0.85 + v * 0.55 + kick * 0.25);
            (cx, cy, strength)
        });
        let r = self.ramp_at(t, 6.0);
        let pulse = 0.08 * beat + 0.08 * filter;
        // 2x2 multicolour blocks with Bayer-dithered glossy liquid shading
        for by in 0..H / 2 {
            let y = by as f64 * 2.0;
            for bx in 0..W / 2 {
                let x = bx as f64 * 2.0;
                let mut f = 0.0;
                for &(cx, cy, s) in &balls {
                    f += s / ((x - cx).powi(2) + (y - cy).powi(2) + 18.0);
                }
                let c = if f > 1.05 {
                    // smooth liquid chrome interior with specular highlight near peaks
                    let lit = ((f - 1.05) * 0.52 + 0.42 + pulse).min(0.99);
                    ramp_dither(r, lit, bx, by)
                } else if f > 0.78 {
                    // dark glossy meniscus rim separating liquid from background
                    ramp_dither(r, (f - 0.78) / 0.27 * 0.38, bx, by)
                } else if f > 0.42 {
                    // soft outer energy glow
                    ramp_dither(RAMP_BLUE, ((f - 0.42) / 0.36 * 0.32).min(0.32), bx, by)
                } else {
                    // subtle dark technical grid backdrop
                    let grid = bx % 10 == 0 || by % 10 == 0;
                    PEPTO[if grid { 6 } else { 0 }]
                };
                let y0 = by * 2;
                let x0 = bx * 2;
                self.fb[y0 * W + x0] = c;
                self.fb[y0 * W + x0 + 1] = c;
                self.fb[(y0 + 1) * W + x0] = c;
                self.fb[(y0 + 1) * W + x0 + 1] = c;
            }
        }
    }

    // ── Breadbin of Horror: turbulent flames & chrome toaster popping toast ──

    fn fire(&mut self, text: &str, t: f64) {
        let (level, beat, kick, snare) = (self.level, self.beat, self.kick, self.snare);
        let (fw, fh) = (W / 2, H / 2);
        let heat = &mut self.demo_state.heat;
        if heat.len() != fw * fh {
            *heat = vec![0; fw * fh];
        }
        // turbulent embers along the bottom two rows, hotter with music & drum hits
        let mut seed = (t * 1000.0) as u64 | 1;
        let chance = (55.0 + level * 28.0 + kick * 18.0 + snare * 12.0).min(96.0) as u64;
        for x in 0..fw {
            seed ^= seed << 13;
            seed ^= seed >> 7;
            seed ^= seed << 17;
            let wave = ((x as f64 * 0.15 + t * 5.0).sin() * 25.0) as i32;
            let hot = if seed % 100 < chance { (215 + (seed % 41) as i32 + wave).clamp(140, 255) as u8 } else { 70 };
            heat[(fh - 1) * fw + x] = hot;
            heat[(fh - 2) * fw + x] = hot.saturating_sub(14);
        }
        // smooth rising convection with gentle wind sway, cooling cleanly to smoky black at the top
        for y in 0..fh - 2 {
            let wind = if ((y as f64 * 0.12 + t * 4.5).sin()) > 0.3 { 1 } else if ((y as f64 * 0.12 + t * 4.5).sin()) < -0.3 { -1 } else { 0 };
            for x in 0..fw {
                let at = |dx: i32, dy: usize| heat[((y + dy).min(fh - 1)) * fw + (x as i32 + dx).clamp(0, fw as i32 - 1) as usize] as u32;
                let s = at(-1 + wind, 1) + at(wind, 1) * 2 + at(1 + wind, 1) + at(wind, 2);
                let cool = if y < fh / 3 { 4 } else if (x + y + (t * 25.0) as usize).is_multiple_of(2) { 3 } else { 2 };
                heat[y * fw + x] = (s / 5).saturating_sub(cool) as u8;
            }
        }
        let h2 = heat.clone();
        // Bayer-dithered fire backdrop (smooth fiery tongues instead of coarse muddy bands)
        for y in 0..H {
            for x in 0..W {
                let v = h2[(y / 2) * fw + x / 2] as f64 / 255.0;
                self.fb[y * W + x] = ramp_dither(RAMP_FIRE, v, x, y);
            }
        }
        // glowing sparks erupting upward on snare & kick hits
        for i in 0..28u64 {
            let h = hash(i * 419 + 17);
            let rise = (t * (38.0 + (i % 5) as f64 * 12.0) + (h % 140) as f64) % 165.0;
            let sy = (H as f64 - 12.0 - rise) as i32;
            let sx = ((h >> 12) % W as u64) as f64 + (t * 4.0 + i as f64).sin() * (4.0 + snare * 6.0);
            if sy > 28 && (0.0..W as f64 - 1.0).contains(&sx) {
                let glow = ((1.0 - rise / 165.0) * (0.65 + snare * 0.35 + kick * 0.2)).min(0.99);
                self.span(sy, sx, sx + if glow > 0.7 { 2.0 } else { 1.0 }, ramp(RAMP_FIRE, glow));
            }
        }

        // detailed retro chrome toaster with golden rounded toast slices popping on kick/beat
        let (x0, y0) = (92.0, 114.0);
        let tw = 136.0;
        let th = 68.0;
        let pop = (kick * 26.0 + beat * 12.0).min(34.0);
        // two golden-brown rounded toast slices with crust + butter glint
        for dx in [24.0, 74.0] {
            let tx = x0 + dx;
            let top_y = (y0 - 26.0 - pop) as i32;
            let bot_y = (y0 + 6.0) as i32;
            for y in top_y..bot_y {
                let rel = y - top_y;
                // rounded bread crown at the top
                let inset = if rel < 2 { 4.0 } else if rel < 5 { 1.5 } else if rel < 10 { 0.0 } else { 2.0 };
                let lx = tx + inset;
                let rx = tx + 38.0 - inset;
                // dark toasted crust outer edge
                self.span(y, lx - 1.0, rx + 1.0, PEPTO[9]);
                // golden-brown toasted crumb interior
                let crumb = 0.42 + (rel as f64 / 36.0) * 0.25;
                self.span_dither(y, lx + 2.0, rx - 2.0, RAMP_FIRE, crumb.min(0.75));
                // melting yellow butter pat near top-middle of each slice
                if (7..14).contains(&rel) {
                    self.span(y, tx + 14.0, tx + 24.0, PEPTO[7]);
                }
            }
        }
        // rounded chrome body with metallic vertical reflection bands & bevel highlight
        for dy in 0..th as i32 {
            let y = y0 as i32 + dy;
            let f = dy as f64 / th;
            let top_curve = if dy < 4 { (4 - dy) as f64 * 1.5 } else { 0.0 };
            let taper = 5.0 * (1.0 - f);
            let lx = (x0 - taper + top_curve) as i32;
            let rx = (x0 + tw + taper - top_curve) as i32;
            // crisp dark outline around toaster silhouette
            self.span(y, (lx - 1) as f64, (rx + 1) as f64, PEPTO[0]);
            for x in lx.max(0)..rx.min(W as i32) {
                let u = (x - lx) as f64 / (rx - lx).max(1) as f64;
                // iconic vertical chrome reflections (bright left band, dark reflection, soft right sheen)
                let chrome = if dy < 3 {
                    0.95 - dy as f64 * 0.08
                } else if (0.14..0.24).contains(&u) {
                    0.92 - f * 0.22
                } else if (0.28..0.34).contains(&u) {
                    0.26
                } else if (0.74..0.82).contains(&u) {
                    0.78 - f * 0.2
                } else {
                    0.62 - f * 0.3 + (u * std::f64::consts::PI).sin() * 0.14
                };
                self.fb[y as usize * W + x as usize] = ramp_dither(RAMP_GREY, chrome.clamp(0.12, 0.99), x as usize, y as usize);
            }
        }
        // dark recessed base & rubber feet
        let base_y = (y0 + th) as i32;
        for dy in 0..5 {
            self.span(base_y + dy, x0 - 2.0, x0 + tw + 2.0, PEPTO[if dy == 0 { 11 } else { 0 }]);
        }
        for fx in [x0 + 8.0, x0 + tw - 22.0] {
            for dy in 4..8 {
                self.span(base_y + dy, fx, fx + 14.0, PEPTO[0]);
            }
        }
        // glowing red-hot slots on top of the toaster
        for dx in [22.0, 72.0] {
            self.span(y0 as i32 + 2, x0 + dx, x0 + dx + 42.0, PEPTO[0]);
            self.span(y0 as i32 + 3, x0 + dx + 2.0, x0 + dx + 40.0, PEPTO[if beat > 0.4 { 10 } else { 2 }]);
        }
        // chrome plunger lever on the right side (moves down as toast pops!)
        let lever_y = y0 as i32 + 16 + ((1.0 - pop / 34.0) * 24.0) as i32;
        for dy in 0..4 {
            self.span(lever_y + dy, x0 + tw + 3.0, x0 + tw + 16.0, PEPTO[if dy == 0 { 1 } else { 12 }]);
        }
        for dy in -2..6 {
            self.span(lever_y + dy, x0 + tw + 14.0, x0 + tw + 22.0, PEPTO[if dy < 1 { 1 } else if dy < 4 { 15 } else { 11 }]);
        }
        self.big_scroller(text, t, 8.0, 2, 5.0, RAMP_GREY);
    }

    // ── Codeboys & Endians (Booze Design): tech-tech logo & shimmering water ─

    fn tech_tech(&mut self, text: &str, t: f64) {
        let (beat, kick, voices, freqs) = (self.beat, self.kick, self.voices, self.voice_freq);
        // midnight sky above the water horizon
        for y in 0..108 {
            let v = (y as f64 / 108.0).powf(1.4) * 0.24;
            self.row_dither(y, RAMP_BLUE, v);
        }
        // auto-fit the tune name cleanly (never truncating mid-title unnecessarily)
        let raw_name = text.split(" - ").next().unwrap_or(text).trim();
        let (scale, max_c) = if raw_name.chars().count() <= 8 {
            (4, 8)
        } else if raw_name.chars().count() <= 11 {
            (3, 11)
        } else {
            (2, 17)
        };
        let name: String = raw_name.chars().take(max_c).collect();
        let n = name.chars().count().max(1) as f64;
        let left = (W as f64 - n * 8.0 * scale as f64) / 2.0;
        let y_logo = 56.0 + (4 - scale) as f64 * 5.0;
        let logo_top = (y_logo as usize).saturating_sub(4);
        let logo_bot = (y_logo as usize + 10 * scale + 4).min(106);

        // render the logo into a clean temporary strip so the wave shear never smears sky pixels
        let saved_sky = self.fb[logo_top * W..logo_bot * W].to_vec();
        self.fb[logo_top * W..logo_bot * W].fill(0);
        self.big_text_outlined(
            left,
            y_logo,
            &name,
            scale,
            |_| 0.0,
            |gx, gy| {
                let sheen = 1.0 - ((gy as f64 - 4.0) / 5.0).abs();
                ramp(RAMP_CYAN, (0.4 + sheen * 0.52 + (gx * 0.02 + t * 2.0).sin() * 0.08).clamp(0.3, 0.99))
            },
        );
        // composite tech-tech sheared logo over sky, saving a crisp mask for water reflection
        let mut refl_src = vec![0u32; (logo_bot - logo_top) * W];
        for y in logo_top..logo_bot {
            let row_idx = y - logo_top;
            let v_idx = (row_idx / 12) % 3;
            let amp = 4.0 + voices[v_idx] * 7.5 + kick * 8.5 + freqs[v_idx] * 3.0;
            let shift = ((y as f64 * 0.095 + t * 4.2).sin() * amp) as i32;
            let row_copy = self.fb[y * W..y * W + W].to_vec();
            for x in 0..W as i32 {
                let src = x - shift;
                let px = if (0..W as i32).contains(&src) { row_copy[src as usize] } else { 0 };
                refl_src[row_idx * W + x as usize] = px;
                self.fb[y * W + x as usize] = if px != 0 { px } else { saved_sky[row_idx * W + x as usize] };
            }
        }
        // shimmering C64 water reflection below the horizon (y=110..162)
        let refl_h = (logo_bot - logo_top).min(52);
        for y in 0..52 {
            let to = 110 + y;
            let depth = y as f64 / 52.0;
            let wave = ((y as f64 * 0.38 + t * 6.5).sin() * (2.5 + depth * 4.5)) as i32;
            let shimmer = ((y as f64 * 0.9 - t * 9.0).sin() * 0.5 + 0.5) * (1.0 - depth * 0.6);
            for x in 0..W as i32 {
                let src_y = refl_h.saturating_sub(1 + (y * refl_h / 52));
                let src_x = (x + wave).clamp(0, W as i32 - 1) as usize;
                let c = refl_src[src_y * W + src_x];
                let val = if c != 0 && c != PEPTO[0] {
                    (0.55 - depth * 0.25 + shimmer * 0.2).clamp(0.15, 0.82)
                } else {
                    (0.16 - depth * 0.1 + shimmer * 0.06).clamp(0.02, 0.28)
                };
                self.fb[to * W + x as usize] = ramp_dither(RAMP_BLUE, val, x as usize, to);
            }
        }
        // glowing Bayer-dithered horizon copper bars synced to the 3 voices
        for (i, (y, r)) in [(46, RAMP_FIRE), (108, RAMP_CYAN), (162, RAMP_PURPLE)].into_iter().enumerate() {
            let lit = 0.55 + voices[i] * 0.35 + beat * 0.1;
            self.row_dither(y - 1, r, lit * 0.55);
            self.row_dither(y, r, lit.min(0.99));
            self.row_dither(y + 1, r, lit * 0.55);
        }
        self.framed_scroller(text, t, 171.0, 2, 4.0, RAMP_FIRE);
    }

    // ── Vector bobs: morphing metallic 3D spheres ───────────────────────────

    fn bobs(&mut self, text: &str, t: f64) {
        let (beat, kick, voices, filter) = (self.beat, self.kick, self.voices, self.filter);
        let bar = self.demo_state.scene_bar() as usize;
        let bp = self.demo_state.bar_phase(t);
        let form_a = (bar / 2) % 3;
        let form_b = (form_a + 1) % 3;
        let morph = if bar % 2 == 1 && bp > 0.65 { smooth(0.65, 1.0, bp) } else { 0.0 };

        // deep dusk background with receding horizontal perspective scanlines
        for y in 0..H - 28 {
            let v = 0.04 + 0.12 * (1.0 - ((y as f64 - 88.0) / 96.0).abs()).max(0.0);
            self.row_dither(y as i32, RAMP_BLUE, v);
        }
        for y in 0..H as i32 - 28 {
            if (y + (t * 14.0) as i32).rem_euclid(12) == 0 {
                self.row_dither(y, RAMP_BLUE, if y > 92 { 0.24 } else { 0.14 });
            }
        }
        let r = self.ramp_at(t, 6.0);
        let n = 44;
        let (a, b) = (t * 0.62, t * 0.39 + filter * 0.5);
        let (sa, ca, sb, cb) = (a.sin(), a.cos(), b.sin(), b.cos());
        let sample_form = |kind: usize, i: usize| -> (f64, f64, f64) {
            let u = i as f64 / n as f64 * TAU + t * 0.52;
            match kind {
                0 => {
                    // (2,3) torus knot breathing with the voices
                    let rr = 0.95 + 0.42 * (3.0 * u).cos() * (1.0 + voices[i % 3] * 0.35);
                    (rr * (2.0 * u).cos(), rr * (2.0 * u).sin(), 0.48 * (3.0 * u).sin())
                }
                1 => {
                    // 3D double helix crown
                    let s = if i.is_multiple_of(2) { 0.0 } else { std::f64::consts::PI };
                    let p = i as f64 / n as f64;
                    let ang = p * TAU * 2.0 + s + t * 0.9;
                    let rad = 0.85 + voices[i % 3] * 0.25;
                    (rad * ang.cos(), (p - 0.5) * 2.1, rad * ang.sin())
                }
                _ => {
                    // 3D Lissajous ribbon
                    let amp = 1.05 + kick * 0.18;
                    ((2.0 * u).sin() * amp, (3.0 * u + 0.6).sin() * 0.85, (u + t * 0.4).cos() * 0.85)
                }
            }
        };

        let mut balls: Vec<(f64, f64, f64)> = (0..n)
            .map(|i| {
                let p0 = sample_form(form_a, i);
                let (x, y, z) = if morph > 0.0 {
                    let p1 = sample_form(form_b, i);
                    (p0.0 + (p1.0 - p0.0) * morph, p0.1 + (p1.1 - p0.1) * morph, p0.2 + (p1.2 - p0.2) * morph)
                } else {
                    p0
                };
                let (y, z) = (y * ca - z * sa, y * sa + z * ca);
                let (x, z) = (x * cb + z * sb, -x * sb + z * cb);
                (x, y, z)
            })
            .collect();
        balls.sort_by(|p, q| q.2.total_cmp(&p.2));
        for (x, y, z) in balls {
            let k = 4.0 / (4.0 + z);
            let (cx, cy) = (160.0 + x * 64.0 * k, 84.0 + y * 50.0 * k);
            let rad = (5.8 + beat * 1.4 + kick * 1.4) * k * 1.25;
            let depth = (1.15 - (z + 1.0) * 0.26).clamp(0.42, 1.05);
            // Bayer-dithered Phong-shaded chrome sphere with dark outer rim for crisp separation
            let rim_r = rad + 1.0;
            for dy in -(rim_r as i32)..=rim_r as i32 {
                let w = (rim_r * rim_r - (dy * dy) as f64).max(0.0).sqrt();
                for dx in -(w as i32)..=w as i32 {
                    let (px, py) = (cx as i32 + dx, cy as i32 + dy);
                    if !(0..W as i32).contains(&px) || !(0..H as i32 - 28).contains(&py) {
                        continue;
                    }
                    let dist = ((dx * dx + dy * dy) as f64).sqrt();
                    if dist > rad {
                        self.fb[py as usize * W + px as usize] = PEPTO[0];
                        continue;
                    }
                    let nx = dx as f64 / rad;
                    let ny = dy as f64 / rad;
                    let nz = (1.0 - nx * nx - ny * ny).max(0.0).sqrt();
                    let diff = (-0.45 * nx - 0.55 * ny + 0.7 * nz).max(0.0);
                    let spec = diff.powi(6) * 0.6;
                    let lit = ((0.12 + diff * 0.78 + spec) * depth).clamp(0.08, 0.99);
                    self.fb[py as usize * W + px as usize] = ramp_dither(r, lit, px as usize, py as usize);
                }
            }
        }
        self.framed_scroller(text, t, 173.0, 2, 3.0, r);
    }

    // ── The end part: robotic staccato AI mainframe credits & binary rain ───

    /// ('t' from the scene's start: the roll begins at its first line)
    fn credits(&mut self, text: &str, t: f64) {
        let (beat, kick, snare, voices) = (self.beat, self.kick, self.snare, self.voices);
        let calm = self.demo_state.calm;

        // 1. Dark phosphor-terminal backdrop with faint CRT scanline grid
        self.fb.fill(PEPTO[0]);
        for y in 15..H - 15 {
            if y % 4 == 0 {
                self.row(y as i32, PEPTO[0]);
            } else if y % 12 == 1 {
                self.row_dither(y as i32, RAMP_GREEN, 0.04);
            }
        }

        // 2. Stepped staccato binary matrix rain ("00101010" / "01000001" = "AI")
        // Steps discretely on an 8 Hz mechanical clock so it feels strictly robotic, never smooth.
        let tick8 = (t * 8.0).floor() as u64;
        for col in 0..20u64 {
            let x = (col * 16 + 4) as f64;
            let h = hash(col * 733 + 19);
            let spd = 1 + (h % 2);
            let head = ((tick8 * spd + (h >> 8) % 24) % 26) as i32;
            let len = 5 + ((h >> 16) % 6) as i32;
            for r in 0..17i32 {
                let dist = (head - r).rem_euclid(26);
                if dist >= len {
                    continue;
                }
                let py = 24.0 + r as f64 * 10.0;
                // Deterministic 0/1 bit pattern seeded with classic 00101010 & ASCII "AI" (01000001 01001001)
                let bit_seed = hash(col * 97 + r as u64 * 31 + (tick8 / 3));
                let ch = if (bit_seed & 1) == 0 { "0" } else { "1" };
                let c = if dist == 0 {
                    PEPTO[if !calm && (kick > 0.5 || snare > 0.5) { 13 } else { 5 }]
                } else {
                    PEPTO[11]
                };
                self.text(x, py, ch, |_| c);
            }
        }

        // 3. Build wrapped lines with semantic tags:
        //    0 = tune metadata / HVSC, 1 = AI poem, 2 = robotic header, 3 = big shoutout, 4 = binary AI banner
        let mut entries: Vec<(String, u8)> = Vec::new();
        for part in text.split(" - ") {
            let mut line = String::new();
            for word in part.to_uppercase().split(' ') {
                if !line.is_empty() && line.len() + 1 + word.len() > 36 {
                    entries.push((std::mem::take(&mut line), 0));
                }
                if !line.is_empty() {
                    line.push(' ');
                }
                line.push_str(word);
            }
            entries.push((line, 0));
        }
        entries.push((String::new(), 1));
        entries.push(("00101010  WRITTEN BY AN AI  00101010".to_string(), 4));
        entries.push(("01000001 01001001  ::  CPU SYNTHESIS".to_string(), 4));
        entries.push((String::new(), 1));
        for (i, l) in POEM.iter().enumerate() {
            entries.push(((*l).to_string(), if i == 0 { 2 } else { 1 }));
        }
        for (l, kind) in [
            ("", 1),
            ("00101010  END OF AI TRANSMISSION  00101010", 4),
            ("", 1),
            ("PORTRAIT: ZONER3D", 2),
            ("", 1),
            ("GREETINGS FLY OUT TO", 2),
            ("", 1),
            ("AKLT", 3),
            ("", 1),
            ("KODEKUNSTNER", 3),
            ("", 1),
            ("AND EVERY SID MUSICIAN", 0),
            ("IN THE HVSC", 0),
            ("", 1),
        ] {
            entries.push((l.to_string(), kind));
        }

        let poem_end = entries.iter().position(|(l, _)| l.starts_with("PORTRAIT")).unwrap_or(entries.len());
        let (slow, fast) = (14.5, 28.0);
        let slow_px = poem_end as f64 * 15.0 + H as f64 * 0.5;
        let span = entries.len() as f64 * 15.0 + H as f64;
        let d = &mut self.demo_state;
        let length = slow_px / slow + (span - slow_px) / fast;
        d.min_end = d.min_end.max(d.scene_t + length);
        let s = t % length;
        let raw_scroll = if s * slow < slow_px { s * slow } else { slow_px + (s - slow_px / slow) * fast };

        // 4. Staccato robotic ratchet: snaps briskly in discrete 4 Hz / beat-locked mechanical steps!
        let scroll = if calm {
            raw_scroll
        } else {
            let step_px = 5.0;
            let q = (raw_scroll / step_px).floor();
            let frac = (raw_scroll / step_px).fract();
            // Snap sharply in the first 35% of each tick, then lock dead-still like a stepper motor
            let snap = (frac / 0.35).min(1.0);
            (q + snap * snap * (3.0 - 2.0 * snap)) * step_px
        };

        // Mechanical tick for character binary-decode & staccato micro-jitter
        let beat_tick = (t * 6.0).floor() as u64;
        let mut scratch = String::with_capacity(42);
        for (i, (line, kind)) in entries.iter().enumerate() {
            if line.is_empty() {
                continue;
            }
            let mut y = H as f64 + i as f64 * 15.0 - scroll;
            if !(25.0..H as f64 - 18.0).contains(&y) {
                continue;
            }
            // Staccato vertical stepper kick on beats during the AI poem (quantized 2px snap, not smooth sine!)
            if i < poem_end && !calm && (beat > 0.55 || kick > 0.55) && (i as u64 + beat_tick).is_multiple_of(3) {
                y -= 2.0;
            }
            // Crisp horizontal robotic twitch on snare hits for one active line at a time
            let jitter_x = if !calm && snare > 0.45 && hash(i as u64 * 37 + beat_tick).is_multiple_of(5) {
                if hash(beat_tick + i as u64).is_multiple_of(2) { 3.0 } else { -3.0 }
            } else {
                0.0
            };

            // Robotic binary-to-text staccato decode as lines enter from the bottom (y = 148..184)
            let display: &str = if !calm && *kind != 3 && y > 148.0 {
                let reveal = ((184.0 - y) / 36.0).clamp(0.0, 1.0);
                let n_chars = line.chars().count();
                let unlocked = (reveal * n_chars as f64).floor() as usize;
                scratch.clear();
                for (ci, ch) in line.chars().enumerate() {
                    if ch == ' ' || ci < unlocked {
                        scratch.push(ch);
                    } else {
                        let b = hash(i as u64 * 131 + ci as u64 * 17 + tick8) & 1;
                        scratch.push(if b == 0 { '0' } else { '1' });
                    }
                }
                &scratch
            } else {
                line
            };

            let edge = (1.0 - ((y - 100.0).abs() / 82.0).min(1.0)).powf(0.55);
            match *kind {
                3 => {
                    // Featured shoutouts (AKLT, KODEKUNSTNER): big 2x glowing outlined letters
                    let x = (W as f64 - display.chars().count() as f64 * 16.0) / 2.0 + jitter_x;
                    self.big_text_outlined(
                        x,
                        y - 12.0,
                        display,
                        2,
                        |gx| if calm { 0.0 } else { (((gx * 0.04 + (beat_tick as f64)).sin() * 2.0).round()) * (1.0 + kick) },
                        |gx, gy| {
                            let glint = ((gx * 0.02 - t * 2.4).sin() * 0.16).max(0.0);
                            ramp(RAMP_FIRE, ((0.52 + gy as f64 / 10.0 * 0.45 + glint) * (0.68 + edge * 0.32)).clamp(0.42, 0.99))
                        },
                    );
                }
                4 => {
                    // Robotic binary AI callout banners: bright terminal phosphor green with dark strip behind
                    let tw = display.chars().count() as f64 * 8.0;
                    let x = (W as f64 - tw) / 2.0 + jitter_x;
                    for yy in (y - 9.0) as i32..(y + 2.0) as i32 {
                        self.span(yy, x - 4.0, x + tw + 4.0, PEPTO[0]);
                    }
                    let c = PEPTO[if !calm && beat > 0.6 { 1 } else { 13 }];
                    self.text_shadow(x, y, display, |_| c);
                }
                2 => {
                    // Section headers: glowing robotic gold/yellow with dark terminal backing
                    let tw = display.chars().count() as f64 * 8.0;
                    let x = (W as f64 - tw) / 2.0 + jitter_x;
                    for yy in (y - 9.0) as i32..(y + 2.0) as i32 {
                        self.span(yy, x - 3.0, x + tw + 3.0, PEPTO[0]);
                    }
                    let c = ramp(RAMP_FIRE, (0.68 + edge * 0.3 + beat * 0.05).min(0.99));
                    self.text_shadow(x, y, display, |_| c);
                }
                0 => {
                    // Tune metadata & HVSC: bright cyan with dark terminal backing
                    let tw = display.chars().count() as f64 * 8.0;
                    let x = (W as f64 - tw) / 2.0 + jitter_x;
                    for yy in (y - 9.0) as i32..(y + 2.0) as i32 {
                        self.span(yy, x - 3.0, x + tw + 3.0, PEPTO[0]);
                    }
                    let c = ramp(RAMP_CYAN, (0.62 + edge * 0.35 + beat * 0.05).min(0.99));
                    self.text_shadow(x, y, display, |_| c);
                }
                _ => {
                    // AI Poem lines: crisp phosphor-green / bright white with dark terminal backing
                    let tw = display.chars().count() as f64 * 8.0;
                    let x = (W as f64 - tw) / 2.0 + jitter_x;
                    for yy in (y - 9.0) as i32..(y + 2.0) as i32 {
                        self.span(yy, x - 3.0, x + tw + 3.0, PEPTO[0]);
                    }
                    let r = if (i / 5) % 2 == 0 { RAMP_GREEN } else { RAMP_CYAN };
                    let c = ramp(r, (0.66 + edge * 0.32 + kick * 0.06).min(0.99));
                    self.text_shadow(x, y, display, |_| c);
                }
            }
        }

        // 5. Cybernetic AI Mainframe Top Telemetry Bar (y = 0..15)
        for y in 0..14 {
            self.row(y, PEPTO[0]);
        }
        self.row_dither(14, RAMP_GREEN, 0.72 + kick * 0.25);
        // Blinking robot status LED
        let led_c = PEPTO[if !calm && (tick8.is_multiple_of(2) || kick > 0.4) { 13 } else { 5 }];
        for yy in 4..10 {
            self.span(yy, 6.0, 12.0, led_c);
        }
        // Ticking 8-bit binary byte cycling through 00101010 ('*'), 01000001 ('A'), 01001001 ('I')
        const BYTES: [&str; 4] = ["00101010", "01000001", "01001001", "10101010"];
        let byte_str = BYTES[(tick8 / 2) as usize % BYTES.len()];
        let hdr = format!("AI-CORE // {byte_str} // ROBOT-MOD");
        self.text(16.0, 11.0, &hdr, |gx| PEPTO[if gx > 90.0 && gx < 170.0 { 13 } else { 3 }]);
        // Stepped 3-voice robot voicebox LED blocks on the top-right
        for (v, &voice) in voices.iter().enumerate() {
            let blocks = ((voice * 4.0 + kick * 0.8).round() as i32).clamp(1, 4);
            let bx = 286.0 + v as f64 * 10.0;
            for b in 0..blocks {
                let by = 10 - b * 2;
                self.span(by, bx, bx + 7.0, PEPTO[if b >= 3 { 1 } else if b >= 2 { 13 } else { 5 }]);
            }
        }

        // 6. Cybernetic AI Bottom Binary Stream Bar (y = 185..200)
        self.row_dither(185, RAMP_CYAN, 0.68 + beat * 0.28);
        for y in 186..H {
            self.row(y as i32, PEPTO[0]);
        }
        // Stepped 8px-quantized binary stream on the left + "[BY AN AI]" badge on the right
        const STREAM: &str = "00101010 01000001 01001001 00101010 10110010 01010101 ";
        let shift = (tick8 as usize) % STREAM.len();
        let mut bits_line = String::with_capacity(28);
        for k in 0..27 {
            bits_line.push(STREAM.as_bytes()[(shift + k) % STREAM.len()] as char);
        }
        self.text(6.0, 196.0, &bits_line, |_| PEPTO[5]);
        self.text(230.0, 196.0, "[BY AN AI]", |_| PEPTO[if !calm && beat > 0.5 { 1 } else { 13 }]);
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
        // Bayer-dithered glitchy raster stripes behind, pulsing with kick & voice pitch
        for y in 0..H {
            let band = ((y as f64 * 0.13 + t * 0.95).sin() * 0.5 + 0.5) * if (y / 4) % 2 == 0 { 0.44 + self.kick * 0.12 } else { 0.18 };
            self.row_dither(y as i32, duo, band.min(0.95));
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
        // magic sparkles, faster with the music & bursting on snare hits
        let spark_n = if self.snare > 0.35 { 9u64 } else { 5u64 };
        for i in 0..spark_n {
            let tick = (t * 5.0) as u64;
            let h = hash(i * 7919 + tick);
            let (x, y) = ((h % W as u64) as f64, ((h >> 16) % H as u64) as f64);
            let glow = 1.0 - (t * 5.0).fract();
            let c = ramp(RAMP_GREY, (glow * (0.65 + self.level + self.snare * 0.3)).min(0.99));
            let r = 1.0 + glow * (3.0 + self.snare * 2.0);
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
        let (beat, kick, level, steps, voices, filter) = (self.beat, self.kick, self.level, self.demo_state.beat_no, self.voices, self.filter);
        // silky Bayer-dithered arctic night sky (all the way down to the snow line so no stale pixels remain)
        for y in 0..150 {
            let f = (y as f64 / 150.0).powf(1.3);
            self.row_dither(y, RAMP_BLUE, f * 0.24);
        }
        // twinkling stars
        for i in 0..48u64 {
            let h = hash(i * 131);
            let (x, y) = ((h % W as u64) as f64, ((h >> 20) % 105) as f64);
            let tw = ((t * 3.0 + i as f64).sin() * 0.5 + 0.5) * 0.6 + 0.35;
            self.span(y as i32, x, x + 1.0, ramp(RAMP_GREY, tw));
        }
        // Continuous shimmering Northern Lights (Aurora Borealis) curtains rippling with SID voices & filter
        let aurora_amp = 0.55 + voices[1] * 0.3 + filter * 0.2;
        for x in 0..W {
            let xf = x as f64;
            let wave1 = (xf * 0.018 + t * 0.55).sin() * 14.0 + (xf * 0.041 - t * 0.85).sin() * 6.0;
            let base_y = 66.0 + wave1;
            let height = 34.0 + (xf * 0.026 + t * 0.7).cos() * 10.0 + voices[0] * 12.0;
            // continuous vertical ray striations (never cutting the ribbon into disconnected blobs)
            let rays = 0.42 + 0.58 * ((xf * 0.075 + t * 1.9).sin() * 0.5 + 0.5);
            let shimmer = rays * aurora_amp;
            for y in ((base_y - height).max(4.0) as usize)..(base_y as usize).min(126) {
                let k = 1.0 - (base_y - y as f64) / height; // 1 at bottom glowing curtain edge, 0 fading up into stars
                let env = k.powf(1.2) * (1.0 - (k - 0.85).max(0.0) * 4.0).clamp(0.0, 1.0);
                let glow = env * shimmer;
                if glow > 0.08 && (BAYER[(y & 3) * 4 + (x & 3)] as f64) < glow * 15.0 {
                    let r_aur = if k > 0.62 { RAMP_GREEN } else if k > 0.32 { RAMP_CYAN } else { RAMP_PURPLE };
                    self.fb[y * W + x] = ramp(r_aur, (0.48 + k * 0.44 + beat * 0.07).min(0.96));
                }
            }
        }
        // glowing moon with smooth spherical shading and soft dithered halo
        for dy in -18i32..=18 {
            for dx in -18i32..=18 {
                let d = ((dx * dx + dy * dy) as f64).sqrt();
                let (px, py) = (262 + dx, 28 + dy);
                if !(0..W as i32).contains(&px) || !(0..H as i32).contains(&py) {
                    continue;
                }
                if d <= 12.0 {
                    let lit_d = (((dx + 4) * (dx + 4) + (dy + 4) * (dy + 4)) as f64).sqrt();
                    let v = (1.08 - lit_d / 20.0).clamp(0.45, 0.99);
                    self.fb[py as usize * W + px as usize] = ramp_dither(RAMP_GREY, v, px as usize, py as usize);
                } else if d <= 18.0 {
                    let h = 1.0 - (d - 12.0) / 6.0;
                    if (BAYER[(py as usize & 3) * 4 + (px as usize & 3)] as f64) < h * 7.0 {
                        self.fb[py as usize * W + px as usize] = PEPTO[14];
                    }
                }
            }
        }
        // far hills, then dithered moonlit snow & sled tracks
        for x in 0..W {
            let hill = 128.0 + (x as f64 * 0.03 + t * 0.1).sin() * 10.0 + (x as f64 * 0.071).sin() * 6.0;
            for y in hill as usize..150 {
                let d = (y as f64 - hill) / 24.0;
                self.fb[y * W + x] = ramp_dither(RAMP_BLUE, (0.28 - d * 0.1).clamp(0.14, 0.36), x, y);
            }
        }
        for y in 150..H {
            if y < 152 || (y - 150) % 9 == 0 {
                self.row(y as i32, PEPTO[12]);
            } else {
                let sheen = 0.65 + (1.0 - (y - 150) as f64 / 50.0) * 0.18 + kick * 0.05;
                self.row_dither(y as i32, RAMP_GREY, sheen.min(0.88));
            }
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

// ── Copenhagen & Øresund Elevation Voxel Flyover (Second Reality tribute) ───
// High-resolution 512×512 elevation & land-cover map of Greater Copenhagen and
// Øresund: Valby Bakke, Bellahøj, Dyrehaven, The Lakes (Søerne), Kastellet
// 5-pointed star fortress, Slotsholmen & Indre By terracotta blocks + spires,
// Operaen, CopenHill, Amager Strandpark & lagoon, Saltholm, Peberholm, the
// Øresund Bridge with cable-stayed H-pylons & traffic, rotating Middelgrunden
// offshore wind turbines, and Malmö / Turning Torso — flown along a sweeping
// 36-second cinematic tour with bilinear terrain, architectural facade shading,
// animated Øresund sun-glint water, and depth-occluded 3D details.

const VOX_N: usize = 512;
const VOX_WATER: f64 = 36.0;

#[derive(Clone, Copy)]
struct VoxelCell {
    h: u8,
    top: u8,
    side: u8,
    /// 0=water, 1=terrain/park, 2=urban building, 3=beach/sand,
    /// 4=copper spire/dome, 5=white bridge/pylon/torso, 6=gold spire, 7=road/quay/runway
    kind: u8,
}

/// Closed Catmull-Rom spline over `(x, z, alt_bias)` aerial tour waypoints.
fn vox_tour(phase: f64) -> (f64, f64, f64) {
    const WP: [(f64, f64, f64); 8] = [
        (362.0, 214.0, 126.0), // Fly south over Øresund with Saltholm & Øresund Bridge dead ahead
        (388.0, 140.0, 120.0), // Sweep closely past Øresund Bridge pylons, open-water arch & Peberholm
        (348.0, 166.0, 120.0), // Bank northwest over Amager Strandpark beach, lagoon & skyline ahead
        (304.0, 226.0, 120.0), // Approach Copenhagen Harbour framing Vor Frelsers, CopenHill & Indre By
        (274.0, 274.0, 124.0), // Glide above Harbour past Operaen, Marmorkirken dome & Kastellet star fort
        (244.0, 314.0, 130.0), // Bank tightly over Kastellet & Søerne lakes looking back across Harbour
        (292.0, 352.0, 122.0), // Curve east past Trekroner Fort along the 12 Middelgrunden wind turbines
        (360.0, 294.0, 126.0), // Soar south over sparkling Øresund sunset water toward Malmö & Bridge
    ];
    let n = WP.len();
    let u = phase.rem_euclid(n as f64);
    let i1 = u.floor() as usize % n;
    let i0 = (i1 + n - 1) % n;
    let i2 = (i1 + 1) % n;
    let i3 = (i1 + 2) % n;
    let s = u.fract();
    let s2 = s * s;
    let s3 = s2 * s;
    let cr = |a: f64, b: f64, c: f64, d: f64| {
        0.5 * ((2.0 * b) + (-a + c) * s + (2.0 * a - 5.0 * b + 4.0 * c - d) * s2 + (-a + 3.0 * b - 3.0 * c + d) * s3)
    };
    (
        cr(WP[i0].0, WP[i1].0, WP[i2].0, WP[i3].0),
        cr(WP[i0].1, WP[i1].1, WP[i2].1, WP[i3].1),
        cr(WP[i0].2, WP[i1].2, WP[i2].2, WP[i3].2),
    )
}

/// Middelgrunden offshore wind turbine hub coordinates `(x, z, hub_h)` on the 512×512 map.
fn middelgrunden_turbines() -> [(f64, f64, f64); 12] {
    let mut out = [(0.0, 0.0, 0.0); 12];
    for (i, slot) in out.iter_mut().enumerate() {
        let a = -0.62 + i as f64 * 0.115;
        *slot = (314.0 + a.cos() * 34.0, 324.0 + a.sin() * 52.0, 88.0);
    }
    out
}

impl Viz {
    fn voxels(&mut self, t: f64) {
        let (beat, kick, snare, bass, level, filter) = (self.beat, self.kick, self.snare, self.bass, self.level, self.filter);
        if self.demo_state.voxel.is_empty() {
            self.demo_state.voxel = voxel_map();
        }
        let map = std::mem::take(&mut self.demo_state.voxel);
        let cell_at = |xi: usize, zi: usize| map[zi.min(VOX_N - 1) * VOX_N + xi.min(VOX_N - 1)];

        // 1) Silky Nordic sunset sky (y = 0..HORIZON) with stars, layered twilight clouds & retro sun
        const DUSK: &[u8] = &[0, 6, 4, 2, 8, 10, 7];
        const HORIZON: f64 = 74.0;
        const PROJ_Y: f64 = 104.0;
        for y in 0..H {
            if y < HORIZON as usize {
                let k = (y as f64 / HORIZON).clamp(0.0, 1.0);
                self.row_dither(y as i32, DUSK, (k.powf(1.42) * 0.94 + filter * 0.04 * k).min(0.99));
            } else {
                // Warm twilight sea mist blending directly from sunset horizon into deep Øresund blue
                let d = ((y as f64 - HORIZON) / (H as f64 - HORIZON)).clamp(0.0, 1.0);
                self.row_dither(y as i32, &[10, 4, 6, 6], (0.12 + d * 0.85).min(0.98));
            }
        }
        // Twinkling upper-sky stars
        for i in 0..32u64 {
            let h = hash(i * 211 + 5);
            let sx = (h % W as u64) as usize;
            let sy = (2 + (h >> 16) % 28) as usize;
            self.fb[sy * W + sx] = PEPTO[if i % 3 == 0 { 1 } else { 15 }];
        }

        // 2) Cinematic 36-second closed aerial tour across Greater Copenhagen & Øresund
        let tour_rate = 8.0 / 36.0; // 8 waypoints in 36s
        let phase = t * tour_rate;
        let (cx, cz, alt_target) = vox_tour(phase);
        let (nx, nz, _) = vox_tour(phase + 0.06);
        let (nx2, nz2, _) = vox_tour(phase + 0.12);
        let heading = (nx - cx).atan2(nz - cz);
        let heading2 = (nx2 - nx).atan2(nz2 - nz);
        let mut dhead = heading2 - heading;
        while dhead > std::f64::consts::PI {
            dhead -= TAU;
        }
        while dhead < -std::f64::consts::PI {
            dhead += TAU;
        }
        let turn = (dhead * 7.5).clamp(-0.55, 0.55);
        let (sh, chd) = (heading.sin(), heading.cos());

        // Sun positioned in the west-northwest sky, scrolling naturally with camera heading
        let mut sun_ang = -1.15 - heading;
        while sun_ang > std::f64::consts::PI {
            sun_ang -= TAU;
        }
        while sun_ang < -std::f64::consts::PI {
            sun_ang += TAU;
        }
        let sun_x = 160.0 + sun_ang * 145.0;
        let sun_y = HORIZON - 15.0;
        let sun_r = 19.0 + bass * 2.2 + kick * 1.8;

        // Soft drifting sunset clouds in the sky (parallax-shifted by heading)
        for c in 0..5 {
            let base = c as f64 * 96.0 - heading * 145.0 + t * (2.8 + (c % 2) as f64);
            let clx = base.rem_euclid(W as f64 + 120.0) - 60.0;
            let cly = 24.0 + (c % 3) as f64 * 12.0;
            for puff in 0..4 {
                let px = clx + puff as f64 * 13.0 - 18.0;
                let py = cly + if puff == 1 || puff == 2 { -2.5 } else { 1.0 };
                let rx = 14.0 + if puff == 1 { 4.0 } else { 0.0 };
                let ry = 4.2 + if puff == 1 || puff == 2 { 1.4 } else { 0.0 };
                for dy in -(ry as i32)..=(ry as i32) {
                    let y = py as i32 + dy;
                    if !(2..HORIZON as i32 - 4).contains(&y) {
                        continue;
                    }
                    let hw = rx * (1.0 - (dy as f64 / ry).powi(2)).max(0.0).sqrt();
                    let col = if dy >= ry as i32 - 1 {
                        PEPTO[10]
                    } else if dy <= -(ry as i32 - 1) {
                        PEPTO[6]
                    } else {
                        PEPTO[4]
                    };
                    self.span(y, px - hw, px + hw, col);
                }
            }
        }

        // Retro sliced sunset sun
        if (-36.0..W as f64 + 36.0).contains(&sun_x) {
            for dy in -(sun_r as i32)..=(sun_r as i32) {
                let py = sun_y as i32 + dy;
                if !(0..HORIZON as i32 + 4).contains(&py) {
                    continue;
                }
                if dy > 4 && (dy % 4 == 0 || (dy > 10 && dy % 4 == 1)) {
                    continue;
                }
                let hw = (sun_r * sun_r - (dy * dy) as f64).max(0.0).sqrt();
                let grad = 1.0 - ((dy as f64 + sun_r) / (2.0 * sun_r)).clamp(0.0, 1.0);
                self.span_dither(py, sun_x - hw, sun_x + hw, RAMP_FIRE, (0.50 + grad * 0.48).min(0.99));
            }
        }

        // Camera altitude clears terrain & towers smoothly while staying dramatic and low enough
        // to appreciate the city skyline, Øresund Bridge, Kastellet and coastal relief!
        let ground_ahead = [0.0, 10.0, 24.0, 42.0]
            .iter()
            .map(|d| {
                let px = (cx + d * sh).clamp(0.0, (VOX_N - 1) as f64) as usize;
                let pz = (cz + d * chd).clamp(0.0, (VOX_N - 1) as f64) as usize;
                cell_at(px, pz).h as f64
            })
            .fold(VOX_WATER, f64::max);
        let ch = alt_target.max(ground_ahead + 22.0) + beat * 2.8 + kick * 1.6;

        // 3) Front-to-back Voxel Space Pass with bilinear terrain smoothing, vertical facade
        //    shading, animated Øresund water + sunset sun-glint path, and full per-pixel zbuf!
        let mut ybuf = [H as f64; W];
        let mut zbuf = [1e9f32; W * H];
        let mut z = 2.5;
        let water_phase = t * 2.6;
        let has_sun_glint = (-80.0..W as f64 + 80.0).contains(&sun_x);

        while z < 1200.0 {
            let (lx, lz) = (z * (sh - chd), z * (sh + chd));
            let (rx, rz) = (z * (chd + sh), z * (chd - sh));
            let (dx, dz) = ((rx - lx) / W as f64, (rz - lz) / W as f64);
            let fog = ((z - 180.0) / 170.0).clamp(0.0, 1.0);
            let far_fog = ((z - 310.0) / 260.0).clamp(0.0, 1.0);
            let zf32 = z as f32;
            let z_bay = (z as usize) & 3;

            for (i, yb) in ybuf.iter_mut().enumerate() {
                let wx = cx + lx + dx * i as f64;
                let wz = cz + lz + dz * i as f64;
                let roll = (i as f64 - W as f64 * 0.5) * turn * 0.17;

                // Sample height & material: bilinear height for smooth terrain/beaches,
                // crisp edges for urban blocks, spires, and bridge piers!
                let (h, top_c, side_c, kind) = if wx >= 1.0 && wx < (VOX_N - 2) as f64 && wz >= 1.0 && wz < (VOX_N - 2) as f64 {
                    let x0 = wx as usize;
                    let z0 = wz as usize;
                    let c00 = cell_at(x0, z0);
                    if c00.kind == 1 || c00.kind == 3 {
                        let fx = wx - x0 as f64;
                        let fz = wz - z0 as f64;
                        let c10 = cell_at(x0 + 1, z0);
                        let c01 = cell_at(x0, z0 + 1);
                        let c11 = cell_at(x0 + 1, z0 + 1);
                        let ok = |c: VoxelCell| c.kind == 0 || c.kind == 1 || c.kind == 3;
                        let h = if ok(c10) && ok(c01) && ok(c11) {
                            let h0 = c00.h as f64 + (c10.h as f64 - c00.h as f64) * fx;
                            let h1 = c01.h as f64 + (c11.h as f64 - c01.h as f64) * fx;
                            h0 + (h1 - h0) * fz
                        } else {
                            c00.h as f64
                        };
                        (h, c00.top, c00.side, c00.kind)
                    } else {
                        (c00.h as f64, c00.top, c00.side, c00.kind)
                    }
                } else {
                    (VOX_WATER, 6, 6, 0)
                };

                let y = (ch - h) / z * PROJ_Y + HORIZON + roll;
                if y < *yb {
                    let y_top = y.max(0.0) as usize;
                    let y_bot = (*yb as usize).min(H);
                    let bay = BAYER[(i & 3) * 4 + z_bay] as f64;
                    let in_fog = bay < fog * 16.0;
                    let in_far = bay < far_fog * 16.0;

                    if kind == 0 {
                        // Fine, realistic Nordic sea swells (elongated horizontal ripples, NO black polka-dots!)
                        let sw1 = (wz * 0.92 + wx * 0.14 + water_phase).sin();
                        let sw2 = (wz * 1.75 - wx * 0.28 - water_phase * 1.25).sin();
                        let micro = (wx * 0.72 + wz * 0.54 + water_phase * 0.8).cos();
                        let wave = sw1 * 0.45 + sw2 * 0.35 + micro * 0.20;
                        let glint = if has_sun_glint {
                            let sx_dist = ((i as f64 - sun_x) / (24.0 + z * 0.11)).abs();
                            ((1.0 - sx_dist).max(0.0).powi(2) * (0.76 + wave * 0.38 + snare * 0.18)).clamp(0.0, 1.0)
                        } else {
                            0.0
                        };
                        let water_col = if z > 520.0 {
                            // Ultra-far ocean dissolves seamlessly into warm purple-coral sunset horizon!
                            let hz = ((z - 520.0) / 550.0).clamp(0.0, 1.0);
                            if bay < hz * 14.0 { PEPTO[10] } else { PEPTO[4] }
                        } else if in_far {
                            let hz = ((z - 310.0) / 220.0).clamp(0.0, 1.0);
                            if bay < hz * 14.0 { PEPTO[4] } else { PEPTO[6] }
                        } else if glint > 0.48 && bay < glint * 15.0 {
                            PEPTO[if glint > 0.78 && wave > 0.10 { 1 } else if glint > 0.62 { 7 } else { 10 }]
                        } else if top_c == 3 && z < 175.0 {
                            PEPTO[if wave > 0.52 { 1 } else if wave > -0.05 { 3 } else { 14 }]
                        } else if wave > 0.62 - snare * 0.12 && z < 210.0 {
                            PEPTO[if wave > 0.82 && z < 120.0 { 1 } else { 3 }]
                        } else {
                            let sea_l = (0.34 + wave * 0.28 - fog * 0.14).clamp(0.0, 0.95);
                            if bay < sea_l * 16.0 { PEPTO[14] } else { PEPTO[6] }
                        };
                        for yy in y_top..y_bot {
                            self.fb[yy * W + i] = water_col;
                            zbuf[yy * W + i] = zf32;
                        }
                    } else if in_far {
                        let col = PEPTO[if bay < 8.0 { 4 } else { 6 }];
                        for yy in y_top..y_bot {
                            self.fb[yy * W + i] = col;
                            zbuf[yy * W + i] = zf32;
                        }
                    } else if in_fog {
                        let col = PEPTO[if kind == 5 || kind == 6 { 15 } else if kind == 4 { 14 } else { 4 }];
                        for yy in y_top..y_bot {
                            self.fb[yy * W + i] = col;
                            zbuf[yy * W + i] = zf32;
                        }
                    } else {
                        let col_top = PEPTO[top_c as usize];
                        let col_side = PEPTO[side_c as usize];
                        // Rolling terrain shows velvety top foliage across gentle slopes; buildings show crisp roof + brick facade
                        let roof_px = if kind == 1 || kind == 3 { 7 } else if kind == 2 || kind == 5 { 2 } else { 1 };
                        for yy in y_top..y_bot {
                            let dy = yy - y_top;
                            let col = if dy < roof_px {
                                col_top
                            } else if kind == 2 && z < 130.0 && (dy + 1).is_multiple_of(4) && (((wx as usize + wz as usize) & 1) == 0) {
                                PEPTO[if (wx as usize ^ wz as usize).is_multiple_of(3) { 7 } else { 8 }]
                            } else if kind == 6 && (dy + (wx as usize)).is_multiple_of(3) {
                                PEPTO[7]
                            } else {
                                col_side
                            };
                            self.fb[yy * W + i] = col;
                            zbuf[yy * W + i] = zf32;
                        }
                    }
                    *yb = y.max(0.0);
                }
            }
            z += if z < 110.0 {
                0.72 + z * 0.011
            } else if z < 280.0 {
                1.4 + z * 0.014
            } else {
                z * 0.09
            };
        }

        // 4) Depth-Occluded 3D Aerial Landmarks (using exact inverse projection & zbuf!):
        //    - Rotating 3-blade white rotors on all 12 Middelgrunden offshore wind turbines
        //    - Diagonal steel stay-cables, H-pylon crossbeams & moving traffic on Øresund Bridge
        //    - Blinking red aviation beacons atop pylons, Turning Torso, CopenHill & Vor Frelsers
        //    - White sailboats with trailing foam wakes on Øresund & Copenhagen Harbour
        let project = |wx: f64, wy: f64, wz: f64| -> Option<(f64, f64, f32)> {
            let (rx, rz) = (wx - cx, wz - cz);
            let depth = rx * sh + rz * chd;
            if !(3.0..340.0).contains(&depth) {
                return None;
            }
            let lat = rx * chd - rz * sh;
            let sx = (lat / depth + 1.0) * 0.5 * W as f64;
            if !(-24.0..W as f64 + 24.0).contains(&sx) {
                return None;
            }
            let roll = (sx - W as f64 * 0.5) * turn * 0.19;
            let sy = (ch - wy) / depth * PROJ_Y + HORIZON + roll;
            if !(-24.0..H as f64 + 24.0).contains(&sy) {
                return None;
            }
            Some((sx, sy, depth as f32))
        };

        let fb = &mut self.fb;
        let put_3d = |fb: &mut [u32], x: i32, y: i32, d: f32, col: u32| {
            if (0..W as i32).contains(&x) && (0..H as i32).contains(&y) {
                let idx = y as usize * W + x as usize;
                if d <= zbuf[idx] + 2.8 {
                    fb[idx] = col;
                }
            }
        };
        let line_3d = |fb: &mut [u32], a: (f64, f64, f32), b: (f64, f64, f32), col: u32| {
            let steps = ((b.0 - a.0).abs().max((b.1 - a.1).abs()) as i32).clamp(1, 220);
            for k in 0..=steps {
                let f = k as f64 / steps as f64;
                let x = (a.0 + (b.0 - a.0) * f).round() as i32;
                let y = (a.1 + (b.1 - a.1) * f).round() as i32;
                let d = a.2 + (b.2 - a.2) * f as f32;
                put_3d(fb, x, y, d, col);
            }
        };

        // (a) Øresund Bridge: TRUE FLOATING 3D ARCHED DECK (with open sparkling blue Øresund
        //     water visible underneath between spaced piers!), H-pylon crossbeams & stay-cables!
        let deck_h = |bx: f64| -> f64 {
            let arch = ((bx - 384.0) / 84.0 * std::f64::consts::PI).clamp(0.0, std::f64::consts::PI).sin();
            VOX_WATER + 20.0 + arch * 28.0
        };
        // Draw floating two-level arched bridge box-girder across x = 384..468
        const BRIDGE_SEGS: usize = 28;
        for seg in 0..BRIDGE_SEGS {
            let x0 = 384.0 + seg as f64 * (84.0 / BRIDGE_SEGS as f64);
            let x1 = 384.0 + (seg + 1) as f64 * (84.0 / BRIDGE_SEGS as f64);
            let y0 = deck_h(x0);
            let y1 = deck_h(x1);
            // Roadway upper deck + dark steel lower truss girder so it reads as a true floating 3D span!
            for &(dy_off, dz_off, col) in &[
                (1.2, 130.0, PEPTO[1]),
                (1.2, 134.0, PEPTO[1]),
                (0.0, 132.0, PEPTO[15]),
                (-1.6, 130.0, PEPTO[12]),
                (-1.6, 134.0, PEPTO[12]),
                (-3.0, 132.0, PEPTO[11]),
            ] {
                if let (Some(a), Some(b)) = (project(x0, y0 + dy_off, dz_off), project(x1, y1 + dy_off, dz_off)) {
                    line_3d(fb, a, b, col);
                }
            }
        }
        for &px in &[414.0, 438.0] {
            // Two horizontal H-crossbeams connecting north & south pylon legs
            for &cy in &[108.0, 134.0] {
                if let (Some(a), Some(b)) = (project(px, cy, 128.0), project(px, cy, 136.0)) {
                    line_3d(fb, a, b, PEPTO[1]);
                }
            }
            // Fan of 5 sunlit stay-cables on each side of each pylon leg
            for &pz in &[128.5, 135.5] {
                for s in 1..=5 {
                    let top_y = 144.0 - s as f64 * 4.5;
                    let span_off = s as f64 * 4.2;
                    for dir in [-1.0, 1.0] {
                        let dx_end = px + dir * span_off;
                        if let (Some(a), Some(b)) = (project(px, top_y, pz), project(dx_end, deck_h(dx_end) + 1.0, pz)) {
                            line_3d(fb, a, b, PEPTO[if s % 2 == 0 { 15 } else { 1 }]);
                        }
                    }
                }
            }
        }
        // Moving golden headlights & red taillights gliding across the Øresund Bridge deck!
        for car in 0..10 {
            let eastbound = car % 2 == 0;
            let p = ((t * 0.08 + car as f64 * 0.11).rem_euclid(1.0)) * if eastbound { 1.0 } else { -1.0 };
            let cx_car = if eastbound { 384.0 + p * 84.0 } else { 468.0 + p * 84.0 };
            let cz_car = if eastbound { 131.0 } else { 133.0 };
            if let Some((sx, sy, d)) = project(cx_car, deck_h(cx_car) + 2.5, cz_car) {
                let col = PEPTO[if eastbound { 7 } else { 10 }];
                put_3d(fb, sx as i32, sy as i32, d - 1.5, col);
                put_3d(fb, sx as i32 + 1, sy as i32, d - 1.5, PEPTO[1]);
            }
        }

        // (b) Middelgrunden offshore wind turbines: animated rotating 3-blade white rotors!
        for (idx, (tx, tz, hub_y)) in middelgrunden_turbines().into_iter().enumerate() {
            if let Some(hub) = project(tx, hub_y, tz) {
                let rot = t * (1.7 + level * 0.6) + idx as f64 * 0.72;
                let blade_r = 9.5;
                for b in 0..3 {
                    let a = rot + b as f64 * (TAU / 3.0);
                    // Blades rotate in the vertical plane facing west-northwest across Øresund
                    let bx = tx + a.cos() * blade_r * 0.35;
                    let bz = tz + a.cos() * blade_r * 0.94;
                    let by = hub_y + a.sin() * blade_r;
                    if let Some(tip) = project(bx, by, bz) {
                        line_3d(fb, hub, tip, PEPTO[1]);
                    }
                }
                put_3d(fb, hub.0 as i32, hub.1 as i32, hub.2 - 1.0, PEPTO[15]);
            }
        }

        // (c) Blinking red/white aviation beacons atop signature towers & bridge pylons
        let beacons: [(f64, f64, f64); 8] = [
            (414.0, 150.0, 128.0),
            (414.0, 150.0, 136.0),
            (438.0, 150.0, 128.0),
            (438.0, 150.0, 136.0),
            (462.0, 154.0, 224.0), // Turning Torso
            (296.0, 128.0, 294.0), // CopenHill chimney
            (272.0, 142.0, 258.0), // Vor Frelsers golden globe
            (248.0, 146.0, 255.0), // Christiansborg crown
        ];
        for (i, (bx, by, bz)) in beacons.into_iter().enumerate() {
            let blink = ((t * 2.4 + i as f64 * 0.6).sin()) > 0.1 || beat > 0.7;
            if let Some((sx, sy, d)) = project(bx, by, bz) {
                let col = PEPTO[if i >= 6 { 7 } else if blink { 1 } else { 2 }];
                put_3d(fb, sx as i32, sy as i32, d - 1.5, col);
                if blink {
                    put_3d(fb, sx as i32 + 1, sy as i32, d - 1.5, PEPTO[if i >= 6 { 1 } else { 10 }]);
                }
            }
        }

        // (d) Tiny white sailboats with foam wakes gliding along Øresund & Copenhagen Harbour
        for s in 0..6 {
            let sail_z = (160.0 + s as f64 * 36.0 + t * (2.5 + (s % 2) as f64)).rem_euclid(220.0) + 120.0;
            let sail_x = if s < 2 { 258.0 + (sail_z * 0.016 - 2.2).sin() * 9.0 } else { 346.0 + (s as f64 - 2.0) * 16.0 };
            if let (Some(base), Some(top)) = (project(sail_x, VOX_WATER + 1.0, sail_z), project(sail_x, VOX_WATER + 9.0, sail_z)) {
                line_3d(fb, base, top, PEPTO[1]);
                put_3d(fb, base.0 as i32 + 1, base.1 as i32 - 2, base.2, PEPTO[15]);
                // Trailing white V-wake behind sailboat
                if let Some(wake) = project(sail_x, VOX_WATER + 0.5, sail_z - 7.0) {
                    line_3d(fb, base, wake, PEPTO[3]);
                }
            }
        }

        self.demo_state.voxel = map;
    }
}

/// Build the 512×512 Greater Copenhagen & Øresund elevation + material voxel map:
/// Sjælland (Valby Bakke, Bellahøj, Dyrehaven, The Lakes / Søerne, Kastellet 5-pointed
/// star fortress, Slotsholmen & Indre By), Copenhagen Harbour + bridges, Amager
/// (Christianshavn, Operaen, CopenHill, Amager Fælled, Strandpark & lagoon, Kastrup),
/// Øresund (Trekroner, Middelgrunden, Saltholm, Peberholm, Øresund Bridge) & Malmö.
fn voxel_map() -> Vec<VoxelCell> {
    let noise = |x: f64, z: f64, p: usize, o: u64| {
        let n = (VOX_N / p).max(1);
        let (gx, gz) = (x / p as f64, z / p as f64);
        let (ix, iz) = (gx.floor() as usize, gz.floor() as usize);
        let (fx, fz) = (gx - ix as f64, gz - iz as f64);
        let (sx, sz) = (fx * fx * (3.0 - 2.0 * fx), fz * fz * (3.0 - 2.0 * fz));
        let at = |i: usize, j: usize| (hash(((j % n) * n + i % n) as u64 * 7 + o * 7919) % 1024) as f64 / 1023.0;
        let top = at(ix, iz) + (at(ix + 1, iz) - at(ix, iz)) * sx;
        let bottom = at(ix, iz + 1) + (at(ix + 1, iz + 1) - at(ix, iz + 1)) * sx;
        top + (bottom - top) * sz
    };

    let mut height = vec![VOX_WATER; VOX_N * VOX_N];
    let mut kind = vec![0u8; VOX_N * VOX_N];

    for z in 0..VOX_N {
        let zf = z as f64;
        // Sjælland east coastline curving from Kalveboderne up through Nordhavn & Hellerup
        let sjaelland_x = 248.0
            + (zf * 0.0125).sin() * 14.0
            + if (224.0..364.0).contains(&zf) { ((zf - 224.0) / 140.0 * std::f64::consts::PI).sin() * 18.0 } else { 0.0 }
            - if zf > 376.0 { (zf - 376.0) * 0.14 } else { 0.0 };
        // Copenhagen Harbour channel between Sjælland and Amager
        let harbor_cx = 258.0 + (zf * 0.016 - 2.2).sin() * 9.0;
        // Skåne / Malmö western coastline on the east shore of Øresund
        let malmo_x = 452.0 - (zf * 0.015 + 0.8).sin() * 16.0 + if zf > 350.0 { (zf - 350.0) * 0.18 } else { 0.0 };

        for x in 0..VOX_N {
            let xf = x as f64;
            let idx = z * VOX_N + x;
            let n1 = noise(xf, zf, 64, 1);
            let n2 = noise(xf, zf, 32, 2);
            let n3 = noise(xf, zf, 16, 3);
            let n4 = noise(xf, zf, 8, 4);
            // Rich sculpted Nordic moraine relief
            let ridge = 1.0 - (n2 * 2.0 - 1.0).abs();
            let gentle = n1 * 22.0 + ridge * ridge * 14.0 + n3 * 7.0 + n4 * 3.0;

            let in_sjaelland = xf < sjaelland_x;
            // Amager island
            let dx_am = (xf - 302.0) / 43.0;
            let dz_am = (zf - 176.0) / 114.0;
            let in_amager = dx_am * dx_am + dz_am * dz_am < 1.0 + (n1 - 0.5) * 0.22 && xf > harbor_cx + 8.5;
            // Refshaleøen / Holmen peninsula
            let in_holmen = (268.0..302.0).contains(&xf) && (268.0..318.0).contains(&zf);
            // Amager Strandpark barrier sand island separated by a calm blue lagoon!
            let dx_bar = (xf - 338.0) / 6.5;
            let dz_bar = (zf - 220.0) / 46.0;
            let in_strand_bar = dx_bar * dx_bar + dz_bar * dz_bar < 1.0;
            // Saltholm island in Øresund
            let dx_sa = (xf - 388.0) / 18.0;
            let dz_sa = (zf - 214.0) / 36.0;
            let in_saltholm = dx_sa * dx_sa + dz_sa * dz_sa < 1.0 + (n2 - 0.5) * 0.18;
            // Peberholm artificial island (bridge-tunnel transition)
            let dx_pe = (xf - 384.0) / 18.0;
            let dz_pe = (zf - 132.0) / 7.5;
            let in_peberholm = dx_pe * dx_pe + dz_pe * dz_pe < 1.0;
            // Trekroner octagonal sea fort guarding the harbour entrance
            let in_trekroner = (xf - 294.0).powi(2) + (zf - 336.0).powi(2) < 30.0;
            // Malmö / Skåne eastern shore
            let in_malmo = xf > malmo_x;

            let mut h = VOX_WATER;
            let mut k = 0u8;

            if in_sjaelland {
                // Smooth coastal slope from water's edge up into gentle Danish moraine hills
                let coast_ease = ((sjaelland_x - xf) / 22.0).clamp(0.0, 1.0);
                let coast_s = coast_ease * coast_ease * (3.0 - 2.0 * coast_ease);
                let valby = (-(((xf - 168.0).powi(2) + (zf - 236.0).powi(2)) / 2600.0)).exp() * 44.0;
                let bellahoj = (-(((xf - 152.0).powi(2) + (zf - 336.0).powi(2)) / 3200.0)).exp() * 48.0;
                let dyrehaven = (-(((xf - 208.0).powi(2) + (zf - 448.0).powi(2)) / 3800.0)).exp() * 42.0;
                let inland = ((sjaelland_x - xf) / 120.0).clamp(0.0, 1.0) * 14.0;
                h = VOX_WATER + 3.0 + (gentle * 0.72 + valby + bellahoj + dyrehaven + inland) * coast_s;
                k = 1;

                // Indre By / Vesterbro / Nørrebro / Østerbro urban grid with varied terracotta rooftops
                let in_city = (190.0..sjaelland_x - 2.0).contains(&xf) && (214.0..324.0).contains(&zf);
                if in_city {
                    let gx = x % 6;
                    let gz = z % 6;
                    let street = gx == 0 || gz == 0 || (x % 18 == 1) || (z % 18 == 1);
                    let courtyard = gx == 3 && gz == 3;
                    if street {
                        h = VOX_WATER + 11.0 + valby * 0.35;
                        k = 7;
                    } else if courtyard {
                        h = VOX_WATER + 12.0 + valby * 0.35;
                        k = 1;
                    } else {
                        let bh = 14.0 + ((hash((x / 6) as u64 * 97 + (z / 6) as u64 * 31) % 100) as f64 / 100.0) * 16.0;
                        h = VOX_WATER + 11.0 + valby * 0.35 + bh;
                        k = 2;
                    }
                }

                // The Lakes (Søerne): 3 parallel-sided blue basins + bridges (Dronning Louises Bro)
                let lake_axis = 216.0 + (zf - 244.0) * 0.25;
                if (238.0..312.0).contains(&zf)
                    && (xf - lake_axis).abs() < 6.5
                    && !((261.0..264.0).contains(&zf) || (285.0..288.0).contains(&zf))
                {
                    h = VOX_WATER;
                    k = 0;
                }

                // Slotsholmen horseshoe canal around Christiansborg Slot
                let sd = ((xf - 248.0).powi(2) + (zf - 255.0).powi(2)).sqrt();
                if (9.0..11.5).contains(&sd) && xf < 254.0 {
                    h = VOX_WATER;
                    k = 0;
                }

                // Fælledparken, Kongens Have & Frederiksberg Have green parks
                if ((xf - 228.0).powi(2) + (zf - 324.0).powi(2) < 420.0)
                    || ((xf - 184.0).powi(2) + (zf - 248.0).powi(2) < 380.0)
                    || ((xf - 246.0).powi(2) + (zf - 284.0).powi(2) < 95.0)
                {
                    k = 1;
                    h = (h - 10.0).max(VOX_WATER + 10.0 + n3 * 8.0);
                }

                // Kastellet: iconic 5-pointed star fortress (blue moat + green star ramparts + red barracks)!
                let (kx, kz) = (xf - 262.0, zf - 304.0);
                let kr = (kx * kx + kz * kz).sqrt();
                let ka = kz.atan2(kx);
                let star_r = 12.0 + 4.4 * (5.0 * ka).cos();
                if kr < star_r + 3.2 {
                    if kr > star_r {
                        h = VOX_WATER;
                        k = 0; // star moat
                    } else if kr > star_r - 3.2 {
                        h = VOX_WATER + 20.0;
                        k = 1; // green star rampart earthworks
                    } else if (kx.abs() < 5.5 && kz.abs() < 5.5) && (kx.abs() > 2.0 || kz.abs() > 2.0) {
                        h = VOX_WATER + 22.0;
                        k = 2; // classic red-brick barracks
                    } else {
                        h = VOX_WATER + 11.0;
                        k = 1;
                    }
                }
            } else if in_strand_bar {
                // Amager Strandpark golden sand barrier island
                h = VOX_WATER + 5.0 + n4 * 4.0;
                k = 3;
            } else if in_amager || in_holmen {
                let r_am = (dx_am * dx_am + dz_am * dz_am).sqrt();
                let am_ease = ((1.05 - r_am) / 0.25).clamp(0.0, 1.0);
                h = VOX_WATER + 3.0 + gentle * 0.36 * am_ease;
                k = 1;
                // Carve Amager Strandpark turquoise lagoon between Amager and barrier island
                if in_amager && (324.0..333.0).contains(&xf) && (180.0..260.0).contains(&zf) {
                    h = VOX_WATER;
                    k = 0;
                }
                // Christianshavn urban blocks + central canal + zigzag ramparts
                if (266.0..290.0).contains(&xf) && (244.0..280.0).contains(&zf) {
                    if (xf - 277.0).abs() < 2.2 {
                        h = VOX_WATER;
                        k = 0;
                    } else {
                        let street = x % 6 == 0 || z % 6 == 0;
                        h = VOX_WATER + 10.0 + if street { 1.0 } else { 14.0 + n4 * 10.0 };
                        k = if street { 7 } else { 2 };
                    }
                }
                // CopenHill (Amager Bakke): iconic sloped green ski-slope roof on Refshaleøen!
                if (284.0..301.0).contains(&xf) && (286.0..300.0).contains(&zf) {
                    let slope = ((xf - 284.0) / 17.0).clamp(0.0, 1.0);
                    h = VOX_WATER + 18.0 + slope * 58.0;
                    k = if slope > 0.85 { 5 } else { 1 };
                }
                // Operaen (Copenhagen Opera House) flat gleaming canopy right on Holmen quay!
                if (269.0..280.0).contains(&xf) && (277.0..287.0).contains(&zf) {
                    h = VOX_WATER + 42.0;
                    k = 5;
                }
                // Kastrup / CPH Airport runways
                if in_amager && (298.0..336.0).contains(&xf) && (94.0..150.0).contains(&zf) {
                    let rw = (xf - zf * 0.55 - 246.0).abs() < 2.5 || (zf - 122.0).abs() < 2.5;
                    k = if rw { 5 } else { 7 };
                    h = VOX_WATER + 7.5;
                }
            } else if in_saltholm {
                h = VOX_WATER + 4.5 + n3 * 5.0;
                k = 1;
            } else if in_peberholm {
                h = VOX_WATER + 7.0 + n4 * 4.0;
                k = 3;
            } else if in_trekroner {
                h = VOX_WATER + 14.0;
                k = 7;
            } else if in_malmo {
                let m_ease = ((xf - malmo_x) / 24.0).clamp(0.0, 1.0);
                let m_s = m_ease * m_ease * (3.0 - 2.0 * m_ease);
                let rise = ((xf - malmo_x) / 70.0).clamp(0.0, 1.0) * 26.0;
                h = VOX_WATER + 3.0 + (gentle * 0.7 + rise) * m_s;
                k = if (188.0..264.0).contains(&zf) && xf > malmo_x + 4.0 && xf < malmo_x + 28.0 && (x % 6 != 0 && z % 6 != 0) {
                    2
                } else {
                    1
                };
            }

            // Carve Copenhagen Harbour channel cleanly between Sjælland and Amager
            if (68.0..338.0).contains(&zf) && (xf - harbor_cx).abs() < 7.2 {
                h = VOX_WATER;
                k = 0;
            }
            // Harbour bridges: Langebro (z=232), Knippelsbro (z=256), Inderhavnsbroen (z=274)
            if (xf - harbor_cx).abs() < 9.0 && ((zf - 232.0).abs() < 1.6 || (zf - 256.0).abs() < 1.6 || (zf - 274.0).abs() < 1.3) {
                h = VOX_WATER + 12.0;
                k = 5;
            }

            // Øresund Bridge spaced concrete support piers (leaving open sparkling blue water
            // underneath the floating 3D arched deck drawn in the depth-occluded overlay pass!)
            if (388.0..464.0).contains(&xf) && (zf - 132.0).abs() < 2.2 {
                let on_pier = [392.0, 400.0, 408.0, 446.0, 454.0, 462.0].iter().any(|&p| (xf - p).abs() < 1.1);
                if on_pier {
                    let arch = ((xf - 384.0) / 84.0 * std::f64::consts::PI).sin();
                    h = VOX_WATER + 19.0 + arch * 27.0;
                    k = 5;
                }
            }
            // Amager–Peberholm Drogden approach embankment
            if (336.0..372.0).contains(&xf) && (zf - 132.0).abs() < 2.2 {
                h = VOX_WATER + 10.0;
                k = 7;
            }

            height[idx] = h;
            kind[idx] = k;
        }
    }

    // Marmorkirken: true smooth hemispherical turquoise copper dome
    for dz in -6i32..=6 {
        for dx in -6i32..=6 {
            let d = ((dx * dx + dz * dz) as f64).sqrt();
            if d <= 6.2 {
                let f = (d / 6.2).min(1.0);
                let h = 58.0 + 36.0 * (1.0 - f * f).sqrt();
                let idx = (286 + dz) as usize * VOX_N + (258 + dx) as usize;
                height[idx] = height[idx].max(h);
                kind[idx] = 4;
            }
        }
    }

    // Stamp signature 3D architectural spires, domes, bridge H-pylons & offshore wind towers
    let mut stamp_tower = |cx: usize, cz: usize, r: usize, top: f64, base: f64, col_kind: u8, taper: bool| {
        for dz in -(r as i32)..=(r as i32) {
            for dx in -(r as i32)..=(r as i32) {
                let (px, pz) = (cx as i32 + dx, cz as i32 + dz);
                if !(0..VOX_N as i32).contains(&px) || !(0..VOX_N as i32).contains(&pz) {
                    continue;
                }
                let d = ((dx * dx + dz * dz) as f64).sqrt();
                if d <= r as f64 + 0.35 {
                    let h = if taper { top - d / (r as f64 + 0.45) * (top - base) } else { top };
                    let idx = pz as usize * VOX_N + px as usize;
                    if h > height[idx] {
                        height[idx] = h;
                        kind[idx] = col_kind;
                    }
                }
            }
        }
    };
    // Rådhustårnet (City Hall), Christiansborg, Vor Frelsers golden spiral spire,
    // Marmorkirken golden lantern, Rundetårn, CopenHill chimney, Carlsberg Bohrs Tårn
    stamp_tower(232, 252, 3, 128.0, 72.0, 4, true);
    stamp_tower(248, 255, 3, 136.0, 74.0, 4, true);
    stamp_tower(272, 258, 3, 134.0, 70.0, 6, true);
    stamp_tower(258, 286, 1, 106.0, 94.0, 6, true);
    stamp_tower(242, 272, 3, 102.0, 96.0, 2, false);
    stamp_tower(296, 294, 2, 122.0, 94.0, 5, false);
    stamp_tower(194, 236, 3, 114.0, 106.0, 5, false);
    // Øresund Bridge twin pairs of white cable-stayed H-pylons!
    for &(px, pz) in &[(414, 128), (414, 136), (438, 128), (438, 136)] {
        stamp_tower(px, pz, 2, 148.0, 88.0, 5, true);
    }
    // Turning Torso in Malmö
    stamp_tower(462, 224, 3, 152.0, 86.0, 5, true);
    // Middelgrunden 12 offshore wind turbine masts
    for (tx, tz, hub_y) in middelgrunden_turbines() {
        stamp_tower(tx as usize, tz as usize, 1, hub_y, 64.0, 5, true);
    }

    // Bake directional sunset lighting + distinct top & vertical side-wall colors per cell
    let h_at = |x: usize, z: usize| height[z.min(VOX_N - 1) * VOX_N + x.min(VOX_N - 1)];
    let mut out = Vec::with_capacity(VOX_N * VOX_N);
    for z in 0..VOX_N {
        for x in 0..VOX_N {
            let idx = z * VOX_N + x;
            let here = height[idx];
            let k = kind[idx];
            let (dx, dz) = (
                (h_at((x + 3).min(VOX_N - 1), z) - h_at(x.saturating_sub(3), z)) * 0.28,
                (h_at(x, (z + 3).min(VOX_N - 1)) - h_at(x, z.saturating_sub(3))) * 0.28,
            );
            // Dramatic low-angle Nordic sunset light from west-northwest
            let light = (0.48 + (dx * 0.85 - dz * 0.45) * 0.14).clamp(0.0, 1.0);
            let bay = BAYER[(z & 3) * 4 + (x & 3)] as f64;
            let pick_ramp = |r: &[u8], l: f64| -> u8 {
                let s = l.clamp(0.0, 0.999) * (r.len() - 1) as f64;
                let i = s as usize + usize::from(bay < s.fract() * 16.0);
                r[i.min(r.len() - 1)]
            };

            let (top, side) = match k {
                0 => {
                    // Mark coastal shallows (within 3 cells of land) with turquoise `3`
                    let near_land = h_at((x + 3).min(VOX_N - 1), z) > VOX_WATER + 1.0
                        || h_at(x.saturating_sub(3), z) > VOX_WATER + 1.0
                        || h_at(x, (z + 3).min(VOX_N - 1)) > VOX_WATER + 1.0
                        || h_at(x, z.saturating_sub(3)) > VOX_WATER + 1.0;
                    if near_land { (3, 6) } else { (6, 6) }
                }
                1 => {
                    // Sculpted Danish green hills: dark pine valleys -> lush forest green -> sunlit lime crests
                    let elev_lift = ((here - VOX_WATER) / 85.0).clamp(0.0, 0.30);
                    let t = pick_ramp(&[11, 5, 5, 13, 7], (0.20 + light * 0.66 + elev_lift).min(0.99));
                    let s = pick_ramp(&[11, 5, 5, 5, 13], (0.22 + light * 0.56).min(0.92));
                    (t, s)
                }
                2 => {
                    // Copenhagen urban blocks: terracotta / brick rooftops on top, warm shaded brick sides
                    let t = pick_ramp(&[2, 8, 10, 7], (0.25 + light * 0.7).min(0.95));
                    let s = pick_ramp(&[9, 2, 11, 8], (0.20 + light * 0.55).min(0.85));
                    (t, s)
                }
                3 => {
                    // Amager Strandpark golden sand dunes
                    let t = pick_ramp(&[8, 15, 7, 1], (0.35 + light * 0.6).min(0.98));
                    (t, 8)
                }
                4 => {
                    // Patinated green/turquoise copper domes & royal spires
                    let t = pick_ramp(&[5, 3, 13, 1], (0.35 + light * 0.65).min(0.98));
                    let s = pick_ramp(&[6, 5, 3], (0.25 + light * 0.6).min(0.95));
                    (t, s)
                }
                5 => {
                    // Gleaming white/silver Øresund Bridge, H-pylons, Operaen & Turning Torso
                    let t = pick_ramp(&[12, 15, 1], (0.45 + light * 0.55).min(0.99));
                    let s = pick_ramp(&[11, 12, 15], (0.30 + light * 0.5).min(0.95));
                    (t, s)
                }
                6 => {
                    // Vor Frelsers Kirke dark tower + bright golden spiral spire
                    (pick_ramp(&[8, 7, 1], (0.45 + light * 0.55).min(0.99)), 11)
                }
                _ => {
                    // Streets, harbour quays, Trekroner & Kastrup tarmac
                    let t = pick_ramp(&[11, 12, 15], (0.25 + light * 0.55).min(0.9));
                    (t, 11)
                }
            };
            out.push(VoxelCell { h: here.clamp(VOX_WATER, 255.0) as u8, top, side, kind: k });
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
        // smooth Bayer-dithered copper bars behind
        for y in 0..H {
            self.row_dither(y as i32, bars, 0.14 + (0.32 + self.kick * 0.12) * ((y as f64 * 0.085 - t * 3.0).sin() * 0.5 + 0.5));
        }
        // the beer's bubbles, rising up the sides with white specular glints
        if std::ptr::eq(pic, BEER) {
            for i in 0..42u64 {
                let h = hash(i * 31 + 7);
                let x = (h % 78) as f64 + if i % 2 == 0 { 4.0 } else { 238.0 } + (t * 3.0 + i as f64).sin() * 3.5;
                let y = (H as f64 - ((h >> 12) % H as u64) as f64 - t * (22.0 + (i % 4) as f64 * 10.0) - self.kick * 4.0).rem_euclid(H as f64);
                let r = 1.5 + (i % 3) as f64;
                for dy in -(r as i32)..=r as i32 {
                    let half = (r * r - (dy * dy) as f64).sqrt();
                    self.span(y as i32 + dy, x - half, x + half + 1.0, PEPTO[if dy < 0 { 1 } else { 7 }]);
                }
            }
        }
        // crisp framed border around the photo
        for sy in 0..160 {
            self.span(sy, 83.0, 85.0, PEPTO[0]);
            self.span(sy, 235.0, 237.0, PEPTO[0]);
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
        // the scroller, in a black band with glowing dithered copper edges
        for y in 160..195 {
            if y == 160 || y == 194 {
                self.row_dither(y, bars, 0.85 + beat * 0.14);
            } else if y == 161 || y == 193 {
                self.row_dither(y, bars, 0.45 + beat * 0.25);
            } else {
                self.row(y, PEPTO[0]);
            }
        }
        self.big_scroller(msg, t, 164.0, 3, 2.0, bars);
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
        // the raster line into the border colour: pulsing subtly with beat & kick once running
        let jitter = if self.demo_state.calm { 0 } else { (hash((t * 50.0) as u64) % 3) as usize };
        let beat_shift = if self.demo_state.calm { 0 } else { (self.kick * 4.0 + self.beat * 2.0) as usize };
        for y in 0..roll {
            let border = if rasters { PEPTO[((y + jitter + beat_shift) / 2) & 15] } else { PEPTO[14] };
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
/// Utah teapot act: pull back to C64 monitor -> warp world OUT into teapot ->
/// rotate with Phong shading -> slow down -> warp world back INTO C64 -> load Copenhagen
const GEO_TP_OUT: f64 = 53.5; // world warps out of C64 screen into teapot
const GEO_TP_FULL: f64 = 57.5; // pure Phong teapot showcase begins
const GEO_TP_SLOW: f64 = 65.0; // rotation smoothly decelerates
const GEO_TP_BACK: f64 = 70.5; // world warps back out of teapot into C64
const GEO_LOAD: f64 = 75.2; // LOAD"COPENHAGEN",8,1 on C64 monitor
const GEO_END: f64 = 85.0;

#[derive(Clone, Copy)]
struct TeapotVert {
    p: [f64; 3],
    n: [f64; 3],
}

#[derive(Clone, Copy)]
struct TeapotTri {
    v: [TeapotVert; 3],
}

fn v3_norm(v: [f64; 3]) -> [f64; 3] {
    let l = (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]).sqrt().max(1e-9);
    [v[0] / l, v[1] / l, v[2] / l]
}

fn v3_cross(a: [f64; 3], b: [f64; 3]) -> [f64; 3] {
    [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
}

fn v3_dot(a: [f64; 3], b: [f64; 3]) -> f64 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}

/// Push a triangle guaranteed to have outward-facing winding matching its vertex normals.
fn push_outward(tris: &mut Vec<TeapotTri>, a: TeapotVert, b: TeapotVert, c: TeapotVert) {
    let e1 = [b.p[0] - a.p[0], b.p[1] - a.p[1], b.p[2] - a.p[2]];
    let e2 = [c.p[0] - a.p[0], c.p[1] - a.p[1], c.p[2] - a.p[2]];
    let gn = v3_cross(e1, e2);
    let an = [a.n[0] + b.n[0] + c.n[0], a.n[1] + b.n[1] + c.n[1], a.n[2] + b.n[2] + c.n[2]];
    if v3_dot(gn, an) >= 0.0 {
        tris.push(TeapotTri { v: [a, b, c] });
    } else {
        tris.push(TeapotTri { v: [a, c, b] });
    }
}

fn eval_bezier(p: [[f64; 2]; 4], s: f64) -> ([f64; 2], [f64; 2]) {
    let u = 1.0 - s;
    let pos = [
        u * u * u * p[0][0] + 3.0 * u * u * s * p[1][0] + 3.0 * u * s * s * p[2][0] + s * s * s * p[3][0],
        u * u * u * p[0][1] + 3.0 * u * u * s * p[1][1] + 3.0 * u * s * s * p[2][1] + s * s * s * p[3][1],
    ];
    let tan = [
        3.0 * u * u * (p[1][0] - p[0][0]) + 6.0 * u * s * (p[2][0] - p[1][0]) + 3.0 * s * s * (p[3][0] - p[2][0]),
        3.0 * u * u * (p[1][1] - p[0][1]) + 6.0 * u * s * (p[2][1] - p[1][1]) + 3.0 * s * s * (p[3][1] - p[2][1]),
    ];
    (pos, tan)
}

/// Martin Newell's classic Utah Teapot: smooth lathe body + domed lid & knob,
/// graceful S-curved spout, and arched ear handle, with analytic outward normals
/// and spherical world coordinates for warping to/from the Earth map.
fn teapot_mesh() -> Vec<TeapotTri> {
    let mut tris = Vec::with_capacity(1400);
    // 1. Body + lid + finial knob lathe profile: (radius, y) from base center to knob top
    const PROFILE: [(f64, f64); 21] = [
        (0.001, -0.76),
        (0.72, -0.76),
        (0.88, -0.70),
        (1.06, -0.50),
        (1.18, -0.22),
        (1.20, 0.04),
        (1.12, 0.28),
        (0.96, 0.48),
        (0.82, 0.60),
        (0.87, 0.66),
        (0.84, 0.70),
        (0.73, 0.68),
        (0.71, 0.74),
        (0.58, 0.85),
        (0.36, 0.91),
        (0.14, 0.93),
        (0.11, 0.99),
        (0.22, 1.06),
        (0.23, 1.14),
        (0.14, 1.20),
        (0.001, 1.22),
    ];
    // Outward 2D profile normals (nr, ny) computed from central differences along the curve
    let pnorm: Vec<(f64, f64)> = (0..PROFILE.len())
        .map(|i| {
            let prev = PROFILE[i.saturating_sub(1)];
            let next = PROFILE[(i + 1).min(PROFILE.len() - 1)];
            let (dr, dy) = (next.0 - prev.0, next.1 - prev.1);
            let l = (dr * dr + dy * dy).sqrt().max(1e-9);
            // Going upward (dy > 0), outward normal is (+dy, -dr)
            (dy / l, -dr / l)
        })
        .collect();

    let segs = 28usize;
    let mk_lathe = |pi: usize, si: usize| -> TeapotVert {
        let ang = (si % segs) as f64 / segs as f64 * TAU;
        let (ca, sa) = (ang.cos(), ang.sin());
        let (r, y) = PROFILE[pi];
        let (nr, ny) = pnorm[pi];
        let p = [r * ca, y, r * sa];
        let n = v3_norm([nr * ca, ny, nr * sa]);
        TeapotVert { p, n }
    };
    for pi in 0..PROFILE.len() - 1 {
        for si in 0..segs {
            let a = mk_lathe(pi, si);
            let b = mk_lathe(pi, si + 1);
            let c = mk_lathe(pi + 1, si + 1);
            let d = mk_lathe(pi + 1, si);
            push_outward(&mut tris, a, b, c);
            push_outward(&mut tris, a, c, d);
        }
    }

    // 2. Curved tubular appendages: spout (+x) & handle (-x)
    let mut add_tube = |ctrl: [[f64; 2]; 4], steps: usize, radial: usize, rad_fn: fn(f64) -> (f64, f64)| {
        let mut rings: Vec<Vec<TeapotVert>> = Vec::with_capacity(steps + 1);
        for st in 0..=steps {
            let s = st as f64 / steps as f64;
            let (pos, tan) = eval_bezier(ctrl, s);
            let tl = (tan[0] * tan[0] + tan[1] * tan[1]).sqrt().max(1e-9);
            let (nx, ny) = (-tan[1] / tl, tan[0] / tl);
            let (rx, rz) = rad_fn(s);
            let mut ring = Vec::with_capacity(radial);
            for ri in 0..radial {
                let th = ri as f64 / radial as f64 * TAU;
                let (ct, st_a) = (th.cos(), th.sin());
                let p = [pos[0] + nx * rx * ct, pos[1] + ny * rx * ct, rz * st_a];
                let n = v3_norm([nx * ct / rx.max(0.01), ny * ct / rx.max(0.01), st_a / rz.max(0.01)]);
                ring.push(TeapotVert { p, n });
            }
            rings.push(ring);
        }
        for st in 0..steps {
            for ri in 0..radial {
                let rn = (ri + 1) % radial;
                let a = rings[st][ri];
                let b = rings[st][rn];
                let c = rings[st + 1][rn];
                let d = rings[st + 1][ri];
                push_outward(&mut tris, a, b, c);
                push_outward(&mut tris, a, c, d);
            }
        }
    };

    // Spout: wide base embedded in right belly, S-curving up to a tapered pouring lip
    add_tube(
        [[0.82, -0.34], [1.62, -0.28], [1.30, 0.44], [1.74, 0.67]],
        12,
        10,
        |s| {
            let r = 0.27 * (1.0 - s).powf(1.25) + 0.082 * s + if s > 0.88 { (s - 0.88) * 0.14 } else { 0.0 };
            (r, r * 0.94)
        },
    );
    // Handle: classic arched ear loop on the left side
    add_tube(
        [[-0.82, 0.46], [-1.82, 0.62], [-1.84, -0.26], [-0.96, -0.34]],
        14,
        10,
        |s| {
            let pinch = 1.0 - 0.18 * (s * std::f64::consts::PI).sin();
            (0.095 * pinch, 0.135 * pinch)
        },
    );

    tris
}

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
        // After diving home to Copenhagen (48 s):
        //   49.0..53.0 -> pull back onto the C64 1702 monitor
        //   53.5..57.5 -> warp the world OUT of the C64 screen into a 3D Utah Teapot
        //   57.5..70.5 -> rotate the Utah Teapot with Phong shading effects, then slow down
        //   70.5..75.2 -> warp the world back INTO the C64 screen
        //   75.2..85.0 -> LOAD"COPENHAGEN",8,1 -> READY. -> CRT power off
        if (GEO_TP_OUT..GEO_LOAD).contains(&st) {
            self.geo_teapot_act(t, st, view, calm, beat_no);
            return;
        }
        // out of the screen: either initial pullback (49..53.5) or final C64 load (75.2..85)
        let out = if st >= GEO_LOAD { 1.0 } else { smooth(p[8] + 1.0, p[8] + 4.8, st) };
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
            // Only type LOAD"COPENHAGEN",8,1 on the final return to the C64 monitor (after the Utah teapot!)
            if st >= GEO_LOAD {
                let c = PEPTO[14];
                let lines = ["LOAD\"COPENHAGEN\",8,1", "", "SEARCHING FOR COPENHAGEN", "LOADING", "READY."];
                let shown = ((st - GEO_LOAD - 0.3) / 1.1).max(0.0) as usize;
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

    /// The Utah Teapot act inside the coordinates scene:
    /// 1) Transmorphs the world on the C64 1702 screen OUT into a 3D world-mapped Utah Teapot
    /// 2) Rotates the teapot with per-pixel Blinn-Phong shading effects across oceans & continents
    /// 3) Smoothly slows the rotation down to a graceful 3/4 hero pose
    /// 4) Geometrically transmorphs the 3D Utah Teapot straight back INTO the C64 1702 screen
    fn geo_teapot_act(&mut self, t: f64, st: f64, base_view: MapView, calm: bool, beat_no: u64) {
        if self.demo_state.teapot.is_empty() {
            self.demo_state.teapot = teapot_mesh();
        }
        let (beat, kick, filter) = (self.beat, self.kick, self.filter);

        // Morph factor m:
        //   0.0 = flat rectangular C64 1702 monitor screen (60..260, 18..134)
        //   1.0 = full 3D sculpted world-mapped Utah Teapot floating in starry space
        let m_out = smooth(GEO_TP_OUT, GEO_TP_FULL, st);
        let m_in = 1.0 - smooth(GEO_TP_BACK, GEO_LOAD - 0.3, st);
        let m = m_out.min(m_in);

        // Room & C64 1702 monitor visibility: present whenever the teapot is transmorphing from/into the CRT!
        let room_k = (1.0 - smooth(GEO_TP_OUT + 1.2, GEO_TP_FULL, st)).max(smooth(GEO_TP_BACK + 0.6, GEO_LOAD - 0.8, st));

        // 1. Background: deep starry studio (and the C64 room/1702 monitor fading in/out during transmorph!)
        for y in 0..H {
            let f = y as f64 / H as f64;
            let glow = if y > 138 { ((y - 138) as f64 / 62.0) * 0.14 } else { (1.0 - f).powi(2) * 0.04 };
            self.row_dither(y as i32, RAMP_BLUE, glow);
        }
        for i in 0..85u64 {
            let h = hash(i * 131 + 7);
            let (x, y) = ((h % W as u64) as usize, ((h >> 12) % H as u64) as usize);
            let tw = ((t * 2.2 + i as f64).sin() * 0.5 + 0.5) * if i % 3 == 0 { 1.0 } else { 0.5 };
            self.fb[y * W + x] = PEPTO[[11, 12, 15, 1][(tw * 3.99) as usize]];
        }
        // Subtle receding perspective studio floor grid while the teapot floats in space
        if room_k < 0.85 {
            let grid_vis = 1.0 - room_k;
            for y in 148..H {
                let dy = (y - 144) as f64;
                let z = 620.0 / dy;
                let grid_z = ((z + t * 18.0) / 14.0).fract() < 0.08;
                let fade = ((y - 148) as f64 / 52.0).min(1.0) * grid_vis;
                for x in 0..W {
                    let wx = (x as f64 - 160.0) * z / 150.0;
                    let grid_x = (wx / 14.0).rem_euclid(1.0) < 0.07;
                    if grid_z || grid_x {
                        self.fb[y * W + x] = ramp_dither(RAMP_BLUE, (0.14 + fade * 0.24) * grid_vis, x, y);
                    }
                }
            }
        }

        // Bring in the C64 desk, breadbin, and 1702 monitor casing (with Bayer fade so it never snaps!)
        let crt_rect = geo_screen(1.0); // (60, 18, 200, 116)
        if room_k > 0.01 {
            let space_bg = self.fb.clone();
            self.geo_room(1.0);
            // Render the flat Copenhagen world map inside the CRT glass (revealed cleanly as m -> 0!)
            let map_vis = (1.0 - smooth(GEO_TP_OUT, GEO_TP_OUT + 1.4, st)).max(smooth(GEO_LOAD - 1.5, GEO_LOAD - 0.2, st));
            let (x0, y0, w, h) = crt_rect;
            if map_vis > 0.01 {
                let v = MapView { rect: crt_rect, scale: base_view.scale * w / W as f64, ..base_view };
                self.geo_map(v, None, 0.0, t, calm, beat_no);
                // Dim the flat map smoothly while the transmorphing 3D teapot is emerging/landing over it
                if map_vis < 0.99 {
                    for y in y0 as usize..(y0 + h) as usize {
                        for x in x0 as usize..(x0 + w) as usize {
                            if (BAYER[(y & 3) * 4 + (x & 3)] as f64) >= map_vis * 16.0 {
                                self.fb[y * W + x] = PEPTO[0];
                            }
                        }
                    }
                }
            } else {
                // Dark glowing CRT tube waiting to catch the transmorphing teapot
                for y in y0 as usize..(y0 + h) as usize {
                    for x in x0 as usize..(x0 + w) as usize {
                        self.fb[y * W + x] = PEPTO[0];
                    }
                }
            }
            // Bayer-dissolve the C64 room/monitor in and out over the starry studio
            if room_k < 0.99 {
                for y in 0..H {
                    for x in 0..W {
                        if (BAYER[(y & 3) * 4 + (x & 3)] as f64) >= room_k * 16.0 {
                            self.fb[y * W + x] = space_bg[y * W + x];
                        }
                    }
                }
            }
        }

        // Smooth analytic yaw rotation: brisk spin through Phong showcase, then smooth
        // Hermite deceleration to a crisp 3/4 hero angle before transmorphing into the C64!
        let w0 = 1.85; // rad/s peak angular speed
        let slow_d = GEO_TP_BACK - GEO_TP_SLOW; // 5.5 s smooth slowdown
        let raw_yaw = if st < GEO_TP_SLOW {
            (st - GEO_TP_OUT) * w0
        } else if st < GEO_TP_BACK {
            let u = (st - GEO_TP_SLOW) / slow_d;
            (GEO_TP_SLOW - GEO_TP_OUT) * w0 + w0 * slow_d * (u - u * u * u + 0.5 * u * u * u * u)
        } else {
            (GEO_TP_SLOW - GEO_TP_OUT) * w0 + 0.5 * w0 * slow_d
        };
        let rest_raw = (GEO_TP_SLOW - GEO_TP_OUT) * w0 + 0.5 * w0 * slow_d;
        // As m -> 0, yaw eases subtly to face dead-on into the C64 screen plane (0.28 * m)
        let yaw = (raw_yaw - rest_raw) + 0.28 * m;
        let slow_k = smooth(GEO_TP_SLOW, GEO_TP_BACK, st);
        let pitch = (0.24 + (st * 0.65).sin() * 0.16 * (1.0 - slow_k)) * m;

        // World map stays continuously mapped onto the Utah Teapot for the ENTIRE act,
        // while 3 distinct Blinn-Phong lighting moods showcase the shading!
        let (land_ramp, sea_ramp, spec_pow, rim_boost) = if st < GEO_TP_FULL {
            (RAMP_GREEN, RAMP_CYAN, 22.0, 0.24)
        } else if st < 61.5 {
            (RAMP_GREEN, RAMP_CYAN, 28.0, 0.24)
        } else if st < 65.5 {
            (RAMP_FIRE, RAMP_BLUE, 18.0, 0.30)
        } else if st < GEO_TP_BACK {
            (RAMP_GREEN, RAMP_PURPLE, 34.0, 0.42)
        } else {
            (RAMP_GREEN, RAMP_CYAN, 22.0, 0.24)
        };

        // Orbiting primary Blinn-Phong key light + beat-reactive rim/fill light
        let la = (st - GEO_TP_OUT) * 1.45;
        let light1 = v3_norm([la.cos() * 0.82, 0.55 + (la * 0.7).sin() * 0.25, 0.72 + la.sin() * 0.28]);
        let light2 = v3_norm([-0.75, -0.25 + filter * 0.4, 0.55]);
        let half1 = v3_norm([light1[0], light1[1], light1[2] + 1.0]);
        let half2 = v3_norm([light2[0], light2[1], light2[2] + 1.0]);

        let scale = 44.0 * (1.0 + (kick * 0.045 + beat * 0.025) * m);
        let (sy, cy_r) = (yaw.sin(), yaw.cos());
        let (sp, cp) = (pitch.sin(), pitch.cos());
        let rot = |v: [f64; 3]| -> [f64; 3] {
            let (x1, z1) = (v[0] * cy_r + v[2] * sy, -v[0] * sy + v[2] * cy_r);
            let (y2, z2) = (v[1] * cp - z1 * sp, v[1] * sp + z1 * cp);
            [x1, y2, z2]
        };

        // Soft dithered studio shadow beneath the floating teapot (fades cleanly during transmorph)
        if m > 0.25 && room_k < 0.75 {
            let sh_vis = ((m - 0.25) / 0.75).min(1.0) * (1.0 - room_k);
            let (srx, sry) = (scale * 1.35, scale * 0.24);
            for y in (166.0 - sry) as i32..=(166.0 + sry) as i32 {
                if !(0..H as i32).contains(&y) {
                    continue;
                }
                let dy = (y as f64 - 166.0) / sry;
                let hw = srx * (1.0 - dy * dy).max(0.0).sqrt();
                for x in (160.0 - hw).max(0.0) as usize..(160.0 + hw).min(W as f64) as usize {
                    let dx = (x as f64 - 160.0) / srx;
                    let dens = (1.0 - (dx * dx + dy * dy)).clamp(0.0, 1.0) * sh_vis;
                    if (BAYER[(y as usize & 3) * 4 + (x & 3)] as f64) < dens * 12.0 {
                        self.fb[y as usize * W + x] = PEPTO[0];
                    }
                }
            }
        }

        // True 3D geometric transmorph: every teapot vertex smoothly interpolates between
        // its full 3D sculpted Utah Teapot position (m = 1) and the exact rectangular C64
        // 1702 CRT screen plane (m = 0), with spout & handle folding into the CRT edges!
        let (crt_x0, crt_y0, crt_w, crt_h) = crt_rect;
        let crt_cx = crt_x0 + crt_w * 0.5; // 160.0
        let crt_cy = crt_y0 + crt_h * 0.5; // 76.0
        let crt_hw = crt_w * 0.5; // 100.0
        let crt_hh = crt_h * 0.5; // 58.0
        let morph_energy = (m * (1.0 - m) * 4.0).clamp(0.0, 1.0); // peaks at 1.0 mid-transmorph
        // Fade the morphed mesh gently into the crisp flat Copenhagen CRT map at the very endpoints
        let mesh_alpha = (smooth(GEO_TP_OUT + 0.15, GEO_TP_OUT + 1.1, st)) * (1.0 - smooth(GEO_LOAD - 1.15, GEO_LOAD - 0.15, st));

        let mut zbuf = vec![f32::NEG_INFINITY; W * H];
        let mesh = std::mem::take(&mut self.demo_state.teapot);
        let dist = 5.4;
        if mesh_alpha > 0.01 {
            for tri in &mesh {
                let mut sp_pts = [(0.0f64, 0.0f64, 0.0f64); 3];
                let mut norms = [[0.0f64; 3]; 3];
                for k in 0..3 {
                    let rp = rot(tri.v[k].p);
                    let rn = rot(tri.v[k].n);
                    let persp = dist / (dist - rp[2]);
                    let tp_sx = 160.0 + rp[0] * scale * persp;
                    let tp_sy = 104.0 - rp[1] * scale * persp;

                    // Map each rotated vertex onto the flat rectangular 1702 C64 CRT glass:
                    // radial squircle-to-rectangle projection expands the round belly smoothly into
                    // the 4 CRT corners while clamping folds the spout & handle into the screen rims!
                    let ux = (rp[0] / 1.12).clamp(-1.0, 1.0);
                    let uy = ((rp[1] + 0.04) / 0.78).clamp(-1.0, 1.0);
                    let rad = (ux * ux + uy * uy).sqrt();
                    let linf = ux.abs().max(uy.abs()).max(1e-5);
                    // Smooth blend from identity near center to full square-out at perimeter
                    let sq = 1.0 + ((rad / linf) - 1.0) * rad.min(1.0);
                    let rx = (ux * sq).clamp(-1.0, 1.0);
                    let ry = (uy * sq).clamp(-1.0, 1.0);
                    let crt_sx = crt_cx + rx * crt_hw;
                    let crt_sy = crt_cy - ry * crt_hh;

                    // Subtle organic shimmer wave while transmorphing between 3D teapot & flat CRT
                    let ripple = if calm { 0.0 } else { (rp[1] * 6.0 + t * 10.0).sin() * morph_energy * 3.5 };
                    let sx = crt_sx + (tp_sx - crt_sx) * m + ripple;
                    let sy = crt_sy + (tp_sy - crt_sy) * m;
                    // Depth flattens toward z = 0 on the CRT glass (keeping front faces slightly ahead of back)
                    let sz = rp[2] * (0.15 + 0.85 * m);
                    sp_pts[k] = (sx, sy, sz);

                    // Surface normal smoothly flattens to [0, 0, +1] (flat CRT glass) as m -> 0
                    norms[k] = v3_norm([rn[0] * m, rn[1] * m, rn[2] * m + (1.0 - m)]);
                }
                // Screen-space signed area (negative = front-facing outward winding)
                let area = (sp_pts[1].0 - sp_pts[0].0) * (sp_pts[2].1 - sp_pts[0].1) - (sp_pts[1].1 - sp_pts[0].1) * (sp_pts[2].0 - sp_pts[0].0);
                if area >= -0.2 {
                    continue;
                }
                let inv_area = 1.0 / area;
                let min_x = sp_pts[0].0.min(sp_pts[1].0).min(sp_pts[2].0).floor().max(0.0) as usize;
                let max_x = sp_pts[0].0.max(sp_pts[1].0).max(sp_pts[2].0).ceil().min(W as f64 - 1.0) as usize;
                let min_y = sp_pts[0].1.min(sp_pts[1].1).min(sp_pts[2].1).floor().max(0.0) as usize;
                let max_y = sp_pts[0].1.max(sp_pts[1].1).max(sp_pts[2].1).ceil().min(H as f64 - 1.0) as usize;

                for py in min_y..=max_y {
                    let fy = py as f64 + 0.5;
                    for px in min_x..=max_x {
                        let fx = px as f64 + 0.5;
                        let w0 = ((sp_pts[1].0 - fx) * (sp_pts[2].1 - fy) - (sp_pts[1].1 - fy) * (sp_pts[2].0 - fx)) * inv_area;
                        if w0 < -1e-4 {
                            continue;
                        }
                        let w1 = ((sp_pts[2].0 - fx) * (sp_pts[0].1 - fy) - (sp_pts[2].1 - fy) * (sp_pts[0].0 - fx)) * inv_area;
                        if w1 < -1e-4 {
                            continue;
                        }
                        let w2 = 1.0 - w0 - w1;
                        if w2 < -1e-4 {
                            continue;
                        }
                        let z = (w0 * sp_pts[0].2 + w1 * sp_pts[1].2 + w2 * sp_pts[2].2) as f32;
                        let idx = py * W + px;
                        if z <= zbuf[idx] {
                            continue;
                        }
                        let b = BAYER[(py & 3) * 4 + (px & 3)] as f64;
                        if mesh_alpha < 0.99 && b >= mesh_alpha * 16.0 {
                            continue;
                        }
                        zbuf[idx] = z;

                        // Interpolated per-pixel surface normal (true Phong shading!)
                        let nx = w0 * norms[0][0] + w1 * norms[1][0] + w2 * norms[2][0];
                        let ny = w0 * norms[0][1] + w1 * norms[1][1] + w2 * norms[2][1];
                        let nz = w0 * norms[0][2] + w1 * norms[1][2] + w2 * norms[2][2];
                        let n = v3_norm([nx, ny, nz]);

                        let diff1 = v3_dot(n, light1).max(0.0);
                        let diff2 = v3_dot(n, light2).max(0.0);
                        let spec1 = v3_dot(n, half1).max(0.0).powf(spec_pow) * m;
                        let spec2 = v3_dot(n, half2).max(0.0).powf(16.0) * (0.24 + kick * 0.22) * m;
                        let fresnel = (1.0 - n[2].clamp(0.0, 1.0)).powf(2.5) * (rim_boost + beat * 0.14) * m;

                        // Seamless spherical Earth projection from interpolated 3D object-space position
                        let ox = w0 * tri.v[0].p[0] + w1 * tri.v[1].p[0] + w2 * tri.v[2].p[0];
                        let oy = w0 * tri.v[0].p[1] + w1 * tri.v[1].p[1] + w2 * tri.v[2].p[1];
                        let oz = w0 * tri.v[0].p[2] + w1 * tri.v[1].p[2] + w2 * tri.v[2].p[2];
                        let lon = ((oz.atan2(ox).to_degrees() - 75.0) + 180.0).rem_euclid(360.0) - 180.0;
                        let lat = ((oy - 0.12) / 1.05 * 78.0).clamp(-82.0, 82.0);
                        let land = geo_land(lat, lon, true);
                        let on_grid = !land && ((lat.rem_euclid(30.0) < 1.6) || (lon.rem_euclid(30.0) < 1.8));

                        // When flat on the CRT (m -> 0), even glowing phosphor illumination; when 3D (m -> 1), rich Phong!
                        let spec_gain = if land { 0.68 } else { 1.05 };
                        let phong_shade = (0.10 + diff1 * 0.50 + diff2 * 0.14 + spec1 * spec_gain + spec2 + fresnel).clamp(0.04, 0.999);
                        let crt_shade = if land { 0.72 } else { 0.52 };
                        let shade = (crt_shade + (phong_shade - crt_shade) * m + morph_energy * 0.12).clamp(0.04, 0.999);
                        let col = if on_grid {
                            ramp_dither(RAMP_CYAN, (shade + 0.22).min(0.999), px, py)
                        } else if land {
                            ramp_dither(land_ramp, (0.14 + shade * 0.85).min(0.999), px, py)
                        } else {
                            ramp_dither(sea_ramp, shade, px, py)
                        };
                        self.fb[idx] = col;
                    }
                }
            }
        }
        self.demo_state.teapot = mesh;

        // Subtle CRT scanlines on the 1702 monitor glass once the room is visible
        if room_k > 0.5 {
            for y in (crt_y0 as usize..(crt_y0 + crt_h) as usize).step_by(2) {
                for x in crt_x0 as usize..(crt_x0 + crt_w) as usize {
                    let c = self.fb[y * W + x];
                    self.fb[y * W + x] = 0xff00_0000 | (((c >> 1) & 0x7f7f7f) + ((c >> 2) & 0x3f3f3f));
                }
            }
        }

        // Orbiting key-light star sparkle while the 3D teapot floats in space
        if m > 0.75 && room_k < 0.15 {
            let lx = (160.0 + light1[0] * 118.0) as i32;
            let ly = (96.0 - light1[1] * 68.0) as i32;
            if (4..W as i32 - 4).contains(&lx) && (18..H as i32 - 18).contains(&ly) {
                self.span(ly, (lx - 4) as f64, (lx + 5) as f64, PEPTO[7]);
                for dy in -4..=4 {
                    self.span(ly + dy, lx as f64, (lx + 1) as f64, PEPTO[7]);
                }
                self.span(ly, (lx - 1) as f64, (lx + 2) as f64, PEPTO[1]);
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

// ── Copenhagen Parallax Skyline: sunset over the harbour ────────────────────
// Multi-layer C64 parallax panorama of København: Middelgrunden rotating wind
// turbines & Øresund Bridge on the far horizon; Rådhuset, Tivoli Ferris wheel,
// Rundetårn, Christiansborg, Marmorkirken & Vor Frelsers golden spiral spire
// in mid-ground; Nyhavn's colourful gabled townhouses with SID-reactive windows
// along the quay; and a rippling harbour reflection driven by the live audio wave.

impl Viz {
    fn cph_skyline(&mut self, _text: &str, t: f64, _st: f64) {
        let (voices, beat, kick, snare, bass, filter) = (self.voices, self.beat, self.kick, self.snare, self.bass, self.filter);
        const HORIZON: i32 = 146;

        // 1) Twilight / golden-hour Bayer-dithered C64 sky (y = 0..HORIZON)
        const SKY: &[u8] = &[0, 6, 4, 2, 8, 10, 7];
        let warm = (filter * 0.08 + bass * 0.05).min(0.12);
        for y in 0..HORIZON {
            let f = y as f64 / HORIZON as f64;
            self.row_dither(y, SKY, (f.powf(1.38) * 0.92 + warm * f).min(0.99));
        }

        // Twinkling evening stars in the dark upper sky
        for i in 0..38u64 {
            let h = hash(i * 353 + 19);
            let sx = ((h % W as u64) as f64 - t * 1.4).rem_euclid(W as f64) as usize;
            let sy = (4 + ((h >> 16) % 44)) as usize;
            let tw = ((t * 3.0 + i as f64 * 1.7).sin() * 0.5 + 0.5) > 0.35;
            self.fb[sy * W + sx] = PEPTO[if tw && i % 3 == 0 { 1 } else if tw { 15 } else { 14 }];
        }

        // Crisp crescent moon upper-right (true spherical shadow cut)
        let (mx, my, mr) = (274.0, 26.0, 9.0);
        for dy in -10..=10 {
            for dx in -10..=10 {
                let d1 = ((dx * dx + dy * dy) as f64).sqrt();
                let d2 = (((dx - 4) * (dx - 4) + (dy + 2) * (dy + 2)) as f64).sqrt();
                if d1 <= mr && d2 >= mr - 1.2 {
                    let px = (mx as i32 + dx) as usize;
                    let py = (my as i32 + dy) as usize;
                    if px < W && py < H {
                        self.fb[py * W + px] = PEPTO[if d1 < mr - 1.2 { 1 } else { 7 }];
                    }
                }
            }
        }

        // Glowing low setting sun dipping over western Copenhagen
        let sun_x = 76.0;
        let sun_y = 128.0;
        let sun_r = 22.0 + bass * 2.5 + kick * 2.0;
        for dy in -(sun_r as i32)..=(sun_r as i32) {
            let py = sun_y as i32 + dy;
            if !(0..HORIZON).contains(&py) {
                continue;
            }
            if dy > 5 && (dy % 4 == 0 || (dy > 12 && dy % 4 == 1)) {
                continue;
            }
            let hw = (sun_r * sun_r - (dy * dy) as f64).max(0.0).sqrt();
            let grad = 1.0 - ((dy as f64 + sun_r) / (2.0 * sun_r)).clamp(0.0, 1.0);
            self.span_dither(py, sun_x - hw, sun_x + hw, RAMP_FIRE, (0.50 + grad * 0.48).min(0.99));
        }

        // Drifting layered twilight clouds with warm rim-lit undersides
        for c in 0..5 {
            let cx = ((c as f64 * 78.0 + 30.0) - t * (3.5 + (c % 2) as f64 * 1.5)).rem_euclid(W as f64 + 80.0) - 40.0;
            let cy = 34.0 + (c % 3) as f64 * 18.0;
            for puff in 0..4 {
                let px = cx + puff as f64 * 13.0 - 18.0;
                let py = cy + if puff == 1 || puff == 2 { -3.0 } else { 1.0 };
                let rx = 14.0 + if puff == 1 { 4.0 } else { 0.0 };
                let ry = 5.5 + if puff == 1 || puff == 2 { 2.0 } else { 0.0 };
                for dy in -(ry as i32)..=(ry as i32) {
                    let y = py as i32 + dy;
                    if !(0..HORIZON).contains(&y) {
                        continue;
                    }
                    let hw = rx * (1.0 - (dy as f64 / ry).powi(2)).max(0.0).sqrt();
                    let col = if dy >= (ry as i32 - 1) { PEPTO[10] } else if dy <= -(ry as i32 - 1) { PEPTO[6] } else { PEPTO[4] };
                    self.span(y, px - hw, px + hw, col);
                }
            }
        }

        // Helpers for crisp filled rectangles & lines clamped above the harbour horizon
        fn rect(fb: &mut [u32], x0: i32, y0: i32, x1: i32, y1: i32, col: u32) {
            let ya = y0.max(0);
            let yb = y1.min(HORIZON);
            let xa = x0.max(0);
            let xb = x1.min(W as i32);
            if xa < xb && ya < yb {
                for y in ya..yb {
                    fb[y as usize * W + xa as usize..y as usize * W + xb as usize].fill(col);
                }
            }
        }
        fn line_above(fb: &mut [u32], x0: f64, y0: f64, x1: f64, y1: f64, col: u32) {
            let steps = ((x1 - x0).abs().max((y1 - y0).abs()) as i32).max(1);
            for k in 0..=steps {
                let f = k as f64 / steps as f64;
                let x = (x0 + (x1 - x0) * f).round() as i32;
                let y = (y0 + (y1 - y0) * f).round() as i32;
                if (0..W as i32).contains(&x) && (0..HORIZON).contains(&y) {
                    fb[y as usize * W + x as usize] = col;
                }
            }
        }
        let fb = &mut self.fb;

        // 2) Far Parallax Layer (0.25x): Øresund Bridge silhouette + Middelgrunden rotating wind turbines
        let far_off = (t * 5.0).rem_euclid(320.0);
        for rep in 0..2 {
            let ox = rep as f64 * 320.0 - far_off;
            // Distant Øresund Bridge span + twin tall cable-stayed pylons
            let bx = ox + 178.0;
            rect(fb, bx as i32 - 48, HORIZON - 12, bx as i32 + 54, HORIZON - 10, PEPTO[6]);
            for &px in &[bx - 16.0, bx + 18.0] {
                rect(fb, px as i32 - 1, HORIZON - 40, px as i32 + 2, HORIZON, PEPTO[6]);
                for c in 1..=5 {
                    let dy = c as f64 * 5.0;
                    line_above(fb, px, HORIZON as f64 - 38.0 + dy * 0.4, px - dy * 1.35, HORIZON as f64 - 11.0, PEPTO[4]);
                    line_above(fb, px, HORIZON as f64 - 38.0 + dy * 0.4, px + dy * 1.35, HORIZON as f64 - 11.0, PEPTO[4]);
                }
                // Blinking red aviation beacon atop each pylon
                if ((t * 2.0 + px * 0.1).sin()) > 0.0 {
                    rect(fb, px as i32, HORIZON - 42, px as i32 + 1, HORIZON - 40, PEPTO[10]);
                }
            }
            // Middelgrunden offshore wind turbines (rotating 3-blade rotors!)
            for i in 0..5 {
                let tx = ox + 22.0 + i as f64 * 24.0;
                let hub_y = HORIZON as f64 - 24.0 - (i % 2) as f64 * 4.0;
                rect(fb, tx as i32, hub_y as i32, tx as i32 + 1, HORIZON, PEPTO[11]);
                let rot = t * 1.45 + i as f64 * 0.85;
                for b in 0..3 {
                    let a = rot + b as f64 * (TAU / 3.0);
                    line_above(fb, tx, hub_y, tx + a.cos() * 11.0, hub_y + a.sin() * 11.0, PEPTO[15]);
                }
                if ((t * 2.6 + i as f64).sin()) > 0.2 {
                    rect(fb, tx as i32, hub_y as i32 - 1, tx as i32 + 1, hub_y as i32, PEPTO[2]);
                }
            }
        }

        // 3) Mid Parallax Layer (0.6x): Iconic Copenhagen landmarks!
        const MID_W: f64 = 520.0;
        let mid_off = (t * 14.0).rem_euclid(MID_W);
        for rep in 0..2 {
            let ox = rep as f64 * MID_W - mid_off;

            // (a) Københavns Rådhus (City Hall — Rådhuspladsen)
            let rx = (ox + 38.0) as i32;
            rect(fb, rx - 22, HORIZON - 34, rx + 24, HORIZON, PEPTO[9]);
            rect(fb, rx - 20, HORIZON - 38, rx + 22, HORIZON - 34, PEPTO[5]); // green copper roof
            // Tall City Hall clock tower + spire
            rect(fb, rx + 4, HORIZON - 76, rx + 16, HORIZON, PEPTO[2]);
            rect(fb, rx + 6, HORIZON - 82, rx + 14, HORIZON - 76, PEPTO[5]);
            for dy in 0..22 {
                let hw = ((22 - dy) / 5).max(0);
                rect(fb, rx + 10 - hw, HORIZON - 82 - dy, rx + 11 + hw, HORIZON - 81 - dy, PEPTO[5]);
            }
            // Glowing golden City Hall clock face!
            rect(fb, rx + 8, HORIZON - 69, rx + 13, HORIZON - 64, PEPTO[7]);
            rect(fb, rx + 10, HORIZON - 68, rx + 11, HORIZON - 66, PEPTO[0]);
            // Warm lit facade windows
            for wy in (HORIZON - 30..HORIZON - 8).step_by(6) {
                for wx in (rx - 18..rx + 2).step_by(5) {
                    if (wx + wy) % 3 != 0 {
                        rect(fb, wx, wy, wx + 2, wy + 3, PEPTO[7]);
                    }
                }
            }

            // (b) Tivoli Gardens: spinning Ferris wheel + illuminated pagoda!
            let tx = ox + 124.0;
            let ty = HORIZON as f64 - 44.0;
            let fr = 22.0;
            // Support A-frame legs
            line_above(fb, tx, ty, tx - 14.0, HORIZON as f64, PEPTO[11]);
            line_above(fb, tx, ty, tx + 14.0, HORIZON as f64, PEPTO[11]);
            // Ferris wheel rim & rotating spokes + voice-lit gondolas
            for s in 0..24 {
                let a0 = s as f64 * (TAU / 24.0) + t * 0.45;
                let a1 = (s + 1) as f64 * (TAU / 24.0) + t * 0.45;
                line_above(fb, tx + a0.cos() * fr, ty + a0.sin() * fr, tx + a1.cos() * fr, ty + a1.sin() * fr, PEPTO[15]);
            }
            let gond_cols = [PEPTO[7], PEPTO[3], PEPTO[10], PEPTO[13]];
            for s in 0..8 {
                let a = s as f64 * (TAU / 8.0) + t * 0.45;
                let gx = tx + a.cos() * fr;
                let gy = ty + a.sin() * fr;
                line_above(fb, tx, ty, gx, gy, PEPTO[12]);
                let lit = voices[s % 3] > 0.35 || beat > 0.5;
                let c = if lit { PEPTO[1] } else { gond_cols[s % gond_cols.len()] };
                rect(fb, gx as i32 - 1, gy as i32 - 1, gx as i32 + 2, gy as i32 + 2, c);
            }
            // Tivoli Pagoda beside the wheel
            let px = (ox + 162.0) as i32;
            for tier in 0..3 {
                let y = HORIZON - 14 - tier * 11;
                let hw = 14 - tier * 3;
                rect(fb, px - hw + 3, y, px + hw - 3, y + 10, PEPTO[2]);
                rect(fb, px - hw - 1, y - 2, px + hw + 1, y + 1, PEPTO[7]);
            }

            // (c) Rundetårn (Round Tower — wide red-brick cylinder + white observatory dome!)
            let rdx = (ox + 210.0) as i32;
            rect(fb, rdx - 10, HORIZON - 56, rdx + 10, HORIZON, PEPTO[2]);
            rect(fb, rdx - 6, HORIZON - 56, rdx - 2, HORIZON, PEPTO[10]); // sunlit cylindrical curve
            rect(fb, rdx - 11, HORIZON - 59, rdx + 11, HORIZON - 56, PEPTO[15]); // viewing gallery rim
            // Rounded observatory dome on top
            for dy in 0..6 {
                let hw = (5 - dy).max(1);
                rect(fb, rdx - hw, HORIZON - 60 - dy, rdx + hw, HORIZON - 59 - dy, PEPTO[1]);
            }
            for wy in (HORIZON - 50..HORIZON - 12).step_by(8) {
                rect(fb, rdx - 2, wy, rdx + 2, wy + 3, PEPTO[7]);
            }

            // (d) Christiansborg Slot (broad granite palace + tall copper-green central tower)
            let chx = (ox + 280.0) as i32;
            rect(fb, chx - 28, HORIZON - 32, chx + 28, HORIZON, PEPTO[11]);
            rect(fb, chx - 26, HORIZON - 36, chx + 26, HORIZON - 32, PEPTO[5]);
            rect(fb, chx - 6, HORIZON - 64, chx + 7, HORIZON - 32, PEPTO[12]);
            // Tiered copper crown spire
            for dy in 0..28 {
                let hw = if dy < 10 { 5 } else if dy < 18 { 3 } else { 1 };
                rect(fb, chx - hw, HORIZON - 64 - dy, chx + hw + 1, HORIZON - 63 - dy, PEPTO[3]);
            }
            rect(fb, chx, HORIZON - 94, chx + 1, HORIZON - 90, PEPTO[7]); // golden weathervane

            // (e) Marmorkirken (Frederik's Church — grand turquoise-green ribbed copper dome!)
            let mmx = (ox + 362.0) as i32;
            rect(fb, mmx - 22, HORIZON - 30, mmx + 22, HORIZON, PEPTO[15]);
            rect(fb, mmx - 20, HORIZON - 36, mmx + 20, HORIZON - 30, PEPTO[12]);
            for dy in 0..22 {
                let f = dy as f64 / 22.0;
                let hw = (19.0 * (1.0 - f * f).max(0.0).sqrt()) as i32;
                let col = if dy % 4 == 0 { PEPTO[3] } else { PEPTO[5] };
                rect(fb, mmx - hw, HORIZON - 36 - dy, mmx + hw, HORIZON - 35 - dy, col);
            }
            // Golden lantern cupola atop the dome
            rect(fb, mmx - 3, HORIZON - 66, mmx + 4, HORIZON - 58, PEPTO[7]);
            rect(fb, mmx - 1, HORIZON - 72, mmx + 2, HORIZON - 66, PEPTO[1]);

            // (f) Vor Frelsers Kirke (Church of Our Saviour — iconic helical golden spiral spire!)
            let vfx = (ox + 448.0) as i32;
            rect(fb, vfx - 12, HORIZON - 46, vfx + 12, HORIZON, PEPTO[9]);
            rect(fb, vfx - 10, HORIZON - 54, vfx + 10, HORIZON - 46, PEPTO[0]);
            for dy in 0..48 {
                let f = dy as f64 / 48.0;
                let hw = ((1.0 - f) * 9.0) as i32;
                let y = HORIZON - 54 - dy;
                // Dark spiral body with twisting bright gold exterior staircase band!
                rect(fb, vfx - hw, y, vfx + hw + 1, y + 1, PEPTO[11]);
                let spiral_x = vfx + ((dy as f64 * 0.42).sin() * hw as f64) as i32;
                rect(fb, spiral_x - 1, y, spiral_x + 2, y + 1, PEPTO[7]);
            }
            // Golden globe atop the spiral
            rect(fb, vfx - 2, HORIZON - 105, vfx + 3, HORIZON - 101, PEPTO[7]);
            rect(fb, vfx, HORIZON - 104, vfx + 1, HORIZON - 103, PEPTO[1]);
        }

        // 4) Near Parallax Layer (1.25x): Nyhavn colourful gabled townhouses + SID-reactive windows!
        const NEAR_W: f64 = 320.0;
        let near_off = (t * 28.0).rem_euclid(NEAR_W);
        let house_cols = [PEPTO[8], PEPTO[2], PEPTO[3], PEPTO[7], PEPTO[10], PEPTO[15], PEPTO[2], PEPTO[8], PEPTO[3], PEPTO[7]];
        for rep in 0..2 {
            let ox = rep as f64 * NEAR_W - near_off;
            for h_idx in 0..10 {
                let hx = (ox + h_idx as f64 * 32.0) as i32;
                let hh = 24 + ((h_idx * 7) % 13) as i32;
                let top_y = HORIZON - hh;
                let col = house_cols[h_idx % house_cols.len()];
                // Facade & dark outline divider between houses
                rect(fb, hx + 1, top_y, hx + 31, HORIZON - 3, col);
                rect(fb, hx, top_y, hx + 1, HORIZON - 3, PEPTO[0]);
                // Pitched triangular gable roof
                for gy in 0..9 {
                    let inset = gy * 3 / 2;
                    rect(fb, hx + 1 + inset, top_y - gy, hx + 31 - inset, top_y - gy + 1, if gy < 2 { PEPTO[0] } else { col });
                }
                // Warm lit windows dancing to the 3 SID voices!
                let v = voices[h_idx % 3];
                let rows_lit = ((v * 3.5 + beat * 0.9) as i32).clamp(1, 3);
                for row in 0..3 {
                    let wy = HORIZON - 9 - row * 7;
                    if wy < top_y + 3 {
                        continue;
                    }
                    let is_lit = row < rows_lit;
                    let wcol = if is_lit && (kick > 0.5 || row == 0) {
                        PEPTO[1]
                    } else if is_lit {
                        PEPTO[7]
                    } else {
                        PEPTO[0]
                    };
                    for c in 0..3 {
                        let wx = hx + 5 + c * 9;
                        rect(fb, wx, wy, wx + 4, wy + 4, wcol);
                    }
                }
            }
            // Occasional tall sailboat masts silhouetted along the Nyhavn quay
            for m in 0..3 {
                let mx = (ox + 48.0 + m as f64 * 108.0) as i32;
                rect(fb, mx, HORIZON - 46, mx + 1, HORIZON - 2, PEPTO[0]);
                line_above(fb, mx as f64, HORIZON as f64 - 44.0, mx as f64 + 12.0, HORIZON as f64 - 14.0, PEPTO[15]);
            }
        }
        // Dark timber harbor quay edge + warm quay lanterns
        rect(fb, 0, HORIZON - 3, W as i32, HORIZON, PEPTO[0]);
        for l in 0..8 {
            let lx = ((l as f64 * 40.0 + 16.0) - near_off).rem_euclid(W as f64) as i32;
            rect(fb, lx, HORIZON - 5, lx + 2, HORIZON - 3, PEPTO[1]);
        }

        // 5) Harbour Water Reflection (y = HORIZON..H), rippled by sine + LIVE audio waveform!
        for y in HORIZON as usize..H {
            let dy = (y - HORIZON as usize) as f64;
            let depth = dy / (H - HORIZON as usize) as f64;
            let src_y = (HORIZON as usize).saturating_sub(1 + (dy * 1.65) as usize);
            let wave = (dy * 0.55 - t * 4.2).sin() * (1.2 + depth * 3.5);
            for x in 0..W {
                let scope_rip = self.scope_at(x as f64 / (W - 1) as f64, t) * (2.5 + depth * 5.0 + kick * 3.5);
                let sx = ((x as f64 + wave + scope_rip).round() as i32).clamp(0, W as i32 - 1) as usize;
                let src = self.fb[src_y * W + sx];
                // Blend bright reflected windows/sun/lights into deep Copenhagen harbour blue
                let is_bright = src == PEPTO[1] || src == PEPTO[7] || src == PEPTO[10] || src == PEPTO[8] || src == PEPTO[3];
                let dither_hit = (BAYER[(y & 3) * 4 + (x & 3)] as f64) < ((1.0 - depth * 0.65) * 14.0);
                let col = if is_bright && dither_hit {
                    if src == PEPTO[1] && depth > 0.35 { PEPTO[7] } else { src }
                } else {
                    let shimmer = ((x as f64 * 0.08 + dy * 0.4 + t * 3.0).sin() * 0.5 + 0.5) * (0.28 + snare * 0.25 + kick * 0.15);
                    ramp_dither(RAMP_BLUE, (0.08 + (1.0 - depth) * 0.24 + shimmer).min(0.88), x, y)
                };
                self.fb[y * W + x] = col;
            }
        }
        // Crisp glowing audio-wave harbour glint line along the water surface
        self.draw_scope_ribbon(HORIZON as f64 + 26.0, 5.5 + beat * 3.0 + kick * 2.5, RAMP_CYAN, t);

        // Clean minimal coordinate header high in the starry sky (never touches any spire)
        self.text_shadow(76.0, 12.0, "KOBENHAVN  55.676N 12.568E", |x| {
            ramp(RAMP_FIRE, 0.58 + (x * 0.02 + t * 1.8).sin() * 0.25 + beat * 0.12)
        });
    }

    // ── Raytraced Checkered Boing Ball + Reflective Floor (1984 Amiga/C64 homage) ─
    // Real per-pixel analytical raytracing: tilted spinning red/white checkered
    // sphere with Blinn-Phong glossy highlights, soft cast shadow on a receding
    // checkerboard floor, true mirror-reflected secondary ray hitting the sphere,
    // wall-to-wall ricochet reversing spin, and beat-synced gravity bounces.

    fn boing_ball(&mut self, t: f64) {
        let (beat, kick, bass, voices) = (self.beat, self.kick, self.bass, self.voices);
        let d = &self.demo_state;
        let beat_f = d.beat_no as f64 + d.phase(t);

        // Classic Boing! wall-to-wall triangle wave + spin reversal on each bounce
        let wall_cyc = (t * 0.28).rem_euclid(2.0);
        let going_right = wall_cyc < 1.0;
        let tri = if going_right { wall_cyc } else { 2.0 - wall_cyc };
        let bx = (tri * 2.0 - 1.0) * 1.38;
        let bz = 3.95 + (t * 0.45).sin() * 0.42;

        // Parabolic gravity bounce locked to every 2 beats (with gentle squash on impact)
        let b_ph = (beat_f * 0.5).rem_euclid(1.0);
        let bounce_h = 4.0 * b_ph * (1.0 - b_ph); // 0 at floor, 1 at apex
        let impact = (1.0 - bounce_h * 4.5).clamp(0.0, 1.0);
        let r_base = 1.02 + bass * 0.04;
        let ry = r_base * (1.0 - impact * 0.14);
        let rxz = r_base * (1.0 + impact * 0.08);
        let by = ry + bounce_h * (1.55 + kick * 0.18);

        // Tilted spin axis (~16 deg, just like the iconic 1984 Boing Ball!)
        let spin = t * 2.4 * if going_right { 1.0 } else { -1.0 };
        let tilt: f64 = 0.28 * if going_right { 1.0 } else { -1.0 };
        let (ct, st) = (tilt.cos(), tilt.sin());

        // Orbiting key light above & front-left for glossy Blinn-Phong highlights + sliding shadow
        let lx = -2.2 + (t * 0.55).sin() * 1.1;
        let ly = 4.4;
        let lz = 1.6;
        let l_len = (lx * lx + ly * ly + lz * lz).sqrt();
        let (ldx, ldy, ldz) = (lx / l_len, ly / l_len, lz / l_len);

        // Camera slightly elevated looking across the shiny floor toward the Boing Ball
        let (cam_x, cam_y, cam_z) = ((t * 0.35).sin() * 0.22, 1.72, -0.35);
        let pitch: f64 = -0.14;
        let (cp, sp) = (pitch.cos(), pitch.sin());

        // Analytical ray-ellipsoid (squashed sphere) intersection returning hit (t, hit_pos, normal)
        let hit_sphere = |ox: f64, oy: f64, oz: f64, dx: f64, dy: f64, dz: f64| -> Option<(f64, [f64; 3], [f64; 3])> {
            let (sx, sy, sz) = ((ox - bx) / rxz, (oy - by) / ry, (oz - bz) / rxz);
            let (vx, vy, vz) = (dx / rxz, dy / ry, dz / rxz);
            let a = vx * vx + vy * vy + vz * vz;
            let b = sx * vx + sy * vy + sz * vz;
            let c = sx * sx + sy * sy + sz * sz - 1.0;
            let disc = b * b - a * c;
            if disc <= 0.0 {
                return None;
            }
            let t_hit = (-b - disc.sqrt()) / a;
            if t_hit <= 0.001 {
                return None;
            }
            let hx = ox + dx * t_hit;
            let hy = oy + dy * t_hit;
            let hz = oz + dz * t_hit;
            let nx = (hx - bx) / (rxz * rxz);
            let ny = (hy - by) / (ry * ry);
            let nz = (hz - bz) / (rxz * rxz);
            let nl = (nx * nx + ny * ny + nz * nz).sqrt().max(1e-6);
            Some((t_hit, [hx, hy, hz], [nx / nl, ny / nl, nz / nl]))
        };

        // Shade a hit point on the tilted checkered Boing Ball (used for BOTH primary & reflected rays!)
        let shade_ball = |n: [f64; 3], v_dir: [f64; 3], x: usize, y: usize, refl_dim: f64| -> u32 {
            // Rotate normal into the ball's tilted local coordinate frame
            let tx = n[0] * ct + n[1] * st;
            let ty = (-n[0] * st + n[1] * ct).clamp(-1.0, 1.0);
            let tz = n[2];
            let lon = tz.atan2(tx) + spin;
            let lat = ty.asin(); // -PI/2 .. PI/2
            // Classic 16-column × 8-row red/white Boing Ball checkerboard!
            let iu = (lon / TAU * 16.0).floor() as i32;
            let iv = ((lat / std::f64::consts::PI + 0.5) * 8.0).floor() as i32;
            let is_red = ((iu + iv) & 1) == 0;

            let ndl = (n[0] * ldx + n[1] * ldy + n[2] * ldz).max(0.0);
            // Blinn-Phong specular highlight
            let hx = ldx - v_dir[0];
            let hy = ldy - v_dir[1];
            let hz = ldz - v_dir[2];
            let hl = (hx * hx + hy * hy + hz * hz).sqrt().max(1e-6);
            let spec = ((n[0] * hx + n[1] * hy + n[2] * hz) / hl).max(0.0).powi(28);
            // Subtle warm/purple floor bounce light on lower hemisphere
            let floor_bounce = (-n[1]).max(0.0) * 0.18;
            let rim = (1.0 - (-(n[0] * v_dir[0] + n[1] * v_dir[1] + n[2] * v_dir[2])).max(0.0)).powi(3) * 0.16;

            const RAMP_BOING_RED: &[u8] = &[0, 2, 2, 10, 10, 1];
            if is_red {
                let lit = ((0.22 + ndl * 0.58 + floor_bounce + rim + spec * 0.65) * refl_dim).clamp(0.06, 0.99);
                if spec > 0.40 && refl_dim > 0.7 {
                    PEPTO[1]
                } else {
                    ramp_dither(RAMP_BOING_RED, lit, x, y)
                }
            } else {
                let lit = ((0.40 + ndl * 0.58 + floor_bounce + rim + spec * 0.45) * refl_dim).clamp(0.12, 0.99);
                ramp_dither(RAMP_GREY, lit, x, y)
            }
        };

        // Shockwave ripple expanding across the reflective floor right after each bounce!
        let ring_r = (b_ph * 4.2).min(4.0);
        let ring_str = ((1.0 - b_ph * 2.4).clamp(0.0, 1.0)) * (0.55 + kick * 0.45);
        const RAMP_WALL: &[u8] = &[0, 6, 4, 14, 10];
        let grid_glow = 0.48 + voices[1] * 0.28 + beat * 0.18;

        for y in 0..H {
            // NDC y (+up)
            let ndc_y = (100.0 - y as f64) / 118.0;
            for x in 0..W {
                let ndc_x = (x as f64 - 160.0) / 118.0;
                // Camera ray rotated by pitch
                let ry_raw = ndc_y * cp + sp;
                let rz_raw = cp - ndc_y * sp;
                let len = (ndc_x * ndc_x + ry_raw * ry_raw + rz_raw * rz_raw).sqrt();
                let (dx, dy, dz) = (ndc_x / len, ry_raw / len, rz_raw / len);

                // 1) Primary ray vs Boing Ball sphere
                if let Some((_t_ball, _p, n)) = hit_sphere(cam_x, cam_y, cam_z, dx, dy, dz) {
                    self.fb[y * W + x] = shade_ball(n, [dx, dy, dz], x, y, 1.0);
                    continue;
                }

                // 2) Primary ray vs Reflective Floor plane (y = 0)
                if dy < -0.002 {
                    let tf = -cam_y / dy;
                    if tf > 0.0 && tf < 32.0 {
                        let fx = cam_x + dx * tf;
                        let fz = cam_z + dz * tf;
                        let fog = (1.0 - ((tf - 3.5) / 16.0).clamp(0.0, 1.0)).powf(1.3);

                        // True mirror-reflected ray off floor normal (0, 1, 0): R = (dx, -dy, dz)
                        if let Some((_tr, _rp, rn)) = hit_sphere(fx, 0.001, fz, dx, -dy, dz) {
                            // Fresnel reflectivity: stronger at grazing angles + subtle floor ripple
                            let fresnel = (0.48 + (1.0 + dy).clamp(0.0, 1.0) * 0.34) * fog.max(0.25);
                            self.fb[y * W + x] = shade_ball(rn, [dx, -dy, dz], x, y, fresnel);
                            continue;
                        }

                        // Soft analytical cast shadow ray from floor point toward key light
                        let (to_bx, to_by, to_bz) = (bx - fx, by, bz - fz);
                        let proj = (to_bx * ldx + to_by * ldy + to_bz * ldz).max(0.0);
                        let (px, py, pz) = (to_bx - proj * ldx, to_by - proj * ldy, to_bz - proj * ldz);
                        let dist_ray = (px * px + py * py + pz * pz).sqrt();
                        let shadow = ((dist_ray - r_base * 0.78) / (0.36 + by * 0.14)).clamp(0.22, 1.0);

                        // Receding reflective checkerboard tiles + expanding impact ripple ring
                        let scroll_z = fz - t * 0.55;
                        let tile = (((fx * 1.15).floor() as i32 + (scroll_z * 1.15).floor() as i32) & 1) == 0;
                        let dist_b = ((fx - bx).powi(2) + (fz - bz).powi(2)).sqrt();
                        let ring = if ring_str > 0.02 {
                            (1.0 - ((dist_b - ring_r).abs() / 0.22).min(1.0)) * ring_str
                        } else {
                            0.0
                        };
                        let tile_v = if tile { 0.52 } else { 0.18 };
                        let val = ((tile_v * shadow + ring * 0.65) * fog).clamp(0.02, 0.99);
                        self.fb[y * W + x] = if ring > 0.28 {
                            ramp_dither(RAMP_CYAN, (0.45 + ring * 0.52).min(0.99), x, y)
                        } else {
                            ramp_dither(if tile { RAMP_PURPLE } else { RAMP_BLUE }, val, x, y)
                        };
                        continue;
                    }
                }

                // 3) Classic 1984 Amiga Boing! magenta/purple wire-grid back wall + horizon glow
                let wall_z = 9.5;
                let tw = (wall_z - cam_z) / dz.max(0.05);
                let wx = cam_x + dx * tw;
                let wy = cam_y + dy * tw;
                let gx = (wx * 1.15).rem_euclid(1.0);
                let gy = (wy * 1.15).rem_euclid(1.0);
                let on_grid = (gx < 0.065 || gy < 0.065) && wy > -0.1;
                let horizon_glow = (1.0 - (dy.abs() * 7.0).min(1.0)).powi(2) * (0.42 + beat * 0.25 + kick * 0.18);
                if on_grid {
                    self.fb[y * W + x] = ramp_dither(RAMP_WALL, (grid_glow * 0.85 + horizon_glow * 0.4).min(0.98), x, y);
                } else {
                    let sky_v = (0.06 + horizon_glow * 0.55).clamp(0.03, 0.72);
                    self.fb[y * W + x] = ramp_dither(RAMP_BLUE, sky_v, x, y);
                }
            }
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

    /// The coordinates scene plays through, globe -> Mercator -> C64 -> Utah teapot -> C64 load, and holds until it has.
    #[test]
    fn the_earth_comes_home() {
        let mut v = Viz::default();
        v.demo_reset(Some(21));
        let mut regs = [0u8; 25];
        for f in 0..50 * (GEO_END as usize + 1) {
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

    /// SID telemetry separates kicks, snares, legato arpeggio pitch jumps, and
    /// 11-bit filter cutoff sweeps so scenes lock tightly to what the chip plays.
    #[test]
    fn sid_telemetry_tracks_drums_pitches_and_filter() {
        let mut v = Viz::default();
        let mut regs = [0u8; 25];
        // low-pitch noise kick on voice 0 + resonant LP filter opening high
        regs[1] = 0x0a;
        regs[4] = 0x81;
        regs[22] = 0xf0;
        regs[23] = 0x87;
        regs[24] = 0x1f;
        v.update(Some(0.22), &regs, 0.02);
        assert!(v.kick > 0.8, "low noise onset should trigger kick: {}", v.kick);
        assert!(v.filter > 0.55, "high filter cutoff should pull filter up: {}", v.filter);

        // high-pitch noise snare on voice 1
        regs[8] = 0x45;
        regs[11] = 0x81;
        v.update(Some(0.22), &regs, 0.04);
        assert!(v.snare > 0.8, "high noise onset should trigger snare: {}", v.snare);

        // legato arpeggio pitch jump on voice 2 while gate stays high
        regs[15] = 0x20;
        regs[18] = 0x41;
        v.update(Some(0.18), &regs, 0.06);
        regs[15] = 0x36; // octave-fifth jump without dropping gate
        v.update(Some(0.18), &regs, 0.08);
        assert_ne!(v.pitch_hits & (1 << 2), 0, "legato pitch jump should flag pitch_hits");
        assert!(v.lead > 0.7, "high-pitched note should lift lead envelope: {}", v.lead);
    }

    /// True C64 hardware tricks: decruncher fires multicolor $D020 border stripes
    /// (unless calm), open-border sprites/scrollers populate top/bottom strips, and
    /// live audio scope + Copenhagen skyline/voxel scenes render cleanly.
    #[test]
    fn c64_hardware_tricks_scope_and_copenhagen_scenes() {
        // 1) Decruncher intro produces varied multicolor $D020 border stripes at age ~0.9s
        let mut v = Viz::default();
        v.set_font(&vec![1u8; 96 * 80]);
        let regs = [0x41u8; 25];
        v.update(Some(0.2), &regs, 0.0);
        v.draw(100, "Test - Composer", 0.0);
        v.update(Some(0.2), &regs, 0.9);
        v.draw(100, "Test - Composer", 0.9);
        let distinct_border: std::collections::HashSet<u32> = v.border_lines.iter().copied().collect();
        assert!(distinct_border.len() >= 4, "decruncher should paint multicolor $D020 border stripes");

        // 2) After decruncher (>1.55s), $D011 open top & bottom border strips render active pixels
        let wave: Vec<f32> = (0..160).map(|i| (i as f32 * 0.2).sin() * 0.8).collect();
        v.set_scope(&wave);
        v.update(Some(0.22), &regs, 2.0);
        v.draw(100, "Test - Composer", 2.0);
        assert!(v.open_top.iter().any(|&p| p != 0), "open_top should contain C64 border sprites");
        assert!(v.open_bot.iter().any(|&p| p != 0), "open_bot should contain open-border scroller");

        // 3) Copenhagen Parallax Skyline (22), Copenhagen Voxel Flyover (17) & Raytraced Boing Ball (23)
        for scene_idx in [17usize, 22usize, 23usize] {
            v.demo_reset(Some(scene_idx));
            v.update(Some(0.25), &regs, 0.0);
            v.draw(100, "Copenhagen - Test", 0.0);
            v.update(Some(0.25), &regs, 3.0);
            v.draw(100, "Copenhagen - Test", 3.0);
            let distinct_fb: std::collections::HashSet<u32> = v.fb.iter().copied().collect();
            assert!(distinct_fb.len() >= 6, "scene {scene_idx} should render rich multi-colour art");
        }
    }
}
