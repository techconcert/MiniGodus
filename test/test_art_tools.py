"""Art tool tests: lib/gamecore/src/assets_gen.h is what tools/png2tiles.py produces today (the 5x7 font, the palette and the display test's
sheets), deterministically and within its budget, and the palette is sane. (The game's own art, gfx2_art.h, is made by art/gen.py and is
committed as generated.)

    python3 test/test_art_tools.py
"""
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))

import palette  # noqa: E402


def check(cond, msg):
    if not cond:
        print("FAIL:", msg)
        sys.exit(1)


def test_palette():
    check(len(palette.PALETTE) == 16 and len(set(rgb for _, _, rgb in palette.PALETTE)) == 16, "master palette distinct")


def test_png2tiles():
    with tempfile.TemporaryDirectory() as d:
        outs = []
        for i in range(2):
            out = os.path.join(d, f"a{i}.h")
            subprocess.check_call([sys.executable, os.path.join(ROOT, "tools", "png2tiles.py")],
                                  env=dict(os.environ, PNG2TILES_OUT=out), stdout=subprocess.DEVNULL)
            outs.append(open(out).read())
        check(outs[0] == outs[1], "png2tiles is deterministic")
        committed = open(os.path.join(ROOT, "lib", "gamecore", "src", "assets_gen.h")).read()
        check(outs[0] == committed, "assets_gen.h is stale: run python tools/png2tiles.py")
        for name in ("GC_PALETTE", "GC_FONT", "GC_TILES_CELLS", "GC_CHARS_CELLS"):
            check(name in outs[0], f"{name} is generated")
        # budget: only the font, the palette and the display test's two sheets (about 15 KB in flash). The sum counts declarations and
        # definitions, so it is twice the bytes in flash.
        size = 0
        for m in re.finditer(r"const (?:uint8_t|uint16_t) (GC_\w+)\[([\d\]\[]+)\]", outs[0]):
            dims = [int(x) for x in re.findall(r"\d+", m.group(2))]
            n = 1
            for x in dims:
                n *= x
            size += n * (2 if "uint16_t" in m.group(0) else 1)
        print("art tables:", size // 2, "bytes")
        check(size < 32 * 1024, f"art tables are {size} bytes (declarations and definitions), over the budget")


if __name__ == "__main__":
    test_palette()
    test_png2tiles()
    print("test_art_tools: all passed")
