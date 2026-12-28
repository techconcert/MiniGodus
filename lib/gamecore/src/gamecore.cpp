// MiniGodus game core: public API dispatch, drawing primitives, test and info scenes.
// The MiniGodus scene itself is in godus.cpp.
// Rules for the core: no heap, no libc, no floating point (keeps it small and
// identical on the ESP8266 and in the WebAssembly preview).
#define GC_ASSETS_DEFINE 1   // this file owns the tile, sprite, item and font tables (assets_gen.h)
#include "gc_internal.h"
#include "world.h"

#if GQ_TEST_SCENE      // the flat tile map of the display test only; the world scene uses g_map (world.cpp)
uint8_t  g_ground[GC_ROWS][GC_COLS];
uint8_t  g_obj[GC_ROWS][GC_COLS];
#endif
#if GQ_TEST_SCENE
uint16_t g_pal[16];     // the display test's tiles and hero
#endif
uint16_t g_ui[16];      // text of the safe mode screen and the test scene
uint32_t g_dirty;
char     g_status[4][32];
int      g_hour, g_min, g_clock_valid;

static int      g_swap;
static int      g_scene;
static uint32_t g_rng = 1;

#if GQ_TEST_SCENE
// test scene state
struct TestHero { int16_t x, y; uint8_t dir, step, moved; };
static TestHero g_th;
static uint32_t g_move_acc;
static int      g_wp;
static uint8_t  g_water_frame;
static uint32_t g_water_acc;
static int      g_status_cur;   // 0..4 (4 = fps line)
static uint32_t g_status_acc;
static int      g_fps_x10;
#endif

// ------------------------------------------------------------------ utils
uint32_t gc_rnd() {
  g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5;
  return g_rng;
}

uint32_t gc_rng_get(void) { return g_rng; }
void gc_rng_set(uint32_t state) { g_rng = state ? state : 0x1234567u; }
int gc_scene_id(void) { return g_scene; }

void mark_rows(int y, int h) {
  if (h <= 0) return;
  if (y < 0) { h += y; y = 0; }
  if (h <= 0 || y >= GC_H) return;
  int a = y / GC_STRIP_H, b = (y + h - 1) / GC_STRIP_H;
  if (b > GC_ROWS - 1) b = GC_ROWS - 1;
  for (int s = a; s <= b; s++) g_dirty |= (1u << s);
}

void str_copy(char* dst, const char* src, int cap) {
  int i = 0;
  if (src) for (; src[i] && i < cap - 1; i++) dst[i] = src[i];
  dst[i] = 0;
}

int str_len(const char* s) { int n = 0; while (s[n]) n++; return n; }

#if GQ_TEST_SCENE
static void fmt2(char* p, int v) { p[0] = (char)('0' + (v / 10) % 10); p[1] = (char)('0' + v % 10); }
#endif

static int g_depth;                       // 0..100

// y = x + (x*x - x) * depth, on a 0..1023 scale. depth 0 = unchanged.
static inline int curve(int v, int maxv) {
  int x = v * 1023 / maxv;
  int y = x + ((x * x / 1023 - x) * g_depth) / 100;
  return y * maxv / 1023;
}

static uint16_t make_colour(uint16_t c) {
  int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  return (uint16_t)((curve(r, 31) << 11) | (curve(g, 63) << 5) | curve(b, 31));
}

// Colour depth. The text colours of the safe mode screen and the test scene get the curve through their palette; the game picture is painted in
// its own colours and gets the curve pixel by pixel. The three small tables give the bits of the finished pixel, already in the byte order of the
// display, so that curve and byte swap are one pass over the strip.
static uint16_t s_cr[32], s_cg[64], s_cb[32];

static inline uint16_t swapped(uint32_t c) { return (uint16_t)(g_swap ? (c << 8) | (c >> 8) : c); }

