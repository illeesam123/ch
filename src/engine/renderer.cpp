#include "engine/renderer.h"
#include "engine/gl.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ch {
using namespace gl;

namespace {
const char* TERR_VS = R"(#version 330 core
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec3 aCol;
uniform mat4 uVP; out vec3 vN; out vec3 vC; out vec3 vW;
void main(){ vN=aNrm; vC=aCol; vW=aPos; gl_Position=uVP*vec4(aPos,1.0); })";
const char* INST_VS = R"(#version 330 core
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm;
layout(location=2) in vec3 iPos; layout(location=3) in vec3 iScale; layout(location=4) in float iYaw; layout(location=5) in vec3 iCol;
uniform mat4 uVP; out vec3 vN; out vec3 vC; out vec3 vW;
void main(){
  float c=cos(iYaw), s=sin(iYaw);
  vec3 p=aPos*iScale; vec3 q=vec3(c*p.x+s*p.z, p.y, -s*p.x+c*p.z);
  vec3 n=aNrm/iScale; n=normalize(vec3(c*n.x+s*n.z, n.y, -s*n.x+c*n.z));
  vec3 w=q+iPos; vN=n; vC=iCol; vW=w; gl_Position=uVP*vec4(w,1.0); })";
const char* LIT_FS = R"(#version 330 core
in vec3 vN; in vec3 vC; in vec3 vW; out vec4 o;
uniform vec3 uSun; uniform vec3 uEye; uniform vec4 uFog; uniform float uAlpha;
void main(){
  vec3 n=normalize(vN);
  float d=max(dot(n,uSun),0.0);
  float hemi=0.5+0.5*n.y;
  vec3 col=vC*(0.30*hemi+0.78*d+0.10);
  float dist=length(vW-uEye);
  float f=clamp((dist-uFog.w)/(uFog.w*3.0),0.0,0.65);
  col=mix(col,uFog.rgb,f);
  o=vec4(col,uAlpha);
})";
const char* OV_VS = R"(#version 330 core
uniform vec4 uRect; void main(){ vec2 q=vec2((gl_VertexID==1||gl_VertexID==4||gl_VertexID==5)?1.0:0.0,(gl_VertexID==2||gl_VertexID==3||gl_VertexID==5)?1.0:0.0);
 gl_Position=vec4(mix(uRect.xy,uRect.zw,q),0.0,1.0); })";
const char* OV_FS = R"(#version 330 core
uniform vec4 uCol; out vec4 o; void main(){ o=uCol; })";

unsigned compile(GLenum type, const char* src) {
  unsigned s = CreateShader(type);
  ShaderSource(s, 1, &src, nullptr); CompileShader(s);
  GLint ok = 0; GetShaderiv(s, COMPILE_STATUS, &ok);
  if (!ok) { char buf[1024]; GetShaderInfoLog(s, sizeof buf, nullptr, buf); std::fprintf(stderr, "셰이더 오류: %s\n", buf); return 0; }
  return s;
}
unsigned link(const char* vs, const char* fs) {
  unsigned v = compile(VERTEX_SHADER, vs), f = compile(FRAGMENT_SHADER, fs);
  if (!v || !f) return 0;
  unsigned p = CreateProgram(); AttachShader(p, v); AttachShader(p, f); LinkProgram(p);
  GLint ok = 0; GetProgramiv(p, LINK_STATUS, &ok);
  if (!ok) { char buf[1024]; GetProgramInfoLog(p, sizeof buf, nullptr, buf); std::fprintf(stderr, "링크 오류: %s\n", buf); return 0; }
  DeleteShader(v); DeleteShader(f);
  return p;
}

