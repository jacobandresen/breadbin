// Pixels assets - bitmap mode tour with a UFO sprite.
import { newTileset, blankRoom, EMPTY, mc, paint } from '../_lib.mjs';

export function pixelsAssets() {
  const ufo = paint((x, y) => {
    const dome = Math.hypot(x - 12, (y - 8) * 1.3);
    if (dome < 5 && y < 9) return Math.hypot(x - 10, y - 5) < 1.6 ? '3' : '2';
    const body = Math.hypot((x - 12) / 11, (y - 11) / 3.2);
    if (body < 1) return y < 10 ? '1' : Math.floor(x / 4) % 2 ? '3' : '1';
    if (body < 1.15) return '2';
    return '.';
  }, true);
  const tiles = newTileset();
  const map = { legend: { ' ': 32 }, rooms: [] };
  map.rooms.push(blankRoom(map, 'start'));
  return {
    sprites: { mc1: 0, mc2: 1, sprites: [mc('ufo', 4, ufo)] },
    tiles,
    map,
    music: {
      instruments: [{ name: 'ping', wave: 'tri', a: 0, d: 6, s: 0, r: 5, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false }],
      patterns: [{ name: 'ping', speed: 1, steps: ['C-6 0 ...', EMPTY, EMPTY, '=== . ...', EMPTY, EMPTY] }],
      songs: [],
    },
  };
}
