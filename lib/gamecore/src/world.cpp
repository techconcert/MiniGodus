// World generator, ramps and path finding (release r2). The land is drawn by gfx2.inc.h.
// Rules for the core: no heap, no libc, no floating point.
#include "world.h"
// The rules of the game run a few times a second: these passes would only make them bigger. (The drawing code sets its own.)
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize("no-move-loop-invariants", "no-tree-loop-optimize", "no-caller-saves", "no-tree-pre", "no-tree-dominator-opts")
#endif

uint8_t   g_map[WM * WM];
WorldInfo g_world;
uint8_t   g_dist[WM * WM];
uint8_t   g_ramp[WM * WM / 8];     // r7: one bit per tile, set where the ground is a ramp (see world.h)

static inline int TI(int x, int y) { return y * WM + x; }

// ------------------------------------------------------------------------------------------------ small helpers
static uint32_t hash32(uint32_t x) {
  x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
  return x;
}
static uint32_t s_rng;
static uint32_t wrnd(void) { s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5; return s_rng; }
static uint32_t s_salt;

static int lattice(int x, int y, uint32_t salt) { return (int)(hash32((uint32_t)x * 0x1f1f1f1fU ^ (uint32_t)y * 0x9e3779b1U ^ salt) & 255); }

// value noise, coordinates in 1/16 cells, result 0..255
static int vnoise(int fx, int fy, uint32_t salt) {
  int x0 = fx >> 4, y0 = fy >> 4, tx = fx & 15, ty = fy & 15;
  int sx = tx * tx * (48 - 2 * tx) / 16, sy = ty * ty * (48 - 2 * ty) / 16;     // smoothstep, 0..256
  int a = lattice(x0, y0, salt), b = lattice(x0 + 1, y0, salt), c = lattice(x0, y0 + 1, salt), d = lattice(x0 + 1, y0 + 1, salt);
  int top = a + ((b - a) * sx >> 8), bot = c + ((d - c) * sx >> 8);
  return top + ((bot - top) * sy >> 8);
}
// three octaves with cells of 8, 4 and 2 tiles
static int fbm(int x, int y, uint32_t salt) {
  return (vnoise(x * 2, y * 2, salt) * 4 + vnoise(x * 4, y * 4, salt + 1) * 2 + vnoise(x * 8, y * 8, salt + 2)) / 7;
}
static int iabs(int v) { return v < 0 ? -v : v; }
static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }

static inline int hgt(int x, int y) { return MT_H(g_map[TI(x, y)]); }

// ------------------------------------------------------------------------------------------------ landform and climate
void world_pick(uint32_t seed, int prev_l, int prev_c, int* landform, int* climate) {
  uint32_t s = seed;
  for (int i = 0; i < 64; i++) {
    uint32_t h = hash32(s ^ 0x6d2b79f5U);
    int l = (int)(h % LF_COUNT), c = (int)((h >> 8) % CL_COUNT);
    if (prev_l < 0 || (l != prev_l && c != prev_c)) { *landform = l; *climate = c; return; }      // r6: both differ, a very different world
    s = h + 0x9e3779b9U;
  }
  *landform = (prev_l + 1) % LF_COUNT;
  *climate = (prev_c + 1) % CL_COUNT;
}

// The next world after a history of n worlds (newest first): landform and climate both differ from the newest, and the pair has not
// been seen in the last n worlds.
void world_pick_hist(uint32_t seed, const uint8_t* hl, const uint8_t* hc, int n, int* landform, int* climate) {
  uint32_t s = seed;
  for (int i = 0; i < 96; i++) {
    uint32_t h = hash32(s ^ 0x6d2b79f5U);
    int l = (int)(h % LF_COUNT), c = (int)((h >> 8) % CL_COUNT), ok = 1;
    if (n > 0 && (l == hl[0] || c == hc[0])) ok = 0;
    for (int k = 0; k < n; k++) if (l == hl[k] && c == hc[k]) ok = 0;
    if (ok) { *landform = l; *climate = c; return; }
    s = h + 0x9e3779b9U;
  }
  world_pick(seed, n > 0 ? hl[0] : -1, n > 0 ? hc[0] : -1, landform, climate);
}

