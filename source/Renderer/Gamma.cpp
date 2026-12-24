#include "Gamma.h"

CGamma GammaTable;

CGamma::CGamma() {}

CGamma::~CGamma() {}

// the ramp is librw's curve over the finished frame, which also takes in a window, where the original's
// ramp only did in fullscreen. the desktop's ramp is never touched. the gl device has no such pass, so there m_field0
// stays 0, the original's own state for a device that can't take a ramp
void CGamma::init()
{
#ifdef RW_VULKAN
    m_field0 = 1;
#else
    m_field0 = 0;
#endif
    m_field4 = 0.5f;
    m_field8 = -1000.0f;
}

void CGamma::setGamma(float fGamma, bool bApply)
{
    fGamma *= 0.7f;

    if (!m_field0)
        return;
    if (fGamma != m_field8)
        m_field8 = fGamma;
    else if (!bApply)
        return;

    // each channel's ramp entry i is ((i + 1) / 256) ^ (1 - gamma + 0.2)
#ifdef RW_VULKAN
    rw::vk::setGamma(1.0f - fGamma + 0.2f);
#endif
}
