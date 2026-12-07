#include "engine/gl.h"
#include <cstdio>

namespace ch { namespace gl {
#define X(ret, name, ...) ret (*name)(__VA_ARGS__) = nullptr;
CH_GL_FUNCS(X)
#undef X

bool load(void* (*getProc)(const char*)) {
  bool ok = true;
#define X(ret, name, ...) { void* p = getProc("gl" #name); if (!p) { std::fprintf(stderr, "GL 함수 없음: gl%s\n", #name); ok = false; } name = reinterpret_cast<decltype(name)>(p); }
  CH_GL_FUNCS(X)
#undef X
  return ok;
}
}}  // namespace ch::gl
