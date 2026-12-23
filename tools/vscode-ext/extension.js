// breadbin - the Studio's side of VS Code for the Web, as a web extension
// (it runs in VS Code's extension host, a worker on breadbin's own origin).
//
// VS Code sits inside breadbin's Studio tab; the Studio there (docs/play/studio)
// keeps the project, builds it and runs it on the C64. This extension is the
// wire between them, over a BroadcastChannel both ends open by name:
//
// - files: the Studio's current project shows as the folder breadbin:/ (a
//   FileSystemProvider asking the Studio for each read, write, list, rename,
//   delete); the Studio says 'changed' when a file changes on its side, so an
//   edit in its sprite editor shows up here at once.
// - Run, Build, Stop (Ctrl+Enter, the ▶ in the editor's title): the Studio
//   builds with its own cc65 or ACME and runs the program on its C64.
// - problems: the Studio sends a build's errors and warnings back; they show
//   as squiggles and in the Problems panel.
//
// The messages, Studio side in docs/play/studio/vscode-bridge.js:
//   request  { id, type: 'stat'|'list'|'read'|'write'|'delete'|'rename'|'mkdir'|'run'|'build'|'stop', path?, to?, data? }
//   reply    { re: id, ok: true, result } or { re: id, ok: false, error, code? }  (code 'FileNotFound' etc.)
//   event    { event: 'changed', paths: [...] } | { event: 'diagnostics', files: { path: [{ line, col, endLine?, endCol?, severity, message }] } }
//            | { event: 'status', text } | { event: 'open', path, line }  (show the file, at the line if not 0)
//            | { event: 'insert', snippet }  (into the code at the cursor, a snippet: $0 is where the cursor ends)
//   request 'current' answers the open file ({ path, line } or null), shown once the editor starts
//   request 'breakpoints' { files? } sets the Studio's breakpoints ({ path: [lines] }) if given, and answers them
// (lines and columns 1-based, as the Studio's compilers give them)

const vscode = require('vscode');

const CHANNEL = 'breadbin-studio';
const SCHEME = 'breadbin';
const TIMEOUT = 15000;

/** The wire to the Studio: requests with replies, and the Studio's events. */
class Studio {
  constructor() {
    this.bc = new BroadcastChannel(CHANNEL);
    this.next = 1;
    this.waiting = new Map();
    this.listeners = new Set();
    this.bc.onmessage = ({ data }) => {
      if (!data || typeof data !== 'object') return;
      if (data.re && this.waiting.has(data.re)) {
        const { resolve, reject, timer } = this.waiting.get(data.re);
        clearTimeout(timer);
        this.waiting.delete(data.re);
        return data.ok ? resolve(data.result) : reject(Object.assign(new Error(data.error || 'the Studio said no'), { code: data.code }));
      }
      if (data.event) for (const f of this.listeners) f(data);
    };
  }

  request(type, fields = {}) {
    const id = `vscode-${this.next++}`;
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        this.waiting.delete(id);
        reject(new Error("breadbin's Studio didn't answer: is the Studio tab open?"));
      }, TIMEOUT);
      this.waiting.set(id, { resolve, reject, timer });
      this.bc.postMessage({ id, type, ...fields });
    });
  }

  on(f) {
    this.listeners.add(f);
    return { dispose: () => this.listeners.delete(f) };
  }
}

/** A path in the project ('src/main.c') from a breadbin:/ URI, and back. */
const rel = (uri) => uri.path.replace(/^\/+/, '');
const uriOf = (path) => vscode.Uri.from({ scheme: SCHEME, path: `/${path}` });

/** The Studio's error as the one VS Code expects. */
function fsError(e, uri) {
  const make = vscode.FileSystemError[e.code];
  return typeof make === 'function' ? make(uri) : e;
}

/** The project's files, as the Studio keeps them. */
class ProjectFS {
  constructor(studio) {
    this.studio = studio;
    this.emitter = new vscode.EventEmitter();
    this.onDidChangeFile = this.emitter.event;
    studio.on((m) => {
      if (m.event === 'changed') this.emitter.fire(m.paths.map((p) => ({ type: vscode.FileChangeType.Changed, uri: uriOf(p) })));
    });
  }

  watch() {
    return { dispose() {} }; // (the Studio says what changes, whatever is watched)
  }

  async call(type, uri, fields) {
    try {
      return await this.studio.request(type, { path: rel(uri), ...fields });
    } catch (e) {
      throw fsError(e, uri);
    }
  }

  async stat(uri) {
    const s = await this.call('stat', uri);
    return { type: s.dir ? vscode.FileType.Directory : vscode.FileType.File, ctime: 0, mtime: s.mtime || 0, size: s.size || 0 };
  }

  async readDirectory(uri) {
    const entries = await this.call('list', uri);
    return entries.map((e) => [e.name, e.dir ? vscode.FileType.Directory : vscode.FileType.File]);
  }

