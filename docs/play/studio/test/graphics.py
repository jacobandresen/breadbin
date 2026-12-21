#!/usr/bin/env python3
"""graphics.py - how far each C64 game's pictures are from Blip's, as numbers.

    python3 docs/play/studio/test/graphics.py [game ...]      (needs numpy and Pillow; Blip built: cargo build --release)

Both games are played and photographed ten times, Blip's dim pictures made as bright as a C64's. Four distances are taken between the two sets of pictures:

  colour   the colours and how much of each, wherever they are (CIELAB, sliced Wasserstein distance)
  layout   which colour is where, on a coarse 16 x 10 grid, averaged over the pictures (mean CIELAB distance)
  detail   how much fine drawing there is (Wasserstein distance of the local contrast, fine and coarse)
  fill     the share of the picture's 8 x 8 cells that have anything drawn in them

Each is put on a scale from 0 to 100. 0 is the best a C64 can show: Blip's own pictures, turned into the C64's 16 colours
with four to a cell of 4 x 8 wide pixels, two sets of Blip's pictures apart in time being that far apart too. 100 is a
black screen. More than 100 is worse than black. The score is the mean of the four: lower is nearer.

For each game the report says which colours are missing or too many, and where on the screen it differs most; the sheet
target/graphics/<game>.png shows Blip, the best a C64 could do, the C64 now, and where they differ (bright).
target/graphics/scores.json keeps the numbers, and the next run shows the change."""

import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
BLIP = Path(os.environ.get("BLIP", ROOT.parent / "blip")).resolve()
OUT = ROOT / "target/graphics"
GAMES = "bubbler bouncer rally serpent adder defender meteors kubo warlock raider rounds orbit brawler coast".split()
SHOTS, W, H = 10, 160, 200          # a C64 multicolour picture: 160 x 200 wide pixels
NAMES = ("black white red cyan purple green blue yellow orange brown pink darkgrey grey lightgreen lightblue "
         "lightgrey").split()
# the emulator's colours (crates/breadbin/src/machine.rs)
PALETTE = np.array([[int(c[i:i + 2], 16) for i in (0, 2, 4)] for c in
                    "000000 ffffff 68372b 70a4b2 6f3d86 588d43 352879 b8c76f 6f4f25 433900 9a6759 444444 6c6c6c 9ad284 "
                    "6c5eb5 959595".split()], float)


def lab(rgb):
    """sRGB 0..255 to CIELAB (D65)."""
    c = np.asarray(rgb, float) / 255
    c = np.where(c > 0.04045, ((c + 0.055) / 1.055) ** 2.4, c / 12.92)
    xyz = c @ np.array([[0.4124, 0.2126, 0.0193], [0.3576, 0.7152, 0.1192], [0.1805, 0.0722, 0.9505]]) / [0.9505, 1, 1.089]
    f = np.where(xyz > 0.008856, np.cbrt(xyz), 7.787 * xyz + 16 / 116)
    return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], -1)


PALETTE_LAB = lab(PALETTE)


def blip_pictures(game):
    """Blip plays itself; a picture every two seconds. They are kept until the game is built again."""
    made = BLIP / "target/release" / game
    if not made.exists():
        sys.exit(f"{made} is not there: build Blip (cargo build --release), or say where it is with BLIP=")
    kept = OUT / f"{game}.npy"
    if kept.exists() and kept.stat().st_mtime > made.stat().st_mtime:
        return np.load(kept).astype(float)
    with tempfile.TemporaryDirectory() as d:
        env = dict(os.environ, BLIP_SILENT="1", BLIP_BOT="1", BLIP_BOT_SEED="1", BLIP_BOT_MAXT=str(2 * SHOTS + 4),
                   BLIP_BOT_SHOTS=d, BLIP_BOT_SHOT_EVERY="2", BLIP_BOT_DRAW="1")
        subprocess.run(["xvfb-run", "-a", "-s", "-screen 0 1280x1024x24", str(made)], env=env,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=200, check=False)
        files = sorted(Path(d).glob("*.png"))[1:SHOTS + 1]
        if len(files) < SHOTS:
            sys.exit(f"{game}: Blip gave {len(files)} pictures of {SHOTS}")
        np.save(kept, np.stack([np.asarray(Image.open(f).convert("RGB").resize((W, H), Image.BOX)) for f in files]))
    return np.load(kept).astype(float)


