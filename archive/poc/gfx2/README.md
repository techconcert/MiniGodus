# gfx2: graphics proof of concept

A second renderer for the game core, used only when `GC_GFX2` is defined. The firmware build never defines it.

- `art_base.py`, `art_sprites.py`: every sprite, painted by code. `sheet.py out.png` makes a contact sheet.
- `gen.py`: textures, colour ramps and sprites, packed into `gfx2_art.h`.
- `gfx2.inc.h`: terrain, sprites, shadows, night light, bars. Integer maths, one 240x16 strip at a time, no heap.
- `scenes.cpp`, `page.html`, `pack.js`, `build.sh`: the before/after page (`dist/index.html`). Needs clang, lld, node and python3.

Measured against r8 (x86 host, so only the ratios mean anything): 9 to 12 times the drawing time per frame, most of it terrain;
+64 KB of flash before any old art is removed (r8 has 27 KB free under the 470 KB CI check; all the old art tables together are 40 KB); +2.6 KB of static RAM.
Not measured on the clock.
