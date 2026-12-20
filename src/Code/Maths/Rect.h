#pragma once

#include "Maths.h"

#include "Vector2D.h"

class CRect
{
public:
    float left;
    float top;
    float right;
    float bottom;

    CRect() { Init(); }
    CRect(float leftArg, float bottomArg, float rightArg, float topArg)
    {
        left = leftArg;
        bottom = bottomArg;
        right = rightArg;
        top = topArg;
    }
    CRect(const CVector2D pos, float size)
    {
        left = pos.x - size;
        bottom = pos.y - size;
        right = pos.x + size;
        top = pos.y + size;
    }
    CRect(const CVector2D, float, float);

    // empty: any point grows it
    void Init()
    {
        left = 1000000.0f;
        bottom = 1000000.0f;
        right = -1000000.0f;
        top = -1000000.0f;
    }
    CRect &Add(float x, float y)
    {
        if (x < left)
            left = x;
        if (x > right)
            right = x;
        if (y < bottom)
            bottom = y;
        if (y > top)
            top = y;
        return *this;
    }
    CRect &operator+=(const CVector2D &);
    CRect &operator+=(const CRect &r)
    {
        if (r.left < left)
            left = r.left;
        if (r.right > right)
            right = r.right;
        if (r.bottom < bottom)
            bottom = r.bottom;
        if (r.top > top)
            top = r.top;
        return *this;
    }

    void Grow(float x, float y)
    {
        left -= x;
        right += x;
        bottom -= y;
        top += y;
    }
    // an if and two returns, not one boolean expression: the shape decides how its users' else-if chains fold
    // (CWidgetRegionSteeringSelection::OnInitialTouch, CWidget::CoordsAreInsideWidget). The outside test: the original's
    // rect.h:136 has the bounds' loads at columns 11, 25, 40 and 56 and the || at 16, 31 and 47, which is
    // `\tif(v.x < left || v.x > right || v.y < bottom || v.y > top)` (#275)
    bool IsInside(const CVector2D &v) const
    {
        if (v.x < left || v.x > right || v.y < bottom || v.y > top)
            return false;
        return true;
    }
    bool IsInside(const CRect &) const;

    bool DoesIntersect(const CVector2D &v, float radius) const
    {
        return v.x >= left - radius && v.x <= right + radius && v.y >= bottom - radius && v.y <= top + radius;
    }
    bool DoesIntersect(const CVector2D &, float, float) const;
    // the body is from its inlined copies (CQuadTreeNode::InSector)
    bool DoesIntersect(const CRect &r) const
    {
        // one line in the original (Rect.h:169): the columns show the negated tests joined by ||
        if (left > r.right || right < r.left || bottom > r.top || top < r.bottom)
            return false;
        return true;
    }

    void GetCentre(float &x, float &y) const
    {
        x = (left + right) * 0.5f;
        y = (top + bottom) * 0.5f;
    }
    CVector2D GetCenter() const { return CVector2D((left + right) * 0.5f, (top + bottom) * 0.5f); }
    bool IsInvalid() const { return left > right || bottom > top; }

    float Width() { return fabsf(right - left); }
    float Height() { return fabsf(top - bottom); }
};

inline bool operator==(const CRect &r1, const CRect &r2)
{
    return r1.left == r2.left && r1.bottom == r2.bottom && r1.right == r2.right && r1.top == r2.top;
}
inline bool operator!=(const CRect &r1, const CRect &r2)
{
    return !(r1 == r2);
}
