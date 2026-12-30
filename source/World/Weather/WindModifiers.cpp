#include "WindModifiers.h"

#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../Camera/Camera.h"

int32 CWindModifiers::Number;
CWindModifier CWindModifiers::Array[NUM_WINDMODIFIERS];

void CWindModifiers::RegisterOne(CVector Coors, int32 Type, float Multiplier)
{
    if (Number < NUM_WINDMODIFIERS)
    {
        // only those near the camera matter
        if ((Coors - TheCamera.GetPosition()).Magnitude() < WINDMODIFIER_REGISTER_RANGE)
        {
            Array[Number].Coors = Coors;
            Array[Number].Type = Type;
            Array[Number].Multiplier = Multiplier;

            Number++;
        }
    }
}

bool CWindModifiers::FindWindModifier(CVector Coors, float* pX, float* pY)
{
    int32 C;
    CVector Diff;
    float HeightDist, Dist, HeightFactor, Factor, Mult;
    float dX = 0.0f, dY = 0.0f;
    bool bSomeThingThere = false;

    for (C = 0; C < Number; C++)
    {
        switch (Array[C].Type)
        {
            case CWindModifier::HELI:
                HeightDist = ABS(Coors.z + WINDMODIFIER_HELI_HEIGHT_OFFSET - Array[C].Coors.z);

                if (HeightDist < WINDMODIFIER_HELI_HEIGHT_RANGE)
                {
                    HeightFactor = 1.0f - HeightDist / WINDMODIFIER_HELI_HEIGHT_RANGE;

                    Diff = Coors - Array[C].Coors;
                    Dist = Diff.Magnitude();

                    if (Dist < WINDMODIFIER_HELI_RANGE)
                    {
                        if (Dist < WINDMODIFIER_HELI_FULL_DIST)
                        {
                            Factor = 1.0f;
                        }
                        else
                        {
                            Factor = 1.0f - (Dist - WINDMODIFIER_HELI_FULL_DIST) / WINDMODIFIER_HELI_FADE_DIST;
                        }

                        Factor *= Array[C].Multiplier;

                        Factor *= WINDMODIFIER_HELI_STRENGTH * HeightFactor;

                        // pushed away from the source (the last one in range wins)
                        dX = Diff.x * Factor / Dist;
                        dY = Diff.y * Factor / Dist;

                        bSomeThingThere = true;
                    }
                }
                break;
        }
    }

    if (bSomeThingThere)
    {
        // gusts by time, each place with its own: a random strength every frame only shook them
        const float fTime = (CTimer::GetTimeInMilliseconds() & 0xFFFFF) * 0.001f;
        const float fPhase = Coors.x * 0.13f + Coors.y * 0.17f;
        Mult = 1.0f + WINDMODIFIER_GUST_STRENGTH * (CMaths::Sin(fTime * 7.0f + fPhase) + 0.6f * CMaths::Sin(fTime * 16.0f + fPhase * 1.7f));
        dX *= Mult;
        dY *= Mult;

        *pX += dX;
        *pY += dY;

        return true;
    }

    return false;
}
