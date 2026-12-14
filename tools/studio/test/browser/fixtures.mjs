// Test fixtures made here, byte by byte: breadbin's own, no commercial
// software and nothing downloaded. Served in place of HVSC or archive.org by
// openSite's `fake` option.

/**
 * A PSID v2 tune with `songs` sub-tunes, loaded at $1000: init sets the volume
 * and a pulse on voice 1 (a note per song), play does nothing. Enough for the
 * Tunes player to load it, play it, and step through its songs.
 */
export function tinySid({ songs = 3, name = 'breadbin test tune', author = 'breadbin', released = '2026 breadbin' } = {}) {
  const head = new Uint8Array(0x7c);
  const dv = new DataView(head.buffer);
  head.set([0x50, 0x53, 0x49, 0x44]); // "PSID"
  dv.setUint16(4, 2); // version
  dv.setUint16(6, 0x7c); // data offset
  dv.setUint16(8, 0); // load address: the first two bytes of the data
  dv.setUint16(0x0a, 0x1000); // init
  dv.setUint16(0x0c, 0x1010); // play
  dv.setUint16(0x0e, songs);
  dv.setUint16(0x10, 1); // start song
  const text = (at, s) => head.set(new TextEncoder().encode(s.slice(0, 31)), at);
  text(0x16, name);
  text(0x36, author);
  text(0x56, released);
  const code = new Uint8Array(0x20);
  // $1000 init (A = song): TAX; INX; STX $D401 (frequency hi); LDA #$0F; STA $D418; LDA #$41; STA $D404; RTS
  code.set([0xaa, 0xe8, 0x8e, 0x01, 0xd4, 0xa9, 0x0f, 0x8d, 0x18, 0xd4, 0xa9, 0x41, 0x8d, 0x04, 0xd4, 0x60]);
  code[0x10] = 0x60; // $1010 play: RTS
  return Uint8Array.from([...head, 0x00, 0x10, ...code]);
}

/**
 * A 1541 disk image (.d64, 35 tracks) holding `prg` as its one file, `name`:
 * the BAM and directory on track 18, the file on track 17 (one sector, so up to
 * 254 bytes). `label` names the disk.
 */
export function tinyD64(prg, { name = 'TEST', label = 'BREADBIN' } = {}) {
  if (prg.length > 254) throw new Error('tinyD64 holds one sector of program');
  const disk = new Uint8Array(174848);
  const at = (track, sector) => ((track - 1) * 21 + sector) * 256; // (tracks 1-17 have 21 sectors each)
  const pet = (s, n) => Uint8Array.from({ length: n }, (_, i) => (i < s.length ? s.charCodeAt(i) : 0xa0));
  // BAM (18/0): the directory at 18/1, DOS "2A", the disk's name
  const bam = at(18, 0);
  disk.set([18, 1, 0x41, 0], bam);
  disk.set(pet(label, 16), bam + 0x90);
  disk.set([0xa0, 0xa0, 0x30, 0x31, 0xa0, 0x32, 0x41], bam + 0xa0);
  // the directory (18/1): one entry, a PRG at 17/0, one block
  const dir = at(18, 1);
  disk.set([0, 0xff, 0x82, 17, 0], dir);
  disk.set(pet(name, 16), dir + 5);
  disk.set([1, 0], dir + 0x1e);
  // the file (17/0): the last sector, its last byte's index, then the program
  const file = at(17, 0);
  disk.set([0, prg.length + 1], file);
  disk.set(prg, file + 2);
  return disk;
}

/** A BASIC program (a PRG at $0801): 10 PRINT "BREADBIN TEST" / 20 GOTO 20. */
export function tinyPrg() {
  const line10 = [0x99, 0x20, 0x22, ...new TextEncoder().encode('BREADBIN TEST'), 0x22, 0x00]; // PRINT "BREADBIN TEST"
  const line20 = [0x89, 0x20, 0x32, 0x30, 0x00]; // GOTO 20
  const at10 = 0x0801;
  const at20 = at10 + 4 + line10.length;
  const end = at20 + 4 + line20.length;
  return Uint8Array.from([
    0x01, 0x08, // load address $0801
    at20 & 0xff, at20 >> 8, 10, 0, ...line10, // line 10, linked to line 20
    end & 0xff, end >> 8, 20, 0, ...line20, // line 20, linked to the end
    0, 0, // the end of the program
  ]);
}
