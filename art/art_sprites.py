"""Every sprite of the gfx2 proof of concept, painted by code. Light comes from the top left."""
import math
import random
from art_base import *  # noqa: F401,F403


TEAL = (38, 150, 122)                      # the healer's cross (never red on white: that emblem is protected)
STEP = hx("4f3d4c 7a6464 a99080 cfb696 e6d2ac f7eccb")


# ------------------------------------------------------------------ building parts
def shingles(c, x0, y0, x1, y1, inset, R, rowh=3, step=4, tag="roof"):
    """A roof slope seen from the front: a trapezoid with rows of shingles, lit from the left, dark under each row."""
    c.cur = tag
    n = y1 - y0
    for y in range(y0, y1):
        t = (y - y0) / max(1, n - 1)
        a, b = x0 + inset * (1 - t), x1 - inset * (1 - t)
        row = (y - y0) // rowh
        for x in range(round(a), round(b)):
            u = (x - x0) / (x1 - x0)
            v = 3.7 - u * 1.5 + (.5 if t < .25 else 0)
            k = (y - y0) % rowh
            if k == rowh - 1:
                v -= 1.1
            if (x + row * (step // 2)) % step == 0:
                v -= .8
            h = hash((x + row * (step // 2)) // step * 31 + row * 17) % 7
            v += .7 if h == 0 else (-.6 if h == 1 else 0)
            c.px(x, y, ramp(R, round(v)))
    # ridge and eaves
    for x in range(round(x0 + inset), round(x1 - inset)):
        c.px(x, y0, ramp(R, 5 if x < (x0 + x1) / 2 else 4))
    for x in range(x0, x1):
        c.px(x, y1 - 1, ramp(R, 1))
    c.cur = None


def thatch(c, pts, cx, R=THATCH, tag="roof"):
    c.cur = tag
    top = min(p[1] for p in pts)
    bot = max(p[1] for p in pts)
    r = random.Random(5)
    noise = [[r.random() for _ in range(80)] for _ in range(80)]

    def f(x, y):
        t = (y - top) / (bot - top)
        u = (x + .5 - cx) / (4 + 16 * t)
        v = 3.9 - max(0, u + .25) * 1.9 - (.5 if u < -.8 else 0)
        s = noise[int(x * 1 + u * 3) % 80][(y // 3) % 80]
        v += (s - .5) * 1.8
        if (y - top) % 6 == 5:
            v -= 1.0
        return ramp(R, round(v))
    c.poly(pts, f)
    c.cur = None


def wall(c, x, y, w, h, R, kind="plain"):
    def f(i, j):
        v = 4 - (i - x) / w * 1.3
        if j < y + 2:
            v -= 1.7                       # the shadow of the eaves
        if j >= y + h - 1:
            v -= 1
        if kind == "brick":
            row = (j - y) // 3
            if (j - y) % 3 == 2 or (i + (row % 2) * 3) % 6 == 0:
                v -= 1
            elif hash((i + (row % 2) * 3) // 6 * 13 + row * 7) % 5 == 0:
                v += .8
        if kind == "log":
            v += (.4, 0.2, -1.3)[(j - y) % 3]
        if kind == "plank":
            v -= 1 if (i - x) % 4 == 3 else 0
        return ramp(R, round(v))
    c.rect(x, y, w, h, f)


def door(c, x, y, w, h, frame=WOOD):
    c.rect(x - 1, y - 1, w + 2, h + 1, frame[4])
    c.rect(x + w, y - 1, 1, h + 1, frame[2])
    c.rect(x, y, w, h, lambda i, j: frame[1] if (i - x) % 2 else frame[0])
    c.px(x + w - 1, y + h // 2, GOLD[3])


def window(c, x, y, w=4, h=4, frame=PLASTER, sill=WOOD):
    c.rect(x - 1, y - 1, w + 2, h + 2, frame[5])
    c.rect(x, y, w, h, GLASS)
    c.line(x + w // 2 - (w % 2 == 0), y, x + w // 2 - (w % 2 == 0), y + h - 1, sill[2]) if w > 3 else None
    c.rect(x - 1, y + h, w + 2, 1, sill[2])


def chimney(c, x, y, h, R=STONE):
    c.cur = None
    c.rect(x, y, 5, h, lambda i, j: ramp(R, 4 - (i - x) * .7 - ((j - y) % 3 == 2)))
    c.rect(x - 1, y, 7, 2, lambda i, j: ramp(R, 5 - (i - x) * .5))
    c.rect(x + 1, y, 3, 1, R[0])


def flowers(c, x, y, w, seed=0):
    r = random.Random(seed)
    for i in range(w):
        c.px(x + i, y + 1, LEAF[2 + r.randrange(2)])
        if r.random() < .55:
            c.px(x + i, y, r.choice([RED[3], GOLD[3], CREAM[5], (232, 130, 190)]))
        else:
            c.px(x + i, y, LEAF[3 + r.randrange(2)])


# ------------------------------------------------------------------ buildings (canvas origin = ox, oy from the footprint's top left)
def tent(alt=0):
    c = Cv(22, 22, -3, -5)
    A = CREAM if not alt else hx("5a3340 93584a cb8a5c ecb67c fbdca4 fff2cf")
    c.cur = "roof"
    c.poly([(10, 2), (1, 19), (13, 19)], lambda x, y: ramp(A, 4 + (x < 7) * .5 - ((x + (y // 2)) % 5 == 0) * 1.1))
    c.poly([(10, 2), (11, 2), (19, 17), (13, 19)], lambda x, y: ramp(A, 2 - (x > 15)))
    c.cur = None
    c.poly([(9.5, 8), (5.5, 19), (11, 19)], WOOD[0])
    c.poly([(9.5, 7), (5, 19), (6.6, 19)], A[5])
    c.line(10, 0, 10, 2, WOOD[3]); c.px(11, 0, RED[2]); c.px(12, 1, RED[2]); c.px(12, 0, RED[3])
    c.outline()
    c.shadow_poly([(13, 20), (18, 17), (22, 18), (20, 21), (6, 21)])
    return c


def hut():
    c = Cv(40, 42, -3, -10)
    wall(c, 7, 24, 24, 14, PLASTER)
    for x in (7, 14, 23, 30):
        c.rect(x, 25, 1, 13, WOOD[2])
    c.rect(7, 37, 24, 1, STONE[2])
    door(c, 16, 29, 5, 9)
    window(c, 25, 29, 4, 4)
    window(c, 9, 29, 4, 4)
    thatch(c, [(19, 2), (22, 2), (29, 12), (36, 25), (33, 28), (26, 26.6), (19, 28), (11, 26.6), (4, 28), (1.6, 25), (9, 12), (16, 2)], 18)
    for x in range(3, 35):
        y = 27 if c.get(x, 27) else 26
        if c.get(x, y) and c.tag[y][x] == "roof":
            c.px(x, y, THATCH[1])
    c.rect(16, 1, 6, 3, lambda x, y: ramp(THATCH, 5 - (x - 16) * .5 - (y == 3) * 2))
    c.cur = "roof"; c.rect(16, 1, 6, 1, THATCH[5]); c.cur = None
    c.outline()
    c.shadow_poly([(31, 27), (38, 30), (39, 41), (8, 41), (8, 38), (31, 38)])
    return c


def cottage_w():
    c = Cv(56, 44, -3, -12)
    wall(c, 6, 25, 42, 15, PLASTER)
    for x in (6, 16, 27, 37, 47):
        c.rect(x, 26, 1, 14, WOOD[2])
    c.rect(6, 32, 42, 1, WOOD[2])
    for x in (7, 38):
        c.line(x, 38, x + 7, 33, WOOD[2])
    c.rect(6, 39, 42, 1, STONE[2])
    window(c, 9, 27, 4, 4); window(c, 41, 27, 4, 4); window(c, 30, 27, 4, 4)
    c.rect(18, 28, 8, 11, PLASTER[3])
    door(c, 19, 30, 6, 10)
    chimney(c, 38, 3, 12)
    shingles(c, 2, 8, 52, 27, 7, CLAY)
    flowers(c, 28, 38, 9, 3)
    c.outline()
    c.shadow_poly([(48, 27), (54, 31), (55, 43), (8, 43), (8, 40), (48, 40)])
    return c


def cottage_t():
    c = Cv(40, 58, -3, -10)
    wall(c, 6, 26, 26, 28, PLASTER)
    # the gable: two long slopes meeting at a ridge that runs away from us
    c.poly([(19, 10), (32, 27), (32, 34), (6, 34), (6, 27)], lambda x, y: ramp(PLASTER, 4 - (x - 6) / 26 * 1.4))
    for x in (6, 31):
        c.rect(x, 30, 1, 24, WOOD[2])
    c.rect(6, 38, 26, 1, WOOD[2]); c.rect(18, 20, 1, 19, WOOD[2])
    c.line(8, 37, 17, 28, WOOD[3]); c.line(29, 37, 20, 28, WOOD[2])
    c.rect(6, 53, 26, 1, STONE[2])
    window(c, 11, 31, 4, 4); window(c, 22, 31, 4, 4); window(c, 23, 43, 5, 5)
    door(c, 10, 43, 7, 11)
    chimney(c, 27, 6, 14)
    c.cur = "roof"
    for k in range(7):
        c.line(19 - k * .2, 4 + k, 2, 27 + k * .9, ramp(CLAY, 5 - k * .55 - (k == 6) * 2))
        c.line(20 - k * .2, 4 + k, 35, 27 + k * .9, ramp(CLAY, 3.4 - k * .4 - (k == 6) * 1))
        c.line(19.5 - k * .2, 4 + k, 2, 28 + k * .9, ramp(CLAY, 5 - k * .55 - (k == 6) * 2))
        c.line(20.5 - k * .2, 4 + k, 35, 28 + k * .9, ramp(CLAY, 3.4 - k * .4 - (k == 6) * 1))
    c.cur = None
    flowers(c, 22, 52, 9, 8)
    c.outline()
    c.shadow_poly([(32, 34), (38, 39), (39, 57), (8, 57), (8, 54), (32, 54)])
    return c


def manor():
    c = Cv(58, 62, -4, -14)
    wall(c, 6, 31, 45, 27, STONE, "brick")
    # corner stones and a string course
    for y in range(32, 57, 4):
        for x in (6, 48):
            c.rect(x, y, 3, 2, STONE[5] if x == 6 else STONE[4])
    c.rect(6, 44, 45, 1, STONE[5]); c.rect(6, 45, 45, 1, STONE[1])
    chimney(c, 9, 5, 14); chimney(c, 43, 5, 14)
    shingles(c, 2, 10, 55, 33, 8, SLATE, 3, 5)
    # the middle gable with its own roof
    c.cur = None
    c.poly([(28.5, 14), (39, 30), (39, 58), (18, 58), (18, 30)], lambda x, y: ramp(PLASTER, 4.4 - (x - 18) / 21 * 1.5))
    c.cur = "roof"
    for k in range(4):
        c.line(28, 11 + k, 15, 30 + k, ramp(SLATE, 5 - k)); c.line(28, 12 + k, 15, 31 + k, ramp(SLATE, 5 - k))
        c.line(29, 11 + k, 42, 30 + k, ramp(SLATE, 3.4 - k * .8)); c.line(29, 12 + k, 42, 31 + k, ramp(SLATE, 3.4 - k * .8))
    c.cur = None
    c.rect(18, 34, 1, 24, WOOD[2]); c.rect(38, 34, 1, 24, WOOD[1]); c.rect(18, 42, 21, 1, WOOD[2])
    c.line(19, 41, 23, 36, WOOD[3]); c.line(37, 41, 33, 36, WOOD[2])
    window(c, 26, 23, 5, 5); window(c, 26, 35, 5, 5)
    door(c, 25, 46, 7, 12)
    c.rect(22, 57, 13, 2, STONE[4]); c.rect(22, 58, 13, 1, STONE[2])
    for x in (10, 43):
        window(c, x, 37, 4, 5); window(c, x, 49, 4, 5)
    flowers(c, 7, 57, 10, 2); flowers(c, 40, 57, 10, 5)
    c.outline()
    c.shadow_poly([(51, 33), (57, 38), (58, 61), (8, 61), (8, 58), (51, 58)])
    return c


def infirmary(w3=0):
    W = 48 if w3 else 32
    c = Cv(W + 8, 42, -3, -10)
    x1 = W + 1
    wall(c, 6, 24, W - 7, 14, CREAM)
    c.rect(6, 36, W - 7, 2, BLUE[3]); c.rect(6, 37, W - 7, 1, BLUE[2])
    shingles(c, 2, 7, x1 + 2, 26, 6, BLUE)
    # a round sign with a cross on the roof
    m = (2 + x1 + 2) / 2
    c.cur = None
    c.ell(m, 17, 6.2, 6.2, CREAM[5]); c.ell(m, 17, 6.2, 6.2, lambda x, y: CREAM[5] if x + y < m + 20 else CREAM[4])
    c.rect(m - 1, 13, 2, 8, TEAL); c.rect(m - 4, 16, 8, 2, TEAL)
    door(c, int(m) - 3, 29, 6, 9, BLUE)
    window(c, 9, 28, 4, 4, CREAM, BLUE); window(c, W - 8, 28, 4, 4, CREAM, BLUE)
    c.outline()
    c.shadow_poly([(W, 27), (W + 6, 30), (W + 7, 41), (8, 41), (8, 38), (W, 38)])
    return c


def lumber():
    c = Cv(42, 42, -3, -10)
    wall(c, 5, 22, 20, 16, WOOD, "log")
    for y in range(23, 37, 3):
        c.px(4, y, WOOD[5]); c.px(4, y + 1, WOOD[4]); c.px(25, y, WOOD[4]); c.px(25, y + 1, WOOD[3])
    door(c, 9, 28, 5, 10); window(c, 17, 27, 4, 4)
    shingles(c, 1, 6, 30, 24, 5, WOOD, 4, 6)
    # the log pile
    for (x, y) in ((28, 34), (33, 34), (30.5, 30)):
        c.ell(x + 1.5, y + 1.5, 2.9, 2.9, WOOD[2]); c.ell(x + 1.2, y + 1.2, 2.1, 2.1, WOOD[4]); c.px(x + 1, y + 1, WOOD[5])
    c.outline()
    c.shadow_poly([(25, 25), (31, 28), (40, 34), (41, 40), (8, 41), (8, 38), (36, 38)])
    return c


def granary():
    c = Cv(40, 44, -3, -12)
    for x in (8, 18, 28):
        c.rect(x, 34, 3, 6, WOOD[2]); c.px(x, 35, WOOD[4]); c.rect(x - 1, 38, 5, 2, STONE[3])
    c.rect(7, 35, 24, 2, WOOD[0])
    wall(c, 6, 21, 26, 14, WOOD, "plank")
    c.rect(6, 27, 26, 1, WOOD[1]); c.rect(6, 34, 26, 1, WOOD[5])
    door(c, 15, 26, 7, 8)
    c.rect(16, 35, 5, 1, WOOD[4]); c.rect(16, 37, 5, 1, WOOD[4]); c.rect(16, 39, 5, 1, WOOD[4])
    thatch(c, [(19, 2), (21, 2), (35, 22), (33, 25), (5, 25), (2, 22), (17, 2)], 18, hx("4a3034 7d4f33 ad7434 d69b3f f2c65e fdeaa0"))
    c.outline()
    c.shadow_poly([(32, 25), (38, 29), (39, 43), (8, 43), (8, 40), (32, 40)])
    return c


def shrine():
    c = Cv(40, 46, -3, -14)
    c.ell(18.5, 37, 16, 6.5, STONE[2]); c.ell(18.5, 35.4, 16, 6.2, lambda x, y: ramp(CREAM, 4.4 - (x > 24) - (y > 38)))
    c.ell(18.5, 34, 12.5, 4.6, lambda x, y: ramp(CREAM, 3 + (x < 16)))
    c.rect(12, 20, 13, 14, SLATE[0])
    c.ell(18.5, 33, 4, 2.4, STONE[4]); c.rect(16, 32, 5, 1, STONE[1])
    # the flame
    c.poly([(18.5, 23), (22, 29), (21, 32), (16, 32), (15, 29)], GOLD[2]); c.poly([(18.5, 26), (20.5, 30), (19.5, 32), (17.5, 32), (16.5, 30)], GOLD[4])
    for x in (7, 13, 22, 28):
        f = 1 if x in (13, 22) else 0
        c.rect(x, 20, 3, 15 - f, lambda i, j: ramp(CREAM, 5 - (i - x) * 1.2))
        c.rect(x - 1, 34 - f, 5, 1, CREAM[3])
    c.rect(4, 18, 30, 3, lambda x, y: ramp(CREAM, 5 - (x > 22) - (y - 18)))
    c.cur = "roof"
    c.poly([(19, 4), (35, 18), (3, 18)], lambda x, y: ramp(BLUE, 4.2 - (x + 0) / 14 + ((y - 4) % 4 == 0) * .9 + (x < 12)))
    c.cur = None
    c.ell(19, 4, 2.2, 2.2, GOLD[3]); c.px(18, 3, GOLD[4])
    c.outline()
    c.shadow_ell(22, 38, 16.5, 7)
    return c


def well():
    c = Cv(24, 26, -3, -9)
    c.ell(10.5, 19, 7, 4.6, STONE[2])
    c.rect(4, 15, 13, 4, lambda x, y: ramp(STONE, 4.6 - (x - 4) * .22 - ((x + (y // 2) * 2) % 4 == 0) * 1.4))
    c.ell(10.5, 19, 6.6, 3.8, lambda x, y: ramp(STONE, 4.4 - (x - 4) * .22 - ((x + (y // 2) * 2) % 4 == 0) * 1.4))
    c.ell(10.5, 15, 6.6, 3, STONE[5]); c.ell(10.5, 15.2, 4.8, 2, BLUE[2]); c.rect(8, 14, 3, 1, BLUE[4])
    c.rect(4, 6, 2, 9, WOOD[3]); c.rect(15, 6, 2, 9, WOOD[2])
    c.rect(10, 7, 1, 5, WOOD[4]); c.rect(9, 11, 3, 3, WOOD[3]); c.rect(9, 11, 3, 1, WOOD[5])
    shingles(c, 1, 1, 20, 9, 4, CLAY, 3, 4)
    c.outline()
    c.shadow_ell(13, 21, 8.5, 4)
    return c


def fish_hut():
    c = Cv(24, 28, -4, -11)
    wall(c, 4, 13, 15, 11, WOOD, "plank")
    door(c, 6, 16, 4, 8); window(c, 13, 16, 3, 3)
    shingles(c, 1, 3, 22, 15, 4, BLUE, 3, 4)
    c.outline()
    c.shadow_poly([(19, 15), (23, 17), (23, 27), (6, 27), (6, 24), (19, 24)])
    return c


def pier(v):
    c = Cv(16, 18, 0, 0)
    for k in range(16):
        for j in range(3, 14):
            x, y = (k, j) if not v else (j - 1, k)
            c.px(x, y, ramp(WOOD, 4 + (j == 3) - (k % 4 == 3) * 2 - (j == 13) * 2))
    if v:
        for y in (2, 11):
            c.rect(1, y, 2, 4, WOOD[1]); c.rect(12, y, 2, 4, WOOD[1])
    else:
        for x in (3, 12):
            c.rect(x, 13, 2, 4, WOOD[1])
    return c


def site(n):
    c = Cv(16, 20, 0, -4)
    c.rect(1, 6, 14, 13, lambda x, y: ramp(hx("7a5a44 96714f b08a5e c49f6e"), 2 + ((x * 7 + y * 5) % 11 == 0) - ((x * 3 + y * 11) % 13 == 0)))
    for x, y in ((1, 5), (13, 5), (1, 16), (13, 16)):
        c.rect(x, y, 2, 3, WOOD[4]); c.px(x + 1, y + 2, WOOD[1])
    c.line(3, 6, 12, 6, PLASTER[5]); c.line(3, 17, 12, 17, PLASTER[5])
    if n >= 1:
        for k in range(3):
            c.rect(3, 8 + k * 2, 9, 2, ramp(WOOD, 4 - k * .5)); c.rect(3, 9 + k * 2, 9, 1, WOOD[1])
        c.rect(9, 12, 4, 3, STONE[4]); c.rect(9, 14, 4, 1, STONE[2])
    if n >= 2:
        for x in (2, 12):
            c.rect(x, 1, 2, 16, WOOD[4]); c.rect(x + 1, 1, 1, 16, WOOD[2])
        c.rect(1, 3, 14, 2, WOOD[5]); c.rect(1, 4, 14, 1, WOOD[2]); c.line(4, 15, 11, 5, WOOD[3])
    return c


def mon_site():
    """The levelled plot where the monument will stand: a slab, corner posts with rope, blocks and a banner."""
    c = Cv(54, 60, -3, -10)
    E = hx("5d4550 8a6a58 b08d68 cdb084 e2cb9c")
    c.rect(4, 13, 46, 44, lambda x, y: ramp(E, 2.6 + ((x * 7 + y * 5) % 23 == 0) - ((x * 3 + y * 11) % 19 == 0) - (y > 54)))
    c.rect(10, 20, 34, 30, lambda x, y: ramp(STONE, 4 - ((x - 10) % 9 == 8 or (y - 20) % 8 == 7) * 1.6 - (x > 34) * .6))
    c.rect(10, 50, 34, 3, STONE[2]); c.rect(10, 20, 34, 1, STONE[5])
    for x, y, w in ((14, 26, 9), (24, 27, 9), (18, 19, 10)):
        c.rect(x, y, w, 4, lambda i, j, y=y: CREAM[5] if j == y else CREAM[4]); c.rect(x, y + 4, w, 4, CREAM[2]); c.rect(x + w - 1, y, 1, 8, CREAM[1])
    for y in (16, 55):
        c.line(6, y, 48, y, PLASTER[5])
    for x in (6, 48):
        c.line(x, 16, x, 55, PLASTER[4])
    for x, y in ((5, 12), (46, 12), (5, 50), (46, 50)):
        c.rect(x, y, 3, 7, lambda i, j, x=x: ramp(WOOD, 4.6 - (i - x) * 1.3)); c.rect(x, y, 3, 1, WOOD[5])
    c.rect(37, 2, 2, 34, WOOD[4]); c.rect(38, 2, 1, 34, WOOD[2]); c.poly([(28, 3), (37, 3), (37, 13), (32.5, 11), (28, 13)], lambda x, y: ramp(RED, 2 + (x < 33) - (y > 10)))
    c.ell(32.5, 7, 2, 2, GOLD[3])
    return c


def temple():
    c = Cv(64, 66, -6, -18)
    G = CREAM
    # three steps
    for k in range(3):
        a, y = 2 + k * 2, 58 - k * 3
        c.rect(a, y, 55 - k * 4, 3, lambda x, j, y=y: ramp(G, (5 if j == y else 3) - (x > 40) * 1))
    c.rect(9, 26, 41, 27, SLATE[0])
    c.rect(24, 32, 11, 21, SLATE[1]); c.rect(25, 33, 9, 20, GOLD[1]); c.rect(27, 36, 5, 17, GOLD[2])
    c.ell(29.5, 40, 2.6, 2.6, GOLD[4]); c.rect(27, 44, 5, 9, GOLD[3]); c.rect(26, 50, 7, 3, G[4])
    for x in (8, 16, 38, 46):
        c.rect(x, 29, 5, 22, lambda i, j, x=x: ramp(G, (5, 5, 3.4, 4, 2)[i - x]))
        c.rect(x - 1, 27, 7, 2, G[5]); c.rect(x - 1, 29, 7, 1, G[2]); c.rect(x - 1, 51, 7, 2, G[3])
    c.rect(5, 22, 49, 5, lambda x, y: ramp(G, 5 - (x > 40) - (y - 22) * .5))
    for x in range(7, 53, 4):
        c.rect(x, 24, 2, 2, BLUE[3])
    # the pediment under a golden roof line
    c.poly([(29.5, 9), (54, 22), (5, 22)], lambda x, y: ramp(G, 3.6 - (x > 34)))
    c.cur = "roof"
    for k in range(4):
        c.line(29, 6 + k, 2, 20 + k, ramp(GOLD, 4.4 - k)); c.line(30, 6 + k, 57, 20 + k, ramp(GOLD, 3.2 - k * .8))
        c.line(29, 7 + k, 2, 21 + k, ramp(GOLD, 4.4 - k)); c.line(30, 7 + k, 57, 21 + k, ramp(GOLD, 3.2 - k * .8))
    c.cur = None
    c.ell(29.5, 17, 3.4, 3.4, GOLD[3]); c.ell(29, 16.4, 1.7, 1.7, GOLD[4])
    c.ell(29.5, 5, 2.4, 2.8, GOLD[3]); c.px(28, 4, GOLD[4])
    # laurel bowls
    for x in (3, 52):
        c.rect(x, 55, 5, 3, G[4]); c.rect(x, 57, 5, 1, G[1]); c.ell(x + 2.5, 53, 3, 2.4, lambda i, j: ramp(LEAF, 4 - (i + j) % 3))
    c.outline()
    c.shadow_poly([(54, 27), (62, 34), (63, 65), (6, 65), (6, 61), (57, 61)])
    return c


# ------------------------------------------------------------------ nature
def crown(c, cx, cy, blobs, R, seed):
    """Leaf masses: every blob is a lit ball; leaf clumps break its edge and its shading."""
    r = random.Random(seed)
    j = [[r.random() for _ in range(64)] for _ in range(64)]
    for (bx, by, br) in blobs:
        for y in range(int(cy + by - br) - 1, int(cy + by + br) + 2):
            for x in range(int(cx + bx - br) - 1, int(cx + bx + br) + 2):
                dx, dy = (x + .5 - cx - bx) / br, (y + .5 - cy - by) / br
                d = dx * dx + dy * dy
                n = j[(y // 2 + int(by) + 32) % 64][((x + (y // 2 % 2)) // 2 + int(bx) + 32) % 64]
                if d > 1 - n * .22:
                    continue
                v = 2.6 - (dx + dy * 1.25) * 1.5 + (n - .5) * 1.9
                c.px(x, y, ramp(R, round(max(.8, v))))


def tree(kind, R=LEAF):
    c = Cv(26, 30, -5, -15)
    c.rect(11, 19, 4, 8, lambda x, y: ramp(WOOD, 3.6 - (x - 11) * .8)); c.px(10, 26, WOOD[2]); c.px(15, 26, WOOD[1])
    B = [[(0, 0, 8), (-4, 4, 5.6), (4, 4, 5.8), (-1, -3, 6)], [(0, 1, 7.6), (-5, 2, 5), (5, 3, 5), (1, -4, 5)], [(0, 0, 6.6), (0, 5, 6), (-2, -4, 4.6)]][kind]
    crown(c, 12.5, 12, B, R, kind + 3)
    c.outline(.55)
    c.shadow_ell(15, 26, 9, 3.4)
    return c


def fruit_tree(stage):
    c = Cv(18, 22, -1, -6)
    c.rect(7, 13, 3, 6, lambda x, y: ramp(WOOD, 3.4 - (x - 7) * .8))
    crown(c, 8.5, 8, [(0, 0, 6.4), (-2.6, 2, 4.4), (2.8, 2, 4.4)], LEAF, 11)
    if stage:
        for k, (x, y) in enumerate(((4, 6), (9, 4), (12, 8), (7, 10), (4, 11), (12, 12))):
            if stage == 1:
                c.px(x, y, CREAM[5]); c.px(x + 1, y, (250, 190, 215)); c.px(x, y + 1, (250, 190, 215))
            else:
                c.rect(x, y, 2, 2, RED[2]); c.px(x, y, RED[3])
    c.outline(.55)
    c.shadow_ell(11, 18.5, 6.4, 2.6)
    return c


def pine(kind, snow):
    c = Cv(22, 32, -3, -17)
    h = (0, 3, 1)[kind]
    c.rect(9, 24, 3, 5, lambda x, y: ramp(WOOD, 3 - (x - 9)))
    r = random.Random(kind)
    c.cur = "roof"
    for k in range(4):
        top, w = 1 + h + k * 5.2, 4.2 + k * 1.75
        for y in range(int(top), int(top) + 10):
            t = (y - top) / 9
            for x in range(22):
                d = (x + .5 - 10.5) / (w * t + .8)
                if abs(d) > 1 + (r.random() - .6) * .16 or y > 26:
                    continue
                v = 3.1 - d * 1.5 - t * 1.5 + (r.random() < .16) * 1 - (t > .8) * .8
                c.px(x, y, ramp(PINE, round(v)))
                if snow and t < .52 + r.random() * .2 and (k < 3 or t < .35):
                    c.px(x, y, SNOW[5 if d < -.1 else (4 if d < .4 else 2)])
    c.cur = None
    c.outline(.55)
    c.shadow_ell(13, 28, 8, 3)
    return c


def palm(kind):
    c = Cv(28, 32, -6, -17)
    bend = (-3, 3, 1)[kind]
    for k in range(17):
        x = 13 + bend * (k / 16) ** 2 - bend * .4
        c.rect(x, 27 - k, 3 if k < 5 else 2, 1, WOOD[4] if k % 3 else WOOD[2]); c.px(x + (2 if k < 5 else 1), 27 - k, WOOD[2])
    tx, ty = 13 + bend * .6, 10
    r = random.Random(kind)
    for a in (200, 340, 165, 15, 235, 305, 135, 45, 270):
        L = 10.5 + r.random() * 2 - (a in (270, 235, 305)) * 3
        for k in range(24):
            t = k / 23
            x = tx + math.cos(math.radians(a)) * L * t
            y = ty + math.sin(math.radians(a)) * L * .62 * t + 5.5 * t * t
            w = 2.3 * math.sin(math.pi * min(1, t * .9 + .12))
            v = 3.7 if a in (200, 235, 270) else (2.6 if a in (165, 305, 340) else 1.8)
            for j in range(-round(w), round(w) + 1):
                if j and k % 3 == 2 and abs(j) >= round(w):
                    continue
                c.px(x, y + j, ramp(PALM, round(v + (j < 0) * .9 - (j > 0) * 1)))
    for dx, dy in ((-1, 1), (1, 2), (0, 3)):
        c.px(tx + dx, ty + dy, GOLD[1])
    c.outline(.5)
    c.shadow_ell(16, 28, 8, 3)
    return c


def bush(R, berry):
    c = Cv(18, 14, -1, 2)
    crown(c, 8.5, 6.5, [(-3, 1, 4.6), (3, 1, 4.6), (0, -1, 5)], R, 4)
    for x, y in ((4, 6), (8, 3), (12, 6), (8, 8)):
        c.px(x, y, berry)
    c.outline(.55)
    c.shadow_ell(10, 11, 7.4, 2.6)
    return c


def boulder(ore, snow):
    c = Cv(20, 16, -2, 0)
    c.cur = "roof"
    c.poly([(3, 12), (4, 6), (8, 2), (13, 3), (16, 7), (16, 12), (12, 14), (6, 14)],
           lambda x, y: ramp(STONE, 5 - (x + y * 1.3 - 5) * .22 - ((x * 5 + y * 3) % 13 == 0)))
    c.poly([(3, 12), (8, 7), (12, 9), (16, 12), (12, 14), (6, 14)], lambda x, y: ramp(STONE, 3 - (x > 11) - ((x + y * 2) % 7 == 0)))
    c.cur = None
    if ore:
        for x, y in ((7, 9), (11, 6), (12, 11)):
            c.rect(x, y, 2, 2, GOLD[3]); c.px(x, y, GOLD[4])
    if snow:
        c.snow({"roof"}, .4, 3)
    c.outline()
    c.shadow_ell(12, 13, 7.4, 2.6)
    return c


def fish(f):
    c = Cv(16, 16)
    A = hx("1c4c86 2f78b4 bfe6f2")
    for x, y in ((3, 4), (9, 9)):
        x += f
        c.ell(x + 2, y + 1.5, 2.8, 1.4, A[0]); c.px(x + 5, y, A[0]); c.px(x + 5, y + 2, A[0])
    c.line(10 - f, 4, 13 - f, 4, A[2]); c.line(2 + f, 12, 5 + f, 12, A[2])
    return c


def reeds():
    c = Cv(10, 8)
    for x, h, k in ((2, 5, 3), (4, 7, 4), (6, 6, 3), (8, 4, 2)):
        c.rect(x, 8 - h, 1, h, LEAF[k])
    return c


def wheat(stage):
    c = Cv(9, 13, 0, -4)
    G = [hx("3f6a35 6fa044 a9ce5c"), hx("5b7a35 97ad45 cfd062"), GOLD[1:4]][stage]
    H = (5, 8, 9)[stage]
    for x, d in ((1, 1), (4, 0), (7, 2)):
        c.rect(x, 12 - H + d, 1, H - d, G[1]); c.px(x, 11, G[0]); c.px(x + 1, 10, G[0])
        if stage == 0:
            c.px(x - 1, 9 + d // 2, G[2]); c.px(x + 1, 8 + d // 2, G[2])
        else:
            top = 12 - H + d
            c.px(x, top, G[2]); c.px(x - 1, top + 1, G[2]); c.px(x + 1, top + 1, G[1]); c.px(x, top + 2, G[2]); c.px(x - 1, top + 3, G[1])
            c.px(x + 1, top + 3, G[0] if stage == 1 else GOLD[1]); c.px(x, top + 1, GOLD[4] if stage == 2 else G[2])
    return c


def fence(kind):
    """0 rails along the row, 1 a post column (side)."""
    if kind == 0:
        c = Cv(16, 14, 0, -5)
        for y in (3, 7):
            c.rect(0, y, 16, 2, lambda x, j, y=y: WOOD[5] if j == y else WOOD[3])
            c.rect(0, y + 2, 16, 1, WOOD[1])
        for x in (1, 9):
            c.rect(x, 1, 3, 11, lambda i, j, x=x: ramp(WOOD, 4.6 - (i - x) * 1.2)); c.rect(x, 0, 3, 1, WOOD[5]); c.px(x, 12, WOOD[0]); c.px(x + 1, 12, WOOD[0])
        return c
    c = Cv(6, 22, 0, -5)
    c.rect(1, 2, 2, 19, WOOD[3]); c.rect(3, 2, 1, 19, WOOD[1]); c.rect(1, 2, 1, 19, WOOD[5])
    for y in (1, 9, 17):
        c.rect(0, y, 4, 4, lambda i, j: ramp(WOOD, 4.6 - i)); c.rect(0, y, 4, 1, WOOD[5]); c.rect(0, y + 4, 4, 1, WOOD[0])
    return c


def animal(kind, f):
    c = Cv(16, 14, 0, 1)
    if kind == 0:                                    # sheep
        W = CREAM
        c.rect(4, 9, 1, 3, STONE[1]); c.rect(10, 9, 1, 3, STONE[1]); c.rect(6 - f, 9, 1, 3, STONE[1]); c.rect(8 + f, 9, 1, 3, STONE[1])
        c.ell(7.4, 6.4, 4.6, 3.4, lambda x, y: ramp(W, 5.9 - max(0, x + y * 1.6 - 14) * .3 - ((x * 3 + y * 5) % 7 == 0) * .9))
        c.ell(2.8, 5 + f, 2.2, 2.2, STONE[1]); c.px(2, 4 + f, STONE[3]); c.px(3, 2 + f, W[4]); c.px(4, 3 + f, W[4])
    elif kind == 1:                                  # pig
        P = hx("8c3f58 c96f80 efa0a2 fcc9bd")
        c.rect(4, 9, 2, 3, P[0]); c.rect(9 + f, 9, 2, 3, P[0])
        c.ell(8, 6.6, 5.4, 3.6, lambda x, y: ramp(P, 3.6 - (x + y * 2 - 10) * .2))
        c.ell(3, 6 + f, 2.4, 2.4, P[3]); c.rect(0, 6 + f, 2, 2, P[1]); c.px(3, 5 + f, P[0]); c.px(13, 5, P[1]); c.px(14, 4 + f, P[1])
    else:                                            # chicken
        for ox, oy in ((0, 0), (7, 3)):
            c.ell(4 + ox, 5 + oy, 2.8, 2.4, lambda x, y: ramp(CREAM, 5 - (y > 5 + oy) * 1.5)); c.rect(1 + ox, 2 + oy + f, 2, 3, CREAM[5])
            c.px(1 + ox, 1 + oy + f, RED[2]); c.px(2 + ox, 1 + oy + f, RED[2]); c.px(0 + ox, 3 + oy + f, GOLD[2]); c.px(4 + ox, 8 + oy, GOLD[1]); c.px(6 + ox, 3 + oy, CREAM[3])
    c.outline(.5)
    c.shadow_ell(8.5, 11.4, 6, 1.9)
    return c


def stairs(way):
    """Steps over the edge of a terrace. The origin is the edge: s down towards us, n down and away, e down to the right."""
    if way == "s":                              # from 3 above the edge down over the cliff face
        c = Cv(16, 17, 0, -4)
        for k in range(4):
            y, a = 1 + k * 3 + (k > 1), 3 - k // 2
            c.rect(a, y, 16 - 2 * a, 2, lambda i, j, a=a: ramp(STEP, 5.4 - k * .35 - (i > 11) * .8))
            c.rect(a, y + 2, 16 - 2 * a, 2, lambda i, j: ramp(STEP, 2 - (i > 11) - (k > 1) * .5))
        for x, v in ((1, 4), (14, 2)):          # low walls at both sides
            c.rect(x, 0, 2 if x == 1 else 1, 15, ramp(STONE, v)); c.rect(x, 0, 2 if x == 1 else 1, 1, STONE[5])
        c.shadow_poly([(2, 14), (16, 14), (16, 16), (3, 16)])
    elif way == "n":                            # the far side of a terrace: the steps sink away behind the edge
        c = Cv(16, 14, 0, -10)
        for k in range(4):
            y, a = 9 - k * 3, 2 + (k > 1)
            c.rect(a, y, 16 - 2 * a, 3, lambda i, j, y=y: ramp(STEP, 5 - k * 1.05 - (j == y) * 1.3 - (i > 11) * .5))
        for x, v in ((1, 4), (14, 2)):
            c.rect(x, 1, 1, 12, ramp(STONE, v))
    else:                                       # sideways: each tread is lower than the last, its riser in the light behind it
        c = Cv(18, 20, 0, 0)
        for k in range(4):
            x, y = 1 + k * 4, 2 + k * 2
            c.rect(x, y, 4, 10, lambda i, j, x=x: ramp(STEP, 5.2 - k * .4 - (i == x + 3) * 2.2))
            c.rect(x, y + 10, 4, 7 - k * 2 if k < 3 else 2, ramp(STEP, 1.6 - k * .2))
        c.shadow_poly([(2, 18), (17, 17), (18, 19), (4, 20)])
    return c


def smoke(k):
    c = Cv(9, 9)
    r = (2, 3, 4)[k]
    c.ell(4.5, 4.5, r, r, lambda x, y: ramp(SNOW, 5 - k - (x + y > 9)))
    return c


# ------------------------------------------------------------------ people
LEG = {"d": [["..oppoopbo..", "..oppoopbo..", "..obboobbo..", "...oo..oo..."], ["..opppopo...", "..oppoobbo..", "..obbo.oo...", "...oo......."],
             ["...opoppbo..", "..obboopbo..", "...oo.obbo..", "........oo.."]],
       "s": [["...oppbo....", "...oppbo....", "..obbbbo....", "...oooo....."], ["..oppobo....", "..oppoobo...", ".obbo.obbo..", "..oo...oo..."],
             ["...oppbo....", "...opbo.....", "...obbbo....", "....ooo....."]]}
BODY = {
    "d": ["...oooooo...", "..ohhhhhHo..", ".ohhhhhhHHo.", ".ohhsshsHHo.", ".ohsssssdHo.", ".ohsossodHo.", ".oosssssdoo.", "..odsssddo..",
          "..ottttmko..", ".ottttmmkko.", ".osttttmkdo.", ".osttttmkdo.", "..ommmmkko.."],
    "u": ["...oooooo...", "..ohhhhhHo..", ".ohhhhhhHHo.", ".ohhhhhhHHo.", ".ohhhhhhHHo.", ".ohhhhhHHHo.", ".oohhhHHHoo.", "..odHHHddo..",
          "..ottttmko..", ".ottttmmkko.", ".osttttmkdo.", ".osttttmkdo.", "..ommmmkko.."],
    "s": ["...ooooo....", "..ohhhhhoo..", ".ohhhhhhHHo.", ".osshhhhHHo.", ".osssshhHHo.", ".osossshHHo.", ".ossssddHo..", "..oosssdoo..",
          "...ottmko...", "..otttmkko..", "..ottsmkko..", "..ottsmkko..", "...ommkko..."]}
CHILD = ["...oooooo...", "..ohhhhhHo..", ".ohhhhhhHHo.", ".ohsssssdHo.", ".ohsossodHo.", ".oosssssdoo.", "..ottttmko..", ".osttttmkdo.", "..ommmmkko.."]
CLEG = [["..oppoobbo..", "...oo..oo..."], ["..oppoooo...", "...oo......."], ["...ooopbo...", ".......oo..."]]
PIDX = {"o": 1, "s": 2, "d": 3, "h": 4, "H": 5, "t": 6, "m": 7, "k": 8, "p": 9, "b": 10}


def villager(d, f):
    rows = BODY[d] + LEG["d" if d != "s" else "s"][f]
    if f:
        rows = rows[:]
    return rows


def child(f):
    return CHILD + CLEG[f]


# hats: drawn over the head (12 wide); l light, L dark, o outline
HATS = {
    "straw": {"d": ["....oooo....", "...ollLo....", "..olllllLo..", "ollllllllLLo", ".oLLLLLLLLo."], "s": ["...oooo.....", "..olllLo....", ".olllllLoo..", "olllllllLLLo", ".oLLLLLLLoo."]},
    "cap": {"d": ["...oooooo...", "..ollllLLo..", ".ollllllLLo.", ".oLLLLLLLLo."], "s": ["...ooooo....", "..olllllLo..", ".ollllllLLo.", "oLLLLLLLLLo."]},
    "scarf": {"d": ["...oooooo...", "..ollllLLo..", ".ollllllLLo.", ".ollooooLLo.", ".olo....oLo.", ".olo....oLo."], "s": ["...ooooo....", "..ollllLoo..", ".ollllllLLo.", ".oo.ollllLo.", "....ollllLo.", "....olllLLo."]},
}
SHAM = {
    "d": ["....oooooo....", "...o566677o...", "..o56666777o..", ".o5666666778o.", ".o566oooo778o.", ".o56osssso78o.", ".o67osooso78o.", ".o67osssso88o.",
          "..o7owwwwo8o..", "..o6wwwwwW8o..", ".o566wwwW778o.", ".o5666wW7778o.", "o566667777788o", "o5666677777788", "o56oGGGGGGg88o", "o56o6677778o8o", ".oo5667777788o.", ".o56667777788o.",
          ".o566677777888o", "o5666677777788o", "oGgGgGgGgGgGgo.", ".oooooooooooo.."],
    "u": ["....oooooo....", "...o566677o...", "..o56666777o..", ".o5666666778o.", ".o5666667778o.", ".o5666667778o.", ".o5666677788o.", ".o5666677788o.",
          "..o56667778o..", "..o66677788o..", ".o566677778 o.", ".o5666777788o.", "o566667777788o", "o5666677777788", "o56GGGGGGGg88o", "o56o6677778o8o", ".oo5667777788o.", ".o56667777788o.",
          ".o566677777888o", "o5666677777788o", "oGgGgGgGgGgGgo.", ".oooooooooooo.."],
    "s": ["....ooooo.....", "...o56667oo...", "..o5666677 8o..", ".o56666677788o", ".ooooo6677788o", "..ossso677788o", "..osoSo677788o", "..osssso77788o",
          "..owwwwo7788o.", "..owwwWo7788o.", "..owwW67778o..", "...oW667778o..", "...o56677788o.", "..o566677788o.", "..oGGGoo7788o.", "..o56sso77788o", "..o566677 7788o", ".o56666777788o.",
          ".o56666777788 o", ".o56666777788o.", ".oGgGgGgGgGgo..", "..ooooooooooo.."]}
SIDX = {"o": 1, "s": 2, "S": 3, "w": 4, "W": 5, "5": 6, "6": 7, "7": 8, "8": 9, "G": 10, "g": 11, " ": 9}


def staff():
    c = Cv(9, 25)
    c.rect(4, 7, 1, 18, WOOD[4]); c.rect(5, 7, 1, 18, WOOD[1]); c.rect(3, 7, 1, 18, WOOD[1])
    c.ell(4.5, 4, 3.6, 3.6, BLUE[2]); c.ell(4.5, 4, 2.6, 2.6, BLUE[4]); c.px(3, 2, BLUE[5]); c.px(4, 2, BLUE[5]); c.px(3, 3, BLUE[5])
    c.px(1, 7, GOLD[2]); c.px(2, 8, GOLD[3]); c.px(7, 7, GOLD[2]); c.px(6, 8, GOLD[3])
    return c


# ------------------------------------------------------------------ top bar icons, 15x14
def icon(n):
    c = Cv(15, 15)
    if n == 0:                                       # faith: a flame
        c.poly([(8, 0), (12, 6), (13, 10), (10, 14), (4, 14), (1, 10), (3, 5), (5, 7)], RED[2])
        c.poly([(8, 3), (11, 8), (11, 11), (9, 14), (5, 14), (3, 10), (5, 8)], GOLD[2]); c.poly([(7.5, 7), (9.5, 10), (9, 14), (5.5, 14), (5, 11)], GOLD[4])
    elif n == 1:                                     # food: an ear of wheat
        for k in range(4):
            y = 1 + k * 2.6
            c.ell(5.2, y + 2, 2.2, 1.7, GOLD[3]); c.ell(9.8, y + 2, 2.2, 1.7, GOLD[2]); c.px(4, y + 1, GOLD[4])
        c.ell(7.5, 2, 1.5, 2.2, GOLD[4]); c.rect(7, 4, 1, 11, GOLD[1])
    elif n == 2:                                     # wood: two logs
        for x, y in ((3, 1), (0, 7)):
            c.rect(x + 2, y, 9, 6, lambda i, j, y=y: ramp(WOOD, 4 - (j - y) * .6)); c.ell(x + 11, y + 3, 2.4, 3, WOOD[5]); c.ell(x + 11, y + 3, 1.2, 1.6, WOOD[3]); c.ell(x + 2, y + 3, 2, 3, WOOD[3])
    else:                                            # people
        c.ell(7.5, 4, 3.4, 3.6, SKIN[2]); c.ell(6.8, 3.4, 2.2, 2.4, SKIN[3]); c.poly([(4, 3), (5, 0), (10, 0), (11, 3), (9, 2), (6, 2)], WOOD[2])
        c.poly([(1, 14), (2, 9), (5, 7.6), (10, 7.6), (13, 9), (14, 14)], lambda x, y: ramp(BLUE, 4 - x * .2))
    c.outline(.4)
    return c


def wx(n):
    c = Cv(15, 15)
    if n == 0:
        c.ell(7.5, 7.5, 4.2, 4.2, GOLD[3]); c.ell(6.8, 6.8, 2.6, 2.6, GOLD[4])
        for a in range(0, 360, 45):
            x, y = 7 + math.cos(math.radians(a)) * 6.4, 7 + math.sin(math.radians(a)) * 6.4
            c.px(round(x), round(y), GOLD[3]); c.px(round(7 + (x - 7) * .85), round(7 + (y - 7) * .85), GOLD[2])
    elif n == 7:
        c.ell(7, 7.5, 6, 6.2, GOLD[4])
        for y in range(15):
            for x in range(15):
                if (x + .5 - 10) ** 2 + (y + .5 - 5.6) ** 2 < 27:
                    c.p[y][x] = None
        c.px(11, 4, CREAM[5]); c.px(12, 9, CREAM[4])
    else:
        A = SNOW if n in (1, 5) else hx("3f4a72 5b6890 7f8db0 a5b2cc c8d2e2 e4eaf2")
        c.ell(5, 7, 4, 3.4, A[4]); c.ell(9, 5, 4.4, 4.4, lambda x, y: ramp(A, 5 - (x + y > 15))); c.ell(11.4, 7.4, 3, 2.6, A[3]); c.rect(3, 8, 10, 2, A[3])
        if n == 2 or n == 3:
            for x in (4, 7, 10):
                c.line(x, 11, x - 1, 13, BLUE[3])
        if n == 3:
            c.line(8, 9, 6, 11, GOLD[3]); c.line(8, 11, 6, 14, GOLD[4])
        if n == 5:
            for x, y in ((3, 12), (7, 11), (11, 12), (5, 14), (9, 14)):
                c.px(x, y, CREAM[5])
    return c
