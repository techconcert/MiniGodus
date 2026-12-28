#!/usr/bin/env bash
# Builds poc/gfx2/dist/index.html: before and after of the same live scene, both drawn by the real game core.
set -euo pipefail
cd "$(dirname "$0")/../.."
python3 poc/gfx2/gen.py
mkdir -p poc/gfx2/dist
SEED=$(python3 -c "import sys;sys.path.insert(0,'tools');import make_screenshots as m;print(m.seed_for_type(4,3))")
${CLANG:-clang} --target=wasm32 -O2 -ffreestanding -nostdlib -fno-exceptions -fno-rtti -fno-builtin -Wall -Wextra -Werror=return-type \
  -DGC_GFX2 -DMON_SEED="$SEED" -Ipoc/gfx2 -Ilib/gamecore/src -Wl,--no-entry -Wl,--strip-all -Wl,-z,stack-size=65536 \
  -o poc/gfx2/dist/poc.wasm lib/gamecore/src/*.cpp poc/gfx2/scenes.cpp
node poc/gfx2/pack.js
