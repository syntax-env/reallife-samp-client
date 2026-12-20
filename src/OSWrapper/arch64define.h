#pragma once

#include <stdint.h>

// An integer as wide as a pointer. The DWARF has two definitions: `uint32_t` at line 19 in the armv7 build, `unsigned
// long long` at line 25 in the arm64 one, so the original header chose by target, armv7's first
#if !defined(__aarch64__) && !defined(__x86_64__)
typedef uint32_t u_native;

typedef int32_t s_native;
#else
typedef unsigned long long u_native;

typedef long long s_native;
#endif
