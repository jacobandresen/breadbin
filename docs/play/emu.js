// emu - run a program in vc64web (VirtualC64 compiled to WebAssembly) inside an
// iframe. vc64web boots with the MEGA65 Open ROMs when no Commodore ROMs are
// present, so nothing licensed is needed. The file goes over postMessage,
// following vc64web's own embedding protocol (js/vc64web_player.js).

import { driveScripts } from './drive.js';
import { engineBytes } from './engine.js';
import { PAD_LISTENER } from './touch.js';
import { onGesture } from './ui.js';

// breadbin's copy (make vc64web: a pinned commit of vc64web's site), so the
// emulator only changes with breadbin
const VC64WEB = new URL('vc64web/', import.meta.url).href;
const ORIGIN = location.origin;
// vc64web's own menu button fades in at any touch on the screen and opens its
// whole interface over the C64, with no way back to breadbin's: breadbin's
// player has the controls, so the menu stays hidden
const NO_MENU = `const s = document.createElement('style'); s.textContent = '#button_show_menu, #navbar, #div_toast { display: none !important; }'; document.head.append(s);`;
// the C64 restarts on the new KERNAL: give it a moment before anything is typed
// (wasm_peek reads the RAM under the ROM, so the swap can't be watched directly)
const KERNAL_IN = `(async () => {
  await new Promise((r) => setTimeout(r, 3500));
  parent.postMessage({ msg: 'breadbin_kernal' }, '*');
})();`;
// on an iPhone, sound that plays even with the silent switch on, like a video
const AUDIO_SESSION = `if (navigator.audioSession) navigator.audioSession.type = 'playback';`;
// says whether the sound runs, now and whenever that changes (vc64web itself only says so when polled)
const SOUND_STATE = `{
  const say = () => parent.postMessage({ msg: 'render_current_audio_state', value: audioContext.state }, '*');
  audioContext.addEventListener('statechange', say);
  say();
}`;
// the screen stays on while the C64 runs: a demo or a gamepad game has no taps to keep a phone awake
const AWAKE = 'set_wake_lock(true);';
/**
 * Script that keeps breadbin's KERNAL (and BASIC) in: vc64web downloads the
 * stock Open ROMs as it starts and installs each when it arrives, which can be
 * after ours went in (the C64 then runs without breadbin's fixes). A late stock
 * KERNAL or BASIC is swapped for ours.
 */
function kernalGuard(kernal, basic) {
  const b64 = (rom) => Uint8Array.from(rom).toBase64();
  return `(() => {
    const rom = (s) => Uint8Array.fromBase64(s);
    const ours = { kernal: rom('${b64(kernal)}'), basic: ${basic ? `rom('${b64(basic)}')` : 'null'} };
    const load = wasm_loadfile;
    wasm_loadfile = (name, data, len, ...rest) =>
      /kernal_generic/.test(name) ? load('kernal.rom', ours.kernal, ours.kernal.length, ...rest)
      : /basic_generic/.test(name) && ours.basic ? load('basic.rom', ours.basic, ours.basic.length, ...rest)
      : load(name, data, len, ...rest);
  })();`;
}
/**
 * The Studio's keys (studio.js act), as names: a key press, or null when it
 * is not one of them. `stopped`: the debugger has stopped the CPU (F5 runs
 * on; elsewhere it is the browser's reload). `c64`: pressed while the C64 has
 * the keyboard, where Escape goes back to the code. Self-contained: hotkeys
 * puts its source in vc64web's page.
 */
export function studioKey(e, stopped = false, c64 = false) {
  if (e.altKey) return /^[1-6]$/.test(e.key) ? `mode${e.key}` : e.key === 'Enter' ? 'fullscreen' : null;
  if (e.ctrlKey || e.metaKey) {
    return { Enter: 'run', r: 'run', s: 'save', S: 'save', '=': 'bigger', '+': 'bigger', '-': 'smaller', b: 'files' }[e.key] ?? null;
  }
  const shifted = { F6: 'slower', F8: 'mark', F11: 'out' };
  const plain = { F1: 'help', F5: stopped ? 'pause' : null, F6: 'pause', F8: 'again', F10: 'over', F11: 'into', Escape: c64 ? 'escape' : null };
  return (e.shiftKey ? shifted : plain)[e.key] ?? null;
}

/** The player's keys, as names, or null; self-contained too. */
export const playerKey = (e) => (e.key === 'Escape' ? 'escape' : e.altKey && e.key === 'Enter' ? 'fullscreen' : null);

