// 8방향 A* — 원본 findPath(src/world/map.js)와 같은 비용 모델(참호·물·거친 땅·덤불).
#pragma once
#include "sim/world.h"
#include <vector>

namespace ch {

struct PathQuery {
  int sx, sy, gx, gy;
  bool adjacent = false;  // true 면 목표 칸 '옆'까지(건물 주둔 등)
  int goalSize = 1;       // adjacent 일 때 목표 한 변 길이
};

// 칸 인덱스(y*w+x) 목록(시작 칸 제외). 이미 도착했으면 빈 벡터, 길이 없으면 found=false.
struct PathResult { bool found = false; std::vector<int> cells; double cost = 0; };

PathResult findPath(const World& w, const PathQuery& q, const std::vector<uint8_t>* extraBlock = nullptr);

}  // namespace ch
