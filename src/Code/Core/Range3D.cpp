#include "Range3D.h"
#include <math.h>
#include <stdlib.h>

CRange3D::CRange3D(CVector vecTopLeft, CVector vecBotRight)
{
    m_vecTopLeft = vecTopLeft;
    m_vecBotRight = vecBotRight;
}

bool CRange3D::IsInRange(CVector vecCoord)
{
    if (vecCoord.x > m_vecTopLeft.x && vecCoord.x < m_vecBotRight.x && vecCoord.y > m_vecTopLeft.y &&
        vecCoord.y < m_vecBotRight.y && vecCoord.z > m_vecTopLeft.z && vecCoord.z < m_vecBotRight.z)
        return true;
    return false;
}

CVector CRange3D::GetRandomPointInRange()
{
    int32 nRandomRangeX, nRandomRangeY, nRandomRangeZ;

    nRandomRangeX = (int32)fabsf(m_vecBotRight.x - m_vecTopLeft.x);
    nRandomRangeY = (int32)fabsf(m_vecBotRight.y - m_vecTopLeft.y);
    nRandomRangeZ = (int32)fabsf(m_vecBotRight.z - m_vecTopLeft.z);

    CVector vecRandomPoint;

    vecRandomPoint.x = m_vecTopLeft.x + rand() % nRandomRangeX;
    vecRandomPoint.y = m_vecTopLeft.y + rand() % nRandomRangeY;
    vecRandomPoint.z = m_vecTopLeft.z + rand() % nRandomRangeZ;

    return vecRandomPoint;
}

void CRange3D::DebugShowRange(int32 nColour)
{
}
