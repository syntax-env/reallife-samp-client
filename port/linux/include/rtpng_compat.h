// Force-included into rtpng.cpp, which declares libpng's API by hand with bionic's longjmp: on glibc that doesn't
// convert to its png_longjmp_ptr. libpng passes the jmp_buf back, so the pointer's type is the only difference.
#pragma once

#include <setjmp.h>

static inline void rtpng_longjmp(long int *env, int value)
{
    longjmp((struct __jmp_buf_tag *)env, value);
}

#define longjmp rtpng_longjmp
