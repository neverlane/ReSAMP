#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"
#include "WeaponInfo.h"

class CEntity;

// gaShotInfo's shots at once (the area-effect weapons': flamethrower, spray can, extinguisher), and ms_afRandTable's
// spread values
#define MAX_SHOTS 100
#define NUM_SHOT_RAND_VALUES 20
// a shot's velocity's factor per time step (WEAPONINFO_SLOWSDOWN), and its radius's growth per time step
// (WEAPONINFO_EXPANDS)
#define SHOT_SLOW_DOWN_RATE 0.96f
#define SHOT_EXPAND_RATE 0.075f

class CShotInfo
{
private:
    eWeaponType m_eShotType;
    CVector m_vecShotPosition;
    CVector m_vecShotVelocity;
    float m_fShotRadius;
    CEntity* m_pEntShotOwner;
    uint32 m_fTimeExpires;
    bool m_bShotActive;
    bool m_bSprayPaintDone;
    static float ms_afRandTable[NUM_SHOT_RAND_VALUES];

public:
    static void Initialise();
    static bool AddShot(CEntity* pEntShotOwner, eWeaponType eShotType, CVector vecInitialPosition, CVector vecTargetPosition);
    static void Update();
    static bool GetPositionOfPossibleFlame(uint8 ShotIndex, CVector& vecFlamePosition);
};
