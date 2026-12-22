// CODE on a phone (phone-editor.js): the text in colours, line by line, and the
// list of a file's functions.
import test from 'node:test';
import assert from 'node:assert/strict';
import { coloured, outline } from '../../../../docs/play/studio/phone-editor.js';

const plain = (lines) => lines.map((l) => l.replace(/<[^>]+>/g, '').replace(/&lt;/g, '<').replace(/&amp;/g, '&'));

test('coloured: the text is all there, a line each, whatever is in it', () => {
  for (const text of ['', '\n', 'int x = 0x1f; // a <b> & "c"\n\n/* two\n lines */ if (x < 2 && y) bb_text(1, "a\\"b");', '/* never closed\nint x;', '"never closed\nint x;'])
    assert.deepEqual(plain(coloured(text, 'src/main.c')), text.split('\n'));
});

test('coloured: C\'s parts; a comment over two lines is one on both', () => {
  assert.deepEqual(coloured('#include "bb.h"\n/* a\nb */ int n = 12;', 'main.c'), [
    '<i class="pre">#include</i> <i class="string">"bb.h"</i>',
    '<i class="comment">/* a</i>',
    '<i class="comment">b */</i> <i class="word">int</i> n = <i class="number">12</i>;',
  ]);
});

test('coloured: assembly has its own parts; other files none', () => {
  assert.deepEqual(coloured('loop lda #$01 ; one', 'main.asm'), ['<i class="call">loop</i> <i class="word">lda</i> #<i class="number">$01</i> <i class="comment">; one</i>']);
  assert.deepEqual(coloured('int x = 1;', 'notes.txt'), ['int x = 1;']);
});

test('outline: the functions a C file defines (not those it declares or calls); the labels of an assembly file', () => {
  const c = 'void draw(void);\nstatic unsigned char hit(int x) {\n  draw();\n  if (x) {\n  }\n}\n\nint main(void) {\n}';
  assert.deepEqual(outline(c, 'main.c'), [{ name: 'hit', line: 2 }, { name: 'main', line: 8 }]);
  assert.deepEqual(outline('start\n        lda #0\nloop:   ; again\n        jmp loop', 'main.asm'), [{ name: 'start', line: 1 }, { name: 'loop', line: 3 }]);
});
