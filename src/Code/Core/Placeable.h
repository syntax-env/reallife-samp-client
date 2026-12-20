#pragma once

#include "dma.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "../../RWMBR/SDK/src/plcore/batypes.h"

class CMatrix;
class CMatrixLink;
class CPlaceable;
class CSimpleTransform;
class CVector;

class CSimpleTransform
{
    CVector m_translate;
    float m_heading;
    // Placeable.cpp's TransformPoint(s) read m_translate directly (the arm64 line table's columns:
    // `+ t.m_translate.x`); clang's DWARF doesn't record friends
    friend RwV3d TransformPoint(const CSimpleTransform &t, const RwV3d &v);
    friend void TransformPoint(RwV3d &result, const CSimpleTransform &t, const RwV3d &v);
    friend void TransformPoints(RwV3d *pResult, int32 num, const CSimpleTransform &t, const RwV3d *pSource);
public:
    // zeroes: the original's copy in CEntity::GetIsBoundingBoxOnScreen inlines CVector(x, y, z) and clears all 16 bytes
    CSimpleTransform()
        : m_translate(0.0f, 0.0f, 0.0f),
          m_heading(0.0f)
    {
    }
    explicit CSimpleTransform(const CMatrix &m)
    {
        m_translate = CVector(m.tx, m.ty, m.tz);
        m_heading = CMaths::ATan2(-m.xy, m.yy);
    }
    const CVector &GetTranslate() const { return m_translate; }
    CVector &GetTranslate() { return m_translate; }
    void SetTranslate(float x, float y, float z)
    {
        m_translate.x = x;
        m_translate.y = y;
        m_translate.z = z;
    }
    void SetTranslate(const CVector &);
    float GetHeading() const { return m_heading; }
    float GetReverseHeading() const { return m_heading + 3.14159f; }  // not PI (3.1415927f)
    void SetHeading(float heading) { m_heading = heading; }
    void Invert(const CSimpleTransform &orig);
    void UpdateMatrix(CMatrix *pMatrix) const;
    void UpdateRwMatrix(RwMatrix *pMatrix) const;
    CVector GetRight() const { return CVector(CMaths::Cos(m_heading), CMaths::Sin(m_heading), 0.0f); }
    CVector GetForward() const { return CVector(-CMaths::Sin(m_heading), CMaths::Cos(m_heading), 0.0f); }
    CVector GetUp() const { return CVector(0.0f, 0.0f, 1.0f); }
};

RwV3d TransformPoint(const CSimpleTransform &t, const RwV3d &v);
void TransformPoint(RwV3d &result, const CSimpleTransform &t, const RwV3d &v);
void TransformPoints(RwV3d *pResult, int32 num, const CSimpleTransform &t, const RwV3d *pSource);
// Defined in Placeable.cpp; that this header declares it is unconfirmed
void TransformPoints(RwV3d *pResult, int32 num, const CMatrix &m, const RwV3d *pSource);
// Defined in Placeable.cpp; that this header declares them is unconfirmed (CEntity::GetIsBoundingBoxOnScreen calls them)
void TransformVectors(RwV3d *pResult, int32 num, const CSimpleTransform &t, const RwV3d *pSource);
void TransformVectors(RwV3d *pResult, int32 num, const CMatrix &m, const RwV3d *pSource);

