"""The Storybook village: every building of the game as a small 3D model (see r3.py). Coordinates are pixels, 16 per tile, on the real footprint."""
import math
from r3 import Mat, Model, render
from art_base import Cv, hx

GLASS_M = Mat("222222", em="glass")
GOLD = Mat("6b3a2a a8622c dd9a34 f8cf55 fff0a0")
FIRE1 = Mat("d9502a d9502a f07830 f07830 f8a040", em=True)
FIRE2 = Mat("ffe070 ffe070 fff0a0 fff0a0 fffbd8", em=True)
WATER = Mat("2a5c9c 2a5c9c 3f86c8 5fb0e4 a8dcf4")
TEAL = Mat("127a64 1a8a72 22a084 2cb494 50cca8")
WHITE = Mat("8a90a8 b8bccc dcdfe6 f2f3f2 ffffff")


def win(m, x, z, w, h, y, fr, sill=None):
    m.box(x - 1, y, z - 1, x + w + 1, y + .5, z + h + 1, fr)
    m.box(x, y + .5, z, x + w, y + .7, z + h, GLASS_M)
    if sill:
        m.box(x - 1, y, z - 2, x + w + 1, y + 1.4, z - 1, sill)


def door(m, x, w, h, y, fr, dr, z=0):
    m.box(x - 1, y, z, x + w + 1, y + .5, z + h + 1, fr)
    m.box(x, y + .5, z, x + w, y + .8, z + h, dr)
    m.box(x + w - 1.6, y + .8, z + h / 2 - .5, x + w - .6, y + 1, z + h / 2 + .5, GOLD)


def arch(m, x, w, h, y, fr, dr, z=0):
    """A round-topped door: stacked slices."""
    r = w / 2
    for e, mt, dy in ((1, fr, 0), (0, dr, .5)):
        m.box(x - e, y + dy, z, x + w + e, y + dy + .4, z + h - r, mt)
        R = r + e
        for k in range(int(R) + 1):
            hw = math.sqrt(max(0, R * R - k * k))
            m.box(x + r - hw, y + dy, z + h - r + k, x + r + hw, y + dy + .4, z + h - r + k + 1, mt)


def cross(m, x, z, y, s=1, disc=WHITE, mt=TEAL):
    """The healer's sign, a teal cross on a white disc that faces us, centred at x, z."""
    for k in range(-5 * s, 5 * s + 1):
        hw = math.sqrt(max(0, (5.4 * s) ** 2 - k * k))
        m.box(x - hw, y, z + k - .5, x + hw, y + .4, z + k + .5, disc)
    m.box(x - 1, y + .4, z - 3.5, x + 1, y + .7, z + 3.5, mt); m.box(x - 3.5, y + .4, z - 1, x + 3.5, y + .7, z + 1, mt)


def flame(m, x, y, z, s=1.0):
    m.lathe(x, y, [(1.6 * s, z), (2.6 * s, z + 2 * s), (1.6 * s, z + 5 * s), (.2, z + 8 * s)], FIRE1, 10)
    m.lathe(x, y + 1.6 * s, [(1.0 * s, z), (1.5 * s, z + 1.6 * s), (.2, z + 4.6 * s)], FIRE2, 8)


def logs(m, x, y, bark, end, n=3, L=9):
    for row in range(n - 1, -1, -1):
        for k in range(row + 1):
            cx, z = x + k * 5 + (n - 1 - row) * 2.5, (n - 1 - row) * 4.2
            pts = [(cx + 2.4 * math.cos(a * math.pi / 5), z + 2.4 + 2.4 * math.sin(a * math.pi / 5)) for a in range(10)]
            for i in range(10):
                (a, b), (c, d) = pts[i], pts[(i + 1) % 10]
                m.quad((a, y - L, b), (c, y - L, d), (c, y, d), (a, y, b), bark)
            m.poly([(a, y, b) for a, b in pts], end)


def flag(m, x, y, z, mt, pole, h=10, w=7, d=5):
    m.box(x, y, z, x + 1, y + 1, z + h, pole); m.box(x + 1, y, z + h - d, x + 1 + w, y + .5, z + h, mt)


def posts(m, xs, y, z0, z1, mt, r=1):
    for x in xs:
        m.box(x - r, y - r, z0, x + r, y + r, z1, mt)


