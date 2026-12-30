#include "BulletInfo.h"

#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AudioEngine.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColTriangle.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Vector2D.h"
#include "../Core/Timer.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/Player.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Camera/Camera.h"
#include "../World/Fire.h"
#include "../World/Glass.h"
#include "../World/Objects/Object.h"
#include "../World/Objects/ObjectData.h"
#include "../World/Scene/Effects/Fx.h"
#include "../World/World.h"
#include "PedShots.h"
#include "Weapon.h"

static CBulletInfo gaBulletInfo[MAX_BULLETS];
CVector PlayerSniperBulletStart;
CVector PlayerSniperBulletEnd;

void CBulletInfo::Initialise()
{
    int32 i;
    for (i = 0; i < MAX_BULLETS; i++)
    {
        gaBulletInfo[i].m_bBulletActive = false;
        gaBulletInfo[i].m_eBulletType = WEAPONTYPE_PISTOL;
        gaBulletInfo[i].m_fTimeExpires = 0;
        gaBulletInfo[i].m_pEntBulletOwner = NULL;
    }
}

bool CBulletInfo::AddBullet(CEntity* pEntBulletOwner, eWeaponType BulletType, CVector vecInitialPosition, CVector vecInitialVelocity)
{
    int32 i = 0;

    // the limit first: read before it, the compiler takes the index as in range and leaves the limit out
    while (i < MAX_BULLETS && gaBulletInfo[i].m_bBulletActive)
    {
        i++;
    }

    if (i == MAX_BULLETS)
        return false;

    gaBulletInfo[i].m_pEntBulletOwner = pEntBulletOwner;
    gaBulletInfo[i].m_eBulletType = BulletType;
    gaBulletInfo[i].m_nBulletDamage = CWeaponInfo::GetWeaponInfo(BulletType, WEAPONSKILL_STD)->GetWeaponDamage();
    gaBulletInfo[i].m_vecPosition = vecInitialPosition;
    gaBulletInfo[i].m_vecVelocity = vecInitialVelocity;
    gaBulletInfo[i].m_fTimeExpires = CTimer::GetTimeInMilliseconds() + BULLET_LIFETIME;
    gaBulletInfo[i].m_bBulletActive = true;

    return true;
}

// sa-mp: bullets live out to +-20000, not the world size
#define BULLET_WORLD_HALF_SIZE 20000.0f

