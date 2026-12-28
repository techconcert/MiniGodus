# styles: ten art directions for buildings and props

The user picks one by number; the picked style then replaces the building and prop sprites of `poc/gfx2`. Nothing here is part of the firmware.

- `r3.py`: small 3D model to pixel art renderer (numpy). Every sprite is cut to 13 colours, the limit of the 4-bit sprites on the clock.
- `styles.py`: the ten styles, one class each. Each function models one thing on its real footprint (16 px per tile).
- `sheets.py outdir`: one numbered PNG per style. `page.py outdir dist/index.html`: the page.

One style (12 kinds of sprite) takes 8.5 to 12.3 KB of flash as uncompressed 4-bit sprites.
