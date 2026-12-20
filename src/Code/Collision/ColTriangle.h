// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "CompressedFloat.h"
#include "../Pipes/CustomBuildingRenderer.h"

class CColTriangle
{
public:
    int32 m_nIndex1;
    int32 m_nIndex2;
    int32 m_nIndex3;
    uint8 m_nSurfaceType;
    uint8 m_nLighting;
    void Set(int32 index1, int32 index2, int32 index3, uint8 nSurfaceType, uint8 nLighting)
    {
        m_nIndex1 = index1;
        m_nIndex2 = index2;
        m_nIndex3 = index3;
        m_nSurfaceType = nSurfaceType;
        m_nLighting = nLighting;
    }
    static float CalculateLighting(uint8 light, float Scale);
};

// inline (ColTriangle.h lines 64-71 in the DWARF): the day and night nibbles, scaled and blended by the day/night
// balance
inline float CColTriangle::CalculateLighting(uint8 light, float Scale)
{
    int32 day = light & 0xf;
    int32 night = light >> 4;
    float fDay = day * Scale / 15.0f;
    float fNight = night * Scale / 15.0f;
    float dnBalance = cbrGetDayNightBalanceParam();
    return fDay * (1.0f - dnBalance) + fNight * dnBalance;
}

// CColTrianglePlane::m_nPrincipalAxis: the axis the normal points along most, and which way. The collision tests
// project the triangle onto the plane across it (the other two axes) to test a point against its edges, the
// negative directions with the vertex order flipped. The names are the original's (its DWARF has them, in an
// anonymous enum)
enum
{
    COLTRIANGLE_AXIS_POSX,
    COLTRIANGLE_AXIS_NEGX,
    COLTRIANGLE_AXIS_POSY,
    COLTRIANGLE_AXIS_NEGY,
    COLTRIANGLE_AXIS_POSZ,
    COLTRIANGLE_AXIS_NEGZ,
};

class CColTrianglePlane
{
public:
    CollisionVector m_compressedNormal;
    CollisionFloat m_compressedNormalOffset;
    uint8 m_nPrincipalAxis;  // COLTRIANGLE_AXIS_*
    void Set(const CollisionVector *aVectors, CColTriangle &tri);
    // inline (ColTriangle.h line 111 in the DWARF): a copy of the normal
    void GetNormal(CVector &normal) const { normal = m_compressedNormal; }
    float GetNormalX() const { return m_compressedNormal.x; }
    float GetNormalY() const { return m_compressedNormal.y; }
    float GetNormalZ() const { return m_compressedNormal.z; }
    float GetNormalOffset() const { return m_compressedNormalOffset; }
};

struct CSerializedColTriangle
{
    uint16 m_nIndex1;
    uint16 m_nIndex2;
    uint16 m_nIndex3;
    uint8 m_nSurfaceType;
    uint8 m_nLighting;
    static CColTriangle *Fixup(CSerializedColTriangle *fromArray, int num);
};

struct CSerializedColTrianglePlane
{
    CompressedVector m_compressedNormal;
    CompressedFloat m_compressedNormalOffset;
    uint8 m_nPrincipalAxis;
    static CColTrianglePlane *Fixup(CSerializedColTrianglePlane *fromArray, int num);
};
