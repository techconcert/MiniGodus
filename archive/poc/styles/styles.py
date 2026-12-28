"""Ten art styles for the buildings and props of MiniGodus. Every function models one thing on its real footprint (16 px per tile)."""
import math
from r3 import Mat, Model

GLASS_M = Mat("222222", em="glass")
GOLD = Mat("6b3a2a a8622c dd9a34 f8cf55 fff0a0")
FIRE1 = Mat("d9502a d9502a f07830 f07830 f8a040", em=True)
FIRE2 = Mat("ffe070 ffe070 fff0a0 fff0a0 fffbd8", em=True)
WATER = Mat("2a5c9c 2a5c9c 3f86c8 5fb0e4 a8dcf4")
TEAL = Mat("127a64 1a8a72 22a084 2cb494 50cca8")
WHITE = Mat("8a90a8 b8bccc dcdfe6 f2f3f2 ffffff")
SIZE = dict(hut=(32, 32), cottage=(48, 32), manor=(48, 48), lumber=(32, 32), granary=(32, 32), shrine=(32, 32), infirmary=(32, 32),
            well=(16, 16), tent=(16, 16), tree=(16, 16), fence=(32, 8), lamp=(8, 8), stack=(16, 12))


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


class Style:
    name = note = ""
    opts = {}
    tree = "round"

    def make(self, kind):
        m = Model()
        getattr(self, kind)(m)
        return m

    # props that most styles share, in their own materials
    def fence(self, m):
        for x in (2, 12, 22, 30):
            m.box(x - 1, 4, 0, x + 1, 6, 9, self.wood)
        m.box(0, 4.5, 2, 32, 5.5, 4, self.wood); m.box(0, 4.5, 6, 32, 5.5, 8, self.wood)

    def tent(self, m):
        m.gable(3, 6, 13, 15, 0, 12, self.cloth, self.cloth2, "y", over=1.5, thick=1)
        m.poly([(6, 15.6, 0), (10, 15.6, 0), (8, 15.6, 8)], self.dark)
        m.box(7.5, 2, 13, 8.5, 16.4, 14.6, self.wood)

    def well(self, m):
        m.cyl(8, 9, 6.6, 0, 6, self.base, self.base); m.cyl(8, 9, 4.6, 6, 6.2, WATER)
        posts(m, (2.5, 13.5), 9, 5, 15, self.wood); self.wellroof(m)
        m.box(7, 9, 9, 9, 11, 12, self.wood)

    def wellroof(self, m):
        m.gable(2, 5, 14, 11, 13.6, 6, self.roof, self.wood, "y", over=1.5, thick=1.4)

    def lamp(self, m):
        m.box(3, 3, 0, 5, 5, 10, self.wood); m.box(1.6, 1.6, 10, 6.4, 6.4, 14, FIRE2); m.cone(4, 4, 4, 14, 17, self.roof, 8)

    def stack(self, m):
        logs(m, 3, 11, getattr(self, "bark", self.wood), self.pale, 2, 2.4)

    def treeprop(self, m):
        crown_tree(m, self.leaf, self.wood, self.tree)


# ------------------------------------------------------------------ 1
class Storybook(Style):
    name = "Storybook village"
    note = "Steep clay roofs, timber frames, crooked chimneys and flower boxes. The closest to the first test, with real depth."
    roof = Mat("451d35 782b3b ab4238 d5643d ef9054 fcc283", "shingle", .8)
    wall = Mat("67525f 9b7f78 c9ad93 e7d2b0 f7ecd0 fffbea")
    wood = Mat("35202e 573338 7e4c3a a86d45 cb935c e9c086"); dark = Mat("1e1828 2a2030 35202e 402838 402838")
    pale = Mat("7e4c3a a86d45 cb935c e9c086 fbe6b8")
    base = Mat("2f2f49 4f4f6a 75758c 9d9da8 c4c2bd e8e3d2", "stone"); straw = Mat("4b2f33 7a5038 a87a3e d0a24a eccb6c fce9a2", "thatch")
    plank = Mat("35202e 573338 7e4c3a a86d45 cb935c e9c086", "plank"); logw = Mat("35202e 573338 7e4c3a a86d45 cb935c e9c086", "log", .9)
    cloth = Mat("6d5a72 9d8a92 cbbcac e9dfc6 faf5e2 ffffff"); cloth2 = Mat("6d5a72 9d8a92 cbbcac d8ccb4 e9dfc6 faf5e2")
    blue = Mat("1e285a 2a478a 3a70b8 589cda 90caee d4eefa", "shingle", .8)
    leaf = Mat("15303b 1d4c40 2c7043 4c9747 85bb4e c6dd6c", "leaf"); flow = Mat("b03a5c d8506a f0788a f8b0a8 ffe0c0", "leaf", 1.2)

    def frame(self, m, x0, x1, y, z0, z1, xs=(), brace=True):
        for x in (x0, x1 - 1.4, *xs):
            m.box(x, y, z0, x + 1.4, y + .6, z1, self.wood)
        m.box(x0, y, z1 - 1.4, x1, y + .6, z1, self.wood)

    def hut(self, m):
        m.box(5, 12, 0, 27, 29, 3, self.base); m.box(6, 13, 3, 26, 28, 14, self.wall); self.frame(m, 6, 26, 28, 3, 14)
        m.gable(6, 13, 26, 28, 14, 14, self.straw, self.wall, "y", over=3, thick=2.6)
        door(m, 13.5, 5, 9, 28.4, self.wood, self.plank); win(m, 8.5, 6, 3, 4, 28.6, self.wood); win(m, 21, 6, 3, 4, 28.6, self.wood); win(m, 14.5, 16, 3, 4, 28.4, self.wood)
        m.box(21, 15, 14, 25, 19, 30, self.base); m.box(8, 29, 0, 12, 30.5, 2.5, self.flow)

    def cottage(self, m):
        m.box(3, 10, 0, 45, 28, 3, self.base); m.box(4, 11, 3, 44, 27, 14, self.wall); self.frame(m, 4, 44, 27, 3, 14, (34,))
        m.gable(4, 11, 44, 27, 14, 13, self.roof, self.wall, "x", over=3, thick=2)
        m.box(8, 20, 0, 24, 30, 17, self.wall); self.frame(m, 8, 24, 30, 0, 17); m.gable(8, 16, 24, 30, 17, 12, self.roof, self.wall, "y", over=2.5, thick=2)
        door(m, 13.5, 5, 9, 30.4, self.wood, self.plank); win(m, 14, 16, 4, 5, 30.4, self.wood)
        for x in (28, 38):
            win(m, x, 6, 4, 4, 27.4, self.wood, self.flow)
        m.box(35, 12, 14, 40, 17, 36, self.base); m.box(34, 11, 34, 41, 18, 36, self.base)

    def manor(self, m):
        m.box(3, 14, 0, 45, 42, 4, self.base); m.box(4, 15, 4, 44, 41, 21, self.wall); self.frame(m, 4, 44, 41, 4, 21)
        m.box(4, 41, 12, 44, 41.8, 13.4, self.wood)
        m.gable(4, 15, 44, 41, 21, 15, self.roof, self.wall, "x", over=3, thick=2)
        m.box(27, 30, 0, 43, 46, 25, self.wall); m.box(26.5, 30, 0, 43.5, 46.5, 4, self.base); self.frame(m, 27, 43, 46, 4, 25); m.box(27, 46, 14, 43, 46.8, 15.4, self.wood)
        m.gable(27, 24, 43, 46, 25, 13, self.roof, self.wall, "y", over=2.5, thick=2)
        m.cyl(9.5, 38, 6.4, 0, 27, self.wall, n=16); m.cyl(9.5, 38, 6.9, 0, 5, self.base, n=16); m.cone(9.5, 38, 9, 27, 47, self.roof, 16, eave=1)
        door(m, 18.5, 6, 11, 41.6, self.wood, self.plank); m.box(17, 42, 0, 26, 45, 2, self.base)
        win(m, 32.5, 17, 5, 5, 46.4, self.wood); win(m, 30, 6, 3, 5, 46.4, self.wood, self.flow); win(m, 37, 6, 3, 5, 46.4, self.wood, self.flow); win(m, 20, 15, 4, 4, 41.4, self.wood)
        win(m, 8, 16, 3, 5, 44.2, self.wood); win(m, 8, 7, 3, 4, 44.2, self.wood)
        m.box(19, 17, 21, 24, 22, 45, self.base); m.box(18, 16, 43, 25, 23, 45, self.base)

    def lumber(self, m):
        m.box(3, 10, 0, 21, 27, 13, self.logw); m.gable(3, 10, 21, 27, 13, 11, self.plank, self.logw, "y", over=2.5, thick=2)
        door(m, 6, 5, 9, 27.2, self.wood, self.dark); win(m, 14, 5, 4, 4, 27.2, self.wood)
        posts(m, (29,), 26, 0, 10, self.wood); m.quad((20, 10, 13), (31, 10, 9), (31, 28, 9), (20, 28, 13), self.plank)
        logs(m, 23, 26, self.wood, self.pale, 2, 5)

    def granary(self, m):
        posts(m, (7, 25), 27, 0, 5, self.base, 2); posts(m, (7, 25), 13, 0, 5, self.base, 2)
        m.box(4, 11, 5, 28, 28, 19, self.plank); m.box(3.5, 10.5, 5, 28.5, 28.5, 6.5, self.wood)
        m.gable(4, 11, 28, 28, 19, 14, self.straw, self.plank, "y", over=3, thick=3)
        door(m, 13, 6, 9, 28.4, self.wood, self.dark, 6.5); m.quad((13, 28, 6), (19, 28, 6), (19, 33, 0), (13, 33, 0), self.wood); m.box(14.5, 28.2, 21, 17.5, 29, 25, self.dark)

    def shrine(self, m):
        m.cyl(16, 19, 13.5, 0, 2.5, self.base); m.cyl(16, 19, 11, 2.5, 4.5, self.cloth)
        for a in range(30, 390, 60):
            m.cyl(16 + 9 * math.cos(math.radians(a)), 19 + 9 * math.sin(math.radians(a)), 1.3, 4.5, 19, self.cloth, n=8)
        flame(m, 16, 19, 5, 1.3); m.lathe(16, 19, [(11.4, 19), (11.4, 21)], self.cloth, sy=.8); m.cone(16, 19, 12.6, 21, 33, self.blue, 20, eave=1); m.dome(16, 19, 1.8, 32.5, GOLD, 3)

    def infirmary(self, m):
        m.box(3, 11, 0, 29, 27, 3, self.base); m.box(4, 12, 3, 28, 26, 14, self.wall); m.gable(4, 12, 28, 26, 14, 11, self.blue, self.wall, "x", over=3, thick=2)
        m.box(9, 18, 0, 23, 29, 16, self.wall); self.frame(m, 9, 23, 29, 0, 16); m.gable(9, 14, 23, 29, 16, 12, self.blue, self.wall, "y", over=2.5, thick=2)
        door(m, 13, 6, 9, 29.6, self.wood, self.blue); cross(m, 16, 17.5, 29.8)


