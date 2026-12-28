# MiniGodus r9: the Storybook look

The owner picked art style 1 (Storybook village) after the graphics proof of concept. r9 makes it the only look of the game.

## Decisions
1. `gfx2` (terrain, sprites, night light, bars) replaces the r8 renderer. No runtime switch, no `GC_GFX2` define. The r8 art, its generators and its renderer
   code go to `archive/r8/` (kept for reference, compiled by nothing).
2. The bars stay white on black with the bold letters.
3. Game rules, save format, web pages, recovery layer and flash-save limits do not change. An r8 save must load.

## Budgets
| what | r8 | r9 limit |
|---|---|---|
| `quest` and `test` image | 454048 / 461824 B | 465000 B each (CI fails at 481280) |
| static RAM | - | +3 KB at most over r8 (free heap must stay above 22 KB) |
| drawing cost of a map frame, `tools/clockbench/run.sh`, day | 0.61-0.73 M cc | 1.2 M cc (the proof of concept needs 5.0-5.3 M) |
| the same, night | 0.72-0.84 M cc | 1.5 M cc (the proof of concept needs 6.0-6.4 M) |
| stack in a strip render | - | 1.5 KB at most |

The clock sends only strips that are marked dirty. The animation of r9 must therefore mark strips like r8 does: never the whole map on every tick while the
camera stands still. Water moves about 3 times a second, villagers and shaman mark their own rows.

## Art contract (`art/gen.py` writes `lib/gamecore/src/gfx2_art.h`)
- `G2_SPR[id]` {w bytes, h, ox, oy, pal, off_hi}; 4 bits per pixel; 0 clear, 1-13 colours, 14 window glass, 15 shadow.
- Buildings in snow: no second sprite any more. A building's snowy palette follows its palette: draw with palette `pal + 1`.
- Monuments: `G2_MON0..4` (pyramid, stone circle, great tree, obelisk, temple), finished, on a 48x48 footprint. Stages: 0 `G2_MONSITE`; 1 `G2_MONBASE`;
  2, 3, 4 = `G2_MONBASE`, then the finished sprite cut to its lowest 1/4, 1/2, 3/4, then the wooden `G2_SCAFF` over it; 5 finished.
- Stairs: `G2_STAIRS_S/N/E`, west is east flipped. They lie over the edge between the two layers (see `stairs_at`).
- Text: `G2_FBIG`, `G2_FMID`.

## Stairs and "bridges"
The east-west stairs of r8 are striped planks: on flat ground, and next to each other, they read as bridges. r9 draws them on the cliff edge as steps that go
down, and at most one flight per pair of tiles.
