#pragma once

class CVector;

// 3d text label renderer used by the label pool, chat bubbles and debug labels
class CLabel
{
public:
    // testLOS hides the label behind walls like samp's 5th argument
    void Draw(const CVector* position, const char* text, uint32 color, bool shadow, bool testLOS);
};

extern CLabel* pLabel;