// ------------------------------------------------------------------------------------------------ elevation per landform
// e is about 0..300: below 60 deep water, below 84 shallow, below 100 beach, then 40 per land layer, 262 and up rock.
struct Shape { int cx, cy, rx, ry, side; int ax[3], ay[3], ar[3]; int n; };
static Shape s_sh;

// distance of the tile (x, y), pushed around by a domain warp of about +-5 tiles, from an ellipse: 1024 at its radius
static int s_wx, s_wy;                       // warped position of the current tile in 1/16 tiles
static void warp_at(int x, int y) {
  s_wx = x * 16 + (vnoise(x * 16 / 7, y * 16 / 7, s_salt + 11) - 128) * 3 / 4 + (vnoise(x * 16 / 3, y * 16 / 3, s_salt + 13) - 128) / 4;
  s_wy = y * 16 + (vnoise(x * 16 / 7 + 900, y * 16 / 7, s_salt + 12) - 128) * 3 / 4 + (vnoise(x * 16 / 3, y * 16 / 3 + 900, s_salt + 14) - 128) / 4;
}
static int d2of(int x, int y, int cx, int cy, int rx, int ry) {
  (void)x; (void)y;
  int dx = s_wx - cx * 16, dy = s_wy - cy * 16;
  return dx * dx * 4 / (rx * rx) + dy * dy * 4 / (ry * ry);
}

static void shape_init(int landform) {
  Shape& s = s_sh;
  s.cx = 16 + (int)(wrnd() % 5) - 2; s.cy = 16 + (int)(wrnd() % 5) - 2;
  s.rx = 12 + (int)(wrnd() % 4); s.ry = 12 + (int)(wrnd() % 4);
  s.side = (int)(wrnd() & 3);
  s.n = 0;
  if (landform == LF_ARCH) {
    int want = 2 + (int)(wrnd() & 1);
    for (int tries = 0; tries < 200 && s.n < want; tries++) {
      int x = 7 + (int)(wrnd() % 18), y = 7 + (int)(wrnd() % 18), ok = 1;
      for (int i = 0; i < s.n; i++) { int dx = x - s.ax[i], dy = y - s.ay[i]; if (dx * dx + dy * dy < 14 * 14) ok = 0; }
      if (!ok) continue;
      s.ax[s.n] = x; s.ay[s.n] = y; s.ar[s.n] = 8 + (int)(wrnd() % 2); s.n++;
    }
    if (s.n < 2) { s.ax[0] = 9; s.ay[0] = 10; s.ar[0] = 7; s.ax[1] = 22; s.ay[1] = 22; s.ar[1] = 7; s.n = 2; }
  } else if (landform == LF_PLATEAU) {
    s.rx = 10 + (int)(wrnd() % 3); s.ry = s.rx;
  } else if (landform == LF_LAKE) {
    s.rx = 13 + (int)(wrnd() % 3); s.ry = 13 + (int)(wrnd() % 3);
  }
}

