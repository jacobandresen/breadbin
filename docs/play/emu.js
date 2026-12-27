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
  if (e.altKey && /^[1-6]$/.test(e.key)) return `mode${e.key}`;
  if (e.ctrlKey || e.metaKey) return { Enter: 'run', r: 'run', s: 'save', S: 'save', '=': 'bigger', '+': 'bigger', '-': 'smaller', b: 'files' }[e.key] ?? null;
  if (e.altKey && e.key === 'Enter') return 'fullscreen';
  if (e.key === 'F5') return stopped ? 'pause' : null;
  if (e.key === 'F6') return e.shiftKey ? 'slower' : 'pause';
  if (e.key === 'F8') return e.shiftKey ? 'mark' : e.altKey ? 'replay' : 'again';
  if (e.key === 'F11') return e.shiftKey ? 'out' : 'into';
  return { F1: 'help', F10: 'over', ...(c64 && { Escape: 'escape' }) }[e.key] ?? null;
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
const WAIT_READY = `const readies = () => { let n = 0; for (let a = 0x400; a < 0x7e3; a++) if (wasm_peek(a) === 0x12 && wasm_peek(a + 1) === 5 && wasm_peek(a + 2) === 1 && wasm_peek(a + 3) === 4 && wasm_peek(a + 4) === 0x19) n++; return n; };
        for (let i = 0; i < 100 && !readies(); i++) await new Promise((r) => setTimeout(r, 100));`;
// vc64web defaults to reSID's fast (aliasing) sampling; resample sounds clean,
// interpolate is the lighter choice for phones
const SID_QUALITY = `wasm_set_sid_engine('ReSID ${matchMedia('(pointer: coarse)').matches ? 'interpolate' : 'resample'}');`;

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
 * Returns { frame, send(), stop(), reload() }.
 */
