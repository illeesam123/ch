#include "check.h"
#include "sim/sim.h"
using namespace ch;
static World flat(int n) { World w; w.w = w.h = n; w.tt.assign(n * n, 0); w.dec = w.trench = w.brush = w.block = w.tt; return w; }
static int run(int na, int nb, uint32_t seed, double* t = nullptr) {
  Sim s(flat(40), seed);
  for (int i = 0; i < na; i++) s.spawn(0, 10 + i % 3 * .6, 20 + i / 3 * .6);
  for (int i = 0; i < nb; i++) s.spawn(1, 16 + i % 3 * .6, 20 + i / 3 * .6);
  while (s.time < 120 && s.alive(0) && s.alive(1)) s.step(1.0 / 30);
  if (t) *t = s.time;
  return s.alive(0) - s.alive(1);
}
int main() {
  // 사거리 밖에서는 쏘지 않고, 사거리 안이면 교전이 일어난다
  { Sim s(flat(40), 1); s.spawn(0, 5, 5); s.spawn(1, 30, 30); for (int i = 0; i < 60; i++) s.step(1.0 / 30); CHECK(s.stats.kills[0] == 0 && s.units[1].hp == SOLDIER_HP); }
  { Sim s(flat(40), 1); s.spawn(0, 5, 5); s.spawn(1, 9, 5); for (int i = 0; i < 30 * 30; i++) s.step(1.0 / 30); CHECK(s.alive(0) + s.alive(1) == 1); }
  // 수가 많은 쪽이 이긴다
  int wins = 0; for (uint32_t sd = 1; sd <= 20; sd++) if (run(12, 6, sd) > 0) wins++;
  CHECK(wins >= 19);
  // 같은 시드는 같은 결과(결정론)
  double t1, t2; int a = run(8, 8, 5, &t1), b = run(8, 8, 5, &t2); CHECK(a == b && t1 == t2);
  // 이동: 느린 지형(물)에서는 같은 거리를 더 오래 걸린다
  { World w = flat(40); Sim s(w, 1); s.spawn(0, 2.5, 2.5); s.orderMove(1, 22, 2); double t = 0; while (s.units[0].state == UState::Move) { s.step(1.0 / 30); t = s.time; }
    World v = flat(40); for (int y = 0; y < 40; y++) for (int x = 6; x < 18; x++) v.tt[y * 40 + x] = T_WATER;
    Sim s2(v, 1); s2.spawn(0, 2.5, 2.5); s2.orderMove(1, 22, 2); double t2b = 0; while (s2.units[0].state == UState::Move) { s2.step(1.0 / 30); t2b = s2.time; }
    CHECK(t > 8 && t2b > t * 1.3); }
  DONE();
}
