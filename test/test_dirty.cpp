// The clock sends only the blocks marked dirty (gc_dirty_cols: 24 columns of a strip). This runs villages for some thousand ticks, keeps a persistent
// picture made only of the blocks that were marked, each run of them drawn with gc_render_part into a buffer filled with a poison colour, and compares
// it now and then with a full redraw of the map: they must be equal pixel for pixel (nothing moves unmarked, a part is the same as the whole, and no
// tearing between parts drawn at different times). With a still camera only a part of the map may be marked per tick.
//   DIRTY_VERBOSE=1  lists the strips that differ
#include "gq_test.h"
#include "../lib/gamecore/src/gq_types.h"

static uint16_t s_screen[GC_ROWS][GC_STRIP_PIXELS];

enum { COLS = GC_W / 24, POISON = 0x5AA5 };
// Columns a .. b - 1 (in blocks) of strip s, drawn into a poisoned buffer, copied into 'to' (a whole strip).
static void draw_part(int s, int a, int b, uint16_t* to) {
  for (int i = 0; i < GC_STRIP_PIXELS; i++) gqt::strip[i] = POISON;
  for (int i = GC_STRIP_PIXELS; i < GC_STRIP_PIXELS + 64; i++) gqt::strip[i] = 0xBEEF;
  gc_render_part(s, gqt::strip, a * 24, b * 24);
  for (int i = GC_STRIP_PIXELS; i < GC_STRIP_PIXELS + 64; i++) CHECK(gqt::strip[i] == 0xBEEF);
  for (int r = 0; r < GC_STRIP_H; r++) std::memcpy(to + r * GC_W + a * 24, gqt::strip + r * GC_W + a * 24, (size_t)(b - a) * 48);
}
static void draw_marked(void) {
  uint32_t mask = gc_dirty_mask(), todo[GC_ROWS];
  for (int s = 0; s < GC_ROWS; s++) { todo[s] = gc_dirty_cols(s); CHECK((todo[s] != 0) == ((mask >> s) & 1)); }
  for (int s = 0; s < GC_ROWS; s++)
    while (todo[s]) {                                   // in the order of the drawing loop of firmware/main.cpp
      int a = 0;
      while (!((todo[s] >> a) & 1)) a++;
      int b = a + 1;
      while ((todo[s] >> b) & 3) b++;
      uint32_t span = ((1u << (b - a)) - 1) << a, near = (((1u << (b - a + 4)) - 1) << a) >> 2;
      for (int k = s; k < GC_ROWS; k++) {
        uint32_t c = todo[k] & near, gap = span & ~c;
        if ((c & ~span) || (gap & (gap >> 1)) || !((c >> a) & (c >> (b - 1)) & 1)) break;
        draw_part(k, a, b, s_screen[k]);
        todo[k] &= ~span;
      }
    }
  gc_clear_dirty();
  CHECK(gc_dirty_mask() == 0);
}
// Any range of blocks, in any order, gives the pixels of the whole strip.
static uint32_t s_rng = 12345;
static void check_parts(void) {
  static uint16_t whole[GC_STRIP_PIXELS], part[GC_STRIP_PIXELS];
  for (int n = 0; n < 40; n++) {
    s_rng = s_rng * 1664525u + 1013904223u;
    int s = (int)((s_rng >> 8) % 15), a = (int)((s_rng >> 16) % COLS), b = a + 1 + (int)((s_rng >> 24) % (uint32_t)(COLS - a));
    gqt::render_strip_guarded(s); std::memcpy(whole, gqt::strip, sizeof whole);
    if (s > 1 && s < 14 && (n & 1)) draw_part(s - 1, a, b, part);       // the strip above first: its rows are reused
    std::memcpy(part, whole, sizeof whole);
    draw_part(s, a, b, part);
    CHECK(std::memcmp(part, whole, sizeof whole) == 0);
  }
}
// Number of map strips (1..13) of the persistent picture that differ from a redraw. The redraw is done twice, in screen order (the terrain
// carries its rows from strip to strip) and from the bottom up (every strip computed on its own): both must give the same pixels.
static long s_order;
static int stale_strips(void) {
  static uint16_t seq[GC_ROWS][GC_STRIP_PIXELS], alone[GC_ROWS][GC_STRIP_PIXELS];
  for (int s = 1; s <= 13; s++) { gqt::render_strip_guarded(s); std::memcpy(seq[s], gqt::strip, GC_STRIP_PIXELS * 2); }
  for (int s = 13; s >= 1; s--) { gqt::render_strip_guarded(s); std::memcpy(alone[s], gqt::strip, GC_STRIP_PIXELS * 2); }
  int bad = 0;
  for (int s = 1; s <= 13; s++) {
    int n = 0, first = -1;
    for (int i = 0; i < GC_STRIP_PIXELS; i++) {
      if (seq[s][i] != alone[s][i]) s_order++;
      if (s_screen[s][i] != seq[s][i]) { n++; if (first < 0) first = i; }
    }
    if (n) { bad++; if (std::getenv("DIRTY_VERBOSE")) std::printf("  strip %d: %d pixels differ, first at %d,%d\n", s, n, first % GC_W, first / GC_W); }
  }
  return bad;
}

struct Case { const char* name; uint32_t seed; int land, clim, minute, weather, temp, mon, ticks; };

