// Every function of the unit matches. Shapes found from the binary that a reviewer may want to know about:
// - ProcessColModels: the two "return all collisions" tests in the first sphere nest are
//   `bReturnAllCollisions && pSphere->m_data.m_nPieceType <= 2 && nNoOfCollisions < 31`, in that order, though the
//   code tests the count before the piece type. The line table says so: the box loop's flag test is on the first
//   `&&` (6315:29; the triangle loop's is merged into the call's line), the count test, the piece type's load and
//   its test all sit on the second `&&` at the start of the next line (6316:5, 6339:5), and the `+ 1` add is the
//   `++` statement's (6320:21), not the condition's. SimplifyCFG merges the two last tests into one `and` block
//   whose branches come out count first. Written count first, the blocks and their probabilities differ and the
//   allocation of the whole function moves (6292 bytes with `< 31`, 6304 with `nNoOfCollisions + 1 < 32`, against
//   6340); a branch-weight sweep over the IR pointed at this loop.
//   Also from the line table: line 6152 is `A == 0 && pColDataA->m_nNoOfLines == 0 && B == 0`, line 6158 tests
//   m_nNoOfDisks after m_useDisksNotLines, line 6263's first term is nNoOfTriangleIndicesB; `pPlanesA` starts NULL
//   (its only other store is dead, and the NULL leaves no DWARF location, as the original's); the disk loops subtract
//   the disc centre from vecTempColPt in place, the first inside a bare block; the four nests count with j outside
//   and i inside (6270, 6595, 6710, 6756).
// - Functions and globals are defined in the DWARF's order (decl_lines and the order of the variable DIEs): the
//   static members' initialised definitions come after gLimitPrecisionOfBinarySearch (their .data order;
//   relVelCamCollisionVehiclesSqr is 0x3c23d70b, `0.1f * 0.1f`, one ulp above 0.01f), and
//   gbTryDoubleSidedCollision is first used in BuildCacheOfCameraCollision, which puts it after gpVehicleGettingInto
//   in .bss.
#include "Collision.h"
#include "ColBox.h"
#include "ColLine.h"
#include "ColModel.h"
#include "ColPoint.h"
#include "ColSphere.h"
#include "ColStore.h"
#include "ColTriangle.h"
#include "StoredCollPoly.h"
#include "../Core/Camera.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Core/SurfaceTable.h"
#include "../Core/player.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Core/World.h"
#include "../Maths/Vector2D.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskTypes.h"

CLinkList<CCollisionData *> CCollision::ms_colModelCache;
eLevelName CCollision::ms_collisionInMemory;
uint32 CCollision::ms_iProcessLineNumCrossings;

// the DWARF has this class (Collision.cpp:51) and an unused file static of it (Collision.cpp:85, no location); nothing
// here calls UpdateAverage, so its body isn't known. The constructor's body is the PC executable's copy (411e10)
class CLoopTimer
{
public:
    uint32 v0[100];
    uint32 v1[100];
    uint32 average0;
    uint32 average1;
    uint32 num;

    CLoopTimer() { num = 0; }

    void UpdateAverage();
};

static CLoopTimer loopTimer;

UInt8 Reds[1] = {255};
UInt8 Greens[1] = {255};
UInt8 Blues[1] = {255};

void CCollision::Init()
{
    ms_colModelCache.Init(50);
    ms_collisionInMemory = LEVEL_GENERIC;
    CColStore::Initialise();
}

void CCollision::Shutdown()
{
    CLink<CCollisionData *> *pNextLink = ms_colModelCache.GetLast()->GetPrevious();
    while (pNextLink != ms_colModelCache.GetFirst())
    {
        if (pNextLink->item)
            pNextLink->item->RemoveTrianglePlanes();
        pNextLink = pNextLink->GetPrevious();
    }
    ms_colModelCache.Shutdown();
    CColStore::Shutdown();
}

void CCollision::Update()
{
}

void CCollision::SortOutCollisionAfterLoad()
{
    CColStore::LoadCollision(TheCamera.m_cameraMatrix.GetTranslate(), false);
    CStreaming::LoadAllRequestedModels(false);
}

void CCollision::CalculateTrianglePlanes(CColModel *pModel)
{
    CCollisionData *pColData = pModel->GetCollisionData();
    if (pColData)
        CalculateTrianglePlanes(pColData);
}

void CCollision::CalculateTrianglePlanes(CCollisionData *pColData)
{
    CLink<CCollisionData *> *pLink;

    if (pColData->m_nNoOfTriangles == 0)
        return;

    if (pColData->m_pTrianglePlaneArray)
    {
        pLink = pColData->GetLinkPtr();
        pLink->Remove();
        ms_colModelCache.GetFirst()->Insert(pLink);
    }
    else
    {
        pLink = ms_colModelCache.Insert(pColData);
        if (pLink == NULL)
        {
            CLink<CCollisionData *> *pOldLink = ms_colModelCache.GetLast()->GetPrevious();
            pOldLink->item->RemoveTrianglePlanes();
            ms_colModelCache.Remove(pOldLink);
            pLink = ms_colModelCache.Insert(pColData);
        }
        pColData->CalculateTrianglePlanes();
        pColData->SetLinkPtr(pLink);
    }
}

void CCollision::RemoveTrianglePlanes(CColModel *pModel)
{
    CCollisionData *pColData = pModel->GetCollisionData();
    if (pColData)
        RemoveTrianglePlanes(pColData);
}

void CCollision::RemoveTrianglePlanes(CCollisionData *pColData)
{
    if (pColData->m_pTrianglePlaneArray == NULL)
        return;
    CLink<CCollisionData *> *pLink = pColData->GetLinkPtr();
    ms_colModelCache.Remove(pLink);
    pColData->RemoveTrianglePlanes();
}

bool CCollision::TestSphereSphere(const CColSphere &sphereA, const CColSphere &sphereB)
{
    return (sphereA.m_vecCentre - sphereB.m_vecCentre).MagnitudeSqr() <
           CMaths::Sqr(sphereA.m_fRadius + sphereB.m_fRadius);
}

bool CCollision::ProcessSphereSphere(const CColSphere &sphereA, const CColSphere &sphereB, CColPoint &colPoint,
                                     float &fDistanceSqr)
{
    CVector vec = sphereA.m_vecCentre - sphereB.m_vecCentre;
    float fMagnitude = vec.Magnitude() - sphereB.m_fRadius;
    float fDepth = sphereA.m_fRadius - fMagnitude;
    fMagnitude = CMaths::Max(fMagnitude, 0.0f);

    float fMagnitudeSqr = CMaths::Sqr(fMagnitude);
    if (fMagnitude < sphereA.m_fRadius && fMagnitudeSqr < fDistanceSqr)
    {
        vec.Normalise();
        colPoint.SetPosition(sphereA.m_vecCentre - fMagnitude * vec);
        colPoint.SetNormal(vec);
        colPoint.SetDataA(sphereA.m_data);
        colPoint.SetDataB(sphereB.m_data);
        colPoint.SetDepth(fDepth);
        fDistanceSqr = fMagnitudeSqr;
        return true;
    }
    return false;
}

void CalculateColPointInsideBox(const CBox &box, const CVector &vec, CColPoint &colPoint)
{
    CVector vecDistanceAlt = vec - (box.m_vecMax + box.m_vecMin) / 2.0f;
    float fDepthX = vecDistanceAlt.x > 0.0f ? box.m_vecMax.x - vec.x : vec.x - box.m_vecMin.x;
    float fDepthY = vecDistanceAlt.y > 0.0f ? box.m_vecMax.y - vec.y : vec.y - box.m_vecMin.y;
    float fDepthZ = vecDistanceAlt.z > 0.0f ? box.m_vecMax.z - vec.z : vec.z - box.m_vecMin.z;

    colPoint.SetPosition(vec);

    if (fDepthX < fDepthY && fDepthX < fDepthZ)
    {
        if (vecDistanceAlt.x > 0.0f)
            colPoint.SetNormal(CVector(1.0f, 0.0f, 0.0f));
        else
            colPoint.SetNormal(CVector(-1.0f, 0.0f, 0.0f));
        colPoint.SetDepth(fDepthX);
    }
    else if (fDepthY < fDepthX && fDepthY < fDepthZ)
    {
        if (vecDistanceAlt.y > 0.0f)
            colPoint.SetNormal(CVector(0.0f, 1.0f, 0.0f));
        else
            colPoint.SetNormal(CVector(0.0f, -1.0f, 0.0f));
        colPoint.SetDepth(fDepthY);
    }
    else
    {
        if (vecDistanceAlt.z > 0.0f)
            colPoint.SetNormal(CVector(0.0f, 0.0f, 1.0f));
        else
            colPoint.SetNormal(CVector(0.0f, 0.0f, -1.0f));
        colPoint.SetDepth(fDepthZ);
    }
}

bool CCollision::TestSphereBox(const CSphere &sphere, const CBox &box)
{
    if (sphere.m_vecCentre.x + sphere.m_fRadius < box.m_vecMin.x ||
        sphere.m_vecCentre.x - sphere.m_fRadius > box.m_vecMax.x)
        return false;
    if (sphere.m_fRadius + sphere.m_vecCentre.y < box.m_vecMin.y ||
        sphere.m_vecCentre.y - sphere.m_fRadius > box.m_vecMax.y)
        return false;
    if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
        sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
        return false;
    return true;
}

bool CCollision::ProcessSphereBox(const CColSphere &sphere, const CColBox &box, CColPoint &colPoint,
                                  float &fDistanceSqr)
{
    CVector vec;

    if (sphere.m_vecCentre.x + sphere.m_fRadius < box.m_vecMin.x ||
        sphere.m_vecCentre.x - sphere.m_fRadius > box.m_vecMax.x)
        return false;
    if (sphere.m_vecCentre.x < box.m_vecMin.x)
    {
        if (sphere.m_fRadius + sphere.m_vecCentre.y < box.m_vecMin.y ||
            sphere.m_vecCentre.y - sphere.m_fRadius > box.m_vecMax.y)
            return false;
        if (sphere.m_vecCentre.y < box.m_vecMin.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMin.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMin.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMin.y, sphere.m_vecCentre.z);
            }
        }
        else if (sphere.m_vecCentre.y > box.m_vecMax.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMax.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMax.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMin.x, box.m_vecMax.y, sphere.m_vecCentre.z);
            }
        }
        else
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMin.x, sphere.m_vecCentre.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMin.x, sphere.m_vecCentre.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMin.x, sphere.m_vecCentre.y, sphere.m_vecCentre.z);
            }
        }
    }
    else if (sphere.m_vecCentre.x > box.m_vecMax.x)
    {
        if (sphere.m_fRadius + sphere.m_vecCentre.y < box.m_vecMin.y ||
            sphere.m_vecCentre.y - sphere.m_fRadius > box.m_vecMax.y)
            return false;
        if (sphere.m_vecCentre.y < box.m_vecMin.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMin.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMin.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMin.y, sphere.m_vecCentre.z);
            }
        }
        else if (sphere.m_vecCentre.y > box.m_vecMax.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMax.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMax.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMax.x, box.m_vecMax.y, sphere.m_vecCentre.z);
            }
        }
        else
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(box.m_vecMax.x, sphere.m_vecCentre.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(box.m_vecMax.x, sphere.m_vecCentre.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(box.m_vecMax.x, sphere.m_vecCentre.y, sphere.m_vecCentre.z);
            }
        }
    }
    else
    {
        if (sphere.m_fRadius + sphere.m_vecCentre.y < box.m_vecMin.y ||
            sphere.m_vecCentre.y - sphere.m_fRadius > box.m_vecMax.y)
            return false;
        if (sphere.m_vecCentre.y < box.m_vecMin.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMin.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMin.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMin.y, sphere.m_vecCentre.z);
            }
        }
        else if (sphere.m_vecCentre.y > box.m_vecMax.y)
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMax.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMax.y, box.m_vecMax.z);
            }
            else
            {
                vec = CVector(sphere.m_vecCentre.x, box.m_vecMax.y, sphere.m_vecCentre.z);
            }
        }
        else
        {
            if (sphere.m_fRadius + sphere.m_vecCentre.z < box.m_vecMin.z ||
                sphere.m_vecCentre.z - sphere.m_fRadius > box.m_vecMax.z)
                return false;
            if (sphere.m_vecCentre.z < box.m_vecMin.z)
            {
                vec = CVector(sphere.m_vecCentre.x, sphere.m_vecCentre.y, box.m_vecMin.z);
            }
            else if (sphere.m_vecCentre.z > box.m_vecMax.z)
            {
                vec = CVector(sphere.m_vecCentre.x, sphere.m_vecCentre.y, box.m_vecMax.z);
            }
            else
            {
                CalculateColPointInsideBox(box, sphere.m_vecCentre, colPoint);
                colPoint.SetDepth(colPoint.GetDepth() + sphere.m_fRadius);
                colPoint.SetPosition(colPoint.GetPosition() - sphere.m_fRadius * colPoint.GetNormal());
                colPoint.SetDataA(sphere.m_data);
                colPoint.SetDataB(box.m_data);
                fDistanceSqr = 0.0f;
                return true;
            }
        }
    }

    CVector vecDistance = sphere.m_vecCentre - vec;
    float fMagnitudeSqr = vecDistance.MagnitudeSqr();
    if (fMagnitudeSqr < fDistanceSqr)
    {
        float fMagnitude = CMaths::Sqrt(fMagnitudeSqr);
        if (fMagnitude <= sphere.m_fRadius)
        {
            colPoint.SetPosition(vec);
            colPoint.SetNormal(vecDistance / fMagnitude);
            colPoint.SetDataA(sphere.m_data);
            colPoint.SetDataB(box.m_data);
            colPoint.SetDepth(sphere.m_fRadius - fMagnitude);
            fDistanceSqr = fMagnitudeSqr;
            return true;
        }
    }
    return false;
}

bool CCollision::PointInTriangle(const CVector &testPoint, const CVector *triPts)
{
    CVector e10 = triPts[1] - triPts[0];
    CVector e20 = triPts[2] - triPts[0];

    float a = DotProduct(e10, e10);
    float c = DotProduct(e20, e20);
    float b = DotProduct(e10, e20);

    float ac_bb = a * c - b * b;

    CVector vp = testPoint - triPts[0];

    float d = DotProduct(vp, e10);
    float e = DotProduct(vp, e20);

    float x = d * c - e * b;
    if (x < 0.0f)
        return false;
    float y = e * a - d * b;
    if (y < 0.0f)
        return false;
    if (x + y > ac_bb)
        return false;
    return true;
}

bool CCollision::TestSphereTriangle(const CColSphere &sphere, const CollisionVector *aVectors,
                                    const CColTriangle &triangle, const CColTrianglePlane &plane)
{
    CVector A;
    A.x = aVectors[triangle.m_nIndex1].x - sphere.m_vecCentre.x;
    A.y = aVectors[triangle.m_nIndex1].y - sphere.m_vecCentre.y;
    A.z = aVectors[triangle.m_nIndex1].z - sphere.m_vecCentre.z;

    CVector B;
    B.x = aVectors[triangle.m_nIndex2].x - sphere.m_vecCentre.x;
    B.y = aVectors[triangle.m_nIndex2].y - sphere.m_vecCentre.y;
    B.z = aVectors[triangle.m_nIndex2].z - sphere.m_vecCentre.z;

    CVector C;
    C.x = aVectors[triangle.m_nIndex3].x - sphere.m_vecCentre.x;
    C.y = aVectors[triangle.m_nIndex3].y - sphere.m_vecCentre.y;
    C.z = aVectors[triangle.m_nIndex3].z - sphere.m_vecCentre.z;

    const CVector AB = B - A;
    const float rr = sphere.m_fRadius * sphere.m_fRadius;
    CVector V = CrossProduct(B - A, C - A);
    const float d = DotProduct(A, V);
    const float e = DotProduct(V, V);
    if (d * d > rr * e)
        return false;

    const float aa = DotProduct(A, A);
    const float ab = DotProduct(A, B);
    const float ac = DotProduct(A, C);

    if (aa > rr && ab > aa && ac > aa)
        return false;

    const float bb = DotProduct(B, B);
    const float bc = DotProduct(B, C);
    if (bb > rr && ab > bb && bc > bb)
        return false;

    const float cc = DotProduct(C, C);
    if (cc > rr && ac > cc && bc > cc)
        return false;

    const float d1 = ab - aa;
    const float e1 = DotProduct(AB, AB);
    const CVector Q1 = A * e1 - d1 * AB;
    const CVector QC = C * e1 - Q1;
    if (DotProduct(Q1, Q1) > rr * e1 * e1 && DotProduct(Q1, QC) > 0.0f)
        return false;

    const CVector BC = C - B;
    const float d2 = bc - bb;
    const float e2 = DotProduct(BC, BC);
    const CVector Q2 = B * e2 - d2 * BC;
    const CVector QA = A * e2 - Q2;
    if (DotProduct(Q2, Q2) > rr * e2 * e2 && DotProduct(Q2, QA) > 0.0f)
        return false;

    const CVector CA = A - C;
    const float d3 = ac - cc;
    const float e3 = DotProduct(CA, CA);
    const CVector Q3 = C * e3 - d3 * CA;
    const CVector QB = B * e3 - Q3;
    if (DotProduct(Q3, Q3) > rr * e3 * e3 && DotProduct(Q3, QB) > 0.0f)
        return false;

    return true;
}

