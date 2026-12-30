#include "ShotInfo.h"

#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Vector2D.h"
#include "../Core/Timer.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../World/Fire.h"
#include "../World/Scene/PointLights.h"
#include "../World/Scene/RtShadows.h"
#include "../World/World.h"
#include "Weapon.h"

static CShotInfo gaShotInfo[MAX_SHOTS];
float CShotInfo::ms_afRandTable[NUM_SHOT_RAND_VALUES];

// ray traced lights: a flamethrower's stream lights from the middle of its younger and of its older shots, at full
// brightness when either half has all the shots fired at 30 a second. the streams lit at once, their lights' range
// and colour
static const int32 RT_FLAME_STREAMS = 8;
static const float RT_FLAME_SHOTS_PER_MS = 30.0f / 1000.0f;
static const float RT_FLAME_LIGHT_RANGE = 6.0f;
static const float RT_FLAME_LIGHT_COLOUR[3] = {1.0f, 0.5f, 0.13f};

void CShotInfo::Initialise()
{
    int32 i;

    for (i = 0; i < MAX_SHOTS; i++)
    {
        gaShotInfo[i].m_bShotActive = false;
        gaShotInfo[i].m_bSprayPaintDone = false;
        gaShotInfo[i].m_eShotType = WEAPONTYPE_PISTOL;
        gaShotInfo[i].m_vecShotPosition = CVector(0.0f, 0.0f, 0.0f);
        gaShotInfo[i].m_vecShotVelocity = CVector(0.0f, 0.0f, 0.0f);
        gaShotInfo[i].m_fShotRadius = 1.0f;
        gaShotInfo[i].m_pEntShotOwner = NULL;
        gaShotInfo[i].m_fTimeExpires = 0;
    }

    float fRandValue = -0.05f;
    for (i = 0; i < NUM_SHOT_RAND_VALUES; i++)
    {
        ms_afRandTable[i] = fRandValue;
        fRandValue += 0.005f;
    }
}

bool CShotInfo::AddShot(CEntity* pEntShotOwner, eWeaponType eShotType, CVector vecInitialPosition, CVector vecTargetPosition)
{
    int32 i = 0;
    int32 nRandTableIndex;
    CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(eShotType, WEAPONSKILL_STD);

    // the limit first: read before it, the compiler takes the index as in range and leaves the limit out
    while (i < MAX_SHOTS && gaShotInfo[i].m_bShotActive)
    {
        i++;
    }

    if (i == MAX_SHOTS)
        return false;

    gaShotInfo[i].m_bShotActive = true;
    gaShotInfo[i].m_bSprayPaintDone = false;
    gaShotInfo[i].m_eShotType = eShotType;
    gaShotInfo[i].m_vecShotPosition = vecInitialPosition;

    gaShotInfo[i].m_vecShotVelocity = vecTargetPosition - vecInitialPosition;

    gaShotInfo[i].m_fShotRadius = pWeaponInfo->GetWeaponRadius();

    if (pWeaponInfo->GetWeaponSpread() != 0.0f)
    {
        nRandTableIndex = CGeneral::GetRandomNumber() % NUM_SHOT_RAND_VALUES;
        gaShotInfo[i].m_vecShotVelocity.x += ms_afRandTable[nRandTableIndex] * pWeaponInfo->GetWeaponSpread();
        nRandTableIndex = CGeneral::GetRandomNumber() % NUM_SHOT_RAND_VALUES;
        gaShotInfo[i].m_vecShotVelocity.y += ms_afRandTable[nRandTableIndex] * pWeaponInfo->GetWeaponSpread();
        nRandTableIndex = CGeneral::GetRandomNumber() % NUM_SHOT_RAND_VALUES;
        gaShotInfo[i].m_vecShotVelocity.z += ms_afRandTable[nRandTableIndex];
    }

    gaShotInfo[i].m_vecShotVelocity.Normalise();

    if (pWeaponInfo->GetWeaponFlags() & WEAPONINFO_RANDSPEED)
    {
        nRandTableIndex = CGeneral::GetRandomNumber() % NUM_SHOT_RAND_VALUES;
        gaShotInfo[i].m_vecShotVelocity *= pWeaponInfo->GetWeaponSpeed() + ms_afRandTable[nRandTableIndex];
    }
    else
        gaShotInfo[i].m_vecShotVelocity *= pWeaponInfo->GetWeaponSpeed();

    gaShotInfo[i].m_pEntShotOwner = pEntShotOwner;
    gaShotInfo[i].m_fTimeExpires = CTimer::GetTimeInMilliseconds() + (uint32)pWeaponInfo->GetWeaponLifeSpan();

    return true;
}

