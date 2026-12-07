// 월드 격자 + 시드 기반 지형 생성. 원본: src/world/map.js 의 newGame/genMap(평지 모드).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace ch {

enum Tile : uint8_t { T_LAND = 0, T_ROUGH = 1, T_WATER = 2, T_ICE = 4 };
enum class Biome { Plain, Swamp, Snow, Arid };

struct BiomeDef { const char* name; double speed, dig, tree, rock; };
const BiomeDef& biomeDef(Biome b);
bool parseBiome(const std::string& s, Biome& out);

struct World {
  int w = 0, h = 0;
  Biome biome = Biome::Plain;
  std::vector<uint8_t> tt;      // 지형 종류(Tile)
  std::vector<uint8_t> dec;     // 장식(0 없음 · 1/2 풀 · 3 습지)
  std::vector<uint8_t> trench;  // 0 없음 · 1.. 참호 · 255 구덩이(폭발 자국)
  std::vector<uint8_t> brush;   // 덤불(이동 느림 · 은폐)
  std::vector<uint8_t> block;   // 이동 불가 장애물(바위·건물)
  int N() const { return w * h; }
  bool inb(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
  int idx(int x, int y) const { return y * w + x; }
  bool passable(int x, int y) const { return inb(x, y) && !block[idx(x, y)]; }
  // JS terrainSpeed(): 병사 이동 배율
  double terrainSpeed(double x, double y) const;
  // JS findPath 의 칸 이동 비용 배율
  double stepCost(int i) const;
};

// seedStr + (옵션)biome 으로 월드 생성. biome 이 비면 시드에서 고른다.
World generateWorld(const std::string& seed, int size, const std::string& biome = "");

}  // namespace ch
