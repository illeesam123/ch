#include "sim/world.h"
#include "core/rng.h"
#include <cmath>

namespace ch {

static const ObDef OBDEFS[OB__COUNT] = {
  {"나무", 1, false, false}, {"바위", 1, false, true}, {"폐가", 1, true, true}, {"헛간", 1, true, true},
  {"무너진 건물", 2, true, false}, {"창고", 2, true, true}, {"콘크리트 아파트", 3, true, true}, {"울타리", 1, false, false}};
const ObDef& obDef(ObType t) { return OBDEFS[t]; }

static const BiomeDef BIOMES[4] = {
  {"평원", 1.0, 1.0, 1.0, 1.0}, {"습지", 1.0, .8, 1.3, .35}, {"설원", .92, .75, .9, 1.3}, {"황무지", .95, 1.1, .22, 2.1}};
const BiomeDef& biomeDef(Biome b) { return BIOMES[(int)b]; }
bool parseBiome(const std::string& s, Biome& out) {
  static const char* k[4] = {"plain", "swamp", "snow", "arid"};
  for (int i = 0; i < 4; i++) if (s == k[i]) { out = (Biome)i; return true; }
  return false;
}

double World::terrainSpeed(double x, double y) const {
  int i = (int)std::floor(y) * w + (int)std::floor(x);
  if (trench[i] == 255) return .55;
  if (up[i] == 1) return 1;
  if (trench[i] > 0) return 1.1;
  double bs = biomeDef(biome).speed;
  if (brush[i]) return bs * .62;
  uint8_t k = tt[i];
  return bs * (k == T_WATER ? .5 : k == T_ROUGH ? .88 : k == T_ICE ? 1.08 : 1.0);
}
void World::cornerHeights(int x, int y, double out[4]) const {
  int i = y * w + x;
  double b = (lv[i] - GROUND_LV) * LV_UNIT;
  if (tt[i] == T_WATER && up[i] != 1) b -= .28;
  else if (trench[i] == 255) b -= .3;
  else if (trench[i] > 0) b -= .22;
  out[0] = out[1] = out[2] = out[3] = b;
  double s2 = 2 * LV_UNIT;
  switch (sl[i]) {
    case 1: out[1] += s2; out[2] += s2; break;
    case 2: out[0] += s2; out[3] += s2; break;
    case 3: out[2] += s2; out[3] += s2; break;
    case 4: out[0] += s2; out[1] += s2; break;
    default: break;
  }
}
double World::groundHeight(double x, double y) const {
  int tx = (int)std::floor(x), ty = (int)std::floor(y);
  tx = std::min(std::max(tx, 0), w - 1); ty = std::min(std::max(ty, 0), h - 1);
  double c[4]; cornerHeights(tx, ty, c);
  double fx = std::min(1.0, std::max(0.0, x - tx)), fy = std::min(1.0, std::max(0.0, y - ty));
  return (c[0] * (1 - fx) + c[1] * fx) * (1 - fy) + (c[3] * (1 - fx) + c[2] * fx) * fy;
}
double World::stepCost(int i) const {
  double c = trench[i] == 255 ? 3 : trench[i] > 0 ? .8 : 1;
  c *= (tt[i] == T_WATER && up[i] != 1) ? 2.4 : tt[i] == T_ROUGH ? 1.15 : 1;
  if (brush[i]) c *= 1.4;
  return c;
}

namespace {

struct Gen {
  World& W;
  Mulberry r;
  int w, h;
  Gen(World& world, uint32_t seed) : W(world), r(seed), w(world.w), h(world.h) {}

  static double hsh(double a, double b) { double s = std::sin(a * 12.9898 + b * 78.233) * 43758.5453; return s - std::floor(s); }
  // V8 의 Math.hypot 과 같은 계산(동률 비교에서 JS 판과 같은 쪽을 고르려고)
  static double jsHypot(double a, double b) {
    double m = std::max(std::abs(a), std::abs(b));
    if (m == 0) return 0;
    double sum = 0, comp = 0;
    for (double v : {a, b}) { double n = std::abs(v) / m, summand = n * n - comp, pre = sum + summand; comp = (pre - sum) - summand; sum = pre; }
    return std::sqrt(sum) * m;
  }
  static int jsRound(double v) { return (int)std::floor(v + .5); }  // Math.round
  int rint(int a, int b) { return r.rint(a, b); }
  bool inb(int x, int y) const { return W.inb(x, y); }

