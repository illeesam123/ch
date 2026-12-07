// JS 판과 같은 시드 → 같은 월드(타일·장식·참호·도로·다리·덤불·층·경사·장애물). 동굴(지하)층은 제외한 골든.
#include "check.h"
#include "sim/world.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <sstream>
#include <string>
using namespace ch;
static uint32_t fnv(const std::vector<uint8_t>& a) { uint32_t h = 2166136261u; for (uint8_t v : a) { h ^= v; h *= 16777619u; } return h; }
static uint32_t fnvInts(const std::vector<int>& a) {  // JS 의 fnv(Array<number>) — 값이 0..255 를 넘으면 JS 는 전체 값을 XOR 한다
  uint32_t h = 2166136261u; for (int v : a) { h ^= (uint32_t)v; h *= 16777619u; } return h; }
int main() {
  std::ifstream f(std::string(CH_GOLDEN_DIR) + "/terrain.txt");
  std::string line; int n = 0, bad = 0;
  while (std::getline(f, line)) {
    std::istringstream ss(line); std::string tag, seed, biome, cnt; int size, flat, nobs, hill; unsigned long long ht, hd, htr, hro, hup, hbr, hlv, hsl, hob;
    ss >> tag; if (tag != "WORLD") continue;
    ss >> seed >> biome >> size >> flat >> ht >> hd >> cnt >> htr >> hro >> hup >> hbr >> hlv >> hsl >> hob >> nobs >> hill;
    World w = generateWorld(seed, size, biome, flat != 0);
    int c[5] = {0};
    for (uint8_t k : w.tt) c[k]++;
    char buf[64]; std::snprintf(buf, sizeof buf, "%d,%d,%d,%d,%d", c[0], c[1], c[2], c[3], c[4]);
    std::vector<int> ob;
    {
      std::vector<std::array<int, 3>> v;
      for (auto& o : w.obstacles) if (o.alive) v.push_back({o.y, o.x, (int)o.type});
      std::sort(v.begin(), v.end());
      for (auto& a : v) { ob.push_back(a[0]); ob.push_back(a[1]); ob.push_back(a[2]); }
      if ((int)v.size() != nobs) { std::printf("  obstacle count %zu != %d\n", v.size(), nobs); }
    }
    struct { const char* name; bool ok; } checks[] = {
      {"tt", fnv(w.tt) == (uint32_t)ht}, {"dec", fnv(w.dec) == (uint32_t)hd}, {"cnt", cnt == buf},
      {"trench", fnv(w.trench) == (uint32_t)htr}, {"road", fnv(w.road) == (uint32_t)hro}, {"up", fnv(w.up) == (uint32_t)hup},
      {"brush", fnv(w.brush) == (uint32_t)hbr}, {"lv", fnv(w.lv) == (uint32_t)hlv}, {"sl", fnv(w.sl) == (uint32_t)hsl},
      {"obstacles", fnvInts(ob) == (uint32_t)hob && (int)ob.size() / 3 == nobs}, {"hill", (int)w.hill == hill}};
    for (auto& k : checks) { CHECK(k.ok); if (!k.ok) { bad++; std::printf("  mismatch [%s] %s %s %d flat=%d\n", k.name, seed.c_str(), biome.c_str(), size, flat); } }
    n++;
  }
  CHECK(n == 64);
  (void)bad;
  DONE();
}
