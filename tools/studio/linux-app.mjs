// linux-app - puts a game among your desktop's applications (macOS ~/Applications
// .app bundle or Linux XDG .desktop entry), its card as the icon (or takes it
// out again). Nothing outside your home is touched.
//
//   node tools/studio/linux-app.mjs <game> [remove]     (make install-<game>, uninstall-<game>)

import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { deflateSync } from 'node:zlib';
import { CARD_PATH, cardOf, cardPng } from '../../docs/play/studio/assets/card.js';
import { rgb } from '../../docs/play/studio/assets/palette.js';

const [game, remove] = process.argv.slice(2);
const dir = path.join(path.dirname(fileURLToPath(import.meta.url)), '../../docs/play/studio/examples', game || '');
if (!game || !fs.existsSync(path.join(dir, 'project.json'))) throw new Error('which game? node tools/studio/linux-app.mjs <game> [remove]');

const scaleRows = (rows, size) => Array.from({ length: size }, (_, y) => {
  const row = rows[Math.floor((y * rows.length) / size)];
  return Array.from({ length: size }, (__, x) => row[Math.floor((x * row.length) / size)]).join('');
});

const xmlEsc = (s) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');

function pngChunk(tag, data) {
  const body = Buffer.concat([Buffer.from(tag), data]);
  let c = 0xffffffff;
  for (const b of body) {
    c ^= b;
    for (let k = 0; k < 8; k++) c = (c >>> 1) ^ (c & 1 ? 0xedb88320 : 0);
  }
  const head = Buffer.alloc(4);
  const crc = Buffer.alloc(4);
  head.writeUInt32BE(data.length, 0);
  crc.writeUInt32BE((c ^ 0xffffffff) >>> 0, 0);
  return Buffer.concat([head, body, crc]);
}

function rgbaPng(rows) {
  const pal = Array.from({ length: 16 }, (_, c) => rgb(c));
  const h = rows.length;
  const w = rows[0].length;
  const raw = Buffer.alloc(h * (1 + w * 4));
  for (let y = 0; y < h; y++) {
    const off = y * (1 + w * 4);
    raw[off] = 0;
    for (let x = 0; x < w; x++) {
      const ch = rows[y][x];
      if (ch === '.') continue;
      const [r, g, b] = pal[parseInt(ch, 16)];
      const p = off + 1 + x * 4;
      raw[p] = r; raw[p + 1] = g; raw[p + 2] = b; raw[p + 3] = 255;
    }
  }
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(w, 0);
  ihdr.writeUInt32BE(h, 4);
  ihdr[8] = 8; ihdr[9] = 6;
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), pngChunk('IHDR', ihdr), pngChunk('IDAT', deflateSync(raw)), pngChunk('IEND', Buffer.alloc(0))]);
}

function writeIcns(rows, dest) {
  const entries = [
    ['icp4', 16], ['icp5', 32], ['ic07', 128], ['ic08', 256],
    ['ic09', 512], ['ic10', 1024], ['ic11', 32], ['ic12', 64], ['ic13', 256], ['ic14', 512],
  ].map(([tag, sz]) => {
    const png = rgbaPng(scaleRows(rows, sz));
    const head = Buffer.alloc(8);
    head.write(tag, 0, 'ascii');
    head.writeUInt32BE(8 + png.length, 4);
    return Buffer.concat([head, png]);
  });
  const total = 8 + entries.reduce((n, b) => n + b.length, 0);
  const head = Buffer.alloc(8);
  head.write('icns', 0, 'ascii');
  head.writeUInt32BE(total, 4);
  fs.writeFileSync(dest, Buffer.concat([head, ...entries]));
}

function plist(name, id) {
  return `<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>CFBundleName</key><string>${xmlEsc(name)}</string>
  <key>CFBundleDisplayName</key><string>${xmlEsc(name)}</string>
  <key>CFBundleIdentifier</key><string>dev.breadbin.${xmlEsc(id)}</string>
  <key>CFBundleVersion</key><string>1.0</string>
  <key>CFBundleExecutable</key><string>${xmlEsc(id)}</string>
  <key>CFBundleIconFile</key><string>icon.icns</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>NSHighResolutionCapable</key><true/>
</dict></plist>\n`;
}

async function installMac(name, rows) {
  const app = path.join(os.homedir(), 'Applications', `${name}.app`);
  if (remove) {
    fs.rmSync(app, { recursive: true, force: true });
    return console.log(`removed ${app}`);
  }
  const bin = fs.existsSync(path.join(dir, 'game-mac')) ? path.join(dir, 'game-mac') : path.join(dir, 'game-linux');
  if (!fs.existsSync(bin)) throw new Error(`missing native binary in ${dir}; run make mac-${game} first`);
  const macos = path.join(app, 'Contents/MacOS');
  const res = path.join(app, 'Contents/Resources');
  fs.mkdirSync(macos, { recursive: true });
  fs.mkdirSync(res, { recursive: true });
  fs.copyFileSync(bin, path.join(macos, game));
  fs.chmodSync(path.join(macos, game), 0o755);
  fs.writeFileSync(path.join(app, 'Contents/Info.plist'), plist(name, game));
  writeIcns(rows, path.join(res, 'icon.icns'));
  console.log(`${name} is among your applications (${app})`);
}

async function installLinux(name, about, rows) {
  const data = process.env.XDG_DATA_HOME || path.join(os.homedir(), '.local/share');
  const entry = path.join(data, 'applications', `breadbin-${game}.desktop`);
  const icon = path.join(data, 'icons/hicolor/192x192/apps', `breadbin-${game}.png`);
  if (remove) {
    for (const f of [entry, icon]) fs.rmSync(f, { force: true });
    return console.log(`removed ${entry} and its icon`);
  }
  for (const f of [entry, icon]) fs.mkdirSync(path.dirname(f), { recursive: true });
  // (three times as large, so a desktop has no small picture to blur)
  fs.writeFileSync(icon, cardPng(scaleRows(rows, 192)));
  // (StartupWMClass: what bb_linux.c calls its window's class, so the taskbar shows the same icon)
  fs.writeFileSync(entry, `[Desktop Entry]\nType=Application\nName=${name}\nComment=${about.replace(/\.\.$/, '.')}\nExec="${path.join(dir, 'game-linux')}"\nIcon=breadbin-${game}\nStartupWMClass=breadbin-${game}\nCategories=Game;ArcadeGame;\n`);
  console.log(`${name} is among your applications (${entry})`);
}

const { name, about } = JSON.parse(fs.readFileSync(path.join(dir, 'project.json'), 'utf8'));
const rows = remove ? null : await cardOf({ [CARD_PATH]: fs.existsSync(path.join(dir, CARD_PATH)) && fs.readFileSync(path.join(dir, CARD_PATH)) }, name);
if (process.platform === 'darwin') await installMac(name, rows);
else await installLinux(name, about, rows);