  bool flatArea(int x, int y, int s) const {
    if (!W.hill) return true;
    if (x < 0 || y < 0 || x + s > w || y + s > h) return false;
    uint8_t L = W.lv[y * w + x];
    for (int dy = 0; dy < s; dy++) for (int dx = 0; dx < s; dx++) { int j = (y + dy) * w + x + dx; if (W.sl[j] || W.lv[j] != L) return false; }
    return true;
  }
  // 원본 addOb(자연 생성 모드): 성공하면 난수 1개를 쓴다(o.v)
  bool addOb(ObType t, int x, int y) {
    const ObDef& d = obDef(t);
    int s = d.size;
    for (int dy = 0; dy < s; dy++) for (int dx = 0; dx < s; dx++) {
      int ax = x + dx, ay = y + dy;
      if (ax < 0 || ay < 0 || ax >= w || ay >= h) return false;
      int j = ay * w + ax;
      if (W.hill && (W.sl[j] || ((s * s > 1 || d.building) && !flatArea(x, y, s)))) return false;
      if (W.obst[j] >= 0 || W.trench[j] == 255 || W.tt[j] == T_WATER || W.road[j]) return false;
    }
    Obstacle o{t, x, y, s, r.next(), true};
    int id = (int)W.obstacles.size();
    W.obstacles.push_back(o);
    for (int dy = 0; dy < s; dy++) for (int dx = 0; dx < s; dx++) W.obst[(y + dy) * w + x + dx] = id;
    return true;
  }
  void removeOb(int id) {
    Obstacle& o = W.obstacles[id];
    for (int dy = 0; dy < o.size; dy++) for (int dx = 0; dx < o.size; dx++) { int j = (o.y + dy) * w + o.x + dx; if (W.obst[j] == id) W.obst[j] = -1; }
    o.alive = false;
  }
  bool roadTile(int x, int y, int k, bool bridge) {
    if (!inb(x, y)) return false;
    int i = y * w + x;
    if (W.tt[i] == T_WATER) { if (!bridge) return false; W.up[i] = 1; W.road[i] = (uint8_t)k; return true; }
    int o = W.obst[i];
    if (o >= 0) { if (obDef(W.obstacles[o].type).building) return false; removeOb(o); }
    if (W.trench[i] == 255) W.trench[i] = 0;
    W.road[i] = (uint8_t)k;
    return true;
  }
  static int sgn(int v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }
  void roadLine(int ax, int ay, int bx, int by, int k, bool bridge) {
    int x = ax, y = ay, guard = 0;
    roadTile(x, y, k, bridge);
    while ((x != bx || y != by) && guard++ < 3000) {
      int dx = bx - x, dy = by - y, px = sgn(dx), py = sgn(dy);
      int opts[3][2]; int n;
      bool horiz = std::abs(dx) > std::abs(dy);
      if (!horiz && std::abs(dx) == std::abs(dy)) horiz = r() < .5;
      int pyy = py ? py : 1, pxx = px ? px : 1;
      if (horiz) { int o[3][2] = {{px, 0}, {0, pyy}, {0, -pyy}}; for (int a = 0; a < 3; a++) { opts[a][0] = o[a][0]; opts[a][1] = o[a][1]; } n = 3; }
      else { int o[3][2] = {{0, py}, {pxx, 0}, {-pxx, 0}}; for (int a = 0; a < 3; a++) { opts[a][0] = o[a][0]; opts[a][1] = o[a][1]; } n = 3; }
      bool rr = r() < .1;
      if (rr && dx && dy) {
        int a0x = opts[0][0], a0y = opts[0][1];
        if (a0x) { opts[0][0] = 0; opts[0][1] = py; } else { opts[0][0] = px; opts[0][1] = 0; }
        opts[1][0] = a0x; opts[1][1] = a0y; n = 2;
      }
      bool moved = false;
      for (int a = 0; a < n; a++) {
        int ox = opts[a][0], oy = opts[a][1];
        if (!ox && !oy) continue;
        if (roadTile(x + ox, y + oy, k, bridge)) { x += ox; y += oy; moved = true; break; }
      }
      if (!moved) break;
    }
  }

