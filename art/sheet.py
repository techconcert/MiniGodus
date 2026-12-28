"""Draws every sprite of gfx2_art.h, as the clock has it, on one picture.   python3 art/sheet.py out.png [snow]"""
import os
import re
import sys
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
s = open(os.path.join(HERE, "..", "lib", "gamecore", "src", "gfx2_art.h")).read()
arr = lambda n: [int(v) for v in re.search(n + r"\[\d+\] GC_ROM_ATTR = \{([^}]*)\}", s)[1].split(",")]
data, pal = arr("G2_DATA"), arr("G2_PAL")
names = re.search(r"enum \{ (G2_TENT.*?), G2_SPR_COUNT", s)[1].split(", ")
recs = [tuple(map(int, r)) for r in re.findall(r"\{(\d+),(\d+),(-?\d+),(-?\d+),(\d+),(\d+)\}", s)]
snow = len(sys.argv) > 2
BG = (98, 158, 74)
im = Image.new("RGB", (400, 420), BG)
x = y = rh = 0
for i, (w, h, ox, oy, p, off) in enumerate(recs):
    if x + w * 2 > im.width:
        x, y, rh = 0, y + rh + 2, 0
    q = (p + (snow and i < names.index("G2_MONSITE"))) * 16 if p != 255 else None
    for r in range(h):
        for c in range(w * 2):
            v = data[off + r * w + c // 2]
            v = v & 15 if c & 1 else v >> 4
            if v:
                k = pal[q + v] if q is not None else v * 0x1082
                col = (60, 100, 46) if v == 15 and q is not None else (80, 120, 160) if v == 14 and q is not None else ((k >> 11) << 3, (k >> 5 & 63) << 2, (k & 31) << 3)
                im.putpixel((x + c, y + r), col)
    x += w * 2 + 2
    rh = max(rh, h)
im = im.crop((0, 0, 400, y + rh))
im.resize((im.width * 3, im.height * 3), 0).save(sys.argv[1])
