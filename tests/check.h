#pragma once
#include <cstdio>
#include <cstdlib>
static int g_fail = 0, g_n = 0;
#define CHECK(c) do { g_n++; if (!(c)) { g_fail++; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
#define DONE() do { std::printf("%d checks, %d failed\n", g_n, g_fail); return g_fail ? 1 : 0; } while (0)