void CShotInfo::Update()
{
    CWeaponInfo* pWeaponInfo;
    CShotInfo* pShotInfo;
    int32 i, nNumNearbyPeds;

    for (i = 0; i < MAX_SHOTS; i++)
    {
        pShotInfo = &gaShotInfo[i];

        if (pShotInfo->m_pEntShotOwner && pShotInfo->m_pEntShotOwner->GetType() == ENTITY_TYPE_PED && !((CPed*)pShotInfo->m_pEntShotOwner)->IsPointerValid())
            pShotInfo->m_pEntShotOwner = NULL;

        if (!pShotInfo->m_bShotActive)
            continue;

        pWeaponInfo = CWeaponInfo::GetWeaponInfo(pShotInfo->m_eShotType, WEAPONSKILL_STD);
        int32 nFlags = pWeaponInfo->GetWeaponFlags();

        if (pShotInfo->m_fTimeExpires < CTimer::GetTimeInMilliseconds())
            pShotInfo->m_bShotActive = false;

        if (nFlags & WEAPONINFO_SLOWSDOWN)
            pShotInfo->m_vecShotVelocity *= CMaths::Pow(SHOT_SLOW_DOWN_RATE, CTimer::ms_fTimeStep);

        if (nFlags & WEAPONINFO_EXPANDS)
            pShotInfo->m_fShotRadius += CTimer::ms_fTimeStep * SHOT_EXPAND_RATE;

        pShotInfo->m_vecShotPosition += pShotInfo->m_vecShotVelocity * CTimer::ms_fTimeStep;

        if (pShotInfo->m_pEntShotOwner)
        {
            float fRadSqr;
            CPed* pThisPed;
            CVector vecPedPos;

            fRadSqr = pShotInfo->m_fShotRadius;
            if (fRadSqr < 1.0f)
                fRadSqr = 1.0f;

            nNumNearbyPeds = CEntityScanner::MAX_NUM_ENTITIES;
            CEntity** ppNearbyPeds = ((CPed*)pShotInfo->m_pEntShotOwner)->GetPedIntelligence()->GetNearbyPeds();

            while (nNumNearbyPeds > 0)
            {
                pThisPed = (CPed*)ppNearbyPeds[nNumNearbyPeds];
                nNumNearbyPeds--;

                if (!pThisPed || !pThisPed->IsPointerValid() || pThisPed->m_nPedFlags.bInVehicle)
                    continue;

                vecPedPos = pThisPed->GetPosition() - pShotInfo->m_vecShotPosition;

                if (!pThisPed->m_nPhysicalFlags.bNotDamagedByFlames && pThisPed->IsPedInControl() && vecPedPos.MagnitudeSqr() < fRadSqr)
                {
                    if (pShotInfo->m_eShotType == WEAPONTYPE_SPRAYCAN || pShotInfo->m_eShotType == WEAPONTYPE_EXTINGUISHER)
                    {
                        if (!pShotInfo->m_bSprayPaintDone)
                        {
                            CVector2D vec2dPedDist = pShotInfo->m_pEntShotOwner->GetPosition() - pThisPed->GetPosition();
                            int32 dir = pThisPed->GetLocalDirection(vec2dPedDist);
                            CWeapon::GenerateDamageEvent(pThisPed, pShotInfo->m_pEntShotOwner, pShotInfo->m_eShotType, pWeaponInfo->m_nDamage, PED_SPHERE_CHEST, dir);
                            pShotInfo->m_bSprayPaintDone = true;
                        }
                    }
                    else
                        gFireManager.StartFire(pThisPed, pShotInfo->m_pEntShotOwner, FIRE_DEFAULT_SIZE, 1, FIRE_ENTITY_BURN_TIME, FIRE_DEFAULT_GENERATIONS);
                }
            }
        }

        // spray paint used to only mark tags, keep it out of the fire branch
        if (pShotInfo->m_eShotType == WEAPONTYPE_SPRAYCAN)
        {
        }
        else if (pShotInfo->m_eShotType == WEAPONTYPE_EXTINGUISHER)
        {
            // a shot puts out what a 30 fps frame's shot does, as there are 30 shots a second
            if (!pShotInfo->m_bSprayPaintDone && gFireManager.ExtinguishPointWithWater(pShotInfo->m_vecShotPosition, pShotInfo->m_fShotRadius,
                                                                                       2.0f * CMaths::Max(1.0f, TIMER_STEP_AT_30FPS / CTimer::GetTimeStep())))
                pShotInfo->m_bSprayPaintDone = true;
        }
        else
        {
            // every 4th 30 Hz tick, so cars catch fire as at 30 fps
            if ((CTimer::m_FrameCounter30 + i) / 4 != (CTimer::m_FrameCounter30 - CTimer::GetTicks30() + i) / 4)
                CWorld::SetCarsOnFire(pShotInfo->m_vecShotPosition.x, pShotInfo->m_vecShotPosition.y, pShotInfo->m_vecShotPosition.z, 4.0f, pShotInfo->m_pEntShotOwner);
            CWorld::SetWorldOnFire(pShotInfo->m_vecShotPosition.x, pShotInfo->m_vecShotPosition.y, pShotInfo->m_vecShotPosition.z, 0.1f, pShotInfo->m_pEntShotOwner);
        }
    }

    // ray traced lights: two lights along each flamethrower's stream, not one per shot
    if (AreRtLightsEnabled())
    {
        struct FlameStream
        {
            CEntity* pOwner;
            CVector aSum[2];
            int32 anShots[2];
        };
        FlameStream aStreams[RT_FLAME_STREAMS];
        int32 nStreams = 0;
        float fLifeSpan = CWeaponInfo::GetWeaponInfo(WEAPONTYPE_FLAMETHROWER, WEAPONSKILL_STD)->GetWeaponLifeSpan();
        for (i = 0; i < MAX_SHOTS; i++)
        {
            pShotInfo = &gaShotInfo[i];
            if (!pShotInfo->m_bShotActive || pShotInfo->m_eShotType != WEAPONTYPE_FLAMETHROWER)
                continue;
            int32 s = 0;
            while (s < nStreams && aStreams[s].pOwner != pShotInfo->m_pEntShotOwner)
                s++;
            if (s == nStreams)
            {
                if (nStreams == RT_FLAME_STREAMS)
                    continue;
                aStreams[s].pOwner = pShotInfo->m_pEntShotOwner;
                aStreams[s].aSum[0] = aStreams[s].aSum[1] = CVector(0.0f, 0.0f, 0.0f);
                aStreams[s].anShots[0] = aStreams[s].anShots[1] = 0;
                nStreams++;
            }
            int32 nHalf = (float)(int32)(pShotInfo->m_fTimeExpires - CTimer::GetTimeInMilliseconds()) > fLifeSpan * 0.5f ? 0 : 1;
            aStreams[s].aSum[nHalf] += pShotInfo->m_vecShotPosition;
            aStreams[s].anShots[nHalf]++;
        }
        float fFullShots = CMaths::Max(1.0f, fLifeSpan * 0.5f * RT_FLAME_SHOTS_PER_MS);
        for (int32 s = 0; s < nStreams; s++)
        {
            for (int32 nHalf = 0; nHalf < 2; nHalf++)
            {
                int32 nShots = aStreams[s].anShots[nHalf];
                if (nShots == 0)
                    continue;
                CVector vecLight = aStreams[s].aSum[nHalf] / (float)nShots;
                float fBrightness = CMaths::Min(1.0f, nShots / fFullShots) * RtShadowsFlicker((uint32)(uintptr_t)aStreams[s].pOwner + nHalf);
                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, vecLight, CVector(0.0f, 0.0f, 0.0f), RT_FLAME_LIGHT_RANGE, RT_FLAME_LIGHT_COLOUR[0] * fBrightness,
                                       RT_FLAME_LIGHT_COLOUR[1] * fBrightness, RT_FLAME_LIGHT_COLOUR[2] * fBrightness, CPointLights::FOGEFF_OFF, true, NULL);
            }
        }
    }
}

bool CShotInfo::GetPositionOfPossibleFlame(uint8 ShotIndex, CVector& vecFlamePosition)
{
    vecFlamePosition = CVector(0.0f, 0.0f, 0.0f);

    if (gaShotInfo[ShotIndex].m_bShotActive)
    {
        if (gaShotInfo[ShotIndex].m_eShotType == WEAPONTYPE_FLAMETHROWER)
        {
            vecFlamePosition = gaShotInfo[ShotIndex].m_vecShotPosition;
            return true;
        }
    }

    return false;
}