bool CCollision::ProcessSphereTriangle(const CColSphere &sphere, const CollisionVector *aVectors,
                                       const CColTriangle &triangle, const CColTrianglePlane &plane,
                                       CColPoint &colPoint, float &fDistanceSqr)
{
    CVector normal;
    plane.GetNormal(normal);

    float fDistanceToPlane = DotProduct(sphere.m_vecCentre, normal) - plane.GetNormalOffset();

    if (CMaths::Abs(fDistanceToPlane) > sphere.m_fRadius || CMaths::Sqr(fDistanceToPlane) > fDistanceSqr)
        return false;

    CVector vec1, vec2, vec3;
    DecompressTranslationVector(vec1, aVectors[triangle.m_nIndex1]);
    DecompressTranslationVector(vec2, aVectors[triangle.m_nIndex2]);
    DecompressTranslationVector(vec3, aVectors[triangle.m_nIndex3]);

    CVector vecAxisA = vec2 - vec1;
    float fMagnitude = vecAxisA.Magnitude();
    vecAxisA /= fMagnitude;

    CVector vecAxisB = CrossProduct(vecAxisA, normal);

    float fCoorVec1A = fMagnitude;
    float fCoorVec1B = 0.0f;

    CVector vec = vec3 - vec1;
    float fCoorVec2A = DotProduct(vec, vecAxisA);
    float fCoorVec2B = DotProduct(vec, vecAxisB);

    vec = sphere.m_vecCentre - vec1;
    float fCoorPointA = DotProduct(vec, vecAxisA);
    float fCoorPointB = DotProduct(vec, vecAxisB);

    int32 nNoOfEdgesWithin = 0;
    bool bWithin1 = false;
    bool bWithin2 = false;
    bool bWithin3 = false;

    if ((fCoorVec1A * fCoorPointB - fCoorPointA * fCoorVec1B) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin1 = true;
    }
    if ((fCoorPointA * fCoorVec2B - fCoorVec2A * fCoorPointB) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin2 = true;
    }
    if (((fCoorVec2A - fCoorVec1A) * (fCoorPointB - fCoorVec1B) -
         (fCoorVec2B - fCoorVec1B) * (fCoorPointA - fCoorVec1A)) >= 0.0f)
    {
        nNoOfEdgesWithin++;
        bWithin3 = true;
    }

    float fFinalDistance;
    CVector vecFinalPoint;

    switch (nNoOfEdgesWithin)
    {
    case 3:
        fFinalDistance = CMaths::Abs(fDistanceToPlane);
        vecFinalPoint = sphere.m_vecCentre - normal * fDistanceToPlane;
        break;
    case 2:
        if (!bWithin1)
        {
            float fLengthSqr = fCoorVec1A * fCoorVec1A + fCoorVec1B * fCoorVec1B;
            float fOnAxis = (fCoorVec1A * fCoorPointA + fCoorVec1B * fCoorPointB) / fLengthSqr;

            if (fOnAxis <= 0.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
                vecFinalPoint = vec1;
            }
            else if (fOnAxis >= 1.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
                vecFinalPoint = vec2;
            }
            else
            {
                float fToLineDist = (fCoorVec1A * fCoorPointB - fCoorPointA * fCoorVec1B) / CMaths::Sqrt(fLengthSqr);
                fFinalDistance = CMaths::Sqrt(CMaths::Sqr(fDistanceToPlane) + fToLineDist * fToLineDist);
                vecFinalPoint = vec1 + (vec2 - vec1) * fOnAxis;
            }
        }
        else if (!bWithin2)
        {
            float fLengthSqr = fCoorVec2A * fCoorVec2A + fCoorVec2B * fCoorVec2B;
            float fOnAxis = (fCoorVec2A * fCoorPointA + fCoorVec2B * fCoorPointB) / fLengthSqr;

            if (fOnAxis <= 0.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
                vecFinalPoint = vec1;
            }
            else if (fOnAxis >= 1.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
                vecFinalPoint = vec3;
            }
            else
            {
                float fToLineDist = (fCoorVec2A * fCoorPointB - fCoorPointA * fCoorVec2B) / CMaths::Sqrt(fLengthSqr);
                fFinalDistance = CMaths::Sqrt(CMaths::Sqr(fDistanceToPlane) + fToLineDist * fToLineDist);
                vecFinalPoint = vec1 + (vec3 - vec1) * fOnAxis;
            }
        }
        else
        {
            float fDeltaA = fCoorVec2A - fCoorVec1A;
            float fDeltaB = fCoorVec2B - fCoorVec1B;
            float fLengthSqr = fDeltaA * fDeltaA + fDeltaB * fDeltaB;
            float fOnAxis = (fDeltaA * (fCoorPointA - fCoorVec1A) + fDeltaB * (fCoorPointB - fCoorVec1B)) / fLengthSqr;

            if (fOnAxis <= 0.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
                vecFinalPoint = vec2;
            }
            else if (fOnAxis >= 1.0f)
            {
                fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
                vecFinalPoint = vec3;
            }
            else
            {
                float fToLineDist = (fDeltaA * (fCoorPointB - fCoorVec1B) - fDeltaB * (fCoorPointA - fCoorVec1A)) /
                                    CMaths::Sqrt(fLengthSqr);
                fFinalDistance = CMaths::Sqrt(CMaths::Sqr(fDistanceToPlane) + fToLineDist * fToLineDist);
                vecFinalPoint = vec2 + (vec3 - vec2) * fOnAxis;
            }
        }
        break;
    case 1:
        if (bWithin1)
        {
            fFinalDistance = (sphere.m_vecCentre - vec3).Magnitude();
            vecFinalPoint = vec3;
        }
        else if (bWithin2)
        {
            fFinalDistance = (sphere.m_vecCentre - vec2).Magnitude();
            vecFinalPoint = vec2;
        }
        else
        {
            fFinalDistance = (sphere.m_vecCentre - vec1).Magnitude();
            vecFinalPoint = vec1;
        }
        break;
    default:
        fFinalDistance = fDistanceSqr;
        break;
    }

    float fFinalDistanceSqr = CMaths::Sqr(fFinalDistance);

    if (fFinalDistance < sphere.m_fRadius && fFinalDistanceSqr < fDistanceSqr)
    {
        CVector vecNormal = sphere.m_vecCentre - vecFinalPoint;
        vecNormal.Normalise();
        colPoint.SetPosition(vecFinalPoint);
        colPoint.SetNormal(vecNormal);
        colPoint.SetDataA(sphere.m_data);
        colPoint.SetSurfaceTypeB(triangle.m_nSurfaceType);
        colPoint.SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
        colPoint.SetDepth(sphere.m_fRadius - fFinalDistance);
        fDistanceSqr = fFinalDistanceSqr;
        return true;
    }

    return false;
}

bool CCollision::TestLineSphere(const CColLine &line, const CColSphere &sphere)
{
    CVector vecDirection = line.m_vecEnd - line.m_vecStart;
    float fMagnitude = vecDirection.Magnitude();

    CVector vec = sphere.m_vecCentre - line.m_vecStart;

    if (fMagnitude < 0.000001f)
        return vec.MagnitudeSqr() <= sphere.m_fRadius * sphere.m_fRadius;

    float fDistance = DotProduct(vecDirection, vec);

    float b = -2.0f * fDistance;
    float c = sphere.m_vecCentre.MagnitudeSqr() + line.m_vecStart.MagnitudeSqr() -
              2.0f * DotProduct(line.m_vecStart, sphere.m_vecCentre) - sphere.m_fRadius * sphere.m_fRadius;
    float d = b * b - 4.0f * CMaths::Sqr(fMagnitude) * c;
    if (d < 0.0f)
        return false;

    float fRatio = (-b - CMaths::Sqrt(d)) / (2.0f * CMaths::Sqr(fMagnitude));
    if (fRatio < 0.0f || fRatio > 1.0f)
        return false;
    return true;
}

float CCollision::DistToLine(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint)
{
    CVector vecDirection = *pVecEnd - *pVecStart;
    CVector vec = *pPoint - *pVecStart;
    float fDistanceAlongLine = DotProduct(vecDirection, vec);
    if (fDistanceAlongLine <= 0.0f)
        return vec.Magnitude();

    float fMagnitudeSqr = vecDirection.MagnitudeSqr();
    if (fDistanceAlongLine >= fMagnitudeSqr)
        return (*pPoint - *pVecEnd).Magnitude();

    float Val = vec.MagnitudeSqr() - fDistanceAlongLine * fDistanceAlongLine / fMagnitudeSqr;
    if (Val <= 0.0f)
        return 0.0f;
    return CMaths::Sqrt(Val);
}

float CCollision::DistToLineSqr(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint)
{
    CVector vecDirection = *pVecEnd - *pVecStart;
    CVector vec = *pPoint - *pVecStart;
    float fDistanceAlongLine = DotProduct(vecDirection, vec);
    if (fDistanceAlongLine <= 0.0f)
        return vec.MagnitudeSqr();

    float fMagnitudeSqr = vecDirection.MagnitudeSqr();
    if (fDistanceAlongLine >= fMagnitudeSqr)
        return (*pPoint - *pVecEnd).MagnitudeSqr();

    float Val = vec.MagnitudeSqr() - fDistanceAlongLine * fDistanceAlongLine / fMagnitudeSqr;
    if (Val <= 0.0f)
        return 0.0f;
    return Val;
}

float CCollision::DistToMathematicalLine(const CVector *pVecStart, const CVector *pVecEnd, const CVector *pPoint)
{
    CVector vecDirection = *pVecEnd - *pVecStart;

    CVector vec = *pPoint - *pVecStart;
    float fDistanceAlongLine = DotProduct(vec, vecDirection);

    float Val = vec.MagnitudeSqr() - fDistanceAlongLine * fDistanceAlongLine / vecDirection.MagnitudeSqr();
    if (Val > 0.0f)
        return CMaths::Sqrt(Val);
    return 0.0f;
}

float CCollision::DistToMathematicalLine2D(float LineStartX, float LineStartY, float LineDirX, float LineDirY,
                                           float PointX, float PointY)
{
    float DeltaX = PointX - LineStartX;
    float DeltaY = PointY - LineStartY;

    float fDistanceAlongLine = DeltaX * LineDirX + DeltaY * LineDirY;

    float Val = DeltaX * DeltaX + DeltaY * DeltaY - fDistanceAlongLine * fDistanceAlongLine;
    if (Val > 0.0f)
        return CMaths::Sqrt(Val);
    return 0.0f;
}

float CCollision::DistAlongLine2D(float LineStartX, float LineStartY, float LineDirX, float LineDirY, float PointX,
                                  float PointY)
{
    float DeltaX = PointX - LineStartX;
    float DeltaY = PointY - LineStartY;

    float fDistanceAlongLine = DeltaX * LineDirX + DeltaY * LineDirY;
    return fDistanceAlongLine;
}

bool CCollision::ProcessLineSphere(const CColLine &line, const CColSphere &sphere, CColPoint &colPoint,
                                   float &fCollisionRatio)
{
    CVector vecDirection = line.m_vecEnd - line.m_vecStart;
    float fMagnitudeSqr = vecDirection.MagnitudeSqr();

    CVector vec = sphere.m_vecCentre - line.m_vecStart;
    float fDistance = DotProduct(vecDirection, vec);

    float b = fDistance;
    float c = vec.MagnitudeSqr() - CMaths::Sqr(sphere.m_fRadius);
    float d = CMaths::Sqr(b) - fMagnitudeSqr * c;

    if (d < 0.0f)
        return false;

    float fRatio = (b - CMaths::Sqrt(d)) / fMagnitudeSqr;

    if (fRatio < 0.0f || fRatio > 1.0f)
        return false;

    if (fRatio < fCollisionRatio)
    {
        CVector vecPosition = line.m_vecStart + vecDirection * fRatio;
        CVector vecNormal = vecPosition - sphere.m_vecCentre;
        vecNormal.Normalise();
        colPoint.SetPosition(vecPosition);
        colPoint.SetNormal(vecNormal);
        colPoint.SetDataB(sphere.m_data);
        colPoint.SetSurfaceTypeA(SURFACE_TYPE_DEFAULT);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
        fCollisionRatio = fRatio;
        ms_iProcessLineNumCrossings += 2;
        return true;
    }
    return false;
}

