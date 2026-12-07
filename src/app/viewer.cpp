// 참호전 3D 뷰어: 지형·병사 렌더링, 선택(클릭/드래그), 우클릭 이동 명령.
//   chviewer [--seed S] [--size N] [--biome plain|swamp|snow|arid] [--flat] [--units N] [--w W --h H]
//            [--shot out.ppm --frames N] [--demo] [--selftest]
// 조작: 좌클릭/드래그=선택, 우클릭=이동, WASD/방향키=이동, 휠=확대, 가운데 드래그/Q·E=회전, 스페이스=일시정지, +/-=배속, R=새 맵, Esc=종료
#include "engine/gl.h"
#include "engine/renderer.h"
#include "sim/sim.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

using namespace ch;

struct Viewer {
  std::unique_ptr<Sim> sim;
  Camera cam;
  Renderer rend;
  std::vector<int> selected;
  std::vector<Marker> markers;
  std::string seed = "alpha", biome;
  int size = 96, perTeam = 12, W = 1280, H = 720;
  bool flat = false;
  double enemyTimer = 0;

  static bool freeSpot(const World& w, int x, int y) { return w.passable(x, y) && w.tt[w.idx(x, y)] != T_WATER && w.trench[w.idx(x, y)] != 255; }
  bool findSpot(int cx, int cy, int& ox, int& oy, std::vector<char>& used) {
    for (int r = 0; r < 20; r++) for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) {
      if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
      int x = cx + dx, y = cy + dy;
      if (!sim->world.inb(x, y) || !freeSpot(sim->world, x, y) || used[y * sim->world.w + x]) continue;
      used[y * sim->world.w + x] = 1; ox = x; oy = y; return true;
    }
    return false;
  }
  void newGame() {
    sim = std::make_unique<Sim>(generateWorld(seed, size, biome, flat), 7);
    const World& w = sim->world;
    std::vector<char> used(w.N(), 0);
    selected.clear(); markers.clear();
    for (int t = 0; t < 2; t++) for (int i = 0; i < perTeam; i++) {
      int x, y;
      if (findSpot(t == 0 ? 10 + i % 4 : w.w - 11 - i % 4, w.h / 2 - 3 + i / 4, x, y, used)) sim->spawn(t, x + .5, y + .5);
    }
    for (auto& u : sim->units) u.face = u.team == 0 ? 0 : 3.14159265;
    float cx = 0, cy = 0; int n = 0;
    for (auto& u : sim->units) if (u.team == 0) { cx += (float)u.x; cy += (float)u.y; n++; }
    cam.tx = n ? cx / n : w.w / 2.f; cam.ty = n ? cy / n : w.h / 2.f;
    cam.th = (float)w.groundHeight(cam.tx, cam.ty);
    rend.buildWorld(w);
  }
  // ── 좌표 변환·피킹 ──
  bool project(double x, double y, double h, float& sx, float& sy) const {
    float o[4]; cam.viewProj().transform((float)x, (float)h, (float)y, o);
    if (o[3] <= 1e-4f) return false;
    sx = (o[0] / o[3] * .5f + .5f) * W; sy = (1 - (o[1] / o[3] * .5f + .5f)) * H;
    return true;
  }
  bool groundHit(float sx, float sy, double& gx, double& gy) const {
    Mat4 inv; if (!cam.viewProj().inverse(inv)) return false;
    float nx = sx / W * 2 - 1, ny = 1 - sy / H * 2, a[4], b[4];
    inv.transform(nx, ny, -1, a); inv.transform(nx, ny, 1, b);
    Vec3 p0{a[0] / a[3], a[1] / a[3], a[2] / a[3]}, p1{b[0] / b[3], b[1] / b[3], b[2] / b[3]};
    Vec3 d = normalize(p1 - p0);
    const World& w = sim->world;
    float t = 0, prevT = 0;
    for (; t < 300; t += .15f) {
      Vec3 p = p0 + d * t;
      if (p.x < 0 || p.z < 0 || p.x >= w.w || p.z >= w.h) { prevT = t; continue; }
      if (p.y <= w.groundHeight(p.x, p.z)) {
        float lo = prevT, hi = t;
        for (int k = 0; k < 20; k++) { float m = (lo + hi) / 2; Vec3 q = p0 + d * m; if (q.y <= w.groundHeight(q.x, q.z)) hi = m; else lo = m; }
        Vec3 q = p0 + d * hi; gx = q.x; gy = q.z; return true;
      }
      prevT = t;
    }
    return false;
  }
  // ── 입력 동작 ──
  void select(const std::vector<int>& ids, bool additive) {
    if (!additive) selected.clear();
    for (int id : ids) if (std::find(selected.begin(), selected.end(), id) == selected.end()) selected.push_back(id);
  }
  void leftClick(float sx, float sy, bool additive = false) {
    int best = -1; float bd = 28 * 28;   // 화면 28픽셀 안에서 가장 가까운 아군
    for (auto& u : sim->units) {
      if (u.dead || u.team != 0) continue;
      float px, py; if (!project(u.x, u.y, sim->world.groundHeight(u.x, u.y) + .3, px, py)) continue;
      float d = (px - sx) * (px - sx) + (py - sy) * (py - sy);
      if (d < bd) { bd = d; best = u.id; }
    }
    if (best >= 0) select({best}, additive); else if (!additive) selected.clear();
  }
  void boxSelect(float x0, float y0, float x1, float y1, bool additive = false) {
    if (x0 > x1) std::swap(x0, x1); if (y0 > y1) std::swap(y0, y1);
    std::vector<int> ids;
    for (auto& u : sim->units) {
      if (u.dead || u.team != 0) continue;
      float px, py; if (!project(u.x, u.y, sim->world.groundHeight(u.x, u.y) + .3, px, py)) continue;
      if (px >= x0 && px <= x1 && py >= y0 && py <= y1) ids.push_back(u.id);
    }
    select(ids, additive);
  }
  int rightClick(float sx, float sy) {
    double gx, gy;
    if (selected.empty() || !groundHit(sx, sy, gx, gy)) return 0;
    int tx = (int)std::floor(gx), ty = (int)std::floor(gy);
    int n = sim->orderMoveGroup(selected, tx, ty);
    if (n) markers.push_back({tx + .5f, ty + .5f, 1.f, .3f, 1.f, .4f});
    return n;
  }
  void update(double dt) {
    sim->step(dt);
    for (auto& m : markers) m.t -= (float)dt * 1.2f;
    markers.erase(std::remove_if(markers.begin(), markers.end(), [](const Marker& m) { return m.t <= 0; }), markers.end());
    selected.erase(std::remove_if(selected.begin(), selected.end(), [&](int id) { Unit* u = sim->find(id); return !u || u->dead; }), selected.end());
    // 적 진영: 사거리 밖이라도 가까운 아군이 보이면 다가간다(임시 행동, AI 이식 전)
    enemyTimer += dt;
    if (enemyTimer >= 1.0) {
      enemyTimer = 0;
      for (auto& u : sim->units) {
        if (u.dead || u.team != 1 || u.state != UState::Idle) continue;
        Unit* tg = nullptr; double bd = 18 * 18;
        for (auto& e : sim->units) if (!e.dead && e.team == 0) { double d = (e.x - u.x) * (e.x - u.x) + (e.y - u.y) * (e.y - u.y); if (d < bd) { bd = d; tg = &e; } }
        if (tg && bd > 6 * 6) sim->orderMove(u.id, (int)tg->x, (int)tg->y);
      }
    }
  }
  void render(int selTeam = 0, bool box = false, float bx0 = 0, float by0 = 0, float bx1 = 0, float by1 = 0) {
    cam.aspect = (float)W / H;
    DrawFrame f; f.sim = sim.get(); f.selected = &selected; f.markers = &markers; f.selTeam = selTeam;
    f.box = box; f.bx0 = bx0; f.by0 = by0; f.bx1 = bx1; f.by1 = by1;
    rend.draw(cam, f);
  }
};