static int elevation(int landform, int x, int y) {
  const Shape& s = s_sh;
  int n = fbm(x, y, s_salt), nz = n - 128;
  warp_at(x, y);
  switch (landform) {
    case LF_ISLAND: return 256 - d2of(x, y, s.cx, s.cy, s.rx, s.ry) * 150 / 1024 + nz * 15 / 10;
    case LF_COAST: {
      int u = s.side == 0 ? x : s.side == 1 ? 31 - x : s.side == 2 ? y : 31 - y;
      return 30 + u * 7 + nz * 9 / 10;
    }
    case LF_RIVER: {
      int a = (s.side & 1) ? y : x, b = (s.side & 1) ? x : y;
      int xr = 256 + (vnoise(b * 16 / 6, 0, s_salt + 40) - 128) * 7 / 8 + (vnoise(b * 16 / 3, 0, s_salt + 41) - 128) / 4;
      int dist = iabs(a * 16 + 8 - xr);
      return 40 + dist * 100 / 100 + nz * 25 / 100;
    }
    case LF_LAKE: return 36 + d2of(x, y, s.cx, s.cy, s.rx, s.ry) * 22 / 100 + nz * 45 / 100;
    case LF_ARCH: {
      int best = -300;
      for (int i = 0; i < s.n; i++) best = imax(best, 250 - d2of(x, y, s.ax[i], s.ay[i], s.ar[i], s.ar[i]) * 11 / 100);
      return best + nz * 12 / 10;
    }
    default: {   // plateau
      int d2 = d2of(x, y, s.cx, s.cy, s.rx, s.ry);
      int p = d2 < 260 ? 240 : 240 - (d2 - 260) * 25 / 100;
      p += nz * 4 / 10;
      int u = (s.side == 0 ? x : s.side == 1 ? 31 - x : s.side == 2 ? y : 31 - y) + nz / 14;
      int low = 112 + (fbm(x, y, s_salt + 90) - 128) * 3 / 10;
      if (u < 9) low -= (9 - u) * 22;
      return imax(p, low);
    }
  }
}

static int s_rock_e = 262;                    // elevation from which land is rock (7): only the highest peaks
static int height_of(int e) {
  if (e < 60) return 0;
  if (e < 84) return 1;
  if (e < 100) return 2;
  if (e >= s_rock_e) return 7;
  return 3 + imin(3, (e - 100) / 40);
}

// Neighbouring tiles differ by at most one step: the higher one is lowered.
static void smooth_heights(void) {
  for (int pass = 0; pass < 60; pass++) {
    int changed = 0;
    for (int y = 0; y < WM; y++)
      for (int x = 0; x < WM; x++) {
        int h = hgt(x, y), m = h;
        if (x > 0) m = imin(m, hgt(x - 1, y) + 1);
        if (x < WM - 1) m = imin(m, hgt(x + 1, y) + 1);
        if (y > 0) m = imin(m, hgt(x, y - 1) + 1);
        if (y < WM - 1) m = imin(m, hgt(x, y + 1) + 1);
        if (m < h) { g_map[TI(x, y)] = (uint8_t)((g_map[TI(x, y)] & ~7) | m); changed = 1; }
      }
    if (!changed) break;
  }
}

// Removes everything narrower than 2 tiles from every height band: a tile of height >= t with lower neighbours on both
// sides (left and right, or above and below) is a ribbon, spike or pillar and is lowered; a lower tile between two
// higher ones is a crack and is filled. Coasts and terraces end up at least 2 tiles wide.
enum { LAND_TARGET = 54 };
static void despeckle(void) {
  for (int t = 7; t >= 1; t--)
    for (int y = 0; y < WM; y++)
      for (int x = 0; x < WM; x++) {
        int h = hgt(x, y);
        if (h < t) continue;
        int l = x > 0 ? hgt(x - 1, y) : h, r = x < WM - 1 ? hgt(x + 1, y) : h, u = y > 0 ? hgt(x, y - 1) : h, d = y < WM - 1 ? hgt(x, y + 1) : h;
        if ((l < t && r < t) || (u < t && d < t)) g_map[TI(x, y)] = (uint8_t)((g_map[TI(x, y)] & ~7) | (t - 1));
      }
  for (int t = 1; t <= 7; t++)
    for (int y = 0; y < WM; y++)
      for (int x = 0; x < WM; x++) {
        int h = hgt(x, y);
        if (h >= t) continue;
        int l = x > 0 ? hgt(x - 1, y) : h, r = x < WM - 1 ? hgt(x + 1, y) : h, u = y > 0 ? hgt(x, y - 1) : h, d = y < WM - 1 ? hgt(x, y + 1) : h;
        if ((l >= t && r >= t) || (u >= t && d >= t)) g_map[TI(x, y)] = (uint8_t)((g_map[TI(x, y)] & ~7) | t);
      }
}

