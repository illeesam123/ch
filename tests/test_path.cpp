#include "check.h"
#include "sim/pathfind.h"
#include <algorithm>
using namespace ch;
static World flat(int n) { World w; w.w = w.h = n; w.tt.assign(n * n, 0); w.dec = w.trench = w.brush = w.block = w.tt; return w; }
int main() {
  World w = flat(20);
  PathResult r = findPath(w, {1, 1, 10, 1});
  CHECK(r.found && r.cells.size() == 9 && r.cells.back() == 1 * 20 + 10);
  r = findPath(w, {1, 1, 1, 1}); CHECK(r.found && r.cells.empty());
  // 벽에 막히면 돌아간다 / 완전히 막히면 실패
  for (int y = 0; y < 19; y++) w.block[y * 20 + 8] = 1;
  r = findPath(w, {1, 1, 15, 1}); CHECK(r.found && r.cells.size() > 14);
  for (int y = 0; y < 20; y++) w.block[y * 20 + 8] = 1;
  r = findPath(w, {1, 1, 15, 1}); CHECK(!r.found);
  // 물은 비싸서 가능하면 돌아간다(비용 2.4배)
  World v = flat(20);
  for (int y = 0; y < 20; y++) for (int x = 8; x <= 10; x++) v.tt[y * 20 + x] = T_WATER;
  for (int x = 8; x <= 10; x++) v.tt[10 * 20 + x] = T_LAND;   // 마른 통로
  r = findPath(v, {2, 10, 17, 10});
  bool dry = true; for (int c : r.cells) if (c % 20 >= 8 && c % 20 <= 10 && v.tt[c] == T_WATER) dry = false;
  CHECK(r.found && dry);
  // 인접 목표(건물 옆)
  World a = flat(20);
  r = findPath(a, {1, 1, 10, 10, true, 2}); CHECK(r.found && !r.cells.empty());
  int lx = r.cells.back() % 20, ly = r.cells.back() / 20;
  CHECK(std::max({10 - lx, 0, lx - 11}) <= 1 && std::max({10 - ly, 0, ly - 11}) <= 1);
  DONE();
}