static bool writePPM(const char* path, const std::vector<unsigned char>& px, int w, int h) {
  FILE* f = std::fopen(path, "wb"); if (!f) return false;
  std::fprintf(f, "P6\n%d %d\n255\n", w, h); std::fwrite(px.data(), 1, px.size(), f); std::fclose(f); return true;
}

// 윈도우 없이 입력 로직만 검증(렌더러는 실제 GL 컨텍스트에서 돈다)
static int selfTest(Viewer& v) {
  int fail = 0;
  auto check = [&](bool ok, const char* what) { std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what); if (!ok) fail++; };
  v.cam.aspect = (float)v.W / v.H;
  // 1) 투영한 병사 위치를 클릭하면 그 병사가 선택된다
  Unit* u0 = nullptr; for (auto& u : v.sim->units) if (u.team == 0) { u0 = &u; break; }
  float sx, sy; bool vis = v.project(u0->x, u0->y, v.sim->world.groundHeight(u0->x, u0->y) + .3, sx, sy);
  check(vis, "병사가 화면에 투영됨");
  v.leftClick(sx + 3, sy - 2);
  check(v.selected.size() == 1 && v.selected[0] == u0->id, "좌클릭 → 해당 병사 1명 선택");
  // 2) 화면 전체 드래그 → 아군 전원 선택(적은 제외)
  v.boxSelect(0, 0, (float)v.W, (float)v.H);
  int mine = v.sim->alive(0);
  check((int)v.selected.size() == mine, "상자 선택 → 보이는 아군 전원");
  for (int id : v.selected) if (v.sim->find(id)->team != 0) { check(false, "적 병사가 선택됨"); break; }
  // 3) 지면 피킹: 투영한 지면 점을 다시 역투영하면 같은 타일
  double gx, gy; bool ok = v.groundHit((float)v.W / 2, (float)v.H / 2, gx, gy);
  float cx, cy; v.project(gx, gy, v.sim->world.groundHeight(gx, gy), cx, cy);
  check(ok && std::fabs(cx - v.W / 2.f) < 2 && std::fabs(cy - v.H / 2.f) < 2, "화면 중앙 피킹 → 투영하면 같은 화면 점");
  // 4) 우클릭 이동: 화면 점을 지면 타일로 바꿔 명령 → 시뮬을 돌리면 도착
  v.boxSelect(0, 0, (float)v.W, (float)v.H);
  std::vector<int> two(v.selected.begin(), v.selected.begin() + 2); v.selected = two;
  int tx0 = (int)v.cam.tx, ty0 = (int)v.cam.ty;
  float px, py; v.project(tx0 + .5, ty0 + .5, v.sim->world.groundHeight(tx0 + .5, ty0 + .5), px, py);
  int n = v.rightClick(px, py);
  check(n == 2, "우클릭 → 선택 병사 2명 이동 명령 수락");
  for (int i = 0; i < 30 * 40; i++) v.update(1.0 / 30);
  bool arrived = true;
  for (int id : two) { Unit* u = v.sim->find(id); if (!u || u->dead) continue; if (std::hypot(u->x - (tx0 + .5), u->y - (ty0 + .5)) > 4.5) arrived = false; }
  check(arrived, "40초 시뮬 후 목표 근처 도착(그룹 링 배치 반경 내)");
  return fail;
}

