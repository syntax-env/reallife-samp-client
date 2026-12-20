#pragma once

#include "ColData.h"
#include "../Core/Endianness.h"
#include "../Maths/Vector.h"

class CColSphere;
class CVector;

class CSphere
{
public:
    CVector m_vecCentre;
    float m_fRadius;
    void Set(float fRadius, const CVector &vecCentre);
};

class CColSphere : public CSphere
{
public:
    ColData m_data;
    void Set(float fRadius, const CVector &vecCentre, uint8 nSurfaceType, uint8 nPieceType, uint8 nLighting);
    bool IntersectRay(const CVector &v, const CVector &w, CVector &v1, CVector &v2) const;
    bool IntersectEdge(const CVector &start, const CVector &end, CVector &v1, CVector &v2) const;
    bool IntersectPoint(const CVector &v) const;
    bool IntersectSphere(const CColSphere &otherSphere) const;
};

class CColDisk : public CColSphere
{
public:
    CVector m_vecThickness;
    float m_fThickness;
    void Set(float fRadius, const CVector &vecCentre, const CVector &vecThickness, float fThickness, uint8 nSurfaceType,
             uint8 nPieceType, uint8 nLighting);
};