# ------------------------------------------------------------------ 2
class Clay(Style):
    name = "Soft clay"
    note = "Smooth pastel shapes with no outlines, like a tabletop model. The nearest to the look of Godus itself."
    opts = dict(outline=0, crease=.5, edge=.6, contrast=.85)
    tree = "ball"
    wall = Mat("a88a9c c8a8a8 e4c8b8 f4e0cc fcf0e0 fffaf0"); roof = Mat("a84c5c cc6466 e88274 f6a284 fcc09c ffdcbc"); roof2 = Mat("3c7a94 4e98aa 68b6ba 8cd0c8 b4e4d8 d8f4e8")
    roof3 = Mat("b07a48 d09a50 ecbc62 f8d480 fce6a4 fff4cc"); base = Mat("7c7494 9a92aa b8b0c0 d2cad2 e6e0e2 f6f2f0"); wood = Mat("7a5660 986c68 b88674 d0a288 e4c0a4 f4dcc4")
    dark = Mat("4c4462 4c4462 5a5070 685c7c 685c7c"); pale = Mat("d0a288 e4c0a4 f4dcc4 fcecd8 fff6ea"); cloth = roof2; cloth2 = Mat("3c7a94 4e98aa 5aa6b0 68b6ba 7cc4c0 8cd0c8")
    leaf = Mat("3c8478 4c9c7c 66b684 8acc8c b4e09c dcf0b8")
    plain = Mat("a88a9c c8a8a8 e4c8b8 f4e0cc fcf0e0 fffaf0")

    def rbox(self, m, x0, y0, z0, x1, y1, z1, mt, r=3, top=None):
        c = []
        for (cx, cy, a0) in ((x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180), (x1 - r, y0 + r, 270)):
            c += [(cx + r * math.cos(math.radians(a0 + k * 22.5)), cy + r * math.sin(math.radians(a0 + k * 22.5))) for k in range(5)]
        mx, my = (x0 + x1) / 2, (y0 + y1) / 2
        sh = lambda f, z: [(mx + (x - mx) * f, my + (y - my) * f, z) for x, y in c]
        m.rings([sh(1, z0), sh(1, z1 - 1.5), sh(.97, z1 - .5), sh(.9, z1)], mt, top)

    def hut(self, m):
        m.cyl(16, 19, 11, 0, 12, self.wall); m.lathe(16, 19, [(12, 10.5), (13.6, 12), (12.8, 15), (9.6, 19), (4, 22), (.2, 22.6)], self.roof, sy=.78)
        arch(m, 13, 6, 9, 29.4, self.wall, self.dark); m.cyl(16, 19, 1.6, 21.6, 25, self.wall)

    def cottage(self, m):
        self.rbox(m, 3, 10, 0, 31, 28, 14, self.wall, 5); m.lathe(17, 19, [(15.5, 12.5), (16.6, 14), (15, 18), (10, 22.6), (.3, 24.6)], self.roof, sy=.7)
        self.rbox(m, 28, 14, 0, 46, 30, 10, self.wall, 5); m.dome(37, 22, 9.4, 9.5, self.roof3, 8)
        arch(m, 13, 6, 9, 28.2, self.wall, self.dark); win(m, 35, 4, 4, 4, 30.1, self.wall); win(m, 23, 5, 3.5, 4, 27.8, self.wall); win(m, 6.5, 5, 3, 4, 27.4, self.wall)

    def manor(self, m):
        self.rbox(m, 2, 10, 0, 46, 44, 5, self.base, 7); self.rbox(m, 5, 14, 5, 43, 40, 17, self.wall, 6); m.lathe(24, 27, [(20, 15.5), (21.4, 17), (19, 22), (12, 28)], self.roof, sy=.68, cap=self.roof)
        self.rbox(m, 14, 19, 26, 34, 34, 37, self.wall, 5); m.lathe(24, 26.5, [(11, 35.6), (12.4, 37), (10.4, 41.5), (5, 46), (.2, 48)], self.roof2, sy=.82)
        arch(m, 20.5, 7, 11, 40.2, self.wall, self.dark, 5); win(m, 9.5, 9, 4, 4.5, 40, self.wall); win(m, 34.5, 9, 4, 4.5, 40, self.wall); win(m, 18, 29, 4, 4, 34, self.wall); win(m, 26, 29, 4, 4, 34, self.wall)
        self.rbox(m, 18, 40, 0, 30, 46, 2.5, self.base, 2); m.dome(41, 40, 4.4, 5, self.leaf, 6); m.dome(7, 40, 4.4, 5, self.leaf, 6)

    def lumber(self, m):
        self.rbox(m, 3, 11, 0, 21, 28, 11, self.wall, 4); m.lathe(12, 19.5, [(10.6, 9.6), (12, 11), (9.6, 16), (4, 20), (.2, 21)], self.wood, sy=.9)
        arch(m, 9, 6, 8, 28.1, self.wall, self.dark); logs(m, 22, 29, self.wood, self.pale, 2, 5)

    def granary(self, m):
        m.cyl(11, 17, 8.4, 0, 19, self.wall); m.dome(11, 17, 9.6, 18.6, self.roof3, 10); m.cyl(23, 22, 7, 0, 12, self.wall); m.dome(23, 22, 8, 11.6, self.roof3, 8)
        arch(m, 20.5, 5, 7, 28.7, self.wall, self.dark); win(m, 9.4, 11, 3.2, 3.2, 25.2, self.wall)

    def shrine(self, m):
        m.cyl(16, 19, 13.5, 0, 2.5, self.base); m.cyl(16, 19, 11, 2.5, 5, self.wall); m.lathe(16, 19, [(5, 5), (3, 7), (3, 11), (6.4, 14), (5.6, 14.6)], self.wall); flame(m, 16, 19, 14, 1.5)
        for a in (35, 145, 215, 325):
            m.dome(16 + 10 * math.cos(math.radians(a)), 19 + 10 * math.sin(math.radians(a)), 2.4, 4, self.roof2, 4)

    def infirmary(self, m):
        self.rbox(m, 3, 11, 0, 29, 28, 13, self.wall, 5); m.lathe(16, 19.5, [(14.6, 11.6), (15.8, 13), (14, 18), (8, 23.5), (.3, 25)], self.roof2, sy=.78)
        cross(m, 16, 18, 33); arch(m, 13.2, 5.6, 8.4, 28.2, self.wall, self.dark); win(m, 6.5, 5, 3, 3.5, 27.8, self.wall); win(m, 22.5, 5, 3, 3.5, 27.8, self.wall)

    def well(self, m):
        m.cyl(8, 9, 6.4, 0, 6, self.base, self.base); m.cyl(8, 9, 4.4, 6, 6.2, WATER); posts(m, (2.8, 13.2), 9, 5, 14, self.wall); m.lathe(8, 9, [(7, 13), (7.8, 14), (6, 16.6), (.2, 18.4)], self.roof2, sy=.66)

    def tent(self, m):
        m.lathe(8, 9, [(7, 0), (6.4, 5), (4, 10), (.4, 15)], self.cloth); arch(m, 6, 4, 6.4, 15, self.cloth2, self.dark)


