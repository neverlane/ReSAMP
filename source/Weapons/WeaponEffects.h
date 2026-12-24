#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

// gCrossHair's crosshairs, one per player, and how long (milliseconds) ClearCrossHair leaves one showing
#define NUM_CROSSHAIRS 2
#define CROSSHAIR_CLEAR_TIME 400

// CWeaponEffects::m_type, the crosshair's kind (on foot, or a
// flying vehicle's lock-on)
enum
{
    TARGET_STANDARD,
    TARGET_FLIGHT,
};

class CWeaponEffects
{
public:
    bool m_bRender;
    uint32 clearTargetTimer;
    CVector m_vecTargetPos;
    uint8 m_red;
    uint8 m_green;
    uint8 m_blue;
    uint8 m_alpha;
    float m_fScale;
    float m_fRotate;
    float m_fRadius;
    float m_bLockedOn;
    uint8 m_type;
    CWeaponEffects();
    ~CWeaponEffects();
    static void Init();
    static void Shutdown();
    static bool IsLockedOn(int32 Index);
    static void MarkTarget(int32 Index, CVector vecTargetPos, uint8 red, uint8 green, uint8 blue, uint8 alpha, float fScale, uint8 type);
    static void ClearCrossHair(int32 Index);
    static void ClearCrossHairs();
    static void ClearCrossHairImmediately(int32 Index);
    static void Render();
};

extern CWeaponEffects gCrossHair[NUM_CROSSHAIRS];
