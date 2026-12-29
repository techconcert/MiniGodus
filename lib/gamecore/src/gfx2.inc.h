// gfx2: the renderer of the game map and the bars (r9 "Storybook"). Included at the end of village.cpp.
// Same rules as the core: no heap, no libc, no floating point, one 240x16 strip at a time, integer maths only.
// It reads the game state and changes nothing in the game.
//
// Dirty blocks: everything drawn on the map depends only on the game state and on the display state below. The display state moves in one place,
// gfx2_tick(), where g2_signature() then hashes what every 24 px block of every map strip shows and marks the blocks whose hash changed. So parts
// drawn at different times still fit together (no tearing), and a still picture is not sent again. A part of a strip is drawn inside the clip range
// g2_x0 .. g2_x1 only (nature.inc.h); inside it every pixel is the one of a whole redraw.
#include "gfx2_art.h"
#include "gfx2.h"

static uint32_t g2_time, g2_ta;                 // real time, and the animation clock (steps of A_STEP ms)
static uint32_t g2_wms;                         // the time of the last refresh: each strip takes its water phase from it (g2_water_phase)
static uint16_t g2_fph;                         // flicker phase (steps of F_STEP ms)
static uint16_t g2_pass;                        // counts refreshes and passes: the terrain reuses rows only within one
static uint8_t  g2_last_strip, g2_acc;
static int16_t  g2_vx[MAXV], g2_vy[MAXV];       // where each villager is drawn (glides to his tile)
static uint8_t  g2_night;                       // 1: the strip is lit by moonlight and lamps
static uint8_t  g2_snowy;                       // roofs carry snow
static uint32_t g2_sig[13][G2_COLS];            // what the blocks of map strips 1..13 showed at the last refresh
static int g2_force_glass;                      // 1: value 14 is window glass even with a palette given (snowy roofs)
enum { A_STEP = 160, W_STEP = 340, F_STEP = 330, REFRESH_MS = 30, GLIDE_MS = 16 };
// water rolls over the map: strip k (1..13) changes its phase a thirteenth of a step after the one above it
static inline uint32_t g2_water_phase(int k) { return (g2_wms + (uint32_t)((k - 1) * W_STEP / 13)) / W_STEP; }

enum { M_SAND, M_G3, M_G4, M_G5, M_G6, M_ROCK, M_DIRT, M_CLIFF, M_RCLIFF, M_SNOW, M_SOIL, M_ICE, M_COUNT };
static const uint8_t G2_EASE[16] = {0, 0, 1, 2, 3, 4, 6, 7, 9, 10, 12, 13, 14, 15, 16, 16};

static inline int g2_t4(const uint8_t* t, int x, int y) { uint8_t v = GC_RD8(t + (y << 5) + (x >> 1)); return (x & 1) ? (v & 15) : (v >> 4); }
static inline uint16_t g2_ramp(int m, int i) { return GC_RD16(&G2_RAMP[g_world.climate * (M_COUNT * 8) + m * 8 + (i < 0 ? 0 : (i > 7 ? 7 : i))]); }
static inline uint16_t g2_dark(uint16_t c) { return (uint16_t)(((c >> 1) & 0x7BEF) + ((c >> 3) & 0x18E3)); }        // 62%
static inline int g2_noise(int x, int y) { return g2_t4(G2_NOISE, x & 63, y & 63) - 8; }
// The sprite table lies in flash: read it through the flash helpers (a plain struct copy does byte loads, which fault on the ESP8266).
static inline G2Spr g2_info(int id) {
  const G2Spr* p = &G2_SPR[id];
  G2Spr s = {GC_RD8(&p->w), GC_RD8(&p->h), (int8_t)GC_RD8(&p->ox), (int8_t)GC_RD8(&p->oy), GC_RD16(&p->pal), GC_RD16(&p->off_hi)};
  return s;
}

// The strip the sprites go to and the world pixel of its top left corner: set once, read by everything that draws things.
static uint16_t* g2_out;
static int g2_wx0, g2_wy0;

// ---------------------------------------------------------------- sprites
// Rows are packed one after the other (pack_row in art/gen.py): a byte with the number of bytes that follow, then tokens. 0x0n: n clear pixels.
// 0xFn: n + 1 shadow pixels. 0x00, 0xcn: n + 5 pixels of colour c. 0xab: pixel a, then pixel b. Clear pixels at the end of a row are left out.
struct G2Draw {
  uint16_t* dst;                               // the strip row being drawn
  const uint16_t* pal;
  int x, w, r;                                 // screen column of the sprite's left edge, its width, the sprite row
  int flip, glass, thin;                       // thin >= 0: smoke (age t: half see-through, thinned by dithering)
};
static GC_NOINLINE void g2_span(const G2Draw& d, int c, int n, int v) {          // n pixels of value v from sprite column c
  int a = d.x + (d.flip ? d.w - c - n : c), e = a + n;
  if (a < g2_x0) a = g2_x0;
  if (e > g2_x1) e = g2_x1;
  if (a >= e) return;
  uint16_t* p = d.dst + a;
  uint16_t* end = d.dst + e;
  if (d.thin >= 0) {
    for (int px = a; px < e; px++, p++) {
      c = px - d.x;
      if (g2_bayer((d.r & 3) * 4 + (c & 3)) * 4 >= d.thin - 4) *p = blend50(*p, 0xDEFC);      // it thins out as it rises
    }
  } else if (v == 15) {
    do { *p = g2_dark(*p); } while (++p < end);
  } else if (v == 14 && d.glass) {
    for (int px = a; px < e; px++, p++) {
      c = d.flip ? d.x + d.w - 1 - px : px - d.x;
      *p = g2_night ? ((c + d.r) & 3 ? 0xFEAE : 0xFFB6) : ((c + d.r) & 2 ? 0x3A6E : 0x5BD3);
    }
  } else {
    uint16_t col = GC_RD16(&d.pal[v]);
    do { *p = col; } while (++p < end);
  }
}
// Draws the rows from 'from' on of a sprite that lie in this strip.
GC_HOT static void g2_blit(int wx, int wy, int id, int flip, const uint16_t* pal, int sway, int from = 0, int thin = -1) {
  uint16_t* const out = g2_out; const int wx0 = g2_wx0; const int wy0 = g2_wy0;
  G2Spr s = g2_info(id);
  int y = wy + s.oy, w = s.w * 2, x = wx - wx0 + (flip ? 0 : s.ox);
  if (y >= wy0 + GC_STRIP_H || y + s.h <= wy0 || x >= g2_x1 || x + w <= g2_x0) return;
  int r0 = y < wy0 ? wy0 - y : 0, r1 = y + s.h > wy0 + GC_STRIP_H ? wy0 + GC_STRIP_H - y : s.h;
  if (r0 < from) r0 = from;
  G2Draw d;
  d.pal = pal ? pal : &G2_PAL[s.pal]; d.w = w; d.flip = flip; d.glass = !pal || g2_force_glass; d.thin = thin;
  const uint8_t* p = &G2_DATA[s.off_hi];
  for (int r = 0; r < r0; r++) p += 1 + GC_RD8(p);
  for (int r = r0; r < r1; r++) {
    const uint8_t* end = p + 1 + GC_RD8(p);
    p++;
    d.dst = out + (y + r - wy0) * GC_W;
    d.r = r;
    d.x = x + (sway && r < s.h / 2 ? sway : 0);
    int c = 0;
    if (thin < 0 && !flip && d.x >= 0 && d.x + w <= GC_W) {      // wholly on the screen and not mirrored: plain colours go straight in
      uint16_t* q = d.dst + d.x;
      while (p < end) {
        int t = GC_RD8(p++), v = t >> 4, n = t & 15;
        if (!t) { t = GC_RD8(p++); v = t >> 4; n = (t & 15) + 5; }
        else if (!v) { c += n; continue; }
        else if (v == 15) n++;
        else {                                      // a pair
          if (v < 14) q[c] = GC_RD16(&d.pal[v]); else g2_span(d, c, 1, v);
          if (n) { if (n < 14) q[c + 1] = GC_RD16(&d.pal[n]); else g2_span(d, c + 1, 1, n); }
          c += 2;
          continue;
        }
        if (v < 14) { uint16_t col = GC_RD16(&d.pal[v]); for (uint16_t* o = q + c, *stop = o + n; o < stop; o++) *o = col; }
        else g2_span(d, c, n, v);
        c += n;
      }
      continue;
    }
    while (p < end) {
      int t = GC_RD8(p++), v = t >> 4, n = t & 15;
      if (!t) { t = GC_RD8(p++); v = t >> 4; n = (t & 15) + 5; }
      else if (!v) { c += n; continue; }
      else if (v == 15) n++;
      else {                                      // a pair
        g2_span(d, c, 1, v);
        if (n) g2_span(d, c + 1, 1, n);
        c += 2;
        continue;
      }
      g2_span(d, c, n, v);
      c += n;
    }
  }
}
static GC_NOINLINE void g2_spr(int wx, int wy, int id) { g2_blit(wx, wy, id, 0, 0, 0); }

static void g2_foot(int cx, int cy, int r) {
  uint16_t* const out = g2_out; const int wx0 = g2_wx0; const int wy0 = g2_wy0;       // a soft shadow under somebody
  for (int y = cy - 2; y <= cy + 1; y++) {
    if (y < wy0 || y >= wy0 + GC_STRIP_H) continue;
    int w = (y == cy - 2 || y == cy + 1) ? r - 2 : r;
    for (int x = cx - w - wx0; x < cx + w - wx0; x++) if (x >= g2_x0 && x < g2_x1) out[(y - wy0) * GC_W + x] = g2_dark(out[(y - wy0) * GC_W + x]);
  }
}

// ---------------------------------------------------------------- terrain
// The 32x32 height map is read as a smooth surface: heights are eased between tile centres and wobbled by a noise texture, and each whole
// step of that surface is a contour. That gives round, organic terraces and shores from the same map.
// The wobble is less than a quarter step, so the 16x16 cell between four tile centres that agree (height, snow, worn earth) is one flat layer:
// it needs no surface, only its texture. Cells with four water tiles are water all over. Only the other cells, and pixels that a cliff or
// higher ground next to them can reach, take the long way.
enum { TW = GC_W + 4 };                          // 4 columns to the left for the shadows that fall to the right
enum { G2_NC = 17, G2_CROWS = 4 };                     // cells a row crosses; cell rows that a strip and its warm-up reach
enum { DROP_NONE = 16 };                         // a drop that many rows up throws no cliff and no shadow any more
enum { G2C_MIXED = 0, G2C_WATER = 1 << 20, G2C_FLAT = 2 << 20, G2C_MASK = 3 << 20 };
alignas(4) static uint8_t g2_lv[3][TW];                   // layer of each pixel of the last three rows computed
alignas(4) static uint8_t g2_fr[3][TW];                   // the water depth, or bit 0 snow and bit 1 worn earth
alignas(4) static uint8_t g2_drop[TW], g2_up[TW], g2_prev[TW];        // rows since the ground dropped, and the layer above the drop
static uint32_t g2_cell[G2_CROWS][G2_NC];              // corners: heights (4 x 3 bits), snow (4), worn (4), and the kind
static uint8_t g2_tag[3][G2_NC];                    // the flat value a cell's span of a row slot holds, 0: something else
typedef uint32_t __attribute__((__may_alias__)) G2Word;         // four of the bytes above at once
static inline uint32_t g2_w(const uint8_t* p) { return *(const G2Word*)(const void*)p; }
static uint16_t g2_rt[M_COUNT * 8], g2_wt[16];   // this climate's ramps, in RAM
static uint8_t g2_rt_clim;                       // the climate they were made for, + 1
static uint16_t g2_gr[4][32];                    // the grass ramps by [level - 3][step * 8 + shade]: the middle shades one darker, as is, one lighter
static uint8_t g2_patch[4][16];                  // by screen row & 3 and noise value: the grass shade step of the four dither columns, 2 bits each
static void g2_tables(void) {
  for (int i = 0; i < M_COUNT * 8; i++) g2_rt[i] = GC_RD16(&G2_RAMP[g_world.climate * (M_COUNT * 8) + i]);
  for (int i = 0; i < 16; i++) g2_wt[i] = GC_RD16(&G2_WATER[g_world.climate * 16 + i]);
  for (int L = 0; L < 4; L++)
    for (int i = 0; i < 24; i++) { int v = i & 7; g2_gr[L][i] = g2_rt[(M_G3 + L) * 8 + ((unsigned)(v - 3) <= 2 ? v + (i >> 3) - 1 : v)]; }
  for (int y = 0; y < 4; y++)
    for (int n = 0; n < 16; n++) {             // wide soft patches that hide the 64 pixel repeat of the grass
      int code = 0;
      for (int x = 0; x < 4; x++) { int v = (n - 8) * 2 + (g2_bayer(y * 4 + x) >> 1) - 4; code |= (1 + (v > 6) - (v < -9)) << (x * 2); }
      g2_patch[y][n] = (uint8_t)code;
    }
}
static uint8_t g2_yard[WM * WM / 8];             // tiles with a house: the grass round them is worn

