#include "sim/world.h"
#include "core/rng.h"
#include <cmath>

namespace ch {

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
  if (trench[i] > 0) return 1.1;
  double bs = biomeDef(biome).speed;
  if (brush[i]) return bs * .62;
  uint8_t k = tt[i];
  return bs * (k == T_WATER ? .5 : k == T_ROUGH ? .88 : k == T_ICE ? 1.08 : 1.0);
}
double World::stepCost(int i) const {
  double c = trench[i] == 255 ? 3 : trench[i] > 0 ? .8 : 1;
  c *= tt[i] == T_WATER ? 2.4 : tt[i] == T_ROUGH ? 1.15 : 1;
  if (brush[i]) c *= 1.4;
  return c;
}

World generateWorld(const std::string& seed, int size, const std::string& biomeName) {
  World W;
  W.w = W.h = size;
  const int w = size, h = size, N = w * h;
  W.tt.assign(N, 0); W.dec.assign(N, 0); W.trench.assign(N, 0); W.brush.assign(N, 0); W.block.assign(N, 0);
  Mulberry r(HashStr(seed).next());
  Biome bio;
  if (biomeName.empty() || !parseBiome(biomeName, bio)) bio = (Biome)(HashStr(seed + "#biome").next() % 4);
  W.biome = bio;
  Lattice A(r), B(r), C(r), D(r);
  (void)C; (void)D;  // C·D 는 나무·바위 배치(다음 단계)에서 쓴다. 난수 소비 순서를 JS 와 맞추려고 먼저 뽑는다.
  double o1 = r() * 500, o2 = r() * 500, o3 = r() * 500;
  double fs = .07 + r() * .05; (void)fs;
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
  // 구덩이(폭발 자국)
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
  return W;
}

}  // namespace ch