// ------------------------------------------------------------------------------------------------ walking
static int walk_ok(uint8_t b) { int h = MT_H(b); return h >= 2 && h <= 6 && MT_OBJ(b) == OB_NONE && MT_SOIL(b) != SOIL_BUILT; }
// r7: a step between neighbouring tiles is possible on the level, and between layers that differ by one only over a ramp tile (one of the
// two tiles has its ramp bit set: the shaman cuts those where the village needs to get from one layer to the next). A cliff of two
// layers or more is never a step.
static inline int ramp_at(int i) { return (g_ramp[i >> 3] >> (i & 7)) & 1; }
static inline int step_idx(int i, int j) {
  int d = MT_H(g_map[i]) - MT_H(g_map[j]);
  return d == 0 || ((d == 1 || d == -1) && (ramp_at(i) || ramp_at(j)));
}
int world_step_ok(int x, int y, int nx, int ny) {
  if (x < 0 || y < 0 || x >= WM || y >= WM || nx < 0 || ny < 0 || nx >= WM || ny >= WM) return 0;
  return step_idx(TI(x, y), TI(nx, ny));
}
// Test hooks (r7): every step anybody takes is reported here; a step over a cliff or onto ground nobody can stand on counts as bad, a jump
// (somebody put on another tile because the ground went) as a jump. Four counters, 16 bytes.
static uint32_t s_au_steps, s_au_ramp, s_au_bad, s_au_jumps, s_au_long;
void world_audit_step(int x, int y, int nx, int ny) {
  s_au_steps++;
  if (!world_step_ok(x, y, nx, ny) || !world_walkable(nx, ny)) { s_au_bad++; return; }
  if (MT_H(g_map[TI(x, y)]) != MT_H(g_map[TI(nx, ny)])) s_au_ramp++;
}
void world_audit_jump(int dist) {                // a step aside of one or two tiles (the ground under somebody turned into a wall) is a nudge, not a jump
  if (dist <= 2) return;
  s_au_jumps++;
  if (dist > 3) s_au_long++;
}
uint32_t world_audit_get(int which) { return which == 0 ? s_au_steps : (which == 1 ? s_au_ramp : (which == 2 ? s_au_bad : (which == 3 ? s_au_jumps : s_au_long))); }
int world_ramp(int x, int y) { return x >= 0 && y >= 0 && x < WM && y < WM && ramp_at(TI(x, y)); }
void world_set_ramp(int x, int y, int on) {
  if (x < 0 || y < 0 || x >= WM || y >= WM) return;
  int i = TI(x, y);
  if (on) g_ramp[i >> 3] = (uint8_t)(g_ramp[i >> 3] | (1 << (i & 7))); else g_ramp[i >> 3] = (uint8_t)(g_ramp[i >> 3] & ~(1 << (i & 7)));
}
// 1 if the tile is a ramp that is used: a neighbour (that people can stand on) is one layer higher or lower
int world_ramp_used(int x, int y) {
  if (!world_ramp(x, y)) return 0;
  int h = MT_H(g_map[TI(x, y)]);
  static const int8_t D[4][2] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
  for (int k = 0; k < 4; k++) {
    int nx = x + D[k][0], ny = y + D[k][1];
    if (nx < 0 || ny < 0 || nx >= WM || ny >= WM || !walk_ok(g_map[TI(nx, ny)])) continue;
    if (iabs(MT_H(g_map[TI(nx, ny)]) - h) == 1) return 1;
  }
  return 0;
}
// Sets the layer of a tile. Water takes no objects; shallow and lower land lose their snow.
void world_set_height(int x, int y, int h) {
  if (x < 0 || y < 0 || x >= WM || y >= WM) return;
  uint8_t b = g_map[TI(x, y)];
  b = (uint8_t)((b & ~7) | (h & 7));
  if (h < 3) b &= (uint8_t)~MT_SNOW;
  g_map[TI(x, y)] = b;
  if (h < 2 || h > 6) world_set_ramp(x, y, 0);
}
int world_walkable(int tx, int ty) { return tx >= 0 && ty >= 0 && tx < WM && ty < WM && walk_ok(g_map[TI(tx, ty)]); }