bool CCollision::TestLineBox_DW(const CColLine &line, const CBox &box)
{
    // One element per line, as the DWARF's inlined operator- calls (lines 2208-2211) have them: the order sets the
    // order of the loads, and so Reassociate's ranks (rd.z * r in the x block).
    // clang-format off
    CVector d[4] = {box.m_vecMax - line.m_vecStart,
                    line.m_vecStart - box.m_vecMin,
                    box.m_vecMax - line.m_vecEnd,
                    line.m_vecEnd - box.m_vecMin};
    // clang-format on

    // An outcode per point from the differences' sign bits: a bit per box face the point is outside (bit 0: x below
    // the minimum, bit 1: above the maximum, then y and z). Both points outside one face: no hit; either inside the
    // box: a hit; otherwise the line is tested against each face it crosses
    uint32 *p = (uint32 *)d;
    int32 s = ((p[0] >> 31) << 1) | ((p[1] >> 31) << 3) | ((p[2] >> 31) << 5) | (p[3] >> 31) | ((p[4] >> 31) << 2) |
              ((p[5] >> 31) << 4);
    int32 e = ((p[6] >> 31) << 1) | ((p[7] >> 31) << 3) | ((p[8] >> 31) << 5) | (p[9] >> 31) | ((p[10] >> 31) << 2) |
              ((p[11] >> 31) << 4);
    if (e & s)
        return false;
    if (e * s == 0)
        return true;
    int32 b = s | e;
    CVector rd = line.m_vecEnd - line.m_vecStart;
    float recip, x, y, z, r;

    if (b & 3)
    {
        recip = 1.0f / rd.x;
        if (b & 1)
        {
            r = d[1].x * recip;
            y = rd.y * -r + line.m_vecStart.y;
            z = rd.z * -r + line.m_vecStart.z;
            if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
        if (b & 2)
        {
            r = d[0].x * recip;
            y = rd.y * r + line.m_vecStart.y;
            z = rd.z * r + line.m_vecStart.z;
            if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
    }
    if (b & 12)
    {
        recip = 1.0f / rd.y;
        if (b & 4)
        {
            r = d[1].y * recip;
            x = rd.x * -r + line.m_vecStart.x;
            z = rd.z * -r + line.m_vecStart.z;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
        if (b & 8)
        {
            r = d[0].y * recip;
            x = rd.x * r + line.m_vecStart.x;
            z = rd.z * r + line.m_vecStart.z;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
                return true;
        }
    }
    if (b & 48)
    {
        recip = 1.0f / rd.z;
        if (b & 16)
        {
            r = d[1].z * recip;
            x = rd.x * -r + line.m_vecStart.x;
            y = rd.y * -r + line.m_vecStart.y;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
                return true;
        }
        if (b & 32)
        {
            r = d[0].z * recip;
            x = rd.x * r + line.m_vecStart.x;
            y = rd.y * r + line.m_vecStart.y;
            if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
                return true;
        }
    }
    return false;
}

bool CCollision::TestLineBox(const CColLine &line, const CBox &box)
{
    bool res = TestLineBox_DW(line, box);
    return res;
}

bool CCollision::TestVerticalLineBox(const CColLine &Line, const CBox &box)
{
    float MinZ, MaxZ;

    if (Line.m_vecStart.x <= box.m_vecMin.x || Line.m_vecStart.y <= box.m_vecMin.y ||
        Line.m_vecStart.x >= box.m_vecMax.x || Line.m_vecStart.y >= box.m_vecMax.y)
        return false;

    if (Line.m_vecStart.z < Line.m_vecEnd.z)
    {
        MinZ = Line.m_vecStart.z;
        MaxZ = Line.m_vecEnd.z;
    }
    else
    {
        MinZ = Line.m_vecEnd.z;
        MaxZ = Line.m_vecStart.z;
    }

    if (MinZ > box.m_vecMax.z || MaxZ < box.m_vecMin.z)
        return false;

    return true;
}

bool CCollision::ProcessLineBox(const CColLine &line, const CColBox &box, CColPoint &colPoint, float &fCollisionRatio)
{
    CVector vecFinalPosition;
    CVector vecFinalNormal;
    float fFinalRatio = 1.0f;

    if (line.m_vecStart.x > box.m_vecMin.x && line.m_vecStart.y > box.m_vecMin.y &&
        line.m_vecStart.z > box.m_vecMin.z && line.m_vecStart.x < box.m_vecMax.x &&
        line.m_vecStart.y < box.m_vecMax.y && line.m_vecStart.z < box.m_vecMax.z)
    {
        if (line.m_vecEnd.x < box.m_vecMin.x || line.m_vecEnd.y < box.m_vecMin.y || line.m_vecEnd.z < box.m_vecMin.z ||
            line.m_vecEnd.x > box.m_vecMax.x || line.m_vecEnd.y > box.m_vecMax.y || line.m_vecEnd.z > box.m_vecMax.z)
            ms_iProcessLineNumCrossings++;

        CalculateColPointInsideBox(box, line.m_vecStart, colPoint);
        colPoint.SetSurfaceTypeA(SURFACE_TYPE_DEFAULT);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
        colPoint.SetDataB(box.m_data);
        fCollisionRatio = 0.0f;
        return true;
    }

    float fDistance1 = box.m_vecMin.x - line.m_vecStart.x;
    float fDistance2 = box.m_vecMin.x - line.m_vecEnd.x;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(box.m_vecMin.x, y, z);
                vecFinalNormal = CVector(-1.0f, 0.0f, 0.0f);
            }
        }
    }

    fDistance1 = line.m_vecStart.x - box.m_vecMax.x;
    fDistance2 = line.m_vecEnd.x - box.m_vecMax.x;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (y > box.m_vecMin.y && y < box.m_vecMax.y && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(box.m_vecMax.x, y, z);
                vecFinalNormal = CVector(1.0f, 0.0f, 0.0f);
            }
        }
    }

    fDistance1 = box.m_vecMin.y - line.m_vecStart.y;
    fDistance2 = box.m_vecMin.y - line.m_vecEnd.y;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(x, box.m_vecMin.y, z);
                vecFinalNormal = CVector(0.0f, -1.0f, 0.0f);
            }
        }
    }

    fDistance1 = line.m_vecStart.y - box.m_vecMax.y;
    fDistance2 = line.m_vecEnd.y - box.m_vecMax.y;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float z = (line.m_vecEnd.z - line.m_vecStart.z) * fRatio + line.m_vecStart.z;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && z > box.m_vecMin.z && z < box.m_vecMax.z)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(x, box.m_vecMax.y, z);
                vecFinalNormal = CVector(0.0f, 1.0f, 0.0f);
            }
        }
    }

    fDistance1 = box.m_vecMin.z - line.m_vecStart.z;
    fDistance2 = box.m_vecMin.z - line.m_vecEnd.z;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(x, y, box.m_vecMin.z);
                vecFinalNormal = CVector(0.0f, 0.0f, -1.0f);
            }
        }
    }

    fDistance1 = line.m_vecStart.z - box.m_vecMax.z;
    fDistance2 = line.m_vecEnd.z - box.m_vecMax.z;

    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        float x = (line.m_vecEnd.x - line.m_vecStart.x) * fRatio + line.m_vecStart.x;
        float y = (line.m_vecEnd.y - line.m_vecStart.y) * fRatio + line.m_vecStart.y;
        if (x > box.m_vecMin.x && x < box.m_vecMax.x && y > box.m_vecMin.y && y < box.m_vecMax.y)
        {
            if (fRatio < fFinalRatio)
            {
                fFinalRatio = fRatio;
                vecFinalPosition = CVector(x, y, box.m_vecMax.z);
                vecFinalNormal = CVector(0.0f, 0.0f, 1.0f);
            }
        }
    }

    if (fFinalRatio < fCollisionRatio)
    {
        colPoint.SetPosition(vecFinalPosition);
        colPoint.SetNormal(vecFinalNormal);
        colPoint.SetDataB(box.m_data);
        colPoint.SetSurfaceTypeA(SURFACE_TYPE_DEFAULT);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);
        fCollisionRatio = fFinalRatio;

        if (line.m_vecEnd.x < box.m_vecMin.x || line.m_vecEnd.y < box.m_vecMin.y || line.m_vecEnd.z < box.m_vecMin.z ||
            line.m_vecEnd.x > box.m_vecMax.x || line.m_vecEnd.y > box.m_vecMax.y || line.m_vecEnd.z > box.m_vecMax.z)
            ms_iProcessLineNumCrossings += 2;
        else
            ms_iProcessLineNumCrossings++;
        return true;
    }
    return false;
}

bool CCollision::Test2DLineAgainst2DLine(float Start1X, float Start1Y, float Delta1X, float Delta1Y, float Start2X,
                                         float Start2Y, float Delta2X, float Delta2Y)
{
    float DotPr1 = (Start2X - Start1X) * Delta1Y - (Start2Y - Start1Y) * Delta1X;
    float DotPr2 = (Start2X - Start1X + Delta2X) * Delta1Y - (Start2Y - Start1Y + Delta2Y) * Delta1X;
    if (DotPr1 * DotPr2 > 0.0f)
        return false;

    DotPr1 = (Start1X - Start2X) * Delta2Y - (Start1Y - Start2Y) * Delta2X;
    DotPr2 = (Start1X - Start2X + Delta1X) * Delta2Y - (Start1Y - Start2Y + Delta1Y) * Delta2X;
    if (DotPr1 * DotPr2 > 0.0f)
        return false;

    return true;
}

// the original's tweak floats (its DWARF: file-scope constants, Collision.cpp:2759 and 2760)
static TweakFloat DISK_MOVEMENT_HIT = 0.35f;
static TweakFloat DISK_NORM_DOTPROD_LIM = 0.77f;

bool ProcessDiscCollision(CColPoint &tempTriCol, const CMatrix &matBA, const CColDisk &disk, CColPoint &colPoint,
                          bool &lineCollision, float &lineRatio, CColPoint &lineColPoint)
{
    CVector vecTempColPt, vecTempColNorm;
    bool bCollided = false;
    float fWheelOffsetCalc;

    vecTempColPt = matBA * tempTriCol.GetPosition();
    vecTempColNorm = Multiply3x3(matBA, tempTriCol.GetNormal());

    if (CMaths::Abs(DotProduct(vecTempColNorm, disk.m_vecThickness)) < DISK_NORM_DOTPROD_LIM &&
        CMaths::Abs(DotProduct(disk.m_vecThickness, vecTempColPt - disk.m_vecCentre)) < disk.m_fThickness)
    {
        fWheelOffsetCalc = CMaths::Sqr(disk.m_fRadius) - CMaths::Sqr(vecTempColPt.y - disk.m_vecCentre.y) -
                           CMaths::Sqr(vecTempColPt.x - disk.m_vecCentre.x);
        fWheelOffsetCalc = vecTempColPt.z + CMaths::Sqrt(fWheelOffsetCalc);

        if (fWheelOffsetCalc >= lineRatio)
        {
            lineCollision = true;
            lineRatio = fWheelOffsetCalc;
            lineColPoint = tempTriCol;
            lineColPoint.SetDepth(tempTriCol.GetDepth());
        }
    }
    else if (disk.m_data.m_nPieceType <= 16 && tempTriCol.GetDepth() > colPoint.GetDepth())
    {
        colPoint = tempTriCol;
        colPoint.SetDepth(tempTriCol.GetDepth());
        colPoint.SetSurfaceTypeB(SURFACE_TYPE_WHEELBASE);
        bCollided = true;
    }
    return bCollided;
}

bool CCollision::TestLineTriangle(const CColLine &line, const CollisionVector *aVectors, const CColTriangle &triangle,
                                  const CColTrianglePlane &plane)
{
    CVector normal;
    plane.GetNormal(normal);

    float fNormalOffset = plane.GetNormalOffset();
    float fDistanceToPlane1 = DotProduct(normal, line.m_vecStart) - fNormalOffset;
    float fDistanceToPlane2 = DotProduct(normal, line.m_vecEnd) - fNormalOffset;
    if (fDistanceToPlane1 * fDistanceToPlane2 > 0.0f)
        return false;
    else
    {
        CVector vecDelta = line.m_vecEnd - line.m_vecStart;

        float a = normal.x;
        float b = normal.y;
        float c = normal.z;
        float d = fNormalOffset;

        float t = (d - a * line.m_vecStart.x - b * line.m_vecStart.y - c * line.m_vecStart.z) /
                  (a * vecDelta.x + b * vecDelta.y + c * vecDelta.z);
        CVector vecInter = line.m_vecStart + vecDelta * t;

        float fInterA, fInterB;
        float fVertex1A, fVertex1B, fVertex3A, fVertex3B, fVertex2A, fVertex2B;
        switch (plane.m_nPrincipalAxis)
        {
        case COLTRIANGLE_AXIS_POSX:
            fVertex1A = aVectors[triangle.m_nIndex1].y;
            fVertex1B = aVectors[triangle.m_nIndex1].z;
            fVertex2A = aVectors[triangle.m_nIndex2].y;
            fVertex2B = aVectors[triangle.m_nIndex2].z;
            fVertex3A = aVectors[triangle.m_nIndex3].y;
            fVertex3B = aVectors[triangle.m_nIndex3].z;
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_NEGX:
            fVertex1A = aVectors[triangle.m_nIndex1].y;
            fVertex1B = aVectors[triangle.m_nIndex1].z;
            fVertex3A = aVectors[triangle.m_nIndex2].y;
            fVertex3B = aVectors[triangle.m_nIndex2].z;
            fVertex2A = aVectors[triangle.m_nIndex3].y;
            fVertex2B = aVectors[triangle.m_nIndex3].z;
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_POSY:
            fVertex1A = aVectors[triangle.m_nIndex1].z;
            fVertex1B = aVectors[triangle.m_nIndex1].x;
            fVertex2A = aVectors[triangle.m_nIndex2].z;
            fVertex2B = aVectors[triangle.m_nIndex2].x;
            fVertex3A = aVectors[triangle.m_nIndex3].z;
            fVertex3B = aVectors[triangle.m_nIndex3].x;
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_NEGY:
            fVertex1A = aVectors[triangle.m_nIndex1].z;
            fVertex1B = aVectors[triangle.m_nIndex1].x;
            fVertex3A = aVectors[triangle.m_nIndex2].z;
            fVertex3B = aVectors[triangle.m_nIndex2].x;
            fVertex2A = aVectors[triangle.m_nIndex3].z;
            fVertex2B = aVectors[triangle.m_nIndex3].x;
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_POSZ:
            fVertex1A = aVectors[triangle.m_nIndex1].x;
            fVertex1B = aVectors[triangle.m_nIndex1].y;
            fVertex2A = aVectors[triangle.m_nIndex2].x;
            fVertex2B = aVectors[triangle.m_nIndex2].y;
            fVertex3A = aVectors[triangle.m_nIndex3].x;
            fVertex3B = aVectors[triangle.m_nIndex3].y;
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        case COLTRIANGLE_AXIS_NEGZ:
            fVertex1A = aVectors[triangle.m_nIndex1].x;
            fVertex1B = aVectors[triangle.m_nIndex1].y;
            fVertex3A = aVectors[triangle.m_nIndex2].x;
            fVertex3B = aVectors[triangle.m_nIndex2].y;
            fVertex2A = aVectors[triangle.m_nIndex3].x;
            fVertex2B = aVectors[triangle.m_nIndex3].y;
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        }

        if (((fVertex3A - fVertex1A) * (fInterB - fVertex1B) - (fVertex3B - fVertex1B) * (fInterA - fVertex1A)) < 0.0f)
            return false;
        if (((fVertex2A - fVertex1A) * (fInterB - fVertex1B) - (fVertex2B - fVertex1B) * (fInterA - fVertex1A)) > 0.0f)
            return false;
        if (((fVertex2A - fVertex3A) * (fInterB - fVertex3B) - (fVertex2B - fVertex3B) * (fInterA - fVertex3A)) < 0.0f)
            return false;

        return true;
    }
}

bool CCollision::ProcessLineTriangle(const CColLine &line, const CollisionVector *aVectors,
                                     const CColTriangle &triangle, const CColTrianglePlane &plane, CColPoint &colPoint,
                                     float &fCollisionRatio, CStoredCollPoly *pStoredPoly)
{
    CVector normal;
    plane.GetNormal(normal);

    float fNormalOffset = plane.GetNormalOffset();
    float fDistanceToPlane1 = DotProduct(normal, line.m_vecStart) - fNormalOffset;
    float fDistanceToPlane2 = DotProduct(normal, line.m_vecEnd) - fNormalOffset;
    if (fDistanceToPlane1 * fDistanceToPlane2 > 0.0f)
        return false;
    else
    {
        CVector vecDelta = line.m_vecEnd - line.m_vecStart;

        float a = normal.x;
        float b = normal.y;
        float c = normal.z;
        float d = fNormalOffset;

        float t = (d - a * line.m_vecStart.x - b * line.m_vecStart.y - c * line.m_vecStart.z) /
                  (a * vecDelta.x + b * vecDelta.y + c * vecDelta.z);
        CVector vecInter = line.m_vecStart + vecDelta * t;

        float fInterA, fInterB;
        float fVertex1A, fVertex1B, fVertex3A, fVertex3B, fVertex2A, fVertex2B;
        switch (plane.m_nPrincipalAxis)
        {
        case COLTRIANGLE_AXIS_POSX:
            fVertex1A = aVectors[triangle.m_nIndex1].y;
            fVertex1B = aVectors[triangle.m_nIndex1].z;
            fVertex2A = aVectors[triangle.m_nIndex2].y;
            fVertex2B = aVectors[triangle.m_nIndex2].z;
            fVertex3A = aVectors[triangle.m_nIndex3].y;
            fVertex3B = aVectors[triangle.m_nIndex3].z;
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_NEGX:
            fVertex1A = aVectors[triangle.m_nIndex1].y;
            fVertex1B = aVectors[triangle.m_nIndex1].z;
            fVertex3A = aVectors[triangle.m_nIndex2].y;
            fVertex3B = aVectors[triangle.m_nIndex2].z;
            fVertex2A = aVectors[triangle.m_nIndex3].y;
            fVertex2B = aVectors[triangle.m_nIndex3].z;
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_POSY:
            fVertex1A = aVectors[triangle.m_nIndex1].z;
            fVertex1B = aVectors[triangle.m_nIndex1].x;
            fVertex2A = aVectors[triangle.m_nIndex2].z;
            fVertex2B = aVectors[triangle.m_nIndex2].x;
            fVertex3A = aVectors[triangle.m_nIndex3].z;
            fVertex3B = aVectors[triangle.m_nIndex3].x;
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_NEGY:
            fVertex1A = aVectors[triangle.m_nIndex1].z;
            fVertex1B = aVectors[triangle.m_nIndex1].x;
            fVertex3A = aVectors[triangle.m_nIndex2].z;
            fVertex3B = aVectors[triangle.m_nIndex2].x;
            fVertex2A = aVectors[triangle.m_nIndex3].z;
            fVertex2B = aVectors[triangle.m_nIndex3].x;
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_POSZ:
            fVertex1A = aVectors[triangle.m_nIndex1].x;
            fVertex1B = aVectors[triangle.m_nIndex1].y;
            fVertex2A = aVectors[triangle.m_nIndex2].x;
            fVertex2B = aVectors[triangle.m_nIndex2].y;
            fVertex3A = aVectors[triangle.m_nIndex3].x;
            fVertex3B = aVectors[triangle.m_nIndex3].y;
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        case COLTRIANGLE_AXIS_NEGZ:
            fVertex1A = aVectors[triangle.m_nIndex1].x;
            fVertex1B = aVectors[triangle.m_nIndex1].y;
            fVertex3A = aVectors[triangle.m_nIndex2].x;
            fVertex3B = aVectors[triangle.m_nIndex2].y;
            fVertex2A = aVectors[triangle.m_nIndex3].x;
            fVertex2B = aVectors[triangle.m_nIndex3].y;
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        }

        if (((fVertex3A - fVertex1A) * (fInterB - fVertex1B) - (fVertex3B - fVertex1B) * (fInterA - fVertex1A)) < 0.0f)
            return false;
        if (((fVertex2A - fVertex1A) * (fInterB - fVertex1B) - (fVertex2B - fVertex1B) * (fInterA - fVertex1A)) > 0.0f)
            return false;
        if (((fVertex2A - fVertex3A) * (fInterB - fVertex3B) - (fVertex2B - fVertex3B) * (fInterA - fVertex3A)) < 0.0f)
            return false;

        if (t >= fCollisionRatio)
            return false;

        colPoint.SetPosition(vecInter);
        colPoint.SetNormal(normal);
        colPoint.SetSurfaceTypeB(triangle.m_nSurfaceType);
        colPoint.SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
        colPoint.SetLightingB(triangle.m_nLighting);
        colPoint.SetSurfaceTypeA(SURFACE_TYPE_DEFAULT);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);

        if (pStoredPoly)
        {
            DecompressTranslationVector(pStoredPoly->V1, aVectors[triangle.m_nIndex1]);
            DecompressTranslationVector(pStoredPoly->V2, aVectors[triangle.m_nIndex2]);
            DecompressTranslationVector(pStoredPoly->V3, aVectors[triangle.m_nIndex3]);
            pStoredPoly->bValidPolyStored = true;
            pStoredPoly->lighting = triangle.m_nLighting;
        }

        fCollisionRatio = t;
        return true;
    }
}

