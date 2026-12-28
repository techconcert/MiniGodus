// gfx2: the renderer of the game map and the bars (r9 "Storybook"). Included at the end of village.cpp.
// Same rules as the core: no heap, no libc, no floating point, one 240x16 strip at a time, integer maths only.
// It reads the game state and changes nothing in the game.
//
// Dirty strips: everything drawn on the map depends only on the game state and on the display state below. The display state moves in one place,
// gfx2_tick(), where g2_signature() then hashes what every map strip shows and marks the strips whose hash changed. So strips drawn at different times still
// fit together (no tearing), and a still picture is not sent again.
#include "gfx2_art.h"
#include "gfx2.h"

static uint32_t g2_ms;                          // the clock that terrain and night light read: set by gfx2_map to one of the phases below
static uint32_t g2_time, g2_ta;                 // real time, and the animation clock (steps of A_STEP ms)
static uint16_t g2_wph, g2_fph;                 // water and flicker phases (steps of W_STEP and F_STEP ms)
static uint8_t  g2_serial, g2_last_strip, g2_acc;
static int16_t  g2_vx[MAXV], g2_vy[MAXV];       // where each villager is drawn (glides to his tile)
static uint8_t  g2_night;                       // 1: the strip is lit by moonlight and lamps
static uint8_t  g2_snowy;                       // roofs carry snow
static uint32_t g2_sig[13];                     // what map strips 1..13 showed at the last refresh
static int g2_force_glass;                      // 1: value 14 is window glass even with a palette given (snowy roofs)
enum { A_STEP = 160, W_STEP = 340, F_STEP = 330, REFRESH_MS = 30 };

enum { M_SAND, M_G3, M_G4, M_G5, M_G6, M_ROCK, M_DIRT, M_CLIFF, M_RCLIFF, M_SNOW, M_SOIL, M_ICE, M_COUNT };
static const uint8_t G2_BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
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