# ------------------------------------------------------------------ 3
class Norse(Style):
    name = "Norse longhouses"
    note = "Turf roofs down to the ground, dark logs, dragon-head gables and round shields."
    opts = dict(outline=.4)
    tree = "pine"
    roof = Mat("1c3436 2b4c36 42693a 638a42 8fae52 c0ce74", "turf"); wall = Mat("2a1c2c 442c34 63403a 865a46 a87c5a ccA47c", "log"); wood = Mat("3a2430 5c3834 865640 b07e50 d4a86c f0d298")
    plank = Mat("2a1c2c 442c34 63403a 865a46 a87c5a cca47c", "plank"); base = Mat("2a2e40 454a5c 666c7c 8a909a b0b4b4 d4d4cc", "stone"); dark = Mat("16121e 1c1624 241a2a 2c2030 2c2030"); pale = Mat("865640 b07e50 d4a86c f0d298 fbe8bc")
    red = Mat("4a1628 7a2230 a83834 cc5440 e88054"); cloth = Mat("5c3834 865640 b08a68 d0b08c e8d0ac f8e8cc", "plank", .6); cloth2 = Mat("4a2c30 6c4838 94704c b08a68 c8a47c d8bc94"); leaf = Mat("0f2434 16393f 1f534b 357258 5f9468 9dba84", "leaf")

    def dragon(self, m, x0, x1, y, z):
        """Crossed gable boards that end in carved heads."""
        for x, s in ((x0, 1), (x1, -1)):
            m.box(x - 1, y - 1, z, x + 1, y + 1, z + 6, self.wood); m.box(min(x, x - s * 4), y - 1, z + 4, max(x, x - s * 4), y + 1, z + 7, self.wood)

    def hall(self, m, x0, y0, x1, y1, h, r, axis="x"):
        m.box(x0 - 1, y0 - 1, 0, x1 + 1, y1 + 1, 2, self.base); m.box(x0, y0, 0, x1, y1, h, self.wall); m.gable(x0, y0, x1, y1, h, r, self.roof, self.plank, axis, over=3.5, thick=2.4)

    def gablefront(self, m, xm, y, h, r, hw):
        for s in (-1, 1):
            m.quad((xm + s * (hw + 4), y, h - r * 4 / hw + 3.4), (xm + s * (hw + 4), y, h - r * 4 / hw + 1), (xm - s * 2, y, h + r + 2.2), (xm - s * 2, y, h + r + 4.6), self.wood)
            m.box(xm - s * 2 - 1.5, y - .3, h + r + 3.5, xm - s * 2 + 1.5, y + .3, h + r + 7, self.wood)

    def shield(self, m, x, z, y, mt):
        for k in range(-3, 4):
            hw = math.sqrt(max(0, 10.5 - k * k)); m.box(x - hw, y, z + k - .5, x + hw, y + .4, z + k + .5, mt)
        m.box(x - .8, y + .4, z - .8, x + .8, y + .8, z + .8, GOLD)

    def hut(self, m):
        self.hall(m, 7, 12, 25, 28, 9, 14, "y"); self.gablefront(m, 16, 31.8, 9, 14, 9); door(m, 13.5, 5, 9, 28.3, self.wood, self.dark); self.shield(m, 16, 15, 28.5, self.red)

    def cottage(self, m):
        self.hall(m, 5, 11, 43, 26, 9, 14, "x"); m.box(17, 20, 0, 31, 30, 10, self.wall); m.gable(17, 15, 31, 30, 10, 11, self.roof, self.plank, "y", over=3, thick=2.2); self.gablefront(m, 24, 33.2, 10, 11, 7)
        door(m, 21.5, 5, 9, 30.3, self.wood, self.dark); self.shield(m, 9.5, 5, 26.4, self.red); self.shield(m, 38.5, 5, 26.4, GOLD); m.box(36, 16, 18, 41, 20, 28, self.base)
        self.dragon(m, 3, 45, 18.5, 23)

    def manor(self, m):
        self.hall(m, 5, 12, 43, 34, 14, 17, "x"); m.box(14, 26, 0, 34, 44, 17, self.wall); m.box(13, 26, 0, 35, 45, 2, self.base); m.gable(14, 20, 34, 44, 17, 17, self.roof, self.plank, "y", over=3.5, thick=2.6); self.gablefront(m, 24, 47.8, 17, 17, 10)
        m.box(18, 24, 33, 30, 34, 38, self.plank); m.gable(18, 24, 30, 34, 38, 8, self.roof, self.plank, "y", over=2.5, thick=2); self.gablefront(m, 24, 36.8, 38, 8, 6)
        door(m, 20.5, 7, 12, 44.3, self.wood, self.dark); self.shield(m, 17.6, 12, 44.4, self.red); self.shield(m, 30.4, 12, 44.4, self.red); win(m, 22, 20, 4, 4, 44.2, self.wood); self.dragon(m, 3, 45, 23, 31)
        self.shield(m, 9, 7, 34.4, GOLD); self.shield(m, 39, 7, 34.4, GOLD); flag(m, 38, 46, 0, self.red, self.wood, 20, 7, 8)

    def lumber(self, m):
        self.hall(m, 5, 11, 20, 27, 8, 12, "y"); self.gablefront(m, 12.5, 30.6, 8, 12, 7.5); door(m, 10, 5, 8, 27.3, self.wood, self.dark); logs(m, 23, 29, self.wood, self.pale, 2, 5)

    def granary(self, m):
        posts(m, (8, 24), 27, 0, 7, self.wood, 1.5); posts(m, (8, 24), 14, 0, 7, self.wood, 1.5); m.box(5, 12, 7, 27, 28, 19, self.plank); m.box(4, 11, 7, 28, 29, 8.5, self.wood); m.gable(5, 12, 27, 28, 19, 13, self.roof, self.plank, "y", over=3.5, thick=2.4); self.gablefront(m, 16, 31.8, 19, 13, 11)
        door(m, 13, 6, 8, 28.3, self.wood, self.dark, 8.5); m.quad((13.5, 29, 7), (18.5, 29, 7), (18.5, 34, 0), (13.5, 34, 0), self.wood)

    def shrine(self, m):
        m.cyl(16, 19, 14, 0, 2, self.base); 
        for x, h in ((5, 17), (27, 17), (9, 21), (23, 21)):
            y = 21 if x in (5, 27) else 12
            m.lathe(x, y, [(2.8, 0), (2.4, h * .7), (1.4, h)], self.base, 7)
        m.box(10, 15, 2, 22, 24, 6, self.base); flame(m, 16, 20, 6, 1.7); m.lathe(16, 8, [(5, 0), (5.4, 14), (4.4, 23), (1.6, 28)], self.base, 9, None, .5)
        for z, w in ((23, 1), (20, 5), (17, 1), (14, 5), (11, 1)):
            m.box(16 - w / 2, 11, z, 16 + w / 2, 11.6, z + 2, FIRE1)

    def infirmary(self, m):
        self.hall(m, 5, 12, 27, 27, 11, 13, "x"); m.box(9, 20, 0, 23, 29, 12, self.wall); m.gable(9, 15, 23, 29, 12, 11, self.roof, self.plank, "y", over=3, thick=2.2); self.gablefront(m, 16, 32.2, 12, 11, 7); door(m, 13.4, 5, 7.6, 29.3, self.wood, self.dark); cross(m, 16, 15, 29.5)

    def wellroof(self, m):
        m.gable(2, 5, 14, 11, 13.6, 7, self.roof, self.wood, "y", over=1.5, thick=1.8)


# ------------------------------------------------------------------ 4
class Aegean(Style):
    name = "Aegean island"
    note = "Whitewashed cubes stacked in terraces, blue domes, arched doors and pink flowers. Very bright and easy to read."
    opts = dict(outline=.5)
    tree = "cypress"
    wall = Mat("6c7cae 9caed2 ccd8ea eaf0f6 fbfcfa ffffff"); roof = Mat("142c70 1c4496 2866bc 3f8cda 74b8f0 c4e4fc"); base = Mat("7c6c70 a08c84 c4b09c dccab0 ecdec6 f8f0de", "stone", .7); wood = Mat("16346c 1e4c90 2a6cb4 4490d0 78b8e8 b8dcf8")
    trim = Mat("1c4496 2866bc 3f8cda 5c9ee0 74b8f0")
    dark = Mat("20305c 24386c 2c447c 34508c 34508c"); clay = Mat("6a2c34 984438 c4643e e08a50 f4b478 fcd8a8", "tile"); pale = Mat("a86d45 cb935c e9c086 f8dcac fdeccc"); bark = Mat("4c3038 6c4840 946850 b88c68 d4b088 ecd4b0")
    cloth = Mat("1c4496 2866bc 3f8cda ccd8ea eaf0f6 ffffff", "vstripe", .9); cloth2 = Mat("9caed2 b8c8e0 ccd8ea dce4f0 eaf0f6 fbfcfa"); leaf = Mat("1a3c3c 265848 3c7850 5c9858 8cb868 c4d88c", "leaf"); flow = Mat("8c2468 b83480 dc549c f080b8 fcb8d8", "leaf", 1.1)

    def cube(self, m, x0, y0, z0, x1, y1, z1):
        m.box(x0, y0, z0, x1, y1, z1, self.wall); m.box(x0 - .4, y0, z0, x1 + .4, y1 + .4, z0 + 2.4, self.trim)
        for a, b, c, d in ((x0, y0, x1, y0 + 1.5), (x0, y1 - 1.5, x1, y1), (x0, y0, x0 + 1.5, y1), (x1 - 1.5, y0, x1, y1)):
            m.box(a, b, z1, c, d, z1 + 1.6, self.wall)

    def hut(self, m):
        self.cube(m, 4, 12, 0, 28, 29, 12); m.cyl(12, 19, 6.4, 12, 14, self.wall); m.dome(12, 19, 6, 14, self.roof, 7); m.box(11.5, 18.5, 21, 12.5, 19.5, 24, self.wall)
        arch(m, 17, 6, 9, 29.2, self.wood, self.wood); win(m, 8, 5, 4, 4, 29.2, self.wood); m.box(24, 28, 0, 28, 31, 4, self.flow); m.box(25, 28.6, 4, 28.5, 30, 12, self.flow)

    def cottage(self, m):
        self.cube(m, 3, 14, 0, 45, 29, 11); self.cube(m, 3, 9, 11, 25, 24, 23); m.cyl(36, 20, 7, 11, 13, self.wall); m.dome(36, 20, 6.6, 13, self.roof, 7.6); m.box(35.5, 19.5, 20, 36.5, 20.5, 24, self.wall)
        arch(m, 7, 6, 9, 29.2, self.wood, self.wood); win(m, 19, 5, 4, 4, 29.2, self.wood); arch(m, 30, 5, 8, 29.2, self.wood, self.dark); arch(m, 37.5, 5, 8, 29.2, self.wood, self.dark); win(m, 7, 15, 4, 5, 24.2, self.wood); win(m, 16, 15, 4, 5, 24.2, self.wood)
        m.box(12, 25, 11, 24, 26.6, 14, self.flow)

    def manor(self, m):
        self.cube(m, 2, 20, 0, 46, 45, 12); self.cube(m, 6, 14, 12, 42, 35, 25); m.cyl(24, 25, 9.4, 25, 28, self.wall); m.dome(24, 25, 9, 28, self.roof, 10); m.cyl(24, 25, 1.4, 37, 41, self.wall, n=8); m.dome(24, 25, 1.8, 41, GOLD, 2.4, 8)
        m.box(3, 14, 0, 11, 22, 34, self.wall); m.box(5, 21.4, 25, 9, 22.4, 31, self.dark); m.dome(7, 18, 4, 34, self.roof, 4.6, 14)
        arch(m, 20, 8, 11, 45.2, self.wood, self.wood); 
        for x in (6, 12.5, 30.5, 37):
            arch(m, x, 4.4, 7.4, 45.2, self.wall, self.dark, 1)
        for x in (15, 22, 29):
            win(m, x, 16, 4, 5, 35.2, self.wood)
        m.box(33, 35, 12, 44, 37, 16, self.flow); m.box(41, 44.6, 0, 46, 47, 9, self.flow); m.box(4, 36, 12, 14, 37.4, 14.6, self.leaf); m.box(17, 45, 0, 31, 47, 1.5, self.base)

    def lumber(self, m):
        self.cube(m, 3, 11, 0, 20, 28, 11); m.gable(3, 11, 20, 28, 11, 5, self.clay, self.wall, "x", over=2, thick=1.4); arch(m, 8, 6, 8, 28.2, self.wood, self.wood); logs(m, 21.5, 29, self.bark, self.pale, 2, 5)

    def granary(self, m):
        m.cyl(16, 19, 10.4, 0, 20, self.wall, n=24); m.cyl(16, 19, 10.8, 14.6, 16, self.roof, n=24); m.cone(16, 19, 12, 20, 29, self.clay, 24, eave=1); arch(m, 13, 6, 9, 29.2, self.wood, self.wood); win(m, 14.5, 17, 3, 0.1, 29.3, self.wall)
        for a in range(4):          # the sails of a mill
            dx, dz = ((1, .35), (-.35, 1), (-1, -.35), (.35, -1))[a]
            m.quad((16, 32, 21), (16 + dx * 13 - dz * 1, 32, 21 + dz * 13 + dx), (16 + dx * 13 - dz * 5, 32, 21 + dz * 13 + dx * 5), (16 + dx * 3 - dz * 4, 32, 21 + dz * 3 + dx * 4), self.cloth2)
            m.quad((16, 32.4, 20.4), (16 + dx * 13, 32.4, 20.4 + dz * 13), (16 + dx * 13, 32.4, 21.6 + dz * 13), (16, 32.4, 21.6), self.bark)

    def shrine(self, m):
        m.box(3, 10, 0, 29, 31, 2.5, self.base); m.box(5, 12, 2.5, 27, 29, 4.5, self.wall)
        for x in (8, 24):
            for y in (12, 26):
                m.cyl(x, y, 1.6, 4.5, 17, self.wall, n=10)
        flame(m, 16, 20, 5, 1.4); m.box(6, 10, 17, 26, 28, 20, self.wall); m.cyl(16, 19, 8.2, 20, 21.5, self.wall); m.dome(16, 19, 7.8, 21.5, self.roof, 9); m.dome(16, 19, 1.6, 30, GOLD, 3, 8)

    def infirmary(self, m):
        self.cube(m, 3, 13, 0, 29, 29, 12); m.box(9, 16, 12, 23, 29.4, 24, self.wall); m.dome(16, 21, 6.6, 24, self.roof, 6.6); cross(m, 16, 18, 29.8); arch(m, 13, 6, 9, 29.8, self.wood, self.wood); win(m, 5.6, 5, 3, 4, 29.2, self.wood); win(m, 23.4, 5, 3, 4, 29.2, self.wood)

    def wellroof(self, m):
        m.dome(8, 8, 7, 13, self.roof, 7)

    def fence(self, m):
        m.box(0, 3, 0, 32, 7, 6, self.wall); m.box(4, 3, 6, 12, 6, 9, self.flow); m.box(20, 3, 6, 26, 6, 8.6, self.leaf)

    def treeprop(self, m):
        crown_tree(m, self.leaf, self.bark, self.tree)


