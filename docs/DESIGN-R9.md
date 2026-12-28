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
| `quest` and `test` image | 454048 / 461824 B | 475000 B each (CI fails at 481280) |
| static RAM | - | +3 KB at most over r8 (free heap must stay above 22 KB) |
| drawing cost of a map frame, `tools/clockbench/run.sh`, day | 0.61-0.73 M cc | 1.2 M cc (the proof of concept needs 5.0-5.3 M) |
| the same, night | 0.72-0.84 M cc | 1.5 M cc (the proof of concept needs 6.0-6.4 M) |
| stack in a strip render | - | 1.5 KB at most |

The clock sends only strips that are marked dirty. The animation of r9 must therefore mark strips like r8 does: never the whole map on every tick while the
camera stands still. Water moves about 3 times a second, villagers and shaman mark their own rows.

## Reached
Day 2.0-2.2 M cc, night 2.4-2.6 M cc (the proof of concept: 5.0-5.3 / 6.0-6.4). The limits above are not met; the picture was kept instead. With a still camera
about 5 of the 13 map strips are redrawn per tick, so this matters mostly while the camera scrolls. Real frame rates must be read on the clock's status page.

## Art contract (`art/gen.py` writes `lib/gamecore/src/gfx2_art.h`)
- `G2_SPR[id]` {w = width / 2, h, ox, oy, pal, off_hi}; rows packed one after the other from `G2_DATA[off_hi]`, see `pack_row` in `art/gen.py`;
- Buildings in snow: no second sprite any more. A building's snowy palette follows its palette: colour v is `G2_PAL[pal + v]`, in snow `G2_PAL[pal + 13 + v]`.
- Monuments: `G2_MON0..4` (pyramid, stone circle, great tree, obelisk, temple), finished, on a 48x48 footprint. Stages: 0 `G2_MONSITE`; 1 `G2_MONBASE`;
  2, 3, 4 = `G2_MONBASE`, then the finished sprite cut to its lowest 1/4, 1/2, 3/4, then the wooden `G2_SCAFF` over it; 5 finished.
- Stairs: `G2_STAIRS_S/N/E`, west is east flipped. They lie over the edge between the two layers (see `stairs_at`).
- Text: `G2_FBIG`, `G2_FMID`.

## Stairs and "bridges"
The east-west stairs of r8 are striped planks: on flat ground, and next to each other, they read as bridges. r9 draws them on the cliff edge as steps that go
down, and at most one flight per pair of tiles.

## Work split
`art/` and the generated `gfx2_art.h` belong to the art side (`python3 art/gen.py`, `python3 art/sheet.py out.png`). Everything else is the developer's.

## How to make the terrain cheap (starting points)
- The height field moves by at most `n * 8` = 64 of 256, so a 16x16 cell whose four corner tiles have the same layer, and no snow or yard flag, is one flat
  layer. It needs no per-pixel surface: fetch a texture row and look up 8 ready colours in RAM. Only the shadow under a cliff (at most 14 rows down from an edge)
  and the 4 columns right of higher ground can reach into it.
- Resolve the climate ramps into a RAM table once per world (12 x 8 colours, and their dark versions), also the two water ramps.
- Read textures 32 bits at a time from aligned flash words (`pgm_read_dword`), not byte by byte. Same for sprites.
- Skip sprites by strip and column before any other work; hoist constants; keep the hot loops `-O2` with a function attribute if it pays.
- Night: a 32-entry table per colour channel and light level, light sources collected once per strip, the unlit parts in a loop of their own.
- Water: open water changes slowly; one caustic layer from a table and a step of about 3 per second is enough.