// With onHotkey (the Studio) or onPlayerKey (the player): keys that come to the
// page while the C64 has the keyboard, caught before vc64web sees them.
const hotkeys = (keyOf) => `addEventListener('keydown', (e) => {
  const key = (${keyOf})(e, false, true);
  if (!key) return;
  e.preventDefault();
  e.stopImmediatePropagation();
  parent.postMessage({ msg: 'breadbin_hotkey', key }, '*');
}, true);`;
// vc64web's service worker keeps the version a browser first ran (its cache)
// and offers a newer one in a toast that breadbin hides. After breadbin moves
// to a newer vc64web, take it: mark it the active version and reload the
// frame, which then fetches it; breadbin starts the program on the reloaded page. reload: false when
// it is already the newest, or no service worker runs the page yet.
const LATEST = `(async () => {
  const say = (reload) => parent.postMessage({ msg: 'breadbin_version', reload }, '*');
  const sw = navigator.serviceWorker?.controller;
  if (!sw) return say(false);
  navigator.serviceWorker.addEventListener('message', async (e) => {
    const latest = e.data?.cache_name;
    if (!latest) return;
    const settings = await caches.open('settings');
    if ((await (await settings.match('active_version'))?.text()) === latest) return say(false);
    await settings.put('active_version', new Response(latest));
    say(true);
    location.reload();
  });
  sw.postMessage('version');
})();`;
const CLEAR_SCREEN = `for (let a = 0x400; a < 0x7e8; a++) wasm_poke(a, 0x20);`;
// script lines: wait (up to 10 s) until READY is on the screen; readies() counts them
const WAIT_READY = `const readies = () => {
          let n = 0;
          for (let a = 0x400; a < 0x7e3; a++) {
            if (wasm_peek(a) === 0x12 && wasm_peek(a + 1) === 5 && wasm_peek(a + 2) === 1 && wasm_peek(a + 3) === 4 && wasm_peek(a + 4) === 0x19) n++;
          }
          return n;
        };
        for (let i = 0; i < 100 && !readies(); i++) await new Promise((r) => setTimeout(r, 100));`;
// vc64web defaults to reSID's fast (aliasing) sampling; resample sounds clean,
// interpolate is the lighter choice for phones
const SID_QUALITY = `wasm_set_sid_engine('ReSID ${matchMedia('(pointer: coarse)').matches ? 'interpolate' : 'resample'}');`;

const TAPE_BOOT = `(async () => {
  wasm_set_warp(1);
  for (let i = 0; i < 100 && !$('#modal_file_slot').is(':visible'); i++) await new Promise((r) => setTimeout(r, 100));
  $('#auto_load').prop('checked', false);
  $('#auto_press_play').prop('checked', false);
  $('#auto_reset').prop('checked', false);
  for (let i = 0; i < 20 && $('#modal_file_slot').is(':visible'); i++) {
    document.querySelector('#button_insert_file').click();
    await new Promise((r) => setTimeout(r, 300));
  }
  ${WAIT_READY}
  const before = readies();
  wasm_auto_type('load"",1\\n');
  setTimeout(wasm_press_play, 800);
  for (let i = 0; i < 3000 && readies() <= before; i++) await new Promise((r) => setTimeout(r, 200));
  if (readies() > before) wasm_auto_type('run:\\n');
})();`;

const DISK_BOOT = `(async () => {
  wasm_set_warp(1);
  ${WAIT_READY}
  await new Promise((r) => setTimeout(r, 3000));
  const before = readies();
  wasm_auto_type('load"*",8,1:\\n');
  while (readies() <= before) await new Promise((r) => setTimeout(r, 200));
  wasm_set_warp(0);
  wasm_auto_type('\\nrun:\\n');
})();`;

function reloadScript(bytes) {
  return `(async () => {
    if (window.bbdbg) await window.bbdbg.detach();
    const data = Uint8Array.fromBase64('${Uint8Array.from(bytes).toBase64()}');
    for (let a = 0x400; a < 0x7e8; a++) wasm_poke(a, 0x20);
    wasm_reset();
    ${WAIT_READY}
    await new Promise((r) => setTimeout(r, 100));
    const at = data[0] | (data[1] << 8);
    for (let i = 2; i < data.length; i++) wasm_poke(at + i - 2, data[i]);
    const end = at + data.length - 2;
    for (const z of [0x2d, 0x2f, 0x31]) { wasm_poke(z, end & 255); wasm_poke(z + 1, end >> 8); }
    wasm_auto_type('run\\n');
    parent.postMessage({ msg: 'breadbin_loaded' }, '*');
  })();`;
}

