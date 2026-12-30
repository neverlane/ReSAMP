#include "Explosion.h"

#include "../Audio/Entities/AEExplosionAudioEntity.h"
#include "../Audio/GameAudioEvents.h"
#include "../Collision/ColPoint.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Threading/JobManager.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Color.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Camera/Camera.h"
#include "../World/Entity/Entity.h"
#include "../World/Fire.h"
#include "../World/Scene/Effects/FxManager.h"
#include "../World/Scene/Effects/FxSystem.h"
#include "../World/Scene/PointLights.h"
#include "../World/Scene/RtShadows.h"
#include "../World/Scene/Shadows.h"
#include "../World/Water/WaterLevel.h"
#include "../World/World.h"

CAEExplosionAudioEntity CExplosion::m_ExplosionAudioEntity;
static CExplosion gaExplosion[MAX_EXPLOSIONS];

// ray traced lights: after the first flash the fireball's light, its colour, how much further than asked it reaches,
// dying down over this many ms
static const float RT_FIREBALL_COLOUR[3] = {2.13f, 1.07f, 0.37f};
static const float RT_FIREBALL_RANGE_SCALE = 1.4f;
static const float RT_FIREBALL_TIME = 1500.0f;

// ray traced lights: the first flash, then the fireball's light dying down, flickering smoothly
static void AddRtExplosionLight(CExplosion* pExplosion, const CVector& vecPos, float fRange, bool bBig)
{
    // its first update since it went off
    if (pExplosion->m_cExplosionActive == 1)
        RtShadowsAddExplosionFlash(vecPos, bBig);
    float fLeft = 1.0f - pExplosion->m_fuelTime / RT_FIREBALL_TIME;
    if (fLeft <= 0.0f)
        return;
    float fBrightness = fLeft * fLeft * RtShadowsFlicker((uint32)(pExplosion - gaExplosion));
    CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, vecPos, CVector(0.0f, 0.0f, 0.0f), fRange * RT_FIREBALL_RANGE_SCALE, RT_FIREBALL_COLOUR[0] * fBrightness,
                           RT_FIREBALL_COLOUR[1] * fBrightness, RT_FIREBALL_COLOUR[2] * fBrightness, CPointLights::FOGEFF_OFF, true, NULL);
}

void CExplosion::Initialise()
{
    ClearAllExplosions();
}

void CExplosion::ClearAllExplosions()
{
    for (int32 i = 0; i < MAX_EXPLOSIONS; i++)
    {
        gaExplosion[i].m_eExplosionType = EXP_TYPE_GRENADE;
        gaExplosion[i].m_vecExplosionPosition = CVector(0.0f, 0.0f, 0.0f);
        gaExplosion[i].m_fExplosionRadius = 1.0f;
        gaExplosion[i].m_fExplosionForce = 0.0f;
        gaExplosion[i].m_fExplosionPropagationRate = 0.0f;
        gaExplosion[i].m_pEntExplosionOwner = NULL;
        gaExplosion[i].m_pExplodingEntity = NULL;
        gaExplosion[i].m_TimeExpires = 0.0f;
        gaExplosion[i].m_cExplosionActive = false;
        gaExplosion[i].m_bMakeSound = true;
        gaExplosion[i].m_fuelTime = 0;

        for (int32 j = 0; j < NUM_EXPLOSION_FUEL_JETS; j++)
        {
            gaExplosion[j].m_fuelDir[j].x = 0.0f;
            gaExplosion[j].m_fuelDir[j].y = 0.0f;
            gaExplosion[j].m_fuelDir[j].z = 0.0f;
            gaExplosion[j].m_fuelOffsetDist[j] = 0.0f;
            gaExplosion[j].m_fuelSpeed[j] = 0.0f;
        }
    }
}

bool CExplosion::TestForExplosionInArea(int32 TestExplosionType, float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ)
{
    for (int32 i = 0; i < MAX_EXPLOSIONS; i++)
    {
        if (gaExplosion[i].m_cExplosionActive)
        {
            if (gaExplosion[i].m_eExplosionType == TestExplosionType || TestExplosionType == -1)
            {
                if (gaExplosion[i].m_vecExplosionPosition.x >= MinX && gaExplosion[i].m_vecExplosionPosition.x <= MaxX)
                {
                    if (gaExplosion[i].m_vecExplosionPosition.y >= MinY && gaExplosion[i].m_vecExplosionPosition.y <= MaxY)
                    {
                        if (gaExplosion[i].m_vecExplosionPosition.z >= MinZ && gaExplosion[i].m_vecExplosionPosition.z <= MaxZ)
                            return true;
                    }
                }
            }
        }
    }
    return false;
}

