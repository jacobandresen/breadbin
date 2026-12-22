// phone-editor - CODE on a phone, where VS Code doesn't fit: the file in a plain
// <textarea>, so the phone's own keyboard, cursor handles and undo work, over
// the same text in colours; under it, while you type, two rows of keys for what
// C needs and a phone's keyboard hides ({ } ( ) ; * & …). Long lines wrap at
// the edge, as a C64's do. Its other pages: the files, as a disk's directory,
// and the open file's functions. (The problems are the Studio's own list.)
//
// It takes the same calls as VS Code's bridge (vscode-bridge.js): open,
// changed, diagnostics, insert.

import { h, toast } from '../ui.js';
import { isText, isGenerated, sortPaths } from './project.js';

const KEYS = [
  ['TAB', '{', '}', '(', ')', '[', ']', ';', 'UNDO'],
  ['=', '*', '&', '<', '>', '"', '←', '→', 'DONE'],
];
const INDENT = '  ';

// the text's parts, each kind a group, in KINDS' order
const KINDS = ['comment', 'string', 'pre', 'number', 'word', 'call', 'op']; // (op: < and >, which at 4x8 need telling from { and })
const C = /(\/\*[\s\S]*?(?:\*\/|$(?![\s\S]))|\/\/.*)|("(?:\\.|[^"\\\n])*"?|'(?:\\.|[^'\\\n])*'?)|(^[ \t]*#[ \t]*\w+)|\b((?:0x[\da-f]+|\d+)\w*)|\b(auto|break|case|char|const|continue|default|do|else|enum|extern|for|goto|if|int|long|register|return|short|signed|sizeof|static|struct|switch|typedef|union|unsigned|void|volatile|while)\b|\b([a-z_]\w*)(?=\s*\()|([<>])/gim;
const ASM = /(;.*)|("[^"\n]*"?)|((?<!\w)[!.][a-z]\w*)|(\$[\da-f]+|%[01]+|\b\d+\b)|(?<=^|\s)(adc|and|asl|b(?:cc|cs|eq|it|mi|ne|pl|vc|vs)|cl[cdiv]|cmp|cp[xy]|de[cxy]|eor|in[cxy]|jmp|jsr|ld[axy]|lsr|nop|ora|ph[ap]|pl[ap]|ro[lr]|rt[is]|sbc|se[cdi]|st[axy]|ta[xy]|tsx|t[xy]a|txs)(?=\s|$)|(^[a-z_]\w*)/gim;

const escape = (s) => s.replace(/&/g, '&amp;').replace(/</g, '&lt;');

/** `text` as lines of HTML, its parts in <i class="kind">. */
export function coloured(text, path) {
  const lines = [''];
  const put = (s, kind) => s.split('\n').forEach((part, i) => {
    if (i) lines.push('');
    if (part) lines[lines.length - 1] += kind ? `<i class="${kind}">${escape(part)}</i>` : escape(part);
  });
  let at = 0;
  if (/\.(c|h|s|asm|a|inc)$/i.test(path)) {
    for (const m of text.matchAll(/\.[ch]$/i.test(path) ? C : ASM)) {
      put(text.slice(at, m.index));
      put(m[0], KINDS[m.slice(1).findIndex((g) => g !== undefined)]);
      at = m.index + m[0].length;
    }
  }
  put(text.slice(at));
  return lines;
}

