// Force-included (-include) into every unit of the native Windows CLANG64 build.
#pragma once

#include <float.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

typedef uint8_t u_int8_t;
typedef uint16_t u_int16_t;
typedef uint32_t u_int32_t;
typedef uint64_t u_int64_t;

#ifdef _WIN32
#include <direct.h>
#ifndef mkdir
// MinGW's mkdir takes 1 argument; POSIX callers pass (path, mode).
static inline int gtasa_posix_mkdir(const char *path, int /*mode*/) {
    return _mkdir(path);
}
#define mkdir(p, m) gtasa_posix_mkdir((p), (m))
#endif
#ifndef lstat
#define lstat stat
#endif
#endif
