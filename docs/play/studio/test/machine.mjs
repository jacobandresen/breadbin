// machine.mjs - the C64 in breadbin.wasm, for the tests that play a game in Node.

import fs from 'node:fs';

export const ENGINE = new URL('../../breadbin.wasm', import.meta.url);

/** The engine's functions as `w`, and boot(prg): a new C64 that starts the program, for w.bb_machine_*(). */
export async function loadC64() {
  const { instance } = await WebAssembly.instantiate(
    fs.readFileSync(ENGINE),
    { env: { host_peek: () => 0, host_poke() {}, host_event() {} } },
  );
  const w = instance.exports;
  const put = (b) => {
    const p = w.bb_alloc(b.length);
    new Uint8Array(w.memory.buffer, p, b.length).set(b);
    return [p, b.length];
  };
  return { w, boot: (prg) => w.bb_machine_new(...put(prg), ...put(new Uint8Array(4096)), 44100) };
}
