// api - the runtime for the cheat sheet: every function and constant in
// bb.h, with the comment written above it. Read from bb.h itself, so the help
// can't drift from the code.

/** A function's declaration: what it returns, its name, what it takes. */
const DECLARED = /^(?:extern\s+)?([\w\s*]+?)\s*(?:__fastcall__\s+)?\b(bb_\w+)\s*\(([^)]*)\)\s*;/;

/**
 * Entries of `header` (bb.h's text): { name, kind: 'function' | 'constant' | 'macro',
 * signature, doc }. A doc is the comment just above the declaration.
 */
function readDocComment(lines, i) {
  const line = lines[i].trim();
  const c = /^\/\*\s?(.*?)\s*(\*\/)?$/.exec(line);
  if (!c || line.startsWith('/* ──')) return null;
  let text = c[1];
  let j = i;
  while (!lines[j].includes('*/') && j + 1 < lines.length) text += ` ${lines[++j].trim().replace(/^\*\s?/, '').replace(/\*\/$/, '')}`;
  return { doc: text.replace(/\*\/$/, '').trim(), next: j };
}

function parseEntry(lines, i, doc) {
  const line = lines[i].trim();
  let m = /^#define\s+(bb_\w+)\(([^)]*)\)/.exec(line);
  if (m) return { items: [{ name: m[1], kind: 'function', signature: `${m[1]}(${m[2]})`, doc }], clearDoc: true };
  m = /^#define\s+(BB_\w+)\s+(\S+)/.exec(line);
  if (m && m[1] !== 'BB_H') return { items: [{ name: m[1], kind: 'constant', signature: `${m[1]} = ${m[2]}`, doc }] };
  m = DECLARED.exec(line.replace(/\s+/g, ' ')) || (/\(\s*$|,\s*$/.test(line) && DECLARED.exec(joinDecl(lines, i)));
  if (m) {
    let next = i;
    while (!lines[next].includes(';')) next++;
    const sig = `${m[1].replace(/__fastcall__/, '').trim()} ${m[2]}(${m[3].replace(/\s+/g, ' ').trim()})`;
    return { items: [{ name: m[2], kind: 'function', signature: sig, doc }], clearDoc: true, next };
  }
  m = /^extern\s+(.+?)\b(bb_\w+)(\[\d*\])?\s*(?:,\s*(bb_\w+))?\s*;/.exec(line);
  if (m) {
    const items = [m[2], m[4]].filter(Boolean).map((name) => ({ name, kind: 'variable', signature: `${m[1].trim()} ${name}${m[3] || ''}`, doc }));
    return { items, clearDoc: true };
  }
  return null;
}

export function parseApi(header) {
  const out = [];
  const lines = header.split('\n');
  let doc = '';
  let inEnum = false;
  for (let i = 0; i < lines.length; i++) {
    const comment = readDocComment(lines, i);
    if (comment) { [doc, i] = [comment.doc, comment.next]; continue; }
    const line = lines[i].trim();
    if (!line) { doc = ''; continue; }
    const entry = parseEntry(lines, i, doc);
    if (entry) {
      out.push(...entry.items);
      if (entry.clearDoc) doc = '';
      if (entry.next !== undefined) i = entry.next;
      continue;
    }
    if (/^enum\b/.test(line)) inEnum = true;
    if (inEnum) {
      for (const name of line.match(/BB_[A-Z]+/g) || []) out.push({ name, kind: 'constant', signature: `${name} (a C64 colour)`, doc });
      if (line.includes('}')) inEnum = false;
    }
  }
  return out;
}

function joinDecl(lines, i) {
  let s = '';
  for (let j = i; j < lines.length; j++) {
    s += ` ${lines[j].trim()}`;
    if (lines[j].includes(';')) break;
  }
  return s.trim().replace(/\s+/g, ' ');
}
