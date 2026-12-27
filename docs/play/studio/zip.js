// zip - a project as a .zip file, for browsers that can't open a folder on
// disk (Firefox, Safari): export writes one, import reads it back. Files are
// stored uncompressed on export (a project is small); import also reads
// deflated members, as zipped by any other tool.

const enc = new TextEncoder();

let table = null;
/** CRC-32 of `bytes` (the zip format's checksum). */
export function crc32(bytes) {
  table ??= Uint32Array.from({ length: 256 }, (_, n) => {
    let c = n;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    return c >>> 0;
  });
  let c = 0xffffffff;
  for (const b of bytes) c = table[(c ^ b) & 255] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}

const asBytes = (d) => (typeof d === 'string' ? enc.encode(d) : d);

/** The numbers `fields`, each [bytes, value], one after another and low byte first. */
function record(...fields) {
  const v = new DataView(new ArrayBuffer(fields.reduce((n, [size]) => n + size, 0)));
  let at = 0;
  for (const [size, value] of fields) {
    if (size === 4) v.setUint32(at, value, true);
    else v.setUint16(at, value, true);
    at += size;
  }
  return new Uint8Array(v.buffer);
}

/** A zip of `files` (path -> text or bytes), every member stored. */
export function zip(files, date = new Date()) {
  const time = (date.getHours() << 11) | (date.getMinutes() << 5) | (date.getSeconds() >> 1);
  const day = ((date.getFullYear() - 1980) << 9) | ((date.getMonth() + 1) << 5) | date.getDate();
  const locals = [];
  const centrals = [];
  let offset = 0;
  for (const [path, data] of Object.entries(files)) {
    const name = enc.encode(path);
    const body = asBytes(data);
    // what both of a file's headers have: version needed, names are UTF-8, stored, when, CRC, size (packed and not), the name's length, nothing extra
    const about = [[2, 20], [2, 0x0800], [2, 0], [2, time], [2, day], [4, crc32(body)], [4, body.length], [4, body.length], [2, name.length], [2, 0]];
    locals.push(record([4, 0x04034b50], ...about), name, body);
    // (made by version, then after the rest: no comment, disk 0, no attributes, where the file is)
    centrals.push(record([4, 0x02014b50], [2, 20], ...about, [2, 0], [2, 0], [2, 0], [4, 0], [4, offset]), name);
    offset += 30 + name.length + body.length;
  }
  const size = centrals.reduce((n, b) => n + b.length, 0);
  const count = centrals.length / 2;
  const end = record([4, 0x06054b50], [2, 0], [2, 0], [2, count], [2, count], [4, size], [4, offset], [2, 0]);
  const parts = [...locals, ...centrals, end];
  const out = new Uint8Array(parts.reduce((n, b) => n + b.length, 0));
  let at = 0;
  for (const p of parts) {
    out.set(p, at);
    at += p.length;
  }
  return out;
}

async function inflate(bytes) {
  const stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('deflate-raw'));
  return new Uint8Array(await new Response(stream).arrayBuffer());
}

/** The files of the zip `bytes` (path -> bytes), directories skipped. */
export async function unzip(bytes) {
  const v = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  let end = -1;
  for (let i = bytes.length - 22; i >= Math.max(0, bytes.length - 65557); i--) {
    if (v.getUint32(i, true) === 0x06054b50) {
      end = i;
      break;
    }
  }
  if (end < 0) throw new Error('not a zip file');
  const count = v.getUint16(end + 10, true);
  let at = v.getUint32(end + 16, true);
  const files = {};
  for (let n = 0; n < count; n++) {
    if (v.getUint32(at, true) !== 0x02014b50) throw new Error('broken zip directory');
    const method = v.getUint16(at + 10, true);
    const csize = v.getUint32(at + 20, true);
    const nameLen = v.getUint16(at + 28, true);
    const extra = v.getUint16(at + 30, true);
    const note = v.getUint16(at + 32, true);
    const local = v.getUint32(at + 42, true);
    const name = new TextDecoder().decode(bytes.subarray(at + 46, at + 46 + nameLen));
    at += 46 + nameLen + extra + note;
    if (name.endsWith('/')) continue;
    const start = local + 30 + v.getUint16(local + 26, true) + v.getUint16(local + 28, true);
    const body = bytes.subarray(start, start + csize);
    if (method === 0) files[name] = body.slice();
    else if (method === 8) files[name] = await inflate(body);
    else throw new Error(`${name}: compression method ${method} is not supported`);
  }
  return files;
}
