// analyse - what the C64 Demo needs to know about a tune before it builds
// the program around it, from the engine (sid.rs Player::analyse): the PSID
// header, when to call play and how long it takes, the RAM the tune uses, and
// its notes frame by frame (gate-on bits per voice and the volume).

/** The PSID header fields the demo needs (big-endian, as the format has them). */
export function header(b) {
  const be16 = (o) => (b[o] << 8) | b[o + 1];
  const magic = String.fromCharCode(...b.subarray(0, 4));
  const offset = be16(6);
  let load = be16(8);
  let body = b.subarray(offset);
  if (load === 0) {
    load = body[0] | (body[1] << 8);
    body = body.subarray(2);
  }
  const str = (o) => new TextDecoder('latin1').decode(b.subarray(o, o + 32)).replace(/\0.*$/s, '').trim();
  return {
    rsid: magic === 'RSID', load, end: load + body.length, body,
    init: be16(0x0a) || load, play: be16(0x0c),
    songs: be16(0x0e) || 1, start: be16(0x10) || 1,
    name: str(0x16), author: str(0x36), released: str(0x56),
  };
}

/** Run `seconds` of `song` in the engine (its wasm exports `w`); null and the reason if a demo can't share the tune. */
export function analyse(w, bytes, song, seconds = 300) {
  const ptr = w.bb_alloc(bytes.length);
  new Uint8Array(w.memory.buffer, ptr, bytes.length).set(bytes);
  const ok = w.bb_sid_analyse(ptr, bytes.length, song, seconds * 60);
  w.bb_free(ptr, bytes.length);
  if (!ok) return { error: new TextDecoder().decode(new Uint8Array(w.memory.buffer, w.bb_text_ptr(), w.bb_text_len())) };
  const out = new Uint8Array(w.memory.buffer, w.bb_out_ptr(), w.bb_out_len()).slice();
  const dv = new DataView(out.buffer);
  const period = dv.getUint32(0, true);
  const n = dv.getUint32(4, true);
  const touched = out.slice(8, 264);
  const zp = out.slice(264, 520);
  const notes = out.slice(520, 520 + n);
  const cycles = new Uint16Array(n);
  for (let i = 0; i < n; i++) cycles[i] = dv.getUint16(520 + n + 2 * i, true);
  return { period, touched, zp, notes, cycles };
}
