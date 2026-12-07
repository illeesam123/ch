// 헤더 없이 쓰는 최소 OpenGL 3.3 코어 로더(SDL_GL_GetProcAddress 로 함수 포인터를 가져온다).
#pragma once
#include <cstddef>
#include <cstdint>

namespace ch { namespace gl {

typedef unsigned int GLuint; typedef int GLint; typedef unsigned int GLenum; typedef int GLsizei;
typedef float GLfloat; typedef char GLchar; typedef ptrdiff_t GLsizeiptr; typedef unsigned char GLboolean; typedef unsigned int GLbitfield;

enum : GLenum {
  VERTEX_SHADER = 0x8B31, FRAGMENT_SHADER = 0x8B30, COMPILE_STATUS = 0x8B81, LINK_STATUS = 0x8B82, INFO_LOG_LENGTH = 0x8B84,
  ARRAY_BUFFER = 0x8892, STATIC_DRAW = 0x88E4, DYNAMIC_DRAW = 0x88E8, FLOAT = 0x1406, TRIANGLES = 4, LINES = 1,
  DEPTH_TEST = 0x0B71, CULL_FACE = 0x0B44, BLEND = 0x0BE2, SRC_ALPHA = 0x0302, ONE_MINUS_SRC_ALPHA = 0x0303,
  COLOR_BUFFER_BIT = 0x4000, DEPTH_BUFFER_BIT = 0x100, RGB = 0x1907, UNSIGNED_BYTE = 0x1401, LEQUAL = 0x0203,
  PACK_ALIGNMENT = 0x0D05, BACK = 0x0405, VERSION = 0x1F02, RENDERER = 0x1F01, MULTISAMPLE = 0x809D
};

#define CH_GL_FUNCS(X) \
  X(GLuint, CreateShader, GLenum) X(void, ShaderSource, GLuint, GLsizei, const GLchar* const*, const GLint*) \
  X(void, CompileShader, GLuint) X(void, GetShaderiv, GLuint, GLenum, GLint*) X(void, GetShaderInfoLog, GLuint, GLsizei, GLsizei*, GLchar*) \
  X(GLuint, CreateProgram) X(void, AttachShader, GLuint, GLuint) X(void, LinkProgram, GLuint) X(void, GetProgramiv, GLuint, GLenum, GLint*) \
  X(void, GetProgramInfoLog, GLuint, GLsizei, GLsizei*, GLchar*) X(void, UseProgram, GLuint) X(void, DeleteShader, GLuint) \
  X(GLint, GetUniformLocation, GLuint, const GLchar*) X(void, UniformMatrix4fv, GLint, GLsizei, GLboolean, const GLfloat*) \
  X(void, Uniform1f, GLint, GLfloat) X(void, Uniform3f, GLint, GLfloat, GLfloat, GLfloat) X(void, Uniform4f, GLint, GLfloat, GLfloat, GLfloat, GLfloat) \
  X(void, GenVertexArrays, GLsizei, GLuint*) X(void, BindVertexArray, GLuint) X(void, GenBuffers, GLsizei, GLuint*) X(void, BindBuffer, GLenum, GLuint) \
  X(void, BufferData, GLenum, GLsizeiptr, const void*, GLenum) X(void, EnableVertexAttribArray, GLuint) \
  X(void, VertexAttribPointer, GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) X(void, VertexAttribDivisor, GLuint, GLuint) \
  X(void, DrawArrays, GLenum, GLint, GLsizei) X(void, DrawArraysInstanced, GLenum, GLint, GLsizei, GLsizei) \
  X(void, Enable, GLenum) X(void, Disable, GLenum) X(void, Clear, GLbitfield) X(void, ClearColor, GLfloat, GLfloat, GLfloat, GLfloat) \
  X(void, Viewport, GLint, GLint, GLsizei, GLsizei) X(void, DepthFunc, GLenum) X(void, BlendFunc, GLenum, GLenum) \
  X(void, ReadPixels, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*) X(void, PixelStorei, GLenum, GLint) X(void, CullFace, GLenum) \
  X(const unsigned char*, GetString, GLenum)

// 함수 포인터 선언: ch::gl::CreateShader(...) 처럼 호출
#define CH_DECL_ARGS(...) (*)(__VA_ARGS__)
#define X(ret, name, ...) extern ret (*name)(__VA_ARGS__);
CH_GL_FUNCS(X)
#undef X

// GL 컨텍스트가 만들어진 뒤 호출. 실패하면 false.
bool load(void* (*getProc)(const char*));

}}  // namespace ch::gl
