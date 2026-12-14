// boot - start VS Code for the Web (vscode/, the upstream build) the breadbin
// way: the Studio's project (the breadbin:/ folder the extension serves) open,
// the breadbin extension (ext/) built in, nothing fetched from Microsoft, and
// breadbin's name on it. Everything here is VS Code's own embedding API
// (IWorkbenchConstructionOptions): VS Code itself is not changed.

import { create, URI } from './vscode/out/vs/workbench/workbench.web.main.internal.js';

const here = (path) => URI.parse(new URL(path, location.href).href);
const folderUri = URI.from({ scheme: 'breadbin', path: '/' });

// the keyboard: Danish unless you pick another (F1, Change Keyboard Layout; every other layout is
// still there, and autodetect). Windows had Danish built in; breadbin's VS Code branch adds it for
// Linux and macOS (keyboardLayouts/dk.linux.ts, dk.darwin.ts), under these names
const ua = navigator.userAgent;
const DANISH = /Windows/.test(ua) ? '00000406' : /Mac/.test(ua) ? 'com.apple.keylayout.Danish' : 'dk';

create(document.body, {
  workspaceProvider: {
    workspace: { folderUri },
    trusted: true,
    open: async () => false, // (one project: the Studio's)
  },
  additionalBuiltinExtensions: [here('ext')],
  productConfiguration: {
    nameShort: 'breadbin Studio',
    nameLong: 'breadbin Studio',
    applicationName: 'breadbin-studio',
    dataFolderName: '.breadbin-studio',
    enableTelemetry: false,
    // no Marketplace: everything runs from breadbin's own files
    extensionsGallery: undefined,
  },
  // what the breadbin extension's configurationDefaults can't reach before it loads
  configurationDefaults: {
    'workbench.colorTheme': 'breadbin Classic',
    'workbench.startupEditor': 'none',
    'workbench.activityBar.location': 'top',
    // no menu: its Help names the upstream editor; the Studio has Run, F1 has the rest
    'window.menuBarVisibility': 'hidden',
    'security.workspace.trust.enabled': false,
    'telemetry.telemetryLevel': 'off',
    'update.mode': 'none',
    'extensions.autoCheckUpdates': false,
    'keyboard.layout': DANISH,
    'chat.disableAIFeatures': true,
    'chat.commandCenter.enabled': false,
    'workbench.welcomePage.walkthroughs.openOnInstall': false,
    'window.commandCenter': false,
    'debug.allowBreakpointsEverywhere': true, // (the margin's breakpoints are the Studio's debugger's: extension.js)
  },
});