void build_palettes(void) {
  for (int i = 0; i < 16; i++) {
    g_ui[i] = make_colour(GC_RD16(&GC_PALETTE[i]));
#if GQ_TEST_SCENE
    g_pal[i] = g_ui[i];
#endif
  }
  g_ui[0] = 0;
#if GQ_TEST_SCENE
  g_pal[0] = 0;
#endif
  for (int i = 0; i < 32; i++) { int v = curve(i, 31); s_cr[i] = swapped((uint32_t)v << 11); s_cb[i] = swapped((uint32_t)v); }
  for (int i = 0; i < 64; i++) s_cg[i] = swapped((uint32_t)curve(i, 63) << 5);
}

// The last pass over a strip: colour depth (deep: the game picture) and byte swap.
static inline uint16_t deepen(uint32_t c) { return (uint16_t)(s_cr[c >> 11] | s_cg[(c >> 5) & 63] | s_cb[c & 31]); }
GC_HOT static void finish_strip(uint16_t* out, int deep) {
  if (deep && g_depth)
    for (int i = 0; i < GC_STRIP_PIXELS; i += 2) { uint32_t a = out[i], b = out[i + 1]; out[i] = deepen(a); out[i + 1] = deepen(b); }
  else if (g_swap)
    for (int i = 0; i < GC_STRIP_PIXELS; i++) out[i] = swapped(out[i]);
}

extern "C" void gc_set_depth(int percent) {
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  if (percent == g_depth) return;
  g_depth = percent;
  build_palettes();
  gc_mark_all_dirty();
}

// --------------------------------------------------------------- drawing
#if GQ_TEST_SCENE
void blit_tile(uint16_t* out, int x, gc_cell tile, int transparent) {
  for (int r = 0; r < 16; r++) {
    uint16_t* dst = out + r * GC_W + x;
    const uint8_t* src = GC_ROWTAB[GC_RD16(&tile[r])];
    for (int b = 0; b < 8; b++) {
      uint8_t v = GC_RD8(src + b);
      uint8_t p0 = v >> 4, p1 = v & 15;
      if (!transparent || p0) dst[0] = g_pal[p0];
      if (!transparent || p1) dst[1] = g_pal[p1];
      dst += 2;
    }
  }
}

void blit_sprite(uint16_t* out, int y0, int sx, int sy, gc_cell cell, int flip, const uint8_t* remap, const uint16_t* pal) {
  for (int r = 0; r < 16; r++) {
    int py = sy + r - y0;
    if (py < 0 || py >= GC_STRIP_H) continue;
    const uint8_t* src = GC_ROWTAB[GC_RD16(&cell[r])];
    for (int c = 0; c < 16; c++) {
      int px = sx + (flip ? 15 - c : c);
      if (px < 0 || px >= GC_W) continue;
      uint8_t v = GC_RD8(src + (c >> 1));
      uint8_t p = (c & 1) ? (v & 15) : (v >> 4);
      if (!p) continue;
      if (remap) p = remap[p];
      out[py * GC_W + px] = pal[p];
    }
  }
}

#endif  // GQ_TEST_SCENE

void fill_rect(uint16_t* out, int y0, int x, int y, int w, int h, uint16_t c) {
  int ya = y - y0, yb = ya + h;
  if (ya < 0) ya = 0;
  if (yb > GC_STRIP_H) yb = GC_STRIP_H;
  int xa = x < 0 ? 0 : x, xb = x + w > GC_W ? GC_W : x + w;
  for (int yy = ya; yy < yb; yy++)
    for (int xx = xa; xx < xb; xx++) out[yy * GC_W + xx] = c;
}

static void draw_char(uint16_t* out, int y0, int x, int y, char ch, uint16_t c, int scale) {
  if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
  if (ch < GC_FONT_FIRST || ch > GC_FONT_LAST) ch = '?';
  const uint8_t* g = GC_FONT[ch - GC_FONT_FIRST];
  for (int gy = 0; gy < 7; gy++) {
    int yy = y + gy * scale;
    if (yy + scale <= y0 || yy >= y0 + GC_STRIP_H) continue;
    uint8_t bits = GC_RD8(g + gy);
    if (!bits) continue;
    for (int gx = 0; gx < 5; gx++)
      if (bits & (0x10 >> gx))
        fill_rect(out, y0, x + gx * scale, yy, scale, scale, c);
  }
}

