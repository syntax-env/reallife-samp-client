#pragma once

#include "../Core/dma.h"
#include "../Core/PtrList.h"
#include "../Maths/Vector.h"

class CBuilding;
class CColTriangle;
class CCoverPoint;
class CEntity;
class CPed;
class CVector;

class CCoverPoint
{
public:
    // m_Type's values: what provides the cover (the DWARF's anonymous enum, cover.h:35)
    enum
    {
        COVTYPE_NONE,  // a free slot
        COVTYPE_OBJECT,  // an upright object (CObject::CanBeUsedToTakeCoverBehind)
        COVTYPE_VEHICLE,  // a parked car that provides cover
        COVTYPE_POINTONMAP,  // a building's 2d effect: m_Coors, covering towards m_CoverDirection
    };
    // m_Usage's values (the DWARF's anonymous enum, cover.h:36)
    enum
    {
        COVUSE_LOWCOVER,
        COVUSE_WALLTOLEFT,
        COVUSE_WALLTORIGHT,
    };
    Int8 m_Type;
    Int8 m_Usage;
    UInt8 m_CoverDirection;
    CVector m_Coors;
    CEntity *m_pEntity;
    CPed *m_pPedsUsingThisCover[2];
    bool CanAccomodateAnotherPed();
    void ReserveCoverPointForPed(CPed *pPed);
    void ReleaseCoverPointForPed(CPed *pPed);
};

class CCover
{
public:
    // the DWARF's anonymous enum, cover.h:60
    enum
    {
        NUM_COVERPOINTS = 100,
    };
    static CCoverPoint m_aPoints[NUM_COVERPOINTS];
    static Int32 m_NumPoints;
    static CPtrListDoubleLink m_ListOfProcessedBuildings;
    static bool bRenderCoverPoints;
    static Int32 LastTimeRecorded;
    static Int32 SlowestTimeRecorded;
    static void Init();
    static void Update();
    static void CleanUpForShutdown() { m_ListOfProcessedBuildings.Flush(); }
    static void AddCoverPoint(Int32 Type, CEntity *pEntity, CVector *pCoors, Int8 Usage, UInt8 CoverDir);
    static void RemoveCoverPointsForThisEntity(CEntity *pEntity);
    static void FindCoverPointsForThisBuilding(CBuilding *pBuilding);
    static Int32 CountVerticesShared(CColTriangle *, Int32, Int32, Int32 *);
    static CVector FindVectorFromFirstToMissingVertex(CColTriangle *pTriangle, Int32 *pSharedVert, CVector *pVertices);
    static float CalculateHorizontalSize(CColTriangle *pTriangle, CVector *pVertices);
    static void Find2HighestPoints(CColTriangle *pTriangle, CVector *pVertices, Int32 &Vertex1, Int32 &Vertex2);
    static bool DoLineCheckWithinObject(CColTriangle *pTriangles, Int32 NumTriangles, CVector *pVertices,
                                        CVector *pNormals, CVector Point1, CVector Point2);
    static bool ShouldThisBuildingHaveItsCoverPointsCreated(CBuilding *pBuilding);
    static CCoverPoint *FindAndReserveCoverPoint(CPed *pPed, CVector &TargetCoors, bool bForAttack);
    static bool FindCoordinatesCoverPoint(CCoverPoint *pCoverPoint, CPed *pPed, CVector &TargetCoors,
                                          CVector &ResultCoors);
    static UInt8 FindDirFromVector(CVector Dir);
    static CVector FindVectorFromDir(UInt8 Dir);
    static void RemoveCoverPointIfEntityLost(CCoverPoint *pPoint);
    static bool DoesCoverPointStillProvideCover(CCoverPoint *pPoint, CVector TargetCoors);
};
