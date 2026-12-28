"""Contact sheet of the sprites, for looking at them while painting."""
import sys
from PIL import Image
import art_sprites as A
from art_base import GLASS, SHADOW


def img(c, bg=(98, 158, 74)):
    im = Image.new("RGB", (c.w, c.h), bg)
    for y in range(c.h):
        for x in range(c.w):
            q = c.p[y][x]
            if q:
                im.putpixel((x, y), (52, 74, 110) if q == GLASS else (tuple(int(v * .62) for v in bg) if q == SHADOW else q))
    return im


L = [A.manor(), A.cottage_w(), A.cottage_t(), A.temple(), A.hut(), A.granary(), A.lumber(), A.shrine(), A.infirmary(), A.infirmary(1), A.tent(), A.tent(1), A.well(), A.fish_hut(), A.pier(0), A.pier(1),
     A.site(0), A.site(1), A.site(2)] + [A.tree(k) for k in range(3)] + [A.pine(k, k == 2) for k in range(3)] + [A.palm(k) for k in range(3)] + \
    [A.fruit_tree(k) for k in range(3)] + [A.bush(A.LEAF, A.RED[2]), A.boulder(0, 0), A.boulder(1, 0), A.boulder(0, 1), A.fish(0), A.wheat(0), A.wheat(1), A.wheat(2), A.fence(0), A.fence(1)] + \
    [A.animal(k, f) for k in range(3) for f in range(2)] + [A.stairs(k) for k in "sne"] + [A.staff()] + [A.icon(k) for k in range(4)] + [A.wx(k) for k in (0, 1, 2, 3, 5, 7)]
out = Image.new("RGB", (360, 330), (98, 158, 74))
x = y = rowh = 0
for c in L:
    if x + c.w > 360:
        x, y, rowh = 0, y + rowh + 2, 0
    out.paste(img(c), (x, y))
    x += c.w + 2
    rowh = max(rowh, c.h)
out = out.crop((0, 0, 360, y + rowh))
out.resize((out.width * 4, out.height * 4), 0).save(sys.argv[1])
