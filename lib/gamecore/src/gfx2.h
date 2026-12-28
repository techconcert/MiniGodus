// Interface between the game core and the proof-of-concept renderer (only used when GC_GFX2 is defined).
#pragma once
#include <stdint.h>
struct G2Shaman { int x, y, dir, moving, sleeping, raise, praying, cast /* -1: not casting */, wtx, wty, robe; };
struct G2Top { uint8_t icon[2]; char num[2][5]; char temp[8]; char clock[6]; int tx, cx, wx, night; };
extern int g_gfx2;
void gfx2_tick(uint32_t dt);
void gfx2_map(uint16_t* out, int wx0, int wy0, int strip, const G2Shaman* sh);
void gfx2_top(uint16_t* out, const G2Top* t);
void gfx2_band(uint16_t* out, const char* text);