// ---- 프리미티브(pos3 + normal3) ----
void tri(std::vector<float>& v, const float* a, const float* b, const float* c) {
  float ux = b[0]-a[0], uy = b[1]-a[1], uz = b[2]-a[2], wx = c[0]-a[0], wy = c[1]-a[1], wz = c[2]-a[2];
  float nx = uy*wz-uz*wy, ny = uz*wx-ux*wz, nz = ux*wy-uy*wx, l = std::sqrt(nx*nx+ny*ny+nz*nz); if (l < 1e-9f) l = 1;
  nx /= l; ny /= l; nz /= l;
  for (const float* p : {a, b, c}) { v.insert(v.end(), {p[0], p[1], p[2], nx, ny, nz}); }
}
void quadN(std::vector<float>& v, float a[3], float b[3], float c[3], float d[3], float nx, float ny, float nz) {
  const float* ps[6] = {a, b, c, a, c, d};
  for (const float* p : ps) v.insert(v.end(), {p[0], p[1], p[2], nx, ny, nz});
}
std::vector<float> genCube() {  // 밑면 y=0, 윗면 y=1, xz ±.5
  std::vector<float> v;
  float x0 = -.5f, x1 = .5f, z0 = -.5f, z1 = .5f;
  float A[8][3] = {{x0,0,z0},{x1,0,z0},{x1,0,z1},{x0,0,z1},{x0,1,z0},{x1,1,z0},{x1,1,z1},{x0,1,z1}};
  quadN(v, A[4], A[7], A[6], A[5], 0, 1, 0);
  quadN(v, A[0], A[1], A[2], A[3], 0, -1, 0);
  quadN(v, A[0], A[4], A[5], A[1], 0, 0, -1);
  quadN(v, A[3], A[2], A[6], A[7], 0, 0, 1);
  quadN(v, A[0], A[3], A[7], A[4], -1, 0, 0);
  quadN(v, A[1], A[5], A[6], A[2], 1, 0, 0);
  return v;
}
std::vector<float> genCone(int n) {  // 밑면 반지름 .5, 높이 1
  std::vector<float> v;
  for (int i = 0; i < n; i++) {
    float a0 = i * 6.2831853f / n, a1 = (i + 1) * 6.2831853f / n;
    float p0[3] = {.5f * std::cos(a0), 0, .5f * std::sin(a0)}, p1[3] = {.5f * std::cos(a1), 0, .5f * std::sin(a1)}, ap[3] = {0, 1, 0};
    tri(v, p0, ap, p1);
  }
  return v;
}
std::vector<float> genSphere() {  // 지름 1, 중심 (0,.5,0)
  std::vector<float> v;
  const int S = 10, R = 6;
  auto P = [&](int i, int j, float* o) { float th = i * 6.2831853f / S, ph = 3.14159265f * j / R; o[0] = .5f * std::sin(ph) * std::cos(th); o[1] = .5f + .5f * std::cos(ph); o[2] = .5f * std::sin(ph) * std::sin(th); };
  for (int j = 0; j < R; j++) for (int i = 0; i < S; i++) {
    float a[3], b[3], c[3], d[3]; P(i, j, a); P(i + 1, j, b); P(i + 1, j + 1, c); P(i, j + 1, d);
    // 법선 = 중심에서 바깥(부드러운 음영)
    float* q[6] = {a, c, b, a, d, c};
    for (float* p : q) { float nx = p[0], ny = p[1] - .5f, nz = p[2], l = std::sqrt(nx*nx+ny*ny+nz*nz); if (l < 1e-6f) l = 1; v.insert(v.end(), {p[0], p[1], p[2], nx/l, ny/l, nz/l}); }
  }
  return v;
}
std::vector<float> genRing() {  // 바닥에 누운 고리: 안쪽 .42 바깥 .5
  std::vector<float> v; const int n = 28;
  for (int i = 0; i < n; i++) {
    float a0 = i * 6.2831853f / n, a1 = (i + 1) * 6.2831853f / n;
    float o0[3] = {.5f * std::cos(a0), 0, .5f * std::sin(a0)}, o1[3] = {.5f * std::cos(a1), 0, .5f * std::sin(a1)};
    float i0[3] = {.40f * std::cos(a0), 0, .40f * std::sin(a0)}, i1[3] = {.40f * std::cos(a1), 0, .40f * std::sin(a1)};
    float* q[6] = {o0, o1, i1, o0, i1, i0};
    for (float* p : q) v.insert(v.end(), {p[0], p[1], p[2], 0, 1, 0});
  }
  return v;
}