static int g2_is_house(int tp) { return tp != B_FIELD && tp != B_ORCHARD && tp != B_PEN && tp != B_FISH && tp != B_MONUMENT; }
static void g2_yards(void) {
  for (int i = 0; i < WM * WM / 8; i++) g2_yard[i] = 0;
  for (int b = 0; b < MAXB; b++) {
    if (!bused(b) || !g2_is_house(btype(b))) continue;
    int w, h;
    bdims(b, &w, &h);
    for (int y = B[b].y; y < B[b].y + h; y++) for (int x = B[b].x; x < B[b].x + w; x++) if (x < WM && y < WM) g2_yard[(y * WM + x) >> 3] |= (uint8_t)(1 << (x & 7));
  }
}

static uint32_t g2_corner(int x, int y, int n) {          // tile x, y as corner n of a cell
  x = x < 0 ? 0 : (x > WM - 1 ? WM - 1 : x);
  y = y < 0 ? 0 : (y > WM - 1 ? WM - 1 : y);
  uint8_t m = g_map[y * WM + x];
  return ((uint32_t)MT_H(m) << (3 * n)) | ((uint32_t)((m >> 3) & 1) << (12 + n)) | ((uint32_t)((g2_yard[(y * WM + x) >> 3] >> (x & 7)) & 1) << (16 + n));
}
static void g2_cells(int tx0, int ty0, int j0, int j1) {
  for (int r = 0; r < G2_CROWS; r++)
    for (int j = j0; j <= j1; j++) {
      int x = tx0 + j, y = ty0 + r;
      uint32_t c = g2_corner(x, y, 0) | g2_corner(x + 1, y, 1) | g2_corner(x, y + 1, 2) | g2_corner(x + 1, y + 1, 3);
      uint32_t h = c & 7, s = (c >> 12) & 15, d = c >> 16;
      if (!(c & 0xDB6)) c |= G2C_WATER;              // every height 0 or 1
      else if ((c & 0xFFF) == h * 0x249 && (s == 0 || s == 15) && (d == 0 || d == 15)) c |= G2C_FLAT;
      g2_cell[r][j] = c;
    }
}

static GC_NOINLINE void g2_texrow(uint32_t* to, const uint8_t* tex, int y) {       // one row of a 64x64 texture: 8 aligned words
  const uint32_t* from = (const uint32_t*)(const void*)(tex + ((y & 63) << 5));
  for (int i = 0; i < 8; i++) {            // the nibbles of each byte change places, so that pixel x of a word is its nibble x
    uint32_t w = GC_RD32(from + i);
    to[i] = ((w & 0x0F0F0F0Fu) << 4) | ((w >> 4) & 0x0F0F0F0Fu);
  }
}
static inline int g2_nib(const uint32_t* row, int x) { return (int)(row[(x >> 3) & 7] >> ((x & 7) << 2)) & 15; }

// Where the cells of a row begin and end. Column i of a row is world pixel wx0 + i - 4; cell 0 is the one of column 0.
// ca .. cb: the columns that are computed, the clip range and what its pixels look at (4 to each side).
struct G2Span { int first, cy0, ca, cb, j0, j1; };   // first: column where cell 0 starts (-15..0); cy0: cell row of g2_cell[0]; j0 .. j1: cells

GC_HOT static void g2_row(const G2Span& sp, int k, int wx0, int wy) {      // computes row wy into ring slot k
  int v = wy - 8, sy = G2_EASE[v & 15];
  const uint32_t* cell = g2_cell[(v >> 4) - sp.cy0];
  uint32_t noise[8];
  int have = 0;
  for (int j = sp.j0, a = sp.first + sp.j0 * 16; j <= sp.j1; j++, a += 16) {
    uint32_t c = cell[j];
    int i = a < sp.ca ? sp.ca : a, e = a + 16 > sp.cb ? sp.cb : a + 16;
    if ((c & G2C_MASK) == G2C_FLAT) {
      int h = c & 7, fl = ((c >> 12) & 1) | (((c >> 16) & 1) << 1);
      int tag = 0x80 | h | (fl << 3);
      if (g2_tag[k][j] == tag) continue;
      g2_tag[k][j] = (uint8_t)tag;
      int fr = h == 2 ? fl | (63 << 2) : fl;                   // flat sand is all dry beach
      for (; i < e; i++) { g2_lv[k][i] = (uint8_t)h; g2_fr[k][i] = (uint8_t)fr; }
      continue;
    }
    g2_tag[k][j] = 0;
    if (!have) { g2_texrow(noise, G2_NOISE, wy); have = 1; }
    int iy = 16 - sy;
    int a0 = (int)(c & 7) * iy + (int)((c >> 6) & 7) * sy, a1 = (int)((c >> 3) & 7) * iy + (int)((c >> 9) & 7) * sy;
    int s0 = (int)((c >> 12) & 1) * iy + (int)((c >> 14) & 1) * sy, s1 = (int)((c >> 13) & 1) * iy + (int)((c >> 15) & 1) * sy;
    int d0 = (int)((c >> 16) & 1) * iy + (int)((c >> 18) & 1) * sy, d1 = (int)((c >> 17) & 1) * iy + (int)((c >> 19) & 1) * sy;
    int base = a0 * 16 + 128, rise = a1 - a0;
    if (!(c & 0xFF000u)) {                       // no snow, no worn earth: only the layer and the water depth
      for (; i < e; i++) {
        int X = wx0 + i - 4, f = base + rise * G2_EASE[(X - 8) & 15] + g2_nib(noise, X) * 8 - 64;      // never outside 0 .. 8 * 256
        int L = f >> 8, fr = 0;
        if (L <= 1) { int w = (512 - f) >> 1; fr = w > 255 ? 255 : w; }
        else if (L == 2) { int b = f - 512; fr = (b < 0 ? 0 : (b > 63 ? 63 : b)) << 2; }        // how far up the beach
        g2_lv[k][i] = (uint8_t)L; g2_fr[k][i] = (uint8_t)fr;
      }
      continue;
    }
    int flat = !rise && !(a0 & 15) && a0 >= 3 * 16;      // the noise never leaves this layer
    for (; i < e; i++) {
      int X = wx0 + i - 4, sx = G2_EASE[(X - 8) & 15];
      int n = g2_nib(noise, X) - 8, f = base - 128 + rise * sx + n * 8;
      int L = flat ? a0 >> 4 : (f + 128) >> 8;
      g2_lv[k][i] = (uint8_t)L;
      if (L <= 1) { int w = (384 - f) >> 1; g2_fr[k][i] = (uint8_t)(w > 255 ? 255 : w); }
      else {
        int fl = 0;
        if ((s0 | s1) && s0 * 16 + (s1 - s0) * sx + n * 10 > 128) fl = 1;
        if ((d0 | d1) && d0 * 16 + (d1 - d0) * sx + n * 9 > 88) fl |= 2;
        if (L == 2) { int b = f - 384; fl |= (b < 0 ? 0 : (b > 63 ? 63 : b)) << 2; }             // how far up the beach
        g2_fr[k][i] = (uint8_t)fl;
      }
    }
  }
}

GC_HOT static void g2_step(const G2Span& sp, int k) {  // moves the drop counters on to the row in slot k
  for (int i = sp.ca, e = sp.cb; i < e; i += 4) {
    if (g2_w(g2_lv[k] + i) == g2_w(g2_prev + i)) {     // the same layers as above: the drops under DROP_NONE (16: bit 4) move one row on
      uint32_t d = g2_w(g2_drop + i);
      if (d != DROP_NONE * 0x01010101u) *(G2Word*)(void*)(g2_drop + i) = d + ((~d >> 4) & 0x01010101u);
      continue;
    }
    for (int j = i; j < i + 4; j++) {
      int L = g2_lv[k][j], P = g2_prev[j], d = g2_drop[j];
      if (P > L) { if (P >= 2) { d = 0; g2_up[j] = (uint8_t)P; } else d = DROP_NONE; }      // a step down under water shows nothing
      else if (P < L) d = DROP_NONE;
      else if (d < DROP_NONE) d++;
      g2_drop[j] = (uint8_t)d;
      g2_prev[j] = (uint8_t)L;
    }
  }
}

// The texture rows and animation values that one screen row needs.
struct G2Line {
  uint32_t noise[8], half[8], twice[8], big[8], grass[8], soft[8], rock[8], caus[8], caus2[8];
  uint8_t by[4];
  const uint8_t* patch;                        // g2_patch of this row
  int Y, ph, wave, wave2;
};
static inline uint16_t g2_water(const G2Line& t, int X, int fr, int by) {
  int w = fr * 2, n2 = g2_nib(t.half, (X >> 1) + 20) - 8;
  int idx = (w * 10 + n2 * 60 + by * 16) >> 8;
  idx = idx < 0 ? 0 : (idx > 15 ? 15 : idx);
  int ca = g2_nib(t.caus, X + (t.ph >> 1)) + g2_nib(t.caus2, X + 31 - (t.ph >> 2));
  if (ca >= 4) idx -= idx > 9 ? 2 : 1;
  if (ca >= 5 && idx < 9) idx -= 1;
  if (w < 80) {                                  // foam comes only near the shore
    int e = w + (g2_nib(t.twice, X * 2) - 8) / 2;
    if (e < 10 + t.wave) return 0xFFFF;
    if (e > 34 + t.wave2 * 3 && e < 44 + t.wave2 * 3 && g2_nib(t.noise, X * 2 + t.ph) - 8 > -2) return g2_wt[0];
  }
  return g2_wt[idx < 0 ? 0 : idx];
}
static inline uint16_t g2_ram(int m, int i) { return g2_rt[m * 8 + (i < 0 ? 0 : (i > 7 ? 7 : i))]; }

