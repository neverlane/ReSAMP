#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

class CColLine
{
public:
    CVector m_vecStart;
    uint32 m_pad;
    CVector m_vecEnd;
    uint32 m_pad2;

    CColLine() {}
    CColLine(const CVector& vecStart, const CVector& vecEnd);
    void Set(const CVector& vecStart, const CVector& vecEnd);
};
