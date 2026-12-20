/* Experiment (2026-10-30, Automobile.cpp): an MSVC-CRT-style qsort to load into ndk-clang, to test whether the
 * Windows host's unstable qsort explains codegen differences (docs/symptoms/host-qsort-order-changes-phi-uses.md).
 * Build: cc -O2 -shared -fPIC -o msqsort.so msqsort.c; use: LD_PRELOAD=$PWD/msqsort.so tools/cc.sh ...
 * Written from memory of the CRT's qsort.c; unconfirmed against the real msvcrt.dll. */
/* MSVC CRT-style qsort (qsort.c of VS2005+: median of three, CUTOFF 8, selection shortsort), for LD_PRELOAD */
#include <stddef.h>
typedef int (*cmp_t)(const void *, const void *);
#define CUTOFF 8
#define STKSIZ (8 * sizeof(void *) - 2)
static void swp(char *a, char *b, size_t w)
{
    if (a != b)
        while (w--) { char t = *a; *a++ = *b; *b++ = t; }
}
static void shortsort(char *lo, char *hi, size_t w, cmp_t comp)
{
    char *p, *max;
    while (hi > lo)
    {
        max = lo;
        for (p = lo + w; p <= hi; p += w)
            if (comp(p, max) > 0) max = p;
        swp(max, hi, w);
        hi -= w;
    }
}
void qsort(void *base, size_t num, size_t width, cmp_t comp)
{
    char *lo, *hi, *mid, *loguy, *higuy;
    size_t size;
    char *lostk[STKSIZ], *histk[STKSIZ];
    int stkptr;
    if (num < 2 || width == 0) return;
    stkptr = 0;
    lo = (char *)base;
    hi = (char *)base + width * (num - 1);
recurse:
    size = (hi - lo) / width + 1;
    if (size <= CUTOFF)
        shortsort(lo, hi, width, comp);
    else
    {
        mid = lo + (size / 2) * width;
        if (comp(lo, mid) > 0) swp(lo, mid, width);
        if (comp(lo, hi) > 0) swp(lo, hi, width);
        if (comp(mid, hi) > 0) swp(mid, hi, width);
        loguy = lo;
        higuy = hi;
        for (;;)
        {
            if (mid > loguy)
                do loguy += width; while (loguy < mid && comp(loguy, mid) <= 0);
            if (mid <= loguy)
                do loguy += width; while (loguy <= hi && comp(loguy, mid) <= 0);
            do higuy -= width; while (higuy > mid && comp(higuy, mid) > 0);
            if (higuy < loguy) break;
            swp(loguy, higuy, width);
            if (mid == higuy) mid = loguy;
        }
        higuy += width;
        if (mid < higuy)
            do higuy -= width; while (higuy > mid && comp(higuy, mid) == 0);
        if (mid >= higuy)
            do higuy -= width; while (higuy > lo && comp(higuy, mid) == 0);
        if (higuy - lo >= hi - loguy)
        {
            if (lo < higuy) { lostk[stkptr] = lo; histk[stkptr] = higuy; ++stkptr; }
            if (loguy < hi) { lo = loguy; goto recurse; }
        }
        else
        {
            if (loguy < hi) { lostk[stkptr] = loguy; histk[stkptr] = hi; ++stkptr; }
            if (lo < higuy) { hi = higuy; goto recurse; }
        }
    }
    --stkptr;
    if (stkptr >= 0) { lo = lostk[stkptr]; hi = histk[stkptr]; goto recurse; }
}
