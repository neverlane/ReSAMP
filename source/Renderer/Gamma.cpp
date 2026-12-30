#include "Gamma.h"

CGamma GammaTable;

CGamma::CGamma() {}

CGamma::~CGamma() {}

// the ramp is librw's curve over the finished frame, which also takes in a window, where the original's
// ramp only did in fullscreen. the desktop's ramp is never touched
void CGamma::init()
{
    m_fInitialGamma = 0.5f;
    m_fCurrentGamma = -1000.0f;
}

void CGamma::setGamma(float fGamma, bool bApply)
{
    fGamma *= 0.7f;

    if (fGamma != m_fCurrentGamma)
        m_fCurrentGamma = fGamma;
    else if (!bApply)
        return;

    // each channel's ramp entry i is ((i + 1) / 256) ^ (1 - gamma + 0.2)
    rw::vk::setGamma(1.0f - fGamma + 0.2f);
}
