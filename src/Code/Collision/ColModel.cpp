#include "ColModel.h"
#include "ColTriangle.h"
#include "Collision.h"
#include "../../OSWrapper/arch64define.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../RwStuff/MemoryMgr.h"
#include <stdlib.h>

CBoundingBox::CBoundingBox()
{
    m_boxBound.m_vecMin = CVector(1.0f, 1.0f, 1.0f);
    m_boxBound.m_vecMax = CVector(-1.0f, -1.0f, -1.0f);
}

// An initialiser list (the body's `{` and `}` are lines 48-49, the initialisers lines 25-36): members are set in
// declaration order whatever the list's, so the bitfields (34-36) run before the pointers (25, 29). Each memset takes
// its run's second store's line: m_nNoOfBoxes 28, m_pBoxArray 29. The other members' lines left no rows; each count
// goes next to its array here, as in RemoveCollisionVolumes
CCollisionData::CCollisionData()
    : m_nNoOfSpheres(0),
      m_pSphereArray(NULL),
      m_nNoOfLines(0),
      m_pLineArray(NULL),
      m_nNoOfBoxes(0),
      m_pBoxArray(NULL),
      m_nNoOfTriangles(0),
      m_pTriCompressedVectorArray(NULL),
      m_pTriangleArray(NULL),
      m_pTrianglePlaneArray(NULL),
      m_useDisksNotLines(false),
      m_useColModelSections(false),
      m_hasShadowTris(false),
      m_nNoOfShadTriangles(0),
      m_nNoOfShadTriangleVerts(0),
      m_pTriCompressedShadVectorArray(NULL),
      m_pShadTriangleArray(NULL)
{
}

void CCollisionData::RemoveCollisionVolumes()
{
    if (m_pSphereArray)
        CMemoryMgr::Free(m_pSphereArray);

    if (m_pLineArray)
        CMemoryMgr::Free(m_pLineArray);

    if (m_pBoxArray)
        CMemoryMgr::Free(m_pBoxArray);

    if (m_pTriCompressedVectorArray)
        CMemoryMgr::Free(m_pTriCompressedVectorArray);

    if (m_pTriangleArray)
        CMemoryMgr::Free(m_pTriangleArray);

    if (m_pShadTriangleArray)
        CMemoryMgr::Free(m_pShadTriangleArray);

    if (m_pTriCompressedShadVectorArray)
        CMemoryMgr::Free(m_pTriCompressedShadVectorArray);

    CCollision::RemoveTrianglePlanes(this);

    m_nNoOfSpheres = 0;
    m_nNoOfBoxes = 0;
    m_nNoOfTriangles = 0;
    m_nNoOfLines = 0;

    m_pSphereArray = NULL;
    m_pBoxArray = NULL;
    m_pLineArray = NULL;
    m_pTriCompressedVectorArray = NULL;
    m_pTriangleArray = NULL;

    m_pShadTriangleArray = NULL;
    m_pTriCompressedShadVectorArray = NULL;
}

