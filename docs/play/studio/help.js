// help - the cheat sheet (F1 or ?): the runtime's API from bb.h, grouped as
// the header groups it, with what each call does, all on one page. A call
// tapped (`onPick`) goes into the code: on a phone, less to type.

import { h } from '../ui.js';

const GROUPS = [
  ['The frame', /^bb_(init|frame|frames|colors|split|splits_on|splits_clear)$/],
  ['Joystick', /^bb_(joy|joy1|joy2|btn|btnp|btn1|btnp1|btn2|btnp2|joy_now|joy_was|joy1_now|joy1_was|joy2_now|joy2_was)$|^BB_(UP|DOWN|LEFT|RIGHT|FIRE)$/],
  ['Sprites', /^bb_(spr|spr_hide|spr_all_hide|spr_color|spr_size|overlap)$/],
  ['Tiles and rooms', /^bb_(room|tile|set_tile|set_tile_col|tile_color_at|scroll_down|char_scroll_down|char_scroll_left|fget|flags_at|tile_flags)$/],
  ['Text', /^bb_(text|num|num32|cls)$/],
  ['Sound', /^bb_(music|sfx)$|^BB_STOP$/],
  ['Pixels: the bitmap', /^bb_(bitmap|textmode|pen|pen_mode|plot|pget|ray|line|rect|fill|circle|disc|ink|btext|bnum)$|^BB_(DRAW|ERASE|FLIP|COPY)$/],
  ['Blits', /^bb_(blit|grab|tile_picture)$/],
  ['Memory', /^bb_(peek|poke|peekw|pokew)$|^BB_(SCREEN|COLOR)$/],
  ['Math & random', /^bb_(rnd|rnd16|rnd_range|seed|sin|cos|atan2|abs|clamp|isqrt)$/],
  ['Colours', /^BB_(BLACK|WHITE|RED|CYAN|PURPLE|GREEN|BLUE|YELLOW|ORANGE|BROWN|PINK|DARKGREY|GREY|LIGHTGREEN|LIGHTBLUE|LIGHTGREY)$/],
];

const code = (doc) => doc.split('`').map((part, i) => (i % 2 ? h('code', {}, part) : part));

export function helpSheet(api, onPick) {
  const dlg = h('dialog.sheet.studio-help');
  const close = () => dlg.close();
  const sections = GROUPS.map(([title, re]) => {
    const items = api.filter((e) => re.test(e.name));
    if (title === 'Colours') {
      return h('section.studio-help-group', {}, h('h3', {}, title), h('div.studio-help-colours', {},
        ...items.map((e, i) => h('span.studio-help-colour', {}, h('i', { style: { background: `var(--c64-${i})` } }), e.name))));
    }
    // constants that share a description (BB_UP, BB_DOWN...) go on one line
    const runs = [];
    for (const e of items) {
      const last = runs.at(-1);
      if (last && e.kind === 'constant' && last[0].kind === 'constant' && last[0].doc === e.doc) last.push(e);
      else runs.push([e]);
    }
    return h('section.studio-help-group', {}, h('h3', {}, title), ...runs.map((run) => h('div.studio-help-item', {},
      h('div.studio-help-sigs', {}, ...run.map((e) => h('button.studio-help-sig', { onclick: () => (close(), onPick?.(e)), title: `Put ${e.name} into the code` }, e.signature.replace(/^(const |volatile )/, '')))),
      run[0].doc ? h('p', {}, ...code(run[0].doc)) : null)));
  });
  dlg.append(
    h('header.studio-picker-head', {}, h('h2', {}, 'bb.h · cheat sheet'), h('button.key.icon.small.close', { onclick: close, 'aria-label': 'Close' }, '×')),
    h('p.studio-help-intro', {}, 'Include ', h('code', {}, 'bb.h'), ' & ', h('code', {}, 'assets.h'), '. Call ', h('code', {}, 'bb_init()'), ', then ', h('code', {}, 'bb_frame()'), ' each frame. Asset constants (', h('code', {}, 'SPR_'), ', ', h('code', {}, 'TILE_'), ', ', h('code', {}, 'ROOM_'), ', ', h('code', {}, 'SONG_'), ', ', h('code', {}, 'SFX_'), ') live in ', h('code', {}, 'gen/assets.h'), '.'),
    h('div.studio-help-grid', {}, ...sections),
    h('div.studio-help-notes', {},
      h('p.studio-small', {}, h('b', {}, 'Keys: '), 'Ctrl+Enter run · Ctrl+S save · Alt+1…6 modes · F1 commands'),
      h('p.studio-small', {}, h('b', {}, 'Debug: '), 'F9 breakpoint · F6 pause/run · F10 over · F11 into · Shift+F11 out · Shift+F6 slow-mo'),
      h('p.studio-small', {}, h('b', {}, 'Replay: '), 'Shift+F8 mark (◉) · F8 retry (↺) · Alt+F8 replay (▷) · ▢ hitboxes · 🔧 monitor'),
      h('p.studio-small', {}, h('b', {}, 'Tuning: '), 'Globals initialised to a number get live sliders; click any variable to graph it.'),
      h('p.studio-small', {}, h('b', {}, 'Share: '), '⇪ Share exports a link, standalone HTML page, or C64 .prg.')),
  );
  return dlg;
}