bool CCollision::TestLineOfSight(const CColLine &line, const CMatrix &mat, CColModel &colModel, bool bSeeThroughStuff,
                                 bool bShootThroughStuff)
{
    CCollisionData *pColData = colModel.GetCollisionData();
    if (pColData == NULL)
        return false;

    static CMatrix matTransform;

    Invert(mat, matTransform);

    CColLine lineTransform(matTransform * line.m_vecStart, matTransform * line.m_vecEnd);

    if (!TestLineBox(lineTransform, colModel.GetBoundBox()))
        return false;

    for (int32 i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;

        if (TestLineSphere(lineTransform, pColData->m_pSphereArray[i]))
            return true;
    }

    for (int32 i = 0; i < pColData->m_nNoOfBoxes; i++)
    {
        if ((bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType)) ||
            (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType)))
            continue;

        if (TestLineBox(lineTransform, pColData->m_pBoxArray[i]))
            return true;
    }

    CalculateTrianglePlanes(pColData);

    for (int32 i = 0; i < pColData->m_nNoOfTriangles; i++)
    {
        if ((bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pTriangleArray[i].m_nSurfaceType)) ||
            (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pTriangleArray[i].m_nSurfaceType)))
            continue;

        if (TestLineTriangle(lineTransform, pColData->m_pTriCompressedVectorArray, pColData->m_pTriangleArray[i],
                             pColData->m_pTrianglePlaneArray[i]))
            return true;
    }
    return false;
}

bool CCollision::ProcessLineOfSight(const CColLine &line, const CMatrix &mat, CColModel &colModel, CColPoint &colPoint,
                                    float &fCollisionRatio, bool bSeeThroughStuff, bool bShootThroughStuff)
{
    static CMatrix matTransform;
    CCollisionData *pColData = colModel.GetCollisionData();
    if (pColData == NULL)
        return false;

    Invert(mat, matTransform);

    CColLine lineTransform(matTransform * line.m_vecStart, matTransform * line.m_vecEnd);

    if (!TestLineBox(lineTransform, colModel.GetBoundBox()))
        return false;

    float fRatio = fCollisionRatio;

    for (int32 i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;

        ProcessLineSphere(lineTransform, pColData->m_pSphereArray[i], colPoint, fRatio);
    }

    for (int32 i = 0; i < pColData->m_nNoOfBoxes; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType))
            continue;

        ProcessLineBox(lineTransform, pColData->m_pBoxArray[i], colPoint, fRatio);
    }

    CalculateTrianglePlanes(pColData);

    for (int32 i = 0; i < pColData->m_nNoOfTriangles; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pTriangleArray[i].m_nSurfaceType))
            continue;
        if (bShootThroughStuff && g_surfaceInfos.IsShootThrough(pColData->m_pTriangleArray[i].m_nSurfaceType))
            continue;

        if (ProcessLineTriangle(lineTransform, pColData->m_pTriCompressedVectorArray, pColData->m_pTriangleArray[i],
                                pColData->m_pTrianglePlaneArray[i], colPoint, fRatio, NULL))
            ms_iProcessLineNumCrossings++;
    }

    if (fRatio < fCollisionRatio)
    {
        colPoint.SetPosition(mat * colPoint.GetPosition());
        colPoint.SetNormal(Multiply3x3(mat, colPoint.GetNormal()));
        fCollisionRatio = fRatio;
        return true;
    }
    return false;
}

bool CCollision::ProcessVerticalLineTriangle(const CColLine &line, const CollisionVector *aVectors,
                                             const CColTriangle &triangle, const CColTrianglePlane &plane,
                                             CColPoint &colPoint, float &fCollisionRatio, CStoredCollPoly *pStoredPoly)
{
    CVector vec1, vec2, vec3;

    DecompressTranslationVector(vec1, aVectors[triangle.m_nIndex1]);
    DecompressTranslationVector(vec2, aVectors[triangle.m_nIndex2]);
    DecompressTranslationVector(vec3, aVectors[triangle.m_nIndex3]);

    if (line.m_vecStart.x < vec1.x)
    {
        if (line.m_vecStart.x < vec2.x && line.m_vecStart.x < vec3.x)
            return false;
    }
    else
    {
        if (line.m_vecStart.x > vec2.x && line.m_vecStart.x > vec3.x)
            return false;
    }

    if (line.m_vecStart.y < vec1.y)
    {
        if (line.m_vecStart.y < vec2.y && line.m_vecStart.y < vec3.y)
            return false;
    }
    else
    {
        if (line.m_vecStart.y > vec2.y && line.m_vecStart.y > vec3.y)
            return false;
    }

    CVector normal;
    plane.GetNormal(normal);

    float fNormalOffset = plane.GetNormalOffset();
    float fDistanceToPlane1 = DotProduct(normal, line.m_vecStart) - fNormalOffset;
    float fDistanceToPlane2 = DotProduct(normal, line.m_vecEnd) - fNormalOffset;
    if (fDistanceToPlane1 * fDistanceToPlane2 > 0.0f)
        return false;
    else
    {
        float ZDelta = line.m_vecEnd.z - line.m_vecStart.z;

        float a = normal.x;
        float b = normal.y;
        float c = normal.z;
        float d = fNormalOffset;

        float t = (d - a * line.m_vecStart.x - b * line.m_vecStart.y - c * line.m_vecStart.z) / (c * ZDelta);

        CVector vecInter(line.m_vecStart.x, line.m_vecStart.y, line.m_vecStart.z + ZDelta * t);

        float fInterA, fInterB;
        float fVertex1A, fVertex1B, fVertex3A, fVertex3B, fVertex2A, fVertex2B;
        switch (plane.m_nPrincipalAxis)
        {
        case COLTRIANGLE_AXIS_POSX:
            fVertex1A = vec1.y;
            fVertex1B = vec1.z;
            fVertex2A = vec2.y;
            fVertex2B = vec2.z;
            fVertex3A = vec3.y;
            fVertex3B = vec3.z;
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_NEGX:
            fVertex1A = vec1.y;
            fVertex1B = vec1.z;
            fVertex3A = vec2.y;
            fVertex3B = vec2.z;
            fVertex2A = vec3.y;
            fVertex2B = vec3.z;
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_POSY:
            fVertex1A = vec1.z;
            fVertex1B = vec1.x;
            fVertex2A = vec2.z;
            fVertex2B = vec2.x;
            fVertex3A = vec3.z;
            fVertex3B = vec3.x;
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_NEGY:
            fVertex1A = vec1.z;
            fVertex1B = vec1.x;
            fVertex3A = vec2.z;
            fVertex3B = vec2.x;
            fVertex2A = vec3.z;
            fVertex2B = vec3.x;
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_POSZ:
            fVertex1A = vec1.x;
            fVertex1B = vec1.y;
            fVertex2A = vec2.x;
            fVertex2B = vec2.y;
            fVertex3A = vec3.x;
            fVertex3B = vec3.y;
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        case COLTRIANGLE_AXIS_NEGZ:
            fVertex1A = vec1.x;
            fVertex1B = vec1.y;
            fVertex3A = vec2.x;
            fVertex3B = vec2.y;
            fVertex2A = vec3.x;
            fVertex2B = vec3.y;
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        }

        if (((fVertex3A - fVertex1A) * (fInterB - fVertex1B) - (fVertex3B - fVertex1B) * (fInterA - fVertex1A)) < 0.0f)
            return false;
        if (((fVertex2A - fVertex1A) * (fInterB - fVertex1B) - (fVertex2B - fVertex1B) * (fInterA - fVertex1A)) > 0.0f)
            return false;
        if (((fVertex2A - fVertex3A) * (fInterB - fVertex3B) - (fVertex2B - fVertex3B) * (fInterA - fVertex3A)) < 0.0f)
            return false;

        if (t >= fCollisionRatio)
            return false;

        colPoint.SetPosition(line.m_vecStart + (line.m_vecEnd - line.m_vecStart) * t);
        colPoint.SetNormal(normal);
        colPoint.SetSurfaceTypeB(triangle.m_nSurfaceType);
        colPoint.SetPieceTypeB(COLPOINT_PIECETYPE_DEFAULT);
        colPoint.SetLightingB(triangle.m_nLighting);
        colPoint.SetSurfaceTypeA(SURFACE_TYPE_DEFAULT);
        colPoint.SetPieceTypeA(COLPOINT_PIECETYPE_DEFAULT);

        if (pStoredPoly)
        {
            pStoredPoly->V1 = vec1;
            pStoredPoly->V2 = vec2;
            pStoredPoly->V3 = vec3;
            pStoredPoly->bValidPolyStored = true;
            pStoredPoly->lighting = triangle.m_nLighting;
        }

        fCollisionRatio = t;
        return true;
    }
}

bool CCollision::ProcessVerticalLine(const CColLine &Line, const CMatrix &mat, CColModel &colModel, CColPoint &colPoint,
                                     float &fCollisionRatio, bool bSeeThroughStuff, bool bShootThroughStuff,
                                     CStoredCollPoly *pStoredPoly)
{
    CCollisionData *pColData = colModel.GetCollisionData();
    if (pColData == NULL)
        return false;

    static CStoredCollPoly TempStoredPoly;
    float DeltaX, DeltaY, DeltaZ;
    CColLine TempLine;
    int32 i;

    DeltaX = Line.m_vecStart.x - mat.tx;
    DeltaY = Line.m_vecStart.y - mat.ty;
    DeltaZ = Line.m_vecStart.z - mat.tz;
    TempLine.m_vecStart.x = DeltaX * mat.xx + DeltaY * mat.yx + DeltaZ * mat.zx;
    TempLine.m_vecStart.y = DeltaX * mat.xy + DeltaY * mat.yy + DeltaZ * mat.zy;
    TempLine.m_vecStart.z = DeltaX * mat.xz + DeltaY * mat.yz + DeltaZ * mat.zz;

    DeltaX = Line.m_vecEnd.x - mat.tx;
    DeltaY = Line.m_vecEnd.y - mat.ty;
    DeltaZ = Line.m_vecEnd.z - mat.tz;
    TempLine.m_vecEnd.x = DeltaX * mat.xx + DeltaY * mat.yx + DeltaZ * mat.zx;
    TempLine.m_vecEnd.y = DeltaX * mat.xy + DeltaY * mat.yy + DeltaZ * mat.zy;
    TempLine.m_vecEnd.z = DeltaX * mat.xz + DeltaY * mat.yz + DeltaZ * mat.zz;

    if (!TestLineBox(TempLine, colModel.GetBoundBox()))
        return false;

    float fRatio = fCollisionRatio;

    for (i = 0; i < pColData->m_nNoOfSpheres; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pSphereArray[i].m_data.m_nSurfaceType))
            continue;

        ProcessLineSphere(TempLine, pColData->m_pSphereArray[i], colPoint, fRatio);
    }

    for (i = 0; i < pColData->m_nNoOfBoxes; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pBoxArray[i].m_data.m_nSurfaceType))
            continue;

        ProcessLineBox(TempLine, pColData->m_pBoxArray[i], colPoint, fRatio);
    }

    CalculateTrianglePlanes(pColData);
    TempStoredPoly.bValidPolyStored = false;

    for (i = 0; i < pColData->m_nNoOfTriangles; i++)
    {
        if (bSeeThroughStuff && g_surfaceInfos.IsSeeThrough(pColData->m_pTriangleArray[i].m_nSurfaceType))
            continue;

        ProcessLineTriangle(TempLine, pColData->m_pTriCompressedVectorArray, pColData->m_pTriangleArray[i],
                            pColData->m_pTrianglePlaneArray[i], colPoint, fRatio, &TempStoredPoly);
    }

    if (fRatio < fCollisionRatio)
    {
        colPoint.SetPosition(mat * colPoint.GetPosition());
        colPoint.SetNormal(Multiply3x3(mat, colPoint.GetNormal()));
        if (pStoredPoly && TempStoredPoly.bValidPolyStored)
        {
            *pStoredPoly = TempStoredPoly;
            pStoredPoly->V1 = mat * pStoredPoly->V1;
            pStoredPoly->V2 = mat * pStoredPoly->V2;
            pStoredPoly->V3 = mat * pStoredPoly->V3;
        }
        fCollisionRatio = fRatio;
        return true;
    }
    return false;
}