float hash2(int x, int y) { unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xFFFF) / 65535.f; }
}  // namespace

Renderer::~Renderer() {}

void Renderer::makePrim(Prim& p, const std::vector<float>& v) {
  GenVertexArrays(1, &p.vao); BindVertexArray(p.vao);
  GenBuffers(1, &p.vbo); BindBuffer(ARRAY_BUFFER, p.vbo);
  BufferData(ARRAY_BUFFER, (GLsizeiptr)(v.size() * sizeof(float)), v.data(), STATIC_DRAW);
  EnableVertexAttribArray(0); VertexAttribPointer(0, 3, FLOAT, 0, 24, (void*)0);
  EnableVertexAttribArray(1); VertexAttribPointer(1, 3, FLOAT, 0, 24, (void*)12);
  p.verts = (int)(v.size() / 6);
  // 인스턴스 버퍼
  GenBuffers(1, &p.ibo); BindBuffer(ARRAY_BUFFER, p.ibo);
  const int st = sizeof(Inst);
  EnableVertexAttribArray(2); VertexAttribPointer(2, 3, FLOAT, 0, st, (void*)0); VertexAttribDivisor(2, 1);
  EnableVertexAttribArray(3); VertexAttribPointer(3, 3, FLOAT, 0, st, (void*)12); VertexAttribDivisor(3, 1);
  EnableVertexAttribArray(4); VertexAttribPointer(4, 1, FLOAT, 0, st, (void*)24); VertexAttribDivisor(4, 1);
  EnableVertexAttribArray(5); VertexAttribPointer(5, 3, FLOAT, 0, st, (void*)28); VertexAttribDivisor(5, 1);
}

bool Renderer::init(int width, int height) {
  W_ = width; H_ = height;
  progTerrain_ = link(TERR_VS, LIT_FS);
  progInst_ = link(INST_VS, LIT_FS);
  progOverlay_ = link(OV_VS, OV_FS);
  if (!progTerrain_ || !progInst_ || !progOverlay_) return false;
  GenVertexArrays(1, &emptyVao_);
  makePrim(cube_, genCube()); makePrim(cone_, genCone(8)); makePrim(pyr_, genCone(4)); makePrim(sphere_, genSphere()); makePrim(ring_, genRing());
  Enable(DEPTH_TEST); DepthFunc(LEQUAL);
  Enable(BLEND); BlendFunc(SRC_ALPHA, ONE_MINUS_SRC_ALPHA);
  return true;
}
void Renderer::resize(int w, int h) { W_ = w; H_ = h; Viewport(0, 0, w, h); }