  // ---- 언덕: 원본 genHills (별도 난수열 seed+'#hill') ----
  void genHills(const std::string& seed) {
    Mulberry hr(HashStr(seed + "#hill").next());
    Lattice L1(hr), L2(hr);
    double o1 = hr() * 500, o2 = hr() * 500;
    double bias = W.biome == Biome::Arid ? .03 : W.biome == Biome::Snow ? .015 : W.biome == Biome::Swamp ? -.07 : 0;
    int N = w * h;
    std::vector<int8_t> F(N, 0);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
      double n = L1.at(x * .032 + o1, y * .032 + o2) * .72 + L2.at(x * .085 + o2, y * .085 + o1) * .28;
      int ed = std::min(std::min(x, y), std::min(w - 1 - x, h - 1 - y));
      double fade = std::min(1.0, ed / 7.0), v = (n - .60 - bias) * fade;
      F[y * w + x] = v <= 0 ? 0 : v < .07 ? 1 : v < .15 ? 2 : 3;
    }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
      uint8_t k = W.tt[y * w + x];
      if (k == T_WATER || k == T_ICE)
        for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) { int a = x + dx, b = y + dy; if (a >= 0 && b >= 0 && a < w && b < h) F[b * w + a] = 0; }
    }
    std::vector<uint8_t> seen(N, 0); std::vector<int> st, comp;
    static const int D4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int s0 = 0; s0 < N; s0++) {
      if (!F[s0] || seen[s0]) continue;
      comp.assign(1, s0); seen[s0] = 1; st.assign(1, s0);
      while (!st.empty()) {
        int c = st.back(); st.pop_back(); int cx0 = c % w, cy0 = c / w;
        for (auto& d : D4) { int a = cx0 + d[0], b = cy0 + d[1]; if (a < 0 || b < 0 || a >= w || b >= h) continue; int j = b * w + a; if (F[j] && !seen[j]) { seen[j] = 1; comp.push_back(j); st.push_back(j); } }
      }
      if (comp.size() < 28) for (int j : comp) F[j] = 0;
    }
    bool any = false;
    for (int i = 0; i < N; i++) { W.lv[i] = (uint8_t)(GROUND_LV + 2 * F[i]); if (F[i]) any = true; }
    if (!any) { finalizeLayers(); return; }
    static const int D[4][3] = {{1, 0, 1}, {-1, 0, 2}, {0, 1, 3}, {0, -1, 4}};
    for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) {
      int i = y * w + x;
      if (W.tt[i] == T_WATER || W.tt[i] == T_ICE) continue;
      int c[4], nc = 0;
      for (auto& d : D) if (F[i + d[1] * w + d[0]] == F[i] + 1 && F[i] >= 0) c[nc++] = d[2];
      if (!nc || hsh(x * 3.1, y * 1.7) > .62) continue;
      W.sl[i] = (uint8_t)c[(int)(hsh(x, y * 5.3) * nc)];
    }
    for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) {
      int i = y * w + x;
      if (W.sl[i] || W.tt[i] == T_WATER || W.tt[i] == T_ICE) continue;
      bool upn = false;
      for (auto& d : D) if (F[i + d[1] * w + d[0]] == F[i] + 1 && !W.sl[i + d[1] * w + d[0]]) upn = true;
      if (upn && hsh(x * 2.9 + 7, y * 4.1) < .4) W.lv[i] = (uint8_t)(GROUND_LV + 2 * F[i] + 1);
    }
    for (int i = 0; i < N; i++) {
      int s = W.sl[i]; if (!s) continue;
      int o = s == 1 ? i + 1 : s == 2 ? i - 1 : s == 3 ? i + w : i - w;
      if (W.sl[o]) W.sl[i] = 0;
    }
    finalizeLayers();
  }
  void finalizeLayers() {
    W.hill = false;
    for (int i = 0; i < w * h; i++) if (W.lv[i] != GROUND_LV || W.sl[i]) { W.hill = true; break; }
  }

  struct Pt { int x, y, s; };
  bool gapOK(const std::vector<Pt>& hs, int x, int y, int sz) {
    for (auto& p : hs) if (std::max(std::max(x - (p.x + p.s), p.x - (x + sz)), std::max(y - (p.y + p.s), p.y - (y + sz))) < 1) return false;
    return true;
  }

  void genObjects(const Lattice& C, const Lattice& D, double o1, double o2, double o3, double fs) {
    const BiomeDef& BI = biomeDef(W.biome);
    const bool arid = W.biome == Biome::Arid;
    for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) {
      double f = C.at(x * fs + o3, y * fs + o1), rk = D.at(x * .09 + o2, y * .09 + o3);
      if (f > .57 && r() < (f - .5) * 1.95 * BI.tree) addOb(OB_TREE, x, y);
      else if (rk > (arid ? .64 : .73) && r() < (rk - .6) * .5 * BI.rock) addOb(OB_ROCK, x, y);
      else if (r() < .005) { bool tree = r() < (arid ? .35 : .82); addOb(tree ? OB_TREE : OB_ROCK, x, y); }
    }
    // 마을
    int nv = w / 13 + rint(0, 2);
    std::vector<std::pair<int, int>> VC;
    for (int k = 0; k < nv; k++) {
      int cx = rint(9, w - 10), cy = rint(9, h - 10);
      bool town = r() < .42;
      int R = town ? 9 : 6;
      std::vector<Pt> hs;
      for (int dy = -R - 1; dy <= R + 1; dy++) for (int dx = -R - 1; dx <= R + 1; dx++) {
        int xx = cx + dx, yy = cy + dy;
        if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
        int o = W.obst[yy * w + xx];
        if (o >= 0 && !obDef(W.obstacles[o].type).building) removeOb(o);
      }
      VC.push_back({cx, cy});
      if (town) { roadLine(cx - R - 1, cy, cx + R + 1, cy, 1, false); roadLine(cx, cy - R - 1, cx, cy + R + 1, 1, false); }
      else if (r() < .6) roadLine(cx - R, cy, cx + R, cy, 2, false);
      std::vector<ObType> plan;
      auto add = [&](ObType t, int n) { for (int j = 0; j < n; j++) plan.push_back(t); };
      if (town) {
        int n; n = rint(1, 3); add(OB_APARTMENT, n); n = rint(1, 2); add(OB_WAREHOUSE, n); n = rint(5, 8); add(OB_HOUSE, n);
        n = rint(2, 4); add(OB_SHED, n); n = rint(2, 4); add(OB_RUIN, n);
      } else {
        if (r() < .25) add(OB_WAREHOUSE, 1);
        int n; n = rint(4, 7); add(OB_HOUSE, n); n = rint(2, 4); add(OB_SHED, n); n = rint(0, 2); add(OB_RUIN, n);
      }
      for (ObType type : plan) {
        int sz = obDef(type).size;
        for (int t = 0; t < 70; t++) {
          double a1 = r(), a2 = r();
          int x = cx + jsRound((a1 + a2 - 1) * R) - (sz >> 1);
          double b1 = r(), b2 = r();
          int y = cy + jsRound((b1 + b2 - 1) * R) - (sz >> 1);
          if (!gapOK(hs, x, y, sz)) continue;
          if (addOb(type, x, y)) { hs.push_back({x, y, sz}); break; }
        }
      }
      int nf = rint(3, 8);
      for (int j = 0; j < nf; j++) {
        int x = cx + rint(-R - 1, R + 1);
        int y = cy + rint(-R - 1, R + 1);
        bool ib = inb(x, y), ok = ib && gapOK(hs, x, y, 1);
        if (!ok && ib && r() < .3) {
          bool inside = false;
          for (auto& p : hs) if (x >= p.x && x < p.x + p.s && y >= p.y && y < p.y + p.s) { inside = true; break; }
          ok = !inside;
        }
        if (ok) addOb(OB_FENCE, x, y);
      }
    }
    // 마을 사이 비포장도로 + 철로
    for (size_t i = 1; i < VC.size(); i++) {
      int bj = 0; double bd = 1e9;
      for (size_t j = 0; j < i; j++) { double d = jsHypot(VC[i].first - VC[j].first, VC[i].second - VC[j].second); if (d < bd) { bd = d; bj = (int)j; } }
      roadLine(VC[i].first, VC[i].second, VC[bj].first, VC[bj].second, 2, true);
    }
    {
      bool hz = r() < .5;
      int wp[5][2];
      for (int k = 0; k < 5; k++) {
        if (hz) { wp[k][0] = jsRound((w - 1) * k / 4.0); wp[k][1] = rint(jsRound(h * .2), jsRound(h * .8)); }
        else { wp[k][0] = rint(jsRound(w * .2), jsRound(w * .8)); wp[k][1] = jsRound((h - 1) * k / 4.0); }
      }
      for (int k = 0; k < 4; k++) roadLine(wp[k][0], wp[k][1], wp[k + 1][0], wp[k + 1][1], 3, true);
    }
    // 외딴 건물 · 울타리 선
    static const ObType ISO[5] = {OB_HOUSE, OB_SHED, OB_RUIN, OB_RUIN, OB_WAREHOUSE};
    for (int k = 0; k < w / 9; k++) { ObType tp = ISO[rint(0, 4)]; int x = rint(4, w - 8); int y = rint(4, h - 8); addOb(tp, x, y); }
    int nl = w / 12;
    for (int k = 0; k < nl; k++) {
      int x = rint(4, w - 5), y = rint(4, h - 5);
      int dx = r() < .5 ? 1 : 0, dy = 1 - dx, len = rint(4, 9);
      for (int j = 0; j < len; j++) { if (r() < .88) addOb(OB_FENCE, x, y); x += dx; y += dy; }
    }
  }

  void genBush() {
    Lattice L(r);
    double o1 = r() * 500, o2 = r() * 500;
    double thr = W.biome == Biome::Swamp ? .63 : W.biome == Biome::Arid ? .76 : W.biome == Biome::Snow ? .72 : .69;
    for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) {
      int i = y * w + x;
      if (W.obst[i] >= 0 || W.tt[i] == T_WATER || W.trench[i] || W.road[i] || W.up[i]) continue;  // (동굴 입구는 아직 없음)
      if (L.at(x * .12 + o1, y * .12 + o2) > thr && r() < .55) W.brush[i] = 1;
    }
  }

  void finish() {
    if (W.hill) {
      for (int i = 0; i < w * h; i++) if (W.sl[i]) { W.road[i] = 0; if (W.trench[i] == 255) W.trench[i] = 0; }
      for (size_t id = 0; id < W.obstacles.size(); id++) {
        Obstacle& o = W.obstacles[id];
        if (!o.alive) continue;
        bool bad = false;
        for (int dy = 0; dy < o.size && !bad; dy++) for (int dx = 0; dx < o.size; dx++) if (W.sl[(o.y + dy) * w + o.x + dx]) { bad = true; break; }
        if (bad || (o.size > 1 && !flatArea(o.x, o.y, o.size))) removeOb((int)id);
      }
      finalizeLayers();
    }
    for (int i = 0; i < w * h; i++) {
      int o = W.obst[i];
      W.block[i] = (o >= 0 && obDef(W.obstacles[o].type).block) ? 1 : 0;
    }
  }
};

}  // namespace

