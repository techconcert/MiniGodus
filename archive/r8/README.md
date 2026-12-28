# r8 renderer and art (archive)

The look of MiniGodus up to r8, kept for reference after r9 replaced it (docs/DESIGN-R9.md). Nothing here is compiled, run or checked by CI.

- `renderer.cpp.txt`: the removed drawing code of the game core.
- `assets/`: the PNG sheets only r8 drew with. `tools/`: the scripts that made them (frozen: their paths still point where the files used to be).
- `src/`: the art id headers the r8 renderer used.

The display-test scene still uses `assets/src/tiles.png` and `chars.png` (`tools/png2tiles.py`).