bool CCollision::IsStoredPolyStillValidVerticalLine(const CVector &vecStart, float zEnd, CColPoint &colPoint,
                                                    CStoredCollPoly *pStoredPoly)
{
    CColLine line;
    UInt8 nPrincipalAxis;

    if (!pStoredPoly->bValidPolyStored)
        return false;

    line.m_vecStart = vecStart;
    line.m_vecEnd = vecStart;
    line.m_vecEnd.z = zEnd;

    CVector normal;
    float fNormalOffset;

    normal = CrossProduct(pStoredPoly->V3 - pStoredPoly->V1, pStoredPoly->V2 - pStoredPoly->V1);
    normal.Normalise();
    fNormalOffset = DotProduct(normal, pStoredPoly->V1);

    if (ABS(normal.x) > ABS(normal.y) && ABS(normal.x) > ABS(normal.z))
    {
        if (normal.x > 0.0f)
            nPrincipalAxis = COLTRIANGLE_AXIS_POSX;
        else
            nPrincipalAxis = COLTRIANGLE_AXIS_NEGX;
    }
    else if (ABS(normal.y) > ABS(normal.z))
    {
        if (normal.y > 0.0f)
            nPrincipalAxis = COLTRIANGLE_AXIS_POSY;
        else
            nPrincipalAxis = COLTRIANGLE_AXIS_NEGY;
    }
    else
    {
        if (normal.z > 0.0f)
            nPrincipalAxis = COLTRIANGLE_AXIS_POSZ;
        else
            nPrincipalAxis = COLTRIANGLE_AXIS_NEGZ;
    }

    float fDistanceToPlane1 = DotProduct(normal, line.m_vecStart) - fNormalOffset;
    float fDistanceToPlane2 = DotProduct(normal, line.m_vecEnd) - fNormalOffset;
    if (fDistanceToPlane1 * fDistanceToPlane2 > 0.0f)
    {
        pStoredPoly->bValidPolyStored = false;
        return false;
    }
    else
    {
        CVector vecDelta = line.m_vecEnd - line.m_vecStart;

        float a = normal.x;
        float b = normal.y;
        float c = normal.z;
        float d = fNormalOffset;

        float t = (d - a * line.m_vecStart.x - b * line.m_vecStart.y - c * line.m_vecStart.z) /
                  (a * vecDelta.x + b * vecDelta.y + c * vecDelta.z);
        CVector vecInter = line.m_vecStart + vecDelta * t;

        float fInterA, fInterB;
        float fVertex1A, fVertex1B, fVertex3A, fVertex3B, fVertex2A, fVertex2B;
        switch (nPrincipalAxis)
        {
        case COLTRIANGLE_AXIS_POSX:
            fVertex1A = pStoredPoly->V1.y;
            fVertex1B = pStoredPoly->V1.z;
            fVertex2A = pStoredPoly->V2.y;
            fVertex2B = pStoredPoly->V2.z;
            fVertex3A = pStoredPoly->V3.y;
            fVertex3B = pStoredPoly->V3.z;
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_NEGX:
            fVertex1A = pStoredPoly->V1.y;
            fVertex1B = pStoredPoly->V1.z;
            fVertex3A = pStoredPoly->V2.y;
            fVertex3B = pStoredPoly->V2.z;
            fVertex2A = pStoredPoly->V3.y;
            fVertex2B = pStoredPoly->V3.z;
            fInterA = vecInter.y;
            fInterB = vecInter.z;
            break;
        case COLTRIANGLE_AXIS_POSY:
            fVertex1A = pStoredPoly->V1.z;
            fVertex1B = pStoredPoly->V1.x;
            fVertex2A = pStoredPoly->V2.z;
            fVertex2B = pStoredPoly->V2.x;
            fVertex3A = pStoredPoly->V3.z;
            fVertex3B = pStoredPoly->V3.x;
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_NEGY:
            fVertex1A = pStoredPoly->V1.z;
            fVertex1B = pStoredPoly->V1.x;
            fVertex3A = pStoredPoly->V2.z;
            fVertex3B = pStoredPoly->V2.x;
            fVertex2A = pStoredPoly->V3.z;
            fVertex2B = pStoredPoly->V3.x;
            fInterA = vecInter.z;
            fInterB = vecInter.x;
            break;
        case COLTRIANGLE_AXIS_POSZ:
            fVertex1A = pStoredPoly->V1.x;
            fVertex1B = pStoredPoly->V1.y;
            fVertex2A = pStoredPoly->V2.x;
            fVertex2B = pStoredPoly->V2.y;
            fVertex3A = pStoredPoly->V3.x;
            fVertex3B = pStoredPoly->V3.y;
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        case COLTRIANGLE_AXIS_NEGZ:
            fVertex1A = pStoredPoly->V1.x;
            fVertex1B = pStoredPoly->V1.y;
            fVertex3A = pStoredPoly->V2.x;
            fVertex3B = pStoredPoly->V2.y;
            fVertex2A = pStoredPoly->V3.x;
            fVertex2B = pStoredPoly->V3.y;
            fInterA = vecInter.x;
            fInterB = vecInter.y;
            break;
        }

        if (((fVertex3A - fVertex1A) * (fInterB - fVertex1B) - (fVertex3B - fVertex1B) * (fInterA - fVertex1A)) >=
                0.0f &&
            ((fVertex2A - fVertex1A) * (fInterB - fVertex1B) - (fVertex2B - fVertex1B) * (fInterA - fVertex1A)) <=
                0.0f &&
            ((fVertex2A - fVertex3A) * (fInterB - fVertex3B) - (fVertex2B - fVertex3B) * (fInterA - fVertex3A)) >= 0.0f)
        {
            colPoint.SetPosition(vecInter);
            return true;
        }

        pStoredPoly->bValidPolyStored = false;
        return false;
    }
}

// CCollision::ProcessColModels' work arrays; names ours, not the original's (unconfirmed)
#define MAX_COL_SPHERES 128
#define MAX_COL_BOXES 64
#ifdef SAMP_BUILD
#define MAX_COL_TRIANGLES 4096
#else
#define MAX_COL_TRIANGLES 600
#endif
#define MAX_COL_LINES 16

int32 CCollision::ProcessColModels(const CMatrix &matA, CColModel &colModelA, const CMatrix &matB, CColModel &colModelB,
                                   CColPoint *aColPoints, CColPoint *aLineColPoints, float *aLineRatios,
                                   bool bReturnAllCollisions)
{
    static CColSphere aSpheresA[MAX_COL_SPHERES];
    static CColSphere aSpheresB[MAX_COL_SPHERES];
    static CColLine aLinesA[MAX_COL_LINES];
    static int32 aSphereIndicesA[MAX_COL_SPHERES];
    static int32 aSphereIndicesB[MAX_COL_SPHERES];
    static int32 aBoxIndicesA[MAX_COL_BOXES];
    static int32 aBoxIndicesB[MAX_COL_BOXES];
    static int32 aTriangleIndicesA[MAX_COL_TRIANGLES];
    static int32 aTriangleIndicesB[MAX_COL_TRIANGLES];
    static int32 aLineIndicesA[MAX_COL_LINES];
    static bool aCollided[MAX_COL_LINES];
    static CMatrix matAB;
    static CMatrix matBA;

    CColSphere *pSphere;

    CCollisionData *pColDataA = colModelA.GetCollisionData();
    CCollisionData *pColDataB = colModelB.GetCollisionData();

    bool bCollided = false;
    int32 i, j;

    if (pColDataA == NULL || pColDataB == NULL)
        return 0;

    matAB = Invert(matB, matAB);
    matAB *= matA;

    CColSphere sphereBoundA;
    sphereBoundA.m_fRadius = colModelA.GetBoundSphere().m_fRadius;
    sphereBoundA.m_vecCentre = matAB * colModelA.GetBoundSphere().m_vecCentre;

    if (!TestSphereBox(sphereBoundA, colModelB.GetBoundBox()))
        return 0;

    matBA = Invert(matA, matBA);
    matBA *= matB;

    for (i = 0; i < pColDataA->m_nNoOfSpheres; i++)
    {
        aSpheresA[i].m_fRadius = pColDataA->m_pSphereArray[i].m_fRadius;
        aSpheresA[i].m_vecCentre = matAB * pColDataA->m_pSphereArray[i].m_vecCentre;
        aSpheresA[i].m_data = pColDataA->m_pSphereArray[i].m_data;
    }

    int32 nNoOfSphereIndicesA = 0;
    for (i = 0; i < pColDataA->m_nNoOfSpheres; i++)
    {
        if (TestSphereBox(aSpheresA[i], colModelB.GetBoundBox()))
        {
            aSphereIndicesA[nNoOfSphereIndicesA] = i;
            nNoOfSphereIndicesA++;
        }
    }

    for (i = 0; i < pColDataB->m_nNoOfSpheres; i++)
    {
        aSpheresB[i].m_fRadius = pColDataB->m_pSphereArray[i].m_fRadius;
        aSpheresB[i].m_vecCentre = matBA * pColDataB->m_pSphereArray[i].m_vecCentre;
        aSpheresB[i].m_data = pColDataB->m_pSphereArray[i].m_data;
    }

    int32 nNoOfSphereIndicesB = 0;
    for (i = 0; i < pColDataB->m_nNoOfSpheres; i++)
    {
        if (TestSphereBox(aSpheresB[i], colModelA.GetBoundBox()))
        {
            aSphereIndicesB[nNoOfSphereIndicesB] = i;
            nNoOfSphereIndicesB++;
        }
    }

    if (nNoOfSphereIndicesA == 0 && pColDataA->m_nNoOfLines == 0 && nNoOfSphereIndicesB == 0)
        return 0;

    int32 nNoOfDiskIndicesB = 0;
    if (pColDataB->m_useDisksNotLines && pColDataB->m_nNoOfDisks > 0)
    {
        for (i = 0; i < pColDataB->m_nNoOfDisks; i++)
        {
            aSpheresB[i + pColDataB->m_nNoOfSpheres].m_fRadius = pColDataB->m_pDiskArray[i].m_fRadius;
            aSpheresB[i + pColDataB->m_nNoOfSpheres].m_vecCentre = matBA * pColDataB->m_pDiskArray[i].m_vecCentre;
            aSpheresB[i + pColDataB->m_nNoOfSpheres].m_data = pColDataB->m_pDiskArray[i].m_data;
        }

        int32 nNoOfSphereIndicesB = 0;
        for (i = 0; i < pColDataB->m_nNoOfDisks; i++)
        {
            if (TestSphereBox(aSpheresB[i + pColDataB->m_nNoOfSpheres], colModelA.GetBoundBox()))
            {
                aSphereIndicesB[nNoOfSphereIndicesB] = i;
                nNoOfSphereIndicesB++;
                nNoOfDiskIndicesB++;

                if (nNoOfSphereIndicesB >= MAX_COL_SPHERES)
                    break;
            }
        }
    }

    int32 nNoOfBoxIndicesB = 0;
    for (i = 0; i < pColDataB->m_nNoOfBoxes; i++)
    {
        if (TestSphereBox(sphereBoundA, pColDataB->m_pBoxArray[i]))
        {
            aBoxIndicesB[nNoOfBoxIndicesB] = i;
            nNoOfBoxIndicesB++;

            if (nNoOfBoxIndicesB >= MAX_COL_BOXES)
                break;
        }
    }

    CalculateTrianglePlanes(pColDataB);
    CColTrianglePlane *pPlanesB = pColDataB->m_pTrianglePlaneArray;

    int32 nNoOfTriangleIndicesB = 0;
    if (pColDataB->m_nNoOfTriangles)
    {
        if (pColDataB->m_useColModelSections)
        {
            for (i = 0; i < pColDataB->GetNoOfColModelSections(); i++)
            {
#ifdef SAMP_BUILD
                if (nNoOfTriangleIndicesB >= MAX_COL_TRIANGLES)
                    break;
#endif
                const CColModelSection &section = pColDataB->GetColModelSection(i);
                if (TestSphereBox(sphereBoundA, section.bb))
                {
                    for (j = section.startIndex; j <= section.endIndex; j++)
                    {
                        if (TestSphereTriangle(sphereBoundA, pColDataB->m_pTriCompressedVectorArray,
                                               pColDataB->m_pTriangleArray[j], pPlanesB[j]))
                        {
                            aTriangleIndicesB[nNoOfTriangleIndicesB] = j;
                            nNoOfTriangleIndicesB++;

#ifdef SAMP_BUILD
                            if (nNoOfTriangleIndicesB >= MAX_COL_TRIANGLES)
                                break;
#else
                            if (nNoOfTriangleIndicesB > 598)
                                break;
#endif
                        }
                    }
                }
            }
        }
        else
        {
            for (i = 0; i < pColDataB->m_nNoOfTriangles; i++)
            {
                if (TestSphereTriangle(sphereBoundA, pColDataB->m_pTriCompressedVectorArray,
                                       pColDataB->m_pTriangleArray[i], pPlanesB[i]))
                {
                    aTriangleIndicesB[nNoOfTriangleIndicesB] = i;
                    nNoOfTriangleIndicesB++;

#ifdef SAMP_BUILD
                    if (nNoOfTriangleIndicesB >= MAX_COL_TRIANGLES)
                        break;
#else
                    if (nNoOfTriangleIndicesB > 598)
                        break;
#endif
                }
            }
        }
    }

    if (nNoOfTriangleIndicesB == 0 && nNoOfSphereIndicesB == 0 && nNoOfBoxIndicesB == 0)
        return 0;

    int32 nNoOfCollisions = 0;
    aColPoints[nNoOfCollisions].SetDepth(-1.0f);

    for (j = 0; j < nNoOfSphereIndicesA; j++)
    {
        pSphere = &pColDataA->m_pSphereArray[aSphereIndicesA[j]];
        float fDistanceSqr = 1.0e24f;
        bCollided = false;

        for (i = 0; i < nNoOfSphereIndicesB; i++)
        {
            if (aSphereIndicesB[i] < pColDataB->m_nNoOfSpheres)
            {
                if (ProcessSphereSphere(aSpheresA[aSphereIndicesA[j]], pColDataB->m_pSphereArray[aSphereIndicesB[i]],
                                        aColPoints[nNoOfCollisions], fDistanceSqr))
                    bCollided = true;
            }
            else if (pColDataB->m_useDisksNotLines && pColDataB->m_nNoOfDisks)
            {
                if (ProcessSphereSphere(aSpheresA[aSphereIndicesA[j]],
                                        pColDataB->m_pDiskArray[aSphereIndicesB[i] - pColDataB->m_nNoOfSpheres],
                                        aColPoints[nNoOfCollisions], fDistanceSqr))
                    bCollided = true;
            }
        }

        for (i = 0; i < nNoOfBoxIndicesB; i++)
        {
            if (ProcessSphereBox(aSpheresA[aSphereIndicesA[j]], pColDataB->m_pBoxArray[aBoxIndicesB[i]],
                                 aColPoints[nNoOfCollisions], fDistanceSqr))
            {
                aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                bCollided = true;

                if (bReturnAllCollisions && pSphere->m_data.m_nPieceType <= 2 && nNoOfCollisions < 31)
                {
                    bCollided = false;
                    fDistanceSqr = 1.0e24f;
                    nNoOfCollisions++;
                    aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                }
            }
        }

        for (i = 0; i < nNoOfTriangleIndicesB; i++)
        {
            if (ProcessSphereTriangle(aSpheresA[aSphereIndicesA[j]], pColDataB->m_pTriCompressedVectorArray,
                                      pColDataB->m_pTriangleArray[aTriangleIndicesB[i]],
                                      pColDataB->m_pTrianglePlaneArray[aTriangleIndicesB[i]],
                                      aColPoints[nNoOfCollisions], fDistanceSqr))
            {
                bCollided = true;

                if (bReturnAllCollisions && pSphere->m_data.m_nPieceType <= 2 && nNoOfCollisions < 31)
                {
                    bCollided = false;
                    fDistanceSqr = 1.0e24f;
                    nNoOfCollisions++;
                    aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                }
            }
        }

        if (bCollided)
        {
            if (nNoOfCollisions < 31)
                nNoOfCollisions++;
            else
                break;

            aColPoints[nNoOfCollisions].SetDepth(-1.0f);
        }
    }

    if (pColDataA->m_useDisksNotLines)
    {
        CVector vecTemp;
        CVector vecTempColPt, vecTempColNorm;
        float fWheelOffsetCalc;

        for (i = 0; i < pColDataA->m_nNoOfDisks; i++)
            pColDataA->m_pDiskArray[i].m_vecCentre.z = aLineRatios[i];

        for (i = 0; i < pColDataA->m_nNoOfDisks; i++)
        {
            aSpheresA[i].m_fRadius = pColDataA->m_pDiskArray[i].m_fRadius;
            aSpheresA[i].m_vecCentre = matAB * pColDataA->m_pDiskArray[i].m_vecCentre;
            aSpheresA[i].m_data = pColDataA->m_pDiskArray[i].m_data;
        }

        int32 nNoOfSphereIndicesA = 0;
        for (i = 0; i < pColDataA->m_nNoOfDisks; i++)
        {
            aCollided[i] = false;
            aColPoints[nNoOfCollisions].SetDepth(-1.0f);

            if (TestSphereBox(aSpheresA[i], colModelB.GetBoundBox()))
            {
                pSphere = &pColDataA->m_pDiskArray[i];
                float fDistanceSqr = 1.0e24f;
                float fSuspensionDistSqr = 1.0e24f;
                float fCollisionDistSqr = 1.0e24f;

                for (j = 0; j < nNoOfSphereIndicesB; j++)
                {
                    if (ProcessSphereSphere(aSpheresA[i], pColDataB->m_pSphereArray[aSphereIndicesB[j]],
                                            aColPoints[nNoOfCollisions], fDistanceSqr))
                    {
                        vecTempColPt = matBA * aColPoints[nNoOfCollisions].GetPosition();
                        vecTempColNorm = Multiply3x3(matBA, aColPoints[nNoOfCollisions].GetNormal());

                        {
                            vecTempColPt.y -= pColDataA->m_pDiskArray[i].m_vecCentre.y;
                            vecTempColPt.x -= pColDataA->m_pDiskArray[i].m_vecCentre.x;
                            fWheelOffsetCalc =
                                pColDataA->m_pDiskArray[i].m_fRadius * pColDataA->m_pDiskArray[i].m_fRadius -
                                vecTempColPt.y * vecTempColPt.y - vecTempColPt.x * vecTempColPt.x;
                            fWheelOffsetCalc = vecTempColPt.z + CMaths::Sqrt(fWheelOffsetCalc);

                            if (fWheelOffsetCalc >= aLineRatios[i])
                            {
                                aCollided[i] = true;
                                aLineRatios[i] = fWheelOffsetCalc;
                                aLineColPoints[i] = aColPoints[nNoOfCollisions];
                                aLineColPoints[i].SetDepth(aColPoints[nNoOfCollisions].GetDepth());
                                aLineColPoints[i].SetDataA(pSphere->m_data);
                            }
                        }
                        fDistanceSqr = 1.0e24f;
                    }
                }

                bCollided = false;
                for (j = 0; j < nNoOfBoxIndicesB; j++)
                {
                    if (ProcessSphereBox(aSpheresA[i], pColDataB->m_pBoxArray[aBoxIndicesB[j]],
                                         aColPoints[nNoOfCollisions], fDistanceSqr))
                    {
                        vecTempColPt = matBA * aColPoints[nNoOfCollisions].GetPosition();
                        vecTempColNorm = Multiply3x3(matBA, aColPoints[nNoOfCollisions].GetNormal());

                        if (vecTempColPt.z < pColDataA->m_pDiskArray[i].m_vecCentre.z && vecTempColNorm.z > 0.5f)
                        {
                            vecTempColPt.y -= pColDataA->m_pDiskArray[i].m_vecCentre.y;
                            vecTempColPt.x -= pColDataA->m_pDiskArray[i].m_vecCentre.x;
                            fWheelOffsetCalc =
                                pColDataA->m_pDiskArray[i].m_fRadius * pColDataA->m_pDiskArray[i].m_fRadius -
                                vecTempColPt.y * vecTempColPt.y - vecTempColPt.x * vecTempColPt.x;
                            fWheelOffsetCalc = vecTempColPt.z + CMaths::Sqrt(fWheelOffsetCalc);

                            if (fWheelOffsetCalc >= aLineRatios[i])
                            {
                                if (fWheelOffsetCalc - aLineRatios[i] >
                                    pColDataA->m_pDiskArray[i].m_fRadius * DISK_MOVEMENT_HIT)
                                {
                                    fCollisionDistSqr = fDistanceSqr;
                                    aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                                    bCollided = true;
                                }

                                aCollided[i] = true;
                                aLineRatios[i] = fWheelOffsetCalc;
                                aLineColPoints[i] = aColPoints[nNoOfCollisions];
                                aLineColPoints[i].SetDepth(aColPoints[nNoOfCollisions].GetDepth());
                                aLineColPoints[i].SetDataA(pSphere->m_data);
                            }
                        }
                        else if (fDistanceSqr < fCollisionDistSqr)
                        {
                            fCollisionDistSqr = fDistanceSqr;
                            aColPoints[nNoOfCollisions].SetDataA(pSphere->m_data);
                            bCollided = true;
                        }
                    }
                    fDistanceSqr = 1.0e24f;
                }

                CColPoint tempTriCol = aColPoints[nNoOfCollisions];
                for (j = 0; j < nNoOfTriangleIndicesB; j++)
                {
                    tempTriCol.SetDepth(-1.0f);
                    if (ProcessSphereTriangle(aSpheresA[i], pColDataB->m_pTriCompressedVectorArray,
                                              pColDataB->m_pTriangleArray[aTriangleIndicesB[j]],
                                              pColDataB->m_pTrianglePlaneArray[aTriangleIndicesB[j]], tempTriCol,
                                              fDistanceSqr))
                    {
                        pPlanesB[aTriangleIndicesB[j]].GetNormal(vecTemp);
                        if (vecTemp.z > 0.3f && matB.GetUp().z > 0.9f)
                            tempTriCol.SetNormal(vecTemp);

                        if (ProcessDiscCollision(tempTriCol, matBA, pColDataA->m_pDiskArray[i],
                                                 aColPoints[nNoOfCollisions], aCollided[i], aLineRatios[i],
                                                 aLineColPoints[i]))
                            bCollided = true;
                    }
                }

                if (nNoOfCollisions < 31)
                {
                    if (bCollided)
                    {
                        nNoOfCollisions++;
                        aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                    }
                }

                if (aCollided[i])
                {
                    aLineColPoints[i].GetPosition() = matB * aLineColPoints[i].GetPosition();
                    aLineColPoints[i].GetNormal() = Multiply3x3(matB, aLineColPoints[i].GetNormal());
                }
                else
                    aLineRatios[i] = -1.0e8f;
            }
        }
    }
    else
    {
        for (i = 0; i < pColDataA->m_nNoOfLines; i++)
        {
            aLinesA[i].m_vecStart = matAB * pColDataA->m_pLineArray[i].m_vecStart;
            aLinesA[i].m_vecEnd = matAB * pColDataA->m_pLineArray[i].m_vecEnd;
        }

        int32 nNoOfLineIndicesA = 0;
        for (i = 0; i < pColDataA->m_nNoOfLines; i++)
        {
            aLineIndicesA[nNoOfLineIndicesA] = i;
            nNoOfLineIndicesA++;
        }

        for (j = 0; j < nNoOfLineIndicesA; j++)
        {
            aCollided[j] = false;

            for (i = 0; i < nNoOfSphereIndicesB; i++)
            {
                if (ProcessLineSphere(aLinesA[aLineIndicesA[j]], pColDataB->m_pSphereArray[aSphereIndicesB[i]],
                                      aLineColPoints[aLineIndicesA[j]], aLineRatios[aLineIndicesA[j]]))
                    aCollided[j] = true;
            }

            for (i = 0; i < nNoOfBoxIndicesB; i++)
            {
                if (ProcessLineBox(aLinesA[aLineIndicesA[j]], pColDataB->m_pBoxArray[aBoxIndicesB[i]],
                                   aLineColPoints[aLineIndicesA[j]], aLineRatios[aLineIndicesA[j]]))
                    aCollided[j] = true;
            }

            for (i = 0; i < nNoOfTriangleIndicesB; i++)
            {
                if (ProcessLineTriangle(aLinesA[aLineIndicesA[j]], pColDataB->m_pTriCompressedVectorArray,
                                        pColDataB->m_pTriangleArray[aTriangleIndicesB[i]],
                                        pColDataB->m_pTrianglePlaneArray[aTriangleIndicesB[i]],
                                        aLineColPoints[aLineIndicesA[j]], aLineRatios[aLineIndicesA[j]], NULL))
                    aCollided[j] = true;
            }

            if (aCollided[j])
            {
                aLineColPoints[aLineIndicesA[j]].SetPosition(matB * aLineColPoints[aLineIndicesA[j]].GetPosition());
                aLineColPoints[aLineIndicesA[j]].SetNormal(
                    Multiply3x3(matB, aLineColPoints[aLineIndicesA[j]].GetNormal()));
            }
        }
    }

    for (i = 0; i < nNoOfCollisions; i++)
    {
        aColPoints[i].SetPosition(matB * aColPoints[i].GetPosition());
        aColPoints[i].SetNormal(Multiply3x3(matB, aColPoints[i].GetNormal()));
    }

    int32 nNoOfTriangleIndicesA = 0;
    int32 nNoOfBoxIndicesA = 0;
    int32 nExtraCollisions = 0;

    if (nNoOfSphereIndicesB > 0 && (pColDataA->m_nNoOfTriangles || pColDataA->m_nNoOfBoxes))
    {
        CColSphere sphereBoundB;
        sphereBoundB.m_fRadius = colModelB.GetBoundSphere().m_fRadius;
        sphereBoundB.m_vecCentre = matBA * colModelB.GetBoundSphere().m_vecCentre;

        CColTrianglePlane *pPlanesA = NULL;
        if (pColDataA->m_nNoOfTriangles)
        {
            CalculateTrianglePlanes(&colModelA);
            pPlanesA = pColDataA->m_pTrianglePlaneArray;

            for (i = 0; i < pColDataA->m_nNoOfTriangles; i++)
            {
                if (TestSphereTriangle(sphereBoundB, pColDataA->m_pTriCompressedVectorArray,
                                       pColDataA->m_pTriangleArray[i], pPlanesA[i]))
                {
                    aTriangleIndicesA[nNoOfTriangleIndicesA] = i;
                    nNoOfTriangleIndicesA++;

#ifdef SAMP_BUILD
                    if (nNoOfTriangleIndicesA >= MAX_COL_TRIANGLES)
                        break;
#else
                    if (nNoOfTriangleIndicesA > 598)
                        break;
#endif
                }
            }
        }

        for (i = 0; i < pColDataA->m_nNoOfBoxes; i++)
        {
            if (TestSphereBox(sphereBoundB, pColDataA->m_pBoxArray[i]))
            {
                aBoxIndicesA[nNoOfBoxIndicesA] = i;
                nNoOfBoxIndicesA++;
            }
        }

        if (nNoOfTriangleIndicesA)
        {
            aColPoints[nNoOfCollisions].SetDepth(-1.0f);

            for (j = 0; j < nNoOfSphereIndicesB - nNoOfDiskIndicesB; j++)
            {
                float fDistanceSqr = 1.0e24f;
                bCollided = false;

                for (i = 0; i < nNoOfTriangleIndicesA; i++)
                {
                    if (ProcessSphereTriangle(aSpheresB[aSphereIndicesB[j]], pColDataA->m_pTriCompressedVectorArray,
                                              pColDataA->m_pTriangleArray[aTriangleIndicesA[i]],
                                              pColDataA->m_pTrianglePlaneArray[aTriangleIndicesA[i]],
                                              aColPoints[nNoOfCollisions], fDistanceSqr))
                        bCollided = true;
                }

                if (bCollided)
                {
                    aColPoints[nNoOfCollisions].SetNormal(-1.0f * aColPoints[nNoOfCollisions].GetNormal());

                    if (nNoOfCollisions < 31)
                    {
                        nNoOfCollisions++;
                        nExtraCollisions++;
                        aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                    }
                    else
                        break;
                }
            }
        }

        if (nNoOfBoxIndicesA)
        {
            for (j = 0; j < nNoOfSphereIndicesB - nNoOfDiskIndicesB; j++)
            {
                float fDistanceSqr = 1.0e24f;
                pSphere = &pColDataB->m_pSphereArray[aSphereIndicesB[j]];
                bCollided = false;

                for (i = 0; i < nNoOfBoxIndicesA; i++)
                {
                    if (ProcessSphereBox(aSpheresB[aSphereIndicesB[j]], pColDataA->m_pBoxArray[aBoxIndicesA[i]],
                                         aColPoints[nNoOfCollisions], fDistanceSqr))
                    {
                        bCollided = true;
                        aColPoints[nNoOfCollisions].SetDataA(pColDataA->m_pBoxArray[aBoxIndicesA[i]].m_data);
                        aColPoints[nNoOfCollisions].SetDataB(pSphere->m_data);
                        aColPoints[nNoOfCollisions].SetNormal(-1.0f * aColPoints[nNoOfCollisions].GetNormal());

                        if (nNoOfCollisions < 31)
                        {
                            nNoOfCollisions++;
                            nExtraCollisions++;
                            aColPoints[nNoOfCollisions].SetDepth(-1.0f);
                        }
                        else
                            break;
                    }
                }
            }
        }
    }

    for (i = nNoOfCollisions - nExtraCollisions; i < nNoOfCollisions; i++)
    {
        aColPoints[i].SetPosition(matA * aColPoints[i].GetPosition());
        aColPoints[i].SetNormal(Multiply3x3(matA, aColPoints[i].GetNormal()));

        ColData tempData = aColPoints[i].GetDataA();
        aColPoints[i].SetDataA(aColPoints[i].GetDataB());
        aColPoints[i].SetDataB(tempData);
    }

    return nNoOfCollisions;
}