/** The functions (or, in assembly, the labels) `text` defines: [{ name, line }]. */
export function outline(text, path) {
  const re = /\.[ch]$/i.test(path) ? /^(?!\s|else|typedef)[\w\s*]*?\b(\w+)\s*\([^;{]*\)\s*\{/ : /^([a-z_]\w*):?\s*(?:;.*)?$/i;
  return text.split('\n').map((l, i) => ({ name: re.exec(l)?.[1], line: i + 1 })).filter((f) => f.name);
}

export class PhoneEditor {
  constructor(studio) {
    this.studio = studio;
    this.path = '';
    this.lines = []; // the lines on the screen, as HTML
    this.diags = [];
    this.at = 0; // the line shown to you (a problem, a stop): lit until you type
    this.places = new Map(); // file -> where you were in it: { top, caret }
    this.text = h('textarea.studio-code-text', {
      autocapitalize: 'off', autocomplete: 'off', 'aria-label': 'The code',
      oninput: (e) => this.typed(e),
      onscroll: () => (this.text.scrollTop = 0), // (the sheet scrolls, not the text in it)
    });
    for (const [k, v] of [['spellcheck', 'false'], ['autocorrect', 'off']]) this.text.setAttribute(k, v); // (h() would set them as properties: true)
    this.sheet = h('div.studio-code-lines', { 'aria-hidden': 'true' });
    this.scroller = h('div.studio-code-scroll', { onclick: (e) => this.margin(e) }, h('div.studio-code-sheet', {}, this.sheet, this.text));
    this.problem = h('button.studio-code-problem', { hidden: true, onclick: () => studio.setPage('setup') });
    this.keys = h('div.studio-code-keys', { onmousedown: (e) => e.preventDefault() }, // (a press leaves the cursor, and the keyboard, where they are)
      ...KEYS.flat().map((k) => h(`button${k.length === 1 ? '.char' : ''}`, { 'data-key': k, 'aria-label': { '←': 'Left', '→': 'Right', DONE: 'Close the keyboard' }[k] ?? k, onpointerdown: () => this.hold(k), onpointerup: () => this.release(), onpointercancel: () => this.release(), onpointerleave: () => this.release() }, k)));
    this.el = h('div.studio-code', {}, this.scroller, this.problem, this.keys);
    this.list = h('div.studio-code-files');
    document.addEventListener('selectionchange', () => document.activeElement === this.text && this.follow());
    new ResizeObserver(() => document.activeElement === this.text && this.follow()).observe(this.scroller);
  }

  pages() {
    const errors = this.diags.filter((d) => d.severity === 'error').length;
    return [['work', 'Edit'], ['list', `${this.path.split('/').pop()} ▾`], ['setup', errors ? `${errors} error${errors > 1 ? 's' : ''}` : 'Errors']];
  }

  // ── what the Studio tells it (as it does VS Code) ─────────────────────────

  /** Another project: its files' places are its own. */
  reset() {
    this.places.clear();
    this.path = '';
    this.diags = [];
  }

  /** Show `path`, at `line` (0: where you were in it). */
  open(path, line = 0) {
    if (this.path) this.places.set(this.path, { top: this.scroller.scrollTop, caret: this.text.selectionStart });
    this.path = path;
    this.at = line;
    this.lines = [];
    this.sheet.replaceChildren();
    this.text.value = this.studio.files[path] ?? '';
    this.text.readOnly = isGenerated(path); // (the next build would write over it)
    this.paint();
    const was = this.places.get(path);
    const caret = line ? this.text.value.split('\n').slice(0, line - 1).join('\n').length + (line > 1 ? 1 : 0) : (was?.caret ?? 0);
    this.text.setSelectionRange(caret, caret);
    this.studio.setPage('work', 'code');
    if (line) this.toLine(line);
    else this.scroller.scrollTop = was?.top ?? 0;
  }

  /** The Studio changed `paths` itself (a build's gen/, a Tuning slider, a lesson). */
  changed(paths) {
    if (this.typing || !paths.includes(this.path)) return;
    const caret = this.text.selectionStart;
    this.text.value = this.studio.files[this.path] ?? '';
    this.text.setSelectionRange(caret, caret);
    this.paint();
  }

  diagnostics(diags) {
    this.diags = diags.map((d) => ({ ...d }));
    this.marks();
    this.studio.showPages();
  }

  /** The cheat sheet's call at the cursor, `$0` where the cursor goes. */
  insert(snippet) {
    const [before, after = ''] = snippet.split('$0');
    this.text.focus();
    this.type(before + after);
    const to = this.text.selectionStart - after.length;
    this.text.setSelectionRange(to, to);
  }

  // ── typing ────────────────────────────────────────────────────────────────

  /** The text changed under the cursor: into the project, and on the screen. */
  typed(e) {
    if (e.inputType === 'insertLineBreak') {
      // a new line starts under the one above it, a step in after a {
      const above = this.text.value.slice(0, this.text.selectionStart - 1).split('\n').pop();
      const indent = /^[ \t]*/.exec(above)[0] + (/\{\s*$/.test(above) ? INDENT : '');
      if (indent) return this.type(indent); // (which comes back here)
    }
    this.at = 0;
    this.typing = true;
    this.studio.edited(this.path, this.text.value);
    this.typing = false;
    this.paint({ moved: true });
    this.follow();
  }

  /** `s` at the cursor, as if typed (so the browser's undo has it). */
  type(s) {
    if (document.execCommand('insertText', false, s)) return;
    this.text.setRangeText(s, this.text.selectionStart, this.text.selectionEnd, 'end');
    this.typed({});
  }

  /** A key of the two rows, once, and (the cursor keys) again while it is held. */
  hold(k) {
    this.press(k);
    if (!/[←→]/.test(k)) return;
    this.wait = setTimeout(() => (this.again = setInterval(() => this.press(k), 60)), 350);
  }

  release() {
    clearTimeout(this.wait);
    clearInterval(this.again);
  }

  press(k) {
    const t = this.text;
    const go = (d) => {
      const to = Math.max(0, Math.min(t.value.length, (d < 0 ? t.selectionStart : t.selectionEnd) + d));
      t.setSelectionRange(to, to);
    };
    const before = t.value.slice(0, t.selectionStart).split('\n').pop();
    // a } on a line of its own goes a step back out
    if (k === '}' && before.endsWith(INDENT) && !before.trim()) t.setSelectionRange(t.selectionStart - INDENT.length, t.selectionEnd);
    ({ TAB: () => this.type(INDENT), UNDO: () => document.execCommand('undo'), '←': () => go(-1), '→': () => go(1), DONE: () => t.blur() }[k] ?? (() => this.type(k)))();
  }

  // ── the screen ────────────────────────────────────────────────────────────

  /** Draw the lines that changed; `moved`: an edit, so the breakpoints and problems under it move with their lines. */
  paint({ moved = false } = {}) {
    const old = this.lines;
    const now = coloured(this.text.value, this.path);
    const most = Math.min(old.length, now.length);
    let a = 0;
    while (a < most && old[a] === now[a]) a++;
    let b = 0;
    while (b < most - a && old[old.length - 1 - b] === now[now.length - 1 - b]) b++;
    for (let i = old.length - b - 1; i >= a; i--) this.sheet.children[i].remove();
    const html = now.slice(a, now.length - b).map((l) => `<div>${l || '<br>'}</div>`).join('');
    this.sheet.insertBefore(document.createRange().createContextualFragment(html), this.sheet.children[a] ?? null);
    this.lines = now;
    const by = now.length - old.length;
    if (moved && by) this.shift(a + 1, by);
    this.marks();
  }

  /** `by` lines came in (or went) at line `from`. */
  shift(from, by) {
    const to = (l) => (l > from ? Math.max(from, l + by) : l);
    for (const d of this.diags) if (d.file === this.path) d.line = to(d.line);
    const set = this.studio.breaks.get(this.path);
    if (!set) return;
    this.studio.breaks.set(this.path, new Set([...set].map(to)));
    this.studio.saveBreakpoints();
  }

  /** The problems, the breakpoints and the line shown to you, on their lines; the first problem in words. */
  marks() {
    for (const el of this.sheet.querySelectorAll('[class^="mark"]')) el.removeAttribute('class');
    const mark = (line, kind) => this.sheet.children[line - 1]?.classList.add('mark', kind);
    const here = this.diags.filter((d) => d.file === this.path);
    for (const d of here) mark(d.line, d.severity);
    for (const l of this.studio.breaks.get(this.path) ?? []) mark(l, 'break');
    if (this.at) mark(this.at, 'at');
    const d = here.find((x) => x.line === this.at) ?? this.diags.find((x) => x.severity === 'error');
    this.problem.hidden = !d;
    if (d) this.problem.textContent = `?${d.severity === 'error' ? 'Error' : 'Warning'}${d.file ? ` in ${d.line}` : ''}: ${d.message}`;
  }

  /** Line `n` a third down the screen. */
  toLine(n) {
    // (after the page shows it: a hidden one has no heights)
    requestAnimationFrame(() => (this.scroller.scrollTop = (this.sheet.children[n - 1]?.offsetTop ?? 0) - this.scroller.clientHeight / 3));
  }

  /** The cursor's line stays in sight, over the keyboard. */
  follow() {
    const row = this.sheet.children[this.text.value.slice(0, this.text.selectionStart).split('\n').length - 1];
    if (!row) return;
    const s = this.scroller;
    const [top, bottom] = [row.offsetTop - 8, row.offsetTop + row.offsetHeight + 8];
    if (top < s.scrollTop) s.scrollTop = top;
    else if (bottom > s.scrollTop + s.clientHeight) s.scrollTop = bottom - s.clientHeight;
  }

  /** A tap on a line's number: a breakpoint there, or off. */
  margin(e) {
    if (e.target === this.text || !/\.c$/i.test(this.path)) return;
    const n = [...this.sheet.children].findIndex((l) => l.getBoundingClientRect().bottom > e.clientY) + 1;
    if (!n) return;
    const set = new Set(this.studio.breaks.get(this.path));
    if (!set.delete(n)) set.add(n);
    this.studio.breaks.set(this.path, set);
    this.studio.saveBreakpoints();
    this.marks();
    toast(set.has(n) ? `Breakpoint at line ${n}: the game stops there` : `No breakpoint at line ${n}`);
  }

  /** The files as a C64 lists a disk: their size in blocks, the name in quotes, the folder where the type goes. */
  renderList() {
    const { files, meta } = this.studio;
    const paths = sortPaths(Object.keys(files).filter((p) => isText(p)));
    const row = (p) => {
      const name = p.split('/').pop();
      return h('button.studio-dir', { 'aria-current': String(p === this.path), onclick: () => this.studio.openFile(p) },
        h('span', {}, String(Math.ceil(files[p].length / 254))), h('b', {}, `"${name}"`), h('span', {}, p.slice(0, -name.length - 1)));
    };
    const parts = outline(files[this.path] ?? '', this.path);
    this.list.replaceChildren(
      h('div.studio-dirhead', {}, h('span', {}, '0'), h('b', {}, `"${meta.name}"`), h('button.studio-tool', { onclick: () => this.newFile() }, '+ new')),
      ...paths.filter((p) => !isGenerated(p)).map(row),
      ...(parts.length ? [h('div.studio-dirhead', {}, h('span', {}, '↳'), h('b', {}, `in ${this.path.split('/').pop()}`))] : []),
      ...parts.map((f) => h('button.studio-dir', { onclick: () => this.studio.openFile(this.path, { line: f.line }) }, h('span', {}, String(f.line)), h('b', {}, f.name))),
      ...(paths.some(isGenerated) ? [h('div.studio-dirhead', {}, h('span', {}, '↳'), h('b', {}, 'written by each build'))] : []),
      ...paths.filter(isGenerated).map(row));
  }

  newFile() {
    const p = prompt('Name of the new file:', 'src/more.c')?.trim();
    if (!p) return;
    if (!(p in this.studio.files)) this.studio.applyFiles({ [p]: '' });
    this.studio.openFile(p);
  }
}