# ------------------------------------------------------------------ 5
class Pagoda(Style):
    name = "Pagoda valley"
    note = "Curved tiled roofs with raised corners, red posts, paper walls and blossom trees."
    opts = dict(outline=.4)
    tree = "blossom"
    roof = Mat("152438 20404e 2f6068 4a8682 78ac9c b8d4c0", "tile", .8); wall = Mat("7c6470 a88c88 d4bca4 eedfc4 faf2de fffcf0"); red = Mat("4c1430 7c1e34 b03034 d64e3a ee7c50 fcb080"); wood = red
    base = Mat("33364e 54586e 7c8090 a4a6aa c8c6be e8e4d6", "stone", .8); dark = Mat("2a1c2c 3a2432 4a2e38 5c3a40 5c3a40"); pale = Mat("a86d45 cb935c e9c086 f8dcac fdeccc"); bark = Mat("2e2030 4c3238 6e4c44 946c54 b89070 d8b898")
    paper = Mat("c8a878 e8cc94 f8e4b4 fff2d0 fffae8"); cloth = Mat("7c1e34 b03034 d64e3a ee7c50 f8a070 fcc8a0"); cloth2 = Mat("a88c88 d4bca4 eedfc4 f4e8d0 faf2de fffcf0"); leaf = Mat("8c3c68 b85884 dc80a4 f0a8c0 fcccd8 fff0f0", "leaf")

    def hall(self, m, x0, y0, x1, y1, z, h, xs=None):
        m.box(x0, y0, z, x1, y1, z + h, self.wall); xs = xs or [x0 + 1, x1 - 1]
        for x in xs:
            m.box(x - 1, y1, z, x + 1, y1 + 1, z + h, self.red)
        m.box(x0, y1, z + h - 2, x1, y1 + 1, z + h, self.red)

    def screen(self, m, x, z, w, h, y):
        m.box(x - 1, y, z - 1, x + w + 1, y + .5, z + h + 1, self.dark); m.box(x, y + .5, z, x + w, y + .6, z + h, GLASS_M if w < 5 else self.paper)
        m.box(x + w / 2 - .5, y + .6, z, x + w / 2 + .5, y + .7, z + h, self.dark)

    def R(self, m, x0, y0, x1, y1, z, h, **k):
        m.hip(x0, y0, x1, y1, z, h, self.roof, over=k.pop("over", 4), curve=.8, lift=3.2, **k)

    def hut(self, m):
        m.box(4, 11, 0, 28, 30, 2.5, self.base); self.hall(m, 6, 13, 26, 28, 2.5, 10, [7, 13, 19, 25]); self.R(m, 6, 13, 26, 28, 12.5, 11, ridge=4); m.box(9, 20, 23, 23, 22, 25, self.roof); self.screen(m, 14, 2.5, 4, 7.5, 28.4); self.screen(m, 8.6, 5, 3, 4, 28.2); self.screen(m, 20.4, 5, 3, 4, 28.2)

    def cottage(self, m):
        m.box(2, 9, 0, 46, 30, 2.5, self.base); self.hall(m, 5, 12, 43, 27, 2.5, 11, [6, 15, 20, 28, 33, 42]); self.R(m, 5, 12, 43, 27, 13.5, 12, ridge=15); m.box(9, 18.5, 24.6, 39, 20.5, 27, self.roof)
        m.box(8, 18, 26, 10.5, 21, 30, self.roof); m.box(37.5, 18, 26, 40, 21, 30, self.roof); self.screen(m, 21.5, 2.5, 5, 9, 27.4); self.screen(m, 8.6, 5.4, 4, 4.4, 27.2); self.screen(m, 35.6, 5.4, 4, 4.4, 27.2); m.box(20, 30, 0, 28, 32, 1.4, self.base)

    def manor(self, m):
        m.box(2, 12, 0, 46, 45, 3, self.base); self.hall(m, 7, 18, 41, 40, 3, 11, [8, 17, 31, 40]); self.R(m, 7, 18, 41, 40, 14, 9, over=5, ridge=9)
        self.hall(m, 13, 20, 35, 35, 19, 10, [14, 21, 27, 34]); self.R(m, 13, 20, 35, 35, 29, 7, over=4.5, ridge=5); self.hall(m, 18, 22, 30, 31, 34, 7, [19, 29]); self.R(m, 18, 22, 30, 31, 41, 9, over=4, ridge=.4); m.dome(24, 26.5, 1.6, 50, GOLD, 4, 8)
        m.box(20, 40, 3, 28, 40.9, 12, self.dark); m.box(21, 40.9, 3, 27, 41.2, 11.4, self.paper); m.box(23.6, 41.2, 3, 24.4, 41.4, 11.4, self.dark); self.screen(m, 10.4, 6, 4, 4.6, 40.2); self.screen(m, 33.6, 6, 4, 4.6, 40.2); self.screen(m, 16, 22, 3.4, 4, 35.2); self.screen(m, 28.6, 22, 3.4, 4, 35.2); self.screen(m, 22.6, 35.6, 3, 3, 31.2)
        for x in (17.5, 30.5):
            m.box(x - 1.4, 43, 6, x + 1.4, 45, 10, FIRE1)
        m.box(18, 45, 0, 30, 47, 1.5, self.base)

    def lumber(self, m):
        m.box(3, 11, 0, 21, 28, 2, self.base); m.box(4, 12, 2, 20, 27, 11, Mat("35202e 573338 7e4c3a a86d45 cb935c e9c086", "plank")); self.R(m, 4, 12, 20, 27, 11, 9, over=3.5, ridge=2); m.box(9, 27, 2, 15, 27.5, 9, self.dark); logs(m, 23, 30, self.bark, self.pale, 2, 5)

    def granary(self, m):
        for y in (14, 27):
            posts(m, (7, 25), y, 0, 6, self.red, 1.4)
        m.box(4, 12, 6, 28, 28, 18, Mat("35202e 573338 7e4c3a a86d45 cb935c e9c086", "log", .8)); m.box(3, 11, 6, 29, 29, 7.4, self.red); self.R(m, 4, 12, 28, 28, 18, 12, over=4, ridge=4); m.box(13, 28, 7.4, 19, 28.6, 15, self.dark); m.quad((13.5, 29, 6), (18.5, 29, 6), (18.5, 34, 0), (13.5, 34, 0), self.red)

    def shrine(self, m):
        m.box(3, 8, 0, 29, 24, 2.5, self.base); m.box(11, 11, 2.5, 21, 18, 11, self.wall); self.R(m, 11, 11, 21, 18, 11, 9, over=4, ridge=1)
        flame(m, 16, 22, 3, 1.1)
        for x in (4.5, 27.5):
            m.cyl(x, 29, 1.5, 0, 24, self.red, n=8)
        m.box(0, 28, 24, 32, 30, 26.6, self.red); m.box(-1, 27.6, 26.6, 33, 30.4, 28.6, self.roof); m.box(3, 28.4, 18, 29, 29.6, 20, self.red); m.box(14.6, 28.4, 20, 17.4, 30, 24, GOLD)

    def infirmary(self, m):
        m.box(2, 10, 0, 30, 30, 2.5, self.base); self.hall(m, 5, 13, 27, 27, 2.5, 11, [6, 26]); self.R(m, 5, 13, 27, 27, 13.5, 12, ridge=5); m.box(9.6, 27.4, 5, 22.4, 28, 16, self.wall); self.screen(m, 13.5, 2.5, 5, 7, 28.2); cross(m, 16, 16, 31.4)

    def wellroof(self, m):
        m.hip(3, 5, 13, 13, 14, 7, self.roof, over=2.5, curve=.6, lift=2, ridge=1)

    def lamp(self, m):
        m.box(2, 2, 0, 6, 6, 2, self.base); m.box(3, 3, 2, 5, 5, 7, self.base); m.box(1.6, 1.6, 7, 6.4, 6.4, 11, FIRE2); m.hip(2, 2, 6, 6, 11, 4, self.base, over=2, lift=1)

    def treeprop(self, m):
        crown_tree(m, self.leaf, self.bark, self.tree)


