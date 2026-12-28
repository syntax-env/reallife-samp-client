#pragma once

#include <stddef.h>
#include "ColBox.h"
#include "ColLine.h"
#include "ColSphere.h"
#include "CompressedFloat.h"
#include "../Core/Endianness.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Templates/LinkList.h"

class CBox;
class CColBox;
class CColDisk;
class CColLine;
class CColModel;
struct CColModelSection;
class CColSphere;
class CColTriangle;
class CColTrianglePlane;
class CCollisionData;
class CSphere;
class CVector;

class CBoundingBox
{
    // CWorld::TestSphereAgainstSectorList sets a local CColModel's box and sphere directly
    friend class CWorld;
    CBox m_boxBound;
    CSphere m_sphereBound;
public:
    CBoundingBox();
    const CSphere &GetBoundSphere() const { return m_sphereBound; }
    CSphere &GetBoundSphere() { return m_sphereBound; }
    void SetBoundRadius(float r) { m_sphereBound.m_fRadius = r; }
    float GetBoundRadius() const { return m_sphereBound.m_fRadius; }
    void SetBoundOffset(const CVector &v) { m_sphereBound.m_vecCentre = v; }
    const CVector &GetBoundOffset() const { return m_sphereBound.m_vecCentre; }
    const CBox &GetBoundBox() const { return m_boxBound; }
    CBox &GetBoundBox() { return m_boxBound; }
    const CVector &GetBoundBoxMin() const { return m_boxBound.m_vecMin; }
    const CVector &GetBoundBoxMax() const { return m_boxBound.m_vecMax; }
    void SetBoundBoxMin(const CVector &vec) { m_boxBound.m_vecMin = vec; }
    void SetBoundBoxMax(const CVector &vec) { m_boxBound.m_vecMax = vec; }
    void SetBoundBoxMinZ(float fMinZ) { m_boxBound.m_vecMin.z = fMinZ; }
    void SetBoundBoxMaxZ(float fMaxZ) { m_boxBound.m_vecMax.z = fMaxZ; }
};

struct CColModelSection
{
    CBox bb;
    int16 startIndex;
    int16 endIndex;
};

class CCollisionData
{
public:
    int16 m_nNoOfSpheres;
    int16 m_nNoOfBoxes;
    int16 m_nNoOfTriangles;
    union
    {
        int8 m_nNoOfLines;
        int8 m_nNoOfDisks;
    };
    uint8 m_useDisksNotLines : 1;
    uint8 m_useColModelSections : 1;
    uint8 m_hasShadowTris : 1;
    CColSphere *m_pSphereArray;
    CColBox *m_pBoxArray;
    union
    {
        CColLine *m_pLineArray;
        CColDisk *m_pDiskArray;
    };
    CollisionVector *m_pTriCompressedVectorArray;
    CColTriangle *m_pTriangleArray;
    CColTrianglePlane *m_pTrianglePlaneArray;
    int32 m_nNoOfShadTriangles;
    int32 m_nNoOfShadTriangleVerts;
    CollisionVector *m_pTriCompressedShadVectorArray;
    CColTriangle *m_pShadTriangleArray;
    int32 *m_modelSec;
    CCollisionData();
    CCollisionData &Copy(const CCollisionData &cCol);
    void RemoveCollisionVolumes();
    int32 GetNoOfLines() { return m_useDisksNotLines ? 0 : m_nNoOfLines; }
    CColLine &GetLine(int32 index) { return m_pLineArray[index]; }
    int32 GetNoOfDisks() { return m_useDisksNotLines ? m_nNoOfDisks : 0; }
    CColDisk &GetDisk(int32 index) { return m_pDiskArray[index]; }
    int32 GetNoOfSpheres() { return m_nNoOfSpheres; }
    CColSphere &GetSphere(int32 index) { return m_pSphereArray[index]; }
    void GetTrianglePoint(CVector &pt, int32 index) const;
    void GetShadTrianglePoint(CVector &pt, int32 index) const;
    void CalculateTrianglePlanes();
    void RemoveTrianglePlanes();
    void SetLinkPtr(CLink<CCollisionData *> *pLink);
    CLink<CCollisionData *> *GetLinkPtr();
    int32 GetNoOfColModelSections() { return m_useColModelSections ? m_modelSec[0] : 0; }
    // the sections are stored before the count; pointer arithmetic (64-bit on arm64: the original's `mvn x`)
    const CColModelSection &GetColModelSection(int32 i) { return *((const CColModelSection *)m_modelSec - (i + 1)); }
    int32 GetNoVectors() const;
    int32 GetNoShadVectors() const;
};

class CColModel : public CBoundingBox
{
public:
#ifdef SAMP_BUILD
    uint16 m_level;
#else
    uint8 m_level;
#endif
    uint8 m_hasCollisionVolumes : 1;
    uint8 m_useSingleAlloc : 1;
    uint8 m_deleteUncompressed : 1;
    CCollisionData *m_pColData;
    CColModel();
    ~CColModel();
    static void *operator new(size_t nSize);
    static void operator delete(void *pVoid);
    CColModel &operator=(const CColModel &cCol);
    void AllocateData();
    void AllocateData(int32 numSpheres, int32 numBoxes, int32 numLines, int32 numVertices, int32 numTriangles,
                      bool bUseDisksNotLines);
    void AllocateData(int32 size);
    void RemoveCollisionVolumes();
    CCollisionData *GetCollisionData() { return m_pColData; }
    const CCollisionData *GetCollisionData() const { return m_pColData; }
    void CalculateTrianglePlanes();
    void RemoveTrianglePlanes();
#ifdef SAMP_BUILD
    void SetLevel(uint16 level) { m_level = level; }
    uint16 GetLevel() { return m_level; }
#else
    void SetLevel(uint8 level) { m_level = level; }
    uint8 GetLevel() { return m_level; }
#endif
    void MakeMultipleAlloc();
};
