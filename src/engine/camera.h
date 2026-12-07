#pragma once
#include "engine/math.h"
#include <algorithm>

namespace ch {

// 궤도 카메라: 바라보는 지점(타일 좌표) + 거리·방위·경사
struct Camera {
  float tx = 48, ty = 48, th = 0;  // 목표 지점(타일 x, 타일 y, 높이)
  float dist = 26, yaw = .785f, pitch = .92f, fov = .8f;
  float aspect = 16.f / 9;
  Vec3 eye() const {
    float cp = std::cos(pitch), sp = std::sin(pitch);
    return {tx + std::cos(yaw) * cp * dist, th + sp * dist, ty + std::sin(yaw) * cp * dist};
  }
  Mat4 view() const { return Mat4::lookAt(eye(), {tx, th, ty}, {0, 1, 0}); }
  Mat4 proj() const { return Mat4::perspective(fov, aspect, .5f, 400.f); }
  Mat4 viewProj() const { return proj() * view(); }
  // 화면 기준 이동: forward=앞(카메라가 보는 수평 방향), right=오른쪽
  void pan(float right, float forward) {
    float fx = -std::cos(yaw), fz = -std::sin(yaw);
    tx += fx * forward - fz * right;
    ty += fz * forward + fx * right;
  }
};

}  // namespace ch