// Distance field in steps. world_flow_begin clears it, seeds are walkable tiles at distance 0 (or more), world_flow_run
// relaxes it. The target of world_flow itself may be a tile nobody can stand on (a building): its walkable neighbours
// are then the goal, at distance 0.
void world_flow_begin(void) { for (int i = 0; i < WM * WM; i++) g_dist[i] = 255; }
void world_flow_seed(int tx, int ty, int d) { if (tx >= 0 && ty >= 0 && tx < WM && ty < WM && world_walkable(tx, ty)) g_dist[TI(tx, ty)] = (uint8_t)d; }
// One relaxation of tile i: the nearest goal over the allowed steps. cross = what a layer step without a ramp costs (0: not allowed at all,
// that is the real flow; > 0: the planning flow, in which a ramp can be cut there).
static void relax(int cross) {
  for (int pass = 0; pass < 120; pass++) {
    int changed = 0;
    for (int dir = 0; dir < 2; dir++)
      for (int k = 0; k < WM * WM; k++) {
        int i = dir ? WM * WM - 1 - k : k;
        if (!walk_ok(g_map[i])) continue;
        int x = i % WM, y = i / WM, m = g_dist[i];
        int h = MT_H(g_map[i]), r = ramp_at(i);
        for (int n = 0; n < 4; n++) {
          int j;
          if (n == 0) { if (x == 0) continue; j = i - 1; }
          else if (n == 1) { if (x == WM - 1) continue; j = i + 1; }
          else if (n == 2) { if (y == 0) continue; j = i - WM; }
          else { if (y == WM - 1) continue; j = i + WM; }
          if (g_dist[j] == 255) continue;
          int d = h - MT_H(g_map[j]), c;
          if (d == 0 || ((d == 1 || d == -1) && (r || ramp_at(j)))) c = 1;
          else if (cross && (d == 1 || d == -1)) c = cross;
          else continue;
          if (g_dist[j] + c < m) m = g_dist[j] + c;
        }
        if (m < g_dist[i] && m < 255) { g_dist[i] = (uint8_t)m; changed = 1; }
      }
    if (!changed) break;
  }
}
void world_flow_run(void) { relax(0); }
void world_flow_run_plan(void) { relax(RAMP_PRICE); }
// every tile the real flow reaches becomes a goal at distance 0 of the planning flow (cheapest places for ramps)
void world_flow_reach_to_goal(void) { for (int i = 0; i < WM * WM; i++) if (g_dist[i] != 255) g_dist[i] = 0; }
// The walkable tile nearest to (x, y) that can be walked to from (gx, gy) (over steps and ramps, not across a cliff); 0 when nothing connects. Used where the ground is taken from under somebody's feet.
int world_nearest_connected(int x, int y, int gx, int gy, int* ox, int* oy) {
  world_flow(gx, gy);
  for (int r = 0; r < WM; r++)
    for (int dy = -r; dy <= r; dy++)
      for (int dx = -r; dx <= r; dx++) {
        if (iabs(dx) + iabs(dy) != r) continue;
        int nx = x + dx, ny = y + dy;
        if (nx >= 0 && ny >= 0 && nx < WM && ny < WM && g_dist[TI(nx, ny)] != 255) { *ox = nx; *oy = ny; return 1; }
      }
  return 0;                                                 // nothing connected to the goal: the caller decides (no teleport to a tile nobody can leave)
}
// Goal: every walkable tile next to (tx, ty) (the tile itself is not a goal)
void world_flow_adjacent(int tx, int ty) {
  world_flow_begin();
  world_flow_seed(tx - 1, ty, 0); world_flow_seed(tx + 1, ty, 0); world_flow_seed(tx, ty - 1, 0); world_flow_seed(tx, ty + 1, 0);
  world_flow_run();
}
static int flow_seed_target(int tx, int ty) {
  world_flow_begin();
  if (tx < 0 || ty < 0 || tx >= WM || ty >= WM) return 0;
  if (world_walkable(tx, ty)) world_flow_seed(tx, ty, 0);
  else { world_flow_seed(tx - 1, ty, 0); world_flow_seed(tx + 1, ty, 0); world_flow_seed(tx, ty - 1, 0); world_flow_seed(tx, ty + 1, 0); }
  return 1;
}
static uint32_t s_flows;
uint32_t world_flow_count(void) { return s_flows; }
void world_flow(int tx, int ty) { s_flows++; if (flow_seed_target(tx, ty)) world_flow_run(); }
void world_flow_plan(int tx, int ty) { s_flows++; if (flow_seed_target(tx, ty)) world_flow_run_plan(); }

