#pragma once

#ifndef __NR_gettid
#define __NR_gettid 0
#endif
#ifndef __NR_sched_getaffinity
#define __NR_sched_getaffinity 1
#endif
#ifndef __NR_sched_setaffinity
#define __NR_sched_setaffinity 2
#endif

static inline int gettid()
{
    return 0;
}

static inline long syscall(long /*number*/, ...)
{
    return -1;
}
