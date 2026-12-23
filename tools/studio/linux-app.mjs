// linux-app - puts a game among your Linux desktop's applications, its card as
// the icon (or takes it out again). Nothing outside your home is touched.
//
//   node tools/studio/linux-app.mjs <game> [remove]     (make install-<game>, uninstall-<game>)
//
// Writes breadbin-<game>.desktop and breadbin-<game>.png (192x192) under
// ~/.local/share (XDG_DATA_HOME). The entry starts examples/<game>/game-linux
// where it is, so keep this folder.

import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { CARD_PATH, cardOf, cardPng } from '../../docs/play/studio/assets/card.js';

const [game, remove] = process.argv.slice(2);
const dir = path.join(path.dirname(fileURLToPath(import.meta.url)), '../../docs/play/studio/examples', game || '');
if (!game || !fs.existsSync(path.join(dir, 'project.json'))) throw new Error('which game? node tools/studio/linux-app.mjs <game> [remove]');
const data = process.env.XDG_DATA_HOME || path.join(os.homedir(), '.local/share');
const entry = path.join(data, 'applications', `breadbin-${game}.desktop`);
const icon = path.join(data, 'icons/hicolor/192x192/apps', `breadbin-${game}.png`);
if (remove) {
  for (const f of [entry, icon]) fs.rmSync(f, { force: true });
  console.log(`removed ${entry} and its icon`);
} else {
  const { name, about } = JSON.parse(fs.readFileSync(path.join(dir, 'project.json'), 'utf8'));
  for (const f of [entry, icon]) fs.mkdirSync(path.dirname(f), { recursive: true });
  const rows = await cardOf({ [CARD_PATH]: fs.existsSync(path.join(dir, CARD_PATH)) && fs.readFileSync(path.join(dir, CARD_PATH)) }, name);
  // (three times as large, so a desktop has no small picture to blur)
  fs.writeFileSync(icon, cardPng(rows.flatMap((r) => Array(3).fill([...r].map((v) => v.repeat(3)).join('')))));
  // (StartupWMClass: what bb_linux.c calls its window's class, so the taskbar shows the same icon)
  fs.writeFileSync(entry, `[Desktop Entry]\nType=Application\nName=${name}\nComment=${about.replace(/\.\.$/, '.')}\nExec="${path.join(dir, 'game-linux')}"\nIcon=breadbin-${game}\nStartupWMClass=breadbin-${game}\nCategories=Game;ArcadeGame;\n`);
  console.log(`${name} is among your applications (${entry})`);
}
