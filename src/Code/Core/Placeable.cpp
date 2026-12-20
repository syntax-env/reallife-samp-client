#include "Placeable.h"
#include <stdio.h>
#include "Game.h"
#include "../../RWMBR/SDK/src/plcore/bavector.h"

CMatrix gDummyMatrix(1.0f);

void CMatrixLink::Insert(CMatrixLink *pLink)
{
    pLink->m_pNext = m_pNext;
    m_pNext->m_pPrev = pLink;
    pLink->m_pPrev = this;
    m_pNext = pLink;
}

void CMatrixLink::Remove()
{
    m_pNext->m_pPrev = m_pPrev;
    m_pPrev->m_pNext = m_pNext;
}

void CMatrixLinkList::Init(int32 size)
{
    m_pStore = new CMatrixLink[size];

    m_firstLink1.m_pNext = &m_lastLink1;
    m_lastLink1.m_pPrev = &m_firstLink1;
    m_firstLink2.m_pNext = &m_lastLink2;
    m_lastLink2.m_pPrev = &m_firstLink2;
    m_firstFreeLink.m_pNext = &m_lastFreeLink;
    m_lastFreeLink.m_pPrev = &m_firstFreeLink;

    while (size--)
        m_firstFreeLink.Insert(&m_pStore[size]);
}

void CMatrixLinkList::Shutdown()
{
    delete[] m_pStore;
    m_pStore = NULL;
}

CMatrixLink *CMatrixLinkList::AddToList1()
{
    CMatrixLink *pNewLink = m_firstFreeLink.m_pNext;
    if (pNewLink == &m_lastFreeLink)
        return NULL;
    pNewLink->Remove();
    m_firstLink1.Insert(pNewLink);
    return pNewLink;
}

CMatrixLink *CMatrixLinkList::AddToList2()
{
    CMatrixLink *pNewLink = m_firstFreeLink.m_pNext;
    if (pNewLink == &m_lastFreeLink)
        return NULL;
    pNewLink->Remove();
    m_firstLink2.Insert(pNewLink);
    return pNewLink;
}

void CMatrixLinkList::MoveToList1(CMatrixLink *pLink)
{
    pLink->Remove();
    m_firstLink1.Insert(pLink);
}

void CMatrixLinkList::MoveToList2(CMatrixLink *pLink)
{
    pLink->Remove();
    m_firstLink2.Insert(pLink);
}

void CMatrixLinkList::MoveToFreeList(CMatrixLink *pLink)
{
    pLink->Remove();
    m_firstFreeLink.Insert(pLink);
}

int32 CMatrixLinkList::GetNumFree()
{
    int32 count = 0;
    CMatrixLink *pLink = m_firstFreeLink.m_pNext;
    while (pLink != &m_lastFreeLink)
    {
        count++;
        pLink = pLink->m_pNext;
    }
    return count;
}

int32 CMatrixLinkList::GetNumUsed1()
{
    int32 count = 0;
    CMatrixLink *pLink = m_firstLink1.m_pNext;
    while (pLink != &m_lastLink1)
    {
        count++;
        pLink = pLink->m_pNext;
    }
    return count;
}

int32 CMatrixLinkList::GetNumUsed2()
{
    int32 count = 0;
    CMatrixLink *pLink = m_firstLink2.m_pNext;
    while (pLink != &m_lastLink2)
    {
        count++;
        pLink = pLink->m_pNext;
    }
    return count;
}

CMatrixLinkList gMatrixList;

void PrintNumMatrices(char *pChar)
{
    sprintf(pChar, "Free %d, Used %d, Used2 %d", gMatrixList.GetNumFree(), gMatrixList.GetNumUsed1(),
            gMatrixList.GetNumUsed2());
}

RwV3d TransformPoint(const CSimpleTransform &t, const RwV3d &v)
{
    RwV3d result;
    float c = CMaths::Cos(t.GetHeading());
    float s = CMaths::Sin(t.GetHeading());
    result.x = c * v.x - s * v.y + t.m_translate.x;
    result.y = s * v.x + c * v.y + t.m_translate.y;
    result.z = v.z + t.m_translate.z;
    return result;
}

