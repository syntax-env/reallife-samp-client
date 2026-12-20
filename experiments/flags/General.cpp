// Flag-verification sample: CGeneral::LimitAngle and LimitRadianAngle from Core/General.cpp, both matching.
// Not the final source layout. Check with:
//   tools/cc.sh experiments/flags/General.cpp build/obj/experiments/General.o
//   python tools/funcdiff.py lib/armeabi-v7a/libGTASA.so build/obj/experiments/General.o
#include <math.h>

#define PI 3.1415927f
#define TWOPI (PI * 2.0f)

template<typename T> inline T Min(T a, T b) { return a < b ? a : b; }
template<typename T> inline T Max(T a, T b) { return a > b ? a : b; }

class CGeneral
{
public:
    static float LimitAngle(float angle);
    static float LimitRadianAngle(float angle);
};

float CGeneral::LimitAngle(float angle)
{
    while (angle >= 180.0f)
        angle -= 360.0f;
    while (angle < -180.0f)
        angle += 360.0f;
    return angle;
}

float CGeneral::LimitRadianAngle(float angle)
{
    angle = Min(Max(angle, -25.0f), 25.0f);
    while (angle >= PI)
        angle -= TWOPI;
    while (angle < -PI)
        angle += TWOPI;
    return angle;
}