def crown_tree(m, leaf, trunk, kind="round", x=8, y=9):
    m.cyl(x, y, 1.8, 0, 8, trunk, n=8)
    if kind == "round":
        for dx, dy, z, r in ((0, 0, 7, 7), (-4.4, 1.6, 7, 4.8), (4.6, 1, 7.4, 4.8), (.4, 0, 12.4, 5.2)):
            m.lathe(x + dx, y + dy, [(r * math.cos(a), z + r * .74 * (1 + math.sin(a))) for a in [math.pi * (k / 8 - .5) for k in range(9)]], leaf, 14, None, .75)
    elif kind == "ball":
        r = 7.5
        m.lathe(x, y, [(max(.1, r * math.cos(a)), 7 + r * .78 * (1 + math.sin(a))) for a in [math.pi * (k / 10 - .5) for k in range(11)]], leaf, 18, None, .72)
    elif kind == "pine":
        for z, r, h in ((5, 8, 10), (11, 6.4, 9), (17, 4.6, 9)):
            m.cone(x, y, r, z, z + h, leaf, 12, eave=1)
    elif kind == "cypress":
        m.lathe(x, y, [(1.5, 3), (3.6, 8), (3.4, 16), (2, 23), (.2, 28)], leaf, 10)
    elif kind == "flat":
        m.lathe(x, y, [(3, 11), (9, 14), (8, 16.4), (.3, 18)], leaf, 14, None, .7); m.lathe(x - 4, y + 2, [(2, 8), (5, 10), (4, 12), (.3, 13)], leaf, 12, None, .7)
    elif kind == "blossom":
        for dx, dy, z, r in ((-4, 0, 9, 4.6), (4, 1, 8, 4.6), (0, -1, 13, 5), (1, 3, 7, 4)):
            m.lathe(x + dx, y + dy, [(r * math.cos(a), z + r * .7 * (1 + math.sin(a))) for a in [math.pi * (k / 8 - .5) for k in range(9)]], leaf, 12)
    return m


ROOF = Mat("451d35 782b3b ab4238 d5643d ef9054 fcc283", "shingle", .8)
BLUE = Mat("1e285a 2a478a 3a70b8 589cda 90caee d4eefa", "shingle", .8)
WALL = Mat("67525f 9b7f78 c9ad93 e7d2b0 f7ecd0 fffbea")
WOOD = Mat("35202e 573338 7e4c3a a86d45 cb935c e9c086")
PLANK = Mat("35202e 573338 7e4c3a a86d45 cb935c e9c086", "plank")
PROOF = Mat("35202e 573338 7e4c3a a86d45 cb935c e9c086", "plank", .9)      # a roof of planks
LOG = Mat("35202e 573338 7e4c3a a86d45 cb935c e9c086", "log", .9)
DARK = Mat("1e1828 2a2030 35202e 402838 402838")
PALE = Mat("7e4c3a a86d45 cb935c e9c086 fbe6b8")
BASE = Mat("2f2f49 4f4f6a 75758c 9d9da8 c4c2bd e8e3d2", "stone")
STONE = Mat("2f2f49 4f4f6a 75758c 9d9da8 c4c2bd e8e3d2")
STRAW = Mat("4b2f33 7a5038 a87a3e d0a24a eccb6c fce9a2", "thatch")
MARBLE = Mat("6c6a86 9c9ab0 c8c4c8 e6e0d6 f6f1e4 ffffff")
SANDST = Mat("5c4250 8c6a5c bc9872 dcc090 f0deb0 fcf4d4", "stone", .8)
FLOW = Mat("b03a5c d8506a f0788a f8b0a8 ffe0c0", "leaf", 1.2)
LEAFM = Mat("15303b 1d4c40 2c7043 4c9747 85bb4e c6dd6c", "leaf")
ROOFS = (ROOF, BLUE, STRAW, PROOF)


def frame(m, x0, x1, y, z0, z1, xs=()):
    """Timber: corner posts, a top beam and more posts at xs."""
    for x in (x0, x1 - 1.4, *xs):
        m.box(x, y, z0, x + 1.4, y + .6, z1, WOOD)
    m.box(x0, y, z1 - 1.4, x1, y + .6, z1, WOOD)


def hut(m):
    m.box(5, 12, 0, 27, 29, 3, BASE); m.box(6, 13, 3, 26, 28, 14, WALL); frame(m, 6, 26, 28, 3, 14)
    m.gable(6, 13, 26, 28, 14, 14, STRAW, WALL, "y", over=3, thick=2.6)
    door(m, 13.5, 5, 9, 28.4, WOOD, PLANK); win(m, 8.5, 6, 3, 4, 28.6, WOOD); win(m, 21, 6, 3, 4, 28.6, WOOD); win(m, 14.5, 16, 3, 4, 28.4, WOOD)
    m.box(21, 15, 14, 25, 19, 30, BASE); m.box(8, 29, 0, 12, 30.5, 2.5, FLOW)