// Occupies (on) a tile with a building: no object, nobody walks there.
void world_set_built(int tx, int ty, int on) {
  if (tx < 0 || ty < 0 || tx >= WM || ty >= WM) return;
  uint8_t& b = g_map[TI(tx, ty)];
  if (on) { b = (uint8_t)((b & 0x0F) | (SOIL_BUILT << 4)); world_set_ramp(tx, ty, 0); } else b = (uint8_t)(b & 0x0F);
}
void world_clear_object(int tx, int ty) { if (tx >= 0 && ty >= 0 && tx < WM && ty < WM) g_map[TI(tx, ty)] &= 0x3F; }

// Walkable tiles connected to (tx, ty). Uses the shared distance buffer g_dist like every other search.
int world_flood_area(int tx, int ty) {
  world_flow_plan(tx, ty);           // the generator and the tests ask what the land allows: every layer step could get a ramp
  int n = 0;
  for (int i = 0; i < WM * WM; i++) if (g_dist[i] != 255) n++;
  return n;
}

// ------------------------------------------------------------------------------------------------ names
static void make_name(uint32_t seed) {
  static const char* const A[] = {"KA", "TO", "MI", "RA", "EL", "DA", "VO", "NE", "SU", "LI", "BRA", "THO", "ZE", "OR", "AN", "KOR", "MAL", "SEN", "TAR", "VAL"};
  static const char* const B[] = {"MA", "RO", "NI", "LU", "DE", "SA", "VI", "TE", "KO", "PA", "REN", "DOR", "LIN", "MOR"};
  static const char* const C[] = {"IA", "OS", "AR", "EN", "UM", "ON", "A", "IS", "OR", "ETH", "ANA", "UL"};
  uint32_t h = hash32(seed ^ 0x51ed270bU);
  char* n = g_world.name;
  int p = 0;
  const char* parts[3] = {A[h % 20], B[(h >> 8) % 14], C[(h >> 16) % 12]};
  int np = (h >> 24) & 1 ? 3 : 2;
  if (np == 2) parts[1] = parts[2];
  for (int i = 0; i < np; i++)
    for (const char* q = parts[i]; *q && p < 10; q++) n[p++] = *q;
  n[p] = 0;
}

// ------------------------------------------------------------------------------------------------ generator
// Fallback for land without a flat spot: level a 5x5 patch at the height of the nearest land tile and ramp it down.
static void carve_start(int cx, int cy) {
  cx = imax(6, imin(WM - 7, cx)); cy = imax(6, imin(WM - 7, cy));
  int hc = imax(3, imin(6, hgt(cx, cy)));
  for (int y = 0; y < WM; y++)
    for (int x = 0; x < WM; x++) {
      int r = imax(iabs(x - cx), iabs(y - cy));
      if (r > 6) continue;
      int want = r <= 2 ? hc : imax(0, hc - (r - 2));
      if (r <= 2 || hgt(x, y) < want) g_map[TI(x, y)] = (uint8_t)want;
    }
  smooth_heights();
}

