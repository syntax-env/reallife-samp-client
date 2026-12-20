#pragma once

#include "CompressedFloat.h"
#include "../Core/Game.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Templates/LinkList.h"

class CBox;
class CColBox;
class CColCacheEntry;
class CColLine;
class CColModel;
class CColPoint;
class CColSphere;
class CColTriangle;
class CColTrianglePlane;
class CCollisionData;
class CEntity;
class CMatrix;
class CSphere;
struct CStoredCollPoly;
class CVehicle;

// CColCacheEntry::type: which of the ids the entry holds (pEnt is set on every entry: NULL for one more volume of the previous
// entry's entity). Names ours, not the original's (unconfirmed)
#define CACHE_ENTRY_ENT 0
#define CACHE_ENTRY_TRI 1  // triId; a triangle hit from behind is stored as 0xffff - its index
#define CACHE_ENTRY_SPH 2
#define CACHE_ENTRY_BOX 3

// the camera's caches (CCollision::CameraConeCastVsWorldCollision's two arrays); name ours (unconfirmed)
#define NUM_COL_CACHE_ENTRIES 100

class CColCacheEntry
{
public:
    uint8 type;  // 0x0
    CEntity *pEnt;  // 0x4
    uint16 triId;  // 0x8
    uint16 sphId;  // 0xa
    uint16 boxId;  // 0xc
    // inline (Collision.h lines 39-42 in the DWARF; no out-of-line copies); arm64's line table stores the id or
    // entity (column 39/43) before the type (column 52/60)
    bool AddNewEnt(CEntity *pNewEnt)
    {
        pEnt = pNewEnt;
        type = CACHE_ENTRY_ENT;
        return true;
    }
    bool AddNewTri(int32 id)
    {
        triId = id;
        type = CACHE_ENTRY_TRI;
        return true;
    }
    bool AddNewSph(int32 id)
    {
        sphId = id;
        type = CACHE_ENTRY_SPH;
        return true;
    }
    bool AddNewBox(int32 id)
    {
        boxId = id;
        type = CACHE_ENTRY_BOX;
        return true;
    }
};