def cottage_w(m):
    m.box(3, 10, 0, 45, 28, 3, BASE); m.box(4, 11, 3, 44, 27, 14, WALL); frame(m, 4, 44, 27, 3, 14, (34,))
    m.gable(4, 11, 44, 27, 14, 13, ROOF, WALL, "x", over=3, thick=2)
    m.box(8, 20, 0, 24, 30, 17, WALL); frame(m, 8, 24, 30, 0, 17); m.gable(8, 16, 24, 30, 17, 12, ROOF, WALL, "y", over=2.5, thick=2)
    door(m, 13.5, 5, 9, 30.4, WOOD, PLANK); win(m, 14, 16, 4, 5, 30.4, WOOD)
    for x in (28, 38):
        win(m, x, 6, 4, 4, 27.4, WOOD, FLOW)
    m.box(35, 12, 14, 40, 17, 36, BASE); m.box(34, 11, 34, 41, 18, 36, BASE)


def cottage_t(m):
    m.box(3, 12, 0, 29, 44, 3, BASE); m.box(4, 13, 3, 28, 43, 18, WALL); frame(m, 4, 28, 43, 3, 18); m.box(4, 43, 11, 28, 43.6, 12.4, WOOD)
    m.gable(4, 13, 28, 43, 18, 17, ROOF, WALL, "y", over=3, thick=2)
    m.box(17, 40, 0, 27, 46.5, 9, WALL); m.gable(17, 40, 27, 46.5, 9, 5, ROOF, WALL, "y", over=1.6, thick=1.6); door(m, 19.5, 5, 8, 46.8, WOOD, PLANK)
    win(m, 8, 5, 4, 4, 43.6, WOOD, FLOW)
    win(m, 14, 19, 4, 5, 43.4, WOOD); m.box(6, 17, 18, 11, 22, 40, BASE); m.box(5, 16, 38, 12, 23, 40, BASE)


def manor(m):
    m.box(3, 14, 0, 45, 42, 4, BASE); m.box(4, 15, 4, 44, 41, 21, WALL); frame(m, 4, 44, 41, 4, 21)
    m.box(4, 41, 12, 44, 41.8, 13.4, WOOD); m.gable(4, 15, 44, 41, 21, 15, ROOF, WALL, "x", over=3, thick=2)
    m.box(27, 30, 0, 43, 46, 25, WALL); m.box(26.5, 30, 0, 43.5, 46.5, 4, BASE); frame(m, 27, 43, 46, 4, 25); m.box(27, 46, 14, 43, 46.8, 15.4, WOOD)
    m.gable(27, 24, 43, 46, 25, 13, ROOF, WALL, "y", over=2.5, thick=2)
    m.cyl(9.5, 38, 6.4, 0, 27, WALL, n=16); m.cyl(9.5, 38, 6.9, 0, 5, BASE, n=16); m.cone(9.5, 38, 9, 27, 47, ROOF, 16, eave=1)
    door(m, 18.5, 6, 11, 41.6, WOOD, PLANK); m.box(17, 42, 0, 26, 45, 2, BASE)
    win(m, 32.5, 17, 5, 5, 46.4, WOOD); win(m, 30, 6, 3, 5, 46.4, WOOD, FLOW); win(m, 37, 6, 3, 5, 46.4, WOOD, FLOW); win(m, 20, 15, 4, 4, 41.4, WOOD)
    win(m, 8, 16, 3, 5, 44.2, WOOD); win(m, 8, 7, 3, 4, 44.2, WOOD)
    m.box(19, 17, 21, 24, 22, 45, BASE); m.box(18, 16, 43, 25, 23, 45, BASE)


def lumber(m):
    m.box(3, 10, 0, 21, 27, 13, LOG); m.gable(3, 10, 21, 27, 13, 11, PROOF, LOG, "y", over=2.5, thick=2)
    door(m, 6, 5, 9, 27.2, WOOD, DARK); win(m, 14, 5, 4, 4, 27.2, WOOD)
    m.box(28, 25, 0, 30, 27, 10, WOOD); m.quad((20, 10, 13), (31, 10, 9), (31, 28, 9), (20, 28, 13), PROOF)
    logs(m, 22.5, 27, WOOD, PALE, 2, 8)


