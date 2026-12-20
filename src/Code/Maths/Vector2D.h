#pragma once

#include "Maths.h"
#include "Vector.h"

class CVector2D
{
public:
    float x;
    float y;

    CVector2D() {}
    CVector2D(float x, float y)
    {
        this->x = x;
        this->y = y;
    }
    CVector2D(const CVector &v)
    {
        x = v.x;
        y = v.y;
    }

    void Normalise();
    // a unit-length copy (its one user: MobileMenu::Update). The original defines it in the class (Vector2D.h:27);
    // the body here follows its inlined copy, after operator* (unconfirmed how the original reached it)
    CVector2D Normal() const;
    float Magnitude() const { return CMaths::Sqrt(x * x + y * y); }
    float MagnitudeSqr() const { return x * x + y * y; }

    static CVector2D ConvertTo2D(const CVector &v) { return CVector2D(v.x, v.y); }

    CVector2D &operator=(const CVector2D &v)
    {
        x = v.x;
        y = v.y;
        return *this;
    }
    CVector2D &operator=(const CVector &v)
    {
        x = v.x;
        y = v.y;
        return *this;
    }
    CVector2D &operator+=(const CVector2D &v)
    {
        x += v.x;
        y += v.y;
        return *this;
    }
    CVector2D &operator-=(const CVector2D &);
    CVector2D &operator*=(float f)
    {
        x *= f;
        y *= f;
        return *this;
    }
    CVector2D &operator/=(float f)
    {
        float oof = 1.0f / f;
        x *= oof;
        y *= oof;
        return *this;
    }

    void Set(float withX, float withY)
    {
        x = withX;
        y = withY;
    }
};

// Defined after the class, as in the original (declared at Vector2D.h:25, its body from line 63); its copies record
// the local MagSqr and an inlined operator*= (CAdjustableHUD::Update)
inline void CVector2D::Normalise()
{
    float MagSqr = MagnitudeSqr();
    if (MagSqr > 0.0f)
        *this *= CMaths::RecipSqrt(MagSqr);
    else
        x = 1.0f;
}

inline float DotProduct(const CVector2D &v1, const CVector2D &v2)
{
    return v1.x * v2.x + v1.y * v2.y;
}

inline CVector2D operator-(const CVector2D &v)
{
    return CVector2D(-v.x, -v.y);
}
inline CVector2D operator+(const CVector2D &v1, const CVector2D &v2)
{
    return CVector2D(v1.x + v2.x, v1.y + v2.y);
}
inline CVector2D operator-(const CVector2D &v1, const CVector2D &v2)
{
    return CVector2D(v1.x - v2.x, v1.y - v2.y);
}
inline CVector2D operator*(float f, const CVector2D &v)
{
    return CVector2D(f * v.x, f * v.y);
}
inline CVector2D operator*(const CVector2D &v, float f)
{
    return f * v;
}
inline CVector2D CVector2D::Normal() const
{
    float MagSqr = MagnitudeSqr();
    return *this * CMaths::RecipSqrt(MagSqr);
}
inline CVector2D operator/(const CVector2D &v, float f)
{
    return v * (1.0f / f);
}
inline bool operator==(const CVector2D &v1, const CVector2D &v2)
{
    return v1.x == v2.x && v1.y == v2.y;
}
inline bool operator!=(const CVector2D &v1, const CVector2D &v2)
{
    return !(v1 == v2);
}
