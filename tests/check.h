// A check that says where it failed and carries on; each test program returns how many did.
#pragma once
#include <cstdio>

inline int g_failed = 0;
#define CHECK(cond) \
  ((cond) ? void(0) : void((++g_failed, std::printf("%s(%d): %s\n", __FILE__, __LINE__, #cond))))

inline int finish(const char* name)
{
  if (g_failed)
    std::printf("%s: %d failed\n", name, g_failed);
  else
    std::printf("%s: all passed\n", name);
  return g_failed ? 1 : 0;
}
