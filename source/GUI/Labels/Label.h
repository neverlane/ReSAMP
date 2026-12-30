#pragma once

class CVector;

class CLabel
{
public:
    // testLOS hides the label behind walls like samp's 5th argument
    void Draw(const CVector* position, const char* text, uint32 color, bool shadow, bool testLOS);
    // the frame's bubbles and labels: stored before anything is drawn (GuiBeforeRender), a copy with its line of sight
    // tested, and drawn together
    void ClearStored();
    void Store(const CVector& position, const char* text, uint32 color, bool shadow, bool testLOS);
    void DrawStored();
};

extern CLabel* pLabel;
