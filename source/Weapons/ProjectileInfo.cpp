#include "ProjectileInfo.h"

#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Collision/SurfaceTable.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/MemoryMgr.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Radar.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/World/Effects/Fx.h"
#include "../Renderer/World/Effects/FxManager.h"
#include "../Renderer/World/Effects/FxSystem.h"
#include "../Renderer/World/Effects/FxUtils.h"
#include "../Renderer/World/PointLights.h"
#include "../Renderer/World/RtShadows.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Camera/Camera.h"
#include "../World/Entity/Placeable.h"
#include "../World/Objects/Object.h"
#include "../World/Objects/ObjectData.h"
#include "../World/Objects/Projectile.h"
#include "../World/Pools.h"
#include "../World/Streaming/Streaming.h"
#include "../World/World.h"
#include "Explosion.h"
#include "Weapon.h"

CProjectileInfo gaProjectileInfo[MAX_PROJECTILES];
CProjectile* CProjectileInfo::ms_apProjectile[MAX_PROJECTILES];

// ray traced lights: a rocket's flame's light, how far behind it along its flight, its range and colour
static const float RT_ROCKET_LIGHT_BACK = 0.8f;
static const float RT_ROCKET_LIGHT_RANGE = 10.0f;
static const float RT_ROCKET_LIGHT_COLOUR[3] = {1.33f, 0.87f, 0.4f};

void CProjectileInfo::Initialise()
{
    for (int32 i = 0; i < MAX_PROJECTILES; i++)
    {
        ms_apProjectile[i] = NULL;

        gaProjectileInfo[i].m_eProjectileType = WEAPONTYPE_GRENADE;
        gaProjectileInfo[i].m_pEntProjectileOwner = NULL;
        gaProjectileInfo[i].m_fTimeExpires = 0;
        gaProjectileInfo[i].m_bProjectileActive = false;

        gaProjectileInfo[i].m_fxSystem = NULL;
    }
}

void CProjectileInfo::RemoveFXSystem(bool instantly)
{
    if (m_fxSystem)
    {
        if (instantly)
            g_fxMan.DestroyFxSystem(m_fxSystem);
        else
            m_fxSystem->Kill();

        m_fxSystem = NULL;
    }
}

void CProjectileInfo::Shutdown()
{
    for (int32 i = 0; i < MAX_PROJECTILES; i++)
    {
        if (gaProjectileInfo[i].m_fxSystem)
        {
            g_fxMan.DestroyFxSystem(gaProjectileInfo[i].m_fxSystem);
            gaProjectileInfo[i].m_fxSystem = NULL;
        }
    }
}