// Plain flat land, columns i .. e - 1: level L, fl bit 0 snow, bit 1 worn. Four pixels of a texture word at a time.
GC_HOT static void g2_flat(uint16_t* dst, const G2Line& t, int wx0, int i, int e, int L, int fl) {
  int X = wx0 + i - 4;
  uint16_t* p = dst + i - 4;
  uint16_t* end = dst + e - 4;
  const uint32_t* tex = t.grass;
  const uint16_t* ramp = &g2_rt[(M_G3 + L - 3) * 8];
  int grass = L >= 3 && L < 7 && !fl;
  if (L == 7 || L == 2 || (fl & 2)) {            // rock, dry sand, worn earth (snowed over: two shades darker)
    tex = L == 7 ? t.rock : t.soft;
    ramp = &g2_rt[(L == 7 ? M_ROCK : (L == 2 ? M_SAND : ((fl & 1) ? M_SNOW : M_DIRT))) * 8];
    if (L > 2 && L < 7 && (fl & 1)) {
      for (; p < end; p++, X++) *p = g2_ram(M_SNOW, g2_nib(tex, X) - 2);
      return;
    }
  } else if (fl) {                               // snow
    for (; p < end; p++, X++)
      *p = g2_ram(M_SNOW, g2_nib(t.soft, X + 9) + ((g2_nib(t.half, X >> 1) - 8) * 2 + t.by[X & 3] - 12 > 0) - (L == 3));
    return;
  }
  if (grass) {                                   // each column takes its shade from one of three ramps
    const uint16_t* gr = g2_gr[L - 3];
    while (p < end) {
      uint32_t w = tex[(X >> 3) & 7] >> ((X & 7) << 2), code = t.patch[g2_nib(t.big, X >> 2)];
      int n = 4 - (X & 3);
      if (n == 4 && p + 4 <= end) {              // the usual case, unrolled
        p[0] = gr[((code & 3) << 3) | (w & 15)]; p[1] = gr[((code & 12) << 1) | ((w >> 4) & 15)];
        p[2] = gr[((code >> 1) & 24) | ((w >> 8) & 15)]; p[3] = gr[((code >> 3) & 24) | ((w >> 12) & 15)];
        p += 4; X += 4;
        continue;
      }
      if (n > (int)(end - p)) n = (int)(end - p);
      for (; n; n--, w >>= 4, X++) *p++ = gr[(((code >> ((X & 3) * 2)) & 3) << 3) | (w & 15)];
    }
    return;
  }
  while (p < end) {
    uint32_t w = tex[(X >> 3) & 7] >> ((X & 7) << 2);
    int n = 4 - (X & 3);
    if (n == 4 && p + 4 <= end) {
      p[0] = ramp[w & 15]; p[1] = ramp[(w >> 4) & 15]; p[2] = ramp[(w >> 8) & 15]; p[3] = ramp[(w >> 12) & 15];
      p += 4; X += 4;
      continue;
    }
    if (n > (int)(end - p)) n = (int)(end - p);
    for (; n; n--, w >>= 4, X++) {
      *p++ = ramp[w & 15];
    }
  }
}

GC_HOT static void g2_open(uint16_t* dst, const G2Line& t, int wx0, int i, int e, int k) {      // water with no cliff over it
  for (int X = wx0 + i - 4; i < e; i++, X++) dst[i - 4] = g2_water(t, X, g2_fr[k][i], t.by[X & 3]);
}

// Any pixel: cliffs, water, edges and shadows. k, k1, k2: the slots of this row and the two below.
GC_HOT static void g2_full(uint16_t* dst, const G2Line& t, int wx0, int i, int e, int k, int k1, int k2) {
  alignas(4) static const uint16_t RECIP[12] GC_ROM_ATTR = {0, 0, 32768, 21846, 16384, 13108, 10923, 9363, 8192, 7282, 6554, 5958};
  for (; i < e; i++) {
    int c = i - 4, X = wx0 + c, L = g2_lv[k][i], fr = g2_fr[k][i], d = g2_drop[i], up = 0, face = 0, diff = 0;
    int by = t.by[X & 3];
    if (d < DROP_NONE) {
      up = g2_up[i]; diff = up - L;
      int l = g2_drop[i - 3], r = i + 3 < TW ? g2_drop[i + 3] : (int)DROP_NONE;
      if ((l < DROP_NONE && l + 6 > d && l < d + 6) || (r < DROP_NONE && r + 6 > d && r < d + 6))
        face = up == 2 ? 2 : (up == 3 && L == 2 ? 5 : (up == 7 ? 11 : (diff > 1 ? 10 : 8)));
      if (d < face && up >= 3) {                 // the cliff, hung with grass or snow at its lip
        int g = g2_noise(X * 3, up * 9) > 0 ? 2 : 1;
        if (d < g && up < 7) dst[c] = g2_ram(g2_snowy && (world_temp10() < 20) ? M_SNOW : M_G3 + up - 3, d ? 1 : 2);
        else dst[c] = g2_ram(up == 7 ? M_RCLIFF : M_CLIFF, g2_t4(G2_CLIFF, X & 63, (d * 11 * GC_RD16(&RECIP[face])) >> 16));
        if (g2_lv[k][i - 2] > L && d >= g) dst[c] = g2_dark(dst[c]);
        continue;
      }
    }
    if (L <= 1) {
      uint16_t col = g2_water(t, X, fr, by);
      if (up >= 2 && d < face + 3) col = g2_dark(col);
      dst[c] = col;
      continue;
    }
    int m, idx;
    if (L == 7) { m = M_ROCK; idx = g2_nib(t.rock, X); }
    else if (L == 2) {
      m = M_SAND; idx = g2_nib(t.soft, X);
      int up_b = (fr >> 2) * 4;                  // wet sand by the water
      if (up_b < 26 + t.wave * 2) idx = 2; else if (up_b < 46 + by) idx = 3;
    } else if (fr & 2) { m = (fr & 1) ? M_SNOW : M_DIRT; idx = g2_nib(t.soft, X) - ((fr & 1) ? 2 : 0); }
    else if (fr & 1) { m = M_SNOW; idx = g2_nib(t.soft, X + 9) + ((g2_nib(t.half, X >> 1) - 8) * 2 + by - 12 > 0) - (L == 3); }
    else {
      m = M_G3 + L - 3; idx = g2_nib(t.grass, X);
      if ((unsigned)(idx - 3) <= 2) idx += ((t.patch[g2_nib(t.big, X >> 2)] >> ((X & 3) * 2)) & 3) - 1;
    }
    // edges: a lit lip towards the south and west, a soft dark line to the east
    int west = g2_lv[k][i - 1];
    if (g2_lv[k1][i] < L) idx = 7; else if (g2_lv[k2][i] < L) idx = 6;
    else if (west < L) idx = idx < 6 ? 6 : idx;
    else if (c < GC_W - 1 && g2_lv[k][i + 1] < L) idx = 1;
    // shadows: under a cliff and to the right of higher ground
    uint16_t col = g2_ram(m, idx);
    if ((up >= 3 && d < face + (diff > 1 ? 5 : 3)) || west > L || g2_lv[k][i - 2] > L || g2_lv[k][i - 4] > L) col = g2_dark(col);
    dst[c] = col;
  }
}

// What the four pixels from column i on are: water under no cliff (G2R_WATER), one plain flat layer (level | flags << 3), or anything (G2R_ANY).
enum { G2R_WATER = 64, G2R_ANY = 65 };
// A drop throws a cliff and a shadow only so far down, by how deep it is: beyond that the pixel is as if there were none.
static inline int g2_dropped(int i, int L) {
  for (int j = i; j < i + 4; j++) {
    int d = g2_drop[j];
    if (d == DROP_NONE) continue;
    int up = g2_up[j];
    if (d < (up == 2 ? 5 : (up == 7 ? DROP_NONE : (up - L > 1 ? 15 : (L == 2 ? 8 : 11))))) return 1;
  }
  return 0;
}
static inline int g2_kind(int i, const uint8_t* l0, const uint8_t* l1, const uint8_t* l2, const uint8_t* fr) {
  uint32_t l4 = g2_w(l0 + i);
  int dropped = g2_w(g2_drop + i) != DROP_NONE * 0x01010101u;
  if (!(l4 & 0xFEFEFEFEu)) return dropped && g2_dropped(i, 0) ? G2R_ANY : G2R_WATER;
  int L = (int)(l4 & 255);
  if (((l4 ^ (l4 >> 8)) & 0x00FFFFFFu) | (l4 ^ g2_w(l1 + i)) | (l4 ^ g2_w(l2 + i)) | (l4 ^ g2_w(l0 + i - 4))) return G2R_ANY;      // one layer all round
  if (i + 4 < TW && l0[i + 4] < L) return G2R_ANY;
  if (dropped && g2_dropped(i, L)) return G2R_ANY;
  uint32_t f4 = g2_w(fr + i);
  if (L == 2) return ((f4 | (f4 << 1)) & 0x80808080u) == 0x80808080u ? 2 : G2R_ANY;          // dry beach
  if (L == 7) return 7;
  if ((f4 ^ (f4 >> 8)) & 0x00FFFFFFu) return G2R_ANY;
  return L | (int)((f4 & 3) << 3);
}
// Draws one row: runs of equal fours go to the loop made for them.
GC_HOT static void g2_shade(uint16_t* dst, const G2Line& t, int wx0, int k, int k1, int k2) {
  const uint8_t* l0 = g2_lv[k], *l1 = g2_lv[k1], *l2 = g2_lv[k2], *fr = g2_fr[k];
  int a = g2_x0 + 4, end = g2_x1 + 4, kind = g2_kind(a, l0, l1, l2, fr);
  for (int i = a + 4; i <= end; i += 4) {
    int next = i < end ? g2_kind(i, l0, l1, l2, fr) : -1;
    if (next == kind) continue;
    if (kind == G2R_ANY) g2_full(dst, t, wx0, a, i, k, k1, k2);
    else if (kind == G2R_WATER) g2_open(dst, t, wx0, a, i, k);
    else g2_flat(dst, t, wx0, a, i, kind & 7, kind >> 3);
    a = i; kind = next;
  }
}