CColCacheEntry *gpColCache;
CColCacheEntry *gpColCache2;
int32 gNumColCacheEntries;
float gLimitPrecisionOfBinarySearch = 0.001f;
bool CCollision::bCamCollideWithVehicles = true;
bool CCollision::bCamCollideWithObjects = true;
bool CCollision::bCamCollideWithBuildings = true;
bool CCollision::bCamCollideWithPeds = true;
float CCollision::relVelCamCollisionVehiclesSqr = 0.1f * 0.1f;
int32 gNumEntitiesSetInvisible;
CEntity *gpMadeInvisibleEntities[10];
int32 gnLeft;
int32 gnBottom;
int32 gnRight;
int32 gnTop;

void CCollision::GetBoundingBoxFromTwoSpheres(CColBox *pBox, CColSphere *pA, CColSphere *pB)
{
    CVector *pPosA = &pA->m_vecCentre;
    CVector *pPosB = &pB->m_vecCentre;
    float rad = pA->m_fRadius;

    if (pPosA->x < pPosB->x)
    {
        pBox->m_vecMin.x = pPosA->x - rad;
        pBox->m_vecMax.x = pPosB->x + rad;
    }
    else
    {
        pBox->m_vecMin.x = pPosB->x - rad;
        pBox->m_vecMax.x = pPosA->x + rad;
    }

    if (pPosA->y < pPosB->y)
    {
        pBox->m_vecMin.y = pPosA->y - rad;
        pBox->m_vecMax.y = pPosB->y + rad;
    }
    else
    {
        pBox->m_vecMin.y = pPosB->y - rad;
        pBox->m_vecMax.y = pPosA->y + rad;
    }

    if (pPosA->z < pPosB->z)
    {
        pBox->m_vecMin.z = pPosA->z - rad;
        pBox->m_vecMax.z = pPosB->z + rad;
    }
    else
    {
        pBox->m_vecMin.z = pPosB->z - rad;
        pBox->m_vecMax.z = pPosA->z + rad;
    }
}

bool CCollision::CheckCameraCollisionBuildings(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                               CColSphere *pB)
{
    CSector &Sector = CWorld::GetSector(X, Y);
    CPtrListSingleLink &List = Sector.GetOverlapBuildingPtrList();
    CPtrNode *pNode = List.GetHeadPtr();
    CColSphere sph;
    bool bCollided = false;

    CVehicle *pVehicle = FindPlayerVehicle(-1, false);
    bool bCheckFlyingStuff = pVehicle && pVehicle->m_nPhysicalFlags.bFlyer;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (bCheckFlyingStuff && pEntity->DoesNotCollideWithFlyers())
                continue;

            if (pEntity != CWorld::pIgnoreEntity)
            {
                sph.Set(pEntity->GetBoundRadius(), pEntity->GetBoundCentre(), 0, 0, 255);
                if (TestSphereSphere(*pSph, sph))
                    if (SphereCastVsEntity(pA, pB, pEntity))
                        bCollided = true;
            }
        }
    }
    return bCollided;
}

static bool gbTryDoubleSidedCollision;

bool CCollision::IsThisVehicleSittingOnMe(CVehicle *pVehicleMe, CVehicle *pVehicleTest)
{
    if (pVehicleMe && pVehicleTest)
    {
        switch (pVehicleTest->GetBaseVehicleType())
        {
        case VEHICLE_TYPE_CAR:
        {
            CAutomobile *pAuto = (CAutomobile *)pVehicleTest;
            for (int32 i = 0; i < 4; i++)
            {
                if (pAuto->m_aGroundPhysicalPtrs[i] == pVehicleMe)
                    return true;
            }
            break;
        }
        case VEHICLE_TYPE_BIKE:
        {
            CBike *pBike = (CBike *)pVehicleTest;
            for (int32 i = 0; i < 4; i++)
            {
                if (pBike->m_aGroundPhysicalPtrs[i] == pVehicleMe)
                    return true;
            }
            break;
        }
        }
    }
    return false;
}

