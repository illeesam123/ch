#include "sim/pathfind.h"
#include <algorithm>
#include <cmath>
#include <queue>

namespace ch {

PathResult findPath(const World& W, const PathQuery& q, const std::vector<uint8_t>* extra) {
  PathResult R;
  const int w = W.w, N = W.N(), gs = q.goalSize;
  const int st = q.sy * w + q.sx, gi = q.gy * w + q.gx;
  auto isGoal = [&](int i) {
    if (!q.adjacent) return i == gi;
    int x = i % w, y = i / w;
    int ddx = std::max({q.gx - x, 0, x - (q.gx + gs - 1)}), ddy = std::max({q.gy - y, 0, y - (q.gy + gs - 1)});
    return std::max(ddx, ddy) == 1;
  };
  if (!W.inb(q.sx, q.sy) || !W.inb(q.gx, q.gy)) return R;
  if (isGoal(st)) { R.found = true; return R; }
  auto pass = [&](int i) { return !W.block[i] && !(extra && (*extra)[i]); };
  auto hh = [&](int x, int y) {
    double dx = std::abs(x - q.gx), dy = std::abs(y - q.gy);
    return std::max(0.0, (dx + dy) - .586 * std::min(dx, dy) - (q.adjacent ? gs : 0));
  };
  std::vector<double> g(N, 1e18);
  std::vector<int> par(N, -1);
  std::vector<uint8_t> closed(N, 0);
  using QE = std::pair<double, int>;
  std::priority_queue<QE, std::vector<QE>, std::greater<QE>> pq;
  g[st] = 0; pq.push({hh(q.sx, q.sy), st});
  static const int D8[8][3] = {{1, 0, 100}, {-1, 0, 100}, {0, 1, 100}, {0, -1, 100}, {1, 1, 141}, {1, -1, 141}, {-1, 1, 141}, {-1, -1, 141}};
  int goal = -1;
  while (!pq.empty()) {
    int c = pq.top().second; pq.pop();
    if (closed[c]) continue;
    closed[c] = 1;
    if (isGoal(c)) { goal = c; break; }
    int cx = c % w, cy = c / w;
    for (auto& d : D8) {
      int nx = cx + d[0], ny = cy + d[1];
      if (!W.inb(nx, ny)) continue;
      int n = ny * w + nx;
      if (!(pass(n) || (!q.adjacent && n == gi))) continue;
      if (d[0] && d[1] && (!pass(cy * w + nx) || !pass(ny * w + cx))) continue;  // 모서리 끼어들기 금지
      double ng = g[c] + d[2] / 100.0 * W.stepCost(n);
      if (ng < g[n]) { g[n] = ng; par[n] = c; pq.push({ng + hh(nx, ny), n}); }
    }
  }
  if (goal < 0) return R;
  for (int c = goal; c != st && c >= 0; c = par[c]) R.cells.push_back(c);
  std::reverse(R.cells.begin(), R.cells.end());
  R.found = true; R.cost = g[goal];
  return R;
}

}  // namespace ch