function makeFrame(host, { roms, disk, port, border }) {
  const config = {
    openROMS: !roms.kernal,
    dialog_on_missing_roms: false,
    ...(disk ? { dialog_on_disk: false } : {}),
    navbar: false,
    [`port${port}`]: true,
    border: border ? 1 : 0,
    wide: !border,
    dark: true,
  };
  const frame = document.createElement('iframe');
  frame.className = `emu-frame${border ? '' : ' borderless'}`;
  frame.allow = 'autoplay; fullscreen; gamepad; keyboard-map';
  frame.title = 'C64 emulator';
  frame.src = `${VC64WEB}#${encodeURIComponent(JSON.stringify(config))}`;
  host.replaceChildren(frame);
  return frame;
}

function makeBridge(frame, script) {
  let peeks = 0;
  const peekWaiting = new Map();
  const callWaiting = new Map();
  const answer = (waiting, d, value) => {
    waiting.get(d.id)?.(value);
    waiting.delete(d.id);
  };
  return {
    onPeek: (d) => answer(peekWaiting, d, d.bytes),
    onCall: (d) => answer(callWaiting, d, d),
    peek(ranges) {
      const id = ++peeks;
      return new Promise((resolve) => {
        peekWaiting.set(id, resolve);
        const body = 'Array.from({ length: n }, (_, i) => wasm_peek(a + i))';
        script(`parent.postMessage({ msg: 'breadbin_peek', id: ${id}, bytes: ${JSON.stringify(ranges)}.map(([a, n]) => ${body}) }, '*');`);
        setTimeout(() => peekWaiting.has(id) && (peekWaiting.delete(id), resolve(null)), 1000);
      });
    },
    poke(addr, bytes) {
      script(`${JSON.stringify([...bytes])}.forEach((b, i) => wasm_poke(${addr | 0} + i, b));`);
    },
    call(fn, arg = null, ms = 20000) {
      const id = ++peeks;
      return new Promise((resolve, reject) => {
        callWaiting.set(id, (d) => (d.error ? reject(new Error(d.error)) : resolve(d.value)));
        script(`(async () => {
          let value, error;
          try { value = await ${fn}(${JSON.stringify(arg)}); } catch (e) { error = String(e && e.message || e); }
          parent.postMessage({ msg: 'breadbin_call', id: ${id}, value, error }, '*');
        })();`);
        setTimeout(() => callWaiting.has(id) && (callWaiting.delete(id), reject(new Error(`${fn}: no answer`))), ms);
      });
    },
    pause(on) {
      try {
        frame.contentWindow?.[on ? 'wasm_halt' : 'wasm_run']?.();
      } catch {}
    },
  };
}

function startProgram(frame, script, { file, disk, roms, kernal, port }) {
  const load = { cmd: 'load' };
  if (file && !file.vdrive) Object.assign(load, { file_name: file.name, file: file.bytes });
  if (roms.kernal) Object.assign(load, { kernal_rom: roms.kernal, basic_rom: roms.basic, charset_rom: roms.charset });
  if (roms.floppy && !kernal) load.floppy_rom = roms.floppy;
  frame.contentWindow.postMessage(load, ORIGIN);
  script(PAD_LISTENER);
  frame.contentWindow.postMessage({ bbport: port }, ORIGIN);
  if (file?.vdrive) engineBytes().then((engine) => driveScripts(engine, file.bytes, file.boot || '*', file.others).forEach(script));
  else if (file && /\.tap$/i.test(file.name)) script(TAPE_BOOT);
  else if (disk) script(DISK_BOOT);
  frame.focus();
}

/** Set the frame's C64 up (its sound, keys and, unless the user has their own, breadbin's KERNAL), then `start()`. */
function bootFrame(frame, script, { roms, kernal, basic, onHotkey, onPlayerKey }, start) {
  const keys = onHotkey ? hotkeys(studioKey) : onPlayerKey && hotkeys(playerKey);
  for (const s of [NO_MENU, SID_QUALITY, AUDIO_SESSION, SOUND_STATE, AWAKE, keys]) if (s) script(s);
  if (!kernal || roms.kernal) return start();
  script(CLEAR_SCREEN);
  script(kernalGuard(kernal, basic));
  frame.contentWindow?.postMessage({ cmd: 'load', kernal_rom: kernal, ...(basic && { basic_rom: basic }), ...(roms.floppy && { floppy_rom: roms.floppy }) }, ORIGIN);
  script(KERNAL_IN);
  setTimeout(start, 4000);
}

/**
 * The C64's sound waits for a tap, a browser's rule: `onSilent(true)` once it has waited a second (every start is silent
 * for a moment), `onSilent(false)` at a tap, and not again until it has played and stopped (a phone call).
 */
