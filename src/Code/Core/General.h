#pragma once

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "Endianness.h"
#include "dma.h"

inline int32 align4bytes(int32 value)
{
    return (value + 3) & ~3;
}

class CGeneral
{
protected:
    static uint32 RandNumb;
public:
    static float GetAngleBetweenPoints(float fX1, float fY1, float fX2, float fY2);
    static float GetRadianAngleBetweenPoints(float fX1, float fY1, float fX2, float fY2);
    static float LimitAngle(float fLimitAngle);
    static float LimitRadianAngle(float fLimitAngle);
    static float GetATanOfXY(float X, float Y);
    static uint16 GetNodeHeadingFromVector(float x, float y);
    static void SetRandomSeed(uint32 seed) { srand(seed); }
#ifdef GTASA_WINDOWS
    static int32 GetRandomNumber16() { return GetRandomNumber() & 0xffff; }
    static int32 GetRandomNumber() { return ((rand() & 0x7fff) << 16) | ((rand() & 0x7fff) << 1) | (rand() & 1); }
#else
    static int32 GetRandomNumber16() { return rand() & 0xffff; }
    static int32 GetRandomNumber() { return rand(); }
#endif
    static float GetRandomNumberInRange(float min, float max)
    {
        float num = GetRandomNumber() / 2147483648.0f;
        return (num * (max - min)) + min;
    }
    static int32 GetRandomNumberInRange(int32 min, int32 max)
    {
        float num = GetRandomNumber16() / 65536.0f;
        return min + (int32)(num * (max - min));
    }
    static bool GetRandomTrueFalse() { return GetRandomNumber() & 1; }
    static int faststrcmp(const char *pString1, const char *pString2) { return strcmp(pString1, pString2); }
    static int faststricmp(const char *pString1, const char *pString2) { return strcasecmp(pString1, pString2); }
    static int faststrncmp(const char *pString1, const char *pString2, UInt32 Num)
    {
        return strncmp(pString1, pString2, Num);
    }
    static bool SolveQuadratic(const float a, const float b, const float c, float &xminus, float &xplus);
};