static int is_flat(int x, int y, int cross) {
  if (x < 3 || y < 3 || x > WM - 4 || y > WM - 4) return 0;
  int h = hgt(x, y);
  if (h < 3 || h > 6) return 0;
  for (int dy = -1; dy <= 1; dy++)
    for (int dx = -1; dx <= 1; dx++)
      if ((!cross || !dx || !dy) && hgt(x + dx, y + dy) != h) return 0;
  return 1;
}

static int find_start(int* ox, int* oy, int cross) {
  int sx = 0, sy = 0, n = 0;
  for (int y = 0; y < WM; y++) for (int x = 0; x < WM; x++) if (hgt(x, y) >= 3) { sx += x; sy += y; n++; }
  if (!n) return 0;
  int cx = sx / n, cy = sy / n, tried = 0, best = 0;
  for (int r = 0; r < WM && tried < 24; r++)
    for (int y = cy - r; y <= cy + r && tried < 24; y++)
      for (int x = cx - r; x <= cx + r && tried < 24; x++) {
        if (x < 0 || y < 0 || x >= WM || y >= WM) continue;
        if (imax(iabs(x - cx), iabs(y - cy)) != r || !is_flat(x, y, cross)) continue;
        tried++;
        int a = world_flood_area(x, y);
        if (a > best) { best = a; *ox = x; *oy = y; }
        if (a >= 60) return a;
      }
  return best;
}

static void scatter(int landform, int climate) {
  // clusters of trees from a second noise field, plus a few single trees
  static const uint8_t THR[CL_COUNT] = {150, 190, 140, 135};
  static const uint8_t DENS[CL_COUNT] = {60, 35, 65, 65};
  for (int y = 0; y < WM; y++)
    for (int x = 0; x < WM; x++) {
      uint8_t& b = g_map[TI(x, y)];
      int h = MT_H(b), cn = fbm(x + 40, y + 17, s_salt + 200);
      uint32_t r = wrnd() % 100;
      int north_higher = y > 0 && hgt(x, y - 1) > h;
      if (h >= 3 && h <= 6) {
        if (!north_higher && ((cn > THR[climate] && r < DENS[climate]) || r < 2)) b = (uint8_t)((b & 0x3F) | (OB_TREE << 6));
        else if (!north_higher && MT_SOIL(b) == SOIL_FERTILE && r < 8) b = (uint8_t)((b & 0x3F) | (OB_BUSH << 6));
        else if (!north_higher && h >= 4 && r < (landform == LF_PLATEAU ? 7u : 3u)) b = (uint8_t)((b & 0x3F) | (OB_ROCK << 6));
      } else if (h == 2 && climate == CL_TROPICAL && !north_higher && r < 12) {
        b = (uint8_t)((b & 0x3F) | (OB_TREE << 6));      // palms on the beach
      } else if (h <= 1 && r < 4) {
        b = (uint8_t)((b & 0x3F) | (OB_BUSH << 6));      // fish
      }
    }
}