void Renderer::buildWorld(const World& w) {
  // ── 지형 메시 ──
  struct B { float r, g, b; };
  const Biome bio = w.biome;
  B base = bio == Biome::Snow ? B{.86f, .89f, .93f} : bio == Biome::Arid ? B{.72f, .60f, .38f} : bio == Biome::Swamp ? B{.27f, .35f, .24f} : B{.33f, .42f, .22f};
  B rough = bio == Biome::Snow ? B{.74f, .78f, .84f} : bio == Biome::Arid ? B{.60f, .47f, .30f} : B{.38f, .34f, .22f};
  B water = bio == Biome::Swamp ? B{.22f, .34f, .30f} : B{.17f, .33f, .46f};
  std::vector<float> v;
  v.reserve((size_t)w.N() * 6 * 9);
  auto push = [&](const float* p, const float* n, B c) { v.insert(v.end(), {p[0], p[1], p[2], n[0], n[1], n[2], c.r, c.g, c.b}); };
  auto pushTri = [&](const float* a, const float* b, const float* c, B col, bool up) {
    float ux = b[0]-a[0], uy = b[1]-a[1], uz = b[2]-a[2], wx = c[0]-a[0], wy = c[1]-a[1], wz = c[2]-a[2];
    float n[3] = {uy*wz-uz*wy, uz*wx-ux*wz, ux*wy-uy*wx}; float l = std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]); if (l < 1e-9f) l = 1;
    for (float& q : n) q /= l; if (up && n[1] < 0) for (float& q : n) q = -q;
    push(a, n, col); push(b, n, col); push(c, n, col);
  };
  for (int y = 0; y < w.h; y++) for (int x = 0; x < w.w; x++) {
    int i = y * w.w + x;
    double hc[4]; w.cornerHeights(x, y, hc);
    uint8_t k = w.tt[i];
    B c = k == T_WATER ? water : k == T_ICE ? B{.75f, .86f, .92f} : k == T_ROUGH ? rough : base;
    if (w.road[i] == 1) c = {.45f, .45f, .47f}; else if (w.road[i] == 2) c = {.55f, .45f, .30f}; else if (w.road[i] == 3) c = {.30f, .27f, .25f};
    if (w.trench[i] == 255) c = {.25f, .20f, .15f}; else if (w.trench[i] > 0) c = {.35f, .27f, .18f};
    if (w.dec[i] == 3) { c.r *= .85f; c.g *= 1.05f; }
    if (w.brush[i]) { c.r *= .8f; c.g *= .95f; c.b *= .8f; }
    float j = .92f + .16f * hash2(x, y); c = {c.r * j, c.g * j, c.b * j};
    float P[4][3] = {{(float)x, (float)hc[0], (float)y}, {x + 1.f, (float)hc[1], (float)y}, {x + 1.f, (float)hc[2], y + 1.f}, {(float)x, (float)hc[3], y + 1.f}};
    pushTri(P[0], P[1], P[2], c, true); pushTri(P[0], P[2], P[3], c, true);
    // 옆 벽: 내 가장자리가 이웃보다 높을 때만 내가 그린다
    struct E { int dx, dy, a, b, na, nb; float nx, nz; };
    static const E EG[4] = {{0, -1, 0, 1, 3, 2, 0, -1}, {1, 0, 1, 2, 0, 3, 1, 0}, {0, 1, 3, 2, 0, 1, 0, 1}, {-1, 0, 0, 3, 1, 2, -1, 0}};
    for (const E& e : EG) {
      int nx = x + e.dx, ny = y + e.dy; if (!w.inb(nx, ny)) continue;
      double nc[4]; w.cornerHeights(nx, ny, nc);
      double h1a = hc[e.a], h1b = hc[e.b], h2a = nc[e.na], h2b = nc[e.nb];
      if (h1a <= h2a + 1e-4 && h1b <= h2b + 1e-4) continue;
      float lowA = (float)std::min(h1a, h2a), lowB = (float)std::min(h1b, h2b);
      float A0[3] = {P[e.a][0], lowA, P[e.a][2]}, A1[3] = {P[e.a][0], (float)h1a, P[e.a][2]};
      float B0[3] = {P[e.b][0], lowB, P[e.b][2]}, B1[3] = {P[e.b][0], (float)h1b, P[e.b][2]};
      float n[3] = {e.nx, 0, e.nz}; B wc = {c.r * .62f, c.g * .62f, c.b * .62f};
      if (k == T_WATER) wc = {c.r * .8f, c.g * .8f, c.b * .8f};
      push(A0, n, wc); push(B0, n, wc); push(B1, n, wc); push(A0, n, wc); push(B1, n, wc); push(A1, n, wc);
    }
  }
  terrVerts_ = (int)(v.size() / 9);
  GenVertexArrays(1, &terrVao_); BindVertexArray(terrVao_);
  GenBuffers(1, &terrVbo_); BindBuffer(ARRAY_BUFFER, terrVbo_);
  BufferData(ARRAY_BUFFER, (GLsizeiptr)(v.size() * sizeof(float)), v.data(), STATIC_DRAW);
  EnableVertexAttribArray(0); VertexAttribPointer(0, 3, FLOAT, 0, 36, (void*)0);
  EnableVertexAttribArray(1); VertexAttribPointer(1, 3, FLOAT, 0, 36, (void*)12);
  EnableVertexAttribArray(2); VertexAttribPointer(2, 3, FLOAT, 0, 36, (void*)24);

  // ── 정적 오브젝트 ──
  sCube_.clear(); sCone_.clear(); sPyr_.clear(); sSphere_.clear();
  auto I = [](float px, float py, float pz, float sx, float sy, float sz, float yaw, float r, float g, float b) { return Inst{{px, py, pz}, {sx, sy, sz}, yaw, {r, g, b}}; };
  const bool snowy = bio == Biome::Snow;
  for (const Obstacle& o : w.obstacles) {
    if (!o.alive) continue;
    double hc[4]; w.cornerHeights(o.x, o.y, hc);
    float gh = (float)std::max(std::max(hc[0], hc[1]), std::max(hc[2], hc[3]));
    float cx = o.x + o.size * .5f, cz = o.y + o.size * .5f, v01 = (float)o.v;
    switch (o.type) {
      case OB_TREE: {
        float s = .85f + .35f * v01;
        sCube_.push_back(I(cx, gh, cz, .13f * s, .45f * s, .13f * s, 0, .36f, .25f, .14f));
        float g = .85f + .3f * hash2(o.x, o.y);
        B lc = bio == Biome::Arid ? B{.45f, .5f, .25f} : snowy ? B{.85f, .9f, .92f} : B{.17f * g, .36f * g, .15f * g};
        sCone_.push_back(I(cx, gh + .28f * s, cz, .85f * s, 1.0f * s, .85f * s, 0, lc.r, lc.g, lc.b));
        sCone_.push_back(I(cx, gh + .75f * s, cz, .6f * s, .85f * s, .6f * s, 0, lc.r * 1.08f, lc.g * 1.08f, lc.b * 1.08f));
        break;
      }
      case OB_ROCK: {
        float s = .8f + .5f * v01, g = .45f + .12f * hash2(o.x, o.y);
        sSphere_.push_back(I(cx, gh - .05f, cz, .85f * s, .62f * s, .75f * s, v01 * 6.f, g, g * .98f, g * .95f));
        sSphere_.push_back(I(cx + .2f, gh - .02f, cz - .15f, .45f * s, .4f * s, .4f * s, 0, g * 1.1f, g * 1.08f, g));
        break;
      }
      case OB_HOUSE: case OB_SHED: {
        bool shed = o.type == OB_SHED; float sz = shed ? .62f : .82f, hh = shed ? .38f : .55f;
        B wall = shed ? B{.48f, .36f, .24f} : B{.78f, .72f, .6f}, roof = shed ? B{.32f, .25f, .2f} : B{.6f, .22f, .16f};
        sCube_.push_back(I(cx, gh, cz, sz, hh, sz, 0, wall.r, wall.g, wall.b));
        sPyr_.push_back(I(cx, gh + hh, cz, sz * 1.5f, shed ? .22f : .4f, sz * 1.5f, .785398f, roof.r, roof.g, roof.b));
        break;
      }
      case OB_WAREHOUSE:
        sCube_.push_back(I(cx, gh, cz, 1.8f, .85f, 1.7f, 0, .5f, .52f, .55f));
        sCube_.push_back(I(cx, gh + .85f, cz, 1.9f, .08f, 1.8f, 0, .35f, .36f, .4f));
        break;
      case OB_APARTMENT: {
        sCube_.push_back(I(cx, gh, cz, 2.6f, 2.3f, 2.6f, 0, .62f, .6f, .56f));
        for (int f = 0; f < 4; f++) sCube_.push_back(I(cx, gh + .35f + f * .55f, cz, 2.64f, .2f, 2.64f, 0, .22f, .25f, .3f));
        sCube_.push_back(I(cx, gh + 2.3f, cz, 2.7f, .1f, 2.7f, 0, .4f, .4f, .42f));
        break;
      }
      case OB_RUIN: {
        float g = .5f;
        sCube_.push_back(I(cx - .5f, gh, cz - .4f, .2f, .9f + .4f * v01, 1.1f, 0, g, g * .95f, g * .9f));
        sCube_.push_back(I(cx + .3f, gh, cz + .5f, 1.0f, .5f, .2f, 0, g * .9f, g * .85f, g * .8f));
        sCube_.push_back(I(cx + .2f, gh, cz - .3f, .5f, .25f, .5f, v01 * 3, g * .7f, g * .68f, g * .64f));
        break;
      }
      case OB_FENCE: {
        auto isF = [&](int a, int b) { if (!w.inb(a, b)) return false; int q = w.obst[b * w.w + a]; return q >= 0 && w.obstacles[q].type == OB_FENCE; };
        bool alongX = isF(o.x - 1, o.y) || isF(o.x + 1, o.y);
        sCube_.push_back(I(cx, gh + .3f, cz, alongX ? 1.f : .06f, .05f, alongX ? .06f : 1.f, 0, .45f, .35f, .24f));
        sCube_.push_back(I(cx, gh, cz, .07f, .42f, .07f, 0, .4f, .3f, .2f));
        break;
      }
      default: break;
    }
  }
  for (int y = 0; y < w.h; y++) for (int x = 0; x < w.w; x++) {
    int i = y * w.w + x;
    double hc[4]; w.cornerHeights(x, y, hc);
    float gh = (float)((hc[0] + hc[1] + hc[2] + hc[3]) / 4);
    if (w.brush[i]) {
      float j = hash2(x * 7, y * 3);
      B bc = snowy ? B{.6f, .7f, .62f} : B{.2f, .34f, .14f};
      sSphere_.push_back(I(x + .5f + (j - .5f) * .3f, gh - .03f, y + .5f, .8f, .5f + .2f * j, .75f, j * 6, bc.r, bc.g, bc.b));
    }
    if (w.up[i] == 1) sCube_.push_back(I(x + .5f, -.06f, y + .5f, 1.02f, .12f, 1.02f, 0, .42f, .3f, .2f));
  }
}