static void g2_terrain(uint16_t* out, int wx0, int wy0, int ph) {
  static int next_x = -1, next_y = -1;
  static uint16_t next_pass;
  static uint8_t next_x0, next_x1;
  if (g2_rt_clim != g_world.climate + 1) {
    g2_rt_clim = (uint8_t)(g_world.climate + 1);
    g2_tables();
  }
  G2Span sp;
  int tx0 = (wx0 - 12) >> 4;
  sp.first = tx0 * 16 + 12 - wx0;
  sp.cy0 = (wy0 - DROP_NONE - 8) >> 4;
  sp.ca = g2_x0; sp.cb = g2_x1 + 8 > TW ? TW : g2_x1 + 8;
  sp.j0 = (sp.ca - sp.first) >> 4; sp.j1 = (sp.cb - 1 - sp.first) >> 4;
  g2_cells(tx0, sp.cy0, sp.j0, sp.j1);
  if (next_x != wx0 || next_y != wy0 || next_pass != g2_pass || next_x0 != g2_x0 || next_x1 != g2_x1) {      // not straight below what was drawn last
    for (int i = sp.ca; i < sp.cb; i++) { g2_drop[i] = DROP_NONE; g2_prev[i] = 0; g2_up[i] = 0; }
    for (int i = 0; i < G2_NC; i++) g2_tag[0][i] = g2_tag[1][i] = g2_tag[2][i] = 0;
    for (int y = wy0 - DROP_NONE; y < wy0; y++) { g2_row(sp, 0, wx0, y); g2_step(sp, 0); }      // the cliffs that hang down from above the strip
    for (int y = wy0; y < wy0 + 2; y++) g2_row(sp, y % 3, wx0, y);
  }
  next_x = wx0; next_y = wy0 + GC_STRIP_H; next_pass = g2_pass; next_x0 = g2_x0; next_x1 = g2_x1;
  alignas(4) static const uint8_t WAVE[16] GC_ROM_ATTR = {0, 1, 2, 4, 6, 7, 8, 8, 8, 7, 6, 4, 3, 2, 1, 0};
  G2Line t;
  t.ph = ph; t.wave = GC_RD8(&WAVE[ph & 15]); t.wave2 = GC_RD8(&WAVE[(ph + 7) & 15]);
  for (int r = 0, k = wy0 % 3; r < GC_STRIP_H; r++, k = k == 2 ? 0 : k + 1) {
    int Y = wy0 + r, k1 = k == 2 ? 0 : k + 1, k2 = k1 == 2 ? 0 : k1 + 1;
    g2_row(sp, k2, wx0, Y + 2);
    g2_step(sp, k);
    g2_texrow(t.noise, G2_NOISE, Y); g2_texrow(t.half, G2_NOISE, Y >> 1); g2_texrow(t.twice, G2_NOISE, Y * 2); g2_texrow(t.big, G2_NOISE, (Y >> 2) + 30);
    g2_texrow(t.grass, G2_GRASS, Y); g2_texrow(t.soft, G2_SOFT, Y); g2_texrow(t.rock, G2_ROCK, Y);
    g2_texrow(t.caus, G2_CAUS, Y * 2 + (ph >> 2)); g2_texrow(t.caus2, G2_CAUS, Y + 17 + (ph >> 1));
    for (int x = 0; x < 4; x++) t.by[x] = g2_bayer((Y & 3) * 4 + x);
    t.patch = g2_patch[Y & 3];
    uint16_t* dst = out + r * GC_W;
    g2_shade(dst, t, wx0, k, k1, k2);
  }
}

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize("no-move-loop-invariants", "no-tree-loop-optimize", "no-caller-saves", "no-tree-pre", "no-tree-dominator-opts")
#endif
// ---------------------------------------------------------------- things
static uint32_t g2_hash(int x, int y) { return mix32((uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u); }

static void g2_soil(int b, int w, int h) {
  uint16_t* const out = g2_out; const int wx0 = g2_wx0; const int wy0 = g2_wy0;
  int x0 = B[b].x * GC_TILE, y0 = B[b].y * GC_TILE, x1 = x0 + w * GC_TILE, y1 = y0 + h * GC_TILE;
  for (int y = y0 > wy0 ? y0 : wy0; y < y1 && y < wy0 + GC_STRIP_H; y++)
    for (int x = x0 > wx0 + g2_x0 ? x0 : wx0 + g2_x0; x < x1 && x < wx0 + g2_x1; x++) {
      int e = x - x0, q = x1 - 1 - x, t = y - y0, u = y1 - 1 - y;
      int m = e < q ? e : q, n = t < u ? t : u, in = m < n ? m : n;
      if (m + n < 5) in = m + n - 4;
      if (in * 6 + g2_noise(x * 2, y * 2) < 6) continue;
      alignas(4) static const uint8_t FUR[8] GC_ROM_ATTR = {5, 4, 3, 2, 1, 2, 3, 4};
      int idx = GC_RD8(&FUR[(y - y0 + (g2_noise(x, y0) > 2)) & 7]), v = g2_t4(G2_SOFT, x & 63, y & 63);
      int mat = M_SOIL;
      if (g2_snowy && (idx >= 2 || g2_noise(x * 2 + 9, y) > 2)) { mat = M_SNOW; idx = idx > 3 ? 4 : (idx > 1 ? 3 : 2); }
      if (in * 6 + g2_noise(x * 2, y * 2) < 12) idx = 1;
      out[(y - wy0) * GC_W + x - wx0] = g2_ramp(mat, idx + (v == 6) - (v == 2));
    }
}

// A building. Snow on the roof is the palette that follows the building's own.
static void g2_house(int wx, int wy, int id) {
  if (!g2_snowy) { g2_spr(wx, wy, id); return; }
  g2_force_glass = 1;
  g2_blit(wx, wy, id, 0, &G2_PAL[g2_info(id).pal + 13], 0);
  g2_force_glass = 0;
}
// The monument at stage 0..5 and of type 0..4, on its 48x48 footprint: the levelled plot, the paved base, the walls going up behind a scaffold.
static void g2_monument(int px, int py, int st, int mt) {
  if (st <= 0) g2_spr(px, py, G2_MONSITE);
  else if (st >= 5) g2_house(px, py, G2_MON0 + mt);
  else {
    g2_spr(px, py, G2_MONBASE);
    if (st >= 2) {
      G2Spr s = g2_info(G2_MON0 + mt);
      g2_blit(px, py, G2_MON0 + mt, 0, &G2_PAL[s.pal + 13 * g2_snowy], 0, s.h - s.h * (st - 1) / 4);      // only the lowest rows yet
      g2_spr(px, py, G2_SCAFF);
    }
  }
}

// where the pier (water tile) and the hut (land tile) of a fishing hut are, from the top left of its footprint
static void g2_fish_at(int var, int* hx, int* hy, int* px, int* py) {
  int land = (var & 2) ? GC_TILE : 0, water = GC_TILE - land;
  *hx = (var & 1) ? 0 : land; *hy = (var & 1) ? land : 0;
  *px = (var & 1) ? 0 : water; *py = (var & 1) ? water : 0;
}

static void g2_building(int b) {
  int tp = btype(b), var = bvar(b), px = B[b].x * GC_TILE, py = B[b].y * GC_TILE, id;
  if (bsite(b)) return;
  switch (tp) {
    case B_TENT: id = (g2_hash(B[b].x, B[b].y) & 1) ? G2_TENT2 : G2_TENT; break;
    case B_HUT: id = G2_HUT; break;
    case B_COTTAGE: id = (var & 1) ? G2_COTT : G2_COTW; break;
    case B_MANOR: id = G2_MANOR; break;
    case B_WELL: id = G2_WELL; break;
    case B_LUMBER: id = G2_LUMBER; break;
    case B_GRANARY: id = G2_GRANARY; break;
    case B_SHRINE: id = G2_SHRINE; break;
    case B_INFIRM: id = var ? G2_INFW : G2_INF; break;
    case B_FISH: { int hx, hy, qx, qy; g2_fish_at(var, &hx, &hy, &qx, &qy); g2_house(px + hx, py + hy, G2_FISHHUT); return; }
    case B_MONUMENT: g2_monument(px, py, B[b].st, village_mon_type()); return;
    default: return;
  }
  g2_house(px, py, id);
}

static int g2_wind(void) { return (int)(g2_ta / 320); }
static void g2_crops(int b, int w, int row) {
  int tp = btype(b), px = B[b].x * GC_TILE, st = B[b].st & 3, wind = g2_wind();
  if (st > 2) st = 2;
  if (tp == B_FIELD) {
    for (int r = 0; r < 2; r++)
      for (int i = 0; i < w * 2; i++) {
        uint32_t hs = g2_hash(B[b].x * 2 + i, row * 2 + r);
        int x = px + i * 8 - 1 + (int)(hs & 1);
        if (g2_snowy && (hs & 24)) continue;
        int sw = ((wind + i + r * 2 + row) & 7) < 2 ? 1 : 0;
        g2_blit(x, row * GC_TILE + r * 8 - 3 + (int)((hs >> 6) & 1), G2_WHEAT0 + st, (int)((hs >> 2) & 1), 0, sw);
      }
  } else for (int i = 0; i < w; i++) g2_spr(px + i * GC_TILE, row * GC_TILE, g2_snowy ? G2_FRUITS : G2_FRUIT0 + st);
}

static int g2_herd(int b, int w, int h) { return B[b].st < w * h + 2 ? B[b].st : w * h + 2; }      // a full pen would be a heap: the last few stay out of the picture
static void g2_animal(int b, int k, int w, int h, int* x, int* y, int* frame, int* flip) {
  uint32_t hs = g2_hash(k + b * 7, (int)(g2_ta / 6000) + k), h2 = g2_hash(k + b * 7, (int)(g2_ta / 6000) + k + 1);
  int t = (int)(g2_ta % 6000) - 4200;            // stand, then amble to the next spot
  if (t < 0) t = 0;
  int W = w * GC_TILE - 26, H = h * GC_TILE - 22;
  int cols = w * 2 - 1, gx = (k % cols) * W / (cols > 1 ? cols - 1 : 1), gy = ((k / cols + k) % 3) * H / 2;      // each keeps to its own part of the pen
  int xa = gx + (int)(hs % 9) - 4, xb = gx + (int)(h2 % 9) - 4, ya = gy + (int)((hs >> 9) % 7) - 3, yb = gy + (int)((h2 >> 9) % 7) - 3;
  *x = B[b].x * GC_TILE + 5 + xa + (xb - xa) * t / 1800; *y = B[b].y * GC_TILE + 6 + ya + (yb - ya) * t / 1800;
  *frame = t ? (int)(g2_ta / 180 + (uint32_t)k) & 1 : ((g2_ta / 900 + (uint32_t)k) % 3 == 0);
  *flip = xb > xa;
}
static void g2_pen_back(int b, int w, int h, int row) {
  int px = B[b].x * GC_TILE, j = row - B[b].y;
  if (j == 0) for (int i = 0; i < w; i++) g2_spr(px + i * GC_TILE, row * GC_TILE, G2_FENCEH);
  g2_spr(px, row * GC_TILE, G2_FENCEV);
  g2_spr(px + w * GC_TILE - 4, row * GC_TILE, G2_FENCEV);
  int n = g2_herd(b, w, h), kind = (B[b].x + B[b].y) % 3;
  for (int k = 0; k < n; k++) {
    int ax, ay, fr, flip;
    g2_animal(b, k, w, h, &ax, &ay, &fr, &flip);
    if ((ay + 8) >> 4 != row) continue;
    g2_blit(ax, ay - 2, G2_ANIMAL00 + kind * 2 + fr, flip, 0, 0);
  }
}

alignas(4) static const uint16_t G2_TUNIC[R_COUNT][3] GC_ROM_ATTR = {      // light, middle, dark by role
  {0x9E8D, 0x6D48, 0x43A7}, {0xF5EC, 0xDC68, 0xA2E6}, {0xB56F, 0x8BCB, 0x5A88}, {0x6D7C, 0x3C17, 0x2A90}, {0xE38B, 0xB9E7, 0x7926},
  {0xF52A, 0xC387, 0x8285}, {0xFFFF, 0xD6BC, 0x9CF7}, {0x8E9A, 0x4CF5, 0x336F}, {0xCDDC, 0x9BF8, 0x6AB1}, {0xDD71, 0xB40E, 0x7AAB}};

// What a villager looks like right now: used to draw him and to notice that he changed.
struct G2Pose { int x, y, fr, bob, tool, lift, icon; };
static G2Pose g2_pose(int i) {
  G2Pose o;
  int role = vrole(i), act = vact(i), cls = vcls(i);
  o.x = g2_vx[i]; o.y = g2_vy[i];
  int mv = o.x != V[i].x * GC_TILE || o.y != V[i].y * GC_TILE;
  o.fr = mv ? 1 + (int)((g2_ta / A_STEP + (uint32_t)i) & 1) : 0;
  o.bob = 0;
  if (cls == AGE_CHILD && act == A_IDLE && ((g2_ta / 320 + (uint32_t)i) & 3) == 0) o.bob = -2;
  if (s_phase == PH_WORSHIP && act == A_WORK) o.bob = ((g2_ta / 480 + (uint32_t)i) & 1) ? 1 : 0;
  o.tool = -1; o.lift = 0;
  if (act == A_WORK && !(V[i].fl & F_WEAK) && TOOL[role] >= 0) { o.tool = TOOL[role]; o.lift = ((g2_ta / A_STEP + (uint32_t)i) & 3) == 0 ? 3 : 0; }
  else if (act == A_RET) o.tool = 6;
  int fl = (int)((g2_ta / 320 + (uint32_t)i) & 1);
  o.icon = -1;                                   // bits 0..1 the flicker, above them which sign
  if (act == A_SLEEP) o.icon = 0;
  else if (sick(i)) o.icon = 4 + fl;
  else if (act == A_EAT) o.icon = 8;
  else if (role == R_ELDER && act == A_WORK && !villager_at(V[i].x, V[i].y - 1)) o.icon = 12 + fl;
  return o;
}

static void g2_villager(int i) {
  const int wx0 = g2_wx0; const int wy0 = g2_wy0;
  int x = g2_vx[i], y = g2_vy[i], role = vrole(i), cls = vcls(i), dir = V[i].fl >> 6;
  if (y - 16 >= wy0 + GC_STRIP_H || y + 20 <= wy0 || x + 26 <= wx0 + g2_x0 || x - 8 >= wx0 + g2_x1) return;
  G2Pose o = g2_pose(i);
  int fr = o.fr, fem = (V[i].fl & F_FEM) != 0, flip = dir == 3;
  uint16_t p[16];
  alignas(4) static const uint16_t HAIR[4][2] GC_ROM_ATTR = {{0x8AE6, 0x5A05}, {0xBBC6, 0x8A65}, {0x5A48, 0x3967}, {0xE58A, 0xAB87}};
  int hr = (i * 7 + fem) & 3;
  for (int k = 0; k < 16; k++) p[k] = 0;
  p[1] = 0x28E6; p[2] = 0xFE77; p[3] = 0xDC90;
  p[4] = cls == AGE_ELDER ? 0xF7BE : GC_RD16(&HAIR[hr][0]); p[5] = cls == AGE_ELDER ? 0xBDF9 : GC_RD16(&HAIR[hr][1]);
  int wk = (V[i].fl & F_WEAK) != 0;
  for (int k = 0; k < 3; k++) p[6 + k] = wk ? (uint16_t)(k == 0 ? 0xAD55 : (k == 1 ? 0x8410 : 0x52AA)) : GC_RD16(&G2_TUNIC[role][k]);
  p[9] = fem ? p[7] : 0x4A8C; p[10] = 0x51E5; p[11] = 0xF6AF; p[12] = 0xBC48;
  if (sick(i)) { p[2] = 0xCF13; p[3] = 0x9D6E; }
  g2_foot(x + 9, y + 15, 6);
  int bx = x + 2, by = y + o.bob;
  if (cls == AGE_CHILD) g2_blit(bx, by + 4, G2_C_0 + fr, flip, p, 0);
  else {
    int d = dir == 1 ? 1 : (dir >= 2 ? 2 : 0);
    g2_blit(bx, by - 2, G2_V_d0 + d * 3 + fr, flip, p, 0);
    int hat = role == R_FARMER ? 0 : (role == R_LUMBER || role == R_FISHER || role == R_BUILDER ? 1 : (fem && role != R_ELDER && role != R_HEALER ? 2 : -1));
    if (hat >= 0) {
      if (hat == 1) { p[11] = role == R_LUMBER ? 0x3BE8 : (role == R_FISHER ? 0xEF5C : 0xF64A); p[12] = role == R_LUMBER ? 0x22A6 : (role == R_FISHER ? 0xA556 : 0xC3A6); }
      if (hat == 2) { p[11] = (i & 1) ? 0xE3CE : 0xF7BD; p[12] = (i & 1) ? 0xA28B : 0xBDB8; }
      g2_blit(bx, by - 2 - (hat == 0), G2_H_straw_d + hat * 2 + (d == 2), flip, p, 0);
    }
  }
  if (o.tool >= 0) g2_blit(dir == 2 ? x - 4 : x + 11, y + (o.tool >= 5 ? 6 : 2) - o.lift, G2_TOOL0 + o.tool, dir == 2, 0, 0);
  int fl = o.icon & 3;
  if (o.icon >= 12) g2_spr(x + 4, y - 13 - fl, G2_FLAME0 + fl);
  else if (o.icon >= 8) g2_spr(x + 3, y - 10, G2_MEAL);
  else if (o.icon >= 4) g2_spr(x + 4, y - 11 - fl, G2_CROSS);
  else if (o.icon >= 0) g2_spr(x + 4, y - 14, G2_ZZZ);
}

static void g2_shaman(const G2Shaman* s) {
  alignas(4) static const uint16_t RB[8][4] GC_ROM_ATTR = {{0xFC4E, 0xD9E8, 0xA0E8, 0x6086}, {0x7E3F, 0x3C5B, 0x2B14, 0x19AD}, {0xAF0E, 0x5DA9, 0x3C48, 0x22A7}, {0xF6F4, 0xD58E, 0xA40A, 0x6A67},
                                    {0xFF10, 0xED67, 0xBB85, 0x79E5}, {0x8F9A, 0x3D75, 0x2BD1, 0x1A6B}, {0xDF1C, 0xA535, 0x738E, 0x4208}, {0x5B9B, 0x3254, 0x214E, 0x10C9}};
  int bob = s->moving ? (int)((g2_ta / A_STEP) & 1) : 0;
  if (s->sleeping) {
    g2_spr(s->x - 4, s->y, G2_BEDROLL);
    g2_spr(s->x + 6, s->y - 14 - (int)((g2_ta / 640) & 1), G2_ZZZ);
    return;
  }
  uint16_t p[16];
  for (int k = 0; k < 16; k++) p[k] = 0;
  p[1] = 0x20C6; p[2] = 0xFE77; p[3] = 0xDC90; p[4] = 0xFFFF; p[5] = 0xC65A; p[10] = 0xFE6A; p[11] = 0xB3E6;
  alignas(4) static const uint8_t RMAP[8] GC_ROM_ATTR = {2, 3, 1, 0, 7, 5, 4, 6};          // ROBES order: green, sand, blue, red, dark blue, light green, yellow, grey
  for (int k = 0; k < 4; k++) p[6 + k] = GC_RD16(&RB[GC_RD8(&RMAP[s->robe & 7])][k]);
  g2_foot(s->x + 9, s->y + 15, 8);
  int flip = s->dir == DIR_RIGHT, sx = s->dir == DIR_LEFT ? s->x - 5 : s->x + 11, d = s->dir == DIR_DOWN ? 0 : (s->dir == DIR_UP ? 1 : 2);
  int sy = s->y - 11 - (s->raise ? 5 : 0);
  if (d == 1) g2_spr(sx, sy, G2_STAFF);
  g2_blit(s->x + 1, s->y - 6 - bob, G2_S_d + d, flip, p, 0);
  if (d != 1) g2_spr(sx, sy, G2_STAFF);
}

// ---------------------------------------------------------------- light and weather
// The lamps that reach into a strip are collected once; a row then lights only the fours of pixels some lamp touches, the rest is plain moonlight.
struct G2Lamp { int16_t x, y; uint8_t R, power; uint32_t inv; };       // inv: 255 / R^2 as a 8.24 fraction, so no division per pixel
enum { LAMPS = 48 };
struct G2Lamps { G2Lamp l[LAMPS]; int n, y0; };
static GC_NOINLINE void g2_lamp(G2Lamps& a, int x, int y, int R, int power) {
  int reach = R * 4 / 5 + 1;
  if (a.n >= LAMPS || y + reach < a.y0 || y - reach >= a.y0 + GC_STRIP_H) return;
  G2Lamp& o = a.l[a.n++];
  o.x = (int16_t)x; o.y = (int16_t)y; o.R = (uint8_t)R; o.power = (uint8_t)power;
  o.inv = (0xFF000000u + (uint32_t)(R * R) - 1) / (uint32_t)(R * R);
}

// Unlit: red 80/256, green 106/256, blue 164/256, dithered. Two pixels at a time, one in each half of a word: no product reaches 16 bits.
static inline GC_INLINE void g2_moon(uint16_t* p, uint32_t dz) {
  uint32_t q = (uint32_t)p[0] | ((uint32_t)p[1] << 16);
  uint32_t r = ((((q >> 11) & 0x001F001Fu) * 80 + dz) >> 8) & 0x001F001Fu;
  uint32_t g = ((((q >> 5) & 0x003F003Fu) * 106 + dz) >> 8) & 0x003F003Fu;
  uint32_t b = (((q & 0x001F001Fu) * 164 + dz) >> 8) & 0x001F001Fu;
  q = (r << 11) | (g << 5) | b;
  p[0] = (uint16_t)q; p[1] = (uint16_t)(q >> 16);
}

GC_HOT static void g2_night_pass(uint16_t* out, int wx0, int wy0, const G2Shaman* sh, int flick) {
  uint8_t li[GC_W];
  G2Lamps lamps;
  lamps.n = 0; lamps.y0 = wy0;
  for (int b = 0; b < MAXB; b++) {
    if (!bused(b) || bsite(b)) continue;
    int tp = btype(b), w, h;
    bdims(b, &w, &h);
    int cx = B[b].x * GC_TILE + w * 8, cy = (B[b].y + h) * GC_TILE;
    if (cy < wy0 - 60 || cy > wy0 + GC_STRIP_H + 60 || cx < wx0 - 80 || cx > wx0 + GC_W + 80) continue;
    if (tp == B_MANOR || tp == B_COTTAGE || tp == B_INFIRM) { g2_lamp(lamps, cx - w * 5, cy - 4, 26, 210); g2_lamp(lamps, cx + w * 5, cy - 4, 26, 210); if (tp == B_MANOR || h == 3) g2_lamp(lamps, cx, cy - 20, 24, 200); }
    else if (tp == B_HUT || tp == B_LUMBER) { g2_lamp(lamps, cx - 7, cy - 6, 22, 190); g2_lamp(lamps, cx + 8, cy - 6, 24, 200); }
    else if (tp == B_SHRINE) g2_lamp(lamps, cx, cy - 12, 36, 235 + flick / 2);
    else if (tp == B_TENT) g2_lamp(lamps, cx - 1, cy - 4, 15, 170);
    else if (tp == B_MONUMENT && B[b].st >= 5) g2_lamp(lamps, cx, cy - 14, 46, 255);
  }
  if (sh->sleeping) g2_lamp(lamps, sh->x - 10, sh->y + 8, 42, 230 + flick);
  for (int r = 0; r < GC_STRIP_H; r++) {
    int y = wy0 + r;
    uint32_t lit[2] = {0, 0};                    // one bit per four pixels that a lamp touches
    for (int k = 0; k < lamps.n; k++) {
      const G2Lamp& o = lamps.l[k];
      int dy = (y - o.y) * 5 / 4, R = o.R, R2 = R * R;
      if (dy * dy >= R2) continue;
      int a = o.x - wx0 - R, b = o.x - wx0 + R + 1;
      if (a < g2_x0) a = g2_x0;
      if (b > g2_x1) b = g2_x1;
      if (a >= b) continue;
      for (int q = a >> 2; q <= (b - 1) >> 2; q++)
        if (!(lit[q >> 5] & (1u << (q & 31)))) { lit[q >> 5] |= 1u << (q & 31); li[q * 4] = li[q * 4 + 1] = li[q * 4 + 2] = li[q * 4 + 3] = 0; }
      for (int c = a, dx = a + wx0 - o.x; c < b; c++, dx++) {
        int d2 = dx * dx + dy * dy;
        if (d2 >= R2) continue;
        int v = 255 - (int)(((uint32_t)d2 * o.inv) >> 24);
        v = li[c] + ((v * v >> 8) * o.power >> 8);
        li[c] = (uint8_t)(v > 255 ? 255 : v);
      }
    }
    uint16_t* p = out + r * GC_W + g2_x0;
    uint32_t z0 = g2_bayer((r & 3) * 4) * 16u, z1 = g2_bayer((r & 3) * 4 + 1) * 16u, z2 = g2_bayer((r & 3) * 4 + 2) * 16u, z3 = g2_bayer((r & 3) * 4 + 3) * 16u;
    for (int q = g2_x0 >> 2, qe = g2_x1 >> 2; q < qe; q++, p += 4) {
      if (!(lit[q >> 5] & (1u << (q & 31)))) {
        g2_moon(p, z0 | (z1 << 16)); g2_moon(p + 2, z2 | (z3 << 16));
        continue;
      }
      for (int j = 0; j < 4; j++) {
        uint32_t c = p[j], l = li[q * 4 + j], dz = j == 0 ? z0 : (j == 1 ? z1 : (j == 2 ? z2 : z3));
        uint32_t R = ((c >> 11) * (80 + (l * 200 >> 8)) + dz) >> 8, G = (((c >> 5) & 63) * (106 + (l * 126 >> 8)) + dz) >> 8, Bc = ((c & 31) * (164 + (l * 20 >> 8)) + dz) >> 8;
        if (R > 31) R = 31;
        p[j] = (uint16_t)((R << 11) | (G << 5) | Bc);
      }
    }
  }
}

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize("no-move-loop-invariants", "no-tree-loop-optimize", "no-caller-saves", "no-tree-pre", "no-tree-dominator-opts")
#endif
// Cloud shadows: each cloud is three round lobes with a dithered edge. A row first works out how far each lobe reaches for each of the four
// dither columns, then only compares.
static void g2_clouds(uint16_t* out, int wx0, int wy0) {
  int n = shadows_wanted(s_dim);
  alignas(4) static const int8_t LOBE[3][3] GC_ROM_ATTR = {{0, 0, 34}, {-28, 6, 24}, {27, 7, 26}};
  for (int r = 0; r < GC_STRIP_H; r++)
    for (int k = 0; k < n; k++) {
      int dy0 = wy0 + r - s_cs[k][1], cx = s_cs[k][0] - wx0;
      int a = cx - 56 < g2_x0 ? g2_x0 : cx - 56, b = cx + 56 > g2_x1 ? g2_x1 : cx + 56;
      if (dy0 < -26 || dy0 > 30 || a >= b) continue;
      for (int m = 0; m < 4; m++) {
        int thr = ((g2_bayer((r & 3) * 4 + m) + 1) * 60 + 15) >> 4;           // the darkness from which this dither column is dark
        int lo[3], wide[3];
        for (int j = 0; j < 3; j++) {
          int lx = (int8_t)GC_RD8(&LOBE[j][0]), ly = (int8_t)GC_RD8(&LOBE[j][1]), R = (int8_t)GC_RD8(&LOBE[j][2]), dy = (dy0 - ly) * 2;
          int room = (((257 - thr) * R * R + 255) >> 8) - 1 - dy * dy;          // dx^2 may be this much
          int h = -1;
          if (room >= 0) while ((h + 1) * (h + 1) <= room) h++;
          lo[j] = cx + lx - h; wide[j] = h < 0 ? 0 : 2 * h + 1;
        }
        for (int x = a + ((m - a) & 3); x < b; x += 4)
          if ((unsigned)(x - lo[0]) < (unsigned)wide[0] || (unsigned)(x - lo[1]) < (unsigned)wide[1] || (unsigned)(x - lo[2]) < (unsigned)wide[2]) {
            uint16_t* p = &out[r * GC_W + x];
            *p = (uint16_t)(*p - ((*p >> 2) & 0x39E7));
          }
      }
    }
}

static void g2_snowfall(uint16_t* out, int wx0, int y0) {
  uint32_t ms = (uint32_t)s_pstep * 150;          // the flakes move with the weather steps, which redraw the whole map
  for (int i = 0; i < 70; i++) {                  // three depths; the near flakes are bigger, faster and sway more
    uint32_t h = mix32((uint32_t)i * 7919u + 13u);
    int z = i % 3, sp = 14 + z * 9;
    int y = GC_STRIP_H + (int)((h % 208 + ms * (uint32_t)sp / 1000) % 208);
    int t = (int)(ms / 90 + (h >> 8)) & 31, sw = (t < 16 ? t : 31 - t) * (z + 1) / 4;
    int x = (int)(((h >> 12) + 4096 + (uint32_t)sw - (uint32_t)(wx0 >> (2 - z)) + ms * (uint32_t)(3 + z) / 1000) % GC_W);
    int r = y - y0;
    uint16_t c = z == 0 ? 0x9D19 : (z == 1 ? 0xD6BD : 0xFFFF);
    if (r >= 0 && r < GC_STRIP_H) { out[r * GC_W + x] = c; if (z && x + 1 < GC_W) out[r * GC_W + x + 1] = c; }
    if (z == 2 && r + 1 >= 0 && r + 1 < GC_STRIP_H) { out[(r + 1) * GC_W + x] = c; if (x + 1 < GC_W) out[(r + 1) * GC_W + x + 1] = c; }
  }
}

// where the smoke of a house leaves it, in world pixels
static void g2_chimney(int b, int* x, int* y) {
  int tp = btype(b), w, h;
  bdims(b, &w, &h);
  int k = tp == B_HUT ? 0 : (tp == B_COTTAGE ? 1 + (bvar(b) & 1) : (tp == B_MANOR ? 3 : -1));
  *x = B[b].x * GC_TILE + (k >= 0 ? G2_CHIMNEY[k][0] : w * 8 - 3);      // no chimney: from the roof, a little left of the middle
  *y = B[b].y * GC_TILE + (k >= 0 ? G2_CHIMNEY[k][1] : (tp == B_TENT ? -2 : -10));
}
static void g2_smoke(void) {
  const int wx0 = g2_wx0; const int wy0 = g2_wy0;
  for (int b = 0; b < MAXB; b++) {
    if (!bused(b) || bsite(b) || !fire_at(b)) continue;
    int x, y;
    g2_chimney(b, &x, &y);
    if (y - 44 >= wy0 + GC_STRIP_H || y + 8 <= wy0 || x + 24 <= wx0 + g2_x0 || x - 8 >= wx0 + g2_x1) continue;
    for (int k = 0; k < 4; k++) {
      int t = (int)((g2_ta / 60 + (uint32_t)(k * 15 + b * 7)) % 60), sx = x - 4 + t / 5 + ((t / 7) & 1), sy = y - 4 - t / 2;
      if (t > 50 && (t & 1)) continue;
      g2_blit(sx, sy, G2_SMOKE0 + (t < 14 ? 0 : (t < 36 ? 1 : 2)), 0, 0, 0, 0, t);
    }
  }
}

// ---------------------------------------------------------------- what changed
struct G2Sig { uint32_t h[13][G2_COLS]; int camx, camy; };
// Where world columns x0 .. x1 - 1 and rows y0 .. y1 - 1 lie on the map: a mask of blocks, and the strips a .. b. 0: nowhere.
static int g2_blocks(const G2Sig& g, int x0, int x1) {
  x0 -= g.camx; x1 -= g.camx + 1;
  if (x1 < 0 || x0 >= GC_W) return 0;
  int a = x0 < 0 ? 0 : x0 / G2_BLK, b = x1 >= GC_W ? G2_COLS - 1 : x1 / G2_BLK;
  return ((2 << b) - 1) & ~((1 << a) - 1);
}
static int g2_strips(const G2Sig& g, int y0, int y1, int* a, int* b) {
  y0 -= g.camy; y1 -= g.camy + 1;
  if (y1 < 0 || y0 >= 13 * GC_STRIP_H) return 0;
  *a = y0 < 0 ? 0 : y0 / GC_STRIP_H;
  *b = y1 >= 13 * GC_STRIP_H ? 12 : y1 / GC_STRIP_H;
  return 1;
}
// Folds v (or, block by block, col) into the blocks m of the strips a .. b.
static GC_NOINLINE void g2_fold(G2Sig& g, int m, int a, int b, uint32_t v, const uint32_t* col = 0) {
  for (int c = 0; m >> c; c++) {
    if (!((m >> c) & 1)) continue;
    uint32_t x = col ? col[c] : v;
    for (int k = a; k <= b; k++) g.h[k][c] = (g.h[k][c] ^ x) * 16777619u;
  }
}
// v is drawn somewhere in columns x0 .. x1 - 1 and rows y0 .. y1 - 1 of the world. Every range covers all pixels of what it stands for.
static GC_NOINLINE void g2_mix(G2Sig& g, int x0, int x1, int y0, int y1, uint32_t v) {
  int m = g2_blocks(g, x0, x1), a, b;
  if (m && g2_strips(g, y0, y1, &a, &b)) g2_fold(g, m, a, b, v);
}
static inline uint32_t g2_pack(int a, int b, int c) { return (uint32_t)a ^ ((uint32_t)b << 10) ^ ((uint32_t)c << 20); }

// The land, row of tiles by row of tiles; the water of a strip changes with that strip's phase.
static void g2_sig_land(G2Sig& g) {
  int camx = g.camx, camy = g.camy;
  int tx0 = (camx >> 4) - 2, tx1 = ((camx + GC_W) >> 4) + 2, ty0 = (camy >> 4) - 2, ty1 = ((camy + 13 * GC_STRIP_H) >> 4) + 2;
  if (tx0 < 0) tx0 = 0;
  if (tx1 > WM - 1) tx1 = WM - 1;
  if (ty0 < 0) ty0 = 0;
  if (ty1 > WM - 1) ty1 = WM - 1;
  int puddles = s_wet >= 16 && (s_rainy || s_storm);      // their ripples move (weather_ground)
  uint16_t water[13];
  for (int k = 0; k < 13; k++) water[k] = 0;
  for (int ty = ty0; ty <= ty1; ty++) {
    uint32_t col[G2_COLS];
    for (int c = 0; c < G2_COLS; c++) col[c] = (uint32_t)ty;
    int wm = 0, py = ty * GC_TILE, a, b;
    for (int tx = tx0; tx <= tx1; tx++) {
      uint8_t m = g_map[ty * WM + tx];
      int px = tx * GC_TILE, h = MT_H(m);
      uint32_t v = (uint32_t)m | ((uint32_t)world_ramp(tx, ty) << 8) | ((uint32_t)tx << 16);
      int bm = g2_blocks(g, px - 20, px + 36);      // its terrain, shadows, stairs and whatever stands on it
      for (int c = 0; bm >> c; c++) if ((bm >> c) & 1) col[c] = (col[c] ^ v) * 16777619u;
      if (h <= 1) {
        wm |= g2_blocks(g, px - 8, px + 24);      // water and beach pixels lie in the cells that have it as a corner
        if (MT_OBJ(m) == OB_BUSH) g2_mix(g, px - 2, px + 20, py - 2, py + GC_TILE, g2_pack(tx, (int)(g2_ta / 700 + (uint32_t)tx) & 1, 1));      // fish
      } else if (puddles && h <= 3 && !MT_OBJ(m) && MT_SOIL(m) != SOIL_BUILT && (hash2(tx, ty) & 255) < s_wet) {
        g2_mix(g, px, px + GC_TILE, py + 4, py + 15, 0x100u | g_wframe);
      }
    }
    if (g2_strips(g, py - 24, py + 40, &a, &b)) g2_fold(g, (1 << G2_COLS) - 1, a, b, 0, col);
    if (wm && g2_strips(g, py - 8, py + 24, &a, &b))
      for (int k = a; k <= b; k++) water[k] = (uint16_t)(water[k] | wm);
  }
  for (int k = 0; k < 13; k++)
    if (water[k]) g2_fold(g, water[k], k, k, g2_water_phase(k + 1) << 8);
}

// Hashes everything the map draws, block by block. Kept in step with gfx2_map: whatever can change there is mixed in here.
static void g2_signature(G2Sig& g, const G2Shaman* sh) {
  int camx = g.camx, camy = g.camy;
  int w = world_weather(), night = s_dim && !s_flash, snowy = world_temp10() < 10 && (g_world.climate == CL_NORTHERN || w == GQ_W_SNOW);
  uint32_t all = g2_pack(camx, camy, w) ^ (uint32_t)(s_dim | (snowy << 1) | ((s_flash > 0) << 2) | ((world_temp10() < 20) << 3) | (g_world.climate << 4) | (s_wet << 8));
  for (int k = 0; k < 13; k++)
    for (int c = 0; c < G2_COLS; c++) g.h[k][c] = 2166136261u ^ all ^ (uint32_t)g_world.start_x ^ G.s.seed;
  g2_sig_land(g);
  for (int k = 0; k < SAP_N; k++)
    if (s_sap[k] != 0xFFFF) {
      int px = sap_x(s_sap[k]) * GC_TILE, py = sap_y(s_sap[k]) * GC_TILE;
      g2_mix(g, px - 4, px + 20, py - 8, py + 20, s_sap[k]);
    }
  int mb = mon_b();
  for (int b = 0; b < MAXB; b++) {
    if (!bused(b)) continue;
    int bw_, bh_, tp = btype(b), px = B[b].x * GC_TILE, py = B[b].y * GC_TILE;
    bdims(b, &bw_, &bh_);
    if (px - 24 >= camx + GC_W || px + bw_ * GC_TILE + 24 <= camx) continue;
    uint32_t v = (uint32_t)B[b].tp | ((uint32_t)B[b].st << 8) | ((uint32_t)B[b].x << 16) | ((uint32_t)B[b].y << 24);
    g2_mix(g, px - 24, px + bw_ * GC_TILE + 24, py - 44, py + bh_ * GC_TILE + 24, v ^ ((uint32_t)fire_at(b) << 7));
    if (bsite(b)) continue;
    if (tp == B_FIELD) g2_mix(g, px - 4, px + bw_ * GC_TILE + 12, py - 8, py + bh_ * GC_TILE + 4, (uint32_t)g2_wind() & 7);
    if (tp == B_PEN) {
      int n = g2_herd(b, bw_, bh_);
      for (int k = 0; k < n; k++) {
        int ax, ay, fr, flip;
        g2_animal(b, k, bw_, bh_, &ax, &ay, &fr, &flip);
        g2_mix(g, ax - 2, ax + 18, ay - 4, ay + 16, g2_pack(ax, ay, fr * 2 + flip));
      }
    }
    if (tp == B_SHRINE && night) { int cx = px + bw_ * 8; g2_mix(g, cx - 40, cx + 40, py + bh_ * GC_TILE - 44, py + bh_ * GC_TILE + 24, g2_fph); }
    if (fire_at(b)) { int x, y; g2_chimney(b, &x, &y); g2_mix(g, x - 6, x + 22, y - 42, y + 6, g2_ta / A_STEP); }
  }
  if (mb >= 0 && B[mb].st >= 5 && s_phase <= PH_WORSHIP) {
    int px = B[mb].x * GC_TILE, py = B[mb].y * GC_TILE;
    g2_mix(g, px - 8, px + 60, py - 20, py + 46, g2_ta / A_STEP);
  }
  for (int i = 0; i < MAXV; i++) {
    if (!used(i) || (vact(i) == A_SLEEP && s_home[i] < MAXB)) continue;
    if (g2_vx[i] + 26 <= camx || g2_vx[i] - 8 >= camx + GC_W) continue;
    G2Pose o = g2_pose(i);
    uint32_t h = g2_pack(o.x, o.y, o.fr) ^ ((uint32_t)V[i].fl << 24) ^ ((uint32_t)V[i].ra << 12);
    h = (h ^ (uint32_t)((o.bob + 4) | (o.lift << 4) | ((o.tool + 1) << 8) | ((o.icon + 1) << 12) | (sick(i) << 17) | (i << 18))) * 16777619u;
    int lo = o.x + 2, hi = o.x + 16;                    // body, hat and foot shadow; a tool or a sign reaches further
    if (o.tool >= 0) { if ((V[i].fl >> 6) == 2) lo = o.x - 4; else hi = o.x + 26; }
    if (o.icon >= 0 && hi < o.x + 18) hi = o.x + 18;
    g2_mix(g, lo, hi, o.icon >= 0 ? o.y - 17 : o.y - 4, o.y + 17, h);
  }
  uint32_t v = g2_pack(sh->x, sh->y, sh->dir) ^ (uint32_t)((sh->sleeping << 24) | (sh->raise << 25) | (sh->robe << 26));
  int lo = sh->x - 6, hi = sh->x + 22, top = sh->y - (sh->raise ? 17 : 12), end = sh->y + 18;
  if (sh->sleeping) {
    v ^= (uint32_t)(((g2_ta / A_STEP) % 3) << 4) ^ (uint32_t)(((g2_ta / 640) & 1) << 7);
    lo = sh->x - 20; hi = sh->x + 24;
    top = sh->y - 16; end = sh->y + 20;
    if (night) g2_mix(g, sh->x - 56, sh->x + 40, sh->y - 40, sh->y + 56, g2_fph);          // the campfire lights the ground round him
  } else if (sh->moving) v ^= (uint32_t)(((g2_ta / A_STEP) & 1) << 30);
  g2_mix(g, lo, hi, top, end, v);
  if (sh->cast >= 0 || sh->praying) {
    int cx = sh->cast >= 0 ? sh->wtx * GC_TILE + 8 : sh->x + 15, cy = sh->cast >= 0 ? sh->wty * GC_TILE + 6 : sh->y - 10;
    g2_mix(g, cx - 12, cx + 12, cy - 12, cy + 12, g2_pack(sh->wtx, cy, (int)(g2_ta / A_STEP)));
  }
  for (int k = 0, n = shadows_wanted(s_dim); k < n; k++) g2_mix(g, s_cs[k][0] - 56, s_cs[k][0] + 56, s_cs[k][1] - 27, s_cs[k][1] + 31, g2_pack(s_cs[k][0], s_cs[k][1], k));
  if (s_pkind == 1 || s_pkind == 2)                     // rain: the drops stand still on the screen, not in the world
    for (int i = 0; i < s_pn; i++) g2_mix(g, camx + s_px[i] - 3, camx + s_px[i] + 1, camy + s_py[i], camy + s_py[i] + (s_pkind == 2 ? 6 : 4), g2_pack(s_px[i], s_py[i], i));
}

// One step of the display: the clocks and the villagers' glide move on, and the strips that look different now are marked.
static void g2_glide(int steps) {
  for (int i = 0; i < MAXV; i++) {
    int tx = V[i].x * GC_TILE, ty = V[i].y * GC_TILE, dx = tx - g2_vx[i], dy = ty - g2_vy[i];
    if (dx > 48 || dx < -48 || dy > 48 || dy < -48 || !used(i)) { g2_vx[i] = (int16_t)tx; g2_vy[i] = (int16_t)ty; continue; }
    for (int k = 0; k < steps; k++) {
      dx = tx - g2_vx[i]; dy = ty - g2_vy[i];
      int sx = dx / 10, sy = dy / 10;
      if (dx && !sx) sx = dx > 0 ? 1 : -1;
      if (dy && !sy) sy = dy > 0 ? 1 : -1;
      g2_vx[i] = (int16_t)(g2_vx[i] + sx); g2_vy[i] = (int16_t)(g2_vy[i] + sy);
    }
  }
}
void gfx2_tick(uint32_t dt, const G2Shaman* sh, int camx, int camy) {
  g2_time += dt;
  g2_pass++;
  uint32_t acc = g2_acc + dt;
  if (acc < REFRESH_MS) { g2_acc = (uint8_t)acc; return; }
  g2_acc = (uint8_t)(acc % GLIDE_MS);          // carried on: the glide follows the time passed, however long a frame takes
  g2_ta = g2_time / A_STEP * A_STEP;
  g2_wms = g2_time;
  g2_fph = (uint16_t)(g2_time / F_STEP);
  g2_glide((int)(acc / GLIDE_MS));
  G2Sig g;
  g.camx = camx; g.camy = camy;
  g2_signature(g, sh);
  for (int k = 0; k < 13; k++) {
    int m = 0;
    for (int c = 0; c < G2_COLS; c++)
      if (g.h[k][c] != g2_sig[k][c]) { g2_sig[k][c] = g.h[k][c]; m |= 1 << c; }
    g_dirty_cols[k] = (uint16_t)(g_dirty_cols[k] | m);
  }
}
void gfx2_clip(int x0, int x1) { g2_x0 = (uint8_t)x0; g2_x1 = (uint8_t)x1; }

// ---------------------------------------------------------------- the map strip
void gfx2_map(uint16_t* out, int wx0, int wy0, int s, const G2Shaman* sh) {
  if (s <= g2_last_strip) g2_pass++;      // a new pass: the terrain must not reuse rows of the last one
  g2_last_strip = (uint8_t)s;
  g2_night = s_dim ? 1 : 0;
  g2_snowy = (uint8_t)(world_temp10() < 10 && (g_world.climate == CL_NORTHERN || world_weather() == GQ_W_SNOW));
  g2_yards();
  g2_out = out; g2_wx0 = wx0; g2_wy0 = wy0;
  g2_terrain(out, wx0, wy0, (int)(g2_water_phase(s) * 2));
  weather_ground(out, wx0, wy0);
  int cx0 = wx0 + g2_x0, cx1 = wx0 + g2_x1;               // the world columns that are drawn
  int tx0 = (cx0 >> 4) - 2, tx1 = ((cx1 - 1) >> 4) + 2;
  if (tx0 < 0) tx0 = 0;
  if (tx1 > WM - 1) tx1 = WM - 1;
  // flat things: soil, building sites, ramps, piers
  for (int b = 0; b < MAXB; b++) {
    if (!bused(b)) continue;
    int w, h, px = B[b].x * GC_TILE, py = B[b].y * GC_TILE, tp = btype(b), var = bvar(b);
    bdims(b, &w, &h);
    if (py - 4 >= wy0 + GC_STRIP_H || py + h * GC_TILE + 4 <= wy0 || px - 24 >= cx1 || px + w * GC_TILE + 24 <= cx0) continue;
    if (tp == B_FIELD && !bsite(b)) g2_soil(b, w, h);
    else if (tp == B_FISH && !bsite(b)) { int hx, hy, qx, qy; g2_fish_at(var, &hx, &hy, &qx, &qy); g2_spr(px + qx, py + qy, G2_PIER0 + (var & 1)); }
    if (bsite(b)) {
      int stage = B[b].st * 3 / need_min(tp);
      for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (tp != B_FISH || ((var & 1) ? j : i) != ((var & 2) ? 0 : 1)) g2_spr(px + i * GC_TILE, py + j * GC_TILE, G2_SITE0 + (stage > 2 ? 2 : stage));
    }
  }
  for (int ty = (wy0 >> 4) - 1; ty <= ((wy0 + GC_STRIP_H) >> 4) + 1; ty++)
    for (int tx = tx0; tx <= tx1; tx++) {
      if (ty < 0 || ty >= WM) continue;
      uint8_t m = g_map[ty * WM + tx];
      int o = MT_OBJ(m), h = MT_H(m);
      if (o == OB_BUSH && h <= 1) g2_spr(tx * GC_TILE, ty * GC_TILE, G2_FISH0 + (int)((g2_ta / 700 + (uint32_t)tx) & 1));
      if (o == OB_NONE && MT_SOIL(m) == SOIL_FERTILE && !(m & MT_SNOW) && h >= 3) {                 // flowers on the fertile ground
        uint32_t hs = g2_hash(tx, ty);
        alignas(4) static const uint16_t FL[4][2] GC_ROM_ATTR = {{0xFFFF, 0xFE6A}, {0xFE6A, 0xDC48}, {0xF45A, 0xFFDF}, {0xAD1F, 0xFFFF}};
        if ((hs & 3) == 0)
          for (int k = 0; k < 5; k++) {
            int x = tx * GC_TILE + (int)((hs >> (k * 4 + 2)) & 15) - wx0, y = ty * GC_TILE + (int)((hs >> (k * 3 + 9)) & 15) - wy0, f = (int)((hs >> 28) & 3);
            if (x >= 0 && x < GC_W - 1 && y >= 0 && y < GC_STRIP_H) { out[y * GC_W + x] = GC_RD16(&FL[f][0]); out[y * GC_W + x + 1] = GC_RD16(&FL[f][1]); if (y + 1 < GC_STRIP_H) out[(y + 1) * GC_W + x] = g2_ramp(M_G3, 1); }
          }
      }
      for (int e = 0; e < 4; e++) {                // stairs lie over the edge they lead down (see stairs_at)
        if (!stairs_at(tx, ty, e)) continue;
        int px = tx * GC_TILE, py = ty * GC_TILE;
        if (e == 2) g2_spr(px, py + GC_TILE, G2_STAIRS_S);
        else if (e == 0) g2_spr(px, py, G2_STAIRS_N);
        else if (e == 1) g2_spr(px + GC_TILE, py, G2_STAIRS_E);       // on the lower tile, the top step at the edge
        else { G2Spr q = g2_info(G2_STAIRS_E); g2_blit(px - q.ox - q.w * 2, py, G2_STAIRS_E, 1, 0, 0); }      // mirrored about the edge
      }
    }
  // standing things, from the back row to the front row: everything on a row stands before everything behind it
  int sr = (sh->y + 8) >> 4, row0 = (wy0 >> 4) - 1, row1 = (wy0 >> 4) + 5, nb = 0, nv = 0;
  uint8_t bl[MAXB], vl[MAXV];                  // the buildings and villagers that can show in this part
  for (int b = 0; b < MAXB; b++) {
    if (!bused(b)) continue;
    int w, h;
    bdims(b, &w, &h);
    if (B[b].y > row1 || B[b].y + h <= row0 || B[b].x * GC_TILE - 24 >= cx1 || (B[b].x + w) * GC_TILE + 24 <= cx0) continue;
    bl[nb++] = (uint8_t)b;
  }
  for (int i = 0; i < MAXV; i++)
    if (used(i) && g2_vx[i] + 32 > cx0 && g2_vx[i] - 12 < cx1 && !(vact(i) == A_SLEEP && s_home[i] < MAXB)) vl[nv++] = (uint8_t)i;
  for (int row = row0; row <= row1; row++) {
    if (row < 0 || row >= WM) continue;
    for (int n = 0; n < nb; n++) {
      int b = bl[n], w, h, tp = btype(b);
      bdims(b, &w, &h);
      if (row < B[b].y || row >= B[b].y + h) continue;
      if ((tp == B_FIELD || tp == B_ORCHARD) && !bsite(b)) g2_crops(b, w, row);
      else if (tp == B_PEN && !bsite(b)) g2_pen_back(b, w, h, row);
      else if (row == B[b].y + h - 1) g2_building(b);
    }
    for (int k = 0; k < SAP_N; k++) if (s_sap[k] != 0xFFFF && sap_y(s_sap[k]) == row) g2_spr(sap_x(s_sap[k]) * GC_TILE, row * GC_TILE, sap_kind(s_sap[k]) ? G2_SAPLING : G2_STUMP);
    for (int tx = tx0; tx <= tx1; tx++) {
      uint8_t m = g_map[row * WM + tx];
      int o = MT_OBJ(m), h = MT_H(m);
      if (!o || (o == OB_BUSH && h <= 1)) continue;
      uint32_t hs = g2_hash(tx, row);
      int x = tx * GC_TILE + (int)(hs & 3) - 1, y = row * GC_TILE - (int)((hs >> 2) & 1), k = (int)((hs >> 4) % 3), cl = g_world.climate;
      if (o == OB_TREE) g2_spr(x, y, (cl == CL_TEMPERATE ? G2_TREE0 : (cl == CL_SAVANNA ? G2_SAVT0 : (cl == CL_NORTHERN ? (((m & MT_SNOW) || g2_snowy) ? G2_PINES0 : G2_PINE0) : (k == 2 && h > 2 ? G2_TREE0 - 2 : G2_PALM0)))) + k);
      else if (o == OB_BUSH) g2_spr(x, y, G2_BUSH0 + cl);
      else g2_spr(x, y, (m & MT_SNOW) ? G2_ROCK2 : ((hs >> 7) % 4 == 0 ? G2_ROCK1 : G2_ROCK0));
    }
    for (int n = 0; n < nv; n++) if (((g2_vy[vl[n]] + 8) >> 4) == row) g2_villager(vl[n]);
    if (sr == row) {
      if (sh->sleeping) g2_spr(sh->x - 18, sh->y - 1, G2_FIRE0 + (int)((g2_ta / A_STEP) % 3));
      g2_shaman(sh);
    }
    for (int n = 0; n < nb; n++) {                 // the near rail of a pen
      int b = bl[n];
      if (bdone(b, B_PEN)) { int w, h; bdims(b, &w, &h); if (row == B[b].y + h - 1) for (int i = 0; i < w; i++) g2_spr(B[b].x * GC_TILE + i * GC_TILE, row * GC_TILE + 8, G2_FENCEH); }
    }
  }
  g2_smoke();
  int mb = mon_b();
  if (mb >= 0 && B[mb].st >= 5 && s_phase <= PH_WORSHIP)            // light motes rise round the finished monument
    for (int k = 0; k < 16; k++) {
      uint32_t h = mix32((uint32_t)k * 977u);
      int t = (int)((g2_ta / 45 + (h >> 16)) % 64), x = B[mb].x * GC_TILE - 4 + (int)(h % 58) - wx0 + ((t >> 3) & 1), y = B[mb].y * GC_TILE + 44 - t - wy0;
      if (y < 0 || y >= GC_STRIP_H || x < 1 || x >= GC_W - 1) continue;
      uint16_t c = t < 44 ? 0xFFF4 : 0xFE6A;
      out[y * GC_W + x] = c;
      if (t < 36) { out[y * GC_W + x - 1] = blend50(out[y * GC_W + x - 1], 0xFE6A); out[y * GC_W + x + 1] = blend50(out[y * GC_W + x + 1], 0xFE6A); }
    }
  if (sh->cast >= 0 || sh->praying)                // sparks round the tile he changes, or round the staff
    for (int k = 0; k < 10; k++) {
      uint32_t h = mix32((uint32_t)k * 613u + g2_ta / A_STEP);
      int cx = sh->cast >= 0 ? sh->wtx * GC_TILE + 8 : sh->x + 15, cy = sh->cast >= 0 ? sh->wty * GC_TILE + 6 : sh->y - 10, R = sh->cast >= 0 ? 20 : 12;
      int x = cx - R / 2 + (int)(h % (uint32_t)R) - wx0, y = cy - R / 2 + (int)((h >> 8) % (uint32_t)R) - wy0;
      if (x >= 0 && x < GC_W && y >= 0 && y < GC_STRIP_H) out[y * GC_W + x] = (k & 1) ? 0xFFFF : 0x9F7F;
    }
  int w = world_weather();
  if (g2_night && !s_flash) g2_night_pass(out, wx0, wy0, sh, (int)(mix32(g2_fph) % 26));          // the lamps flicker with g2_fph
  else if (!g2_night) g2_clouds(out, wx0, wy0);
  if (w == GQ_W_SNOW) g2_snowfall(out, wx0, s * GC_STRIP_H);
  weather_sky(out, wx0, wy0, s);
}

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
// ---------------------------------------------------------------- the bars
// White on black, like the shipped bars, in a bold face with smoothed edges (4 greys). Digits all have one width, so the clock does not jitter.
static int g2_glyph(char ch) { if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32); for (int i = 0; G2_FCHARS[i]; i++) if (G2_FCHARS[i] == ch) return i; return 41; }
static int g2_text(uint16_t* out, int x, const char* s, int mid, uint16_t col, int top = 0) {      // out 0: only measures. top: the row of the strip the letters start at. Returns the x after the text
  const uint8_t* bits = mid ? G2_FMID : G2_FBIG; const uint8_t* meta = mid ? G2_FMID_M : G2_FBIG_M;
  for (; *s; s++) {
    int g = g2_glyph(*s) * 3, w = GC_RD8(&meta[g]), off = GC_RD8(&meta[g + 1]) | (GC_RD8(&meta[g + 2]) << 8), bw = (w + 3) >> 2;
    if (out)
      for (int r = 0; r < 16; r++)
        for (int c = 0; c < w && top + r >= 0 && top + r < GC_STRIP_H; c++) {
          int v = (GC_RD8(&bits[off + r * bw + (c >> 2)]) >> (6 - (c & 3) * 2)) & 3;
          if (!v || x + c < 0 || x + c >= GC_W) continue;
          uint16_t q = col;
          if (v == 2) q = (uint16_t)(((col >> 1) & 0x7BEF) + ((col >> 3) & 0x18E3)); else if (v == 1) q = (uint16_t)((col >> 2) & 0x39E7);
          out[(top + r) * GC_W + x + c] = q;
        }
    x += w;
  }
  return x;
}

