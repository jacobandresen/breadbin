// The C64 games as blip-spec's players play them: the real game, compiled for this computer (play.c).
//
//   node <blip-spec>/tools/spec.mjs fun --games docs/play/studio/test/players.mjs [game ...]

import { execFileSync } from 'node:child_process';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const STUDIO = fileURLToPath(new URL('..', import.meta.url));

/** How to start the game `name` (see blip-spec's lib/pipe.mjs). */
export default function start(name) {
  execFileSync('make', ['-s', '-C', STUDIO, `players-${name}`], { stdio: 'inherit' });
  return { command: [path.resolve(STUDIO, '../../../target/specs', `${name}-play`)], step: 0.24 };
}
