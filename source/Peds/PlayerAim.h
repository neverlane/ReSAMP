#pragma once

#include "../Core/Maths/Vector.h"

// where a player looks and aims: ours is TheCamera, a remote player's comes with its aim packets
struct SPlayerAim
{
    CVector vecSource;
    CVector vecFront;
    CVector vecUp;
    int16 nMode;                  // CCam's
    int16 nWeaponMode;            // CCamera::PlayerWeaponMode's, set by the ped's tasks
    int32 nLookDirection;
    float fOrientation;            // CCamera's, the sticks are relative to it
    float fFOV;
    float fAspectRatio;

    SPlayerAim();
    static SPlayerAim FromCamera();

    bool IsMouse3rdPerson() const;
    bool Is1stPersonWeapon() const;
};
