// Browser build of the graphics proof of concept: the real game core with both renderers, plus the three scenes of the comparison.
// The scenes are the ones of tools/shots.cpp: a world is started from a seed and simply lived through at speed.
#include "../../preview/wasm_shim.cpp"
#include "../../lib/gamecore/src/village.h"
#include "gfx2.h"

static int s_wall;
static int cam_v;
static int vq(int n) { return (int)gc_query(GQ_Q_VILLAGE + n); }
static void minute(void) { s_wall = (s_wall + 1) % 1440; gc_set_clock(s_wall / 60, s_wall % 60, 1); }
static void run(int minutes, int lead, int wx, int t10) {
  s_wall = 360;
  for (int m = 0; m < minutes; m++) {
    if (m == minutes - lead) { if (wx >= 0) { gc_debug(GQ_DBG_WEATHER, wx); gc_debug(GQ_DBG_TEMP, t10); } }
    minute();
    for (int i = 0; i < 8; i++) gc_tick(500);
  }
}
static void cam(int px, int py) { px = px < 0 ? 0 : (px > 272 ? 272 : px); py = py < 0 ? 0 : (py > 304 ? 304 : py); cam_v = px + 1024 * py; gc_debug(GQ_DBG_SET_CAM, cam_v); }
static int ab(int v) { return v < 0 ? -v : v; }
static void look_town(void) {             // the window that shows the most buildings whole, nearest to the green (as in shots.cpp)
  int sx = (int)gc_query(GQ_Q_START_X), sy = (int)gc_query(GQ_Q_START_Y), best = -1, bx = 0, by = 0;
  for (int y0 = 0; y0 <= 19; y0++)
    for (int x0 = 0; x0 <= 17; x0++) {
      int n = 0;
      for (int b = 0; b < 40; b++) {
        int v = vq(110 + b);
        if (v == -1 || v == 0) continue;
        int x = v & 255, y = (v >> 8) & 255, w = (v >> 16) & 15, h = (v >> 20) & 15;
        if (x >= x0 && y >= y0 && x + w <= x0 + 15 && y + h <= y0 + 13) n++;
      }
      int score = n * 100 - (ab(x0 + 7 - sx) + ab(y0 + 6 - sy));
      if (score > best) { best = score; bx = x0; by = y0; }
    }
  cam(bx * 16, by * 16);
}
static void start(int seed, int lf, int cl) {
  gc_init(GC_SCENE_VILLAGE, 1, 0);
  gc_set_depth(40);
  gc_debug(GQ_DBG_FORCE_LAND, lf); gc_debug(GQ_DBG_FORCE_CLIM, cl); gc_debug(GQ_DBG_SET_SEED, seed);
  gc_set_clock(10, 24, 1);
  gc_set_live_weather(GQ_W_CLEAR, 214, 0);
}

extern "C" {
__attribute__((export_name("setup"))) void w_setup(int n) {
  g_gfx2 = 0;
  if (n == 0) { start(11, 0, 0); run(19 * 1440 + 300, 0, -1, 0); look_town(); }
  else if (n == 1) {
    start(MON_SEED, -1, -1);
    gc_debug(GQ_DBG_ADD_VILLAGERS, 14);
    run(1440 + 360, 0, -1, 0);
    gc_debug(GQ_DBG_MONUMENT, 5); gc_debug(GQ_DBG_PHASE, 1);
    for (int m = 0; m < 90; m++) { minute(); for (int i = 0; i < 8; i++) gc_tick(500); }
    int mx = 0, my = 0;
    village_mon_pos(&mx, &my);
    cam((mx + 1) * 16 - 112, (my + 1) * 16 - 96);
  } else { start(41, 5, 2); run(19 * 1440 + 17 * 60, 1200, 5, -40); look_town(); }
}
__attribute__((export_name("gfx2"))) void w_gfx2(int on) { g_gfx2 = on; }
__attribute__((export_name("minute"))) void w_minute(void) { minute(); }
__attribute__((export_name("hold_cam"))) void w_hold(void) { gc_debug(GQ_DBG_SET_CAM, cam_v); }
__attribute__((export_name("heap_end"))) int w_end(void) { extern char __heap_base; return (int)(uintptr_t)&__heap_base; }
__attribute__((export_name("data_start"))) int w_start(void) { extern char __global_base; return (int)(uintptr_t)&__global_base; }
}
