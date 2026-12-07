// 헤드리스 전투 시뮬레이터: chsim_cli [seed] [size] [biome] [병사수/팀]
#include "sim/sim.h"
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace ch;
int main(int argc, char** argv) {
  std::string seed = argc > 1 ? argv[1] : "alpha", biome = argc > 3 ? argv[3] : "";
  int size = argc > 2 ? atoi(argv[2]) : 96, n = argc > 4 ? atoi(argv[4]) : 12;
  Sim sim(generateWorld(seed, size, biome), 7);
  int w = sim.world.w;
  std::vector<int> a, b;
  for (int i = 0; i < n; i++) {
    a.push_back(sim.spawn(0, 8 + (i % 4), w / 2 - 4 + i / 4 + .5));
    b.push_back(sim.spawn(1, w - 9 - (i % 4), w / 2 - 4 + i / 4 + .5));
  }
  for (int id : a) sim.orderMove(id, w - 10, w / 2);
  for (int id : b) sim.orderMove(id, 9, w / 2);
  const double dt = 1.0 / 30;
  while (sim.time < 300 && sim.alive(0) && sim.alive(1)) sim.step(dt);
  printf("seed=%s size=%d t=%.1fs  team0 alive=%d  team1 alive=%d  kills=%d/%d\n", seed.c_str(), size, sim.time, sim.alive(0), sim.alive(1), sim.stats.kills[0], sim.stats.kills[1]);
}
