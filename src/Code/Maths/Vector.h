#pragma once

#include "../../RWMBR/SDK/src/plcore/batypes.h"
#include "Maths.h"

class CMatrix;

class CVector : public RwV3d
{
public:
    CVector() {}
    CVector(float x, float y, float z)
    {
        this->x = x;
        this->y = y;
        this->z = z;
    }
    CVector(const RwV3d &v)
        : RwV3d(v)
    {
    }

    void Normalise();
    float NormaliseAndMag();

    float Magnitude() const { return CMaths::Sqrt(MagnitudeSqr()); }
    float Magnitude2D() const { return CMaths::Sqrt(x * x + y * y); }
    float MagnitudeSqr() const;
    float Magnitude2DSqr() const { return x * x + y * y; }
    // a friend defined in the class: the original's DWARF declares it between Magnitude2DSqr and operator+=
    friend float DotProduct(const CVector &v1, const CVector &v2) { return (v1.x * v2.x + v1.y * v2.y + v1.z * v2.z); }

    CVector &operator+=(const CVector &v);
    CVector &operator-=(const CVector &v);
    CVector &operator*=(const CVector &);
    CVector &operator*=(float f);
    CVector &operator/=(float f);

    void FromAdd(const CVector &a, const CVector &b)
    {
        x = a.x + b.x;
        y = a.y + b.y;
        z = a.z + b.z;
    }
    void FromSubtract(const CVector &a, const CVector &b)
    {
        x = a.x - b.x;
        y = a.y - b.y;
        z = a.z - b.z;
    }
    void FromMultiply(const CVector &a, const float f)
    {
        x = a.x * f;
        y = a.y * f;
        z = a.z * f;
    }
    void FromDivide(const CVector &, const float);
    void FromCross(const CVector &, const CVector &);
    void FromUnitCross(const CVector &, const CVector &);
    void FromMultiply(const CMatrix &m, const CVector &v);
    void FromMultiply3X3(const CMatrix &m, const CVector &v);

    void Set(const float xx, const float yy, const float zz)
    {
        x = xx;
        y = yy;
        z = zz;
    }
    bool Eq(const CVector &, const float);
};

inline CVector operator-(const CVector &v)
{
    return CVector(-v.x, -v.y, -v.z);
}
inline CVector operator+(const CVector &v1, const CVector &v2)
{
    return CVector(v1.x + v2.x, v1.y + v2.y, v1.z + v2.z);
}
inline CVector operator-(const CVector &v1, const CVector &v2)
{
    return CVector(v1.x - v2.x, v1.y - v2.y, v1.z - v2.z);
}
inline CVector operator*(float f, const CVector &v)
{
    return CVector(f * v.x, f * v.y, f * v.z);
}
inline CVector operator*(const CVector &v, float f)
{
    return f * v;
}
inline CVector operator*(const CVector &v1, const CVector &v2)
{
    return CVector(v1.x * v2.x, v1.y * v2.y, v1.z * v2.z);
}
// Multiplies by the reciprocal: its inlined copies (CRenderer::ScanWorld, Fx_c::AddWheelSpray) have one division and
// the operator* it calls
inline CVector operator/(const CVector &v, float f)
{
    return v * (1.0f / f);
}
inline bool operator==(const CVector &v1, const CVector &v2)
{
    return v1.x == v2.x && v1.y == v2.y && v1.z == v2.z;
}
// the original's inlines operator== (TaskCarAccessories.cpp's SetTarget copies)
inline bool operator!=(const CVector &v1, const CVector &v2)
{
    return !(v1 == v2);
}

// defined in Vector.cpp
CVector CrossProduct(const CVector &v1, const CVector &v2);
CVector Multiply3x3(const CMatrix &m, const CVector &v);
CVector Multiply3x3(const CVector &v, const CMatrix &m);
CVector operator*(const CMatrix &m, const CVector &v);

// declared in the class and defined after it, as the original's DWARF has them
inline CVector &CVector::operator+=(const CVector &v)
{
    x += v.x;
    y += v.y;
    z += v.z;
    return *this;
}
inline CVector &CVector::operator-=(const CVector &v)
{
    x -= v.x;
    y -= v.y;
    z -= v.z;
    return *this;
}
inline CVector &CVector::operator*=(float f)
{
    x *= f;
    y *= f;
    z *= f;
    return *this;
}
// the DWARF records a local oof in its inlined copies (CTrafficLights::DisplayActualLight)
inline CVector &CVector::operator/=(float f)
{
    float oof = 1.0f / f;
    x *= oof;
    y *= oof;
    z *= oof;
    return *this;
}

inline float CVector::MagnitudeSqr() const
{
    return (x * x + y * y + z * z);
}