function soundWait(frame, onSilent) {
  let [silent, tapped, wait] = [false, false, 0];
  const runs = (on) => {
    silent = !on;
    if (on) tapped = false;
    if (silent && !tapped) return (wait ||= setTimeout(() => onSilent?.(true), 1000));
    clearTimeout(wait);
    wait = 0;
    onSilent?.(false);
  };
  const tap = (e) => {
    if (!silent || !e.isTrusted) return; // (vc64web clicks its own buttons as it starts)
    frame.contentWindow?.unlock_WebAudio?.();
    tapped = true;
    runs(false);
  };
  const off = onGesture(tap);
  return { runs, tap, stop: () => (clearTimeout(wait), off()) };
}

/**
 * Start `file` ({ name, bytes, vdrive?, boot?, others? }; null: nothing yet,
 * reload() brings the program once `started`) in a new vc64web frame inside `host`. With `vdrive` the D64 is served by breadbin's
 * virtual drive instead of being mounted, starting with the file named `boot`
 * (else the first), with the release's `others` disks (drive.js). `roms`
 * optionally carries the user's own { kernal, basic, charset, floppy }; without them, `kernal` and `basic` are the patched Open ROMs. `port` is
 * the joystick port (1 or 2) the controls drive, `border` whether the
 * C64's border shows. With `onHotkey(key)`, Ctrl+Enter, Ctrl+S, F1 and
 * Escape pressed while the C64 has the keyboard come to the page instead
 * ('run', 'save', 'help', 'escape'); with
 * `onPlayerKey(key)` only Escape and Alt+Enter do ('escape', 'fullscreen').
 * `onSilent(waits)` says whether the sound waits for a tap. Returns { frame, send(), stop(), reload() }.
 */
export function run(host, file, { roms = {}, kernal = null, basic = null, port = 2, border = true, onState, onDrive, onAlert, onSilent, onHotkey, onPlayerKey } = {}) {
  const disk = file && !file.vdrive && /\.(d64|g64)$/i.test(file.name);
  const frame = makeFrame(host, { roms, disk, port, border });
  const script = (s) => frame.contentWindow?.postMessage({ cmd: 'script', script: s }, ORIGIN);
  const bridge = makeBridge(frame, script);
  let [sent, loading, poll, asked, booted, started] = [false, false, 0, false, false, false];
  const sound = soundWait(frame, onSilent);

  const start = () => !started && frame.contentWindow && ((started = true), startProgram(frame, script, { file, disk, roms, kernal, port }));
  const boot = () => !booted && sent && ((booted = true), bootFrame(frame, script, { roms, kernal, basic, onHotkey, onPlayerKey }, start));
  const inject = () => {
    sent = true;
    clearInterval(poll);
    if (asked) return boot();
    asked = true;
    script(LATEST);
    setTimeout(boot, 3000);
  };
  const on = {
    breadbin_kernal: start,
    breadbin_version: (d) => (d.reload ? (sent = false) : boot()),
    breadbin_drive: (d) => onDrive?.(d),
    breadbin_peek: bridge.onPeek,
    breadbin_call: bridge.onCall,
    breadbin_loaded: () => (loading = false),
    breadbin_hotkey: (d) => (onHotkey || onPlayerKey)?.(d.key),
    render_current_audio_state: (d) => sound.runs(d.value === 'running'),
    render_run_state: (d) => (onState?.({ running: d.value, warping: d.is_warping }), d.value && !sent && inject()),
  };
  const onMessage = (ev) => ev.origin === ORIGIN && ev.source === frame.contentWindow && on[ev.data?.msg]?.(ev.data);
  addEventListener('message', onMessage);
  frame.addEventListener('load', () => {
    frame.contentWindow.alert = (text) => onAlert?.(String(text));
    onGesture(sound.tap, frame.contentWindow);
    clearInterval(poll);
    poll = setInterval(() => frame.contentWindow?.postMessage('poll_state', ORIGIN), 400);
  });

  return {
    frame, script, send: (m) => frame.contentWindow?.postMessage(m, ORIGIN),
    get started() { return started; },
    get loading() { return loading; },
    peek: bridge.peek, poke: bridge.poke, call: bridge.call, pause: bridge.pause,
    reload(bytes) {
      loading = true;
      setTimeout(() => (loading = false), 10000);
      script(reloadScript(bytes));
      frame.focus();
    },
    stop() {
      clearInterval(poll);
      sound.stop();
      removeEventListener('message', onMessage);
      frame.remove();
    },
  };
}