void CProjectileInfo::RemoveNotAdd(CEntity* pProjOwner, eWeaponType ProjType, CVector vecPosn)
{
    if (ProjType == WEAPONTYPE_GRENADE || ProjType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
        CExplosion::AddExplosion(NULL, pProjOwner, EXP_TYPE_GRENADE, vecPosn, 0, true, -1.0f, false);
    else if (ProjType == WEAPONTYPE_MOLOTOV)
        CExplosion::AddExplosion(NULL, pProjOwner, EXP_TYPE_MOLOTOV, vecPosn, 0, true, -1.0f, false);
    else if (ProjType == WEAPONTYPE_ROCKET || ProjType == WEAPONTYPE_ROCKET_HS)
        CExplosion::AddExplosion(NULL, pProjOwner, EXP_TYPE_ROCKET, vecPosn, 0, true, -1.0f, false);
}

bool CProjectileInfo::AddProjectile(CEntity* pEntProjOwner, eWeaponType ProjType, CVector vecInitialPosition, float ThrowForce, CVector* pFireDirn, CEntity* pTargetEntity)
{
    float fHeading;
    float fSpeed;
    CMatrix mat;
    CVector vecMoveSpeed;
    uint32 TimeExpires;
    float Elasticity = 0.75f;
    bool bDoGravity = true;
    uint8 CollisionSpecial = 0;

    switch (ProjType)
    {
        case WEAPONTYPE_TEARGAS:
            TimeExpires = CTimer::GetTimeInMilliseconds() + PROJECTILE_TEARGAS_LIFETIME;

            if (ThrowForce == 0.0f)
                fSpeed = 0.0f;
            else
                fSpeed = ThrowForce * PROJECTILE_THROW_SPEED_MULT + PROJECTILE_THROW_SPEED_BASE;

            fHeading = pEntProjOwner->GetHeading();
            mat.SetTranslate(0.0f, 0.0f, 0.0f);
            mat.RotateZ(fHeading);
            mat.Translate(vecInitialPosition);

            vecMoveSpeed = CVector(CMaths::Sin(fHeading) * fSpeed * -1.0f, CMaths::Cos(fHeading) * fSpeed, fSpeed * ((ThrowForce + 1.0f) * 0.4f));
            CollisionSpecial = OB_COL_GRENADE;
            Elasticity = 0.5f;
            break;
        case WEAPONTYPE_GRENADE:
        case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
            TimeExpires = CTimer::GetTimeInMilliseconds() + PROJECTILE_GRENADE_LIFETIME;

            if (ThrowForce == 0.0f)
                fSpeed = 0.0f;
            else
                fSpeed = ThrowForce * PROJECTILE_THROW_SPEED_MULT + PROJECTILE_THROW_SPEED_BASE;

            if (ProjType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
                fSpeed *= 0.5f;

            fHeading = pEntProjOwner->GetHeading();
            if (pEntProjOwner->GetIsTypeVehicle())
                fHeading = CGeneral::LimitRadianAngle(fHeading + PI);

            mat.SetTranslate(0.0f, 0.0f, 0.0f);
            mat.RotateZ(fHeading);
            mat.Translate(vecInitialPosition);

            vecMoveSpeed = CVector(CMaths::Sin(fHeading) * fSpeed * -1.0f, CMaths::Cos(fHeading) * fSpeed, fSpeed * ((ThrowForce + 1.0f) * 0.4f));
            if (pEntProjOwner->GetModelIndex() == MODEL_SENTINEL)
                vecMoveSpeed += ((CPhysical*)pEntProjOwner)->m_vecMoveSpeed;

            CollisionSpecial = OB_COL_GRENADE;
            Elasticity = 0.5f;
            if (ProjType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
                Elasticity = 0.03f;
            break;
        case WEAPONTYPE_MOLOTOV:
            TimeExpires = CTimer::GetTimeInMilliseconds() + PROJECTILE_GRENADE_LIFETIME;

            fSpeed = ThrowForce * PROJECTILE_THROW_SPEED_MULT + PROJECTILE_THROW_SPEED_BASE;

            if (fSpeed < 0.2f)
                fSpeed = 0.2f;
            fHeading = pEntProjOwner->GetHeading();

            mat.SetTranslate(0.0f, 0.0f, 0.0f);
            mat.RotateZ(fHeading);
            mat.Translate(vecInitialPosition);

            vecMoveSpeed = CVector(CMaths::Sin(fHeading) * fSpeed * -1.0f, CMaths::Cos(fHeading) * fSpeed, (0.4f + 0.2f * ThrowForce) * fSpeed);
            break;
        case WEAPONTYPE_ROCKET:
        case WEAPONTYPE_ROCKET_HS:
            if (ProjType == WEAPONTYPE_ROCKET)
            {
                TimeExpires = CTimer::GetTimeInMilliseconds() + PROJECTILE_ROCKET_LIFETIME;
                fSpeed = PROJECTILE_ROCKET_SPEED;
            }
            else
            {
                TimeExpires = CTimer::GetTimeInMilliseconds() + PROJECTILE_ROCKET_HS_LIFETIME;
                fSpeed = PROJECTILE_ROCKET_HS_SPEED;
            }

            if (pEntProjOwner->GetIsTypeVehicle())
            {
                mat = pEntProjOwner->GetMatrix();
                mat.GetTranslate() = vecInitialPosition;
                fSpeed += ((CPhysical*)pEntProjOwner)->m_vecMoveSpeed.Magnitude();
            }
            else if (pEntProjOwner->GetIsTypePed() && ((CPed*)pEntProjOwner)->IsPlayer())
            {
                int TempActiveCam;
                CVector Right;
                TempActiveCam = TheCamera.ActiveCam;
                mat.xy = TheCamera.Cams[TempActiveCam].Front.x;
                mat.xz = TheCamera.Cams[TempActiveCam].Up.x;
                mat.yy = TheCamera.Cams[TempActiveCam].Front.y;
                mat.yz = TheCamera.Cams[TempActiveCam].Up.y;
                mat.zy = TheCamera.Cams[TempActiveCam].Front.z;
                mat.zz = TheCamera.Cams[TempActiveCam].Up.z;
                Right = CrossProduct(TheCamera.Cams[TempActiveCam].Up, TheCamera.Cams[TempActiveCam].Front);
                mat.xx = Right.x;
                mat.yx = Right.y;
                mat.zx = Right.z;
                mat.GetTranslate() = vecInitialPosition;
            }
            else if (pFireDirn)
            {
                mat.GetForward() = *pFireDirn;
                mat.GetRight() = pEntProjOwner->GetMatrix().GetRight();
                mat.GetUp() = CrossProduct(mat.GetRight(), mat.GetForward());
                mat.GetTranslate() = vecInitialPosition;
            }
            else
                mat = pEntProjOwner->GetMatrix();

            vecMoveSpeed = Multiply3x3(mat, CVector(0.0f, fSpeed, 0.0f));
            bDoGravity = false;
            break;
        case WEAPONTYPE_FREEFALL_BOMB:
            TimeExpires = CTimer::GetTimeInMilliseconds() + PROJECTILE_FREEFALL_BOMB_LIFETIME;
            if (pEntProjOwner->GetIsPhysical())
                vecMoveSpeed = ((CPhysical*)pEntProjOwner)->m_vecMoveSpeed;
            else
                vecMoveSpeed.x = vecMoveSpeed.y = vecMoveSpeed.z = 0.0f;
            mat = pEntProjOwner->GetMatrix();
            mat.GetTranslate() = vecInitialPosition;
            break;
        case WEAPONTYPE_FLARE:
            CStreaming::RequestModel(MODEL_FLARE, 0);
            TimeExpires = CTimer::GetTimeInMilliseconds() + PROJECTILE_FLARE_LIFETIME;
            if (pEntProjOwner->GetIsPhysical())
                vecMoveSpeed = ((CPhysical*)pEntProjOwner)->m_vecMoveSpeed;
            else
                vecMoveSpeed.x = vecMoveSpeed.y = vecMoveSpeed.z = 0.0f;
            mat = pEntProjOwner->GetMatrix();
            mat.GetTranslate() = vecInitialPosition;
            break;
        default:
            return false;
    }

    {
        int32 i = 0;
        while (i < MAX_PROJECTILES && gaProjectileInfo[i].m_bProjectileActive)
        {
            i++;
        }

        if (i == MAX_PROJECTILES)
            return false;

        switch (ProjType)
        {
            case WEAPONTYPE_GRENADE:
            case WEAPONTYPE_TEARGAS:
            case WEAPONTYPE_MOLOTOV:
            case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
                ms_apProjectile[i] = new CProjectile(CWeaponInfo::GetWeaponInfo(ProjType, WEAPONSKILL_STD)->GetModelId());
                if (ms_apProjectile[i])
                {
                    CColModel& colModel = CModelInfo::GetColModel(ms_apProjectile[i]->GetModelIndex());
                    CCollisionData* pColData = colModel.GetCollisionData();
                    // a thrown weapon collides as one sphere, three quarters of its model's bounding sphere
                    if (!pColData)
                    {
                        colModel.AllocateData(1, 0, 0, 0, 0, false);
                        colModel.GetCollisionData()->m_pSphereArray[0].Set(colModel.GetBoundSphere().m_fRadius * 0.75f, colModel.GetBoundSphere().m_vecCentre, SURFACE_TYPE_GIRDER,
                                                                           0, 255);
                    }
                    else if (pColData->m_nNoOfSpheres == 0 && pColData->m_pSphereArray == NULL)
                    {
                        pColData->m_nNoOfSpheres = 1;
                        pColData->m_pSphereArray = (CColSphere*)CMemoryMgr::Malloc(sizeof(CColSphere), 0);
                        pColData->m_pSphereArray[0].Set(colModel.GetBoundSphere().m_fRadius * 0.75f, colModel.GetBoundSphere().m_vecCentre, SURFACE_TYPE_GIRDER, 0, 255);
                    }
                }
                break;
            case WEAPONTYPE_ROCKET:
            case WEAPONTYPE_ROCKET_HS:
                ms_apProjectile[i] = new CProjectile(CWeaponInfo::GetWeaponInfo(ProjType, WEAPONSKILL_STD)->GetModelId());
                break;
            case WEAPONTYPE_FREEFALL_BOMB:
                ms_apProjectile[i] = new CProjectile(CWeaponInfo::GetWeaponInfo(ProjType, WEAPONSKILL_STD)->GetModelId());
                break;
            case WEAPONTYPE_FLARE:
                ms_apProjectile[i] = new CProjectile(MODEL_FLARE);
                if (ms_apProjectile[i])
                    ms_apProjectile[i]->SetAirResistance(0.9f);
                break;
        }

        if (!ms_apProjectile[i])
            return false;

        gaProjectileInfo[i].m_eProjectileType = ProjType;
        gaProjectileInfo[i].m_pEntProjectileOwner = pEntProjOwner;
        REGISTER_REFERENCE(pEntProjOwner, &gaProjectileInfo[i].m_pEntProjectileOwner);
        ms_apProjectile[i]->SetMatrix(mat);
        ms_apProjectile[i]->SetMoveSpeed(vecMoveSpeed);
        ms_apProjectile[i]->m_nPhysicalFlags.bDoGravity = bDoGravity;
        gaProjectileInfo[i].m_fTimeExpires = TimeExpires;
        ms_apProjectile[i]->m_fElasticity = Elasticity;

        // object info 4 is the built-in grenade entry (collision special OB_COL_GRENADE)
        if (CollisionSpecial == OB_COL_GRENADE)
            ms_apProjectile[i]->m_pObjectInfo = &CObjectData::ms_aObjectInfo[4];

        gaProjectileInfo[i].m_pTargetEntity = pTargetEntity;
        if (pTargetEntity)
            REGISTER_REFERENCE(pTargetEntity, &gaProjectileInfo[i].m_pTargetEntity);

        gaProjectileInfo[i].m_bProjectileActive = true;
        CWorld::Add(ms_apProjectile[i]);
        REGISTER_REFERENCE(ms_apProjectile[i], (CEntity**)&ms_apProjectile[i]);
        gaProjectileInfo[i].OldCoors = ms_apProjectile[i]->GetPosition();

        if (ProjType == WEAPONTYPE_ROCKET || ProjType == WEAPONTYPE_ROCKET_HS)
        {
        }
        else if (ProjType == WEAPONTYPE_TEARGAS)
        {
            rw::V3d offset = {0.0f, 0.0f, 0.0f};
            rw::Matrix* pParentMat = ms_apProjectile[i]->GetRwMatrix();
            if (pParentMat)
            {
                gaProjectileInfo[i].m_fxSystem = g_fxMan.CreateFxSystem("teargasAD", &offset, pParentMat, false);
                if (gaProjectileInfo[i].m_fxSystem)
                    gaProjectileInfo[i].m_fxSystem->Play();
            }
        }

        CPhysical* physical = ms_apProjectile[i];
        physical->m_pNOCollisionVehicle = pEntProjOwner;
        physical->SetUsesCollisionRecords(true);

        // original bug (probably): the owner is made to ignore collisions with itself rather than with the projectile
        if (pEntProjOwner)
            switch (pEntProjOwner->GetType())
            {
                case ENTITY_TYPE_OBJECT:
                    if (!((CPhysical*)pEntProjOwner)->m_pNOCollisionVehicle)
                        ((CPhysical*)pEntProjOwner)->m_pNOCollisionVehicle = pEntProjOwner;
                    break;
                case ENTITY_TYPE_VEHICLE:
                    if (!((CPhysical*)pEntProjOwner)->m_pNOCollisionVehicle)
                        ((CPhysical*)pEntProjOwner)->m_pNOCollisionVehicle = pEntProjOwner;
                    break;
                case ENTITY_TYPE_PED:
                    if (!((CPhysical*)pEntProjOwner)->m_pNOCollisionVehicle)
                        ((CPhysical*)pEntProjOwner)->m_pNOCollisionVehicle = pEntProjOwner;
                    break;
                default:
                    break;
            }

        if (ProjType == WEAPONTYPE_ROCKET_HS)
        {
            int32 Blip = CRadar::SetEntityBlip(BLIPTYPE_OBJECT, CPools::GetObjectPool().GetIndex(ms_apProjectile[i]), 0xff0000ff, BLIPDISPLAY_BLIPONLY, "CODEPRJ");
            CRadar::ChangeBlipScale(Blip, 1);
            if (pEntProjOwner == FindPlayerPed() || pEntProjOwner == FindPlayerVehicle())
                CRadar::ChangeBlipColour(Blip, 0xffffffff);
            else
                CRadar::ChangeBlipColour(Blip, 0xff0000ff);
        }

        AudioEngine.ReportWeaponEvent(AUDIO_EVENT_PROJECTILE_FIRE, ProjType, ms_apProjectile[i]);

        return true;
    }
}

void CProjectileInfo::RemoveDetonatorProjectiles(CEntity* pOwner)
{
    int32 i;

    for (i = 0; i < MAX_PROJECTILES; i++)
    {
        if (gaProjectileInfo[i].m_bProjectileActive)
        {
            CProjectile* pProj = ms_apProjectile[i];
            CProjectileInfo* pProjInfo = &gaProjectileInfo[i];

            // sa-mp: only the user's own, as the car bombs
            if (pProjInfo->m_eProjectileType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE && pProjInfo->m_pEntProjectileOwner == pOwner)
            {
                CExplosion::AddExplosion(NULL, pProjInfo->m_pEntProjectileOwner, EXP_TYPE_GRENADE, pProj->GetPosition(), 0, true, -1.0f, false);

                pProjInfo->m_bProjectileActive = false;
                pProjInfo->RemoveFXSystem(false);

                pProj->m_nFlags.bRemoveFromWorld = true;
            }
        }
    }
}

void CProjectileInfo::RemoveProjectile(CProjectileInfo* pProjInfo, CProjectile* pProj)
{
    if (pProjInfo->m_eProjectileType == WEAPONTYPE_GRENADE)
        CExplosion::AddExplosion(NULL, pProjInfo->m_pEntProjectileOwner, EXP_TYPE_GRENADE, pProj->GetPosition(), 0, true, -1.0f, false);
    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_MOLOTOV)
    {
        CExplosion::AddExplosion(NULL, pProjInfo->m_pEntProjectileOwner, EXP_TYPE_MOLOTOV, pProj->GetPosition(), 0, true, -1.0f, false);
        if (pProj)
            AudioEngine.ReportObjectDestruction(pProj);
    }
    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET)
    {
        if (pProjInfo->m_pEntProjectileOwner && pProjInfo->m_pEntProjectileOwner->GetType() == ENTITY_TYPE_VEHICLE)
            CExplosion::AddExplosion(NULL, ((CVehicle*)pProjInfo->m_pEntProjectileOwner)->pDriver, EXP_TYPE_ROCKET, pProj->GetPosition(), 0, true, -1.0f, false);
        else
            CExplosion::AddExplosion(NULL, pProjInfo->m_pEntProjectileOwner, EXP_TYPE_ROCKET, pProj->GetPosition(), 0, true, -1.0f, false);
    }
    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET_HS)
    {
        if (pProjInfo->m_pEntProjectileOwner == FindPlayerPed())
            CExplosion::AddExplosion(NULL, pProjInfo->m_pEntProjectileOwner, EXP_TYPE_ROCKET, pProj->GetPosition(), 0, true, -1.0f, false);
        else
            CExplosion::AddExplosion(NULL, pProjInfo->m_pEntProjectileOwner, EXP_TYPE_ROCKET_WEAK, pProj->GetPosition(), 0, true, -1.0f, false);
    }
    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_FREEFALL_BOMB)
        CExplosion::AddExplosion(NULL, pProjInfo->m_pEntProjectileOwner, EXP_TYPE_GRENADE, pProj->GetPosition(), 0, true, -1.0f, false);

    pProjInfo->m_bProjectileActive = false;
    pProjInfo->RemoveFXSystem(false);

    CRadar::ClearBlipForEntity(BLIPTYPE_OBJECT, CPools::GetObjectPool().GetIndex(pProj));

    CWorld::Remove(pProj);

    delete pProj;
}

