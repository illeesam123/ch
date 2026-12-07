// 원본 JS(src/core/core.js)와 비트 단위로 같은 난수·노이즈.
// 같은 시드 문자열이면 JS 판과 C++ 판이 같은 지형을 만든다(tests/golden 으로 검증).
#pragma once
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace ch {

// JS 문자열은 UTF-16 코드 유닛 단위(charCodeAt)이므로 UTF-8 입력을 UTF-16 으로 풀어서 쓴다.
inline std::vector<uint16_t> utf16(const std::string& s) {
  std::vector<uint16_t> out;
  for (size_t i = 0; i < s.size();) {
    uint32_t c = (unsigned char)s[i];
    int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
    if (n == 1) { i++; }
    else {
      c &= (0xFFu >> (n + 1));
      for (int k = 1; k < n && i + k < s.size(); k++) c = (c << 6) | ((unsigned char)s[i + k] & 0x3F);
      i += n;
    }
    if (c >= 0x10000) { c -= 0x10000; out.push_back((uint16_t)(0xD800 + (c >> 10))); out.push_back((uint16_t)(0xDC00 + (c & 0x3FF))); }
    else out.push_back((uint16_t)c);
  }
  return out;
}

// hashStr(s)() — 호출할 때마다 다음 32비트 값을 돌려준다.
class HashStr {
 public:
  explicit HashStr(const std::string& s) {
    auto u = utf16(s);
    h_ = 1779033703u ^ (uint32_t)u.size();
    for (uint16_t c : u) { h_ = (h_ ^ c) * 3432918353u; h_ = (h_ << 13) | (h_ >> 19); }
  }
  uint32_t next() {
    h_ = (h_ ^ (h_ >> 16)) * 2246822507u;
    h_ = (h_ ^ (h_ >> 13)) * 3266489909u;
    h_ ^= h_ >> 16;
    return h_;
  }
 private:
  uint32_t h_;
};

// mulberry(seed)() — [0,1) 실수
class Mulberry {
 public:
  explicit Mulberry(uint32_t seed = 0) : a_(seed) {}
  double next() {
    a_ += 0x6D2B79F5u;
    uint32_t t = (a_ ^ (a_ >> 15)) * (1u | a_);
    t = (t + (t ^ (t >> 7)) * (61u | t)) ^ t;
    return (double)(t ^ (t >> 14)) / 4294967296.0;
  }
  double operator()() { return next(); }
  int rint(int a, int b) { return a + (int)std::floor(next() * (b - a + 1)); }
 private:
  uint32_t a_;
};

// 32x32 값 노이즈 격자(JS Float32Array 와 같이 float 로 저장하고 double 로 보간)
struct Lattice {
  float v[1024];
  explicit Lattice(Mulberry& r) { for (int i = 0; i < 1024; i++) v[i] = (float)r.next(); }
  double at(double x, double y) const {
    double fx = std::floor(x), fy = std::floor(y);
    int xi = (int)fx, yi = (int)fy;
    double xf = x - fx, yf = y - fy, u = xf * xf * (3 - 2 * xf), w = yf * yf * (3 - 2 * yf);
    double a = v[((yi & 31) << 5) | (xi & 31)], b = v[((yi & 31) << 5) | ((xi + 1) & 31)];
    double c = v[(((yi + 1) & 31) << 5) | (xi & 31)], d = v[(((yi + 1) & 31) << 5) | ((xi + 1) & 31)];
    return a + (b - a) * u + (c - a) * w + (a - b - c + d) * u * w;
  }
};

}  // namespace ch
