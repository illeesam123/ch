// 월드 격자 + 시드 기반 지형 생성. 원본: src/world/map.js 의 newGame/genMap(평지 모드).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace ch {

enum Tile : uint8_t { T_LAND = 0, T_ROUGH = 1, T_WATER = 2, T_ICE = 4 };
enum ObType : uint8_t { OB_TREE, OB_ROCK, OB_HOUSE, OB_SHED, OB_RUIN, OB_WAREHOUSE, OB_APARTMENT, OB_FENCE, OB__COUNT };
struct ObDef { const char* name; int size; bool building, block; };
const ObDef& obDef(ObType t);
struct Obstacle { ObType type; int x, y, size; double v; bool alive = true; };

constexpr int GROUND_LV = 6;  // 지면 층(언덕은 +2씩, 반층은 +1)
constexpr double LV_UNIT = .3;  // 한 층(lv 1)의 3D 높이(타일 한 변 = 1)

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
  std::vector<uint8_t> block;   // 이동 불가 장애물(바위·건물) — finalize() 가 채운다
  std::vector<uint8_t> road;    // 0 없음 · 1 포장 · 2 비포장 · 3 철로
  std::vector<uint8_t> up;      // 1 = 다리(물 위를 걸을 수 있음)
  std::vector<uint8_t> lv, sl;  // 층(GROUND_LV 기준) · 경사 방향(1 +x, 2 -x, 3 +y, 4 -y)
  std::vector<int> obst;        // 칸 → obstacles 인덱스(-1 없음)
  std::vector<Obstacle> obstacles;
  bool hill = false;
  int N() const { return w * h; }
  // 빈(평지) 월드로 초기화
  void init(int width, int height) {
    w = width; h = height; int n = w * h;
    tt.assign(n, 0); dec.assign(n, 0); trench.assign(n, 0); brush.assign(n, 0); block.assign(n, 0);
    road.assign(n, 0); up.assign(n, 0); lv.assign(n, GROUND_LV); sl.assign(n, 0); obst.assign(n, -1);
    obstacles.clear(); hill = false;
  }
  bool inb(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
  int idx(int x, int y) const { return y * w + x; }
  bool passable(int x, int y) const { return inb(x, y) && !block[idx(x, y)]; }
  // 타일 윗면 네 꼭짓점의 3D 높이: [0]=(x,y) [1]=(x+1,y) [2]=(x+1,y+1) [3]=(x,y+1).
  // 층·경사·물(낮음)·참호(파임)를 반영한다. 렌더러와 시뮬(병사 높이)이 같은 값을 쓴다.
  void cornerHeights(int x, int y, double out[4]) const;
  // 월드 좌표 (x,y)의 지표 높이(타일 안에서 쌍선형 보간)
  double groundHeight(double x, double y) const;
  // JS terrainSpeed(): 병사 이동 배율
  double terrainSpeed(double x, double y) const;
  // JS findPath 의 칸 이동 비용 배율
  double stepCost(int i) const;
};

// seedStr + (옵션)biome 으로 월드 생성. biome 이 비면 시드에서 고른다.
// flat=true 면 언덕 없이(원본 cfg.flat). 지하(동굴)층은 아직 이식하지 않았다.
World generateWorld(const std::string& seed, int size, const std::string& biome = "", bool flat = false);

}  // namespace ch