// updates every active projectile: the elasticity damping, the teargas, the rockets' smoke trail, the timeout and each
// type's own movement and collision tests (the heat seeker is a projectile type of its own with flare decoys)
void CProjectileInfo::Update()
{
    for (int32 i = 0; i < MAX_PROJECTILES; i++)
    {
        CProjectile* pProj = ms_apProjectile[i];
        CProjectileInfo* pProjInfo = &gaProjectileInfo[i];

        if (pProjInfo->m_bProjectileActive)
        {
            if (pProj->m_nPhysicalFlags.bIsInWater)
                pProjInfo->RemoveFXSystem(false);

            if (pProjInfo->m_pEntProjectileOwner)
            {
                if (pProjInfo->m_pEntProjectileOwner->GetType() == ENTITY_TYPE_PED && !((CPed*)pProjInfo->m_pEntProjectileOwner)->IsPointerValid())
                    pProjInfo->m_pEntProjectileOwner = NULL;
            }

            if ((pProjInfo->m_eProjectileType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE || pProjInfo->m_eProjectileType == WEAPONTYPE_GRENADE ||
                 pProjInfo->m_eProjectileType == WEAPONTYPE_TEARGAS) &&
                pProj->m_fElasticity > 0.1f && CMaths::Abs(pProj->m_vecMoveSpeed.x) < 0.05f && CMaths::Abs(pProj->m_vecMoveSpeed.y) < 0.05f &&
                CMaths::Abs(pProj->m_vecMoveSpeed.z) < 0.05f)
                pProj->m_fElasticity = 0.03f;

            {
                CVector vecTestPos = pProj->GetPosition();

                // sa-mp: no teargas choking, it only choked random peds

                if (pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET || pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET_HS)
                {
                    FxPrtMult_c fxMults(0.3f, 0.3f, 0.3f, 0.3f, 0.5f, 1.0f, 0.08f);
                    CVector moveVec = pProj->m_vecMoveSpeed * CTimer::GetTimeStep();
                    float rocketSpeed = moveVec.Magnitude();
                    int32 numParticles = MAX(1, (int32)rocketSpeed);

                    for (int32 i = 0; i < numParticles; i++)
                    {
                        fxMults.m_red = fxMults.m_green = fxMults.m_blue = CGeneral::GetRandomNumberInRange(0.25f, 0.5f);
                        fxMults.m_life = CGeneral::GetRandomNumberInRange(0.08f, 0.12f);

                        CVector pos = pProj->GetPosition() - moveVec * (1.0f - (float)i / numParticles);

                        CVector vecRand;
                        vecRand.x = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
                        vecRand.y = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
                        vecRand.z = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
                        vecRand.Normalise();
                        CVector projVel = pProj->m_vecMoveSpeed;
                        projVel.Normalise();

                        CVector vel;
                        vel = CrossProduct(projVel, vecRand);
                        vel *= 1.5f;

                        g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
                    }

                    // ray traced lights: the flame behind it, flickering smoothly
                    if (AreRtLightsEnabled() && !pProj->m_nPhysicalFlags.bIsInWater)
                    {
                        CVector vecBack = pProj->m_vecMoveSpeed;
                        if (vecBack.MagnitudeSqr() > 0.0f)
                            vecBack.Normalise();
                        CVector vecLight = pProj->GetPosition() - vecBack * RT_ROCKET_LIGHT_BACK;
                        float fBrightness = RtShadowsFlicker((uint32)i);
                        CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, vecLight, CVector(0.0f, 0.0f, 0.0f), RT_ROCKET_LIGHT_RANGE, RT_ROCKET_LIGHT_COLOUR[0] * fBrightness,
                                               RT_ROCKET_LIGHT_COLOUR[1] * fBrightness, RT_ROCKET_LIGHT_COLOUR[2] * fBrightness, CPointLights::FOGEFF_OFF, true, NULL);
                    }
                }

                if (CTimer::GetTimeInMilliseconds() > pProjInfo->m_fTimeExpires && pProjInfo->m_fTimeExpires > 0)
                {
                    // a satchel charge never goes off by itself: past its time it waits for the detonator, and when the
                    // player has no detonator left its time is cleared, so it's updated as a plain projectile again
                    if (pProjInfo->m_eProjectileType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
                    {
                        // sa-mp: the owner's ped goes when its player quits or streams out, nobody sets it off then
                        if (!pProjInfo->m_pEntProjectileOwner)
                            pProjInfo->m_fTimeExpires = 0;
                        else if (pProjInfo->m_pEntProjectileOwner->GetIsTypePed() && ((CPed*)pProjInfo->m_pEntProjectileOwner)->IsPlayer())
                        {
                            CPed* pDetonatorPed = (CPed*)pProjInfo->m_pEntProjectileOwner;

                            if (pDetonatorPed->m_WeaponSlots[pDetonatorPed->GetWeaponSlot(WEAPONTYPE_DETONATOR)].m_eWeaponType != WEAPONTYPE_DETONATOR ||
                                pDetonatorPed->m_WeaponSlots[pDetonatorPed->GetWeaponSlot(WEAPONTYPE_DETONATOR)].m_nAmmoTotal == 0)
                                pProjInfo->m_fTimeExpires = 0;
                        }
                    }
                    else
                        RemoveProjectile(pProjInfo, pProj);
                }
                else
                {
                    // tests rocket, flare, molotov and bomb, heat seeker, satchel
                    if (pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET)
                    {
                        pProj->m_vecMoveSpeed += CTimer::GetTimeStep() * PROJECTILE_ROCKET_ACCEL * pProj->GetMatrix().GetForward();

                        float Speed = pProj->m_vecMoveSpeed.Magnitude();
                        if (Speed > PROJECTILE_ROCKET_MAX_SPEED)
                            pProj->m_vecMoveSpeed *= PROJECTILE_ROCKET_MAX_SPEED / Speed;

                        bool bCollided = pProj->m_nPhysicalFlags.bCollidedThisFrame;
                        if (!bCollided)
                        {
                            CWorld::pIgnoreEntity = pProjInfo->m_pEntProjectileOwner;
                            pProj->SetUsesCollision(false);

                            bCollided = !CWorld::GetIsLineOfSightClear(pProjInfo->OldCoors, pProj->GetPosition(), true, true, true, true, false, false, false);

                            CWorld::pIgnoreEntity = NULL;
                            pProj->SetUsesCollision(true);
                            pProj->m_pNOCollisionVehicle = pProjInfo->m_pEntProjectileOwner;
                        }

                        if (bCollided)
                        {
                            if (!pProj->m_nNoOfCollisionRecords || !pProj->m_aCollisionRecordPtrs[0] ||
                                (pProj->m_aCollisionRecordPtrs[0] != pProjInfo->m_pEntProjectileOwner && pProj->m_aCollisionRecordPtrs[0]->GetModelIndex() != MODEL_MISSILE))
                                RemoveProjectile(pProjInfo, pProj);
                        }
                    }
                    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_FLARE)
                    {
                        pProj->SetUsesCollision(false);
                        CWorld::pIgnoreEntity = pProjInfo->m_pEntProjectileOwner;

                        bool bCollided = !CWorld::GetIsLineOfSightClear(pProjInfo->OldCoors, pProj->GetPosition(), true, true, true, true, false, false, false);

                        pProj->SetUsesCollision(true);
                        CWorld::pIgnoreEntity = NULL;

                        if (bCollided)
                        {
                            pProj->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                            pProj->SetPosition(pProjInfo->OldCoors);
                        }
                    }
                    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_MOLOTOV || pProjInfo->m_eProjectileType == WEAPONTYPE_FREEFALL_BOMB)
                    {
                        CVector Temp = pProj->GetPosition();

                        CWorld::pIgnoreEntity = pProjInfo->m_pEntProjectileOwner;
                        pProj->SetUsesCollision(false);

                        if (!pProjInfo->m_pEntProjectileOwner || !((pProjInfo->OldCoors - pProjInfo->m_pEntProjectileOwner->GetPosition()).MagnitudeSqr() < 2.0f))
                        {
                            if (pProj->m_nPhysicalFlags.bCollidedThisFrame ||
                                !CWorld::GetIsLineOfSightClear(pProjInfo->OldCoors, Temp, true, true, true, true, false, false, false))
                                RemoveProjectile(pProjInfo, pProj);
                        }

                        CWorld::pIgnoreEntity = NULL;
                        pProj->SetUsesCollision(true);
                    }
                    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET_HS)
                    {
                        if (pProjInfo->m_pTargetEntity)
                        {
                            if (pProjInfo->m_pTargetEntity == FindPlayerVehicle())
                                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_MISSILE_LOCK, 0.0f, 1.0f);

                            CVector vAimingVector = pProj->GetMatrix().GetForward();
                            CVector vOrigin = pProj->GetPosition();
                            vOrigin += vAimingVector * 1.0f;

                            float fTargetValue =
                                CWeapon::EvaluateTargetForHeatSeekingMissile(pProjInfo->m_pTargetEntity, vOrigin, vAimingVector, HEATSEEK_TARGET_TOLERANCE, true, NULL);
                            float fBestFlareValue = 0.0f;
                            CEntity* pBestFlare = NULL;

                            for (int32 f = 0; f < MAX_PROJECTILES; f++)
                            {
                                CProjectile* pFlare = ms_apProjectile[f];
                                CProjectileInfo* pFlareInfo = &gaProjectileInfo[f];

                                if (pFlareInfo->m_eProjectileType == WEAPONTYPE_FLARE && pFlareInfo->m_bProjectileActive)
                                {
                                    float fFlareValue = CWeapon::EvaluateTargetForHeatSeekingMissile(pFlare, vOrigin, vAimingVector, HEATSEEK_TARGET_TOLERANCE, true, NULL);
                                    if (fFlareValue >= fBestFlareValue)
                                    {
                                        fBestFlareValue = fFlareValue;
                                        pBestFlare = pFlare;
                                    }
                                }
                            }

                            CEntity* pMissileTarget;
                            if (pBestFlare && fBestFlareValue > fTargetValue)
                                pMissileTarget = pBestFlare;
                            else
                                pMissileTarget = pProjInfo->m_pTargetEntity;

                            // the player's heat seekers fired at a plane steer hard and aim straight at it
                            bool bSuperMissiles = false;
                            if (pMissileTarget->GetIsTypeVehicle())
                            {
                                CVehicle* pVeh = (CVehicle*)pMissileTarget;

                                if (pProjInfo->m_pEntProjectileOwner == FindPlayerPed() || pProjInfo->m_pEntProjectileOwner == FindPlayerVehicle())
                                {
                                    if (pVeh->GetVehicleType() == VEHICLE_TYPE_PLANE)
                                        bSuperMissiles = true;
                                }
                            }

                            CVector OurPosInFuture = pProj->GetPosition() + 100.0f * pProj->m_vecMoveSpeed;
                            if (bSuperMissiles)
                                OurPosInFuture = pProj->GetPosition();

                            float Dist = (pProj->GetPosition() - pMissileTarget->GetPosition()).Magnitude();
                            float PredictTarget = CMaths::Min(Dist, 50.0f);
                            if (bSuperMissiles)
                                PredictTarget = CMaths::Min(Dist, 1.5f);

                            CVector PredictedTargetPos = pMissileTarget->GetPosition() + PredictTarget * ((CPhysical*)pMissileTarget)->m_vecMoveSpeed;
                            CVector Forward = PredictedTargetPos - OurPosInFuture;

                            CVector VisualForward = pProj->m_vecMoveSpeed;
                            VisualForward.Normalise();
                            float DotPr = DotProduct(VisualForward, Forward);
                            if (DotPr < 0.0f)
                                Forward -= VisualForward * DotPr;
                            Forward.Normalise();

                            float Accel = PROJECTILE_ROCKET_HS_ACCEL;
                            float Friction = 1.0f;
                            if (pProjInfo->m_pEntProjectileOwner == FindPlayerPed() || pProjInfo->m_pEntProjectileOwner == FindPlayerVehicle())
                                Accel *= 1.3f;

                            if (((CPhysical*)pMissileTarget)->m_vecMoveSpeed.Magnitude() > 0.8f)
                                Accel *= 1.2f;
                            if (bSuperMissiles)
                            {
                                // statics (unused A and D)
                                static const float A = 0.15f;
                                static const float D = 0.95f;
                                Accel = A;
                                Friction = CMaths::Pow(D, CTimer::GetTimeStep());
                            }

                            pProj->m_vecMoveSpeed *= Friction;
                            pProj->m_vecMoveSpeed += Forward * (Accel * CTimer::GetTimeStep());

                            float Speed = pProj->m_vecMoveSpeed.Magnitude();
                            if (Speed > PROJECTILE_ROCKET_MAX_SPEED)
                                pProj->m_vecMoveSpeed *= PROJECTILE_ROCKET_MAX_SPEED / Speed;

                            pProj->GetMatrix().xy = VisualForward.x;
                            pProj->GetMatrix().yy = VisualForward.y;
                            pProj->GetMatrix().zy = VisualForward.z;
                        }

                        bool bCollided = pProj->m_nPhysicalFlags.bCollidedThisFrame;
                        if (!bCollided)
                        {
                            CWorld::pIgnoreEntity = pProjInfo->m_pEntProjectileOwner;
                            pProj->SetUsesCollision(false);

                            bCollided = !CWorld::GetIsLineOfSightClear(pProjInfo->OldCoors, pProj->GetPosition(), true, true, true, true, false, false, false);

                            CWorld::pIgnoreEntity = NULL;
                            pProj->SetUsesCollision(true);
                            pProj->m_pNOCollisionVehicle = pProjInfo->m_pEntProjectileOwner;
                        }

                        if (bCollided)
                        {
                            if (!pProj->m_nNoOfCollisionRecords || !pProj->m_aCollisionRecordPtrs[0] ||
                                (pProj->m_aCollisionRecordPtrs[0] != pProjInfo->m_pEntProjectileOwner && pProj->m_aCollisionRecordPtrs[0]->GetModelIndex() != MODEL_MISSILE))
                                RemoveProjectile(pProjInfo, pProj);
                        }
                    }
                    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
                    {
                        if (pProj->GetDamageImpulseMagnitude() > 0.0f && pProj->GetDamageEntity() && !pProj->m_pAttachToEntity)
                        {
                            pProj->AttachEntityToEntity(pProj->GetDamageEntity(), NULL, NULL);
                            pProj->SetUsesCollision(false);
                        }
                    }
                }

                pProjInfo->OldCoors = pProj->GetPosition();
            }
        }
    }
}