void CBulletInfo::Update()
{
    bool bHit;
    CColPoint colPoint;
    CEntity* pHitEntity = NULL;
    CVector vecStartCoord, vecEndCoord;
    CPed* pHitPed;

    for (int32 i = 0; i < MAX_BULLETS; i++)
    {
        CBulletInfo* pBullet = &gaBulletInfo[i];

        if (pBullet->m_pEntBulletOwner)
        {
            if (pBullet->m_pEntBulletOwner->GetType() == ENTITY_TYPE_PED && !((CPed*)pBullet->m_pEntBulletOwner)->IsPointerValid())
                pBullet->m_pEntBulletOwner = NULL;
        }

        if (!pBullet->m_bBulletActive)
            continue;

        // an expired bullet still travels this one last step
        if (CTimer::GetTimeInMilliseconds() > pBullet->m_fTimeExpires)
            pBullet->m_bBulletActive = false;

        vecStartCoord = pBullet->m_vecPosition;
        vecEndCoord = pBullet->m_vecPosition + pBullet->m_vecVelocity * (CTimer::GetTimeStep() * 0.5f);

        if (vecEndCoord.x <= -BULLET_WORLD_HALF_SIZE || vecEndCoord.x >= BULLET_WORLD_HALF_SIZE || vecEndCoord.y <= -BULLET_WORLD_HALF_SIZE ||
            vecEndCoord.y >= BULLET_WORLD_HALF_SIZE)
        {
            pBullet->m_bBulletActive = false;
            continue;
        }

        CWorld::bIncludeDeadPeds = true;
        CWorld::bIncludeCarTyres = true;
        CWorld::bIncludeBikers = true;
        CWorld::pIgnoreEntity = pBullet->m_pEntBulletOwner;
        ShotLineBegin(vecStartCoord, vecEndCoord);
        bHit = CWorld::ProcessLineOfSight(vecStartCoord, vecEndCoord, colPoint, pHitEntity, true, true, true, true, true, false, false, true);
        if (ShotLineEnd(vecStartCoord, colPoint, pHitEntity))
            bHit = false;
        if (bHit)
        {
            CWeapon::CheckForShootingVehicleOccupant(&pHitEntity, &colPoint, pBullet->m_eBulletType, vecStartCoord, vecEndCoord);

            if (pHitEntity->GetIsTypePed())
            {
                pHitPed = (CPed*)pHitEntity;

                if (pHitPed->GetPedState() != PED_DIE && pHitPed->GetPedState() != PED_DEAD && pHitPed != pBullet->m_pEntBulletOwner)
                {
                    CVector2D vec2DHit = pHitPed->GetPosition() - colPoint.GetPosition();
                    uint8 nDirn = pHitPed->GetLocalDirection(vec2DHit);

                    CWeapon::GenerateDamageEvent(pHitPed, pBullet->m_pEntBulletOwner, pBullet->m_eBulletType, pBullet->m_nBulletDamage, (ePedPieceTypes)colPoint.GetPieceTypeB(),
                                                 nDirn);

                    vecEndCoord = colPoint.GetPosition();
                }

                g_fx.AddBlood(colPoint.GetPosition(), colPoint.GetNormal(), 8, pHitPed->m_lightingFromCollision);

                if (pHitPed->GetPedState() == PED_DEAD)
                {
                    CAnimBlendAssociation* pNewAnim;
                    if (RpAnimBlendClumpGetFirstAssociation((rw::Clump*)pHitPed->m_pRwObject, ABA_FLAG_USER4))
                        pNewAnim = CAnimManager::BlendAnimation((rw::Clump*)pHitPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_HIT_FLOOR_FRONT, 8.0f);
                    else
                        pNewAnim = CAnimManager::BlendAnimation((rw::Clump*)pHitPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_HIT_FLOOR, 8.0f);

                    if (pNewAnim)
                    {
                        pNewAnim->SetCurrentTime(0.0f);
                        pNewAnim->SetFlag(ABA_FLAG_ISPLAYING);
                        pNewAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
                    }
                }

                vecEndCoord = colPoint.GetPosition();
            }
            else if (pHitEntity->GetIsTypeVehicle())
            {
                // a ped doesn't damage the vehicle it's attached to (standing on it)
                if (!(pBullet->m_pEntBulletOwner && pBullet->m_pEntBulletOwner->GetIsTypePed() && ((CPed*)pBullet->m_pEntBulletOwner)->m_pAttachToEntity == pHitEntity))
                {
                    if (colPoint.GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL && colPoint.GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
                    {
                        ((CVehicle*)pHitEntity)->BurstTyre(colPoint.GetPieceTypeB(), true);
                        g_fx.AddTyreBurst(colPoint.GetPosition(), colPoint.GetNormal());
                    }
                    else
                    {
                        ((CVehicle*)pHitEntity)->InflictDamage(pBullet->m_pEntBulletOwner, pBullet->m_eBulletType, pBullet->m_nBulletDamage, colPoint.GetPosition());

                        if (pBullet->m_eBulletType == WEAPONTYPE_FLAMETHROWER)
                            gFireManager.StartFire(pHitEntity, pBullet->m_pEntBulletOwner, FIRE_DEFAULT_SIZE, 1, FIRE_ENTITY_BURN_TIME, FIRE_DEFAULT_GENERATIONS);
                        else if (TheCamera.IsSphereVisible(colPoint.GetPosition(), 1.0f))
                        {
                            float lightMult = CColTriangle::CalculateLighting(colPoint.GetLightingB(), 0.5f);
                            g_fx.AddBulletImpact(colPoint.GetPosition(), colPoint.GetNormal(), colPoint.GetSurfaceTypeB(), 8, lightMult);
                        }
                    }
                }
            }
            else
            {
                if (TheCamera.IsSphereVisible(colPoint.GetPosition(), 1.0f))
                {
                    float lightMult = CColTriangle::CalculateLighting(colPoint.GetLightingB(), 0.5f);
                    g_fx.AddBulletImpact(colPoint.GetPosition(), colPoint.GetNormal(), colPoint.GetSurfaceTypeB(), 8, lightMult);
                }

                if (!(pBullet->m_pEntBulletOwner && pBullet->m_pEntBulletOwner->GetIsTypePed() && ((CPed*)pBullet->m_pEntBulletOwner)->m_pAttachToEntity == pHitEntity))
                {
                    if (pHitEntity->GetIsTypeObject())
                    {
                        CObject* pObj = (CObject*)pHitEntity;

                        if (pObj->m_nCollisionDamageEffect >= D_EFFECT_BREAKABLE)
                        {
                            if (pObj->m_pObjectInfo->m_gunBreakMode == 1)
                                pObj->ObjectDamage(WEAPON_SMASH_DAMAGE, &colPoint.GetPosition(), &colPoint.GetNormal(), pBullet->m_pEntBulletOwner, pBullet->m_eBulletType);
                            else if (pObj->m_pObjectInfo->m_gunBreakMode == 2)
                                pObj->ObjectDamage(pObj->m_pObjectInfo->m_smashMult * WEAPON_SMASH_DAMAGE, &colPoint.GetPosition(), &colPoint.GetNormal(),
                                                   pBullet->m_pEntBulletOwner, pBullet->m_eBulletType);

                            // original bug (probably): no `else` as in CWeapon::DoBulletImpact, so an object that
                            // breaks by gun break mode 1 or 2 takes this damage too
                            pObj->ObjectDamage(WEAPON_OBJECT_HIT_DAMAGE, &colPoint.GetPosition(), &colPoint.GetNormal(), pBullet->m_pEntBulletOwner, pBullet->m_eBulletType);
                        }
                        else if (!pObj->m_nPhysicalFlags.bInfiniteMass && pObj->m_pObjectInfo->m_fCollisionDamageMultiplier < 99.9f)
                        {
                            if (pObj->GetIsStatic() && pObj->m_pObjectInfo->m_fUprootLimit <= 0.0f)
                            {
                                pObj->SetIsStatic(false);
                                pObj->AddToMovingList();
                            }

                            if (!pObj->GetIsStatic())
                                pObj->ApplyMoveForce(-7.5f * colPoint.GetNormal());

                            pObj->ObjectDamage(WEAPON_OBJECT_HIT_DAMAGE, &colPoint.GetPosition(), &colPoint.GetNormal(), pBullet->m_pEntBulletOwner, pBullet->m_eBulletType);
                        }
                        else
                            pObj->ObjectDamage(WEAPON_OBJECT_HIT_DAMAGE, &colPoint.GetPosition(), &colPoint.GetNormal(), pBullet->m_pEntBulletOwner, pBullet->m_eBulletType);
                    }
                }
            }

            if (pBullet->m_eBulletType == WEAPONTYPE_SNIPERRIFLE)
            {
                CVector vBulletPath = vecEndCoord - vecStartCoord;
                vBulletPath.Normalise();
                float fDotP = DotProduct(vBulletPath, colPoint.GetNormal());

                if (fDotP < 0.0f)
                {
                    float fAngleOfIncidence = RADTODEG(CMaths::ASin(-fDotP));
                    AudioEngine.ReportBulletHit(pHitEntity, colPoint.GetSurfaceTypeB(), colPoint.GetPosition(), fAngleOfIncidence);
                }
            }

            CGlass::WasGlassHitByBullet(pHitEntity, colPoint.GetPosition());
        }

        CWorld::bIncludeDeadPeds = false;
        CWorld::bIncludeCarTyres = false;
        CWorld::bIncludeBikers = false;
        CWorld::pIgnoreEntity = NULL;

        if (pBullet->m_eBulletType == WEAPONTYPE_SNIPERRIFLE)
        {
            PlayerSniperBulletStart = pBullet->m_vecPosition;
            PlayerSniperBulletEnd = vecEndCoord;
        }

        pBullet->m_vecPosition = vecEndCoord;

        if (pHitEntity)
            pBullet->m_bBulletActive = false;
    }
}
