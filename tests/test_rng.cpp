// 원본 JS 와 같은 난수열인지(골든 값은 tests/golden/terrain.txt 의 RNG 줄)
#include "check.h"
#include "core/rng.h"
#include <fstream>
#include <sstream>
#include <string>
using namespace ch;
int main() {
  std::ifstream f(std::string(CH_GOLDEN_DIR) + "/terrain.txt");
  std::string line; int seen = 0;
  while (std::getline(f, line)) {
    std::istringstream ss(line); std::string tag, name; ss >> tag >> name;
    if (tag != "RNG") continue;
    seen++;
    if (name == "mulberry12345") {
      Mulberry r(12345);
      for (int i = 0; i < 5; i++) { double e; ss >> e; double g = r(); CHECK(std::abs(g - e) < 1e-15); }
    } else if (name == "hash참호전") {
      HashStr h("참호전");
      for (int i = 0; i < 3; i++) { unsigned long long e; ss >> e; CHECK(h.next() == (uint32_t)e); }
    } else if (name == "hashabc") {
      unsigned long long e; ss >> e; CHECK(HashStr("abc").next() == (uint32_t)e);
    }
  }
  CHECK(seen == 3);
  DONE();
}
