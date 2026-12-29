// The renderer of the game map and the bars (gfx2.inc.h, part of village.cpp). Used by godus.cpp.
#pragma once
#include "platform.h"
struct G2Shaman { int x, y, dir, moving, sleeping, raise, praying, cast /* -1: not casting */, wtx, wty, robe; };
struct G2Top { uint8_t icon[2]; char num[2][5]; char temp[8]; char clock[6]; int wx, night; };
#if GQ_TEST_SCENE
void gfx2_test_strip(uint16_t* out, int strip_y0, const G2Shaman* walker, int water_frame);      // the display test's picture under its bars
#endif
enum { G2_BLK = 24, G2_COLS = GC_W / G2_BLK };      // a map strip is 10 blocks of 24 columns: the unit that is redrawn
void gfx2_tick(uint32_t dt, const G2Shaman* sh, int cam_x, int cam_y);      // moves the animations on and marks the map blocks that changed
void gfx2_clip(int x0, int x1);                        // the screen columns gfx2_map draws (multiples of G2_BLK); 0, GC_W: all
void gfx2_map(uint16_t* out, int wx0, int wy0, int strip, const G2Shaman* sh);
void gfx2_top(uint16_t* out, const G2Top* t);
void gfx2_band(uint16_t* out, const char* text);
int  gfx2_text_width(const char* s, int mid);                    // the bold letters; mid 1: the narrower face
void gfx2_text(uint16_t* out, int strip_y0, int x, int y, const char* s, int mid, uint16_t col);      // 16 rows from screen row y
void gfx2_monument(uint16_t* out, int strip_y0, int x, int bottom, int stage, int type);      // the monument, footprint left edge x, ending at screen row bottom