CCollisionData &CCollisionData::Copy(const CCollisionData &cCol)
{
    uint32 i;

    if (cCol.m_nNoOfSpheres == 0)
    {
        m_nNoOfSpheres = 0;
        if (m_pSphereArray)
            CMemoryMgr::Free(m_pSphereArray);
        m_pSphereArray = NULL;
    }
    else
    {
        if (m_nNoOfSpheres != cCol.m_nNoOfSpheres)
        {
            m_nNoOfSpheres = cCol.m_nNoOfSpheres;
            if (m_pSphereArray)
                CMemoryMgr::Free(m_pSphereArray);
            m_pSphereArray = (CColSphere *)CMemoryMgr::Malloc(m_nNoOfSpheres * sizeof(CColSphere));
        }
        for (i = 0; i < m_nNoOfSpheres; i++)
            m_pSphereArray[i] = cCol.m_pSphereArray[i];
    }

    if (cCol.m_nNoOfLines == 0)
    {
        m_nNoOfLines = 0;
        if (m_pLineArray)
            CMemoryMgr::Free(m_pLineArray);
        m_pLineArray = NULL;
    }
    else
    {
        if (cCol.m_useDisksNotLines)
        {
            if (m_nNoOfDisks != cCol.m_nNoOfDisks || !m_useDisksNotLines)
            {
                m_nNoOfDisks = cCol.m_nNoOfDisks;
                if (m_pDiskArray)
                    CMemoryMgr::Free(m_pDiskArray);
                m_pDiskArray = (CColDisk *)CMemoryMgr::Malloc(m_nNoOfDisks * sizeof(CColDisk));
            }
            for (i = 0; i < m_nNoOfDisks; i++)
                m_pDiskArray[i] = cCol.m_pDiskArray[i];
        }
        else
        {
            if (m_nNoOfLines != cCol.m_nNoOfLines || m_useDisksNotLines)
            {
                m_nNoOfLines = cCol.m_nNoOfLines;
                if (m_pLineArray)
                    CMemoryMgr::Free(m_pLineArray);
                m_pLineArray = (CColLine *)CMemoryMgr::Malloc(m_nNoOfLines * sizeof(CColLine));
            }
            for (i = 0; i < m_nNoOfLines; i++)
                m_pLineArray[i] = cCol.m_pLineArray[i];
        }
    }

    m_useDisksNotLines = cCol.m_useDisksNotLines;
    m_hasShadowTris = cCol.m_hasShadowTris;

    if (cCol.m_nNoOfBoxes == 0)
    {
        m_nNoOfBoxes = 0;
        if (m_pBoxArray)
            CMemoryMgr::Free(m_pBoxArray);
        m_pBoxArray = NULL;
    }
    else
    {
        if (m_nNoOfBoxes != cCol.m_nNoOfBoxes)
        {
            m_nNoOfBoxes = cCol.m_nNoOfBoxes;
            if (m_pBoxArray)
                CMemoryMgr::Free(m_pBoxArray);
            m_pBoxArray = (CColBox *)CMemoryMgr::Malloc(m_nNoOfBoxes * sizeof(CColBox));
        }
        for (i = 0; i < m_nNoOfBoxes; i++)
            m_pBoxArray[i] = cCol.m_pBoxArray[i];
    }

    if (cCol.m_nNoOfTriangles == 0)
    {
        m_nNoOfTriangles = 0;
        if (m_pTriangleArray)
            CMemoryMgr::Free(m_pTriangleArray);
        m_pTriangleArray = NULL;
        if (m_pTriCompressedVectorArray)
            CMemoryMgr::Free(m_pTriCompressedVectorArray);
        m_pTriCompressedVectorArray = NULL;
    }
    else
    {
        uint16 nCompressedEntries = 0;
        for (i = 0; i < cCol.m_nNoOfTriangles; i++)
        {
            if (cCol.m_pTriangleArray[i].m_nIndex1 > nCompressedEntries)
                nCompressedEntries = cCol.m_pTriangleArray[i].m_nIndex1;
            if (cCol.m_pTriangleArray[i].m_nIndex2 > nCompressedEntries)
                nCompressedEntries = cCol.m_pTriangleArray[i].m_nIndex2;
            if (cCol.m_pTriangleArray[i].m_nIndex3 > nCompressedEntries)
                nCompressedEntries = cCol.m_pTriangleArray[i].m_nIndex3;
        }
        nCompressedEntries++;

        if (m_pTriCompressedVectorArray)
            CMemoryMgr::Free(m_pTriCompressedVectorArray);

        if (nCompressedEntries > 0)
        {
            m_pTriCompressedVectorArray =
                (CollisionVector *)CMemoryMgr::Malloc(nCompressedEntries * sizeof(CollisionVector));
            for (i = 0; i < nCompressedEntries; i++)
                m_pTriCompressedVectorArray[i] = cCol.m_pTriCompressedVectorArray[i];
        }

        if (m_nNoOfTriangles != cCol.m_nNoOfTriangles)
        {
            m_nNoOfTriangles = cCol.m_nNoOfTriangles;
            if (m_pTriangleArray)
                CMemoryMgr::Free(m_pTriangleArray);
            m_pTriangleArray = (CColTriangle *)CMemoryMgr::Malloc(m_nNoOfTriangles * sizeof(CColTriangle));
        }
        for (i = 0; i < m_nNoOfTriangles; i++)
            m_pTriangleArray[i] = cCol.m_pTriangleArray[i];
    }

    if (cCol.m_nNoOfShadTriangles == 0 || !cCol.m_hasShadowTris)
    {
        m_nNoOfShadTriangles = 0;
        m_nNoOfShadTriangleVerts = 0;

        if (m_pShadTriangleArray)
            CMemoryMgr::Free(m_pShadTriangleArray);
        m_pShadTriangleArray = NULL;

        if (m_pTriCompressedShadVectorArray)
            CMemoryMgr::Free(m_pTriCompressedShadVectorArray);
        m_pTriCompressedShadVectorArray = NULL;
    }
    else
    {
        uint16 nCompressedEntries = 0;
        for (i = 0; i < cCol.m_nNoOfShadTriangles; i++)
        {
            if (cCol.m_pShadTriangleArray[i].m_nIndex1 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex1;
            if (cCol.m_pShadTriangleArray[i].m_nIndex2 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex2;
            if (cCol.m_pShadTriangleArray[i].m_nIndex3 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex3;
        }
        nCompressedEntries++;

        if (m_pTriCompressedShadVectorArray)
            CMemoryMgr::Free(m_pTriCompressedShadVectorArray);

        if (nCompressedEntries > 0)
        {
            m_pTriCompressedShadVectorArray =
                (CollisionVector *)CMemoryMgr::Malloc(nCompressedEntries * sizeof(CollisionVector));
            for (i = 0; i < nCompressedEntries; i++)
                m_pTriCompressedShadVectorArray[i] = cCol.m_pTriCompressedShadVectorArray[i];
        }

        if (m_nNoOfShadTriangles != cCol.m_nNoOfShadTriangles)
        {
            m_nNoOfShadTriangles = cCol.m_nNoOfShadTriangles;
            if (m_pShadTriangleArray)
                CMemoryMgr::Free(m_pShadTriangleArray);
            m_pShadTriangleArray = (CColTriangle *)CMemoryMgr::Malloc(m_nNoOfShadTriangles * sizeof(CColTriangle));
        }
        for (i = 0; i < m_nNoOfShadTriangles; i++)
            m_pShadTriangleArray[i] = cCol.m_pShadTriangleArray[i];

        m_nNoOfShadTriangleVerts = cCol.m_nNoOfShadTriangleVerts;
    }

    return *this;
}

void CCollisionData::CalculateTrianglePlanes()
{
    // room for the link pointer after the planes (SetLinkPtr)
    m_pTrianglePlaneArray = (CColTrianglePlane *)CMemoryMgr::Malloc(m_nNoOfTriangles * sizeof(CColTrianglePlane) +
                                                                    sizeof(CColTrianglePlane));

    for (int32 i = 0; i < m_nNoOfTriangles; i++)
        m_pTrianglePlaneArray[i].Set(m_pTriCompressedVectorArray, m_pTriangleArray[i]);
}

void CCollisionData::GetTrianglePoint(CVector &pt, int32 index) const
{
    pt.x = m_pTriCompressedVectorArray[index].x;
    pt.y = m_pTriCompressedVectorArray[index].y;
    pt.z = m_pTriCompressedVectorArray[index].z;
}

void CCollisionData::GetShadTrianglePoint(CVector &pt, int32 index) const
{
    pt.x = m_pTriCompressedShadVectorArray[index].x;
    pt.y = m_pTriCompressedShadVectorArray[index].y;
    pt.z = m_pTriCompressedShadVectorArray[index].z;
}

void CCollisionData::RemoveTrianglePlanes()
{
    if (m_pTrianglePlaneArray)
        CMemoryMgr::Free(m_pTrianglePlaneArray);
    m_pTrianglePlaneArray = NULL;
}

// the link pointer is aligned to 4 on armv7 and to 8 on arm64, from per-architecture lines: arm64's DWARF has the
// rounding at line 380 (GetLinkPtr's at 396), armv7's two lines later, so the original had a conditional with the
// arm64 line first (its macro is unconfirmed, here __aarch64__ as in Pools.h); the arm64 line's columns (the + at 16,
// not 13) say its spelling differs a little
void CCollisionData::SetLinkPtr(CLink<CCollisionData *> *pLink)
{
    u_native ptr = (u_native)&m_pTrianglePlaneArray[m_nNoOfTriangles];

#if defined(__aarch64__) || defined(__x86_64__)
    ptr = (ptr + 7) & ~7;
#else
    ptr = (ptr + 3) & ~3;
#endif

    *(CLink<CCollisionData *> **)ptr = pLink;
}

CLink<CCollisionData *> *CCollisionData::GetLinkPtr()
{
    u_native ptr = (u_native)&m_pTrianglePlaneArray[m_nNoOfTriangles];

#if defined(__aarch64__) || defined(__x86_64__)
    ptr = (ptr + 7) & ~7;
#else
    ptr = (ptr + 3) & ~3;
#endif

    return *(CLink<CCollisionData *> **)ptr;
}

CColModel::CColModel()
{
    m_level = 0;
    m_pColData = NULL;
    m_hasCollisionVolumes = false;
    m_useSingleAlloc = false;
    m_deleteUncompressed = false;
}

CColModel::~CColModel()
{
    if (m_pColData)
    {
        if (m_deleteUncompressed)
        {
            if (m_pColData->m_pTriCompressedVectorArray)
                free(m_pColData->m_pTriCompressedVectorArray);

            if (m_pColData->m_pTriangleArray)
                free(m_pColData->m_pTriangleArray);

            if (m_pColData->m_pTriCompressedShadVectorArray)
                free(m_pColData->m_pTriCompressedShadVectorArray);

            if (m_pColData->m_pShadTriangleArray)
                free(m_pColData->m_pShadTriangleArray);

            m_deleteUncompressed = false;
        }

        if (m_useSingleAlloc)
        {
            CCollision::RemoveTrianglePlanes(m_pColData);
            CMemoryMgr::Free(m_pColData);
        }
        else
        {
            m_pColData->RemoveCollisionVolumes();
            delete m_pColData;
        }
    }
}

void CColModel::MakeMultipleAlloc()
{
    if (!m_useSingleAlloc)
        return;

    CCollisionData *p_newCollData = new CCollisionData;

    p_newCollData->Copy(*m_pColData);

    if (m_deleteUncompressed)
    {
        if (m_pColData->m_pTriCompressedVectorArray)
            free(m_pColData->m_pTriCompressedVectorArray);

        if (m_pColData->m_pTriangleArray)
            free(m_pColData->m_pTriangleArray);

        if (m_pColData->m_pTriCompressedShadVectorArray)
            free(m_pColData->m_pTriCompressedShadVectorArray);

        if (m_pColData->m_pShadTriangleArray)
            free(m_pColData->m_pShadTriangleArray);

        m_deleteUncompressed = false;
    }

    CMemoryMgr::Free(m_pColData);
    m_pColData = p_newCollData;
    m_useSingleAlloc = false;
    m_deleteUncompressed = false;
}

void *CColModel::operator new(size_t nSize)
{
    return CPools::GetColModelPool().New();
}

void CColModel::operator delete(void *pVoid)
{
    CPools::GetColModelPool().Delete((CColModel *)pVoid);
}

CColModel &CColModel::operator=(const CColModel &cCol)
{
    GetBoundSphere() = cCol.GetBoundSphere();
    GetBoundBox() = cCol.GetBoundBox();

    if (m_pColData)
        m_pColData->Copy(*cCol.m_pColData);

    return *this;
}

void CColModel::AllocateData()
{
    m_useSingleAlloc = false;
    m_deleteUncompressed = false;

    m_pColData = new CCollisionData;
}

void CColModel::AllocateData(int32 numSpheres, int32 numBoxes, int32 numLines, int32 numVertices, int32 numTriangles,
                             bool bUseDisksNotLines)
{
    int32 size;
    int32 offset;

    m_useSingleAlloc = true;
    m_deleteUncompressed = false;

    size = sizeof(CCollisionData);
    size += sizeof(CColSphere) * numSpheres;
    if (bUseDisksNotLines)
        size += sizeof(CColDisk) * numLines;
    else
        size += sizeof(CColLine) * numLines;
    size += sizeof(CColBox) * numBoxes;
    size += sizeof(CollisionVector) * numVertices;
    size = align4bytes(size);
    size += sizeof(CColTriangle) * numTriangles;

    m_pColData = (CCollisionData *)CMemoryMgr::Malloc(size);
    m_pColData->m_nNoOfSpheres = numSpheres;
    m_pColData->m_nNoOfLines = numLines;
    m_pColData->m_nNoOfBoxes = numBoxes;
    m_pColData->m_nNoOfTriangles = numTriangles;

    offset = sizeof(CCollisionData);
    m_pColData->m_pSphereArray = (CColSphere *)((uint8 *)m_pColData + offset);
    offset += numSpheres * sizeof(CColSphere);

    if (numLines)
    {
        m_pColData->m_pLineArray = (CColLine *)((uint8 *)m_pColData + offset);
        if (bUseDisksNotLines)
            offset += numLines * sizeof(CColDisk);
        else
            offset += numLines * sizeof(CColLine);
    }
    else
    {
        m_pColData->m_pLineArray = NULL;
    }

    if (numBoxes)
    {
        m_pColData->m_pBoxArray = (CColBox *)((uint8 *)m_pColData + offset);
        offset += numBoxes * sizeof(CColBox);
    }
    else
    {
        m_pColData->m_pBoxArray = NULL;
    }

    if (numVertices)
    {
        m_pColData->m_pTriCompressedVectorArray = (CollisionVector *)((uint8 *)m_pColData + offset);
        offset = align4bytes(offset + numVertices * sizeof(CollisionVector));
    }
    else
    {
        m_pColData->m_pTriCompressedVectorArray = NULL;
    }

    if (numTriangles)
        m_pColData->m_pTriangleArray = (CColTriangle *)((uint8 *)m_pColData + offset);
    else
        m_pColData->m_pTriangleArray = NULL;

    m_pColData->m_pTrianglePlaneArray = NULL;
    m_pColData->m_useDisksNotLines = bUseDisksNotLines;
}

void CColModel::AllocateData(int32 size)
{
    m_useSingleAlloc = true;
    m_deleteUncompressed = false;

    m_pColData = (CCollisionData *)CMemoryMgr::Malloc(size);
}

void CColModel::RemoveCollisionVolumes()
{
    if (m_pColData)
    {
        if (m_deleteUncompressed)
        {
            if (m_pColData->m_pTriCompressedVectorArray)
                free(m_pColData->m_pTriCompressedVectorArray);

            if (m_pColData->m_pTriangleArray)
                free(m_pColData->m_pTriangleArray);

            if (m_pColData->m_pTriCompressedShadVectorArray)
                free(m_pColData->m_pTriCompressedShadVectorArray);

            if (m_pColData->m_pShadTriangleArray)
                free(m_pColData->m_pShadTriangleArray);

            m_deleteUncompressed = false;
        }

        if (m_useSingleAlloc)
        {
            CCollision::RemoveTrianglePlanes(m_pColData);
            CMemoryMgr::Free(m_pColData);
        }
        else
        {
            m_pColData->RemoveCollisionVolumes();
            delete m_pColData;
        }

        m_pColData = NULL;
    }
}

void CColModel::CalculateTrianglePlanes()
{
    if (m_pColData)
        m_pColData->CalculateTrianglePlanes();
}

void CColModel::RemoveTrianglePlanes()
{
    if (m_pColData)
        m_pColData->RemoveTrianglePlanes();
}

int32 CCollisionData::GetNoVectors() const
{
    int32 ret = 0;

    for (int i = 0; i < m_nNoOfTriangles; i++)
    {
        if (m_pTriangleArray[i].m_nIndex1 > ret)
            ret = m_pTriangleArray[i].m_nIndex1;
        if (m_pTriangleArray[i].m_nIndex2 > ret)
            ret = m_pTriangleArray[i].m_nIndex2;
        if (m_pTriangleArray[i].m_nIndex3 > ret)
            ret = m_pTriangleArray[i].m_nIndex3;
    }

    return ret + 1;
}

int32 CCollisionData::GetNoShadVectors() const
{
    int32 ret = 0;

    for (int i = 0; i < m_nNoOfShadTriangles; i++)
    {
        if (m_pShadTriangleArray[i].m_nIndex1 > ret)
            ret = m_pShadTriangleArray[i].m_nIndex1;
        if (m_pShadTriangleArray[i].m_nIndex2 > ret)
            ret = m_pShadTriangleArray[i].m_nIndex2;
        if (m_pShadTriangleArray[i].m_nIndex3 > ret)
            ret = m_pShadTriangleArray[i].m_nIndex3;
    }

    return ret + 1;
}