int main() {
  static const Case C[] = {
    {"clear day", 11, 0, 0, 11 * 60, GQ_W_CLEAR, 214, -1, 2500},
    {"coast, cloudy", 5, 1, 3, 11 * 60, GQ_W_CLOUDY, 250, -1, 2000},
    {"night", 11, 0, 0, 23 * 60, GQ_W_CLEAR, 120, -1, 2000},
    {"snow", 41, 5, 2, 11 * 60, GQ_W_SNOW, -40, -1, 1200},
    {"snowy night", 41, 5, 2, 23 * 60, GQ_W_SNOW, -40, -1, 800},
    {"rain", 21, 2, 1, 11 * 60, GQ_W_RAIN, 140, -1, 800},
    {"night storm", 21, 2, 1, 23 * 60, GQ_W_STORM, 130, -1, 800},
    {"fog", 33, 4, 3, 11 * 60, GQ_W_FOG, 90, -1, 600},
    {"windy", 7, 3, 2, 11 * 60, GQ_W_WINDY, 150, -1, 1200},
    {"monument", 3, -1, -1, 11 * 60, GQ_W_CLEAR, 200, 5, 1500},
    {"monument rising", 4, -1, -1, 23 * 60, GQ_W_CLEAR, 200, 3, 800},
  };
  long all_marked = 0, all_still = 0, walk_blocks = 0, walk_ticks = 0;
  for (const Case& c : C) {
    gc_init(GC_SCENE_VILLAGE, c.seed, 0);
    gc_debug(GQ_DBG_FORCE_LAND, c.land); gc_debug(GQ_DBG_FORCE_CLIM, c.clim);
    gc_debug(GQ_DBG_SET_SEED, (int32_t)c.seed);
    gc_set_depth(40);
    gc_set_clock(8, 0, 1);
    gc_set_live_weather(GQ_W_CLEAR, 200, 0);
    gc_debug(GQ_DBG_ADD_VILLAGERS, 16);
    int wall = 8 * 60;
    for (int m = 0; m < 2 * 1440; m++) {                  // two days of village life
      wall = (wall + 1) % 1440; gc_set_clock(wall / 60, wall % 60, 1);
      for (int t = 0; t < 8; t++) gc_tick(250);
      if (m % 60 == 0) { gc_debug(GQ_DBG_FAITH, 600); gc_debug(GQ_DBG_WOOD, 300); }
    }
    wall = c.minute;
    gc_set_clock(wall / 60, wall % 60, 1);
    gc_set_live_weather(c.weather, c.temp, 0);
    if (c.mon >= 0) gc_debug(GQ_DBG_MONUMENT, c.mon);
    gc_mark_all_dirty();
    draw_marked();
    long marked = 0, still = 0, ms = 0;
    int worst = 0, compares = 0;
    for (int t = 0; t < c.ticks; t++) {
      int x0 = (int)gc_query(GQ_Q_CAM_X), y0 = (int)gc_query(GQ_Q_CAM_Y);
      int hx = (int)gc_query(GQ_Q_SHAMAN_X), hy = (int)gc_query(GQ_Q_SHAMAN_Y);
      ms += 33;
      if (ms >= 1000) { ms -= 1000; wall = (wall + 1) % 1440; gc_set_clock(wall / 60, wall % 60, 1); }      // a minute a second: more happens
      gc_tick(33);
      if ((int)gc_query(GQ_Q_CAM_X) == x0 && (int)gc_query(GQ_Q_CAM_Y) == y0) {
        int blocks = 0;
        for (int s = 1; s <= 13; s++) blocks += __builtin_popcount(gc_dirty_cols(s));
        still++; marked += blocks;
        if ((int)gc_query(GQ_Q_SHAMAN_X) != hx || (int)gc_query(GQ_Q_SHAMAN_Y) != hy) { walk_ticks++; walk_blocks += blocks; }
      }
      draw_marked();
      if (t % 17 == 16) {
        int bad = stale_strips();
        check_parts();
        compares++;
        if (bad && std::getenv("DIRTY_VERBOSE")) std::printf("  ^ %s, tick %d\n", c.name, t);
        if (bad > worst) worst = bad;
      }
    }
    std::printf("%-16s %4d compares, stale strips at worst %d; still camera %4ld ticks, %ld.%02ld of 130 map blocks per tick\n", c.name, compares, worst, still,
                still ? marked / still : 0, still ? marked * 100 / still % 100 : 0);
    if (!std::getenv("DIRTY_VERBOSE")) CHECK(worst == 0);
    CHECK(still > c.ticks / 10);
    // clearly below the whole map (130 blocks); snow is the worst: every weather step redraws everything
    CHECK(marked < still * (c.weather == GQ_W_SNOW ? 110 : 65));
    all_marked += marked; all_still += still;
  }
  std::printf("average over all cases: %ld.%02ld of 130 map blocks per 33 ms tick with a still camera\n", all_marked / all_still, all_marked * 100 / all_still % 100);
  std::printf("still camera while he walks: %ld ticks, %ld.%ld %% of the map redrawn per tick\n", walk_ticks, walk_blocks * 100 / (walk_ticks * 130), walk_blocks * 1000 / (walk_ticks * 130) % 10);
  CHECK(walk_ticks > 500);
  CHECK(all_marked < all_still * 40);
  std::printf("pixels that depend on the order the strips are drawn in, over all compares: %ld\n", s_order);
  CHECK(s_order == 0);
  std::printf("test_dirty: all passed\n");
  return 0;
}
