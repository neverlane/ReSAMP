#include "FxUtils.h"

FxPrtMult_c::FxPrtMult_c()
{
    m_red = 1.0f;
    m_green = 1.0f;
    m_blue = 1.0f;
    m_alpha = 1.0f;
    m_size = 1.0f;
    m_rot = 1.0f;
    m_life = 1.0f;
}

FxPrtMult_c::FxPrtMult_c(float red, float green, float blue, float alpha, float size, float rot, float life)
{
    m_red = red;
    m_green = green;
    m_blue = blue;
    m_alpha = alpha;
    m_size = size;
    m_rot = rot;
    m_life = life;
}

void FxPrtMult_c::SetUp(float red, float green, float blue, float alpha, float size, float rot, float life)
{
    m_red = red;
    m_green = green;
    m_blue = blue;
    m_alpha = alpha;
    m_size = size;
    m_rot = rot;
    m_life = life;
}