void world_generate(uint32_t seed, int landform, int climate) {
  if (landform < 0 || landform >= LF_COUNT) landform = 0;
  if (climate < 0 || climate >= CL_COUNT) climate = 0;
  g_world.landform = (uint8_t)landform; g_world.climate = (uint8_t)climate;
  s_rng = hash32(seed ^ 0xa511e9b3U) | 1;
  s_salt = hash32(seed + 77);
  shape_init(landform);
  for (int i = 0; i < WM * WM / 8; i++) g_ramp[i] = 0;
  // islands and archipelagos are raised until about half of the map is land, with open sea along the border
  int bias = 0, sea_edge = landform == LF_ISLAND || landform == LF_ARCH;
  for (int attempt = 0; attempt < 10; attempt++) {
    int land = 0;
    {   // rock only on the highest peaks: at most 8% of the land (15% on the mountain plateau)
      uint16_t hist[16];
      int land_e = 0, rocky = 0;
      for (int i = 0; i < 16; i++) hist[i] = 0;
      for (int y = 0; y < WM; y++)
        for (int x = 0; x < WM; x++) {
          int e = elevation(landform, x, y) + bias;
          if (e >= 100) land_e++;
          if (e >= 262) { hist[imin(15, (e - 262) / 40)]++; rocky++; }
        }
      int quota = landform == LF_PLATEAU ? 10 : 4;
      s_rock_e = 262;
      for (int k = 0; k < 15 && rocky * 100 > quota * land_e; k++) { rocky -= hist[k]; s_rock_e += 40; }
    }
    for (int y = 0; y < WM; y++)
      for (int x = 0; x < WM; x++) {
        int h = height_of(elevation(landform, x, y) + bias);
        if (sea_edge && (x < 2 || y < 2 || x >= WM - 2 || y >= WM - 2)) h = 0;
        g_map[TI(x, y)] = (uint8_t)h;
        land += h >= 3;
      }
    if (!sea_edge || land * 100 >= WM * WM * LAND_TARGET) break;
    bias += 14;
  }
  for (int pass = 0; pass < 2; pass++) { despeckle(); smooth_heights(); }

  // ground: snow caps in the north, fertile soil by the water, dry soil on the savanna
  for (int y = 0; y < WM; y++)
    for (int x = 0; x < WM; x++) {
      uint8_t& b = g_map[TI(x, y)];
      int h = MT_H(b), near_water = 0;
      for (int dy = -2; dy <= 2 && !near_water; dy++)
        for (int dx = -2; dx <= 2; dx++) {
          int nx = x + dx, ny = y + dy;
          if (nx >= 0 && ny >= 0 && nx < WM && ny < WM && hgt(nx, ny) <= 1) { near_water = 1; break; }
        }
      if (climate == CL_NORTHERN && h >= 3 && h <= 6 && (h >= 5 || (h == 4 && fbm(x, y, s_salt + 300) > 150))) b |= MT_SNOW;
      if (h == 3 || h == 4) {
        if (near_water && climate != CL_NORTHERN) b = (uint8_t)(b | (SOIL_FERTILE << 4));
        else if (climate == CL_SAVANNA && !near_water) b = (uint8_t)(b | (SOIL_DRY << 4));
      }
    }
  scatter(landform, climate);

  // a flat start with a big enough connected walkable area; carve one if the land has none
  int sx = 16, sy = 16;
  int area = find_start(&sx, &sy, 0);
  if (area < 24) area = find_start(&sx, &sy, 1);
  if (area < 24) {
    int cx = 16, cy = 16, n = 0, tx = 0, ty = 0, bd = 9999;
    for (int y = 0; y < WM; y++) for (int x = 0; x < WM; x++) if (hgt(x, y) >= 3) { tx += x; ty += y; n++; }
    if (n) {
      tx /= n; ty /= n;
      for (int y = 6; y < WM - 6; y++) for (int x = 6; x < WM - 6; x++)
        if (hgt(x, y) >= 3 && (x - tx) * (x - tx) + (y - ty) * (y - ty) < bd) { bd = (x - tx) * (x - tx) + (y - ty) * (y - ty); cx = x; cy = y; }
    }
    carve_start(cx, cy);
    sx = imax(6, imin(WM - 7, cx)); sy = imax(6, imin(WM - 7, cy));
    for (int y = sy - 5; y <= sy + 5; y++)
      for (int x = sx - 5; x <= sx + 5; x++) g_map[TI(x, y)] &= 0x07;      // plain ground, no snow, no objects
  }
  for (int y = sy - 2; y <= sy + 2; y++)
    for (int x = sx - 2; x <= sx + 2; x++)
      if (x >= 0 && y >= 0 && x < WM && y < WM) g_map[TI(x, y)] &= 0x3F;
  g_world.start_x = (uint8_t)sx; g_world.start_y = (uint8_t)sy;
  make_name(seed);
}

uint32_t world_map_hash(void) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < WM * WM; i++) h = (h ^ g_map[i]) * 16777619u;
  return h;
}
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