bool CProjectileInfo::IsProjectileInRange(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ, bool bRemoveThem)
{
    bool bReturnVal = false;

    for (int32 i = 0; i < MAX_PROJECTILES; i++)
    {
        CProjectile* pProj = ms_apProjectile[i];
        CProjectileInfo* pProjInfo = &gaProjectileInfo[i];

        if (pProjInfo->m_bProjectileActive)
        {
            // the types one by one, from the last: 19, 20, 18, 17, 16
            if (pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET || pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET_HS || pProjInfo->m_eProjectileType == WEAPONTYPE_MOLOTOV ||
                pProjInfo->m_eProjectileType == WEAPONTYPE_TEARGAS || pProjInfo->m_eProjectileType == WEAPONTYPE_GRENADE)
            {
                if (pProj->GetPosition().x >= MinX && pProj->GetPosition().x <= MaxX && pProj->GetPosition().y >= MinY && pProj->GetPosition().y <= MaxY &&
                    pProj->GetPosition().z >= MinZ && pProj->GetPosition().z <= MaxZ)
                {
                    bReturnVal = true;

                    if (bRemoveThem)
                    {
                        pProjInfo->m_bProjectileActive = false;
                        pProjInfo->RemoveFXSystem(false);

                        CRadar::ClearBlipForEntity(BLIPTYPE_OBJECT, CPools::GetObjectPool().GetIndex(pProj));

                        CWorld::Remove(pProj);

                        delete pProj;
                    }
                }
            }
        }
    }

    return bReturnVal;
}