void TransformPoint(RwV3d &result, const CSimpleTransform &t, const RwV3d &v)
{
    float c = CMaths::Cos(t.GetHeading());
    float s = CMaths::Sin(t.GetHeading());
    result.x = c * v.x - s * v.y + t.m_translate.x;
    result.y = s * v.x + c * v.y + t.m_translate.y;
    result.z = v.z + t.m_translate.z;
}

void TransformPoints(RwV3d *pResult, int32 num, const CSimpleTransform &t, const RwV3d *pSource)
{
    float c = CMaths::Cos(t.GetHeading());
    float s = CMaths::Sin(t.GetHeading());
    while (num--)
    {
        pResult->x = c * pSource->x - s * pSource->y + t.m_translate.x;
        pResult->y = s * pSource->x + c * pSource->y + t.m_translate.y;
        pResult->z = pSource->z + t.m_translate.z;
        pResult++;
        pSource++;
    }
}

RwV3d TransformVector(const CSimpleTransform &t, const RwV3d &v)
{
    RwV3d result;
    float c = CMaths::Cos(t.GetHeading());
    float s = CMaths::Sin(t.GetHeading());
    result.x = c * v.x - s * v.y;
    result.y = s * v.x + c * v.y;
    result.z = v.z;
    return result;
}

void TransformVector(RwV3d &result, const CSimpleTransform &t, const RwV3d &v)
{
    float c = CMaths::Cos(t.GetHeading());
    float s = CMaths::Sin(t.GetHeading());
    result.x = c * v.x - s * v.y;
    result.y = s * v.x + c * v.y;
    result.z = v.z;
}

void TransformVectors(RwV3d *pResult, int32 num, const CSimpleTransform &t, const RwV3d *pSource)
{
    float c = CMaths::Cos(t.GetHeading());
    float s = CMaths::Sin(t.GetHeading());
    while (num--)
    {
        pResult->x = c * pSource->x - s * pSource->y;
        pResult->y = s * pSource->x + c * pSource->y;
        pResult->z = pSource->z;
        pResult++;
        pSource++;
    }
}

void TransformVectors(RwV3d *pResult, int32 num, const CMatrix &m, const RwV3d *pSource)
{
    m.CopyToRwMatrix(CGame::m_pWorkingMatrix1);
    RwMatrixUpdate(CGame::m_pWorkingMatrix1);
    while (num--)
    {
        RwV3dTransformVector(pResult, pSource, CGame::m_pWorkingMatrix1);
        pResult++;
        pSource++;
    }
}

void TransformPoints(RwV3d *pResult, int32 num, const CMatrix &m, const RwV3d *pSource)
{
    m.CopyToRwMatrix(CGame::m_pWorkingMatrix1);
    RwMatrixUpdate(CGame::m_pWorkingMatrix1);
    while (num--)
    {
        RwV3dTransformPoint(pResult, pSource, CGame::m_pWorkingMatrix1);
        pResult++;
        pSource++;
    }
}

void CSimpleTransform::UpdateRwMatrix(RwMatrix *pMatrix) const
{
    float c = CMaths::Cos(m_heading);
    float s = CMaths::Sin(m_heading);
    pMatrix->right.x = c;
    pMatrix->right.y = s;
    pMatrix->right.z = 0.0f;
    pMatrix->up.x = -s;
    pMatrix->up.y = c;
    pMatrix->up.z = 0.0f;
    pMatrix->at.x = 0.0f;
    RwMatrixGetAt(pMatrix)->y = 0.0f;
    pMatrix->at.z = 1.0f;
    pMatrix->pos.x = m_translate.x;
    pMatrix->pos.y = m_translate.y;
    pMatrix->pos.z = m_translate.z;
    RwMatrixUpdate(pMatrix);
}

void CSimpleTransform::UpdateMatrix(CMatrix *pMatrix) const
{
    pMatrix->SetTranslate(m_translate);
    pMatrix->SetRotateZOnly(m_heading);
}

void CSimpleTransform::Invert(const CSimpleTransform &orig)
{
    float c = CMaths::Cos(orig.m_heading);
    float s = CMaths::Sin(orig.m_heading);
    m_translate.x = -c * orig.m_translate.x - s * orig.m_translate.y;
    m_translate.y = s * orig.m_translate.x - c * orig.m_translate.y;
    m_translate.z = -orig.m_translate.z;
    m_heading = -orig.m_heading;
}