void draw_text_n(uint16_t* out, int y0, int x, int y, const char* s, int n, uint16_t c, int scale) {
  if (y + 7 * scale <= y0 || y >= y0 + GC_STRIP_H) return;
  for (int i = 0; s[i] && i < n; i++) draw_char(out, y0, x + i * 6 * scale, y, s[i], c, scale);
}

void draw_text(uint16_t* out, int y0, int x, int y, const char* s, uint16_t c, int scale, int shadow) {
  if (y + 8 * scale <= y0 || y >= y0 + GC_STRIP_H) return;
  for (int i = 0; s[i]; i++) {
    int cx = x + i * 6 * scale;
    if (shadow) draw_char(out, y0, cx + scale, y + scale, s[i], 0x0000, scale);
    draw_char(out, y0, cx, y, s[i], c, scale);
  }
}

#if GQ_TEST_SCENE
void render_ground_row(uint16_t* out, int s, uint8_t water_frame) {
  for (int tx = 0; tx < GC_COLS; tx++) {
    uint8_t g = g_ground[s][tx];
    if (g == T_WATER && water_frame) g = T_WATER2;
    blit_tile(out, tx * GC_TILE, GC_TILES(g), 0);
    uint8_t o = g_obj[s][tx];
    if (o != T_NONE) blit_tile(out, tx * GC_TILE, GC_TILES(o), 1);
  }
}
#endif

// ------------------------------------------------------------ test scene
#if GQ_TEST_SCENE
static void build_test_map() {
  for (int y = 0; y < GC_ROWS; y++)
    for (int x = 0; x < GC_COLS; x++) {
      uint32_t r = gc_rnd() % 10;
      g_ground[y][x] = r < 6 ? T_GRASS : (r < 9 ? T_TUFT : T_FLOWER);
      g_obj[y][x] = T_NONE;
    }
  for (int i = 2; i <= 12; i++) {
    g_ground[2][i] = g_ground[12][i] = T_PATH;
    g_ground[i][2] = g_ground[i][12] = T_PATH;
  }
  for (int y = 6; y <= 8; y++)
    for (int x = 6; x <= 8; x++) g_ground[y][x] = T_WATER;
  static const uint8_t trees[][2] = {
    {1, 4}, {1, 7}, {1, 10}, {13, 1}, {13, 4}, {13, 9}, {13, 13},
    {4, 0}, {8, 0}, {11, 14}, {5, 14}, {4, 4}, {10, 10}, {4, 10}
  };
  for (unsigned i = 0; i < sizeof(trees) / sizeof(trees[0]); i++)
    g_obj[trees[i][0]][trees[i][1]] = T_TREE;
  g_obj[10][4] = T_ROCK;
  g_obj[5][9] = T_ROCK;
  g_obj[9][13] = T_ROCK;
}

static const int16_t WAYPOINTS[][2] = {
  {2 * 16, 2 * 16}, {12 * 16, 2 * 16}, {12 * 16, 12 * 16}, {2 * 16, 12 * 16}
};
#define WP_COUNT 4

static void test_init() {
  build_test_map();
  g_th.x = WAYPOINTS[0][0];
  g_th.y = WAYPOINTS[0][1];
  g_th.dir = DIR_RIGHT;
  g_th.step = g_th.moved = 0;
  g_wp = 1;
  g_move_acc = g_water_acc = 0;
  g_water_frame = 0;
}