// ---------------------------------------------------------------- sprites
// Rows are packed one after the other (pack_row in art/gen.py): a byte with the number of bytes that follow, then tokens. 0x0n: n clear pixels.
// 0xFn: n + 1 shadow pixels. 0x00, 0xcn: n + 5 pixels of colour c. 0xab: pixel a, then pixel b. Clear pixels at the end of a row are left out.
struct G2Draw {
  uint16_t* dst;                               // the strip row being drawn
  const uint16_t* pal;
  int x, w, r;                                 // screen column of the sprite's left edge, its width, the sprite row
  int flip, glass, thin;                       // thin >= 0: smoke (age t: half see-through, thinned by dithering)
};
static void g2_span(const G2Draw& d, int c, int n, int v) {          // n pixels of value v from sprite column c
  int a = d.x + (d.flip ? d.w - c - n : c), e = a + n;
  if (a < 0) a = 0;
  if (e > GC_W) e = GC_W;
  if (a >= e) return;
  uint16_t* p = d.dst + a;
  uint16_t* end = d.dst + e;
  if (d.thin >= 0) {
    for (int px = a; px < e; px++, p++) {
      c = px - d.x;
      if (G2_BAYER[(d.r & 3) * 4 + (c & 3)] * 4 >= d.thin - 4) *p = blend50(*p, 0xDEFC);      // it thins out as it rises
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
static void g2_blit(uint16_t* out, int wx0, int wy0, int wx, int wy, int id, int flip, const uint16_t* pal, int sway, int from = 0, int thin = -1) {
  G2Spr s = g2_info(id);
  int y = wy + s.oy, w = s.w * 2, x = wx - wx0 + (flip ? 0 : s.ox);
  if (y >= wy0 + GC_STRIP_H || y + s.h <= wy0 || x >= GC_W || x + w <= 0) return;
  int r0 = y < wy0 ? wy0 - y : 0, r1 = y + s.h > wy0 + GC_STRIP_H ? wy0 + GC_STRIP_H - y : s.h;
  if (r0 < from) r0 = from;
  G2Draw d;
  d.pal = pal ? pal : &G2_PAL[s.pal * 16]; d.w = w; d.flip = flip; d.glass = !pal || g2_force_glass; d.thin = thin;
  const uint8_t* p = &G2_DATA[s.off_hi];
  for (int r = 0; r < r0; r++) p += 1 + GC_RD8(p);
  for (int r = r0; r < r1; r++) {
    const uint8_t* end = p + 1 + GC_RD8(p);
    p++;
    d.dst = out + (y + r - wy0) * GC_W;
    d.r = r;
    d.x = x + (sway && r < s.h / 2 ? sway : 0);
    int c = 0;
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
static inline void g2_spr(uint16_t* out, int wx0, int wy0, int wx, int wy, int id) { g2_blit(out, wx0, wy0, wx, wy, id, 0, 0, 0); }

static void g2_foot(uint16_t* out, int wx0, int wy0, int cx, int cy, int r) {       // a soft shadow under somebody
  for (int y = cy - 2; y <= cy + 1; y++) {
    if (y < wy0 || y >= wy0 + GC_STRIP_H) continue;
    int w = (y == cy - 2 || y == cy + 1) ? r - 2 : r;
    for (int x = cx - w - wx0; x < cx + w - wx0; x++) if (x >= 0 && x < GC_W) out[(y - wy0) * GC_W + x] = g2_dark(out[(y - wy0) * GC_W + x]);
  }
}

// ---------------------------------------------------------------- terrain
// The 32x32 height map is read as a smooth surface: heights are eased between tile centres and wobbled by a noise texture, and each whole
// step of that surface is a contour. That gives round, organic terraces and shores from the same map, for one table look-up per pixel more.
enum { TW = GC_W + 4 };                          // 4 columns to the left for the shadows that fall to the right
static uint8_t g2_lv[3][TW];                     // layer of each pixel of the last three rows computed
static uint8_t g2_fr[3][TW];                     // the water depth, or bit 0 snow and bit 1 worn earth
static uint8_t g2_drop[TW], g2_up[TW], g2_prev[TW];        // rows since the ground dropped, and the layer above the drop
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

static void g2_row(int k, int wx0, int wy) {      // computes row wy into ring slot k
  int v = wy - 8, ty = v >> 4, sy = G2_EASE[v & 15];
  int y0 = ty < 0 ? 0 : (ty > WM - 1 ? WM - 1 : ty), y1 = ty + 1 < 0 ? 0 : (ty + 1 > WM - 1 ? WM - 1 : ty + 1);
  int tile = -99, a0 = 0, a1 = 0, s0 = 0, s1 = 0, d0 = 0, d1 = 0;
  for (int i = 0; i < TW; i++) {
    int X = wx0 + i - 4, u = X - 8, tx = u >> 4, sx = G2_EASE[u & 15];
    if (tx != tile) {
      tile = tx;
      int x0 = tx < 0 ? 0 : (tx > WM - 1 ? WM - 1 : tx), x1 = tx + 1 < 0 ? 0 : (tx + 1 > WM - 1 ? WM - 1 : tx + 1);
      uint8_t p = g_map[y0 * WM + x0], q = g_map[y0 * WM + x1], r = g_map[y1 * WM + x0], s = g_map[y1 * WM + x1];
      a0 = MT_H(p) * (16 - sy) + MT_H(r) * sy; a1 = MT_H(q) * (16 - sy) + MT_H(s) * sy;
      s0 = ((p >> 3) & 1) * (16 - sy) + ((r >> 3) & 1) * sy; s1 = ((q >> 3) & 1) * (16 - sy) + ((s >> 3) & 1) * sy;
#define YD(x, y) ((g2_yard[((y) * WM + (x)) >> 3] >> ((x) & 7)) & 1)
      d0 = YD(x0, y0) * (16 - sy) + YD(x0, y1) * sy; d1 = YD(x1, y0) * (16 - sy) + YD(x1, y1) * sy;
#undef YD
    }
    int n = g2_noise(X, wy), f = a0 * (16 - sx) + a1 * sx + n * 8;
    int L = (f + 128) >> 8;
    if (L < 0) L = 0;
    if (L > 7) L = 7;
    g2_lv[k][i] = (uint8_t)L;
    if (L <= 1) { int w = (384 - f) >> 1; g2_fr[k][i] = (uint8_t)(w < 0 ? 0 : (w > 255 ? 255 : w)); }
    else {
      int fl = 0;
      if ((s0 | s1) && s0 * (16 - sx) + s1 * sx + n * 10 > 128) fl = 1;
      if ((d0 | d1) && d0 * (16 - sx) + d1 * sx + n * 9 > 88) fl |= 2;
      if (L == 2) { int e = f - 384; fl |= (e < 0 ? 0 : (e > 63 ? 63 : e)) << 2; }             // how far up the beach
      g2_fr[k][i] = (uint8_t)fl;
    }
  }
}

static void g2_step(int k) {                     // moves the drop counters on to the row in slot k
  for (int i = 0; i < TW; i++) {
    int L = g2_lv[k][i];
    if (g2_prev[i] > L) { g2_drop[i] = 0; g2_up[i] = g2_prev[i]; }
    else if (g2_prev[i] < L) g2_drop[i] = 255;
    else if (g2_drop[i] < 255) g2_drop[i]++;
    g2_prev[i] = (uint8_t)L;
  }
}

static void g2_terrain(uint16_t* out, int wx0, int wy0) {
  int ph = (int)(g2_ms / 170);
  static int next_x = -1, next_y = -1;
  static uint32_t next_ms;
  if (next_x != wx0 || next_y != wy0 || next_ms != g2_ms) {                       // not straight below the strip drawn last
    for (int i = 0; i < TW; i++) { g2_drop[i] = 255; g2_prev[i] = 0; g2_up[i] = 0; }
    for (int y = wy0 - 14; y < wy0; y++) { g2_row(0, wx0, y); g2_step(0); }      // the cliffs that hang down from above the strip
    for (int y = wy0; y < wy0 + 2; y++) g2_row(y % 3, wx0, y);
  }
  next_x = wx0; next_y = wy0 + GC_STRIP_H; next_ms = g2_ms;
  static const uint8_t WAVE[16] = {0, 1, 2, 4, 6, 7, 8, 8, 8, 7, 6, 4, 3, 2, 1, 0};
  int wave = WAVE[(ph >> 0) & 15], wave2 = WAVE[(ph + 7) & 15];
  for (int r = 0; r < GC_STRIP_H; r++) {
    int Y = wy0 + r, k = Y % 3, k1 = (Y + 1) % 3, k2 = (Y + 2) % 3;
    g2_row(k2, wx0, Y + 2);
    g2_step(k);
    uint16_t* dst = out + r * GC_W;
    for (int c = 0; c < GC_W; c++) {
      int i = c + 4, X = wx0 + c, L = g2_lv[k][i], fr = g2_fr[k][i], up = g2_up[i], d = g2_drop[i], diff = up - L;
      int tx = X & 63, ty = Y & 63, by = G2_BAYER[(Y & 3) * 4 + (X & 3)];
      int face = 0;
      int wide = (g2_drop[i - 3] < 255 && g2_drop[i - 3] + 6 > d && g2_drop[i - 3] < d + 6) || (i + 3 < TW && g2_drop[i + 3] < 255 && g2_drop[i + 3] + 6 > d && g2_drop[i + 3] < d + 6);
      if (d != 255 && wide) face = up == 2 ? 2 : (up == 3 && L == 2 ? 5 : (up == 7 ? 11 : (diff > 1 ? 10 : 8)));
      if (d < face && up >= 3) {                  // the cliff, hung with grass or snow at its lip
        int g = g2_noise(X * 3, up * 9) > 0 ? 2 : 1, t = g2_t4(G2_CLIFF, tx, d * 11 / face);
        if (d < g && up < 7) dst[c] = g2_ramp(g2_snowy && up >= 3 && (world_temp10() < 20) ? M_SNOW : M_G3 + up - 3, d ? 1 : 2);
        else dst[c] = g2_ramp(up == 7 ? M_RCLIFF : M_CLIFF, t);
        if (g2_lv[k][i - 2] > L && d >= g) dst[c] = g2_dark(dst[c]);
        continue;
      }
      uint16_t col;
      if (L <= 1) {
        int w = fr * 2, n2 = g2_noise((X >> 1) + 20, Y >> 1);
        int idx = (w * 10 + n2 * 60 + by * 16) >> 8;
        idx = idx < 0 ? 0 : (idx > 15 ? 15 : idx);
        int ca = g2_t4(G2_CAUS, (X + (ph >> 1)) & 63, (Y * 2 + (ph >> 2)) & 63) + g2_t4(G2_CAUS, (X * 1 + 31 - (ph >> 2)) & 63, (Y + 17 + (ph >> 1)) & 63);
        if (ca >= 4) idx -= idx > 9 ? 2 : 1;
        if (ca >= 5 && idx < 9) idx -= 1;
        col = GC_RD16(&G2_WATER[g_world.climate * 16 + (idx < 0 ? 0 : idx)]);
        int e = w + g2_noise(X * 2, Y * 2) / 2;
        if (e < 10 + wave) col = 0xFFFF;
        else if (e > 34 + wave2 * 3 && e < 44 + wave2 * 3 && g2_noise(X * 2 + ph, Y) > -2) col = GC_RD16(&G2_WATER[g_world.climate * 16]);
        if (up >= 2 && d < 255 && d < face + 3) col = g2_dark(col);
        dst[c] = col;
        continue;
      }
      int m, idx;
      if (L == 7) { m = M_ROCK; idx = g2_t4(G2_ROCK, tx, ty); }
      else if (L == 2) {
        m = M_SAND; idx = g2_t4(G2_SOFT, tx, ty);
        int up_b = (fr >> 2) * 4;                 // wet sand by the water
        if (up_b < 26 + wave * 2) idx = 2; else if (up_b < 46 + by) idx = 3;
      } else if ((fr & 2)) { m = (fr & 1) ? M_SNOW : M_DIRT; idx = g2_t4(G2_SOFT, tx, ty) - ((fr & 1) ? 2 : 0); }
      else if (fr & 1) { m = M_SNOW; idx = g2_t4(G2_SOFT, (X * 1 + 9) & 63, ty) + (g2_noise(X >> 1, Y >> 1) * 2 + by - 12 > 0) - (L == 3); }
      else {
        m = M_G3 + L - 3; idx = g2_t4(G2_GRASS, tx, ty);
        int big = g2_noise(X >> 2, (Y >> 2) + 30) * 2 + (by >> 1) - 4;                      // wide soft patches hide the 64 pixel repeat
        if (idx >= 3 && idx <= 5) idx += big > 6 ? 1 : (big < -9 ? -1 : 0);
      }
      // edges: a lit lip towards the south and west, a soft dark line to the east
      if (g2_lv[k1][i] < L) idx = 7; else if (g2_lv[k2][i] < L) idx = 6;
      else if (g2_lv[k][i - 1] < L) idx = idx < 6 ? 6 : idx;
      else if (c < GC_W - 1 && g2_lv[k][i + 1] < L) idx = 1;
      // shadows: under a cliff and to the right of higher ground
      int sh = 0;
      if (d < 255 && up >= 3 && d < face + (diff > 1 ? 5 : 3)) sh = 1;
      else if (g2_lv[k][i - 1] > L || g2_lv[k][i - 2] > L || g2_lv[k][i - 4] > L) sh = 1;
      col = g2_ramp(m, idx);
      dst[c] = sh ? g2_dark(col) : col;
    }
  }
}

// ---------------------------------------------------------------- things
static uint32_t g2_hash(int x, int y) { return mix32((uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u); }

static void g2_soil(uint16_t* out, int wx0, int wy0, int b, int w, int h) {
  int x0 = B[b].x * GC_TILE, y0 = B[b].y * GC_TILE, x1 = x0 + w * GC_TILE, y1 = y0 + h * GC_TILE;
  for (int y = y0 > wy0 ? y0 : wy0; y < y1 && y < wy0 + GC_STRIP_H; y++)
    for (int x = x0 > wx0 ? x0 : wx0; x < x1 && x < wx0 + GC_W; x++) {
      int e = x - x0, q = x1 - 1 - x, t = y - y0, u = y1 - 1 - y;
      int m = e < q ? e : q, n = t < u ? t : u, in = m < n ? m : n;
      if (m + n < 5) in = m + n - 4;
      if (in * 6 + g2_noise(x * 2, y * 2) < 6) continue;
      static const uint8_t FUR[8] = {5, 4, 3, 2, 1, 2, 3, 4};
      int idx = FUR[(y - y0 + (g2_noise(x, y0) > 2)) & 7], v = g2_t4(G2_SOFT, x & 63, y & 63);
      int mat = M_SOIL;
      if (g2_snowy && (idx >= 2 || g2_noise(x * 2 + 9, y) > 2)) { mat = M_SNOW; idx = idx > 3 ? 4 : (idx > 1 ? 3 : 2); }
      if (in * 6 + g2_noise(x * 2, y * 2) < 12) idx = 1;
      out[(y - wy0) * GC_W + x - wx0] = g2_ramp(mat, idx + (v == 6) - (v == 2));
    }
}

// A building. Snow on the roof is the palette that follows the building's own.
static void g2_house(uint16_t* out, int wx0, int wy0, int wx, int wy, int id) {
  if (!g2_snowy) { g2_spr(out, wx0, wy0, wx, wy, id); return; }
  g2_force_glass = 1;
  g2_blit(out, wx0, wy0, wx, wy, id, 0, &G2_PAL[(g2_info(id).pal + 1) * 16], 0);
  g2_force_glass = 0;
}
// The monument at stage 0..5 and of type 0..4, on its 48x48 footprint: the levelled plot, the paved base, the walls going up behind a scaffold.
static void g2_monument(uint16_t* out, int wx0, int wy0, int px, int py, int st, int mt) {
  if (st <= 0) g2_spr(out, wx0, wy0, px, py, G2_MONSITE);
  else if (st >= 5) g2_house(out, wx0, wy0, px, py, G2_MON0 + mt);
  else {
    g2_spr(out, wx0, wy0, px, py, G2_MONBASE);
    if (st >= 2) {
      G2Spr s = g2_info(G2_MON0 + mt);
      g2_blit(out, wx0, wy0, px, py, G2_MON0 + mt, 0, &G2_PAL[(s.pal + g2_snowy) * 16], 0, s.h - s.h * (st - 1) / 4);      // only the lowest rows yet
      g2_spr(out, wx0, wy0, px, py, G2_SCAFF);
    }
  }
}

// where the pier (water tile) and the hut (land tile) of a fishing hut are, from the top left of its footprint
static void g2_fish_at(int var, int* hx, int* hy, int* px, int* py) {
  int land = (var & 2) ? GC_TILE : 0, water = GC_TILE - land;
  *hx = (var & 1) ? 0 : land; *hy = (var & 1) ? land : 0;
  *px = (var & 1) ? 0 : water; *py = (var & 1) ? water : 0;
}

static void g2_building(uint16_t* out, int wx0, int wy0, int b) {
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
    case B_FISH: { int hx, hy, qx, qy; g2_fish_at(var, &hx, &hy, &qx, &qy); g2_house(out, wx0, wy0, px + hx, py + hy, G2_FISHHUT); return; }
    case B_MONUMENT: g2_monument(out, wx0, wy0, px, py, B[b].st, village_mon_type()); return;
    default: return;
  }
  g2_house(out, wx0, wy0, px, py, id);
}

static int g2_wind(void) { return (int)(g2_ta / 320); }
static void g2_crops(uint16_t* out, int wx0, int wy0, int b, int w, int row) {
  int tp = btype(b), px = B[b].x * GC_TILE, st = B[b].st & 3, wind = g2_wind();
  if (st > 2) st = 2;
  if (tp == B_FIELD) {
    for (int r = 0; r < 2; r++)
      for (int i = 0; i < w * 2; i++) {
        uint32_t hs = g2_hash(B[b].x * 2 + i, row * 2 + r);
        int x = px + i * 8 - 1 + (int)(hs & 1);
        if (g2_snowy && (hs & 24)) continue;
        int sw = ((wind + i + r * 2 + row) & 7) < 2 ? 1 : 0;
        g2_blit(out, wx0, wy0, x, row * GC_TILE + r * 8 - 3 + (int)((hs >> 6) & 1), G2_WHEAT0 + st, (int)((hs >> 2) & 1), 0, sw);
      }
  } else for (int i = 0; i < w; i++) g2_spr(out, wx0, wy0, px + i * GC_TILE, row * GC_TILE, g2_snowy ? G2_FRUITS : G2_FRUIT0 + st);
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
static void g2_pen_back(uint16_t* out, int wx0, int wy0, int b, int w, int h, int row) {
  int px = B[b].x * GC_TILE, j = row - B[b].y;
  if (j == 0) for (int i = 0; i < w; i++) g2_spr(out, wx0, wy0, px + i * GC_TILE, row * GC_TILE, G2_FENCEH);
  g2_spr(out, wx0, wy0, px, row * GC_TILE, G2_FENCEV);
  g2_spr(out, wx0, wy0, px + w * GC_TILE - 4, row * GC_TILE, G2_FENCEV);
  int n = g2_herd(b, w, h), kind = (B[b].x + B[b].y) % 3;
  for (int k = 0; k < n; k++) {
    int ax, ay, fr, flip;
    g2_animal(b, k, w, h, &ax, &ay, &fr, &flip);
    if ((ay + 8) >> 4 != row) continue;
    g2_blit(out, wx0, wy0, ax, ay - 2, G2_ANIMAL00 + kind * 2 + fr, flip, 0, 0);
  }
}

static const uint16_t G2_TUNIC[R_COUNT][3] = {      // light, middle, dark by role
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

static void g2_villager(uint16_t* out, int wx0, int wy0, int i) {
  int x = g2_vx[i], y = g2_vy[i], role = vrole(i), cls = vcls(i), dir = V[i].fl >> 6;
  if (y - 16 >= wy0 + GC_STRIP_H || y + 20 <= wy0 || x + 26 < wx0 || x - 8 > wx0 + GC_W) return;
  G2Pose o = g2_pose(i);
  int fr = o.fr, fem = (V[i].fl & F_FEM) != 0, flip = dir == 3;
  uint16_t p[16];
  static const uint16_t HAIR[4][2] = {{0x8AE6, 0x5A05}, {0xBBC6, 0x8A65}, {0x5A48, 0x3967}, {0xE58A, 0xAB87}};
  int hr = (i * 7 + fem) & 3;
  for (int k = 0; k < 16; k++) p[k] = 0;
  p[1] = 0x28E6; p[2] = 0xFE77; p[3] = 0xDC90;
  p[4] = cls == AGE_ELDER ? 0xF7BE : HAIR[hr][0]; p[5] = cls == AGE_ELDER ? 0xBDF9 : HAIR[hr][1];
  int wk = (V[i].fl & F_WEAK) != 0;
  for (int k = 0; k < 3; k++) p[6 + k] = wk ? (uint16_t)(k == 0 ? 0xAD55 : (k == 1 ? 0x8410 : 0x52AA)) : G2_TUNIC[role][k];
  p[9] = fem ? p[7] : 0x4A8C; p[10] = 0x51E5; p[11] = 0xF6AF; p[12] = 0xBC48;
  if (sick(i)) { p[2] = 0xCF13; p[3] = 0x9D6E; }
  g2_foot(out, wx0, wy0, x + 9, y + 15, 6);
  int bx = x + 2, by = y + o.bob;
  if (cls == AGE_CHILD) g2_blit(out, wx0, wy0, bx, by + 4, G2_C_0 + fr, flip, p, 0);
  else {
    int d = dir == 1 ? 1 : (dir >= 2 ? 2 : 0);
    g2_blit(out, wx0, wy0, bx, by - 2, G2_V_d0 + d * 3 + fr, flip, p, 0);
    int hat = role == R_FARMER ? 0 : (role == R_LUMBER || role == R_FISHER || role == R_BUILDER ? 1 : (fem && role != R_ELDER && role != R_HEALER ? 2 : -1));
    if (hat >= 0) {
      if (hat == 1) { p[11] = role == R_LUMBER ? 0x3BE8 : (role == R_FISHER ? 0xEF5C : 0xF64A); p[12] = role == R_LUMBER ? 0x22A6 : (role == R_FISHER ? 0xA556 : 0xC3A6); }
      if (hat == 2) { p[11] = (i & 1) ? 0xE3CE : 0xF7BD; p[12] = (i & 1) ? 0xA28B : 0xBDB8; }
      g2_blit(out, wx0, wy0, bx, by - 2 - (hat == 0), G2_H_straw_d + hat * 2 + (d == 2), flip, p, 0);
    }
  }
  if (o.tool >= 0) g2_blit(out, wx0, wy0, dir == 2 ? x - 4 : x + 11, y + (o.tool >= 5 ? 6 : 2) - o.lift, G2_TOOL0 + o.tool, dir == 2, 0, 0);
  int fl = o.icon & 3;
  if (o.icon >= 12) g2_spr(out, wx0, wy0, x + 4, y - 13 - fl, G2_FLAME0 + fl);
  else if (o.icon >= 8) g2_spr(out, wx0, wy0, x + 3, y - 10, G2_MEAL);
  else if (o.icon >= 4) g2_spr(out, wx0, wy0, x + 4, y - 11 - fl, G2_CROSS);
  else if (o.icon >= 0) g2_spr(out, wx0, wy0, x + 4, y - 14, G2_ZZZ);
}

static void g2_shaman(uint16_t* out, int wx0, int wy0, const G2Shaman* s) {
  static const uint16_t RB[8][4] = {{0xFC4E, 0xD9E8, 0xA0E8, 0x6086}, {0x7E3F, 0x3C5B, 0x2B14, 0x19AD}, {0xAF0E, 0x5DA9, 0x3C48, 0x22A7}, {0xF6F4, 0xD58E, 0xA40A, 0x6A67},
                                    {0xFF10, 0xED67, 0xBB85, 0x79E5}, {0x8F9A, 0x3D75, 0x2BD1, 0x1A6B}, {0xDF1C, 0xA535, 0x738E, 0x4208}, {0x5B9B, 0x3254, 0x214E, 0x10C9}};
  int bob = s->moving ? (int)((g2_ta / A_STEP) & 1) : 0;
  if (s->sleeping) {
    g2_spr(out, wx0, wy0, s->x - 4, s->y, G2_BEDROLL);
    g2_spr(out, wx0, wy0, s->x + 6, s->y - 14 - (int)((g2_ta / 640) & 1), G2_ZZZ);
    return;
  }
  uint16_t p[16];
  for (int k = 0; k < 16; k++) p[k] = 0;
  p[1] = 0x20C6; p[2] = 0xFE77; p[3] = 0xDC90; p[4] = 0xFFFF; p[5] = 0xC65A; p[10] = 0xFE6A; p[11] = 0xB3E6;
  static const uint8_t RMAP[8] = {2, 3, 1, 0, 7, 5, 4, 6};          // ROBES order: green, sand, blue, red, dark blue, light green, yellow, grey
  for (int k = 0; k < 4; k++) p[6 + k] = RB[RMAP[s->robe & 7]][k];
  g2_foot(out, wx0, wy0, s->x + 9, s->y + 15, 8);
  int flip = s->dir == DIR_RIGHT, sx = s->dir == DIR_LEFT ? s->x - 5 : s->x + 11, d = s->dir == DIR_DOWN ? 0 : (s->dir == DIR_UP ? 1 : 2);
  int sy = s->y - 11 - (s->raise ? 5 : 0);
  if (d == 1) g2_spr(out, wx0, wy0, sx, sy, G2_STAFF);
  g2_blit(out, wx0, wy0, s->x + 1, s->y - 6 - bob, G2_S_d + d, flip, p, 0);
  if (d != 1) g2_spr(out, wx0, wy0, sx, sy, G2_STAFF);
}

// ---------------------------------------------------------------- light and weather
static void g2_light(uint8_t* li, int wx0, int y, int lx, int ly, int R, int power) {
  int dy = (y - ly) * 5 / 4, R2 = R * R;
  if (dy * dy >= R2) return;
  for (int x = lx - R; x <= lx + R; x++) {
    int c = x - wx0;
    if (c < 0 || c >= GC_W) continue;
    int d2 = (x - lx) * (x - lx) + dy * dy;
    if (d2 >= R2) continue;
    int v = 255 - d2 * 255 / R2;
    v = li[c] + ((v * v >> 8) * power >> 8);
    li[c] = (uint8_t)(v > 255 ? 255 : v);
  }
}

static void g2_night_pass(uint16_t* out, int wx0, int wy0, const G2Shaman* sh) {
  uint8_t li[GC_W];
  int flick = (int)(mix32(g2_ms / 110) % 26);
  for (int r = 0; r < GC_STRIP_H; r++) {
    int y = wy0 + r;
    for (int c = 0; c < GC_W; c++) li[c] = 0;
    for (int b = 0; b < MAXB; b++) {
      if (!bused(b) || bsite(b)) continue;
      int tp = btype(b), w, h;
      bdims(b, &w, &h);
      int cx = B[b].x * GC_TILE + w * 8, cy = (B[b].y + h) * GC_TILE;
      if (cy < y - 60 || cy > y + 60) continue;
      if (tp == B_MANOR || tp == B_COTTAGE || tp == B_INFIRM) { g2_light(li, wx0, y, cx - w * 5, cy - 4, 26, 210); g2_light(li, wx0, y, cx + w * 5, cy - 4, 26, 210); if (tp == B_MANOR || h == 3) g2_light(li, wx0, y, cx, cy - 20, 24, 200); }
      else if (tp == B_HUT || tp == B_LUMBER) { g2_light(li, wx0, y, cx - 7, cy - 6, 22, 190); g2_light(li, wx0, y, cx + 8, cy - 6, 24, 200); }
      else if (tp == B_SHRINE) g2_light(li, wx0, y, cx, cy - 12, 36, 235 + flick / 2);
      else if (tp == B_TENT) g2_light(li, wx0, y, cx - 1, cy - 4, 15, 170);
      else if (tp == B_MONUMENT && B[b].st >= 5) g2_light(li, wx0, y, cx, cy - 14, 46, 255);
    }
    if (sh->sleeping) g2_light(li, wx0, y, sh->x - 10, sh->y + 8, 42, 230 + flick);
    uint16_t* p = out + r * GC_W;
    for (int c = 0; c < GC_W; c++) {
      uint16_t q = p[c];
      int R = q >> 11, G = (q >> 5) & 63, Bc = q & 31, l = li[c], dz = G2_BAYER[(r & 3) * 4 + (c & 3)] * 16;
      R = (R * (80 + l * 200 / 256) + dz) >> 8; G = (G * (106 + l * 126 / 256) + dz) >> 8; Bc = (Bc * (164 + l * 20 / 256) + dz) >> 8;
      R = R > 31 ? 31 : R; G = G > 63 ? 63 : G; Bc = Bc > 31 ? 31 : Bc;
      p[c] = (uint16_t)((R << 11) | (G << 5) | Bc);
    }
  }
}

static void g2_clouds(uint16_t* out, int wx0, int wy0) {
  int n = shadows_wanted(s_dim);
  static const int8_t LOBE[3][3] = {{0, 0, 34}, {-28, 6, 24}, {27, 7, 26}};
  for (int r = 0; r < GC_STRIP_H; r++)
    for (int k = 0; k < n; k++) {
      int dy0 = wy0 + r - s_cs[k][1];
      if (dy0 < -26 || dy0 > 30) continue;
      for (int x = s_cs[k][0] - 56 - wx0 < 0 ? 0 : s_cs[k][0] - 56 - wx0; x < GC_W && x < s_cs[k][0] + 56 - wx0; x++) {
        int v = 0;
        for (int j = 0; j < 3; j++) {
          int dx = x + wx0 - s_cs[k][0] - LOBE[j][0], dy = (dy0 - LOBE[j][1]) * 2, q = 256 - (dx * dx + dy * dy) * 256 / (LOBE[j][2] * LOBE[j][2]);
          if (q > v) v = q;
        }
        if (v * 16 / 60 <= G2_BAYER[(r & 3) * 4 + (x & 3)]) continue;             // the edge is dithered
        uint16_t* p = &out[r * GC_W + x];
        *p = (uint16_t)(*p - ((*p >> 2) & 0x39E7));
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
static void g2_smoke(uint16_t* out, int wx0, int wy0) {
  for (int b = 0; b < MAXB; b++) {
    if (!bused(b) || bsite(b) || !fire_at(b)) continue;
    int x, y;
    g2_chimney(b, &x, &y);
    if (y - 44 >= wy0 + GC_STRIP_H || y + 8 <= wy0 || x + 24 < wx0 || x - 8 >= wx0 + GC_W) continue;
    for (int k = 0; k < 4; k++) {
      int t = (int)((g2_ta / 60 + (uint32_t)(k * 15 + b * 7)) % 60), sx = x - 4 + t / 5 + ((t / 7) & 1), sy = y - 4 - t / 2;
      if (t > 50 && (t & 1)) continue;
      g2_blit(out, wx0, wy0, sx, sy, G2_SMOKE0 + (t < 14 ? 0 : (t < 36 ? 1 : 2)), 0, 0, 0, 0, t);
    }
  }
}

// ---------------------------------------------------------------- what changed
static void g2_mix(uint32_t* sig, int camy, int y0, int y1, uint32_t v) {      // v belongs to the world rows y0 .. y1 - 1
  int a = y0 - camy, b = y1 - 1 - camy;
  if (b < 0 || a >= 13 * GC_STRIP_H) return;
  a = a < 0 ? 0 : a / GC_STRIP_H;
  b = b >= 13 * GC_STRIP_H ? 12 : b / GC_STRIP_H;
  for (int k = a; k <= b; k++) sig[k] = (sig[k] ^ v) * 16777619u;
}
static inline uint32_t g2_pack(int a, int b, int c) { return (uint32_t)a ^ ((uint32_t)b << 10) ^ ((uint32_t)c << 20); }

// Hashes everything the map draws, strip by strip. Kept in step with gfx2_map: whatever can change there is mixed in here.
static void g2_signature(uint32_t* sig, const G2Shaman* sh, int camx, int camy) {
  int w = world_weather(), night = s_dim && !s_flash, snowy = world_temp10() < 10 && (g_world.climate == CL_NORTHERN || w == GQ_W_SNOW);
  uint32_t all = g2_pack(camx, camy, w) ^ (uint32_t)(s_dim | (snowy << 1) | ((s_flash > 0) << 2) | ((world_temp10() < 20) << 3) | (g_world.climate << 4) | (s_wet << 8));
  for (int k = 0; k < 13; k++) sig[k] = 2166136261u ^ all ^ (uint32_t)g_world.start_x ^ G.s.seed;
  int tx0 = (camx >> 4) - 2, tx1 = ((camx + GC_W) >> 4) + 2, ty0 = (camy >> 4) - 2, ty1 = ((camy + 13 * GC_STRIP_H) >> 4) + 2;
  if (tx0 < 0) tx0 = 0;
  if (tx1 > WM - 1) tx1 = WM - 1;
  if (ty0 < 0) ty0 = 0;
  if (ty1 > WM - 1) ty1 = WM - 1;
  for (int ty = ty0; ty <= ty1; ty++) {          // the land, row of tiles by row of tiles
    uint32_t h = (uint32_t)ty;
    int water = 0, py = ty * GC_TILE;
    for (int tx = tx0; tx <= tx1; tx++) {
      uint8_t m = g_map[ty * WM + tx];
      h = (h ^ (uint32_t)(m | (world_ramp(tx, ty) << 8))) * 16777619u;
      if (MT_H(m) <= 1) {
        water = 1;
        if (MT_OBJ(m) == OB_BUSH) g2_mix(sig, camy, py - 2, py + GC_TILE, g2_pack(tx, (int)(g2_ta / 700 + (uint32_t)tx) & 1, 1));      // fish
      }
    }
    g2_mix(sig, camy, py - 24, py + 40, h);
    if (water) g2_mix(sig, camy, py - 12, py + 28, (uint32_t)g2_wph << 8);
  }
  for (int k = 0; k < SAP_N; k++) if (s_sap[k] != 0xFFFF) g2_mix(sig, camy, sap_y(s_sap[k]) * GC_TILE - 8, sap_y(s_sap[k]) * GC_TILE + 20, s_sap[k]);
  int mb = mon_b();
  for (int b = 0; b < MAXB; b++) {
    if (!bused(b)) continue;
    int bw_, bh_, tp = btype(b), px = B[b].x * GC_TILE, py = B[b].y * GC_TILE;
    bdims(b, &bw_, &bh_);
    if (px - 24 >= camx + GC_W || px + bw_ * GC_TILE + 24 <= camx) continue;
    uint32_t v = (uint32_t)B[b].tp | ((uint32_t)B[b].st << 8) | ((uint32_t)B[b].x << 16) | ((uint32_t)B[b].y << 24);
    g2_mix(sig, camy, py - 44, py + bh_ * GC_TILE + 24, v ^ ((uint32_t)fire_at(b) << 7));
    if (bsite(b)) continue;
    if (tp == B_FIELD) g2_mix(sig, camy, py - 8, py + bh_ * GC_TILE + 4, (uint32_t)g2_wind() & 7);
    if (tp == B_PEN) {
      int n = g2_herd(b, bw_, bh_);
      for (int k = 0; k < n; k++) {
        int ax, ay, fr, flip;
        g2_animal(b, k, bw_, bh_, &ax, &ay, &fr, &flip);
        g2_mix(sig, camy, ay - 4, ay + 16, g2_pack(ax, ay, fr * 2 + flip));
      }
    }
    if (tp == B_SHRINE && night) g2_mix(sig, camy, py + bh_ * GC_TILE - 44, py + bh_ * GC_TILE + 24, g2_fph);
    if (fire_at(b)) { int x, y; g2_chimney(b, &x, &y); g2_mix(sig, camy, y - 42, y + 6, g2_ta / A_STEP); }
  }
  if (mb >= 0 && B[mb].st >= 5 && s_phase <= PH_WORSHIP) g2_mix(sig, camy, B[mb].y * GC_TILE - 20, B[mb].y * GC_TILE + 46, g2_ta / A_STEP);
  for (int i = 0; i < MAXV; i++) {
    if (!used(i) || (vact(i) == A_SLEEP && s_home[i] < MAXB)) continue;
    if (g2_vx[i] + 26 < camx || g2_vx[i] - 8 > camx + GC_W) continue;
    G2Pose o = g2_pose(i);
    uint32_t h = g2_pack(o.x, o.y, o.fr) ^ ((uint32_t)V[i].fl << 24) ^ ((uint32_t)V[i].ra << 12);
    h = (h ^ (uint32_t)((o.bob + 4) | (o.lift << 4) | ((o.tool + 1) << 8) | ((o.icon + 1) << 12) | (sick(i) << 17) | (i << 18))) * 16777619u;
    g2_mix(sig, camy, o.y - 14, o.y + 17, h);
  }
  uint32_t v = g2_pack(sh->x, sh->y, sh->dir) ^ (uint32_t)((sh->sleeping << 24) | (sh->raise << 25) | (sh->robe << 26));
  if (sh->sleeping) {
    v ^= (uint32_t)(((g2_ta / A_STEP) % 3) << 4) ^ (uint32_t)(((g2_ta / 640) & 1) << 7);
    if (night) g2_mix(sig, camy, sh->y - 40, sh->y + 56, g2_fph);          // the campfire lights the ground round him
  } else if (sh->moving) v ^= (uint32_t)(((g2_ta / A_STEP) & 1) << 30);
  g2_mix(sig, camy, sh->y - 20, sh->y + 24, v);
  if (sh->cast >= 0 || sh->praying) {
    int cy = sh->cast >= 0 ? sh->wty * GC_TILE + 6 : sh->y - 10;
    g2_mix(sig, camy, cy - 12, cy + 12, g2_pack(sh->wtx, cy, (int)(g2_ta / A_STEP)));
  }
  for (int k = 0, n = shadows_wanted(s_dim); k < n; k++)
    if (s_cs[k][0] + 60 > camx && s_cs[k][0] - 60 < camx + GC_W) g2_mix(sig, camy, s_cs[k][1] - 27, s_cs[k][1] + 31, g2_pack(s_cs[k][0], s_cs[k][1], k));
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
  g2_serial = (uint8_t)((g2_serial + 1) % 170);
  uint32_t acc = g2_acc + dt;
  if (acc < REFRESH_MS) { g2_acc = (uint8_t)acc; return; }
  g2_acc = 0;
  g2_ta = g2_time / A_STEP * A_STEP;
  g2_wph = (uint16_t)(g2_time / W_STEP);
  g2_fph = (uint16_t)(g2_time / F_STEP);
  g2_glide((int)(acc / 32) + 1);
  uint32_t sig[13];
  g2_signature(sig, sh, camx, camy);
  for (int k = 0; k < 13; k++)
    if (sig[k] != g2_sig[k]) { g2_sig[k] = sig[k]; g_dirty |= 1u << (k + 1); }
}

// ---------------------------------------------------------------- the map strip
void gfx2_map(uint16_t* out, int wx0, int wy0, int s, const G2Shaman* sh) {
  if (s <= g2_last_strip) g2_serial = (uint8_t)((g2_serial + 1) % 170);      // a new pass: the terrain must not reuse rows of the last one
  g2_last_strip = (uint8_t)s;
  g2_night = s_dim ? 1 : 0;
  g2_snowy = (uint8_t)(world_temp10() < 10 && (g_world.climate == CL_NORTHERN || world_weather() == GQ_W_SNOW));
  g2_yards();
  g2_ms = (uint32_t)g2_wph * W_STEP + g2_serial;            // the terrain animates its water from this; the low part only tells passes apart
  g2_terrain(out, wx0, wy0);
  weather_ground(out, wx0, wy0);
  int tx0 = (wx0 >> 4) - 2, tx1 = ((wx0 + GC_W) >> 4) + 1;
  if (tx0 < 0) tx0 = 0;
  if (tx1 > WM - 1) tx1 = WM - 1;
  // flat things: soil, building sites, ramps, piers
  for (int b = 0; b < MAXB; b++) {
    if (!bused(b)) continue;
    int w, h, px = B[b].x * GC_TILE, py = B[b].y * GC_TILE, tp = btype(b), var = bvar(b);
    bdims(b, &w, &h);
    if (py - 4 >= wy0 + GC_STRIP_H || py + h * GC_TILE + 4 <= wy0) continue;
    if (tp == B_FIELD && !bsite(b)) g2_soil(out, wx0, wy0, b, w, h);
    else if (tp == B_FISH && !bsite(b)) { int hx, hy, qx, qy; g2_fish_at(var, &hx, &hy, &qx, &qy); g2_spr(out, wx0, wy0, px + qx, py + qy, G2_PIER0 + (var & 1)); }
    if (bsite(b)) {
      int stage = B[b].st * 3 / need_min(tp);
      for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (tp != B_FISH || ((var & 1) ? j : i) != ((var & 2) ? 0 : 1)) g2_spr(out, wx0, wy0, px + i * GC_TILE, py + j * GC_TILE, G2_SITE0 + (stage > 2 ? 2 : stage));
    }
  }
  for (int ty = (wy0 >> 4) - 1; ty <= ((wy0 + GC_STRIP_H) >> 4) + 1; ty++)
    for (int tx = tx0; tx <= tx1; tx++) {
      if (ty < 0 || ty >= WM) continue;
      uint8_t m = g_map[ty * WM + tx];
      int o = MT_OBJ(m), h = MT_H(m);
      if (o == OB_BUSH && h <= 1) g2_spr(out, wx0, wy0, tx * GC_TILE, ty * GC_TILE, G2_FISH0 + (int)((g2_ta / 700 + (uint32_t)tx) & 1));
      if (o == OB_NONE && MT_SOIL(m) == SOIL_FERTILE && !(m & MT_SNOW) && h >= 3) {                 // flowers on the fertile ground
        uint32_t hs = g2_hash(tx, ty);
        static const uint16_t FL[4][2] = {{0xFFFF, 0xFE6A}, {0xFE6A, 0xDC48}, {0xF45A, 0xFFDF}, {0xAD1F, 0xFFFF}};
        if ((hs & 3) == 0)
          for (int k = 0; k < 5; k++) {
            int x = tx * GC_TILE + (int)((hs >> (k * 4 + 2)) & 15) - wx0, y = ty * GC_TILE + (int)((hs >> (k * 3 + 9)) & 15) - wy0, f = (int)((hs >> 28) & 3);
            if (x >= 0 && x < GC_W - 1 && y >= 0 && y < GC_STRIP_H) { out[y * GC_W + x] = FL[f][0]; out[y * GC_W + x + 1] = FL[f][1]; if (y + 1 < GC_STRIP_H) out[(y + 1) * GC_W + x] = g2_ramp(M_G3, 1); }
          }
      }
      for (int e = 0; e < 4; e++) {                // stairs lie over the edge they lead down (see stairs_at)
        if (!stairs_at(tx, ty, e)) continue;
        int px = tx * GC_TILE, py = ty * GC_TILE;
        if (e == 2) g2_spr(out, wx0, wy0, px, py + GC_TILE, G2_STAIRS_S);
        else if (e == 0) g2_spr(out, wx0, wy0, px, py, G2_STAIRS_N);
        else if (e == 1) g2_spr(out, wx0, wy0, px + GC_TILE, py, G2_STAIRS_E);       // on the lower tile, the top step at the edge
        else { G2Spr q = g2_info(G2_STAIRS_E); g2_blit(out, wx0, wy0, px - q.ox - q.w * 2, py, G2_STAIRS_E, 1, 0, 0); }      // mirrored about the edge
      }
    }
  // standing things, from the back row to the front row: everything on a row stands before everything behind it
  int sr = (sh->y + 8) >> 4;
  for (int row = (wy0 >> 4) - 1; row <= (wy0 >> 4) + 5; row++) {
    if (row < 0 || row >= WM) continue;
    for (int b = 0; b < MAXB; b++) {
      if (!bused(b)) continue;
      int w, h, tp = btype(b);
      bdims(b, &w, &h);
      if (row < B[b].y || row >= B[b].y + h) continue;
      if ((tp == B_FIELD || tp == B_ORCHARD) && !bsite(b)) g2_crops(out, wx0, wy0, b, w, row);
      else if (tp == B_PEN && !bsite(b)) g2_pen_back(out, wx0, wy0, b, w, h, row);
      else if (row == B[b].y + h - 1) g2_building(out, wx0, wy0, b);
    }
    for (int k = 0; k < SAP_N; k++) if (s_sap[k] != 0xFFFF && sap_y(s_sap[k]) == row) g2_spr(out, wx0, wy0, sap_x(s_sap[k]) * GC_TILE, row * GC_TILE, sap_kind(s_sap[k]) ? G2_SAPLING : G2_STUMP);
    for (int tx = tx0; tx <= tx1; tx++) {
      uint8_t m = g_map[row * WM + tx];
      int o = MT_OBJ(m), h = MT_H(m);
      if (!o || (o == OB_BUSH && h <= 1)) continue;
      uint32_t hs = g2_hash(tx, row);
      int x = tx * GC_TILE + (int)(hs & 3) - 1, y = row * GC_TILE - (int)((hs >> 2) & 1), k = (int)((hs >> 4) % 3), cl = g_world.climate;
      if (o == OB_TREE) g2_spr(out, wx0, wy0, x, y, (cl == CL_TEMPERATE ? G2_TREE0 : (cl == CL_SAVANNA ? G2_SAVT0 : (cl == CL_NORTHERN ? (((m & MT_SNOW) || g2_snowy) ? G2_PINES0 : G2_PINE0) : (k == 2 && h > 2 ? G2_TREE0 - 2 : G2_PALM0)))) + k);
      else if (o == OB_BUSH) g2_spr(out, wx0, wy0, x, y, G2_BUSH0 + cl);
      else g2_spr(out, wx0, wy0, x, y, (m & MT_SNOW) ? G2_ROCK2 : ((hs >> 7) % 4 == 0 ? G2_ROCK1 : G2_ROCK0));
    }
    for (int i = 0; i < MAXV; i++) if (used(i) && ((g2_vy[i] + 8) >> 4) == row && !(vact(i) == A_SLEEP && s_home[i] < MAXB)) g2_villager(out, wx0, wy0, i);
    if (sr == row) {
      if (sh->sleeping) g2_spr(out, wx0, wy0, sh->x - 18, sh->y - 1, G2_FIRE0 + (int)((g2_ta / A_STEP) % 3));
      g2_shaman(out, wx0, wy0, sh);
    }
    for (int b = 0; b < MAXB; b++)                 // the near rail of a pen
      if (bdone(b, B_PEN)) { int w, h; bdims(b, &w, &h); if (row == B[b].y + h - 1) for (int i = 0; i < w; i++) g2_spr(out, wx0, wy0, B[b].x * GC_TILE + i * GC_TILE, row * GC_TILE + 8, G2_FENCEH); }
  }
  g2_smoke(out, wx0, wy0);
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
  if (g2_night && !s_flash) { g2_ms = (uint32_t)g2_fph * 110; g2_night_pass(out, wx0, wy0, sh); }      // the lamps flicker with g2_ms
  else if (!g2_night) g2_clouds(out, wx0, wy0);
  if (w == GQ_W_SNOW) g2_snowfall(out, wx0, s * GC_STRIP_H);
  weather_sky(out, wx0, wy0, s);
}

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
  g2_monument(out, 0, y0, x, y, stage, type);
  g2_snowy = snow;
}

void gfx2_top(uint16_t* out, const G2Top* t) {
  for (int i = 0; i < GC_STRIP_PIXELS; i++) out[i] = 0;
  int x = 1;
  for (int k = 0; k < 2; k++) {
    g2_spr(out, 0, 0, x, 0, G2_ICON0 + t->icon[k]);
    x = g2_text(out, x + 17, t->num[k], 0, 0xFFFF) + 6;
  }
  static const uint8_t W[7] = {0, 1, 2, 3, 1, 4, 1};
  int id = (t->wx == GQ_W_CLEAR && t->night) ? 5 : (t->wx >= 0 && t->wx < 7 ? W[t->wx] : 1);
  int cx = GC_W - 2 - g2_text(0, 0, t->clock, 0, 0), w = 17 + g2_text(0, 0, t->temp, 0, 0);
  int gap = cx - x - w, tx = cx - w - (gap > 24 ? 14 : gap / 2);
  g2_spr(out, 0, 0, tx, 0, G2_WX0 + id);
  g2_text(out, tx + 17, t->temp, 0, 0xFFFF);
  g2_text(out, cx, t->clock, 0, 0xFFFF);
}

void gfx2_band(uint16_t* out, const char* s) {
  for (int i = 0; i < GC_STRIP_PIXELS; i++) out[i] = 0;
  int w = g2_text(0, 0, s, 0, 0), mid = w > GC_W - 4;
  if (mid) w = g2_text(0, 0, s, 1, 0);
  g2_text(out, (GC_W - w) / 2, s, mid, 0xFFFF);
}