World generateWorld(const std::string& seed, int size, const std::string& biomeName, bool flat) {
  World W;
  W.init(size, size);
  const int w = size, h = size;
  Gen g(W, HashStr(seed).next());
  Mulberry& r = g.r;
  Biome bio;
  if (biomeName.empty() || !parseBiome(biomeName, bio)) bio = (Biome)(HashStr(seed + "#biome").next() % 4);
  W.biome = bio;
  Lattice A(r), B(r), C(r), D(r);
  double o1 = r() * 500, o2 = r() * 500, o3 = r() * 500;
  double fs = .07 + r() * .05;
  Mulberry wr(HashStr(seed + "#w").next());
  Lattice Wl(wr);
  double ow = wr() * 500;
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    int i = y * w + x;
    double m = A.at(x * .11 + o1, y * .11 + o2);
    double wv = Wl.at(x * .085 + ow, y * .085 + ow * .7);
    (void)B.at(x * .5 + o2, y * .5 + o3);  // 지면 질감(렌더링 전용)
    int kind = m > (bio == Biome::Swamp ? .56 : .6) ? 1 : 0;
    if (bio == Biome::Swamp && wv > .73) kind = 2;
    else if (bio == Biome::Snow && wv > .78) kind = 4;
    W.tt[i] = (uint8_t)kind;
    double q = r();
    W.dec[i] = kind >= 2 ? 0 : (q < .07 ? 1 : q < .1 ? 2 : 0);
  }
  if (bio == Biome::Swamp)
    for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) {
      int i = y * w + x;
      if (W.tt[i] == T_WATER) continue;
      if ((W.tt[i - 1] == T_WATER || W.tt[i + 1] == T_WATER || W.tt[i - w] == T_WATER || W.tt[i + w] == T_WATER) && r() < .55) W.dec[i] = 3;
    }
  if (!flat) g.genHills(seed);
  int nc = (int)std::floor(w * h / 160.0);
  for (int k = 0; k < nc; k++) {
    int cx = r.rint(2, w - 3), cy = r.rint(2, h - 3);
    if (W.tt[cy * w + cx] == T_WATER) continue;
    W.trench[cy * w + cx] = 255;
    if (r() < .5) {
      int dx = r() < .5 ? 1 : 0, dy = 1 - dx;
      if (W.tt[(cy + dy) * w + cx + dx] != T_WATER) W.trench[(cy + dy) * w + cx + dx] = 255;
    }
  }
  g.genObjects(C, D, o1, o2, o3, fs);
  g.genBush();
  g.finish();
  return W;
}

}  // namespace ch
