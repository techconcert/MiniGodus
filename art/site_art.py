"""Flat parts of the monument site: the paved base and the scaffold that stands in front of the unfinished monument."""
from art_base import Cv, WOOD, STONE, mul
from storybook import STONE as ST, Model, render


def monbase():
    m = Model(); m.box(1, 5, 0, 47, 47, 2, ST)
    for k in range(3):                                # cut blocks wait on the corner
        m.box(34 - k * 2, 34 + k * 4, 2, 41 - k * 2, 38 + k * 4, 6, ST)
    c = Cv(60, 60, -4, -6); px = render(m, c.w, c.h, 4, 6)
    for y in range(c.h):
        for x in range(c.w):
            q = px[y][x]
            if isinstance(q, tuple) and 8 < x < 48 and 10 < y < 48 and ((x + (y // 7 % 2) * 5) % 10 == 0 or y % 7 == 0):
                q = mul(q, .82)
            c.p[y][x] = q
    return c


def scaffold():
    c = Cv(54, 58, -3, -10)
    for x in (2, 17, 33, 49):
        c.rect(x, 0, 1, 56, WOOD[4]); c.rect(x + 1, 0, 1, 56, WOOD[2])
    for y in (12, 27, 42):
        c.rect(0, y, 53, 1, WOOD[5]); c.rect(0, y + 1, 53, 1, WOOD[3])
    for a, b in ((3, 17), (34, 49)):
        c.line(a, 41, b, 28, WOOD[3])
    c.line(19, 26, 33, 13, WOOD[3])
    for y in range(28, 56, 3):                        # a ladder
        c.rect(22, y, 5, 1, WOOD[5])
    c.rect(21, 27, 1, 29, WOOD[3]); c.rect(27, 27, 1, 29, WOOD[3])
    return c