static void test_tick(uint32_t dt_ms) {
  g_move_acc += dt_ms;
  while (g_move_acc >= 25) {
    g_move_acc -= 25;
    int tx = WAYPOINTS[g_wp][0], ty = WAYPOINTS[g_wp][1];
    if (g_th.x == tx && g_th.y == ty) { g_wp = (g_wp + 1) % WP_COUNT; continue; }
    int dx = tx > g_th.x ? 1 : (tx < g_th.x ? -1 : 0);
    int dy = ty > g_th.y ? 1 : (ty < g_th.y ? -1 : 0);
    mark_rows(g_th.y, 16);
    if (dx) { g_th.x += dx; g_th.dir = dx > 0 ? DIR_RIGHT : DIR_LEFT; }
    else if (dy) { g_th.y += dy; g_th.dir = dy > 0 ? DIR_DOWN : DIR_UP; }
    if (++g_th.moved >= 6) { g_th.moved = 0; g_th.step = (g_th.step + 1) & 3; }
    mark_rows(g_th.y, 16);
  }
  g_water_acc += dt_ms;
  if (g_water_acc >= 600) {
    g_water_acc -= 600;
    g_water_frame ^= 1;
    for (int y = 0; y < GC_ROWS; y++)
      for (int x = 0; x < GC_COLS; x++)
        if (g_ground[y][x] == T_WATER) { g_dirty |= 1u << y; break; }
  }
  g_status_acc += dt_ms;
  if (g_status_acc >= 3000) {
    g_status_acc -= 3000;
    for (int i = 0; i < 5; i++) {
      g_status_cur = (g_status_cur + 1) % 5;
      if (g_status_cur == 4 || g_status[g_status_cur][0]) break;
    }
    g_dirty |= 1u << (GC_ROWS - 1);
  }
}

static void draw_test_top(uint16_t* out, int y0) {
  // Colour-order check: these three bars must read RED, GREEN, BLUE on the clock.
  fill_rect(out, y0, 0, 0, 30, 16, 0xF800);
  fill_rect(out, y0, 30, 0, 30, 16, 0x07E0);
  fill_rect(out, y0, 60, 0, 30, 16, 0x001F);
  draw_text(out, y0, 12, 4, "R", 0xFFFF, 1, 0);
  draw_text(out, y0, 42, 4, "G", 0x0000, 1, 0);
  draw_text(out, y0, 72, 4, "B", 0xFFFF, 1, 0);
  char t[6] = {'-', '-', ':', '-', '-', 0};
  if (g_clock_valid) { fmt2(t, g_hour); fmt2(t + 3, g_min); }
  draw_text(out, y0, GC_W - 5 * 12 - 4, 1, t, 0xFFFF, 2, 1);
}

static void draw_test_bottom(uint16_t* out, int y0) {
  fill_rect(out, y0, 0, y0, GC_W, 16, g_ui[P_OUTLINE]);
  char buf[32];
  if (g_status_cur == 4) {
    int f = g_fps_x10, n = 4, whole = f / 10;
    buf[0] = 'F'; buf[1] = 'P'; buf[2] = 'S'; buf[3] = ' ';
    if (whole >= 100) buf[n++] = (char)('0' + (whole / 100) % 10);
    if (whole >= 10) buf[n++] = (char)('0' + (whole / 10) % 10);
    buf[n++] = (char)('0' + whole % 10);
    buf[n++] = '.';
    buf[n++] = (char)('0' + f % 10);
    buf[n] = 0;
  } else {
    str_copy(buf, g_status[g_status_cur], 32);
  }
  int x = (GC_W - str_len(buf) * 12) / 2;
  if (x < 2) x = 2;
  draw_text(out, y0, x, y0 + 1, buf, g_ui[P_WHITE], 2, 0);
}

static void test_render(int s, uint16_t* out) {
  int y0 = s * GC_STRIP_H;
  render_ground_row(out, s, g_water_frame);
  if (g_th.y < y0 + GC_STRIP_H && g_th.y + 16 > y0) {
    static const uint8_t cycle[4] = {0, 1, 0, 2};
    int row = g_th.dir == DIR_RIGHT ? (int)DIR_LEFT : (int)g_th.dir;
    blit_sprite(out, y0, g_th.x, g_th.y, GC_CHARS(HERO_CELL_BASE[row] + cycle[g_th.step]), g_th.dir == DIR_RIGHT, 0, g_pal);
  }
  if (s == 0) draw_test_top(out, y0);
  if (s == GC_ROWS - 1) draw_test_bottom(out, y0);
}

#endif  // GQ_TEST_SCENE

