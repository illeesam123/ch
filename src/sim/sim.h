// 헤드리스 시뮬레이션: 병사 이동·소총 교전. 원본: src/sim/units.js · combat.js (핵심 규칙만).
#pragma once
#include "core/rng.h"
#include "sim/pathfind.h"
#include "sim/world.h"
#include <vector>

namespace ch {

constexpr double SPEED = 2.1;        // 병사 기본 이동 속도(칸/초)
struct Weapon { double dmg, interval, range, acc; };
constexpr Weapon RIFLE{14, .95, 8, .9};
constexpr double SOLDIER_HP = 150;

enum class UState { Idle, Move };

struct Unit {
  int id = 0, team = 0;
  double x = 0, y = 0, hp = SOLDIER_HP, cool = 0, face = 0;  // face: 바라보는 방향(라디안, atan2(dy,dx))
  bool dead = false;
  UState state = UState::Idle;
  std::vector<int> path;  // 남은 칸 경로(앞에서부터)
  size_t pathPos = 0;
};

struct SimStats { int kills[8] = {0}, lost[8] = {0}; };

class Sim {
 public:
  explicit Sim(World w, uint32_t seed = 1) : world(std::move(w)), rng(seed) {}
  World world;
  std::vector<Unit> units;
  double time = 0;
  SimStats stats;

  int spawn(int team, double x, double y);
  // (tx,ty) 칸으로 이동 명령. 길이 없으면 false.
  bool orderMove(int unitId, int tx, int ty);
  // 여러 병사를 한 칸 둘레의 빈 칸으로 흩어서 보낸다(원본 orderMove 의 링 배치). 명령을 받은 수를 돌려준다.
  int orderMoveGroup(const std::vector<int>& ids, int tx, int ty);
  void step(double dt);
  int alive(int team) const;
  Unit* find(int id);
  Unit* nearestEnemy(const Unit& u, double range);

 private:
  Mulberry rng;
  int nextId_ = 1;
};

}  // namespace ch