int gfx2_text_width(const char* s, int mid) { return g2_text(0, 0, s, mid, 0); }
void gfx2_text(uint16_t* out, int y0, int x, int y, const char* s, int mid, uint16_t col) {
  if (y + 16 > y0 && y < y0 + GC_STRIP_H) g2_text(out, x, s, mid, col, y - y0);
}
void gfx2_monument(uint16_t* out, int y0, int x, int bottom, int stage, int type) {
  G2Spr s = g2_info(G2_MON0 + type);
  int y = bottom - (stage >= 5 ? s.oy + s.h : 50);            // the scaffold and the plot end 50 rows under the top of the footprint
  uint8_t snow = g2_snowy;
  g2_snowy = 0;
  g2_out = out; g2_wx0 = 0; g2_wy0 = y0;
  g2_monument(x, y, stage, type);
  g2_snowy = snow;
}

void gfx2_top(uint16_t* out, const G2Top* t) {
  for (int i = 0; i < GC_STRIP_PIXELS; i++) out[i] = 0;
  g2_out = out; g2_wx0 = 0; g2_wy0 = 0;
  // in the rare case that everything is long (9999, 48, -10) the resources and the temperature take the smaller letters: the clock needs its space
  int all = 0, x = 1;
  for (int k = 0; k < 2; k++) all += g2_text(0, 0, t->num[k], 0, 0);
  all += g2_text(0, 0, t->temp, 0, 0) + g2_text(0, 0, t->clock, 0, 0);
  int small = all > GC_W - 1 - 3 * 17 - 2 * 6 - 2 - 8;       // icons, spaces, margins, and 8 px to share out
  for (int k = 0; k < 2; k++) {
    g2_spr(x, 0, G2_ICON0 + t->icon[k]);
    x = g2_text(out, x + 17, t->num[k], small, 0xFFFF) + 6;
  }
  static const uint8_t W[7] = {0, 1, 2, 3, 1, 4, 1};
  int id = (t->wx == GQ_W_CLEAR && t->night) ? 5 : (t->wx >= 0 && t->wx < 7 ? W[t->wx] : 1);
  int cx = GC_W - 2 - g2_text(0, 0, t->clock, 0, 0), w = 17 + g2_text(0, 0, t->temp, small, 0);
  int gap = cx - x - w, tx = cx - w - (gap > 24 ? 14 : gap / 2);
  g2_spr(tx, 0, G2_WX0 + id);
  g2_text(out, tx + 17, t->temp, small, 0xFFFF);
  g2_text(out, cx, t->clock, 0, 0xFFFF);
}

