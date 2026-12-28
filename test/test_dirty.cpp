// The clock sends only the strips marked dirty. This runs villages for some thousand ticks, keeps a persistent picture made only of the strips
// that were marked, and compares it now and then with a full redraw of the map: they must be equal pixel for pixel (nothing moves unmarked,
// and no tearing between strips drawn at different times). With a still camera only a part of the map may be marked per tick.
//   DIRTY_VERBOSE=1  lists the strips that differ
#include "gq_test.h"
#include "../lib/gamecore/src/gq_types.h"

static uint16_t s_screen[GC_ROWS][GC_STRIP_PIXELS];

static void draw_marked(void) {
  uint32_t mask = gc_dirty_mask();
  gc_clear_dirty();
  for (int s = 0; s < GC_ROWS; s++)
    if (mask & (1u << s)) { gqt::render_strip_guarded(s); std::memcpy(s_screen[s], gqt::strip, GC_STRIP_PIXELS * 2); }
}
// Number of map strips (1..13) of the persistent picture that differ from a redraw. The redraw is done twice, in screen order (the terrain
// carries its rows from strip to strip) and from the bottom up (every strip computed on its own): the two can differ by a few pixels of cliff
// shadow at the top of a strip, so a pixel is stale only if it matches neither.
static long s_excused;
static int stale_strips(void) {
  static uint16_t seq[GC_ROWS][GC_STRIP_PIXELS], alone[GC_ROWS][GC_STRIP_PIXELS];
  for (int s = 1; s <= 13; s++) { gqt::render_strip_guarded(s); std::memcpy(seq[s], gqt::strip, GC_STRIP_PIXELS * 2); }
  for (int s = 13; s >= 1; s--) { gqt::render_strip_guarded(s); std::memcpy(alone[s], gqt::strip, GC_STRIP_PIXELS * 2); }
  int bad = 0;
  for (int s = 1; s <= 13; s++) {
    int n = 0, first = -1;
    for (int i = 0; i < GC_STRIP_PIXELS; i++) {
      if (seq[s][i] != alone[s][i]) s_excused++;
      if (s_screen[s][i] != seq[s][i] && s_screen[s][i] != alone[s][i]) { n++; if (first < 0) first = i; }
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
  long all_marked = 0, all_still = 0;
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
      ms += 33;
      if (ms >= 1000) { ms -= 1000; wall = (wall + 1) % 1440; gc_set_clock(wall / 60, wall % 60, 1); }      // a minute a second: more happens
      gc_tick(33);
      if ((int)gc_query(GQ_Q_CAM_X) == x0 && (int)gc_query(GQ_Q_CAM_Y) == y0) { still++; marked += __builtin_popcount(gc_dirty_mask() & 0x3FFE); }
      draw_marked();
      if (t % 17 == 16) {
        int bad = stale_strips();
        compares++;
        if (bad && std::getenv("DIRTY_VERBOSE")) std::printf("  ^ %s, tick %d\n", c.name, t);
        if (bad > worst) worst = bad;
      }
    }
    std::printf("%-16s %4d compares, stale strips at worst %d; still camera %4ld ticks, %ld.%02ld map strips per tick\n", c.name, compares, worst, still,
                still ? marked / still : 0, still ? marked * 100 / still % 100 : 0);
    if (!std::getenv("DIRTY_VERBOSE")) CHECK(worst == 0);
    CHECK(still > c.ticks / 10);
    // clearly below the whole map (13); rain is the worst: the drops redraw everything 6 to 7 times a second
    CHECK(marked < still * 11);
    all_marked += marked; all_still += still;
  }
  std::printf("average over all cases: %ld.%02ld map strips per 33 ms tick with a still camera\n", all_marked / all_still, all_marked * 100 / all_still % 100);
  CHECK(all_marked < all_still * 8);
  std::printf("pixels that depend on how the terrain was computed, over all compares: %ld\n", s_excused);
  CHECK(s_excused < 2000);
  std::printf("test_dirty: all passed\n");
  return 0;
}