def c64_pictures(game):
    raw = subprocess.run(["node", str(HERE / "shots.mjs"), game, str(SHOTS), "100"], stdout=subprocess.PIPE, check=True).stdout
    px = np.frombuffer(raw, np.uint8).reshape(SHOTS, 200, 320, 4)[..., 2::-1].astype(float)   # it is BGRA
    return (px[:, :, ::2] + px[:, :, 1::2]) / 2


def as_c64(pictures):
    """The pictures as a C64 could show them: a background colour for all, and in each cell the best three more."""
    out = np.empty_like(pictures)
    for n, p in enumerate(pictures):
        cells = lab(p).reshape(25, 8, 40, 4, 3).transpose(0, 2, 1, 3, 4).reshape(1000, 32, 3)
        off = ((cells[:, :, None] - PALETTE_LAB) ** 2).sum(-1)             # cell, pixel, colour
        back = np.bincount(off.argmin(-1).ravel(), minlength=16).argmax()
        best, chosen = off[:, :, back].copy(), np.full((1000, 32), back)
        for _ in range(3):
            add = np.minimum(best[:, :, None], off).sum(1).argmin(1)       # the colour that helps its cell most
            new = np.take_along_axis(off, add[:, None, None], 2)[:, :, 0]
            chosen = np.where(new < best, add[:, None], chosen)
            best = np.minimum(best, new)
        out[n] = PALETTE[chosen].reshape(25, 40, 8, 4, 3).transpose(0, 2, 1, 3, 4).reshape(H, W, 3)
    return out


def exposed(pictures):
    """Blip's pictures with their brightest parts made bright, 2.5 times at most: Blip draws its games as on a dim old
    television. The C64's are left alone: its sixteen colours are what they are."""
    return np.minimum(255, pictures * min(2.5, 255 / max(np.percentile(pictures.max(-1), 99.8), 1)))


def quantiles(v, n=256):
    return np.quantile(v, (np.arange(n) + 0.5) / n, axis=0)


WAYS = np.random.default_rng(64).normal(size=(48, 3))
WAYS /= np.linalg.norm(WAYS, axis=1, keepdims=True)