void gfx2_band(uint16_t* out, const char* s) {
  for (int i = 0; i < GC_STRIP_PIXELS; i++) out[i] = 0;
  int w = g2_text(0, 0, s, 0, 0), mid = w > GC_W - 4;
  if (mid) w = g2_text(0, 0, s, 1, 0);
  g2_text(out, (GC_W - w) / 2, s, mid, 0xFFFF);
}

#if GQ_TEST_SCENE
// ---------------------------------------------------------------- the display test's picture: grass with a path round, a pond, trees and rocks, a figure
void gfx2_test_strip(uint16_t* out, int y0, const G2Shaman* walker, int frame) {
  uint16_t* p = out;
  for (int y = y0; y < y0 + GC_STRIP_H; y++)
    for (int x = 0; x < GC_W; x++) {
      int dx = x - 120, dy = (y - 120) * 2, d = dx * dx + dy * dy, edge = x > y ? x : y, low = x < y ? x : y;
      uint16_t c;
      if (d < 48 * 48) c = GC_RD16(&G2_WATER[d < 40 * 40 ? 8 + ((g2_noise(x + frame * 5, y) + 8) >> 2) : 2]);
      else if ((low >= 34 && low < 48 && edge < 208) || (edge >= 194 && edge < 208 && low >= 34)) c = GC_RD16(&G2_RAMP[M_DIRT * 8 + g2_t4(G2_SOFT, x & 63, y & 63)]);
      else c = GC_RD16(&G2_RAMP[M_G4 * 8 + g2_t4(G2_GRASS, x & 63, y & 63)]);
      *p++ = c;
    }
  g2_out = out; g2_wx0 = 0; g2_wy0 = y0;
  static const uint8_t THINGS[][3] = {{62, 56, G2_TREE0}, {150, 52, G2_TREE0 + 1}, {104, 62, G2_ROCK0}, {70, 160, G2_ROCK1}, {146, 160, G2_TREE0 + 2}};
  for (auto& t : THINGS) g2_spr(t[0], t[1], t[2]);
  g2_shaman(walker);
}
#endif
