# MiniGodus r10: smooth movement

Reading from the owner's clock with r9: 27 FPS on average, longest loop 120 ms, and the walk of the shaman is not smooth.

## Cause
- The camera follows every step, and every camera step redraws the whole map. One full map frame is about 6.8 M instructions plus 20 ms of SPI, which is about
  90 to 110 ms on the clock. So while he walks the picture changes about 10 times a second and he jumps 4 pixels at a time.
- With a still camera a strip is redrawn over its whole width even if only one villager moved in it.
- All water moves on the same tick, 3 times a second: with a lot of water in view that is a full redraw, a hitch.
A full frame cannot be made 3 times cheaper with this picture. So the camera must stand still most of the time, and a still view must cost little.

## 1. Redraw only the blocks that change
- A map strip is 10 blocks of 24 columns (`G2_BLK = 24`). `g2_signature` hashes per strip and block; `g2_mix` gets a column range (world x0 .. x1 - 1) too.
  Everything it mixes in gets its real extent, checked against what the draw code touches (shadows, foot shadow, tool, icon, smoke drift, lamps, stairs,
  cliff shadows that fall 4 columns to the right).
- API (gamecore.h): `gc_dirty_cols(s)` returns the 10-bit block mask of strip s (all ones for a strip marked through `g_dirty`), and
  `gc_render_part(s, out, x0, x1)` draws only columns x0 .. x1 - 1 (multiples of 24) of the strip into the same 240-wide buffer; the other columns are
  undefined afterwards. `gc_render_strip` = the whole width. `gc_dirty_mask` keeps its meaning. `gc_clear_dirty` clears both.
- Renderer: a clip range in two statics. Terrain, sprites, night light, clouds, fog, colour depth work only inside it. The rows that the terrain carries from
  strip to strip are reused only if the clip range is the same. That reuse must compare a pass counter, not `g2_ms`, because of 2.
- Firmware: per dirty strip, runs of dirty blocks; runs with at most one clean block between them are joined. New `lcd::pushRect(x, y, w, h, px)` with
  a source stride of 240 (row by row `SPI.writeBytes`, aligned to 4 bytes); a full-width run uses `pushRows`. `gc_clear_dirty` moves behind the drawing.

## 2. Water rolls over the map
Strip k takes its water phase from `(time + (k - 1) * W_STEP / 13) / W_STEP`: one or two strips per tick instead of all at once. Only blocks with water are marked.

## 3. Rain and snow
Rain marks the blocks its drops leave and enter, not the whole map. Snow and lightning may stay as they are.

## 4. Calm camera
- The camera stands still while the shaman is inside the view with a margin: 40 px to the left and right edge, 36 px to the top and bottom edge
  (measured to his 16x16 tile; not on a side where the view is at the border of the world).
- When he crosses the margin it glides once to a new place: centred on the tile he is walking to, but so that he keeps at least 56 px (x) / 48 px (y) from the edges.
- The glide is time based with a soft start and stop, at most 170 px/s (never more than 8 px in 33 ms), and starts anew if he crosses the margin again.
- When he goes to bed the view glides once until he is in its middle.
- `GQ_DBG` camera placement and the free camera work as before. The game state must not depend on the camera.

## Limits
- Static RAM: at most +300 B over r9 (move constant tables to flash where needed). Images below 481000 B; r9 has 475936 / 477648 B, so at most about +3 KB of code.
- Flash tables only through `GC_RD8/16/32`. No heap, no libc, no floats. Save format and game rules unchanged.

## Acceptance
- `test_dirty`: the picture made of only the marked blocks equals a full redraw, pixel for pixel, in all cases (blocks outside the clip range filled with a
  poison colour before each part is drawn); prints the average share of the map redrawn per tick, in blocks, for a still camera while he walks.
- `tools/clockbench`: new lines for the cost of a tick's redraw while he walks with a still camera (average and worst of 300 ticks, 24 villagers), old and new.
  Goal: average below 0.35 M cc. A full frame must not cost more than 3 % more than in r9.
- `test_worldgen` or `test_shaman`: over long walks the camera moves in fewer than 30 % of the ticks in which he walks, and he is never outside the view.

## Reached (counted in QEMU, not measured on the clock)
Redraw of a tick while he walks with a still camera, 24 villagers: 0.23 / 0.31 / 0.48 M cc on average for three worlds (r9: 1.7 to 2.0). The third world misses the
0.35 M goal. The worst tick can still be a full redraw (2.1 M), when the weather or the light changes. A full frame costs what it did in r9. The camera moves
in 11.6 % of the ticks in which he walks.