void CExplosion::RemoveAllExplosionsInArea(CVector Centre, float Radius)
{
    int32 i;
    float DistSqr;

    for (i = 0; i < MAX_EXPLOSIONS; i++)
    {
        if (gaExplosion[i].m_cExplosionActive)
        {
            DistSqr = (Centre.x - gaExplosion[i].m_vecExplosionPosition.x) * (Centre.x - gaExplosion[i].m_vecExplosionPosition.x) +
                      (Centre.y - gaExplosion[i].m_vecExplosionPosition.y) * (Centre.y - gaExplosion[i].m_vecExplosionPosition.y) +
                      (Centre.z - gaExplosion[i].m_vecExplosionPosition.z) * (Centre.z - gaExplosion[i].m_vecExplosionPosition.z);

            if (DistSqr < Radius * Radius)
                gaExplosion[i].m_cExplosionActive = false;
        }
    }
}

void CExplosion::Update()
{
    for (int32 I = 0; I < MAX_EXPLOSIONS; I++)
    {
        CExplosion* pExplosion = &gaExplosion[I];

        if (!pExplosion->m_cExplosionActive)
            continue;

        if (pExplosion->m_ActivationTime)
        {
            if (CTimer::GetTimeInMilliseconds() > pExplosion->m_ActivationTime)
            {
                pExplosion->m_ActivationTime = 0;
                if (pExplosion->m_fExplosionForce != 0.0f)
                    CWorld::TriggerExplosion(pExplosion->m_vecExplosionPosition, pExplosion->m_fExplosionRadius, pExplosion->m_fExplosionForce, pExplosion->m_pExplodingEntity,
                                             pExplosion->m_pEntExplosionOwner,
                                             pExplosion->m_eExplosionType == EXP_TYPE_ROCKET || pExplosion->m_eExplosionType == EXP_TYPE_CAR_QUICK ||
                                                 pExplosion->m_eExplosionType == EXP_TYPE_MINE || pExplosion->m_eExplosionType == EXP_TYPE_OBJECT ||
                                                 pExplosion->m_eExplosionType == EXP_TYPE_TANK_GRENADE,
                                             pExplosion->m_DamagePercentage);
            }
            continue;
        }

        float fRad = pExplosion->m_fExplosionPropagationRate * CTimer::GetTimeStep();
        pExplosion->m_fExplosionRadius += fRad;
        CVector Temp = pExplosion->m_vecExplosionPosition;
        int32 nTimeLeft = pExplosion->m_TimeExpires - CTimer::GetTimeInMilliseconds();

        switch (pExplosion->m_eExplosionType)
        {
            case EXP_TYPE_CAR:
            case EXP_TYPE_CAR_QUICK:
            case EXP_TYPE_BOAT:
                // rolled once per 30 Hz tick, to start fires at any frame rate as at 30 fps
                for (uint32 tick = 0; tick < CTimer::GetTicks30(); tick++)
                {
                    if (pExplosion->m_pExplodingEntity && (CGeneral::GetRandomNumber() & 31) == 0)
                    {
                        CVector RandomOffset(CGeneral::GetRandomNumberInRange(-0.5f, 0.5f), CGeneral::GetRandomNumberInRange(-0.5f, 0.5f), 0.0f);
                        RandomOffset.Normalise();
                        RandomOffset *= CGeneral::GetRandomNumberInRange(1.0f, 2.0f);
                        RandomOffset += pExplosion->m_pExplodingEntity->GetPosition();
                        RandomOffset.z += 2.0f;
                        CCreepingFire::TryToStartFireAtCoors(RandomOffset, 0, true, false, FIRE_SPREAD_MAX_DOWN_DIST);
                    }
                }
                if (AreRtLightsEnabled())
                    AddRtExplosionLight(pExplosion, Temp, 15.0f, true);
                // 30 Hz ticks, to flicker at any frame rate as at 30 fps
                else if (CTimer::m_FrameCounter30 & 1)
                    CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Temp, CVector(0.0f, 0.0f, 0.0f), 15.0f, 1.0f, 0.7f, 0.5f, CPointLights::FOGEFF_OFF, true, NULL);
                break;
            case EXP_TYPE_GRENADE:
            case EXP_TYPE_ROCKET:
            case EXP_TYPE_ROCKET_WEAK:
            case EXP_TYPE_HELI:
            case EXP_TYPE_MINE:
            case EXP_TYPE_OBJECT:
                if (AreRtLightsEnabled())
                    AddRtExplosionLight(pExplosion, Temp, 20.0f, pExplosion->m_eExplosionType != EXP_TYPE_GRENADE);
                // 30 Hz ticks, to flicker at any frame rate as at 30 fps
                else if (CTimer::m_FrameCounter30 & 1)
                    CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Temp, CVector(0.0f, 0.0f, 0.0f), 20.0f, 1.0f, 1.0f, 0.5f, CPointLights::FOGEFF_OFF, true, NULL);
                // rolled once per 30 Hz tick, for the heli's blasts at any frame rate as at 30 fps
                for (uint32 tick = 0; tick < CTimer::GetTicks30(); tick++)
                {
                    if (pExplosion->m_eExplosionType == EXP_TYPE_HELI && CGeneral::GetRandomNumberInRange(0, 100) < 5 && pExplosion->m_pExplodingEntity)
                        AddExplosion(pExplosion->m_pExplodingEntity, pExplosion->m_pEntExplosionOwner, EXP_TYPE_ROCKET, pExplosion->m_pExplodingEntity->GetPosition(), 0, true,
                                     -1.0f, false);
                }
                break;
            // ray traced lights: these light round them too, from the tank's shell's down to a small one
            case EXP_TYPE_TANK_GRENADE:
            case EXP_TYPE_SMALL:
            case EXP_TYPE_TINY:
                if (AreRtLightsEnabled() && pExplosion->m_eExplosionType != EXP_TYPE_TINY)
                    AddRtExplosionLight(pExplosion, Temp, pExplosion->m_eExplosionType == EXP_TYPE_TANK_GRENADE ? 20.0f : 8.0f,
                                        pExplosion->m_eExplosionType == EXP_TYPE_TANK_GRENADE);
                else if (AreRtLightsEnabled())
                    CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Temp, CVector(0.0f, 0.0f, 0.0f), 4.0f, RT_FIREBALL_COLOUR[0] * 0.5f, RT_FIREBALL_COLOUR[1] * 0.5f,
                                           RT_FIREBALL_COLOUR[2] * 0.5f, CPointLights::FOGEFF_OFF, true, NULL);
                break;
            case EXP_TYPE_MOLOTOV:
            {
                const CVector center;
                CVector pos = pExplosion->m_vecExplosionPosition;
                CWorld::SetPedsOnFire(pos.x, pos.y, pos.z, 6.0f, pExplosion->m_pEntExplosionOwner);
                CWorld::SetCarsOnFire(pos.x, pos.y, pos.z, 6.0f, pExplosion->m_pEntExplosionOwner);
                CWorld::SetWorldOnFire(pos.x, pos.y, pos.z, 0.1f, pExplosion->m_pEntExplosionOwner);
                break;
            }
            default:
                break;
        }

        // the count stops at 255 where it wrapped to 0 and ended the explosion early above 60 fps; the
        // explosion ends on its time
        if (nTimeLeft > 0)
        {
            if (pExplosion->m_cExplosionActive < 255)
                pExplosion->m_cExplosionActive++;
        }
        else
            pExplosion->m_cExplosionActive = 0;

        pExplosion->m_fuelTime += CTimer::GetTimeElapsedInMilliseconds();

        // vehicle explosions throw up to three jets of burning fuel for their first 200 ms (AddExplosion picks them)
        if ((pExplosion->m_eExplosionType == EXP_TYPE_CAR || pExplosion->m_eExplosionType == EXP_TYPE_CAR_QUICK || pExplosion->m_eExplosionType == EXP_TYPE_BOAT ||
             pExplosion->m_eExplosionType == EXP_TYPE_HELI) &&
            pExplosion->m_fuelTime <= 200 && CTimer::GetTicks30())            // jets once per 30 Hz tick, at any frame rate as at 30 fps
        {
            for (int32 i = 0; i < NUM_EXPLOSION_FUEL_JETS; i++)
            {
                if (pExplosion->m_fuelOffsetDist[i] > 0.0f)
                {
                    float fuelDist = pExplosion->m_fuelOffsetDist[i] + pExplosion->m_fuelSpeed[i] * (pExplosion->m_fuelTime * 0.001f);
                    CVector pos = pExplosion->m_vecExplosionPosition;
                    pos += pExplosion->m_fuelDir[i] * fuelDist;
                    FxSystem_c* pFxSys = g_fxMan.CreateFxSystem("explosion_fuel_car", &pos, NULL, false);
                    if (pFxSys)
                        pFxSys->PlayAndKill();
                }
            }
        }
    }
}

