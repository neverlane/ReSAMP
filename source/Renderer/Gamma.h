#pragma once

#include "../Core/_types.h"

class CGamma
{
public:
    float m_fInitialGamma;
    float m_fCurrentGamma;            // the last gamma set
    CGamma();
    ~CGamma();
    void init();
    void setGamma(float fGamma, bool bApply);
};
extern CGamma GammaTable;