void CProjectileInfo::RemoveAllProjectiles()
{
    int32 i;

    for (i = 0; i < MAX_PROJECTILES; i++)
    {
        CProjectile* pProj = ms_apProjectile[i];
        CProjectileInfo* pProjInfo = &gaProjectileInfo[i];

        if (pProjInfo->m_bProjectileActive)
        {
            pProjInfo->m_bProjectileActive = false;
            pProjInfo->RemoveFXSystem(true);

            CRadar::ClearBlipForEntity(BLIPTYPE_OBJECT, CPools::GetObjectPool().GetIndex(pProj));

            CWorld::Remove(pProj);

            delete pProj;
        }
    }
}

bool CProjectileInfo::RemoveIfThisIsAProjectile(CObject* pObject)
{
    for (int32 C = 0; C < MAX_PROJECTILES; C++)
    {
        if (ms_apProjectile[C] == pObject && gaProjectileInfo[C].m_bProjectileActive)
        {
            gaProjectileInfo[C].m_bProjectileActive = false;
            gaProjectileInfo[C].RemoveFXSystem(false);

            CRadar::ClearBlipForEntity(BLIPTYPE_OBJECT, CPools::GetObjectPool().GetIndex(ms_apProjectile[C]));

            CWorld::Remove(ms_apProjectile[C]);
            delete ms_apProjectile[C];
            ms_apProjectile[C] = NULL;

            return true;
        }
    }

    return false;
}