def granary(m):
    for y in (27, 13):
        for x in (7, 25):
            m.box(x - 2, y - 2, 0, x + 2, y + 2, 5, BASE)
    m.box(4, 11, 5, 28, 28, 19, PLANK); m.box(3.5, 10.5, 5, 28.5, 28.5, 6.5, WOOD); m.gable(4, 11, 28, 28, 19, 14, STRAW, PLANK, "y", over=3, thick=3)
    door(m, 13, 6, 9, 28.4, WOOD, DARK, 6.5); m.quad((13, 28, 6), (19, 28, 6), (19, 31.5, 0), (13, 31.5, 0), WOOD); m.box(14.5, 28.2, 21, 17.5, 29, 25, DARK)


def shrine(m):
    m.lathe(16, 18.5, [(13.4, 0), (13.4, 3)], STONE, 24, STONE, .84); m.lathe(16, 18.5, [(11.4, 3), (11.4, 5)], MARBLE, 24, MARBLE, .84)
    m.lathe(16, 17.5, [(9.6, 5), (9.6, 5.3)], NIGHT, 24, NIGHT, .84)      # a dark floor, so that the fire shows
    for a in (0, 40, 140, 180):
        m.cyl(16 + 9.4 * math.cos(math.radians(a)), 18.5 + 7.4 * math.sin(math.radians(a)), 1.5, 5, 21, MARBLE, n=8)
    m.box(12.6, 18, 5, 19.4, 23, 7, STONE); flame(m, 16, 21, 7, 1.5)
    m.lathe(16, 18.5, [(11.8, 21), (11.8, 23)], MARBLE, sy=.84); m.cone(16, 18.5, 13, 23, 34, BLUE, 20, eave=1); m.dome(16, 18.5, 1.9, 33.5, GOLD, 3)


NIGHT = Mat("1c2248 232a56 2a3264 323c74 323c74")


def infirmary(m):
    m.box(3, 11, 0, 29, 27, 3, BASE); m.box(4, 12, 3, 28, 26, 14, WALL); m.gable(4, 12, 28, 26, 14, 11, BLUE, WALL, "x", over=3, thick=2)
    m.box(9, 18, 0, 23, 29, 16, WALL); frame(m, 9, 23, 29, 0, 16); m.gable(9, 14, 23, 29, 16, 12, BLUE, WALL, "y", over=2.5, thick=2)
    door(m, 13, 6, 9, 29.6, WOOD, BLUE); cross(m, 16, 17.5, 29.8)


def infirmary_w(m):
    m.box(3, 11, 0, 45, 27, 3, BASE); m.box(4, 12, 3, 44, 26, 15, WALL); frame(m, 4, 44, 26, 3, 15); m.gable(4, 12, 44, 26, 15, 12, BLUE, WALL, "x", over=3, thick=2)
    m.box(16, 18, 0, 32, 29.4, 17, WALL); frame(m, 16, 32, 29.4, 0, 17); m.gable(16, 14, 32, 29.4, 17, 13, BLUE, WALL, "y", over=2.5, thick=2)
    door(m, 21, 6, 9, 29.8, WOOD, BLUE); cross(m, 24, 18.5, 30)
    for x in (8, 37):
        win(m, x, 6, 4, 4, 26.6, WOOD, FLOW)


def well(m):
    m.cyl(8, 9.6, 6.6, 0, 6, BASE, BASE); m.cyl(8, 9.6, 4.6, 6, 6.2, WATER)
    for x in (2.6, 13.4):
        m.box(x - 1, 8, 5, x + 1, 10, 15, WOOD)
    m.gable(2, 5, 14, 11, 13.6, 6, ROOF, WOOD, "y", over=1.5, thick=1.4); m.box(7, 9, 9, 9, 11, 12, WOOD)


def fish_hut(m):
    m.box(2, 6, 0, 14, 14, 8, PLANK); m.gable(2, 6, 14, 14, 8, 5, BLUE, PLANK, "y", over=2, thick=1.8); door(m, 5, 4, 7, 14.3, WOOD, DARK); win(m, 10.4, 4, 2, 3, 14.3, WOOD)