  async readFile(uri) {
    return new Uint8Array(await this.call('read', uri));
  }

  async writeFile(uri, content) {
    await this.call('write', uri, { data: content });
  }

  async createDirectory(uri) {
    await this.call('mkdir', uri);
  }

  async delete(uri) {
    await this.call('delete', uri);
  }

  async rename(from, to) {
    await this.call('rename', from, { to: rel(to) });
  }
}

const SEVERITY = { error: vscode.DiagnosticSeverity.Error, warning: vscode.DiagnosticSeverity.Warning, info: vscode.DiagnosticSeverity.Information };

function activate(context) {
  const studio = new Studio();
  context.subscriptions.push(vscode.workspace.registerFileSystemProvider(SCHEME, new ProjectFS(studio), { isCaseSensitive: true }));

  // a build's problems, as squiggles and in the Problems panel
  const problems = vscode.languages.createDiagnosticCollection('breadbin');
  context.subscriptions.push(problems, studio.on((m) => {
    if (m.event !== 'diagnostics') return;
    problems.clear();
    for (const [path, list] of Object.entries(m.files || {})) {
      problems.set(uriOf(path), list.map((d) => {
        const range = new vscode.Range(Math.max(0, d.line - 1), Math.max(0, (d.col || 1) - 1), Math.max(0, (d.endLine || d.line) - 1), Math.max(0, (d.endCol || d.col || 1) - 1 + (d.endCol ? 0 : 1)));
        const diag = new vscode.Diagnostic(range, d.message, SEVERITY[d.severity] ?? vscode.DiagnosticSeverity.Error);
        diag.source = 'breadbin';
        return diag;
      }));
    }
  }));

  // what the Studio is doing (building, running, stopped), in the status bar
  const status = vscode.window.createStatusBarItem(vscode.StatusBarAlignment.Left, 100);
  status.command = 'breadbin.run';
  status.text = '$(play) Run on Breadbin';
  status.show();
  context.subscriptions.push(status, studio.on((m) => {
    if (m.event === 'status') status.text = `$(play) ${m.text}`;
  }));

  // the Studio's "go there" (a problem clicked, the CPU stopped, the Tune menu), and its open file at the start
  const show = async (at) => {
    if (!at?.path) return;
    const options = { preview: false, preserveFocus: true };
    if (at.line > 0) options.selection = new vscode.Range(at.line - 1, 0, at.line - 1, 0);
    try {
      await vscode.window.showTextDocument(uriOf(at.path), options);
    } catch {
      // (a file gone meanwhile)
    }
  };
  // the cheat sheet's call, at the cursor of the code last shown
  const insert = async (snippet) => {
    const editor = vscode.window.activeTextEditor || vscode.window.visibleTextEditors[0];
    if (!editor) return;
    await vscode.window.showTextDocument(editor.document, editor.viewColumn);
    await editor.insertSnippet(new vscode.SnippetString(snippet));
  };
  context.subscriptions.push(studio.on((m) => {
    if (m.event === 'open') show(m);
    if (m.event === 'insert') insert(m.snippet);
  }));
  studio.request('current').then(show, () => {});

  // breakpoints: the margin's (F9, a click left of a line number) are the Studio's, and the Studio's show in the margin
  const pathOf = (uri) => (uri.scheme === SCHEME ? uri.path.replace(/^\//, '') : null);
  let syncing = false;
  const sendBreakpoints = () => {
    if (syncing) return;
    const files = {};
    for (const b of vscode.debug.breakpoints) {
      const path = b instanceof vscode.SourceBreakpoint && b.enabled ? pathOf(b.location.uri) : null;
      if (path) (files[path] ||= []).push(b.location.range.start.line + 1);
    }
    studio.request('breakpoints', { files }).catch(() => {});
  };
  context.subscriptions.push(vscode.debug.onDidChangeBreakpoints(sendBreakpoints));
  studio.request('breakpoints', {}).then((files) => {
    const add = Object.entries(files || {}).flatMap(([path, lines]) => lines.map((l) => new vscode.SourceBreakpoint(new vscode.Location(uriOf(path), new vscode.Position(l - 1, 0)))));
    syncing = true;
    if (add.length) vscode.debug.addBreakpoints(add);
    syncing = false;
  }, () => {});

  const command = (type) => async () => {
    await vscode.workspace.saveAll(false); // (what runs is what you see)
    try {
      await studio.request(type);
    } catch (e) {
      vscode.window.showErrorMessage(e.message);
    }
  };
  context.subscriptions.push(
    vscode.commands.registerCommand('breadbin.run', command('run')),
    vscode.commands.registerCommand('breadbin.build', command('build')),
    vscode.commands.registerCommand('breadbin.stop', command('stop')),
  );
}

function deactivate() {}

module.exports = { activate, deactivate };