def shrink(a, down, across):
    n, h, w = a.shape[:3]
    return a.reshape(n, h // down, down, w // across, across, *a.shape[3:]).mean((2, 4))


def measures(pictures):
    """What the distances are taken between."""
    c = lab(pictures)
    light = c[..., 0]
    contrast = []
    for step in (1, 4):
        a = shrink(light, 2 * step, step)                                  # about square
        contrast.append(quantiles(np.hypot(np.diff(a, axis=1)[:, :, 1:], np.diff(a, axis=2)[:, 1:]).ravel()))
    cell = light.reshape(len(c), 25, 8, 40, 4)
    return {
        "colour": quantiles(c.reshape(-1, 3) @ WAYS.T),
        "layout": shrink(c, 20, 10).mean(0),
        "detail": np.stack(contrast),
        "fill": (cell.max((2, 4)) - cell.min((2, 4)) > 8).mean(),
    }


def distances(a, b):
    return np.array([np.abs(a["colour"] - b["colour"]).mean(), np.linalg.norm(a["layout"] - b["layout"], axis=-1).mean(),
                     np.abs(a["detail"] - b["detail"]).mean(), abs(a["fill"] - b["fill"])])


PARTS = ("colour", "layout", "detail", "fill")
LEAST = np.array([2.0, 2.0, 0.5, 0.05])   # a scale is never shorter than this: a black game would make noise of it


def score(blip, best, now):
    """The four parts, 0 to 100 and on."""
    black = measures(np.zeros((1, H, W, 3)))
    zero, hundred, is_ = distances(blip, best), distances(blip, black), distances(blip, now)
    return np.maximum(0, 100 * (is_ - zero) / np.maximum(hundred - zero, LEAST))


def shares(pictures):
    """How much of each C64 colour there is, in hundredths."""
    near = ((lab(pictures)[..., None, :] - PALETTE_LAB) ** 2).sum(-1).argmin(-1)
    return 100 * np.bincount(near.ravel(), minlength=16) / near.size


def advice(best, now, a, b):
    more = shares(best) - shares(now)
    order = np.argsort(more)
    lack = [f"{NAMES[i]} +{more[i]:.0f}%" for i in order[::-1][:3] if more[i] >= 2]
    much = [f"{NAMES[i]} {more[i]:.0f}%" for i in order[:2] if more[i] <= -2]
    off = np.linalg.norm(a["layout"] - b["layout"], axis=-1)
    r, c = np.unravel_index(off.argmax(), off.shape)
    where = ("top", "middle", "bottom")[r * 3 // off.shape[0]] + " " + ("left", "centre", "right")[c * 3 // off.shape[1]]
    return f"colours: {', '.join(lack + much) or 'fine'}; furthest off: {where}"


def sheet(game, blip, best, now, a, b):
    off = np.linalg.norm(a["layout"] - b["layout"], axis=-1)
    heat = np.repeat(np.clip(off * 4, 0, 255)[..., None], 3, -1)
    ks = (min(2, SHOTS - 1), min(7, SHOTS - 1))
    out = Image.new("RGB", (480 * 4 + 30, 300 * 2 + 10), (40, 40, 40))
    for row, k in enumerate(ks):
        per_frame = np.linalg.norm(shrink(lab(blip[k:k + 1]), 20, 10)[0] - shrink(lab(now[k:k + 1]), 20, 10)[0], axis=-1)
        fheat = np.repeat(np.clip(per_frame * 4, 0, 255)[..., None], 3, -1) if row else heat
        tiles = [Image.fromarray(p.astype(np.uint8)).resize((480, 300), Image.NEAREST) for p in (blip[k], best[k], now[k], fheat)]
        for i, t in enumerate(tiles):
            out.paste(t, (490 * i, 310 * row))
    out.save(OUT / f"{game}.png")


def main():
    games = sys.argv[1:] or GAMES
    OUT.mkdir(parents=True, exist_ok=True)
    kept = OUT / "scores.json"
    before = json.loads(kept.read_text()) if kept.exists() else {}
    after = dict(before)
    blips, nows = {}, {}
    rows = []
    for game in games:
        pics, mine = exposed(blip_pictures(game)), c64_pictures(game)
        best = as_c64(pics)
        a, z, b = measures(pics), measures(best), measures(mine)
        parts = score(a, z, b)
        blips[game], nows[game] = (a, z), b
        total = float(parts.mean())
        after[game] = {"score": round(total, 1), **{p: round(float(v), 1) for p, v in zip(PARTS, parts)}}
        rows.append((total, game, parts, a["fill"], b["fill"], advice(best, mine, a, b)))
        sheet(game, pics, best, mine, a, b)
    print(f"{'GAME':10}{'SCORE':>6}{'WAS':>6}   " + "".join(f"{p:>8}" for p in PARTS) + "   DRAWN (Blip/C64)")
    for total, game, parts, fa, fb, say in sorted(rows, key=lambda r: -r[0]):
        was = before.get(game, {}).get("score")
        print(f"{game:10}{total:6.0f}{'' if was is None else format(was, '.0f'):>6}   " + "".join(f"{v:8.0f}" for v in parts)
              + f"   {100 * fa:3.0f}% / {100 * fb:.0f}%   {say}")
    print(f"{'mean':10}{np.mean([r[0] for r in rows]):6.0f}")
    if len(games) > 3:
        # Is the measure any good? Each C64 game should be nearer its own Blip game than the others.
        black = measures(np.zeros((1, H, W, 3)))
        scale = np.mean([distances(a, black) for a, _ in blips.values()], axis=0)
        hit = sum(min(games, key=lambda g: (distances(blips[g][0], nows[mine]) / scale).mean()) == mine for mine in games)
        print(f"check: {hit} of {len(games)} C64 games are nearest their own Blip game")
    kept.write_text(json.dumps(after, indent=1))


if __name__ == "__main__":
    main()
