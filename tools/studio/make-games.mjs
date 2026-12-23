// make-games - the Games tab's programs: each of the 14 games built from its
// source as it is in this repository, with the Studio's own compiler (cc65 in
// WebAssembly), to game.prg beside it (docs/play/studio/examples/<id>/), where a
// native build puts it too. They are not in git: `make games` and every deploy
// (pages.yml) make them, so the Games tab always plays the game as it came: what a
// visitor changes in the Studio stays in their browser.
//
//   node tools/studio/make-games.mjs

import fs from 'node:fs';
import { EXAMPLES, exampleFiles } from '../../docs/play/studio/examples.js';
import { generate } from '../../docs/play/studio/codegen.js';
import { Toolchain } from '../../docs/play/studio/toolchain.js';

const tools = await Toolchain.load();
for (const game of EXAMPLES.filter((e) => e.group === 'blip')) {
  const files = await exampleFiles(game);
  const { ok, prg, diagnostics } = await tools.build({ ...files, ...(await generate(files)) });
  if (!ok) throw new Error(`${game.id}: ${diagnostics.map((d) => `${d.file}:${d.line}: ${d.message}`).join('\n')}`);
  fs.writeFileSync(new URL(`../../docs/play/studio/examples/${game.id}/game.prg`, import.meta.url), prg);
  console.log(`${game.id}/game.prg: ${prg.length} bytes`);
}
