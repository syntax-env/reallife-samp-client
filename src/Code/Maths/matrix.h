#pragma once

#include <stddef.h>
#include "../Core/dma.h"
#include "../../RWMBR/SDK/src/plcore/bamatrix.h"
#include "Vector.h"

class CMatrix;
class CQuaternion;

typedef uint32 fakePtr;

// CMatrix as saved: the pointer stored as a plain 32-bit value
struct CMatrixSerialize
{
    float xx, yx, zx, wx;
    float xy, yy, zy, wy;
    float xz, yz, zz, wz;
    float tx, ty, tz, tw;
    fakePtr m_pRwMat;
    bool m_owner;

    const CVector &GetTranslate();
    CMatrixSerialize &operator=(const CMatrix &m);
};

class CMatrix
{
public:
    float xx, yx, zx, pad1;  // right
    float xy, yy, zy, pad2;  // forward
    float xz, yz, zz, pad3;  // up
    float tx, ty, tz, pad4;  // translation
    RwMatrix *m_pRwMat;
    uint32 m_owner;

    CMatrix()
    {
        m_pRwMat = NULL;
        m_owner = false;
    }
    CMatrix(const CMatrix &);
    CMatrix(const CMatrixSerialize &);
    CMatrix(float, float, float);
    CMatrix(RwMatrix *, bool);
    explicit CMatrix(float s)
    {
        m_pRwMat = NULL;
        m_owner = false;
        SetScale(s);
    }
    ~CMatrix();

    void Attach(RwMatrix *pRwMat, bool owner);
    void AttachRW(RwMatrix *pRwMat, bool owner);
    void Detach();
    void UpdateRW() const;
    void Update();
    void UpdateRwMatrix(RwMatrix *pRwMatrix) const;
    void UpdateMatrix(RwMatrix *pMatrix);

    // GetRight's bodies: not in the DWARF (an inlined accessor leaves no record once folded into the loads); from the layout
    const CVector &GetRight() const { return *(const CVector *)&xx; }
    const CVector &GetForward() const { return *(const CVector *)&xy; }
    const CVector &GetUp() const { return *(const CVector *)&xz; }
    const CVector &GetTranslate() const;
    CVector &GetRight() { return *(CVector *)&xx; }
    CVector &GetForward() { return *(CVector *)&xy; }
    CVector &GetUp() { return *(CVector *)&xz; }
    CVector &GetTranslate() { return *(CVector *)&tx; }

    void CopyOnlyMatrix(const CMatrix &m);
    void SetUnity();
    void ResetOrientation();
    void SetScale(float s);
    void SetScale(float sx, float sy, float sz);
    void SetScale(const CVector &);
    void SetTranslate(float tx, float ty, float tz);
    void SetTranslate(const CVector &v) { SetTranslate(v.x, v.y, v.z); }
    void SetTranslateOnly(float tx, float ty, float tz);
    void SetTranslateOnly(const CVector &v) { SetTranslateOnly(v.x, v.y, v.z); }
    void SetRotateXOnly(float a);
    void SetRotateYOnly(float a);
    void SetRotateZOnly(float a);
    void SetRotateX(float a);
    void SetRotateY(float a);
    void SetRotateZ(float a);
    void SetRotate(float ax, float ay, float az);
    void SetRotate(const CVector &);
    void SetRotate(const CQuaternion &q);

    // Both loop over the three axes (right, forward, up), scaling each one's x, y and z: their copies record a local
    // i in a block and no other call (matrix.h:205 and 215, C3dMarker::Render, whose Scale(1, 1, 20) only multiplies
    // zx, zy, zz). How the original indexed the axes is unconfirmed
    void Scale(float s)
    {
        for (int32 i = 0; i < 3; i++)
        {
            (&xx)[i * 4 + 0] *= s;
            (&xx)[i * 4 + 1] *= s;
            (&xx)[i * 4 + 2] *= s;
        }
    }
    void Scale(float sx, float sy, float sz)
    {
        for (int32 i = 0; i < 3; i++)
        {
            (&xx)[i * 4 + 0] *= sx;
            (&xx)[i * 4 + 1] *= sy;
            (&xx)[i * 4 + 2] *= sz;
        }
    }
    void Scale(const CVector &);
    void ScaleAll(float);
    // the DWARF names the parameters tx, ty, tz (matrix.h:242, its copies in CPlaceable::SetOrientation)
    void Translate(float tx, float ty, float tz)
    {
        this->tx += tx;
        this->ty += ty;
        this->tz += tz;
    }
    void Translate(const CVector &v) { Translate(v.x, v.y, v.z); }
    void RotateX(float a);
    void RotateY(float a);
    void RotateZ(float a);
    void Rotate(float ax, float ay, float az);
    void Rotate(const CVector &v) { Rotate(v.x, v.y, v.z); }

    void Reorthogonalise();
    void ForceUpVector(CVector NewUp);
    void CheckIntegrity();
    void ConvertToEulerAngles(float &x, float &y, float &z, int32 order);
    void ConvertFromEulerAngles(float x, float y, float z, int32 order);

    RwMatrix *GetRwMatrix() const { return m_pRwMat; }
    RwMatrix *CopyToRwMatrix(RwMatrix *pMatrix) const;

    CMatrix &operator=(const CMatrix &m);
    CMatrix &operator=(const CMatrixSerialize &m);
    CMatrix &operator*=(const CMatrix &m);
    CMatrix &operator+=(const CMatrix &m);
};

// defined in Matrix.cpp
CMatrix Invert(const CMatrix &m);
CMatrix &Invert(const CMatrix &m, CMatrix &output);
CMatrix operator*(const CMatrix &m1, const CMatrix &m2);
CVector operator*(const CMatrix &m, const CVector &v);
CMatrix operator+(const CMatrix &m1, const CMatrix &m2);

inline CMatrix &CMatrix::operator*=(const CMatrix &m)
{
    *this = *this * m;
    return *this;
}

class CCompressedMatrixNotAligned
{
public:
    float CoorX;
    float CoorY;
    float CoorZ;
    Int8 Matrix_xx;
    Int8 Matrix_yx;
    Int8 Matrix_zx;
    Int8 Matrix_xy;
    Int8 Matrix_yy;
    Int8 Matrix_zy;

    void DecompressIntoFullMatrix(CMatrix &Matrix);
    void CompressFromFullMatrix(CMatrix &Matrix);
};

class CCompressedMatrix : public CCompressedMatrixNotAligned
{
public:
    Int8 Pad1;
    Int8 Pad2;
};