# ------------------------------------------------------------------ the monuments (48 x 48)
def pyramid(m):
    for k in range(6):
        i = 1 + k * 3.4; m.box(i, 3 + i * .92, k * 6, 48 - i, 47 - i * .92, k * 6 + 6, SANDST)
    m.rings([[(24 - 4, 24 - 4, 36), (24 + 4, 24 - 4, 36), (24 + 4, 24 + 4, 36), (24 - 4, 24 + 4, 36)], [(24 - .2, 24 - .2, 45), (24 + .2, 24 - .2, 45), (24 + .2, 24 + .2, 45), (24 - .2, 24 + .2, 45)]], GOLD)
    n = 24
    for k in range(n):                                # the stair up the front
        y = 50 - k * .66; m.box(19.6, y - 1.6, 0, 28.4, y, k * 1.25 + 1.2, MARBLE if k % 2 else STONE)
    m.box(20.5, 28, 30, 27.5, 33.6, 36, SANDST); m.box(22, 33.6, 30, 26, 34, 35, DARK)
    for x in (13, 35):
        flame(m, x, 42.6, 6, 1)


def circle(m):
    m.cyl(24, 26, 22, 0, 1.6, STONE, n=28); m.cyl(24, 26, 14, 1.6, 2.4, Mat("15303b 1d4c40 2c7043 4c9747 85bb4e c6dd6c"), n=24)
    for a in range(0, 360, 36):
        t = math.radians(a + 18); x, y = 24 + 18 * math.cos(t), 26 + 15.5 * math.sin(t); h = 21 if math.sin(t) < 0 else 13
        m.lathe(x, y, [(3.3, 1), (3, h * .7), (2, h)], BASE, 7)
    for x in (13.5, 25.5):                            # two gates with lintels at the back
        m.box(x - 1.5, 8, 21, x + 11, 13, 25, BASE)
    m.box(18, 22, 2.4, 30, 30, 8, BASE); m.box(17, 21, 8, 31, 31, 10, MARBLE); flame(m, 24, 26, 10, 2)


def great_tree(m):
    bark = Mat("35202e 573338 7e4c3a a86d45 cb935c e9c086", "plank", 1.1)
    m.lathe(24, 28, [(13, 0), (9, 3), (7, 9), (6.6, 22), (9, 30)], bark, 16)
    for a in (25, 65, 115, 155):
        x, y = 24 + 13 * math.cos(math.radians(a)), 28 + 12 * math.sin(math.radians(a)); m.lathe(x, y, [(3.6, 0), (2, 3), (.4, 8)], bark, 8)
    for x, y, z, r in ((24, 24, 34, 15), (11, 27, 28, 10), (37, 27, 28, 10), (16, 20, 42, 10), (32, 20, 42, 10), (24, 31, 30, 10), (24, 20, 50, 8)):
        m.lathe(x, y, [(max(.1, r * math.cos(t)), z + r * .72 * math.sin(t)) for t in [math.pi * (k / 8 - .5) for k in range(9)]], LEAFM, 16, None, .75)
    arch(m, 20, 8, 11, 36.6, WOOD, FIRE2)
    for x, z in ((10, 17), (38, 17), (15, 25), (33, 25)):
        m.box(x, 37, z, x + 2.4, 39, z + 3, FIRE2); m.box(x + .8, 37.6, z + 3, x + 1.6, 38.4, z + 6, DARK)


def obelisk(m):
    for k, (i, h) in enumerate(((2, 3), (7, 3), (12, 4))):
        z = (0, 3, 6)[k]; m.box(i, 6 + i * .9, z, 48 - i, 47 - i * .9, z + h, BASE if k % 2 else STONE)
    sq = lambda r, z: [(24 - r, 26 - r, z), (24 + r, 26 - r, z), (24 + r, 26 + r, z), (24 - r, 26 + r, z)]
    m.rings([sq(7, 10), sq(7, 14)], MARBLE, MARBLE); m.rings([sq(5.4, 14), sq(4, 50)], MARBLE); m.rings([sq(4.6, 50), sq(.2, 59)], GOLD)
    for z in (19, 27, 35, 43):
        m.box(22.4, 30, z, 25.6, 31.6, z + 3, BLUE_FLAT)
    for x in (8, 40):
        for y in (13, 41):
            m.box(x - 2, y - 2, 0, x + 2, y + 2, 6, BASE); flame(m, x, y, 6, .8)


BLUE_FLAT = Mat("2a478a 3a70b8 589cda 90caee d4eefa")


