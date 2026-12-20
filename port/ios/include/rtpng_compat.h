// Force-included into rtpng.cpp on iOS: Apple's jmp_buf is int[_JBLEN] (int*),
// whereas rtpng.cpp declares libpng's longjmp with bionic's long int*.
#pragma once

#include <setjmp.h>

static inline void rtpng_longjmp(long int *env, int value)
{
    longjmp((int *)(void *)env, value);
}

#define longjmp rtpng_longjmp
