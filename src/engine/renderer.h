// OpenGL 3.3 렌더러: 지형 메시(층·경사·벽) + 인스턴스 프리미티브(나무·건물·병사) + 선택 표시.
#pragma once
#include "engine/camera.h"
#include "sim/sim.h"
#include <vector>

namespace ch {

struct Marker { float x, y, t; float r, g, b; };  // 이동 명령 표시 등(타일 좌표, 남은 시간)
struct DrawFrame {
  const Sim* sim = nullptr;
  const std::vector<int>* selected = nullptr;
  const std::vector<Marker>* markers = nullptr;
  bool box = false;
  float bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;  // 선택 상자(픽셀)
  int selTeam = 0;
};

class Renderer {
 public:
  ~Renderer();
  bool init(int width, int height);
  void resize(int width, int height);
  void buildWorld(const World& w);  // 지형 메시 + 정적 오브젝트 생성
  void draw(const Camera& cam, const DrawFrame& f);
  // 현재 화면을 RGB 로 읽는다(위가 첫 줄)
  std::vector<unsigned char> readPixels() const;
  int width() const { return W_; }
  int height() const { return H_; }

 private:
  struct Inst { float p[3], s[3], yaw, c[3]; };
  struct Prim { unsigned vao = 0, vbo = 0, ibo = 0; int verts = 0; size_t cap = 0; };
  void makePrim(Prim& p, const std::vector<float>& v);
  void drawInst(Prim& p, const std::vector<Inst>& list, bool dynamic);

  int W_ = 0, H_ = 0;
  unsigned progTerrain_ = 0, progInst_ = 0, progOverlay_ = 0, emptyVao_ = 0;
  unsigned terrVao_ = 0, terrVbo_ = 0; int terrVerts_ = 0;
  Prim cube_, cone_, pyr_, sphere_, ring_;
  std::vector<Inst> sCube_, sCone_, sPyr_, sSphere_;
  std::vector<Inst> dCube_, dSphere_, dRing_;
  std::vector<unsigned> instVbos_;
  unsigned sun_ = 0;
};

}  // namespace ch