bool CExplosion::AddExplosion(CEntity* pExplodingEntity, CEntity* pEntExplosionOwner, eExplosionType ExplosionType, CVector vecExplosionPosition, uint32 ActivationDelay,
                              bool bMakeSound, float fCamShake, bool noDamage)
{
    ASSERT_NOT_IN_JOB();
    bool bExplosionFumbled = false;
    bool bFoundGround;
    float WaterZ;

    int32 I = 0;
    while (I < MAX_EXPLOSIONS && gaExplosion[I].m_cExplosionActive)
    {
        I++;
    }

    if (I == MAX_EXPLOSIONS)
        return false;

    CExplosion* pExplosion = &gaExplosion[I];

    pExplosion->m_eExplosionType = ExplosionType;
    pExplosion->m_vecExplosionPosition = vecExplosionPosition;
    pExplosion->m_fExplosionRadius = 1.0f;
    pExplosion->m_fExplosionForce = 0.0f;
    pExplosion->m_DamagePercentage = 1.0f;

    CLEAR_REFERENCE(pExplosion->m_pEntExplosionOwner);
    pExplosion->m_pEntExplosionOwner = pEntExplosionOwner;
    if (pEntExplosionOwner)
        REGISTER_REFERENCE(pEntExplosionOwner, &pExplosion->m_pEntExplosionOwner);

    CLEAR_REFERENCE(pExplosion->m_pExplodingEntity);
    pExplosion->m_pExplodingEntity = pExplodingEntity;
    if (pExplodingEntity)
        REGISTER_REFERENCE(pExplodingEntity, &pExplosion->m_pExplodingEntity);

    pExplosion->m_cExplosionActive = 1;

    pExplosion->m_bMakeSound = bMakeSound;

    pExplosion->m_fuelTime = 0;
    for (int32 i = 0; i < NUM_EXPLOSION_FUEL_JETS; i++)
    {
        if (i == 0 || CGeneral::GetRandomTrueFalse())
        {
            pExplosion->m_fuelDir[i].x = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
            pExplosion->m_fuelDir[i].y = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
            pExplosion->m_fuelDir[i].z = CGeneral::GetRandomNumberInRange(0.2f, 1.0f);
            pExplosion->m_fuelOffsetDist[i] = CGeneral::GetRandomNumberInRange(0.5f, 2.0f);
            pExplosion->m_fuelSpeed[i] = CGeneral::GetRandomNumberInRange(20.0f, 30.0f);
        }
        else
            pExplosion->m_fuelOffsetDist[i] = 0.0f;
    }

    if (ActivationDelay)
        pExplosion->m_ActivationTime = CTimer::GetTimeInMilliseconds() + ActivationDelay;
    else
        pExplosion->m_ActivationTime = 0;

    switch (ExplosionType)
    {
        case EXP_TYPE_GRENADE:
        {
            if (noDamage)
            {
                pExplosion->m_fExplosionRadius = 0.0f;
                pExplosion->m_fExplosionForce = 0.0f;
            }
            else
            {
                pExplosion->m_fExplosionRadius = EXPLOSION_GRENADE_RADIUS;
                pExplosion->m_fExplosionForce = EXPLOSION_GRENADE_FORCE;
            }
            pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME;
            pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

            FxSystem_c* fxSysPtr = NULL;
            if (pExplodingEntity)
            {
                rw::Matrix* pParentMat = pExplodingEntity->GetRwMatrix();
                if (pParentMat)
                {
                    CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                    fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &fxOffset, pParentMat, false);
                }
            }
            else
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &vecExplosionPosition, NULL, false);

            if (fxSysPtr)
            {
                if (pExplosion->m_bMakeSound)
                    m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
                fxSysPtr->PlayAndKill();
            }
            break;
        }
        case EXP_TYPE_MOLOTOV:
        {
            if (noDamage)
            {
                pExplosion->m_fExplosionRadius = 0.0f;
                pExplosion->m_fExplosionForce = 0.0f;
            }
            else
            {
                pExplosion->m_fExplosionRadius = EXPLOSION_MOLOTOV_RADIUS;
                pExplosion->m_fExplosionForce = 0.0f;
            }
            pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_MOLOTOV_TIME;
            pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

            float TempZ = CWorld::FindGroundZFor3DCoord(vecExplosionPosition.x, vecExplosionPosition.y, vecExplosionPosition.z + 3.0f, &bFoundGround, NULL);
            if (bFoundGround)
                vecExplosionPosition.z = TempZ;

            if (CWaterLevel::GetWaterLevelNoWaves(vecExplosionPosition.x, vecExplosionPosition.y, vecExplosionPosition.z, &WaterZ, NULL, NULL) && vecExplosionPosition.z < WaterZ)
                bExplosionFumbled = true;
            else
            {
                FxSystem_c* fxSysPtr = NULL;
                if (pExplodingEntity)
                {
                    rw::Matrix* pParentMat = pExplodingEntity->GetRwMatrix();
                    if (pParentMat)
                    {
                        CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                        fxSysPtr = g_fxMan.CreateFxSystem("explosion_molotov", &fxOffset, pParentMat, false);
                    }
                }
                else
                    fxSysPtr = g_fxMan.CreateFxSystem("explosion_molotov", &vecExplosionPosition, NULL, false);

                if (fxSysPtr)
                {
                    if (pExplosion->m_bMakeSound)
                        m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, -36.0f);
                    fxSysPtr->PlayAndKill();
                }
            }
            break;
        }
        case EXP_TYPE_ROCKET:
        case EXP_TYPE_ROCKET_WEAK:
        {
            if (noDamage)
            {
                pExplosion->m_fExplosionRadius = 0.0f;
                pExplosion->m_fExplosionForce = 0.0f;
            }
            else
            {
                pExplosion->m_fExplosionRadius = EXPLOSION_ROCKET_RADIUS;
                pExplosion->m_fExplosionForce = EXPLOSION_ROCKET_FORCE;
            }
            pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME;
            pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

            if (ExplosionType == EXP_TYPE_ROCKET_WEAK)
            {
                pExplosion->m_fExplosionForce = EXPLOSION_ROCKET_WEAK_FORCE;
                pExplosion->m_DamagePercentage = EXPLOSION_ROCKET_WEAK_DAMAGE;
            }

            FxSystem_c* fxSysPtr = NULL;
            if (pExplodingEntity)
            {
                rw::Matrix* pParentMat = pExplodingEntity->GetRwMatrix();
                if (pParentMat)
                {
                    CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                    fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &fxOffset, pParentMat, false);
                }
            }
            else
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &vecExplosionPosition, NULL, false);

            if (fxSysPtr)
            {
                if (pExplosion->m_bMakeSound)
                    m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
                fxSysPtr->PlayAndKill();
            }
            break;
        }
        case EXP_TYPE_CAR:
        case EXP_TYPE_CAR_QUICK:
        {
            if (noDamage)
            {
                pExplosion->m_fExplosionRadius = 0.0f;
                pExplosion->m_fExplosionForce = 0.0f;
            }
            else
            {
                pExplosion->m_fExplosionRadius = EXPLOSION_CAR_RADIUS;
                pExplosion->m_fExplosionForce = EXPLOSION_CAR_FORCE;
            }
            pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_CAR_TIME;
            pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

            if (pExplosion->m_pExplodingEntity)
            {
                CVehicle* pVehicle = (CVehicle*)pExplosion->m_pExplodingEntity;
                CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());
                CVector engineOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_ENGINE_POSN);

                FxSystem_c* fxSysPtr;
                rw::Matrix* pParentMat = pExplodingEntity->GetRwMatrix();
                if (pParentMat)
                {
                    fxSysPtr = g_fxMan.CreateFxSystem("explosion_medium", &engineOffset, pParentMat, false);
                    if (fxSysPtr)
                    {
                        if (pExplosion->m_bMakeSound)
                            m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
                        fxSysPtr->PlayAndKill();
                    }
                }
            }
            break;
        }
        case EXP_TYPE_BOAT:
        case EXP_TYPE_HELI:
        {
            if (noDamage)
            {
                pExplosion->m_fExplosionRadius = 0.0f;
                pExplosion->m_fExplosionForce = 0.0f;
            }
            else
            {
                pExplosion->m_fExplosionRadius = EXPLOSION_HELI_RADIUS;
                pExplosion->m_fExplosionForce = EXPLOSION_HELI_FORCE;
            }
            pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_HELI_TIME;
            pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

            FxSystem_c* fxSysPtr = NULL;
            if (pExplodingEntity)
            {
                rw::Matrix* pParentMat = pExplodingEntity->GetRwMatrix();
                if (pParentMat)
                {
                    CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                    fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &fxOffset, pParentMat, false);
                }
            }
            else
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &vecExplosionPosition, NULL, false);

            if (fxSysPtr)
            {
                if (pExplosion->m_bMakeSound)
                    m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
                fxSysPtr->PlayAndKill();
            }
            break;
        }
        case EXP_TYPE_MINE:
        {
            if (noDamage)
            {
                pExplosion->m_fExplosionRadius = 0.0f;
                pExplosion->m_fExplosionForce = 0.0f;
            }
            else
            {
                pExplosion->m_fExplosionRadius = EXPLOSION_MINE_RADIUS;
                pExplosion->m_fExplosionForce = EXPLOSION_MINE_FORCE;
            }
            pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME;
            pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

            CVector Temp = vecExplosionPosition;
            CWorld::FindGroundZFor3DCoord(Temp.x, Temp.y, Temp.z + 4.0f, NULL, NULL);

            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            break;
        }
        case EXP_TYPE_OBJECT:
        {
            if (noDamage)
            {
                pExplosion->m_fExplosionRadius = 0.0f;
                pExplosion->m_fExplosionForce = 0.0f;
            }
            else
            {
                pExplosion->m_fExplosionRadius = EXPLOSION_MINE_RADIUS;
                pExplosion->m_fExplosionForce = EXPLOSION_MINE_FORCE;
            }
            pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME;
            pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

            if (pExplosion->m_bMakeSound)
                m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
            break;
        }
        case EXP_TYPE_TANK_GRENADE:
        {
            if (noDamage)
            {
                pExplosion->m_fExplosionRadius = 0.0f;
                pExplosion->m_fExplosionForce = 0.0f;
            }
            else
            {
                pExplosion->m_fExplosionRadius = EXPLOSION_MINE_RADIUS;
                pExplosion->m_fExplosionForce = EXPLOSION_MINE_FORCE;
            }
            pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME;
            pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

            FxSystem_c* fxSysPtr = NULL;
            if (pExplodingEntity)
            {
                rw::Matrix* pParentMat = pExplodingEntity->GetRwMatrix();
                if (pParentMat)
                {
                    CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                    fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &fxOffset, pParentMat, false);
                }
            }
            else
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_large", &vecExplosionPosition, NULL, false);

            if (fxSysPtr)
            {
                if (pExplosion->m_bMakeSound)
                    m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
                fxSysPtr->PlayAndKill();
            }
            break;
        }
        case EXP_TYPE_SMALL:
        {
            if (noDamage)
            {
                pExplosion->m_fExplosionRadius = 0.0f;
                pExplosion->m_fExplosionForce = 0.0f;
            }
            else
            {
                pExplosion->m_fExplosionRadius = EXPLOSION_SMALL_RADIUS;
                pExplosion->m_fExplosionForce = EXPLOSION_SMALL_FORCE;
            }
            pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME;
            pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

            FxSystem_c* fxSysPtr = NULL;
            if (pExplodingEntity)
            {
                rw::Matrix* pParentMat = pExplodingEntity->GetRwMatrix();
                if (pParentMat)
                {
                    CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                    fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &fxOffset, pParentMat, false);
                }
            }
            else
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_small", &vecExplosionPosition, NULL, false);

            if (fxSysPtr)
            {
                if (pExplosion->m_bMakeSound)
                    m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
                fxSysPtr->PlayAndKill();
            }
            break;
        }
        case EXP_TYPE_TINY:
        {
            if (noDamage)
            {
                pExplosion->m_fExplosionRadius = 0.0f;
                pExplosion->m_fExplosionForce = 0.0f;
            }
            else
            {
                pExplosion->m_fExplosionRadius = EXPLOSION_SMALL_RADIUS;
                pExplosion->m_fExplosionForce = EXPLOSION_SMALL_FORCE;
            }
            pExplosion->m_TimeExpires = CTimer::GetTimeInMilliseconds() + ActivationDelay + EXPLOSION_TIME;
            pExplosion->m_fExplosionPropagationRate = EXPLOSION_PROPAGATION_RATE;

            FxSystem_c* fxSysPtr = NULL;
            if (pExplodingEntity)
            {
                rw::Matrix* pParentMat = pExplodingEntity->GetRwMatrix();
                if (pParentMat)
                {
                    CVector fxOffset = vecExplosionPosition - pExplodingEntity->GetPosition();
                    fxSysPtr = g_fxMan.CreateFxSystem("explosion_tiny", &fxOffset, pParentMat, false);
                }
            }
            else
                fxSysPtr = g_fxMan.CreateFxSystem("explosion_tiny", &vecExplosionPosition, NULL, false);

            if (fxSysPtr)
            {
                if (pExplosion->m_bMakeSound)
                    m_ExplosionAudioEntity.AddAudioEvent(AUDIO_EVENT_EXPLOSION, pExplosion->m_vecExplosionPosition, 0.0f);
                fxSysPtr->PlayAndKill();
            }
            break;
        }
        default:
            break;
    }

    if (!bExplosionFumbled)
    {
        int32 NumFiresToBeCreated = 0;
        switch (ExplosionType)
        {
            case EXP_TYPE_MOLOTOV:
                NumFiresToBeCreated = (CGeneral::GetRandomNumber() + 2) & 3;
                break;
            case EXP_TYPE_ROCKET:
            case EXP_TYPE_ROCKET_WEAK:
            case EXP_TYPE_OBJECT:
                NumFiresToBeCreated = (CGeneral::GetRandomNumber() + 1) & 3;
                break;
            default:
                break;
        }

        if (NumFiresToBeCreated)
        {
            for (int32 i = 0; i < NumFiresToBeCreated; i++)
            {
                CVector pos = pExplosion->m_vecExplosionPosition;
                if (i)
                {
                    pos.x += CGeneral::GetRandomNumberInRange(-4.0f, 4.0f);
                    pos.y += CGeneral::GetRandomNumberInRange(-4.0f, 4.0f);
                }

                pos.z = CWorld::FindGroundZFor3DCoord(pos.x, pos.y, pos.z + 3.0f, &bFoundGround, NULL);

                float dist = CMaths::Abs(pos.z - pExplosion->m_vecExplosionPosition.z);

                if (bFoundGround && dist < 10.0f)
                    gFireManager.StartFire(pos, FIRE_DEFAULT_SIZE, i != 0, pExplosion->m_pEntExplosionOwner, CGeneral::GetRandomNumberInRange(0.8f, 1.2f) * 7000.0f, 3, true);
            }
        }

        {
            CVector TempCoors = vecExplosionPosition;
            TempCoors.z += 5.0f;
            CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpShadowHeliTex, &TempCoors, 8.0f, 0.0f, 0.0f, -8.0f, 200, 0, 0, 0, 10.0f, 30000, 1.0f);

            if (pExplosion->m_fExplosionForce != 0.0f && !pExplosion->m_ActivationTime)
                CWorld::TriggerExplosion(vecExplosionPosition, pExplosion->m_fExplosionRadius, pExplosion->m_fExplosionForce, pExplodingEntity, pEntExplosionOwner,
                                         ExplosionType == EXP_TYPE_ROCKET || ExplosionType == EXP_TYPE_CAR_QUICK || ExplosionType == EXP_TYPE_MINE ||
                                             ExplosionType == EXP_TYPE_OBJECT || ExplosionType == EXP_TYPE_TANK_GRENADE,
                                         pExplosion->m_DamagePercentage);

            if (ExplosionType == EXP_TYPE_MOLOTOV)
            {
                if (-1.0f == fCamShake)
                    fCamShake = 0.2f;
                TheCamera.CamShake(fCamShake, vecExplosionPosition.x, vecExplosionPosition.y, vecExplosionPosition.z);
            }
            else
            {
                if (-1.0f == fCamShake)
                    fCamShake = 0.6f;
                TheCamera.CamShake(fCamShake, vecExplosionPosition.x, vecExplosionPosition.y, vecExplosionPosition.z);
                CPad::GetPad(0)->StartShake_Distance(300, 128, vecExplosionPosition.x, vecExplosionPosition.y, vecExplosionPosition.z);
            }
        }

        return true;
    }

    pExplosion->m_cExplosionActive = 0;
    return false;
}