bool CCollision::CheckCameraCollisionVehicles(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                              CColSphere *pB, CVector *pMyVel)
{
    CRepeatSector &SectorR = CWorld::GetRepeatSector(X, Y);
    CPtrListDoubleLink &List = SectorR.GetOverlapVehiclePtrList();
    CPtrNode *pNode = List.GetHeadPtr();
    CColSphere sph;
    bool bCollided = false;

    static CEntity *gpLastSittingOnEntity = NULL;
    static int32 gFramesSittingOnTimeOut = 0;
    static int32 gFramesToConsiderSittingOnStillTrue = 30;

    CEntity *pLastSittingOnEntity = gpLastSittingOnEntity;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity != CWorld::pIgnoreEntity)
            {
                bool bIsPossiblySittingOnMyVehicle =
                    IsThisVehicleSittingOnMe((CVehicle *)CWorld::pIgnoreEntity, (CVehicle *)pEntity);

                if (!bIsPossiblySittingOnMyVehicle)
                {
                    if (pEntity != gpLastSittingOnEntity)
                    {
                        if (pMyVel)
                        {
                            CVehicle *pVehicle = (CVehicle *)pEntity;
                            CVector relVel = *pMyVel - pVehicle->GetMoveSpeed();
                            if (relVel.MagnitudeSqr() < relVelCamCollisionVehiclesSqr)
                            {
                                sph.Set(pEntity->GetBoundRadius(), pEntity->GetBoundCentre(), 0, 0, 255);
                                if (TestSphereSphere(*pSph, sph))
                                    if (SphereCastVsEntity(pA, pB, pEntity))
                                        bCollided = true;
                            }
                        }
                        else
                        {
                            sph.Set(pEntity->GetBoundRadius(), pEntity->GetBoundCentre(), 0, 0, 255);
                            if (TestSphereSphere(*pSph, sph))
                                if (SphereCastVsEntity(pA, pB, pEntity))
                                    bCollided = true;
                        }
                    }
                    else
                    {
                        if (gFramesSittingOnTimeOut-- == 0)
                            gpLastSittingOnEntity = NULL;
                    }
                }
                else
                {
                    gpLastSittingOnEntity = pEntity;
                    gFramesSittingOnTimeOut = gFramesToConsiderSittingOnStillTrue;
                }
            }
        }
    }
    return bCollided;
}

CVehicle *gpVehicleGettingInto;

bool CCollision::CheckCameraCollisionObjects(int32 X, int32 Y, CColBox *pBox, CColSphere *pSph, CColSphere *pA,
                                             CColSphere *pB)
{
    CRepeatSector &SectorR = CWorld::GetRepeatSector(X, Y);
    CPtrListDoubleLink &List = SectorR.GetOverlapObjectPtrList();
    CPtrNode *pNode = List.GetHeadPtr();
    CColSphere sph;
    bool bCollided = false;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (!CWorld::CameraToIgnoreThisObject(pEntity) && pEntity != CWorld::pIgnoreEntity)
            {
                sph.Set(pEntity->GetBoundRadius(), pEntity->GetBoundCentre(), 0, 0, 255);
                if (TestSphereSphere(*pSph, sph))
                {
                    if (SphereCastVsEntity(pA, pB, pEntity))
                        bCollided = true;
                }
            }
        }
    }
    return bCollided;
}

bool CCollision::CheckCameraCollisionPeds(int32 X, int32 Y, CVector *pPos, CVector *pNorm, float *pNearestDist)
{
    CRepeatSector &SectorR = CWorld::GetRepeatSector(X, Y);
    CPtrListDoubleLink &List = SectorR.GetOverlapPedPtrList();
    CPtrNode *pNode = List.GetHeadPtr();
    bool bCollided = false;

    float pedHeight = 2.0f;
    float pedCylWidthSqr = CMaths::Sqr(gPedCylinderWidth);

    CVector norm = *pNorm;
    norm.z = 0.0f;
    norm.Normalise();
    CVector planePos = *pPos;
    float normalOffset = DotProduct(planePos, norm);
    float nomul = 1.0f;

    for (; pNode; pNode = pNode->GetNextPtr())
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity->GetIsVisible() && pEntity != CWorld::pIgnoreEntity)
            {
                CPed *pPed = (CPed *)pEntity;
                if (!pPed->IsPlayer())
                {
                    CVector d = *pPos - pPed->GetBoundCentre();

                    float delta = d.x * d.x + d.y * d.y;
                    if (delta < pedCylWidthSqr)
                    {
                        float distanceToPed = GetNearestDistanceOfPedSphereToCameraNearClip(pPed);
                        if (distanceToPed <= 0.0f)
                        {
                            gpMadeInvisibleEntities[gNumEntitiesSetInvisible] = pPed;
                            REGREF(pPed, &gpMadeInvisibleEntities[gNumEntitiesSetInvisible]);
                            gNumEntitiesSetInvisible++;

                            CTaskSimpleHoldEntity *pTaskHold = pPed->GetPedIntelligence()->GetTaskHold(false);
                            if (pTaskHold && pTaskHold->GetEntityBeingHeld())
                            {
                                CEntity *pHeld = pTaskHold->GetEntityBeingHeld();
                                if (pHeld->GetIsVisible())
                                {
                                    pHeld->SetIsVisible(false);
                                    gpMadeInvisibleEntities[gNumEntitiesSetInvisible] = pHeld;
                                    REGREF(pHeld, &gpMadeInvisibleEntities[gNumEntitiesSetInvisible]);
                                    gNumEntitiesSetInvisible++;
                                }
                            }
                            pPed->SetIsVisible(false);
                            bCollided = true;
                        }
                    }
                }
            }
        }
    }
    return bCollided;
}

bool CCollision::BuildCacheOfCameraCollision(CColSphere *pA, CColSphere *pB)
{
    CColBox bBox;

    GetBoundingBoxFromTwoSpheres(&bBox, pA, pB);

    CColSphere bSph;
    CVector d = bBox.m_vecMax - bBox.m_vecMin;
    CVector c = bBox.m_vecMin + d * 0.5f;
    float rad = d.Magnitude() * 0.5f;
    bSph.Set(rad, c, 0, 0, 255);

    const int32 nLeft = (int32)CMaths::Floor(bBox.m_vecMin.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET) > 0
                            ? (int32)CMaths::Floor(bBox.m_vecMin.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET)
                            : 0;
    const int32 nBottom = (int32)CMaths::Floor(bBox.m_vecMin.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET) > 0
                              ? (int32)CMaths::Floor(bBox.m_vecMin.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET)
                              : 0;
    const int32 nRight =
        (int32)CMaths::Floor(bBox.m_vecMax.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET) < WORLD_MAX_SECTOR_X
            ? (int32)CMaths::Floor(bBox.m_vecMax.x / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET)
            : WORLD_MAX_SECTOR_X;
    const int32 nTop =
        (int32)CMaths::Floor(bBox.m_vecMax.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET) < WORLD_MAX_SECTOR_Y
            ? (int32)CMaths::Floor(bBox.m_vecMax.y / WORLD_SECTOR_SIZE + WORLD_SECTOR_OFFSET)
            : WORLD_MAX_SECTOR_Y;

    gnLeft = nLeft;
    gnBottom = nBottom;
    gnRight = nRight;
    gnTop = nTop;

    CWorld::AdvanceCurrentScanCode();

    gNumColCacheEntries = 0;
    bool bCollided = false;
    bool bCollideBuildings = bCamCollideWithBuildings;
    bool bCollideVehicles = bCamCollideWithVehicles;
    bool bCollideObjects = bCamCollideWithObjects;

    CEntity *pOldIgnore = CWorld::pIgnoreEntity;

    if (pOldIgnore == NULL)
    {
        CPed *pPlayer = FindPlayerPed(0);

        CTask *pTask =
            pPlayer->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
        if (pTask == NULL)
            pTask =
                pPlayer->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
        if (pTask)
        {
            CTaskComplexEnterCar *pCarEnterTask = (CTaskComplexEnterCar *)pTask;
            CWorld::pIgnoreEntity = pCarEnterTask->GetCameraAvoidVehicle();
        }
    }

    bool bUseRelVel = false;
    CVector playerVel;
    CVector *pPlayerVel = NULL;
    if (FindPlayerVehicle(0, false))
    {
        playerVel = FindPlayerSpeed(0);
        pPlayerVel = &playerVel;
        bUseRelVel = true;
    }

    for (int32 Y = nBottom; Y <= nTop; Y++)
    {
        for (int32 X = nLeft; X <= nRight; X++)
        {
            if (bCollideBuildings)
            {
                gbTryDoubleSidedCollision = true;
                if (CheckCameraCollisionBuildings(X, Y, &bBox, &bSph, pA, pB))
                    bCollided = true;
                gbTryDoubleSidedCollision = false;
            }

            if (bCollideVehicles)
                if (CheckCameraCollisionVehicles(X, Y, &bBox, &bSph, pA, pB, pPlayerVel))
                    bCollided = true;

            if (bCollideObjects)
                if (CheckCameraCollisionObjects(X, Y, &bBox, &bSph, pA, pB))
                    bCollided = true;
        }
    }

    CWorld::pIgnoreEntity = pOldIgnore;
    return bCollided;
}

bool CCollision::CheckPeds(CVector *pSource, CVector *pNorm, float *pNearest)
{
    if (!bCamCollideWithPeds)
        return false;

    bool bCollided = false;

    const int32 nLeft = gnLeft;
    const int32 nBottom = gnBottom;
    const int32 nRight = gnRight;
    const int32 nTop = gnTop;

    for (int32 Y = nBottom; Y <= nTop; Y++)
        for (int32 X = nLeft; X <= nRight; X++)
            if (CheckCameraCollisionPeds(X, Y, pSource, pNorm, pNearest))
                bCollided = true;

    return bCollided;
}

void ResetMadeInvisibleObjects()
{
    for (int32 i = 0; i < gNumEntitiesSetInvisible; i++)
    {
        if (gpMadeInvisibleEntities[i])
        {
            gpMadeInvisibleEntities[i]->SetIsVisible(true);
            TIDYREF(gpMadeInvisibleEntities[i], &gpMadeInvisibleEntities[i]);
            gpMadeInvisibleEntities[i] = NULL;
        }
    }
    gNumEntitiesSetInvisible = 0;
}

bool gTopSphereCastTest;

bool CCollision::CameraConeCastVsWorldCollision(CColSphere *pA, CColSphere *pB, float *pDist, float minDist)
{
    CColCacheEntry colCache[NUM_COL_CACHE_ENTRIES];
    CColCacheEntry colCache2[NUM_COL_CACHE_ENTRIES];

    gpColCache = colCache;
    gpColCache2 = colCache2;

    bool bCollided = BuildCacheOfCameraCollision(pA, pB);

    if (bCollided)
    {
        CVector toCamera = pB->m_vecCentre - pA->m_vecCentre;
        float ratio;
        float lowest = minDist;
        float highest = 1.0f;

        CColCacheEntry *pTest = gpColCache;
        CColCacheEntry *pWrite = gpColCache2;

        float delta = highest - lowest;
        float lim = gLimitPrecisionOfBinarySearch;
        float rad = pA->m_fRadius;
        int32 numTest = gNumColCacheEntries;
        CColSphere predSph;
        predSph.m_vecCentre = pA->m_vecCentre;

        do
        {
            ratio = lowest + delta * 0.5f;
            predSph.m_fRadius = rad * ratio;
            CVector player2Camera2 = toCamera * ratio;
            int32 numWrite = 0;

            if (SphereCastVsCaches(&predSph, &player2Camera2, numTest, pTest, &numWrite, pWrite))
            {
                highest = ratio;
                CColCacheEntry *pTemp = pTest;
                pTest = pWrite;
                pWrite = pTemp;
                numTest = numWrite;
            }
            else
            {
                lowest = ratio;
            }
        } while ((delta = highest - lowest) > lim);

        *pDist = ratio;
        gLastRadiusUsedInCollisionPreventionOfCamera = predSph.m_fRadius;
    }
    return bCollided;
}

bool CCollision::SphereCastVsBBox(CColSphere *pA, CColSphere *pB, CColBox *pBox)
{
    CColBox bigBox = *pBox;
    float rad = pA->m_fRadius;

    bigBox.m_vecMin.x -= rad;
    bigBox.m_vecMin.y -= rad;
    bigBox.m_vecMin.z -= rad;

    bigBox.m_vecMax.x += rad;
    bigBox.m_vecMax.y += rad;
    bigBox.m_vecMax.z += rad;

    CColLine line(pA->m_vecCentre, pB->m_vecCentre);
    return TestLineBox(line, bigBox);
}

bool CCollision::SphereCastVsSphere(CColSphere *pA, CColSphere *pB, CColSphere *pS)
{
    if (TestSphereSphere(*pA, *pS))
        return true;

    if (TestSphereSphere(*pB, *pS))
        return true;

    CColLine line(pA->m_vecCentre, pB->m_vecCentre);
    CColSphere sph = *pS;
    sph.m_fRadius += pA->m_fRadius;

    return TestLineSphere(line, sph);
}

int32 CCollision::RayPolyPOP(CVector *pRS, CVector *pRD, CColTriangle *pP, CVector *pNormal, CVector *pVert)
{
    CVector d = *pVert - *pRS;
    float t = DotProduct(d, *pNormal);

    if (t > 0.0f)
        return false;

    float s = DotProduct(*pNormal, *pRD);
    if (t <= s)
        return false;

    t = t / s;
    *pRS += *pRD * t;

    return true;
}

int32 CCollision::GetPrincipleAxis(CVector *pNormal)
{
    // the axis only, as its positive direction
    CVector a(CMaths::Abs(pNormal->x), CMaths::Abs(pNormal->y), CMaths::Abs(pNormal->z));
    if (a.x > a.y && a.x > a.z)
        return COLTRIANGLE_AXIS_POSX;
    if (a.y > a.z)
        return COLTRIANGLE_AXIS_POSY;
    return COLTRIANGLE_AXIS_POSZ;
}

bool CCollision::PointInPoly(CVector *pP, CColTriangle *pPoly, CVector *pNormal, CVector *pV)
{
    bool b[3];

    int32 principleAxis = GetPrincipleAxis(pNormal);
    switch (principleAxis)
    {
    case COLTRIANGLE_AXIS_POSY:
        b[0] = (pP->x - pV[0].x) * (pV[1].z - pV[0].z) - (pP->z - pV[0].z) * (pV[1].x - pV[0].x) <= 0.0f;
        b[1] = (pP->x - pV[1].x) * (pV[2].z - pV[1].z) - (pP->z - pV[1].z) * (pV[2].x - pV[1].x) <= 0.0f;
        b[2] = (pP->x - pV[2].x) * (pV[0].z - pV[2].z) - (pP->z - pV[2].z) * (pV[0].x - pV[2].x) <= 0.0f;
        break;
    case COLTRIANGLE_AXIS_POSX:
        b[0] = (pP->y - pV[0].y) * (pV[1].z - pV[0].z) - (pP->z - pV[0].z) * (pV[1].y - pV[0].y) >= 0.0f;
        b[1] = (pP->y - pV[1].y) * (pV[2].z - pV[1].z) - (pP->z - pV[1].z) * (pV[2].y - pV[1].y) >= 0.0f;
        b[2] = (pP->y - pV[2].y) * (pV[0].z - pV[2].z) - (pP->z - pV[2].z) * (pV[0].y - pV[2].y) >= 0.0f;
        break;
    case COLTRIANGLE_AXIS_POSZ:
        b[0] = (pP->x - pV[0].x) * (pV[1].y - pV[0].y) - (pP->y - pV[0].y) * (pV[1].x - pV[0].x) >= 0.0f;
        b[1] = (pP->x - pV[1].x) * (pV[2].y - pV[1].y) - (pP->y - pV[1].y) * (pV[2].x - pV[1].x) >= 0.0f;
        b[2] = (pP->x - pV[2].x) * (pV[0].y - pV[2].y) - (pP->y - pV[2].y) * (pV[0].x - pV[2].x) >= 0.0f;
        break;
    }
    return b[0] == b[1] && b[0] == b[2];
}

void CCollision::ClosestPointOnLine(CVector *pP, CVector *pS, CVector *pE, CVector *pClosest)
{
    CVector c = *pP - *pS;
    CVector d = *pE - *pS;
    float l = d.Magnitude();
    d /= l;

    float t = DotProduct(d, c);
    if (t < 0.0f)
        *pClosest = *pS;
    else if (t > l)
        *pClosest = *pE;
    else
        *pClosest = *pS + d * t;
}

void CCollision::ClosestPointsOnPoly(CColTriangle *pP, CVector *pV, CVector *pClosest, CVector *pVec)
{
    ClosestPointOnLine(pClosest, &pV[1], &pV[0], &pVec[0]);
    ClosestPointOnLine(pClosest, &pV[2], &pV[1], &pVec[1]);
    ClosestPointOnLine(pClosest, &pV[0], &pV[2], &pVec[2]);
}

