"""Paints the ten style sheets: every sheet is one 240x240 clock screen of real-size sprites on the new grass.   python3 sheets.py outdir"""
import os
import re
import sys
from concurrent.futures import ProcessPoolExecutor
from PIL import Image
from r3 import render, quant13, h2
from art_base import GLASS, SHADOW
from styles import STYLES, SIZE

# where each thing stands on the sheet: top left pixel of its footprint
PLACE = [("manor", 8, 34), ("cottage", 72, 48), ("shrine", 136, 48), ("granary", 192, 46),
         ("hut", 8, 112), ("infirmary", 56, 112), ("lumber", 104, 112), ("treeprop", 148, 124), ("treeprop", 164, 112), ("well", 188, 120), ("tent", 214, 120),
         ("fence", 10, 168), ("fence", 42, 168), ("lamp", 84, 164), ("stack", 100, 162), ("tent", 126, 160), ("well", 152, 160), ("lamp", 178, 164), ("treeprop", 196, 160), ("treeprop", 216, 162)]
CROP = 188
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "art"))


def grass():
    src = open(os.path.join(HERE, "..", "..", "lib", "gamecore", "src", "gfx2_art.h")).read()
    v = [int(q) for q in re.search(r"G2_GRASS\[\d+\] GC_ROM_ATTR = \{([^}]*)\}", src).group(1).split(",")]
    r = [int(q) for q in re.search(r"G2_RAMP\[\d+\] GC_ROM_ATTR = \{([^}]*)\}", src).group(1).split(",")]
    col = lambda c: ((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31)
    at = lambda x, y: (v[(y & 63) * 32 + ((x & 63) >> 1)] >> (0 if x & 1 else 4)) & 15
    return at, [col(c) for c in r[2 * 8:3 * 8]], [col(c) for c in r[6 * 8:7 * 8]]


def dark(c):
    return tuple(int(q * .62) for q in c)


def one(a):
    n, kind = a
    s = STYLES[n]; m = s.make(kind); W, H = SIZE.get(kind, (16, 16))
    return n, kind, quant13(render(m, W + 28, H + 76, 10, 66, **s.opts))


def sheet(n, art, at, G, D):
    im = Image.new("RGB", (240, CROP)); p = im.load()
    solid = [(x, y, *SIZE.get(k, (16, 16))) for k, x, y in PLACE if k not in ("treeprop", "fence", "lamp", "stack")]
    for y in range(CROP):
        for x in range(240):
            q = at(x, y); p[x, y] = G[q]
            for (a, b, w, h) in solid:                      # worn earth round the walls, as in the game
                dx, dy = max(a + 2 - x, 0, x - a - w + 2), max(b + h * .3 - y, 0, y - b - h + 1)
                if dx * dx + dy * dy < 10 + 9 * float(h2(x // 2, y // 2)):
                    p[x, y] = D[max(2, min(5, q))]
    for kind, X, Y in sorted(PLACE, key=lambda t: t[2] + SIZE.get(t[0], (16, 16))[1]):
        for j, row in enumerate(art[kind]):
            for i, q in enumerate(row):
                x, y = X + i - 10, Y + j - 66
                if q is None or not (0 <= x < 240 and 0 <= y < CROP):
                    continue
                p[x, y] = dark(p[x, y]) if q == SHADOW else (((46, 70, 112) if (i + j) % 4 else (92, 130, 170)) if q == GLASS else q)
    return im


if __name__ == "__main__":
    out = sys.argv[1]; os.makedirs(out, exist_ok=True)
    kinds = sorted({k for k, _, _ in PLACE})
    art = {}
    with ProcessPoolExecutor() as ex:
        for n, k, px in ex.map(one, [(n, k) for n in range(len(STYLES)) for k in kinds]):
            art.setdefault(n, {})[k] = px
    at, G, D = grass()
    for n in range(len(STYLES)):
        sheet(n, art[n], at, G, D).save(os.path.join(out, f"style-{n + 1:02d}.png"))