// ------------------------------------------------------------ info scene
static void info_render(int s, uint16_t* out) {
  int y0 = s * GC_STRIP_H;
  fill_rect(out, y0, 0, y0, GC_W, GC_STRIP_H, g_ui[P_OUTLINE]);
  const char* t = 0;
  uint16_t c = g_ui[P_WHITE];
  if (s == 1) { t = "SAFE MODE"; c = 0xFB20; }
  else if (s >= 4 && s <= 10 && !(s & 1)) t = g_status[(s - 4) / 2];
  else if (s == 13) { t = "GAME PAUSED"; c = g_ui[P_GREY]; }
  if (!t) return;
  int x = (GC_W - str_len(t) * 12) / 2;
  if (x < 2) x = 2;
  draw_text(out, y0, x, y0 + 1, t, c, 2, 0);
}

// ------------------------------------------------------------------- API
extern "C" void gc_init(int scene, uint32_t seed, int swap_bytes) {
  g_scene = scene;
  g_swap = swap_bytes;
  g_rng = seed ? seed : 0x1234567u;
  build_palettes();
  if (scene == GC_SCENE_VILLAGE) G.card_period = 10;
#if GQ_TEST_SCENE
  g_status_cur = 0;
  g_status_acc = 0;
#endif
  if (scene == GC_SCENE_VILLAGE) world_init(seed);
#if GQ_TEST_SCENE
  else if (scene == GC_SCENE_TEST) test_init();
#endif
  gc_mark_all_dirty();
}

extern "C" void gc_tick(uint32_t dt_ms) {
  if (dt_ms > 250) dt_ms = 250;  // after a stall don't teleport
  if (g_scene == GC_SCENE_INFO) return;
  if (g_scene == GC_SCENE_VILLAGE) world_tick(dt_ms);
#if GQ_TEST_SCENE
  else if (g_scene == GC_SCENE_TEST) test_tick(dt_ms);
#endif
}

extern "C" void gc_set_clock(int hour, int minute, int valid) {
  if (hour < 0 || hour > 23 || minute < 0 || minute > 59) valid = 0;
  if (hour != g_hour || minute != g_min || valid != g_clock_valid) {
    g_hour = hour; g_min = minute; g_clock_valid = valid;
    g_dirty |= 1u;
    if (g_scene == GC_SCENE_VILLAGE) world_clock_changed();
  }
}

extern "C" void gc_set_status(int line, const char* text) {
  if (line < 0 || line > 3) return;
  int same = 1;
  for (int i = 0; i < 32; i++) {
    char a = g_status[line][i], b = text ? text[i] : 0;
    if (a != b) { same = 0; break; }
    if (!a) break;
  }
  if (same) return;
  str_copy(g_status[line], text, 32);
  if (g_scene == GC_SCENE_INFO) g_dirty |= 1u << (4 + line * 2);
  else if (g_scene == GC_SCENE_VILLAGE) world_status_changed();
#if GQ_TEST_SCENE
  else if (g_status_cur == line) g_dirty |= 1u << (GC_ROWS - 1);
#endif
}

extern "C" void gc_set_fps(int fps_x10) {
#if GQ_TEST_SCENE
  if (fps_x10 != g_fps_x10) {
    g_fps_x10 = fps_x10;
    if (g_scene == GC_SCENE_TEST && g_status_cur == 4) g_dirty |= 1u << (GC_ROWS - 1);
  }
#else
  (void)fps_x10;
#endif
}

extern "C" uint32_t gc_dirty_mask(void) { return g_dirty; }
extern "C" void gc_clear_dirty(void) { g_dirty = 0; }
extern "C" void gc_mark_all_dirty(void) { g_dirty = (1u << GC_ROWS) - 1; }

extern "C" void gc_render_strip(int s, uint16_t* out) {
  if (s < 0 || s >= GC_ROWS) return;
  if (g_scene == GC_SCENE_INFO) info_render(s, out);
  else if (g_scene == GC_SCENE_VILLAGE) world_render(s, out);
#if GQ_TEST_SCENE
  else if (g_scene == GC_SCENE_TEST) test_render(s, out);
#endif
  else info_render(s, out);
  finish_strip(out, g_scene == GC_SCENE_VILLAGE);
}