# ------------------------------------------------------------------ 6
class SunTemple(Style):
    name = "Sun temples"
    note = "Stepped stone platforms, painted friezes, palm thatch and gold suns. Fits a god game best of all."
    opts = dict(outline=.42)
    tree = "flat"
    base = Mat("4a3c4c 746062 a08a78 c8b28e e4d2a8 f8ecc8", "stone", .9); wall = Mat("6a5258 987c70 c8a888 e4caa0 f6e4bc fff6da"); red = Mat("5c1c2c 8c2c30 bc4634 dc6a40 f09860"); turq = Mat("0e4c5c 147078 1e9890 40bca4 80dcbc")
    roof = Mat("3e3428 64502e 8e7436 b89a44 dcc062 f6e498", "thatch"); wood = Mat("3c2430 603a34 8a5a3e b48452 d8ae70 f2d69c"); dark = Mat("2a1a28 342030 402838 4c3040 4c3040"); pale = Mat("8a5a3e b48452 d8ae70 f2d69c fcecc4")
    cloth = Mat("8c2c30 bc4634 dc6a40 f0c868 fae09a fff2c8", "vstripe", .9); cloth2 = Mat("987c70 c8a888 e4caa0 eed8b0 f6e4bc fff6da"); leaf = Mat("12383a 185242 26744a 48994e 86c058 c8e07c", "leaf")

    def steps(self, m, x0, y0, x1, y1, tiers, th, inset, z=0, mt=None):
        for k in range(tiers):
            i = k * inset; m.box(x0 + i, y0 + i, z + k * th, x1 - i, y1 - i, z + (k + 1) * th, mt or self.base)
        return z + tiers * th

    def frieze(self, m, x0, x1, y, z, h=3):
        m.box(x0, y, z, x1, y + .4, z + h, self.red)
        x = x0 + 1
        while x + 2 <= x1:
            m.box(x, y + .4, z + .8, x + 2, y + .7, z + h - .4, self.turq); x += 4

    def sun(self, m, x, z, y, r=3):
        for k in range(-r, r + 1):
            hw = math.sqrt(max(0, (r + .4) ** 2 - k * k)); m.box(x - hw, y, z + k - .5, x + hw, y + .5, z + k + .5, GOLD)

    def stair(self, m, x0, x1, y0, y1, z0, z1):
        n = int(z1 - z0)
        for k in range(n):
            a = y1 - (y1 - y0) * k / n; b = y1 - (y1 - y0) * (k + 1) / n; m.box(x0, b - .5, z0, x1, a, z0 + k + 1, self.wall if k % 2 else self.base)
        for x in (x0 - 1.6, x1):
            m.quad((x, y1, z0 + 1.6), (x + 1.6, y1, z0 + 1.6), (x + 1.6, y0, z1 + 1.6), (x, y0, z1 + 1.6), self.wall); m.quad((x, y1, z0), (x + 1.6, y1, z0), (x + 1.6, y1, z0 + 1.6), (x, y1, z0 + 1.6), self.wall)

    def hut(self, m):
        z = self.steps(m, 3, 10, 29, 30, 1, 3, 0); m.box(7, 13, z, 25, 27, z + 9, self.wall); self.frieze(m, 7, 25, 27, z + 6); m.hip(7, 13, 25, 27, z + 9, 13, self.roof, over=3.5, ridge=3); door(m, 13.5, 5, 6, 27.4, self.wall, self.dark, z)

    def cottage(self, m):
        z = self.steps(m, 2, 8, 46, 30, 1, 4, 0); m.box(6, 12, z, 42, 26, z + 10, self.wall); self.frieze(m, 6, 42, 26, z + 6.6); m.hip(6, 12, 42, 26, z + 10, 13, self.roof, over=3.5, ridge=13)
        for x in (10, 34):
            win(m, x, z + 2, 4, 3.4, 26.2, self.wall)
        m.box(20.5, 26, z, 27.5, 26.6, z + 7, self.dark); self.stair(m, 20.5, 27.5, 28, 33, 0, 4); self.sun(m, 24, z + 13, 29.6, 3)

    def manor(self, m):
        z = self.steps(m, 1, 6, 47, 45, 3, 6, 4.5); m.box(15, 18, z, 33, 31, z + 10, self.wall); self.frieze(m, 15, 33, 31, z + 6.6, 3.4); m.box(14, 17, z + 10, 34, 32, z + 13, self.base); m.box(17, 20, z + 13, 31, 28, z + 18, self.wall); self.frieze(m, 17, 31, 28, z + 14, 3)
        self.sun(m, 24, z + 19, 28.8, 4); m.box(21, 31.4, z, 27, 32, z + 6.4, self.dark); self.stair(m, 19.5, 28.5, 35, 47.5, 0, 18)
        for x in (9, 39):
            m.box(x - 2, 38.6, 6, x + 2, 39, 11, self.turq); m.box(x - 1, 39, 7.4, x + 1, 39.3, 9.6, GOLD)
        for x in (15.6, 32.4):
            m.lathe(x, 34, [(1.4, 18), (2.4, 20.6), (2.4, 21)], self.red, 8); flame(m, x, 34, 21, .8)

    def lumber(self, m):
        z = self.steps(m, 2, 10, 21, 29, 1, 2.5, 0); 
        for x in (5, 18):
            posts(m, (x,), 26, z, z + 9, self.wood); posts(m, (x,), 14, z, z + 9, self.wood)
        m.box(5, 13, z, 18, 14, z + 9, self.wood); m.hip(4, 12, 19, 27, z + 9, 10, self.roof, over=2.5, ridge=1); logs(m, 7, 27, self.wood, self.pale, 2, 8); logs(m, 23, 30, self.wood, self.pale, 2, 5)

    def granary(self, m):
        z = self.steps(m, 3, 9, 29, 30, 1, 3, 0); m.lathe(16, 19, [(9, z), (10.6, z + 6), (10, z + 13), (7, z + 17), (4, z + 18)], self.wall, 22); m.cyl(16, 19, 10.9, z + 6.4, z + 9, self.red, n=22); m.cyl(16, 19, 5, z + 18, z + 19.6, self.wood, n=16); m.cone(16, 19, 7, z + 19.6, z + 27, self.roof, 16, eave=1); m.box(13.4, 29.6, z, 18.6, 30.2, z + 6, self.dark)

    def shrine(self, m):
        z = self.steps(m, 2, 6, 30, 31, 2, 5, 4); m.box(8, 11, z, 24, 18, z + 13, self.wall); self.frieze(m, 8, 24, 18, z + 9.4, 3.4); m.box(7, 10, z + 13, 25, 19, z + 15.4, self.base); self.sun(m, 16, z + 19, 18.6, 4); m.box(13, 18, z, 19, 18.4, z + 8, self.dark); self.stair(m, 12.5, 19.5, 26.5, 33.4, 0, 9); m.lathe(16, 22, [(2, z), (3.4, z + 2.4), (3.2, z + 2.6)], self.red, 10); flame(m, 16, 22, z + 2, 1.1)

    def infirmary(self, m):
        z = self.steps(m, 2, 9, 30, 30, 1, 4, 0); m.box(6, 13, z, 26, 27, z + 13, self.wall); self.frieze(m, 6, 26, 27, z, 2.6); m.box(5, 12, z + 13, 27, 28, z + 16, self.base); m.box(10, 15, z + 16, 22, 24, z + 20, self.turq); m.box(13, 27, z, 19, 27.8, z + 6, self.dark); cross(m, 16, z + 13, 28.8)

    def wellroof(self, m):
        m.hip(2, 5, 14, 13, 14, 6, self.roof, over=1.5, ridge=2)

    def well(self, m):
        m.box(1, 2, 0, 15, 15, 5, self.base); m.box(3.4, 4.4, 5, 12.6, 12.6, 5.2, WATER); posts(m, (2, 14), 8, 5, 14, self.wood); self.wellroof(m)

    def fence(self, m):
        m.box(0, 3, 0, 32, 7, 5, self.base)
        for x in (2, 12, 22, 31):
            m.box(x - 2, 2.6, 0, x + 1, 7.4, 8, self.wall)

    def lamp(self, m):
        m.box(1, 1, 0, 7, 7, 3, self.base); m.lathe(4, 4, [(1, 3), (1, 8), (2.8, 11), (2.6, 11.4)], self.red, 8); flame(m, 4, 4, 11, .9)


