// vscode-bridge - the Studio's end of the wire to VS Code for the Web (the
// breadbin extension, tools/vscode-ext/extension.js, has the other end and
// the messages). VS Code shows the Studio's project as the folder breadbin:/
// and asks here for its files; Run, Build and Stop there are the Studio's;
// a build's problems go back to show as squiggles.
//
// Files are text (strings) in the Studio and bytes on the wire: VS Code's
// file system speaks Uint8Array.

const CHANNEL = 'breadbin-studio';
const enc = new TextEncoder();
const dec = new TextDecoder();

/** `files`' folders and files right under `dir` ('' for the top). */
function list(files, dir) {
  const pre = dir ? `${dir}/` : '';
  const out = new Map();
  for (const p of Object.keys(files)) {
    if (!p.startsWith(pre)) continue;
    const [name, ...rest] = p.slice(pre.length).split('/');
    out.set(name, out.get(name) || rest.length > 0);
  }
  return [...out].map(([name, dir]) => ({ name, dir }));
}

const isDir = (files, path) => !path || Object.keys(files).some((p) => p.startsWith(`${path}/`));
const bytes = (v) => (v instanceof Uint8Array ? v : enc.encode(String(v ?? '')));

const notFound = () => Object.assign(new Error('no such file'), { code: 'FileNotFound' });

/** What VS Code may ask of `studio`, by message type; `state.fromVscode` is set while its own write goes in. */
function handlers(studio, state) {
  return {
    stat({ path }) {
      if (path in studio.files) return { dir: false, size: bytes(studio.files[path]).length };
      if (isDir(studio.files, path)) return { dir: true };
      throw notFound();
    },
    list({ path }) {
      if (!isDir(studio.files, path)) throw notFound();
      return list(studio.files, path);
    },
    read({ path }) {
      if (!(path in studio.files)) throw notFound();
      return bytes(studio.files[path]);
    },
    write({ path, data }) {
      const text = dec.decode(data);
      if (studio.files[path] === text) return true;
      state.fromVscode = true;
      try {
        studio.applyFiles({ [path]: text });
      } finally {
        state.fromVscode = false;
      }
      return true;
    },
    mkdir() {
      return true; // (a folder is there once a file is in it)
    },
    delete({ path }) {
      const gone = Object.keys(studio.files).filter((p) => p === path || p.startsWith(`${path}/`));
      if (!gone.length) throw notFound();
      for (const p of gone) delete studio.files[p], studio.code.forget(p);
      studio.queueSave(Object.fromEntries(gone.map((p) => [p, null])));
      return true;
    },
    rename({ path, to }) {
      const moving = Object.keys(studio.files).filter((p) => p === path || p.startsWith(`${path}/`));
      if (!moving.length) throw notFound();
      const changed = {};
      for (const p of moving) {
        const q = to + p.slice(path.length);
        studio.files[q] = studio.files[p];
        delete studio.files[p];
        studio.code.forget(p);
        changed[p] = null;
        changed[q] = studio.files[q];
      }
      studio.queueSave(changed);
      return true;
    },
    async build() {
      return (await studio.build()).ok;
    },
    async run() {
      await studio.run();
      return true;
    },
    stop() {
      studio.stop();
      return true;
    },
    /** The file the Studio has open (and the line to show), for the editor's start. */
    current() {
      return state.open;
    },
    /** The breakpoints: the Studio's ({ path: [lines] }, for the editor's start), or the editor's, set in its margin. */
    breakpoints({ files }) {
      if (files) studio.setBreakpoints(files);
      return Object.fromEntries([...studio.breaks].map(([p, l]) => [p, [...l]]));
    },
  };
}

/** Connect `studio` (studio.js) to VS Code; returns what tells VS Code of the Studio's own changes. */
export function startBridge(studio) {
  const bc = new BroadcastChannel(CHANNEL);
  const state = { fromVscode: false, open: null }; // (VS Code's own writes aren't told back to it)
  const send = (m) => bc.postMessage(m);
  const answer = handlers(studio, state);

  bc.onmessage = async ({ data: m }) => {
    if (!m?.id || !answer[m.type]) return;
    try {
      send({ re: m.id, ok: true, result: await answer[m.type](m) });
    } catch (e) {
      send({ re: m.id, ok: false, error: e.message, code: e.code });
    }
  };

  return {
    /** The Studio changed `paths` itself (its editors, a build's gen/): VS Code reads them again. */
    changed(paths) {
      if (!state.fromVscode && paths.length) send({ event: 'changed', paths });
    },
    /** A build's problems, for VS Code's squiggles. */
    diagnostics(diags) {
      const files = {};
      for (const d of diags || []) if (d.file) (files[d.file] ||= []).push({ line: d.line, col: d.col, severity: d.severity, message: d.message });
      send({ event: 'diagnostics', files });
    },
    /** The Studio wants `path` shown, at `line` (1-based; 0: wherever it was): a problem, a stop, the Tune menu. */
    open(path, line = 0) {
      state.open = { path, line };
      send({ event: 'open', path, line });
    },
    status(text) {
      send({ event: 'status', text });
    },
    /** A snippet (the cheat sheet's call: `name($0)`) into the code at the cursor. */
    insert(snippet) {
      send({ event: 'insert', snippet });
    },
  };
}
