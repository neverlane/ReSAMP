#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"

#define NUM_WINDMODIFIERS 16
#define WINDMODIFIER_REGISTER_RANGE 200.0f
#define WINDMODIFIER_HELI_HEIGHT_OFFSET 15.0f            // a helicopter's rotor wash is around a point this far under the rotor
#define WINDMODIFIER_HELI_HEIGHT_RANGE 40.0f
#define WINDMODIFIER_HELI_RANGE 50.0f
#define WINDMODIFIER_HELI_FULL_DIST 20.0f
#define WINDMODIFIER_HELI_FADE_DIST 30.0f            // WINDMODIFIER_HELI_RANGE - WINDMODIFIER_HELI_FULL_DIST
#define WINDMODIFIER_HELI_STRENGTH 0.2f
#define WINDMODIFIER_GUST_STRENGTH 0.15f

class CWindModifier
{
public:
    enum
    {
        EMPTY,
        HELI,
    };

    CVector Coors;
    int32 Type;
    float Multiplier;
};

class CWindModifiers
{
public:
    static int32 Number;
    static CWindModifier Array[NUM_WINDMODIFIERS];

    static void Update()
    {
        Number = 0;
    }
    static void RegisterOne(CVector Coors, int32 Type, float Multiplier);
    static bool FindWindModifier(CVector Coors, float* pX, float* pY);
};