# ------------------------------------------------------------------ 7
class Fairy(Style):
    name = "Mushroom grove"
    note = "Mushroom caps, tree-stump houses and round doors. The most playful, and unlike anything on the clock today."
    opts = dict(outline=.42)
    tree = "round"
    roof = Mat("54163c 8c2444 c43c46 e4604c f6946a fcc8a0"); spot = Mat("c8a0a0 e8d0c0 f8ecdc fffaf0 ffffff"); stem = Mat("70607c a08c98 ccb8b0 ecdcc8 faf2e0 fffcf4"); wood = Mat("36222e 583838 80563f aa7c50 d0a670 ecd09c"); bark = Mat("36222e 583838 80563f aa7c50 d0a670 ecd09c", "plank", 1.1)
    purp = Mat("2c2060 48348c 6c50b4 947cd4 bca8ec e4d8fc"); teal = Mat("0f3c54 176070 228488 3cac9c 78d0b0 c0f0d0"); base = Mat("33384e 545c6c 7c868c a4aca6 c8ccb8 e8e8d4", "stone", .7); dark = Mat("2c1c2e 3c2836 4e3440 5e4048 5e4048"); pale = Mat("aa7c50 d0a670 ecd09c fbe8c0 fff4dc")
    dr = Mat("1c5450 287468 3c9880 60b894 94d4ac"); cloth = Mat("1c5848 2c7850 489c54 78bc5c b0d874 def09c"); cloth2 = Mat("1c5848 2c7850 3c8c52 58a858 78bc5c 90c866"); leaf = Mat("15303b 1d4c40 2c7043 4c9747 85bb4e c6dd6c", "leaf")

    def cap(self, m, x, y, r, z, h, mt, spots=()):
        h *= .62; z += 2.4
        prof = [(r * .5, z - 1), (r * .93, z - 1.6), (r, z), (r * .96, z + h * .3), (r * .8, z + h * .62), (r * .5, z + h * .88), (.2, z + h)]
        m.lathe(x, y, prof, mt, 26, None, .7)
        for a, t, s in spots:                      # spots: discs that lie on the cap, seen from the front
            q = r * math.cos(t); X, Y, Z = x + q * math.cos(a), y + q * .7 * math.sin(a), z + h * math.sin(t) * .96
            m.lathe(X, Y + .6, [(s, Z - .5), (s, Z + .8), (s * .5, Z + 1.5)], self.spot, 9, None, .6)

    S1 = ((1.2, .5, 2.2), (2.3, .75, 1.8), (.3, .8, 1.6), (1.6, 1.15, 1.7), (2.9, .4, 1.6), (.2, .3, 1.5))

    def rdoor(self, m, x, r, y, z=0):
        for R, mt, dy in ((r + 1, self.wood, 0), (r, self.dr, .5)):
            for k in range(-int(R), int(R) + 1):
                hw = math.sqrt(max(0, (R + .3) ** 2 - k * k)); zz = z + r + k
                if zz >= z:
                    m.box(x - hw, y + dy, zz - .5, x + hw, y + dy + .4, zz + .5, mt)
        m.box(x + r - 2, y + 1, z + r - .5, x + r - 1, y + 1.2, z + r + .5, GOLD)

    def rwin(self, m, x, z, y, r=2):
        for R, mt, dy in ((r + 1, self.wood, 0), (r, GLASS_M, .5)):
            for k in range(-int(R), int(R) + 1):
                hw = math.sqrt(max(0, (R + .3) ** 2 - k * k)); m.box(x - hw, y + dy, z + k - .5, x + hw, y + dy + .3, z + k + .5, mt)

    def hut(self, m):
        m.lathe(16, 20, [(9.6, 0), (8.4, 5), (8, 13)], self.stem); self.cap(m, 16, 20, 14, 12, 15, self.roof, self.S1); self.rdoor(m, 14.5, 3.4, 29.2); self.rwin(m, 21, 7, 28, 1.4)

    def cottage(self, m):
        m.lathe(17, 19, [(11, 0), (9.6, 6), (9, 14)], self.stem); m.lathe(37, 22, [(7.6, 0), (6.4, 4), (6, 9)], self.stem); m.box(22, 16, 0, 36, 25, 7, self.stem)
        self.cap(m, 37, 22, 10.4, 8.4, 11, self.purp, ((1.3, .6, 1.6), (2.4, .8, 1.3), (.4, .7, 1.3), (1.7, 1.2, 1.2))); self.cap(m, 17, 19, 16, 13, 17, self.roof, self.S1 + ((1.9, .2, 1.6),)); self.rdoor(m, 16, 3.8, 29.6); self.rwin(m, 37, 5, 29.4, 1.6); self.rwin(m, 23, 9, 26.6, 1.4)

    def manor(self, m):
        m.lathe(24, 27, [(19.5, 0), (17, 3), (15.4, 10), (14.6, 22)], self.bark); 
        for a in (30, 75, 120, 160):
            x, y = 24 + 18 * math.cos(math.radians(a)), 27 + 17 * math.sin(math.radians(a)); m.lathe(x, y, [(3.4, 0), (2, 3), (.4, 7)], self.bark, 8)
        self.cap(m, 24, 26, 21, 21, 18, self.roof, tuple((a, t, s * 1.25) for a, t, s in self.S1) + ((1.9, .15, 2), (.8, .55, 1.6))); m.lathe(24, 25, [(5.6, 36), (5.2, 43)], self.stem); self.cap(m, 24, 25, 9.4, 42.4, 9, self.purp, ((1.5, .5, 1.6), (2.6, .7, 1.2), (.5, .8, 1.3)))
        self.rdoor(m, 24, 4.6, 43.4, 1); self.rwin(m, 14.6, 13, 40.4, 2); self.rwin(m, 33.4, 13, 40.4, 2); self.rwin(m, 24, 39, 30.4, 1.2); m.box(19, 44, 0, 29, 47, 1.4, self.base)
        m.lathe(41, 42, [(3.4, 0), (2.8, 6)], self.stem); self.cap(m, 41, 42, 6.4, 6, 7, self.purp, ((1.4, .6, 1.2), (2.4, .8, 1))); m.lathe(6, 43, [(2, 0), (1.6, 4)], self.stem); self.cap(m, 6, 43, 4.4, 4, 5, self.roof, ((1.4, .7, 1),))

    def lumber(self, m):
        m.lathe(12, 19, [(10.4, 0), (9, 3), (8.4, 12)], self.bark, cap=self.pale); m.lathe(12, 19, [(5.6, 12.1), (5.6, 12.3)], self.wood, cap=self.wood); m.lathe(12, 19, [(4.4, 12.4), (4.4, 12.5)], self.pale, cap=self.pale); m.lathe(12, 19, [(2, 12.6), (2, 12.7)], self.wood, cap=self.wood); self.rdoor(m, 12, 3, 28); logs(m, 22, 30, self.wood, self.pale, 2, 5); m.box(17, 13, 12, 18, 14, 20, self.wood); m.box(16, 12.6, 18, 22, 14.4, 21.6, self.base)

    def granary(self, m):
        A = Mat("5c2c2c 8c4a30 bc7434 e0a044 f4c868 fce8a4", "leaf", .5)
        m.lathe(16, 20, [(7, 0), (10.4, 5), (10.6, 12), (9.6, 16)], A); m.lathe(16, 20, [(12.4, 14.6), (13, 16), (11, 20), (6, 23.4), (1.4, 24.6)], Mat("36222e 583838 80563f aa7c50 d0a670 ecd09c", "shingle", 1)); m.cyl(16, 20, 1.3, 24, 29, self.wood, n=7); self.rdoor(m, 16, 3.4, 30, 1); self.rwin(m, 16, 12.6, 30.4, 1.2)

    def shrine(self, m):
        m.cyl(16, 20, 13.4, 0, 2, self.base); 
        for a in range(20, 380, 45):
            x, y = 16 + 11.4 * math.cos(math.radians(a)), 20 + 10.4 * math.sin(math.radians(a)); m.lathe(x, y, [(1.2, 2), (.9, 5)], self.stem, 7); m.lathe(x, y, [(2.8, 4.6), (2.4, 6.6), (.2, 8.4)], self.purp if a % 2 else self.roof, 10)
        m.lathe(16, 19, [(5.4, 2), (3.4, 5), (3, 13), (5, 16), (4.4, 16.4)], self.bark, 12); flame(m, 16, 19, 16, 1.6)

    def infirmary(self, m):
        m.lathe(16, 20, [(10.6, 0), (9.4, 6), (9, 13)], self.stem); C = Mat("0f3c54 176070 228488 3cac9c 78d0b0 c0f0d0"); self.cap(m, 16, 20, 15, 12.4, 15, C, ((2.7, .5, 1.8), (.4, .5, 1.8), (1.55, 1.3, 1.7))); self.rdoor(m, 16, 3.4, 30); cross(m, 16, 17, 34)

    def wellroof(self, m):
        self.cap(m, 8, 9, 8, 13.6, 7, self.roof, ((1.4, .6, 1.3), (2.6, .7, 1), (.4, .8, 1)))

    def tent(self, m):
        m.lathe(8, 9, [(7.4, 0), (6, 6), (3, 12), (.3, 18)], Mat("1c5848 2c7850 489c54 78bc5c b0d874 def09c", "vstripe", .5)); self.rdoor(m, 8, 2.6, 15.6)

    def lamp(self, m):
        m.lathe(4, 4, [(1.4, 0), (1, 8)], self.stem, 8); m.lathe(4, 4, [(3.6, 8), (4, 9), (2.6, 12), (.2, 13)], FIRE2, 12)