class CCollision
{
public:
    static bool bCamCollideWithVehicles;
    static bool bCamCollideWithObjects;
    static bool bCamCollideWithBuildings;
    static bool bCamCollideWithPeds;
    static float relVelCamCollisionVehiclesSqr;
    static uint32 ms_iProcessLineNumCrossings;
    static char *ms_pColFiles[];

protected:
    static CLinkList<CCollisionData *> ms_colModelCache;
    static eLevelName ms_collisionInMemory;

public:
    static bool TestLineBox_DW(const CColLine &line, const CBox &box);
    static void Init();
    static void Shutdown();
    static void Update();
    static void LoadCollisionScreen(eLevelName);
    static void LoadCollisionWhenINeedIt(bool);
    static void SetCollisionInMemory(eLevelName);
    static eLevelName GetCollisionInMemory();
    static void SortOutCollisionAfterLoad();
    static void CalculateTrianglePlanes(CColModel *pModel);
    static void RemoveTrianglePlanes(CColModel *pModel);
    static void CalculateTrianglePlanes(CCollisionData *pColData);
    static void RemoveTrianglePlanes(CCollisionData *pColData);
    static bool TestSphereSphere(const CColSphere &sphereA, const CColSphere &sphereB);
    static bool ProcessSphereSphere(const CColSphere &sphereA, const CColSphere &sphereB, CColPoint &colPoint,
                                    float &fDistanceSqr);
    static bool ProcessSphereSphere(const CColSphere &, const CVector &, const CColSphere &, CColPoint &, float &);
    static bool TestSphereBox(const CSphere &sphere, const CBox &box);
    static bool ProcessSphereBox(const CColSphere &sphere, const CColBox &box, CColPoint &colPoint,
                                 float &fDistanceSqr);
    static bool TestSphereTriangle(const CColSphere &sphere, const CollisionVector *aVectors,
                                   const CColTriangle &triangle, const CColTrianglePlane &plane);
    static bool ProcessSphereTriangle(const CColSphere &sphere, const CollisionVector *aVectors,
                                      const CColTriangle &triangle, const CColTrianglePlane &plane, CColPoint &colPoint,
                                      float &fDistanceSqr);
    static bool TestLineSphere(const CColLine &line, const CColSphere &sphere);
    static float DistToLine(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint);
    static float DistToLineSqr(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint);
    static float DistToMathematicalLine(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint);
    static float DistToMathematicalLine2D(float LineStartX, float LineStartY, float LineDirX, float LineDirY,
                                          float PointX, float PointY);
    static float DistAlongLine2D(float LineStartX, float LineStartY, float LineDirX, float LineDirY, float PointX,
                                 float PointY);
    static bool ProcessLineSphere(const CColLine &line, const CColSphere &sphere, CColPoint &colPoint,
                                  float &fCollisionRatio);
    static bool TestLineBox(const CColLine &line, const CBox &box);
    static bool TestVerticalLineBox(const CColLine &Line, const CBox &box);
    static bool ProcessLineBox(const CColLine &line, const CColBox &box, CColPoint &colPoint, float &fCollisionRatio);
    static bool Test2DLineAgainst2DLine(float Start1X, float Start1Y, float Delta1X, float Delta1Y, float Start2X,
                                        float Start2Y, float Delta2X, float Delta2Y);
    static bool TestLineTriangle(const CColLine &line, const CollisionVector *aVectors, const CColTriangle &triangle,
                                 const CColTrianglePlane &plane);
    static bool ProcessLineTriangle(const CColLine &line, const CollisionVector *aVectors, const CColTriangle &triangle,
                                    const CColTrianglePlane &plane, CColPoint &colPoint, float &fCollisionRatio,
                                    CStoredCollPoly *pStoredPoly);
    static bool ProcessVerticalLineTriangle(const CColLine &line, const CollisionVector *aVectors,
                                            const CColTriangle &triangle, const CColTrianglePlane &plane,
                                            CColPoint &colPoint, float &fCollisionRatio, CStoredCollPoly *pStoredPoly);
    static bool TestLineOfSight(const CColLine &line, const CMatrix &mat, CColModel &colModel, bool bSeeThroughStuff,
                                bool bShootThroughStuff);
    static bool ProcessLineOfSight(const CColLine &line, const CMatrix &mat, CColModel &colModel, CColPoint &colPoint,
                                   float &fCollisionRatio, bool bSeeThroughStuff, bool bShootThroughStuff);
    static bool ProcessVerticalLine(const CColLine &Line, const CMatrix &mat, CColModel &colModel, CColPoint &colPoint,
                                    float &fCollisionRatio, bool bSeeThroughStuff, bool bShootThroughStuff,
                                    CStoredCollPoly *pStoredPoly);
    static bool TestPillWithSpheresInColModel(const CColLine &, float, const CMatrix &, CColModel &);
    static bool TestLineWithSpecificTris(const CColLine &, const CMatrix &, CColModel &, uint8);
    static int32 ProcessColModels(const CMatrix &matA, CColModel &colModelA, const CMatrix &matB, CColModel &colModelB,
                                  CColPoint *aColPoints, CColPoint *aLineColPoints, float *aLineRatios,
                                  bool bReturnAllCollisions);
    static bool IsStoredPolyStillValidVerticalLine(const CVector &vecStart, float zEnd, CColPoint &colPoint,
                                                   CStoredCollPoly *pStoredPoly);
    bool PointInTriangle(const CVector &testPoint, const CVector *triPts);
    static bool CameraConeCastVsWorldCollision(CColSphere *pA, CColSphere *pB, float *pDist, float minDist);
    static bool CheckCameraCollisionObjects(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                            CColSphere *pB);
    static bool CheckCameraCollisionBuildings(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                              CColSphere *pB);
    static bool CheckCameraCollisionVehicles(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                             CColSphere *pB, CVector *pMyVel);
    static bool BuildCacheOfCameraCollision(CColSphere *pA, CColSphere *pB);
    static void GetBoundingBoxFromTwoSpheres(CColBox *pBox, CColSphere *pA, CColSphere *pB);
    static bool SphereCastVsSphere(CColSphere *pA, CColSphere *pB, CColSphere *pS);
    static bool SphereCastVersusVsPoly(CColSphere *pA, CColSphere *pB, CColTriangle *pP, CColTrianglePlane *pPlane,
                                       CollisionVector *pVerts);
    static bool SphereCastVsEntity(CColSphere *pA, CColSphere *pB, CEntity *pEntity);
    static bool SphereCastVsCaches(CColSphere *pA, CVector *pVel, int32 numTest, CColCacheEntry *pTest,
                                   int32 *pNumWrite, CColCacheEntry *pWrite);
    static bool SphereCastVsBBox(CColSphere *pA, CColSphere *pB, CColBox *pBox);
    static int32 RayPolyPOP(CVector *pRS, CVector *pRD, CColTriangle *pP, CVector *pNormal, CVector *pVert);
    static int32 GetPrincipleAxis(CVector *pNormal);
    static bool PointInPoly(CVector *pP, CColTriangle *pPoly, CVector *pNormal, CVector *pV);
    static void ClosestPointOnLine(CVector *pP, CVector *pS, CVector *pE, CVector *pClosest);
    static void ClosestPointsOnPoly(CColTriangle *pP, CVector *pV, CVector *pClosest, CVector *pVec);
    static void Closest3(CVector *pP, CVector *pClosest);
    static void ClosestPointOnPoly(CColTriangle *pP, CVector *pVerts, CVector *pClosest);
    static bool CheckCameraCollisionPeds(int32 X, int32 Y, CVector *pPos, CVector *pNorm, float *pNearestDist);
    static bool CheckPeds(CVector *pSource, CVector *pNorm, float *pNearest);
    static bool SphereVsEntity(CColSphere *pA, CEntity *pEntity);
    static bool IsThisVehicleSittingOnMe(CVehicle *pVehicleMe, CVehicle *pVehicleTest);
};