def temple(m):
    for k in range(3):
        m.box(1 + k * 2, 5 + k, k * 2, 47 - k * 2, 46.5 - k * 2, k * 2 + 2, MARBLE)
    m.box(9, 11, 6, 39, 34, 25, WALL)
    for x in (7.6, 14.6, 33.4, 40.4):
        m.cyl(x, 38, 2.2, 6, 25, MARBLE, n=10)
    m.box(4.5, 10, 25, 43.5, 41, 28, MARBLE); m.gable(5, 11, 43, 41, 28, 13, ROOF, MARBLE, "y", over=2.6, thick=2.4)
    arch(m, 19.5, 9, 14, 34.4, WOOD, FIRE2, 6); m.dome(24, 24, 3, 43, GOLD, 5)
    for k in range(-3, 4):
        hw = math.sqrt(max(0, 10.5 - k * k)); m.box(24 - hw, 41, 34 + k - .5, 24 + hw, 41.6, 34 + k + .5, GOLD)
    for x in (1.5, 42.5):
        m.box(x, 42, 0, x + 4, 46, 6, BASE); m.dome(x + 2, 44, 2.6, 6, LEAFM, 4)


# ------------------------------------------------------------------ stairs: flights of stone steps cut into the bank, from the higher tile (left out) down
def stairs(m, way):
    if way == "s":
        for k in range(5):
            m.box(3, 0, 0, 13, 2 + k * 2.4, 10 - k * 2, STEP)
        for x in (1, 13):
            m.poly([(x, 0, 11), (x + 2, 0, 11), (x + 2, 13, 1.6), (x, 13, 1.6)], STONE); m.quad((x, 13, 0), (x + 2, 13, 0), (x + 2, 13, 1.6), (x, 13, 1.6), STONE)
    elif way == "n":                                  # away from us, over the lip: only the treads show, lower ones darker
        for k in range(4):
            m.box(3, -k * 2 - 2, 0, 13, -k * 2, .1, STEPS_N[k])
        for x in (1, 13):
            m.box(x, -8, 0, x + 2, 1, 2, STONE)
    else:                                             # east: down to the right, a low wall on our side
        for k in range(5):
            m.box(k * 3, 3, 0, k * 3 + 3, 12, 7.8 - k * 1.8, STONE); m.box(k * 3, 3, 7.8 - k * 1.8, k * 3 + 3, 12.4, 8.8 - k * 1.8, STEP)


STEPS_N = [Mat(" ".join([c] * 2)) for c in ("f4e8cc", "dccab0", "c4b09c", "a08c88")]
STEP = Mat("5c4a5c 8a7474 b8a292 dccab0 f4e8cc fffaea")

MODELS = {"HUT": (hut, 32, 32), "COTW": (cottage_w, 48, 32), "COTT": (cottage_t, 32, 48), "MANOR": (manor, 48, 48),
          "INF": (infirmary, 32, 32), "INFW": (infirmary_w, 48, 32), "LUMBER": (lumber, 32, 32), "GRANARY": (granary, 32, 32), "SHRINE": (shrine, 32, 32),
          "WELL": (well, 16, 16), "FISHHUT": (fish_hut, 16, 16),
          "MON0": (pyramid, 48, 48), "MON1": (circle, 48, 48), "MON2": (great_tree, 48, 48), "MON3": (obelisk, 48, 48), "MON4": (temple, 48, 48)}


def paint(fn, W, H, *a, shadow=True):
    """Renders a model. Returns a canvas whose origin is the top left of the footprint; the tag "roof" marks what snow lies on."""
    m = Model(); m.roof = ROOFS if fn not in (great_tree,) else (LEAFM,)
    if fn in (pyramid, circle, obelisk):
        m.roof = (SANDST, BASE, STONE)
    fn(m, *a)
    c = Cv(W + 30, H + 74, -10, -66)
    px = render(m, c.w, c.h, 10, 66, shadow=shadow)
    for y in range(c.h):
        for x in range(c.w):
            c.p[y][x] = px[y][x]; c.tag[y][x] = "roof" if render.roof[y][x] else None
    return cut_shadow(c, W + 7, H + 3)


def cut_shadow(c, right, bottom):
    """A shadow reaches at most to column right and 3 px below the footprint: longer ones cost flash and fall on the neighbours."""
    from art_base import SHADOW
    for y in range(c.h):
        for x in range(c.w):
            if c.p[y][x] == SHADOW and (x + c.ox >= right or y + c.oy >= bottom):
                c.p[y][x] = None
    return c