class CPlaceable
{
public:
    CSimpleTransform m_transform;
    CMatrix *m_pMat;
    CPlaceable();
    virtual ~CPlaceable();  // vtable 0
    void SetMatrix(const CMatrix &mat);
    CMatrix &GetMatrix()
    {
        if (!m_pMat)
        {
            AllocateMatrix();
            m_transform.UpdateMatrix(m_pMat);
        }
        return *m_pMat;
    }
    bool HasFullTransform() const { return m_pMat != NULL; }
    void SetPosition(float x, float y, float z)
    {
        if (m_pMat)
        {
            m_pMat->tx = x;
            m_pMat->ty = y;
            m_pMat->tz = z;
        }
        else
            m_transform.SetTranslate(x, y, z);
    }
    void SetPosition(const CVector &vec) { SetPosition(vec.x, vec.y, vec.z); }
    const CVector &GetPosition() const;
    CVector &GetPosition();
    void SetOrientation(float ax, float ay, float az)
    {
        if (m_pMat)
        {
            // the original's copies record the local vec and an inlined CMatrix::Translate(float, float, float)
            CVector vec = m_pMat->GetTranslate();
            m_pMat->SetRotate(ax, ay, az);
            m_pMat->Translate(vec.x, vec.y, vec.z);
        }
        else
            m_transform.SetHeading(az);
    }
    void SetOrientation(const CVector &);
    float GetRoll() const
    {
        // the original's copies record fRoll in a block and an inlined Magnitude2D (CClouds::Render, Placeable.h:149-153)
        if (m_pMat)
        {
            float fRoll = m_pMat->GetRight().Magnitude2D();
            if (m_pMat->GetUp().z < 0.0f)
                fRoll = -fRoll;
            return CMaths::ATan2(m_pMat->zx, fRoll);
        }
        return 0.0f;
    }
    float GetHeading() const { return m_pMat ? CMaths::ATan2(-m_pMat->xy, m_pMat->yy) : m_transform.GetHeading(); }
    float GetReverseHeading() const
    {
        return m_pMat ? CMaths::ATan2(m_pMat->xy, -m_pMat->yy) : m_transform.GetReverseHeading();
    }
    void SetHeading(float new_heading)
    {
        if (m_pMat)
            m_pMat->SetRotateZOnly(new_heading);
        else
            m_transform.SetHeading(new_heading);
    }
    void SetPitch(float);
    // GetRight and GetForward: an if and two returns, on lines of their own in the original (Placeable.h:177-185)
    CVector GetRight() const
    {
        if (m_pMat)
            return *(CVector *)&m_pMat->xx;
        return m_transform.GetRight();
    }
    CVector GetForward() const
    {
        if (m_pMat)
            return m_pMat->GetForward();
        return m_transform.GetForward();
    }
    CVector GetUp() const { return m_pMat ? m_pMat->GetUp() : m_transform.GetUp(); }
    Bool8 IsWithinArea(float x1, float y1, float x2, float y2) const;
    Bool8 IsWithinArea(float x1, float y1, float z1, float x2, float y2, float z2) const;
    void TransformIntoWorldSpace(RwV3d &result, const RwV3d &vec) const
    {
        if (m_pMat)
            result = *m_pMat * vec;
        else
            TransformPoint(result, m_transform, vec);
    }
    // the other's body written out: the original's copies record the local v and an inlined CVector(const RwV3d &),
    // not the two-argument TransformIntoWorldSpace (CEntity::GetIsBoundingBoxOnScreen, Placeable.h:266-270)
    RwV3d TransformIntoWorldSpace(const RwV3d &vec) const
    {
        RwV3d v;
        if (m_pMat)
            v = *m_pMat * vec;
        else
            TransformPoint(v, m_transform, vec);
        return v;
    }
    static void InitMatrixArray();
    static void ShutdownMatrixArray();
    void AllocateStaticMatrix();
    void FreeStaticMatrix();
    void AllocateMatrix();
    void RemoveMatrix();
};

// GetPosition: declared in the class and defined after it, as an if and two returns (the original's DWARF: definitions
// at Placeable.h:127 and 137, their rows at the if's column, 129:5 and 139:5)
inline const CVector &CPlaceable::GetPosition() const
{
    if (m_pMat)
        return m_pMat->GetTranslate();
    return m_transform.GetTranslate();
}

inline CVector &CPlaceable::GetPosition()
{
    if (m_pMat)
        return m_pMat->GetTranslate();
    return m_transform.GetTranslate();
}

class CMatrixLink
{
public:
    CMatrix matrix;
    CPlaceable *pPlaceable;
private:
    CMatrixLink *m_pPrev;
    CMatrixLink *m_pNext;
    // the DWARF has no friends; CMatrixLinkList walks the links directly (GetNext() is never used)
    friend class CMatrixLinkList;
public:
    void Insert(CMatrixLink *pLink);
    void Remove();
    CMatrixLink *GetPrevious() const { return m_pPrev; }
    CMatrixLink *GetNext() const { return m_pNext; }
};

class CMatrixLinkList
{
public:
    CMatrixLink m_firstLink1;
    CMatrixLink m_lastLink1;
    CMatrixLink m_firstLink2;
    CMatrixLink m_lastLink2;
    CMatrixLink m_firstFreeLink;
    CMatrixLink m_lastFreeLink;
    CMatrixLink *m_pStore;
    CMatrixLinkList() { m_pStore = NULL; }
    void Init(int32 size);
    void Shutdown();
    CMatrixLink *AddToList1();
    CMatrixLink *AddToList2();
    void MoveToFreeList(CMatrixLink *pLink);
    void MoveToList1(CMatrixLink *pLink);
    void MoveToList2(CMatrixLink *pLink);
    CMatrixLink *GetFirstInList1();
    CMatrixLink *GetLastInList1();
    CMatrixLink *GetFirstInList2();
    CMatrixLink *GetLastInList2();
    int32 GetNumFree();
    int32 GetNumUsed1();
    int32 GetNumUsed2();
};