# ------------------------------------------------------------------ 8
class Adobe(Style):
    name = "Desert adobe"
    note = "Rounded mud-brick towers, wooden beams, cone thatch and hand-painted bands. Warm, few colours, cheap to store."
    opts = dict(outline=.42)
    tree = "flat"
    wall = Mat("5c2c34 8c4a3c bc7048 dc9660 f0bc84 fcdeb0", "mud"); smooth = Mat("5c2c34 8c4a3c bc7048 dc9660 f0bc84 fcdeb0"); roof = Mat("46302c 725034 a27c40 cca650 e8cc78 fae8a8", "thatch"); wood = Mat("2e1c28 4c2e30 74483a 9c6c48 c4965e e4c088"); paint = Mat("8c7c84 b8aca4 e0d6c4 f6f0de fffcf0")
    ind = Mat("1c2450 28387c 3c58a8 5c80cc 90b0e8"); base = Mat("4c3038 744c44 9c7058 bc9470 d8b890 ecd8b4", "stone", .7); dark = Mat("281824 32202c 3c2834 483040 483040"); pale = Mat("74483a 9c6c48 c4965e e4c088 f8e0b4"); cloth = Mat("1c2450 28387c 3c58a8 e0d6c4 f6f0de fffcf0", "vstripe", .8); cloth2 = Mat("8c4a3c bc7048 dc9660 e4a870 f0bc84 fcdeb0"); leaf = Mat("26342c 3c5030 5c7236 84943e b0b852 dcd87c", "leaf")

    def tower(self, m, x, y, r, z1, cap=True, h=None):
        m.lathe(x, y, [(r * 1.08, 0), (r, z1 * .4), (r * .92, z1)], self.wall, 22)
        if cap:
            m.lathe(x, y, [(r * .8, z1 - 2), (r * 1.34, z1 - 2.4), (r * 1.36, z1 - 1), (r * .7, z1 + (h or r * 1.3) * .55), (.3, z1 + (h or r * 1.3))], self.roof, 22)

    def zig(self, m, x, y, r, z, mt):
        """A painted zigzag round a tower, on the side we see."""
        for k in range(9):
            a = math.radians(18 + k * 18); x0, y0 = x + (r + .3) * math.cos(a), y + (r + .3) * math.sin(a); dz = 1.6 if k % 2 else 0
            m.box(x0 - .9, y0 - .5, z + dz, x0 + .9, y0 + .4, z + dz + 1.6, mt)

    def beams(self, m, xs, y, z):
        for x in xs:
            m.box(x - .8, y, z - .8, x + .8, y + 2.6, z + .8, self.wood)

    def hut(self, m):
        self.tower(m, 16, 19, 10, 13, h=15); self.zig(m, 16, 19, 10, 8, self.paint); arch(m, 13.4, 5, 7, 29.4, self.paint, self.dark)

    def cottage(self, m):
        self.tower(m, 13, 19, 9.6, 14, h=15); self.tower(m, 37, 21, 8, 10, h=12); m.box(16, 14, 0, 35, 27, 9, self.wall); self.beams(m, (24, 28), 27, 7); self.zig(m, 13, 19, 9.6, 8.4, self.paint); self.zig(m, 37, 21, 8, 5.4, self.ind); arch(m, 10.4, 5, 7.4, 29, self.paint, self.dark); arch(m, 23.6, 4.6, 5.6, 27.2, self.paint, self.dark); m.box(34.4, 29.2, 2, 39, 29.6, 5, self.dark)

    def manor(self, m):
        m.box(5, 16, 0, 43, 42, 15, self.wall); m.box(4.4, 15.4, 0, 43.6, 42.6, 3, self.smooth); m.box(12, 18, 15, 36, 34, 27, self.wall); 
        for x0, x1, y, z in ((5, 43, 42, 15), (12, 36, 34, 27)):
            x = x0 + 1.5
            while x < x1:
                m.lathe(x, y - 2, [(2, z), (1.6, z + 2.4), (.4, z + 5)], self.smooth, 8); x += 5.8
        self.beams(m, range(8, 42, 5), 42, 12); self.beams(m, (15, 19, 29, 33), 34, 24); m.box(15, 42, 8.4, 33, 42.4, 10, self.paint)
        self.tower(m, 7.6, 39, 6, 22, h=11); self.tower(m, 40.4, 39, 6, 22, h=11); self.zig(m, 7.6, 39, 6, 14, self.paint); self.zig(m, 40.4, 39, 6, 14, self.paint); m.lathe(24, 26, [(6.4, 27), (6, 33)], self.wall, 18); m.lathe(24, 26, [(5, 31.4), (8.6, 31), (8.8, 32), (5, 39), (.3, 44)], self.roof, 20)
        arch(m, 20, 8, 11, 42.6, self.paint, self.dark); m.box(21, 34, 17, 27, 34.4, 23, self.paint); m.box(22, 34.4, 17, 26, 34.8, 22, self.dark); 
        for x in (14, 31.6):
            win(m, x, 4.4, 2.6, 3, 42.7, self.ind)

    def lumber(self, m):
        m.box(3, 12, 0, 20, 28, 11, self.wall); self.beams(m, (6, 11, 16), 28, 9); arch(m, 8.6, 5, 7, 28.4, self.paint, self.dark); 
        for x in (4, 9, 14, 19):
            m.lathe(x, 27, [(1.6, 11), (.4, 14)], self.smooth, 7)
        logs(m, 22, 30, self.wood, self.pale, 2, 5)

    def granary(self, m):
        for x, y, r, z in ((9, 16, 7, 17), (23, 18, 7, 14), (15, 25, 6, 10)):
            m.lathe(x, y, [(r * .7, 0), (r, z * .3), (r, z * .75), (r * .75, z)], self.wall, 18); m.lathe(x, y, [(r * .7, z - 1), (r * 1.2, z - 1), (r * .7, z + r * .6), (.3, z + r * 1.2)], self.roof, 18); self.zig(m, x, y, r, z * .45, self.paint if r > 6 else self.ind)

    def shrine(self, m):
        m.lathe(16, 20, [(13, 0), (12, 4)], self.wall, 22); m.lathe(16, 20, [(9, 4), (8, 8)], self.wall, 20); self.zig(m, 16, 20, 11.6, 1, self.paint)
        for x in (6, 26):
            m.lathe(x, 14, [(2.8, 0), (2, 14), (.5, 22)], self.wall, 9); self.beams(m, (x,), 15, 13); self.beams(m, (x,), 14.6, 17)
        m.lathe(16, 20, [(2, 8), (4, 11), (3.8, 11.4)], self.ind, 12); flame(m, 16, 20, 11, 1.7)

    def infirmary(self, m):
        m.box(4, 13, 0, 28, 28, 12, self.wall); self.beams(m, (6, 26), 28, 9.6); m.lathe(16, 20, [(9, 12), (8.6, 14)], self.paint, 20); m.dome(16, 20, 8.4, 14, self.paint, 8); m.box(8, 28, 0, 24, 28.6, 12, self.paint); arch(m, 13.4, 5, 6.6, 28.8, self.ind, self.dark); cross(m, 16, 14.6, 29.4, disc=self.paint)

    def wellroof(self, m):
        m.lathe(8, 9, [(7, 13), (8, 13), (4, 18), (.2, 22)], self.roof, 14)

    def fence(self, m):
        for x in range(1, 32, 3):
            m.box(x, 4, 0, x + 1.6, 5.4, 8 + (x * 7 % 3), self.wood)
        m.box(0, 5.2, 4, 32, 6, 5.4, self.pale)


# ------------------------------------------------------------------ 9
class Castle(Style):
    name = "High kingdom"
    note = "Pale stone, slate-blue spires, battlements and banners. The big buildings feel the most important here."
    opts = dict(outline=.42)
    tree = "round"
    wall = Mat("3a3a5c 606082 8e8ea6 bcbcc6 e0dedc f8f6ee", "brick", .7); smooth = Mat("3a3a5c 606082 8e8ea6 bcbcc6 e0dedc f8f6ee"); roof = Mat("1c2050 2c387c 4458a4 6480c8 90ace4 c8dcf8", "slate", .7); base = Mat("2e2e4c 4c4c6c 707088 9494a2 b8b8bc dcdcd8", "stone", .8); wood = Mat("35202e 573338 7e4c3a a86d45 cb935c e9c086"); red = Mat("5c1430 8c2038 bc3440 dc5448 f08860")
    dark = Mat("1a1c34 222440 2c2e4c 363858 363858"); pale = Mat("7e4c3a a86d45 cb935c e9c086 fbe6b8"); cloth = Mat("8c2038 bc3440 dc5448 e0dedc f0eee6 ffffff", "vstripe", .8); cloth2 = Mat("8e8ea6 bcbcc6 d0ced0 e0dedc ecebe4 f8f6ee"); leaf = Mat("142c44 1c4850 2a6c50 4a9454 80b85c c4dc80", "leaf")

    def merlons(self, m, x0, x1, y, z, step=4, mt=None):
        x = x0
        while x + 2 <= x1 + .1:
            m.box(x, y - 2, z, x + 2, y, z + 2.6, mt or self.smooth); x += step

    def turret(self, m, x, y, r, z1, h, fl=False):
        m.cyl(x, y, r, 0, z1, self.wall, n=18); m.cyl(x, y, r + .8, z1 - 3, z1, self.smooth, n=18); m.cone(x, y, r + 1.6, z1, z1 + h, self.roof, 18, eave=1); m.dome(x, y, 1, z1 + h - 1, GOLD, 2.4, 8)
        if fl:
            flag(m, x - .5, y, z1 + h, self.red, self.wood, 6, 5, 3.4)

    def hut(self, m):
        m.box(5, 13, 0, 20, 28, 13, self.wall); m.gable(5, 13, 20, 28, 13, 12, self.roof, self.wall, "y", over=2.4, thick=1.8); self.turret(m, 23.4, 23, 5, 18, 13); arch(m, 10, 5, 8.6, 28.2, self.smooth, self.wood); win(m, 11, 15, 3, 4, 28.2, self.smooth); win(m, 22, 9, 2.6, 4, 28, self.smooth)

    def cottage(self, m):
        m.box(5, 12, 0, 41, 27, 14, self.wall); m.gable(5, 12, 41, 27, 14, 14, self.roof, self.wall, "x", over=2.4, thick=1.8); m.box(18, 18, 0, 31, 30, 17, self.wall); m.gable(18, 14, 31, 30, 17, 11, self.roof, self.wall, "y", over=2.4, thick=1.8); self.turret(m, 41, 23, 5, 21, 15, True); arch(m, 22, 5, 9, 30.2, self.smooth, self.wood); win(m, 23, 15, 3, 5, 30.2, self.smooth)
        for x in (8, 13.4, 32.6):
            win(m, x, 5, 2.6, 5, 27.2, self.smooth)
        m.box(39.4, 28.2, 9, 42.6, 28.6, 17, self.red)

    def manor(self, m):
        m.box(4, 16, 0, 44, 42, 5, self.base); m.box(6, 18, 4, 42, 40, 19, self.wall); m.box(5, 17, 19, 43, 41, 20.6, self.smooth); self.merlons(m, 9, 40, 41, 20.6); m.box(14, 20, 19, 34, 34, 30, self.wall); m.hip(14, 20, 34, 34, 30, 14, self.roof, over=2.4, ridge=4)
        self.turret(m, 7.4, 39, 5.4, 25, 16, True); self.turret(m, 40.6, 39, 5.4, 25, 16, True); m.box(17.5, 38, 0, 30.5, 44, 21, self.wall); m.box(16.8, 37.4, 21, 31.2, 44.6, 22.6, self.smooth); self.merlons(m, 17, 31, 44.6, 22.6, 3.9)
        arch(m, 20, 8, 12, 44.2, self.smooth, self.wood); m.box(22, 44.2, 14, 26, 44.8, 20.4, self.red); m.box(23, 44.8, 16.6, 25, 45, 18.6, GOLD)
        for x in (12, 33.6):
            win(m, x, 9, 2.8, 5, 40.2, self.smooth)
        for x in (17, 22.6, 28.2):
            win(m, x, 24, 2.8, 4, 34.2, self.smooth)
        win(m, 6, 14, 2.6, 4, 44.4, self.smooth); win(m, 39.4, 14, 2.6, 4, 44.4, self.smooth); m.box(18, 44, 0, 30, 47, 1.4, self.base)

    def lumber(self, m):
        m.box(3, 12, 0, 20, 27, 5, self.base); m.box(3.6, 12.6, 5, 19.4, 26.6, 12, Mat("35202e 573338 7e4c3a a86d45 cb935c e9c086", "plank")); m.gable(3, 12, 20, 27, 12, 11, self.roof, self.wood, "y", over=2.4, thick=1.8); door(m, 9, 5, 9, 27.2, self.smooth, self.dark); logs(m, 22, 29, self.wood, self.pale, 2, 5)

    def granary(self, m):
        m.cyl(16, 19, 10.4, 0, 21, self.wall, n=24); m.cyl(16, 19, 11, 0, 3, self.base, n=24); m.cyl(16, 19, 11.4, 18, 21, self.smooth, n=24); m.cone(16, 19, 13, 21, 38, self.roof, 24, eave=1); arch(m, 13, 6, 9, 29.4, self.smooth, self.wood); win(m, 14.6, 13, 2.8, 3, 30, self.smooth); m.dome(16, 19, 1.2, 37, GOLD, 3, 8)

    def shrine(self, m):
        m.box(3, 9, 0, 29, 31, 2.5, self.base); m.box(6, 11, 2.5, 26, 28, 4.5, self.smooth)
        for x in (8, 24):
            for y in (13, 26):
                m.box(x - 1.6, y - 1.6, 4.5, x + 1.6, y + 1.6, 18, self.smooth); m.cone(x, y, 2.4, 20, 28, self.roof, 8)
        flame(m, 16, 21, 5, 1.4); m.box(6, 11, 18, 26, 28, 20.4, self.smooth); m.hip(9, 14, 23, 25, 20.4, 17, self.roof, over=1, ridge=.4); m.dome(16, 19.5, 1.4, 36, GOLD, 3.4, 8)

    def infirmary(self, m):
        m.box(4, 12, 0, 28, 27, 14, self.wall); m.box(3.4, 11.4, 14, 28.6, 27.6, 15.4, self.smooth); self.merlons(m, 4, 28.6, 27.6, 15.4); m.box(9, 15, 0, 23, 29, 17, self.wall); m.gable(9, 13, 23, 29, 17, 13, self.roof, self.wall, "y", over=2.4, thick=1.8); cross(m, 16, 18, 29.6); arch(m, 13.2, 5.6, 9, 29.2, self.smooth, self.wood); self.turret(m, 27, 15, 3.4, 22, 10)

    def wellroof(self, m):
        m.cone(8, 9, 8, 14, 22, self.roof, 12, eave=.6)

    def fence(self, m):
        m.box(0, 3, 0, 32, 7, 6, self.wall); self.merlons(m, 1, 32, 7, 6, 4)

    def lamp(self, m):
        m.box(3, 3, 0, 5, 5, 11, self.dark); m.box(2, 2, 11, 6, 6, 15, FIRE2); m.cone(4, 4, 3.4, 15, 19, self.dark, 8)


