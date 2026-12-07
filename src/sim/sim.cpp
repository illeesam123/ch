#include "sim/sim.h"
#include <cmath>

namespace ch {

int Sim::spawn(int team, double x, double y) {
  Unit u; u.id = nextId_++; u.team = team; u.x = x; u.y = y;
  units.push_back(u);
  return u.id;
}
Unit* Sim::find(int id) { for (auto& u : units) if (u.id == id) return &u; return nullptr; }
int Sim::alive(int team) const { int n = 0; for (auto& u : units) if (!u.dead && u.team == team) n++; return n; }

bool Sim::orderMove(int id, int tx, int ty) {
  Unit* u = find(id);
  if (!u || u->dead) return false;
  PathQuery q{(int)std::floor(u->x), (int)std::floor(u->y), tx, ty};
  PathResult r = findPath(world, q);
  if (!r.found) return false;
  u->path = std::move(r.cells); u->pathPos = 0;
  u->state = u->path.empty() ? UState::Idle : UState::Move;
  return true;
}

Unit* Sim::nearestEnemy(const Unit& u, double range) {
  Unit* best = nullptr; double bd = range * range;
  for (auto& e : units) {
    if (e.dead || e.team == u.team) continue;
    double d = (e.x - u.x) * (e.x - u.x) + (e.y - u.y) * (e.y - u.y);
    if (d <= bd) { bd = d; best = &e; }
  }
  return best;
}

void Sim::step(double dt) {
  time += dt;
  for (auto& u : units) {
    if (u.dead) continue;
    // ── 이동 ──
    if (u.state == UState::Move && u.pathPos < u.path.size()) {
      int ni = u.path[u.pathPos];
      double nx = ni % world.w + .5, ny = ni / world.w + .5, dx = nx - u.x, dy = ny - u.y, d = std::hypot(dx, dy);
      double step = SPEED * dt * world.terrainSpeed(u.x, u.y);
      if (d <= step) { u.x = nx; u.y = ny; if (++u.pathPos >= u.path.size()) { u.state = UState::Idle; u.path.clear(); u.pathPos = 0; } }
      else { u.x += dx / d * step; u.y += dy / d * step; }
    }
    // ── 사격: 사거리 안의 가장 가까운 적 ──
    if (u.cool > 0) u.cool -= dt;
    if (u.cool <= 0) {
      Unit* e = nearestEnemy(u, RIFLE.range);
      if (e) {
        u.cool = RIFLE.interval;
        if (rng() < RIFLE.acc) {
          e->hp -= RIFLE.dmg;
          if (e->hp <= 0 && !e->dead) { e->dead = true; e->hp = 0; stats.kills[u.team & 7]++; stats.lost[e->team & 7]++; }
        }
      }
    }
  }
}

}  // namespace ch
