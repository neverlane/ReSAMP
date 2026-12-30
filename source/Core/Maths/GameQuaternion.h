#pragma once

// quaternion with sa-mp's conventions (GameQuaternion*): w first, conjugate of the rw one, w >= 0

class CMatrix;

class CGameQuaternion
{
public:
    float w, x, y, z;

    void Set(const CMatrix& mat);
    void Get(CMatrix* mat) const;
    void Normalise();
    void Slerp(const CGameQuaternion& a, const CGameQuaternion& b, float t);            // t = 0 gives a, t = 1 gives b
};