CPlaceable::CPlaceable()
{
    // m_transform's own constructor zeroes the position and heading
    m_pMat = NULL;
}

int32 numMatrices;

CPlaceable::~CPlaceable()
{
    if (m_pMat)
    {
        RemoveMatrix();
        numMatrices--;
    }
    m_pMat = &gDummyMatrix;
}

void CPlaceable::SetMatrix(const CMatrix &mat)
{
    if (!m_pMat)
    {
        // an upright matrix (no pitch or roll) fits the simple transform: no matrix needed
        if (mat.zz == 1.0f)
        {
            m_transform = CSimpleTransform(mat);
            return;
        }
        AllocateMatrix();
    }
    *m_pMat = mat;
}

Bool8 CPlaceable::IsWithinArea(float x1, float y1, float x2, float y2) const
{
    float temp_float;
    CVector posn = GetPosition();
    if (x1 > x2)
    {
        temp_float = x1;
        x1 = x2;
        x2 = temp_float;
    }
    if (y1 > y2)
    {
        temp_float = y1;
        y1 = y2;
        y2 = temp_float;
    }
    if ((posn.x >= x1) && (posn.x <= x2) && (posn.y >= y1) && (posn.y <= y2))
    {
        return true;
    }
    return false;
}

Bool8 CPlaceable::IsWithinArea(float x1, float y1, float z1, float x2, float y2, float z2) const
{
    float temp_float;
    CVector posn = GetPosition();
    if (x1 > x2)
    {
        temp_float = x1;
        x1 = x2;
        x2 = temp_float;
    }
    if (y1 > y2)
    {
        temp_float = y1;
        y1 = y2;
        y2 = temp_float;
    }
    if (z1 > z2)
    {
        temp_float = z1;
        z1 = z2;
        z2 = temp_float;
    }
    if ((posn.x >= x1) && (posn.x <= x2) && (posn.y >= y1) && (posn.y <= y2) && (posn.z >= z1) && (posn.z <= z2))
    {
        return true;
    }
    return false;
}

void CPlaceable::InitMatrixArray()
{
#ifdef SAMP_BUILD
    gMatrixList.Init(16000);
#else
    gMatrixList.Init(900);
#endif
}

void CPlaceable::ShutdownMatrixArray()
{
    gMatrixList.Shutdown();
}

void CPlaceable::AllocateStaticMatrix()
{
    if (m_pMat)
    {
        gMatrixList.MoveToList2((CMatrixLink *)m_pMat);
        return;
    }
    CMatrixLink *pLink = gMatrixList.AddToList2();
    if (!pLink)
    {
        // the pool is full: take the matrix of list 1's last (oldest) entry
        pLink = gMatrixList.m_lastLink1.GetPrevious();
        pLink->pPlaceable->RemoveMatrix();
        pLink = gMatrixList.AddToList2();
    }
    pLink->pPlaceable = this;
    m_pMat = &pLink->matrix;
    m_pMat->SetUnity();
}

void CPlaceable::AllocateMatrix()
{
    // the arm64 line table: the allocation is at depth 1, after an early return for an existing matrix
    if (m_pMat)
    {
        m_pMat->SetUnity();
        return;
    }
    CMatrixLink *pLink = gMatrixList.AddToList1();
    if (!pLink)
    {
        // the pool is full: take the matrix of list 1's last (oldest) entry
        pLink = gMatrixList.m_lastLink1.GetPrevious();
        pLink->pPlaceable->RemoveMatrix();
        pLink = gMatrixList.AddToList1();
    }
    pLink->pPlaceable = this;
    m_pMat = &pLink->matrix;
    m_pMat->SetUnity();
}

// m_pMat points at a CMatrixLink's matrix, its first member: the casts get the link back
void CPlaceable::FreeStaticMatrix()
{
    CMatrixLink *pLink = (CMatrixLink *)m_pMat;

    gMatrixList.MoveToList1(pLink);
}

void CPlaceable::RemoveMatrix()
{
    CMatrixLink *pLink = (CMatrixLink *)m_pMat;
    m_transform = CSimpleTransform(*m_pMat);
    m_pMat = NULL;
    pLink->pPlaceable = NULL;
    gMatrixList.MoveToFreeList(pLink);
}