int main(int argc, char** argv) {
  Viewer v; const char* shot = nullptr; int frames = 0; bool demo = false, selftest = false;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i]; auto nx = [&]() { return i + 1 < argc ? argv[++i] : ""; };
    if (a == "--seed") v.seed = nx(); else if (a == "--size") v.size = atoi(nx()); else if (a == "--biome") v.biome = nx();
    else if (a == "--flat") v.flat = true; else if (a == "--units") v.perTeam = atoi(nx());
    else if (a == "--w") v.W = atoi(nx()); else if (a == "--h") v.H = atoi(nx());
    else if (a == "--shot") shot = nx(); else if (a == "--frames") frames = atoi(nx());
    else if (a == "--demo") demo = true; else if (a == "--selftest") selftest = true;
  }
  if (SDL_Init(SDL_INIT_VIDEO) != 0) { std::fprintf(stderr, "SDL 초기화 실패: %s\n", SDL_GetError()); return 2; }
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
  SDL_Window* win = SDL_CreateWindow("참호전 3D", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, v.W, v.H, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
  if (!win) { std::fprintf(stderr, "창 생성 실패: %s\n", SDL_GetError()); return 2; }
  SDL_GLContext ctx = SDL_GL_CreateContext(win);
  if (!ctx) { std::fprintf(stderr, "GL 3.3 컨텍스트 실패: %s\n", SDL_GetError()); return 2; }
  if (!gl::load(SDL_GL_GetProcAddress)) return 2;
  std::printf("GL %s / %s\n", gl::GetString(gl::VERSION), gl::GetString(gl::RENDERER));
  SDL_GL_SetSwapInterval(1);
  if (!v.rend.init(v.W, v.H)) return 2;
  v.newGame();

  if (selftest) { int f = selfTest(v); v.render(); std::printf("%s\n", f ? "selftest FAILED" : "selftest OK"); return f ? 1 : 0; }
  if (demo) { v.boxSelect(0, 0, (float)v.W, (float)v.H); float cx, cy; v.cam.aspect = (float)v.W / v.H;
    float px, py; v.project(v.sim->world.w * .75, v.sim->world.h / 2.0, v.sim->world.groundHeight(v.sim->world.w * .75, v.sim->world.h / 2.0), px, py); (void)cx; (void)cy;
    v.sim->orderMoveGroup(v.selected, v.sim->world.w * 3 / 4, v.sim->world.h / 2); v.cam.dist = 34; v.cam.tx = v.sim->world.w * .42f; v.cam.ty = v.sim->world.h * .5f; v.cam.th = (float)v.sim->world.groundHeight(v.cam.tx, v.cam.ty); }
  if (shot) {
    for (int i = 0; i < frames; i++) v.update(1.0 / 30);
    v.render(0, demo, 0, 0, 0, 0);
    if (demo) { v.render(0, false); }
    auto px = v.rend.readPixels();
    bool ok = writePPM(shot, px, v.rend.width(), v.rend.height());
    std::printf("스크린샷 %s (%dx%d, %s)\n", shot, v.rend.width(), v.rend.height(), ok ? "저장됨" : "실패");
    return ok ? 0 : 1;
  }

  // ── 대화형 루프 ──
  bool run = true, paused = false, lmb = false, mmb = false; float speed = 1, dx0 = 0, dy0 = 0, mx = 0, my = 0;
  Uint64 last = SDL_GetPerformanceCounter(); double acc = 0, titleT = 0;
  while (run) {
    SDL_Event e; bool additive = (SDL_GetModState() & KMOD_SHIFT) != 0;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_QUIT) run = false;
      else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) { v.W = e.window.data1; v.H = e.window.data2; v.rend.resize(v.W, v.H); }
      else if (e.type == SDL_KEYDOWN) {
        switch (e.key.keysym.sym) {
          case SDLK_ESCAPE: run = false; break; case SDLK_SPACE: paused = !paused; break;
          case SDLK_EQUALS: case SDLK_PLUS: case SDLK_KP_PLUS: speed = std::min(8.f, speed * 2); break;
          case SDLK_MINUS: case SDLK_KP_MINUS: speed = std::max(.25f, speed / 2); break;
          case SDLK_r: v.seed = "s" + std::to_string(SDL_GetTicks()); v.newGame(); break;
        }
      } else if (e.type == SDL_MOUSEWHEEL) v.cam.dist = std::clamp(v.cam.dist * (e.wheel.y > 0 ? .88f : 1.14f), 6.f, 90.f);
      else if (e.type == SDL_MOUSEBUTTONDOWN) {
        mx = (float)e.button.x; my = (float)e.button.y;
        if (e.button.button == SDL_BUTTON_LEFT) { lmb = true; dx0 = mx; dy0 = my; }
        else if (e.button.button == SDL_BUTTON_MIDDLE) mmb = true;
        else if (e.button.button == SDL_BUTTON_RIGHT) v.rightClick(mx, my);
      } else if (e.type == SDL_MOUSEBUTTONUP) {
        if (e.button.button == SDL_BUTTON_LEFT && lmb) {
          lmb = false;
          if (std::fabs(e.button.x - dx0) + std::fabs(e.button.y - dy0) < 5) v.leftClick((float)e.button.x, (float)e.button.y, additive);
          else v.boxSelect(dx0, dy0, (float)e.button.x, (float)e.button.y, additive);
        } else if (e.button.button == SDL_BUTTON_MIDDLE) mmb = false;
      } else if (e.type == SDL_MOUSEMOTION) {
        mx = (float)e.motion.x; my = (float)e.motion.y;
        if (mmb) { v.cam.yaw += e.motion.xrel * .008f; v.cam.pitch = std::clamp(v.cam.pitch + e.motion.yrel * .005f, .35f, 1.45f); }
      }
    }
    Uint64 now = SDL_GetPerformanceCounter(); double dt = (double)(now - last) / SDL_GetPerformanceFrequency(); last = now; dt = std::min(dt, .1);
    const Uint8* ks = SDL_GetKeyboardState(nullptr);
    float pv = v.cam.dist * .9f * (float)dt, fw = 0, rt = 0;
    if (ks[SDL_SCANCODE_W] || ks[SDL_SCANCODE_UP]) fw += pv; if (ks[SDL_SCANCODE_S] || ks[SDL_SCANCODE_DOWN]) fw -= pv;
    if (ks[SDL_SCANCODE_D] || ks[SDL_SCANCODE_RIGHT]) rt += pv; if (ks[SDL_SCANCODE_A] || ks[SDL_SCANCODE_LEFT]) rt -= pv;
    if (ks[SDL_SCANCODE_Q]) v.cam.yaw -= 1.5f * (float)dt; if (ks[SDL_SCANCODE_E]) v.cam.yaw += 1.5f * (float)dt;
    v.cam.pan(rt, fw);
    v.cam.tx = std::clamp(v.cam.tx, 0.f, (float)v.sim->world.w); v.cam.ty = std::clamp(v.cam.ty, 0.f, (float)v.sim->world.h);
    v.cam.th += ((float)v.sim->world.groundHeight(v.cam.tx, v.cam.ty) - v.cam.th) * std::min(1.f, (float)dt * 6);
    if (!paused) { acc += dt * speed; while (acc >= 1.0 / 30) { v.update(1.0 / 30); acc -= 1.0 / 30; } }
    v.render(0, lmb && std::fabs(mx - dx0) + std::fabs(my - dy0) >= 5, dx0, dy0, mx, my);
    SDL_GL_SwapWindow(win);
    titleT += dt;
    if (titleT > .5) { titleT = 0; char t[160]; std::snprintf(t, sizeof t, "참호전 3D — 아군 %d / 적 %d · 선택 %zu · %.0fs%s x%.2g", v.sim->alive(0), v.sim->alive(1), v.selected.size(), v.sim->time, paused ? " [일시정지]" : "", speed); SDL_SetWindowTitle(win, t); }
  }
  SDL_GL_DeleteContext(ctx); SDL_DestroyWindow(win); SDL_Quit();
  return 0;
}
