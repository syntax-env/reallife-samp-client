// Flag-verification sample: C++ member functions from Maths/Matrix.cpp and Maths/Vector.cpp.
// Not the final source layout. Check with:
//   tools/cc.sh experiments/flags/Matrix.cpp build/obj/experiments/Matrix.o
//   python tools/funcdiff.py lib/armeabi-v7a/libGTASA.so build/obj/experiments/Matrix.o
#include <math.h>
#include <stddef.h>
#include <string.h>

typedef unsigned int uint32;

struct RwV3d { float x, y, z; };
struct RwMatrixTag { RwV3d right; uint32 flags; RwV3d up; uint32 pad1; RwV3d at; uint32 pad2; RwV3d pos; uint32 pad3; };
typedef RwMatrixTag RwMatrix;
extern "C" int RwMatrixDestroy(RwMatrix *mpMat);
extern "C" RwMatrix *RwMatrixUpdate(RwMatrix *matrix);

class CVector
{
public:
    float x, y, z;

    float MagnitudeSqr() const { return x * x + y * y + z * z; }
    void Normalise();
};

inline float RecipSqrt(float x) { return 1.0f / sqrtf(x); }

void CVector::Normalise()
{
    float sq = MagnitudeSqr();
    if (sq > 0.0f) {
        float invsqrt = RecipSqrt(sq);
        x *= invsqrt;
        y *= invsqrt;
        z *= invsqrt;
    } else
        x = 1.0f;
}

class CMatrix
{
public:
    float xx, yx, zx, pad1;
    float xy, yy, zy, pad2;
    float xz, yz, zz, pad3;
    float tx, ty, tz, pad4;
    RwMatrix *m_pRwMat;
    uint32 m_owner;

    CMatrix(const CMatrix &m);
    CMatrix(RwMatrix *matrix, bool owner);
    ~CMatrix();
    void Attach(RwMatrix *matrix, bool owner);
    void Detach();
    void Update();
    void UpdateRW() const;
    void UpdateRwMatrix(RwMatrix *matrix) const;
    void UpdateMatrix(RwMatrix *matrix);
    void CopyOnlyMatrix(const CMatrix &m);
    void SetUnity();
    void ResetOrientation();
    void SetScale(float s);
    void SetScale(float x, float y, float z);
    void SetTranslate(float x, float y, float z);
    void SetTranslateOnly(float x, float y, float z);
    void SetRotateZOnly(float angle);
    void SetRotateZ(float angle);
};

CMatrix::CMatrix(const CMatrix &m)
{
    m_pRwMat = NULL;
    m_owner = false;
    CopyOnlyMatrix(m);
}

CMatrix::CMatrix(RwMatrix *matrix, bool owner)
{
    m_pRwMat = NULL;
    Attach(matrix, owner);
}

CMatrix::~CMatrix()
{
    if (m_owner && m_pRwMat)
        RwMatrixDestroy(m_pRwMat);
}

void CMatrix::Attach(RwMatrix *matrix, bool owner)
{
    if (m_pRwMat && m_owner)
        RwMatrixDestroy(m_pRwMat);
    m_pRwMat = matrix;
    m_owner = owner;
    Update();
}

void CMatrix::Detach()
{
    if (m_pRwMat && m_owner)
        RwMatrixDestroy(m_pRwMat);
    m_pRwMat = NULL;
}

void CMatrix::Update()
{
    UpdateMatrix(m_pRwMat);
}

void CMatrix::UpdateRW() const
{
    if (m_pRwMat)
        UpdateRwMatrix(m_pRwMat);
}

void CMatrix::UpdateMatrix(RwMatrix *matrix)
{
    xx = matrix->right.x; yx = matrix->right.y; zx = matrix->right.z;
    xy = matrix->up.x;    yy = matrix->up.y;    zy = matrix->up.z;
    xz = matrix->at.x;    yz = matrix->at.y;    zz = matrix->at.z;
    tx = matrix->pos.x;   ty = matrix->pos.y;   tz = matrix->pos.z;
}

void CMatrix::UpdateRwMatrix(RwMatrix *matrix) const
{
    matrix->right.x = xx; matrix->right.y = yx; matrix->right.z = zx;
    matrix->up.x = xy;    matrix->up.y = yy;    matrix->up.z = zy;
    matrix->at.x = xz;    matrix->at.y = yz;    matrix->at.z = zz;
    matrix->pos.x = tx;   matrix->pos.y = ty;   matrix->pos.z = tz;
    RwMatrixUpdate(matrix);
}

void CMatrix::CopyOnlyMatrix(const CMatrix &m)
{
    memcpy(this, &m, 64);
}

void CMatrix::ResetOrientation()
{
    xx = 1.0f; yx = 0.0f; zx = 0.0f;
    xy = 0.0f; yy = 1.0f; zy = 0.0f;
    xz = 0.0f; yz = 0.0f; zz = 1.0f;
}

void CMatrix::SetUnity()
{
    ResetOrientation();
    tx = 0.0f; ty = 0.0f; tz = 0.0f;
}

void CMatrix::SetScale(float s)
{
    xx = s;    yx = 0.0f; zx = 0.0f;
    xy = 0.0f; yy = s;    zy = 0.0f;
    xz = 0.0f; yz = 0.0f; zz = s;
    tx = 0.0f; ty = 0.0f; tz = 0.0f;
}

void CMatrix::SetScale(float x, float y, float z)
{
    xx = x;    yx = 0.0f; zx = 0.0f;
    xy = 0.0f; yy = y;    zy = 0.0f;
    xz = 0.0f; yz = 0.0f; zz = z;
    tx = 0.0f; ty = 0.0f; tz = 0.0f;
}

void CMatrix::SetTranslateOnly(float x, float y, float z)
{
    tx = x; ty = y; tz = z;
}

void CMatrix::SetTranslate(float x, float y, float z)
{
    ResetOrientation();
    SetTranslateOnly(x, y, z);
}

void CMatrix::SetRotateZOnly(float angle)
{
    float s = sinf(angle);
    float c = cosf(angle);
    xx = c;    yx = s;    zx = 0.0f;
    xy = -s;   yy = c;    zy = 0.0f;
    xz = 0.0f; yz = 0.0f; zz = 1.0f;
}

void CMatrix::SetRotateZ(float angle)
{
    SetRotateZOnly(angle);
    tx = 0.0f; ty = 0.0f; tz = 0.0f;
}
