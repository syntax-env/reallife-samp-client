#pragma once

#include <math.h>
#include "../Core/dma.h"

#define PI 3.1415927f
#define TWOPI (PI * 2.0f)
#define HALFPI (PI / 2.0f)

// Macros: the DWARF records no inlined call where they're used (CGeneral::GetATanOfXY, LimitRadianAngle); the names
// are unconfirmed
#define ABS(a) (((a) < 0) ? (-(a)) : (a))
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#define MAX(a, b) (((a) > (b)) ? (a) : (b))

#define SIN_TABLE_SIZE 256  // one entry per 256th of a turn; name ours, not the original's (unconfirmed)

class CMaths
{
    static float ms_SinTable[SIN_TABLE_SIZE];

public:
    static void InitMathsTables();

    static float Sin(float f) { return sinf(f); }
    static float Cos(float f) { return cosf(f); }
    static float Tan(float f) { return tanf(f); }
    static float ASin(float f) { return asinf(f); }
    static float ACos(float f) { return acosf(f); }
    static float ATan(float x) { return atanf(x); }
    static float ATan2(float y, float x) { return atan2f(y, x); }

    static float Sqr(float f) { return f * f; }
    static float Sqrt(float f) { return sqrtf(f); }
    static float RecipSqrt(float f) { return RecipSqrt(1.0f, f); }
    // sqrtf, not Sqrt: the original's copies record no CMaths::Sqrt in it (CVector::Normalise: Maths.h:191 only)
    static float RecipSqrt(float n, float d) { return n / sqrtf(d); }
    static float Pow(float x, float y) { return powf(x, y); }
    static float Log10(float x) { return log10f(x); }
    static float Ceil(float f) { return ceilf(f); }
    static float Floor(float f) { return floorf(f); }
    static float Abs(float f) { return fabsf(f); }
    static float Min(float v1, float v2);
    static float Max(float v1, float v2);
    static float Clamp(const float val, const float minval, const float maxval)
    {
        return val < minval ? minval : (val > maxval ? maxval : val);
    }
    static bool Eq(const float val1, const float val2, const float epsilon) { return Abs(val1 - val2) < epsilon; }

    static float MultNorm(float a, float b) { return a * b; }
    static float NormalizeMultErr(float);

    // a table lookup, with the angle (radians) turned into 256ths of a turn (wrapping round through the UInt8); the
    // cosine is the sine a quarter turn on
    static float SinTabel(float Arg) { return ms_SinTable[(UInt8)(UInt32)(Arg * SIN_TABLE_SIZE / TWOPI)]; }
    static float CosTabel(float Arg)
    {
        return ms_SinTable[(UInt8)(UInt32)(Arg * SIN_TABLE_SIZE / TWOPI + SIN_TABLE_SIZE / 4)];
    }
};

// Defined after the class, as in the original (declared at Maths.h:71/72, defined at 213/221): an if and two
// returns, whose rows are the compare (215:9, 223:9) and the first return (216:3, 224:3)
inline float CMaths::Min(float v1, float v2)
{
    if (v1 < v2)
        return v1;
    else
        return v2;
}

inline float CMaths::Max(float v1, float v2)
{
    if (v1 > v2)
        return v1;
    else
        return v2;
}