export function run(host, file, { roms = {}, kernal = null, basic = null, port = 2, border = true, onState, onDrive, onAlert, onAudio, onHotkey, onPlayerKey } = {}) {
  const disk = file && !file.vdrive && /\.(d64|g64)$/i.test(file.name);
  const config = {
    openROMS: !roms.kernal,
    dialog_on_missing_roms: false,
    // For disks, skip the "insert disk" dialog; LOAD/RUN is typed by the script below.
    ...(disk ? { dialog_on_disk: false } : {}),
    navbar: false,
    [`port${port}`]: true, // the cursor keys + space
    border: border ? 1 : 0, // (vc64web draws all of it or none)
    wide: !border, // without it the picture fills the frame, whose shape is then the 320x200's own (.borderless)
    dark: true,
  };
  const frame = document.createElement('iframe');
  frame.className = `emu-frame${border ? '' : ' borderless'}`;
  frame.allow = 'autoplay; fullscreen; gamepad; keyboard-map';
  frame.title = 'C64 emulator';
  frame.src = `${VC64WEB}#${encodeURIComponent(JSON.stringify(config))}`;
  host.replaceChildren(frame);

  let sent = false;
  let loading = false; // reload(): from the reset until the new program is in memory
  let poll = 0;
  let peeks = 0;
  let silent = false;
  // vc64web starts its sound at a tap on the C64: any other will do too (FIRE, say)
  const offGesture = onGesture(() => silent && frame.contentWindow?.unlock_WebAudio?.());
  const peekWaiting = new Map();
  const callWaiting = new Map();
  // the frame may already be gone (the player closed while a timer was waiting)
  const script = (s) => frame.contentWindow?.postMessage({ cmd: 'script', script: s }, ORIGIN);
  const answer = (waiting, d, value) => {
    waiting.get(d.id)?.(value);
    waiting.delete(d.id);
  };
  // what vc64web's page says (and breadbin's scripts in it), by its msg
  const on = {
    breadbin_kernal: () => start(),
    breadbin_version: (d) => (d.reload ? (sent = false) : boot()),
    breadbin_drive: (d) => onDrive?.(d),
    breadbin_peek: (d) => answer(peekWaiting, d, d.bytes),
    breadbin_call: (d) => answer(callWaiting, d, d),
    breadbin_loaded: () => (loading = false),
    breadbin_hotkey: (d) => (onHotkey || onPlayerKey)?.(d.key),
    render_current_audio_state: (d) => { // 'suspended' until a tap, where the browser wants one
      silent = d.value !== 'running';
      onAudio?.(d.value);
    },
    render_run_state: (d) => {
      onState?.({ running: d.value, warping: d.is_warping });
      // vc64web reports "running" once its ROMs are in; only then inject
      if (d.value && !sent) inject();
    },
  };
  const onMessage = (ev) => ev.origin === ORIGIN && ev.source === frame.contentWindow && on[ev.data?.msg]?.(ev.data);
  const inject = () => {
    sent = true;
    clearInterval(poll);
    if (asked) return boot(); // once: the reloaded page is the newest
    asked = true;
    script(LATEST);
    setTimeout(boot, 3000); // in case the answer never comes
  };
  let asked = false;
  let booted = false;
  const boot = () => {
    if (booted || !sent) return;
    booted = true;
    for (const s of [NO_MENU, SID_QUALITY, AUDIO_SESSION, SOUND_STATE, AWAKE, onHotkey ? hotkeys(studioKey) : onPlayerKey && hotkeys(playerKey)]) if (s) script(s);
    // a patched Open ROMs KERNAL resets the C64; the program goes in once the
    // patch shows in the ROM and the C64 has booted again
    if (!kernal || roms.kernal) return start();
    // a drive ROM goes in the same message, ahead of the KERNAL: vc64web
    // reloads its stored ROMs after taking one, which would put the stock
    // KERNAL back if it came later. The screen is blanked first: the READY
    // still on it would otherwise pass for the new boot's, and keys typed
    // before it are lost.
    script(CLEAR_SCREEN);
    script(kernalGuard(kernal, basic));
    frame.contentWindow?.postMessage({ cmd: 'load', kernal_rom: kernal, ...(basic && { basic_rom: basic }), ...(roms.floppy && { floppy_rom: roms.floppy }) }, ORIGIN);
    script(KERNAL_IN);
    setTimeout(start, 4000); // in case the message never comes
  };
  let started = false;
  const start = () => {
    if (started || !frame.contentWindow) return;
    started = true;
    const load = { cmd: 'load' };
    if (file && !file.vdrive) Object.assign(load, { file_name: file.name, file: file.bytes });
    if (roms.kernal) Object.assign(load, { kernal_rom: roms.kernal, basic_rom: roms.basic, charset_rom: roms.charset });
    if (roms.floppy && !kernal) load.floppy_rom = roms.floppy; // else sent with the KERNAL
    frame.contentWindow.postMessage(load, ORIGIN);
    // these run inside vc64web via its scripting API
    script(PAD_LISTENER);
    frame.contentWindow.postMessage({ bbport: port }, ORIGIN);
    if (!file) {
      // (the C64 waits at READY)
    } else if (file.vdrive) {
      engineBytes().then((engine) => driveScripts(engine, file.bytes, file.boot || '*', file.others).forEach(script));
    } else if (/\.tap$/i.test(file.name)) {
      // insert past vc64web's tape dialog (without its reset), then LOAD from
      // device 1 (the Open ROMs' bare LOAD means the disk drive), press PLAY,
      // and RUN if READY comes back (a program that starts itself never does)
      script(`(async () => {
        wasm_set_warp(1);
        for (let i = 0; i < 100 && !$('#modal_file_slot').is(':visible'); i++) await new Promise((r) => setTimeout(r, 100));
        $('#auto_load').prop('checked', false);
        $('#auto_press_play').prop('checked', false);
        $('#auto_reset').prop('checked', false);
        // a native click (vc64web listens natively, which jQuery's click() misses),
        // repeated: the dialog ignores it while it is still fading in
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
      })();`);
    } else if (disk) {
      // The emulated 1541 loads at its real speed (minutes for a big game), so
      // warp while it works (vc64web's WARP_AUTO, off unless switched on), for
      // the first program only: a trackmo goes on loading while it plays, and
      // warping then would race its music.
      // Type once READY shows (right after a KERNAL swap the C64 is still
      // booting and the first keys are lost: "OAD") and the drive has had a
      // moment to start on the ROM just sent: a LOAD before that waits forever.
      script(`(async () => {
        wasm_set_warp(1);
        ${WAIT_READY}
        await new Promise((r) => setTimeout(r, 3000));
        const before = readies();
        wasm_auto_type('load"*",8,1:\\n');
        // RUN once the LOAD is over, that is when its READY shows. vc64web's
        // disk_loading_finished() can come before the drive has even started
        // (RUN typed during the LOAD is lost: Edge of Disgrace's one-block boot
        // file, Soiled Legacy). A program that starts itself shows no READY and
        // needs no RUN.
        while (readies() <= before) await new Promise((r) => setTimeout(r, 200));
        wasm_set_warp(0);
        wasm_auto_type('\\nrun:\\n');
      })();`);
    }
    frame.focus();
  };
  addEventListener('message', onMessage);
  frame.addEventListener('load', () => {
    // vc64web reports problems (a jammed CPU, say) with alert(), which would
    // freeze the frame and, the frame being breadbin's own page, breadbin too
    frame.contentWindow.alert = (text) => onAlert?.(String(text));
    clearInterval(poll);
    poll = setInterval(() => frame.contentWindow?.postMessage('poll_state', ORIGIN), 400);
  });

  return {
    frame,
    send: (m) => frame.contentWindow?.postMessage(m, ORIGIN),
    /** Has the first program gone in? (Until then reload() can't be used.) */
    get started() {
      return started;
    },
    /** Is a reload() between its reset and the new program being in memory (the memory not yet the program's)? */
    get loading() {
      return loading;
    },
    /**
     * Start another PRG in the running C64, without booting a new frame (the
     * Studio's Run, ~1.5 s instead of ~7): reset, wait for BASIC's READY,
     * copy the program into RAM at its load address, set BASIC's end-of-
     * program pointers and type RUN. The ROMs stay as they are (breadbin's
     * patched KERNAL included).
     */
    /**
     * Read the C64's memory: `ranges` is [[address, length], ...]; resolves to
     * one array of bytes per range (null if the emulator doesn't answer). The
     * Studio's Variables panel shows a running game's globals with it.
     */
    peek(ranges) {
      const id = ++peeks;
      return new Promise((resolve) => {
        peekWaiting.set(id, resolve);
        script(`parent.postMessage({ msg: 'breadbin_peek', id: ${id}, bytes: ${JSON.stringify(ranges)}.map(([a, n]) => Array.from({ length: n }, (_, i) => wasm_peek(a + i))) }, '*');`);
        setTimeout(() => peekWaiting.has(id) && (peekWaiting.delete(id), resolve(null)), 1000);
      });
    },
    /** Write `bytes` into the C64's memory at `addr`: the Studio changes a running game's variables with it. */
    poke(addr, bytes) {
      script(`${JSON.stringify([...bytes])}.forEach((b, i) => wasm_poke(${addr | 0} + i, b));`);
    },
    /** Run `code` (a script) in the emulator's page: to install helpers that call() then uses. */
    script,
    /**
     * Call `fn` (the name of an async function in the emulator's page, say
     * 'bbdbg.go') with `arg` (anything JSON can carry); resolves to what it
     * returns. Rejects with its error, or when it doesn't answer in `ms`.
     */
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
    reload(bytes) {
      loading = true;
      setTimeout(() => (loading = false), 10000); // whatever happens in there
      script(`(async () => {
        // the debugger lets go first: its breakpoints were the old program's
        if (window.bbdbg) await window.bbdbg.detach();
        const data = Uint8Array.fromBase64('${Uint8Array.from(bytes).toBase64()}');
        // blank the old screen first: its READY would pass for the new boot's
        for (let a = 0x400; a < 0x7e8; a++) wasm_poke(a, 0x20);
        wasm_reset();
        ${WAIT_READY}
        await new Promise((r) => setTimeout(r, 100));
        const at = data[0] | (data[1] << 8);
        for (let i = 2; i < data.length; i++) wasm_poke(at + i - 2, data[i]);
        const end = at + data.length - 2;
        for (const z of [0x2d, 0x2f, 0x31]) { wasm_poke(z, end & 255); wasm_poke(z + 1, end >> 8); } // VARTAB, ARYTAB, STREND
        wasm_auto_type('run\\n');
        parent.postMessage({ msg: 'breadbin_loaded' }, '*');
      })();`);
      frame.focus();
    },
    /** Halt the C64, or let it run on: at once, not by a message (a page on its way to the background may not get those). */
    pause(on) {
      try {
        frame.contentWindow?.[on ? 'wasm_halt' : 'wasm_run']?.();
      } catch {} // (emscripten's main loop throws to unwind; harmless)
    },
    stop() {
      clearInterval(poll);
      offGesture();
      removeEventListener('message', onMessage);
      frame.remove();
    },
  };
}
