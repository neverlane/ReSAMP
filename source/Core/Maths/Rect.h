#pragma once

#include "Vector2D.h"

// an empty CRect's sides (Init): beyond any point, so the first one Add takes sets them
#define RECT_EMPTY_EXTENT 1000000.0f

class CRect
{
public:
    float left;
    float top;
    float right;
    float bottom;

    bool IsInvalid() const
    {
        return left > right || bottom > top;
    }

    CRect()
    {
        Init();
    }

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

    // empty: any point grows it
    void Init()
    {
        left = RECT_EMPTY_EXTENT;
        bottom = RECT_EMPTY_EXTENT;
        right = -RECT_EMPTY_EXTENT;
        top = -RECT_EMPTY_EXTENT;
    }

    CRect& Add(float x, float y)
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

    CRect& operator+=(const CRect& r)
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

    bool IsInside(const CVector2D& v) const
    {
        if (v.x < left || v.x > right || v.y < bottom || v.y > top)
            return false;
        return true;
    }

    bool DoesIntersect(const CVector2D& v, float radius) const
    {
        if (v.x < left - radius || v.x > right + radius || v.y < bottom - radius || v.y > top + radius)
            return false;
        return true;
    }

    bool DoesIntersect(const CRect& r) const
    {
        if (left > r.right || right < r.left || bottom > r.top || top < r.bottom)
            return false;
        return true;
    }

    void GetCentre(float& x, float& y) const
    {
        x = (left + right) * 0.5f;
        y = (top + bottom) * 0.5f;
    }
};

inline bool operator==(const CRect& r1, const CRect& r2)
{
    return r1.left == r2.left && r1.bottom == r2.bottom && r1.right == r2.right && r1.top == r2.top;
}
inline bool operator!=(const CRect& r1, const CRect& r2)
{
    return !(r1 == r2);
}