# ------------------------------------------------------------------ 10
class Ink(Style):
    name = "Bold ink"
    note = "Dark outlines, flat colour in three steps, oversized roofs. Made to be read from across the room."
    opts = dict(outline=1, line="1c1430", crease=1.6, edge=.0, steps=1.6, contrast=1.05)
    tree = "ball"
    roof = Mat("8c1c3c 8c1c3c d8343c e8483c ff7850 ffa06c"); wall = Mat("b88c64 b88c64 f0d49c fce8b8 fff4d4 fff8e4"); roof2 = Mat("1c4a9c 1c4a9c 2c7cdc 3c94ec 6cc0fc a0dcff"); roof3 = Mat("a8601c a8601c f0a428 fcbc3c ffdc64 fff09c"); wood = Mat("50283c 50283c 94503c ac6444 d08c54 e8b070")
    base = Mat("50507c 50507c 8488a8 a0a4bc c8ccd8 e4e8ec"); dark = Mat("1c1430 1c1430 2c2044 2c2044 3c2c54"); pale = Mat("d08c54 e8b070 f8d090 ffe4b4 fff0d0"); cloth = Mat("a8601c a8601c f0a428 fcbc3c ffdc64 fff09c"); cloth2 = Mat("a8601c c87c20 e09424 f0a428 f0a428 fcbc3c"); leaf = Mat("0c5c4c 0c5c4c 1c9450 34ac50 78d84c b8f068")
    ink = Mat("1c1430 1c1430 1c1430 1c1430 1c1430")

    def barn(self, m, x0, y0, x1, y1, z, h, mt, over=3, rows=True):
        """A gambrel roof (two slopes a side), ridge towards us."""
        xm, hw = (x0 + x1) / 2, (x1 - x0) / 2
        pr = [(hw + over, z - 2), (hw * .72 + 1, z + h * .62), (0, z + h)]
        for y in (y0, y1):
            m.poly([(xm - hw, y, z), (xm + hw, y, z), (xm + hw * .72, y, z + h * .6), (xm, y, z + h * .97), (xm - hw * .72, y, z + h * .6)], self.wall)
        for s in (-1, 1):
            for (a, za), (b, zb) in zip(pr, pr[1:]):
                m.quad((xm + s * a, y0 - 2, za + 2.4), (xm + s * a, y1 + 3, za + 2.4), (xm + s * b, y1 + 3, zb + 2.4), (xm + s * b, y0 - 2, zb + 2.4), mt); m.quad((xm + s * a, y1 + 3, za - .6), (xm + s * a, y1 + 3, za + 2.4), (xm + s * b, y1 + 3, zb + 2.4), (xm + s * b, y1 + 3, zb - .6), mt)

    def iw(self, m, x, z, w, h, y):
        m.box(x - 1, y, z - 1, x + w + 1, y + .5, z + h + 1, self.ink); m.box(x, y + .5, z, x + w, y + .7, z + h, GLASS_M)

    def idoor(self, m, x, w, h, y, mt=None, z=0):
        m.box(x - 1, y, z, x + w + 1, y + .5, z + h + 1, self.ink); m.box(x, y + .5, z, x + w, y + .7, z + h, mt or self.wood); m.box(x + w - 2, y + .7, z + h / 2 - .5, x + w - 1, y + .8, z + h / 2 + .5, GOLD)

    def hut(self, m):
        m.box(6, 13, 0, 26, 28, 11, self.wall); self.barn(m, 6, 13, 26, 28, 11, 16, self.roof); self.idoor(m, 13.5, 5, 8, 28.2); self.iw(m, 14, 14, 4, 4, 28.2)

    def cottage(self, m):
        m.box(5, 12, 0, 43, 27, 12, self.wall); m.gable(5, 12, 43, 27, 12, 15, self.roof2, self.wall, "x", over=3.4, thick=3); m.box(16, 18, 0, 32, 29, 13, self.wall); self.barn(m, 16, 16, 32, 29, 13, 14, self.roof2, 2.4); self.idoor(m, 21.5, 5, 8.4, 29.2); self.iw(m, 22, 16, 4, 4, 29.2); self.iw(m, 8, 5, 4, 4, 27.2); self.iw(m, 36, 5, 4, 4, 27.2); m.box(36, 15, 14, 41, 19, 34, self.base)

    def manor(self, m):
        m.box(4, 16, 0, 44, 41, 18, self.wall); m.gable(4, 16, 44, 41, 18, 17, self.roof, self.wall, "x", over=3.4, thick=3.2); m.box(14, 24, 0, 34, 45, 20, self.wall); self.barn(m, 14, 20, 34, 45, 20, 19, self.roof, 3.4); self.idoor(m, 20.5, 7, 11, 45.2); self.iw(m, 21, 23, 6, 6, 45.2); self.iw(m, 7, 8, 4, 5, 41.2); self.iw(m, 37, 8, 4, 5, 41.2)
        m.box(38, 20, 22, 43, 25, 44, self.base); m.box(5, 20, 22, 10, 25, 44, self.base); m.box(16, 45, 15, 32, 45.6, 17, self.roof2)

    def lumber(self, m):
        m.box(3, 12, 0, 20, 27, 10, self.wood); self.barn(m, 3, 12, 20, 27, 10, 13, self.leaf, 2.4); self.idoor(m, 9, 5, 8, 27.2, self.dark); logs(m, 22.5, 29, self.wood, self.pale, 2, 5)

    def granary(self, m):
        m.cyl(16, 19, 10.6, 0, 20, self.wall, n=20); m.cyl(16, 19, 11, 12, 14, self.roof3, n=20); m.dome(16, 19, 12.4, 19, self.roof3, 13); m.dome(16, 19, 2, 31, self.wall, 3); self.idoor(m, 13, 6, 9, 29.6)

    def shrine(self, m):
        m.cyl(16, 20, 13.6, 0, 3, self.base); m.cyl(16, 20, 10.6, 3, 5.4, self.wall)
        for x in (7.6, 24.4):
            m.box(x - 2, 18, 5, x + 2, 22, 19, self.wall)
        flame(m, 16, 21, 5.4, 1.6); m.gable(6, 14, 26, 25, 19, 11, self.roof3, self.wall, "y", over=3.4, thick=3)

    def infirmary(self, m):
        m.box(4, 13, 0, 28, 28, 13, self.wall); self.barn(m, 4, 13, 28, 28, 13, 16, Mat("0c5c64 0c5c64 14948c 28ac9c 5cd8bc a0f4d8"), 2.6); self.idoor(m, 13, 6, 8, 28.2, self.roof2); cross(m, 16, 17.5, 28.4); self.iw(m, 7, 4, 3, 4, 28.2); self.iw(m, 22, 4, 3, 4, 28.2)

    def wellroof(self, m):
        m.gable(2, 5, 14, 11, 13.4, 8, self.roof2, self.wall, "y", over=2, thick=2.4)


STYLES = [Storybook(), Clay(), Norse(), Aegean(), Pagoda(), SunTemple(), Fairy(), Adobe(), Castle(), Ink()]