void CCollision::Closest3(CVector *pP, CVector *pClosest)
{
    float len0 = (*pClosest - pP[0]).MagnitudeSqr();
    float len1 = (*pClosest - pP[1]).MagnitudeSqr();
    float len2 = (*pClosest - pP[2]).MagnitudeSqr();

    if (len0 < len1)
    {
        if (len0 < len2)
            *pClosest = pP[0];
        else
            *pClosest = pP[2];
    }
    else
    {
        if (len1 < len2)
            *pClosest = pP[1];
        else
            *pClosest = pP[2];
    }
}

void CCollision::ClosestPointOnPoly(CColTriangle *pP, CVector *pVerts, CVector *pClosest)
{
    CVector cpol[3];
    ClosestPointsOnPoly(pP, pVerts, pClosest, cpol);
    Closest3(cpol, pClosest);
}

float ClosestSquaredDistanceBetweenFiniteLines(CVector *p1, CVector *p3, CVector *p4, CVector *u, float a)
{
    CVector v = *p4 - *p3;
    CVector w = *p1 - *p3;
    float b = DotProduct(v, *u);
    float c = DotProduct(v, v);
    float d = DotProduct(w, *u);
    float e = DotProduct(v, w);
    float D = a * c - b * b;
    float sc, sN, sD = D;
    float tc, tN, tD = D;

    if (D < 0.00001f)
    {
        sN = 0.0f;
        sD = 1.0f;
        tN = e;
        tD = c;
    }
    else
    {
        sN = b * e - c * d;
        tN = a * e - b * d;
        if (sN < 0.0f)
        {
            sN = 0.0f;
            tN = e;
            tD = c;
        }
        else if (sN > sD)
        {
            sN = sD;
            tN = e + b;
            tD = c;
        }
    }

    if (tN < 0.0f)
    {
        tN = 0.0f;
        if (-d < 0.0f)
            sN = 0.0f;
        else if (-d > a)
            sN = sD;
        else
        {
            sN = -d;
            sD = a;
        }
    }
    else if (tN > tD)
    {
        tN = tD;
        float x = b - d;
        if (x < 0.0f)
            sN = 0.0f;
        else if (x > a)
            sN = sD;
        else
        {
            sN = x;
            sD = a;
        }
    }

    sc = CMaths::Abs(sN) < 0.00001f ? 0.0f : sN / sD;
    tc = CMaths::Abs(tN) < 0.00001f ? 0.0f : tN / tD;

    CVector dP = w + sc * *u - tc * v;
    return dP.MagnitudeSqr();
}

bool CCollision::SphereCastVersusVsPoly(CColSphere *pA, CColSphere *pB, CColTriangle *pP, CColTrianglePlane *pPlane,
                                        CollisionVector *pVerts)
{
    CVector vel = pB->m_vecCentre - pA->m_vecCentre;
    CVector *v = &vel;
    float v2 = DotProduct(vel, vel);
    CVector V[3], n, pip, a = pA->m_vecCentre;
    float r = pA->m_fRadius;

    pPlane->GetNormal(n);
    float pdtp = DotProduct(a, n) - pPlane->GetNormalOffset();
    DecompressTranslationVector(V[0], pVerts[pP->m_nIndex1]);
    if (CMaths::Abs(pdtp) > r)
    {
        pip = a - r * n;
        CVector d = V[0] - pip;
        float t = DotProduct(d, n);
        if (t > 0.0f)
            return false;
        float s = DotProduct(n, *v);
        if (t <= s)
            return false;
        pip += *v * (t / s);
    }
    else
    {
        pip = a - pdtp * n;
    }
    DecompressTranslationVector(V[1], pVerts[pP->m_nIndex2]);
    DecompressTranslationVector(V[2], pVerts[pP->m_nIndex3]);

    if (PointInPoly(&pip, pP, &n, V))
        return true;

    r = r * r;
    if (ClosestSquaredDistanceBetweenFiniteLines(&a, &V[0], &V[1], v, v2) < r)
        return true;
    if (ClosestSquaredDistanceBetweenFiniteLines(&a, &V[2], &V[1], v, v2) < r)
        return true;
    if (ClosestSquaredDistanceBetweenFiniteLines(&a, &V[0], &V[2], v, v2) < r)
        return true;
    return false;
}

bool CCollision::SphereCastVsEntity(CColSphere *pA, CColSphere *pB, CEntity *pEntity)
{
    bool bCollided = false;

    if (!pEntity->GetUsesCollision())
        return false;

    if (TheCamera.IsExtraEntityToIgnore(pEntity))
        return false;

    CColSphere sphA, sphB;
    {
        CMatrix &mat = pEntity->GetMatrix();
        CMatrix matTransform;
        Invert(mat, matTransform);
        CColLine line(pA->m_vecCentre, pB->m_vecCentre);
        CColLine lineTransform(matTransform * line.m_vecStart, matTransform * line.m_vecEnd);
        CVector v = lineTransform.m_vecStart;
        sphA.Set(pA->m_fRadius, v, 0, 0, 255);
        v = lineTransform.m_vecEnd;
        sphB.Set(pA->m_fRadius, v, 0, 0, 255);
    }

    CColModel &colModel = pEntity->GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (pColData == NULL)
        return false;

    {
        const CBox &box = colModel.GetBoundBox();
        CColBox colBox;
        colBox.Set(box.m_vecMin, box.m_vecMax, 0, 0, 255);
        if (!SphereCastVsBBox(&sphA, &sphB, &colBox))
            return false;
    }

    CColCacheEntry *pCache = gpColCache;
    int32 *pNumCacheEntries = &gNumColCacheEntries;

    for (int32 i = pColData->GetNoOfSpheres() - 1; i >= 0; i--)
    {
        CColSphere &colSphere = pColData->GetSphere(i);
        if (SphereCastVsSphere(&sphA, &sphB, &colSphere))
        {
            if (*pNumCacheEntries > NUM_COL_CACHE_ENTRIES - 2)
                return true;
            if (bCollided)
                pCache[*pNumCacheEntries].AddNewEnt(NULL);
            else
                pCache[*pNumCacheEntries].AddNewEnt(pEntity);
            bCollided = true;
            pCache[(*pNumCacheEntries)++].AddNewSph(i);
        }
    }

    {
        bool bTryDoubleSided = gbTryDoubleSidedCollision;
        CalculateTrianglePlanes(&colModel);
        float zTolDoubleSided = 0.05f;
        CollisionVector *pVertices = pColData->m_pTriCompressedVectorArray;
        CColTrianglePlane *pPlanes = pColData->m_pTrianglePlaneArray;
        CColTriangle *pTriangles = pColData->m_pTriangleArray;

        if (pColData->m_nNoOfTriangles)
        {
            if (pColData->m_useColModelSections)
            {
                CColBox box;
                for (int32 j = 0; j < pColData->GetNoOfColModelSections(); j++)
                {
                    const CColModelSection &section = pColData->GetColModelSection(j);
                    box.Set(section.bb.m_vecMin, section.bb.m_vecMax, 0, 0, 255);
                    if (SphereCastVsBBox(&sphA, &sphB, &box))
                    {
                        for (int32 i = section.startIndex; i <= section.endIndex; i++)
                        {
                            CColTriangle *pTriangle = &pTriangles[i];
                            CColTrianglePlane *pPlane = &pPlanes[i];
                            bool bCollides = SphereCastVersusVsPoly(&sphA, &sphB, pTriangle, pPlane, pVertices);
                            if (bCollides)
                            {
                                if (*pNumCacheEntries > NUM_COL_CACHE_ENTRIES - 2)
                                    return true;
                                if (bCollided)
                                    pCache[*pNumCacheEntries].AddNewEnt(NULL);
                                else
                                    pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                                bCollided = true;
                                pCache[(*pNumCacheEntries)++].AddNewTri(i);
                            }
                            if (bTryDoubleSided && CMaths::Abs(pPlane->GetNormalZ()) < zTolDoubleSided &&
                                SphereCastVersusVsPoly(&sphB, &sphA, pTriangle, pPlane, pVertices))
                            {
                                if (*pNumCacheEntries > NUM_COL_CACHE_ENTRIES - 2)
                                    return true;
                                if (bCollided)
                                    pCache[*pNumCacheEntries].AddNewEnt(NULL);
                                else
                                    pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                                bCollided = true;
                                pCache[(*pNumCacheEntries)++].AddNewTri(0xffff - i);
                            }
                        }
                    }
                }
            }
            else
            {
                for (int32 i = pColData->m_nNoOfTriangles - 1; i >= 0; i--)
                {
                    CColTriangle *pTriangle = &pTriangles[i];
                    CColTrianglePlane *pPlane = &pPlanes[i];
                    if (SphereCastVersusVsPoly(&sphA, &sphB, pTriangle, pPlane, pVertices))
                    {
                        if (*pNumCacheEntries > NUM_COL_CACHE_ENTRIES - 2)
                            return true;
                        if (bCollided)
                            pCache[*pNumCacheEntries].AddNewEnt(NULL);
                        else
                            pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                        bCollided = true;
                        pCache[(*pNumCacheEntries)++].AddNewTri(i);
                    }
                    if (bTryDoubleSided && CMaths::Abs(pPlane->GetNormalZ()) < zTolDoubleSided &&
                        SphereCastVersusVsPoly(&sphB, &sphA, pTriangle, pPlane, pVertices))
                    {
                        if (*pNumCacheEntries > NUM_COL_CACHE_ENTRIES - 2)
                            return true;
                        if (bCollided)
                            pCache[*pNumCacheEntries].AddNewEnt(NULL);
                        else
                            pCache[*pNumCacheEntries].AddNewEnt(pEntity);
                        bCollided = true;
                        pCache[(*pNumCacheEntries)++].AddNewTri(0xffff - i);
                    }
                }
            }
        }
    }

    for (int32 i = pColData->m_nNoOfBoxes - 1; i >= 0; i--)
    {
        CColBox *pBox = &pColData->m_pBoxArray[i];
        if (SphereCastVsBBox(&sphA, &sphB, pBox))
        {
            if (*pNumCacheEntries > NUM_COL_CACHE_ENTRIES - 2)
                return true;
            if (bCollided)
                pCache[*pNumCacheEntries].AddNewEnt(NULL);
            else
                pCache[*pNumCacheEntries].AddNewEnt(pEntity);
            bCollided = true;
            pCache[(*pNumCacheEntries)++].AddNewBox(i);
        }
    }

    return bCollided;
}

// The original never sets sphA or sphB (no transformed sphere is built), so the tests read an uninitialised
// sphere; this keeps that.
bool CCollision::SphereVsEntity(CColSphere *pA, CEntity *pEntity)
{
    if (!pEntity->GetUsesCollision())
        return false;

    if (TheCamera.IsExtraEntityToIgnore(pEntity))
        return false;

    CColSphere sphA, sphB;
    {
        CMatrix &mat = pEntity->GetMatrix();
        CMatrix matTransform;
        Invert(mat, matTransform);
    }

    CColModel &colModel = pEntity->GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (pColData == NULL)
        return false;

    for (int32 i = pColData->GetNoOfSpheres() - 1; i >= 0; i--)
    {
        CColSphere &colSphere = pColData->GetSphere(i);
        if (TestSphereSphere(sphA, colSphere))
            return true;
    }

    for (int32 i = pColData->m_nNoOfBoxes - 1; i >= 0; i--)
    {
        CColBox *pBox = &pColData->m_pBoxArray[i];
        if (TestSphereBox(sphA, *pBox))
            return true;
    }

    CalculateTrianglePlanes(&colModel);

    CollisionVector *pVertices = pColData->m_pTriCompressedVectorArray;
    CColTrianglePlane *pPlanes = pColData->m_pTrianglePlaneArray;
    CColTriangle *pTriangles = pColData->m_pTriangleArray;

    if (pColData->m_nNoOfTriangles == 0)
        return false;

    if (pColData->m_useColModelSections)
    {
        for (int32 j = 0; j < pColData->GetNoOfColModelSections(); j++)
        {
            const CColModelSection &section = pColData->GetColModelSection(j);
            if (TestSphereBox(sphA, section.bb))
            {
                for (int32 i = section.startIndex; i <= section.endIndex; i++)
                {
                    CColTriangle *pTriangle = &pTriangles[i];
                    CColTrianglePlane *pPlane = &pPlanes[i];
                    if (TestSphereTriangle(sphA, pVertices, *pTriangle, *pPlane))
                        return true;
                }
            }
        }
    }
    else
    {
        for (int32 i = pColData->m_nNoOfTriangles - 1; i >= 0; i--)
        {
            CColTriangle *pTriangle = &pTriangles[i];
            CColTrianglePlane *pPlane = &pPlanes[i];
            if (TestSphereTriangle(sphA, pVertices, *pTriangle, *pPlane))
                return true;
        }
    }
    return false;
}

bool CCollision::SphereCastVsCaches(CColSphere *pA, CVector *pVel, int32 numTest, CColCacheEntry *pTest,
                                    int32 *pNumWrite, CColCacheEntry *pWrite)
{
    CColSphere sphA = *pA;
    CColSphere sphB;
    sphB.m_vecCentre = pA->m_vecCentre + *pVel;
    sphB.m_fRadius = pA->m_fRadius;
    CColSphere sphOrigA = sphA;
    CColSphere sphOrigB = sphB;

    CollisionVector *pVertices = NULL;
    CColTrianglePlane *pPlanes = NULL;
    CColTriangle *pTriangles = NULL;
    CColModel *pColModel = NULL;
    CCollisionData *pColData = NULL;
    CMatrix *pMat;
    CEntity *pNewEntity;

    for (int32 i = 0; i < numTest; i++)
    {
        CColCacheEntry *pT = &pTest[i];

        pNewEntity = pT->pEnt;
        if (pNewEntity)
        {
            sphA = sphOrigA;
            sphB = sphOrigB;
            pMat = &pNewEntity->GetMatrix();
            pColModel = &pNewEntity->GetColModel();
            pColData = pColModel->GetCollisionData();
            if (pColData == NULL)
                continue;

            pVertices = pColData->m_pTriCompressedVectorArray;
            pPlanes = pColData->m_pTrianglePlaneArray;
            pTriangles = pColData->m_pTriangleArray;

            CMatrix matTransform;
            Invert(*pMat, matTransform);
            CColLine line(sphA.m_vecCentre, sphB.m_vecCentre);
            CColLine lineTransform(matTransform * line.m_vecStart, matTransform * line.m_vecEnd);
            sphA.m_vecCentre = lineTransform.m_vecStart;
            sphB.m_vecCentre = lineTransform.m_vecEnd;

            pWrite[*pNumWrite].AddNewEnt(pNewEntity);
        }

        switch (pT->type)
        {
        case CACHE_ENTRY_TRI:
        {
            uint16 triId = pT->triId;

            // a triangle hit from behind (SphereCastVsEntity's double-sided test) is stored as 0xffff - its index,
            // and tested from behind again
            if (triId < 0x7fff)
            {
                CColTriangle *pTriangle = &pTriangles[triId];
                CColTrianglePlane *pPlane = &pPlanes[triId];
                if (SphereCastVersusVsPoly(&sphA, &sphB, pTriangle, pPlane, pVertices))
                {
                    pWrite[(*pNumWrite)++].AddNewTri(triId);
                    pWrite[*pNumWrite].AddNewEnt(NULL);
                }
            }
            else
            {
                CColTriangle *pTriangle = &pTriangles[0xffff - triId];
                CColTrianglePlane *pPlane = &pPlanes[0xffff - triId];
                if (SphereCastVersusVsPoly(&sphB, &sphA, pTriangle, pPlane, pVertices))
                {
                    pWrite[(*pNumWrite)++].AddNewTri(triId);
                    pWrite[*pNumWrite].AddNewEnt(NULL);
                }
            }
            break;
        }
        case CACHE_ENTRY_SPH:
        {
            uint16 sphId = pT->sphId;
            CColSphere &colSphere = pColData->GetSphere(sphId);
            if (SphereCastVsSphere(&sphA, &sphB, &colSphere))
            {
                pWrite[(*pNumWrite)++].AddNewSph(sphId);
                pWrite[*pNumWrite].AddNewEnt(NULL);
            }
            break;
        }
        case CACHE_ENTRY_BOX:
        {
            uint16 boxId = pT->boxId;
            CColBox *pBox = &pColData->m_pBoxArray[boxId];
            if (SphereCastVsBBox(&sphA, &sphB, pBox))
            {
                pWrite[(*pNumWrite)++].AddNewBox(boxId);
                pWrite[*pNumWrite].AddNewEnt(NULL);
            }
            break;
        }
        }
    }

    return *pNumWrite > 0;
}