void Renderer::drawInst(Prim& p, const std::vector<Inst>& list, bool dynamic) {
  if (list.empty()) return;
  BindVertexArray(p.vao); BindBuffer(ARRAY_BUFFER, p.ibo);
  BufferData(ARRAY_BUFFER, (GLsizeiptr)(list.size() * sizeof(Inst)), list.data(), dynamic ? DYNAMIC_DRAW : STATIC_DRAW);
  DrawArraysInstanced(TRIANGLES, 0, p.verts, (GLsizei)list.size());
}

void Renderer::draw(const Camera& cam, const DrawFrame& f) {
  ClearColor(.62f, .74f, .84f, 1); Clear(COLOR_BUFFER_BIT | DEPTH_BUFFER_BIT);
  Viewport(0, 0, W_, H_);
  Mat4 vp = cam.viewProj();
  Vec3 e = cam.eye();
  Vec3 sun = normalize({.45f, .85f, .35f});
  auto setCommon = [&](unsigned prog) {
    UseProgram(prog);
    UniformMatrix4fv(GetUniformLocation(prog, "uVP"), 1, 0, vp.m);
    Uniform3f(GetUniformLocation(prog, "uSun"), sun.x, sun.y, sun.z);
    Uniform3f(GetUniformLocation(prog, "uEye"), e.x, e.y, e.z);
    Uniform4f(GetUniformLocation(prog, "uFog"), .62f, .74f, .84f, 55.f);
    Uniform1f(GetUniformLocation(prog, "uAlpha"), 1.f);
  };
  setCommon(progTerrain_);
  BindVertexArray(terrVao_); DrawArrays(TRIANGLES, 0, terrVerts_);
  setCommon(progInst_);
  drawInst(cube_, sCube_, false); drawInst(cone_, sCone_, false); drawInst(pyr_, sPyr_, false); drawInst(sphere_, sSphere_, false);

  // ── 병사(동적) ──
  dCube_.clear(); dSphere_.clear(); dRing_.clear();
  if (f.sim) {
    const World& w = f.sim->world;
    std::vector<char> sel(f.sim->units.size() ? f.sim->units.back().id + 1 : 1, 0);
    if (f.selected) for (int id : *f.selected) if (id >= 0 && id < (int)sel.size()) sel[id] = 1;
    for (const Unit& u : f.sim->units) {
      float gh = (float)w.groundHeight(u.x, u.y), px = (float)u.x, pz = (float)u.y;
      static const float TC[4][3] = {{.25f, .45f, .85f}, {.85f, .25f, .22f}, {.9f, .75f, .2f}, {.4f, .8f, .4f}};
      const float* tc = TC[u.team & 3];
      float yaw = -(float)u.face;  // 모델 +x 가 전방. yaw 회전은 (x,z) 평면에서 -s 부호로 맞춘다
      if (u.dead) { dCube_.push_back({{px, gh, pz}, {.5f, .08f, .22f}, yaw, {tc[0] * .4f, tc[1] * .4f, tc[2] * .4f}}); continue; }
      dCube_.push_back({{px, gh, pz}, {.22f, .42f, .3f}, yaw, {tc[0], tc[1], tc[2]}});                       // 몸통
      dSphere_.push_back({{px, gh + .40f, pz}, {.2f, .2f, .2f}, 0, {.85f, .7f, .55f}});                      // 머리
      dSphere_.push_back({{px, gh + .55f, pz}, {.24f, .12f, .24f}, 0, {tc[0] * .55f, tc[1] * .55f, tc[2] * .55f}});  // 철모
      float cs = std::cos(u.face), sn = std::sin(u.face);
      dCube_.push_back({{px + cs * .22f, gh + .26f, pz + sn * .22f}, {.5f, .05f, .05f}, yaw, {.12f, .12f, .12f}});  // 소총
      if (u.id >= 0 && u.id < (int)sel.size() && sel[u.id]) dRing_.push_back({{px, gh + .03f, pz}, {1.0f, 1.f, 1.0f}, 0, {.3f, 1.f, .4f}});
    }
  }
  if (f.markers) for (const Marker& m : *f.markers) {
    float k = std::max(0.f, m.t), s = 1.1f - .5f * k;
    float gh = f.sim ? (float)f.sim->world.groundHeight(m.x, m.y) : 0;
    dRing_.push_back({{m.x, gh + .05f, m.y}, {s, 1, s}, 0, {m.r, m.g, m.b}});
  }
  drawInst(cube_, dCube_, true); drawInst(sphere_, dSphere_, true);
  Disable(DEPTH_TEST);
  drawInst(ring_, dRing_, true);
  Enable(DEPTH_TEST);

  // ── 선택 상자(2D) ──
  if (f.box) {
    UseProgram(progOverlay_); BindVertexArray(emptyVao_);
    auto ndc = [&](float px, float py, float& x, float& y) { x = px / W_ * 2 - 1; y = 1 - py / H_ * 2; };
    float x0, y0, x1, y1; ndc(f.bx0, f.by0, x0, y0); ndc(f.bx1, f.by1, x1, y1);
    int lr = GetUniformLocation(progOverlay_, "uRect"), lc = GetUniformLocation(progOverlay_, "uCol");
    Uniform4f(lc, .3f, 1.f, .4f, .18f); Uniform4f(lr, x0, y0, x1, y1); DrawArrays(TRIANGLES, 0, 6);
    float tx = 2.f / W_, ty = 2.f / H_;
    Uniform4f(lc, .3f, 1.f, .4f, .9f);
    Uniform4f(lr, x0, y0, x1, y0 - ty); DrawArrays(TRIANGLES, 0, 6);
    Uniform4f(lr, x0, y1, x1, y1 + ty); DrawArrays(TRIANGLES, 0, 6);
    Uniform4f(lr, x0, y0, x0 + tx, y1); DrawArrays(TRIANGLES, 0, 6);
    Uniform4f(lr, x1, y0, x1 - tx, y1); DrawArrays(TRIANGLES, 0, 6);
  }
}

std::vector<unsigned char> Renderer::readPixels() const {
  std::vector<unsigned char> raw((size_t)W_ * H_ * 3), out(raw.size());
  PixelStorei(PACK_ALIGNMENT, 1);
  ReadPixels(0, 0, W_, H_, RGB, UNSIGNED_BYTE, raw.data());
  for (int y = 0; y < H_; y++) std::memcpy(&out[(size_t)y * W_ * 3], &raw[(size_t)(H_ - 1 - y) * W_ * 3], (size_t)W_ * 3);
  return out;
}

}  // namespace ch
