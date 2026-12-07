// JS 판과 같은 시드 → 같은 지형(타일 종류·장식 해시와 종류별 개수)
#include "check.h"
#include "sim/world.h"
#include <fstream>
#include <sstream>
#include <string>
using namespace ch;
static uint32_t fnv(const std::vector<uint8_t>& a) { uint32_t h = 2166136261u; for (uint8_t v : a) { h ^= v; h *= 16777619u; } return h; }
int main() {
  std::ifstream f(std::string(CH_GOLDEN_DIR) + "/terrain.txt");
  std::string line; int n = 0;
  while (std::getline(f, line)) {
    std::istringstream ss(line); std::string tag, seed, biome, cnt; int size; unsigned long long ht, hd;
    ss >> tag; if (tag != "TT") continue;
    ss >> seed >> biome >> size >> ht >> hd >> cnt;
    World w = generateWorld(seed, size, biome);
    int c[5] = {0};
    for (uint8_t k : w.tt) c[k]++;
    char buf[64]; std::snprintf(buf, sizeof buf, "%d,%d,%d,%d,%d", c[0], c[1], c[2], c[3], c[4]);
    bool ok = fnv(w.tt) == (uint32_t)ht;
    if (!ok) std::printf("  tt mismatch %s %s %d\n", seed.c_str(), biome.c_str(), size);
    CHECK(ok); CHECK(cnt == buf);
    bool okd = fnv(w.dec) == (uint32_t)hd;
    if (!okd) std::printf("  dec mismatch %s %s %d\n", seed.c_str(), biome.c_str(), size);
    CHECK(okd);
    n++;
  }
  CHECK(n == 32);
  DONE();
}
