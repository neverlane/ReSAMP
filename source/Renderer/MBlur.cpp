#include "MBlur.h"

#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"

float CMBlur::Drunkness;

// value is clamped to [0, 1]
void CMBlur::SetDrunkBlur(float value)
{
    value = MIN(value, 1.0f);
    value = MAX(value, 0.0f);

    Drunkness = value;
}

void CMBlur::ClearDrunkBlur()
{
    CTimer::SetTimeScale(1.0f);
    Drunkness = 0.0f;
}
