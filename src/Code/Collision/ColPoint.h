#pragma once

#include "ColData.h"
#include "../Core/Endianness.h"
#include "../Maths/Vector.h"

class CColPoint;
class CVector;

enum eColPieceType
{
    COLPOINT_PIECETYPE_DEFAULT,
    COLPOINT_PIECETYPE_BONNET,
    COLPOINT_PIECETYPE_TRUNK,
    COLPOINT_PIECETYPE_FRONTBUMPER,
    COLPOINT_PIECETYPE_REARBUMPER,
    COLPOINT_PIECETYPE_FRONTLEFTDOOR,
    COLPOINT_PIECETYPE_FRONTRIGHTDOOR,
    COLPOINT_PIECETYPE_REARLEFTDOOR,
    COLPOINT_PIECETYPE_REARRIGHTDOOR,
    COLPOINT_PIECETYPE_FRONTLEFTWING,
    COLPOINT_PIECETYPE_FRONTRIGHTWING,
    COLPOINT_PIECETYPE_REARLEFTWING,
    COLPOINT_PIECETYPE_REARRIGHTWING,
    COLPOINT_PIECETYPE_FRONTLEFTWHEEL,
    COLPOINT_PIECETYPE_FRONTRIGHTWHEEL,
    COLPOINT_PIECETYPE_REARLEFTWHEEL,
    COLPOINT_PIECETYPE_REARRIGHTWHEEL,
    COLPOINT_PIECETYPE_FRONTBIKEWHEEL,
    COLPOINT_PIECETYPE_REARBIKEWHEEL,
    COLPOINT_PIECETYPE_WINDSCREEN,
    COLPOINT_PIECETYPE_PED_SPHERE_LEG,
    COLPOINT_PIECETYPE_PED_SPHERE_MID,
    COLPOINT_PIECETYPE_PED_SPHERE_HEAD,
    COLPOINT_PIECETYPE_PED_ZONE_CHEST,
    COLPOINT_PIECETYPE_PED_ZONE_MIDSECTION,
    COLPOINT_PIECETYPE_PED_ZONE_UPPERARM_L,
    COLPOINT_PIECETYPE_PED_ZONE_UPPERARM_R,
    COLPOINT_PIECETYPE_PED_ZONE_LEG_L,
    COLPOINT_PIECETYPE_PED_ZONE_LEG_R,
    COLPOINT_PIECETYPE_PED_ZONE_HEAD,
    COLPOINT_PIECETYPE_LAST,
};

class CColPoint
{
    // CWorld's FindGroundZForCoord & co read m_vecPosition directly (no inlined accessor in their DWARF)
    friend class CWorld;
    // CPhysical reads m_vecPosition and m_dataA's piece type directly (no inlined accessor in its DWARF)
    friend class CPhysical;
    // CPopulation::AddToPopulation reads m_vecPosition directly (no inlined accessor in its DWARF)
    friend class CPopulation;
    // CVehicle reads m_vecPosition and m_dataB's surface type directly (MakeDirty, AddWheelDirtAndWater)
    friend class CVehicle;
    // CCarCtrl::DragCarToPoint reads m_vecPosition directly (no inlined accessor in its DWARF)
    friend class CCarCtrl;
    friend class CAutomobile;
    // CCamera::CalculateGroundHeight reads m_vecPosition directly (no inlined accessor in its DWARF)
    friend class CCamera;
    // CPed::ProcessEntityCollision reads m_vecPosition, m_vecNormal and m_dataB.m_lighting directly
    friend class CPed;
    // CPedStuckChecker::TestPedStuck reads m_vecPosition directly, except fZ1 and fZ2 (through GetPosition(): an
    // inlined getter that leaves no instructions has no inlined-subroutine entry)
    friend class CPedStuckChecker;
    CVector m_vecPosition;
    float pad;
    CVector m_vecNormal;
    float pad2;
    ColData m_dataA;
    ColData m_dataB;
    float m_fDepth;
public:
    void SetPosition(float x, float y, float z) { m_vecPosition = CVector(x, y, z); }
    void SetPosition(const CVector &vec) { m_vecPosition = vec; }
    CVector &GetPosition() { return m_vecPosition; }
    void SetNormal(float x, float y, float z) { m_vecNormal = CVector(x, y, z); }
    void SetNormal(const CVector &vec) { m_vecNormal = vec; }
    CVector &GetNormal() { return m_vecNormal; }
    void SetDataA(const ColData &data) { m_dataA = data; }
    ColData GetDataA() { return m_dataA; }
    void SetSurfaceTypeA(uint8 nSurfaceType) { m_dataA.m_nSurfaceType = nSurfaceType; }
    uint8 GetSurfaceTypeA() { return m_dataA.m_nSurfaceType; }
    void SetPieceTypeA(uint8 nPieceType) { m_dataA.m_nPieceType = nPieceType; }
    uint8 GetPieceTypeA() { return m_dataA.m_nPieceType; }
    void SetLightingA(uint8);
    uint8 GetLightingA();
    void SetDataB(const ColData &data) { m_dataB = data; }
    ColData GetDataB() { return m_dataB; }
    void SetSurfaceTypeB(uint8 nSurfaceType) { m_dataB.m_nSurfaceType = nSurfaceType; }
    uint8 GetSurfaceTypeB() { return m_dataB.m_nSurfaceType; }
    void SetPieceTypeB(uint8 nPieceType) { m_dataB.m_nPieceType = nPieceType; }
    uint8 GetPieceTypeB() { return m_dataB.m_nPieceType; }
    void SetLightingB(uint8 light) { m_dataB.m_lighting = light; }
    uint8 GetLightingB() { return m_dataB.m_lighting; }
    void SetDepth(float fDepth) { m_fDepth = fDepth; }
    float GetDepth() { return m_fDepth; }
    CColPoint &operator=(const CColPoint &p);
};
