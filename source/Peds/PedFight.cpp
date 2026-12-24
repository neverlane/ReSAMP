#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/RpAnimBlend.h"
#include "../Collision/ColPoint.h"
#include "Ped.h"
#include "Tasks/TaskAttack.h"

// for KillPedWithCar
#include "../Audio/GameAudioEvents.h"
#include "../Audio/GlobalSpeechContexts.h"
#include "../Collision/ColModel.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/World/VisibilityPlugins.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Vehicles/Vehicle.h"
#include "Events/Events.h"
#include "Input/Pad.h"
#include "PedIntelligence.h"
#include "Player.h"

rw::Clump* pNastyClump;
// nothing reads these two arrays
float gaUnusedFightFloats[5] = {1.2f, 0.95f, 1.4f, 2.0f, 2.7f};
// the fight and weapon group anims and moves, without ANIM_STD_DETONATE and ANIM_STD_WEAPON_2IDLE
int32 gaUnusedFightAnims[2][17] = {
    {ANIM_MELEE_ATTACK_1, ANIM_MELEE_ATTACK_2, ANIM_MELEE_ATTACK_3, ANIM_MELEE_GROUND, ANIM_MELEE_RUNNING, ANIM_MELEE_HIT_1, ANIM_MELEE_HIT_2, ANIM_MELEE_HIT_3, ANIM_MELEE_BLOCK,
     ANIM_MELEE_IDLE, ANIM_WEAPON_ATTACK, ANIM_WEAPON_ATTACK_CROUCH, ANIM_WEAPON_RELOAD, ANIM_WEAPON_RELOAD_CROUCH, ANIM_WEAPON_THROW_START, ANIM_WEAPON_THROW_LO,
     ANIM_WEAPON_THROW_HI},
    {ANIM_STD_MELEE_FWD, ANIM_STD_MELEE_LEFT, ANIM_STD_MELEE_BACK, ANIM_STD_MELEE_RIGHT, ANIM_STD_FIGHT_SHUFFLE_F, ANIM_STD_FIGHT_SHUFFLE_B, ANIM_STD_FIGHT_2IDLE,
     ANIM_STD_WEAPON_STANCE, ANIM_STD_WEAPON_FWD, ANIM_STD_WEAPON_LEFT, ANIM_STD_WEAPON_BACK, ANIM_STD_WEAPON_RIGHT, ANIM_STD_WEAPON_CROUCH, ANIM_STD_WEAPON_CROUCH_FWD,
     ANIM_STD_WEAPON_CROUCH_LEFT, ANIM_STD_WEAPON_CROUCH_BACK, ANIM_STD_WEAPON_CROUCH_RIGHT},
};

rw::Object* SetPedAtomicVisibilityCB(rw::Object* pObject, void* pData)
{
    if (pData == NULL)
        pObject->flags = 0;
    return pObject;
}

rw::Frame* RecurseFrameChildrenVisibilityCB(rw::Frame* pFrame, void* pData)
{
    FORLIST(lnk, pFrame->objectList) if (!SetPedAtomicVisibilityCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), pData)) break;
    pFrame->forAllChildren(RecurseFrameChildrenVisibilityCB, NULL);
    return pFrame;
}

rw::Object* CloneAtomicToFrameCB(rw::Object* pObject, void* pData)
{
    rw::Atomic* pCurrentAtomic;
    pCurrentAtomic = ((rw::Atomic*)pObject)->clone();
    pCurrentAtomic->setFrame((rw::Frame*)pData);
    pNastyClump->addAtomic(pCurrentAtomic);
    CVisibilityPlugins::SetAtomicRenderCallback(pCurrentAtomic, NULL);
    return pObject;
}

rw::Frame* RecurseFrameChildrenToCloneCB(rw::Frame* pFrame, void* pData)
{
    rw::Frame* pParentCloneFrame = (rw::Frame*)pData;
    rw::Frame* pNewCloneFrame = rw::Frame::create();
    pParentCloneFrame->addChild(pNewCloneFrame);
    rw::Matrix* pMatrix = (&pFrame->matrix);
    pNewCloneFrame->transform(pMatrix, rw::COMBINEREPLACE);
    FORLIST(lnk, pFrame->objectList) if (!CloneAtomicToFrameCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), pNewCloneFrame)) break;
    pFrame->forAllChildren(RecurseFrameChildrenToCloneCB, pNewCloneFrame);
    return pNewCloneFrame;
}

void CPed::RemoveBodyPart(int32 index, int8 dirn)
{
    if (m_aPedFrames[index]->pFrame == NULL)
        return;

    m_nPedFlags.bRemoveHead = true;
    m_nLimbRemoveIndex = index;
}

void CPed::RemoveWeaponAnims(int32 nWeaponType, float fBlendDelta)
{
    CAnimBlendAssociation* pAnim;
    bool bFoundNonPartial = false;

    for (int32 i = 0; i < 34; i++)
    {
        pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pRwObject, ANIM_WEAPON_ATTACK);
        if (pAnim)
        {
            pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            if (pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
                pAnim->SetBlendDelta(fBlendDelta);
            else
                bFoundNonPartial = true;
        }
    }

    if (bFoundNonPartial)
        CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, m_motionAnimGroup, ANIM_STD_IDLE, -fBlendDelta);
}

uint8 CPed::IsPedHeadAbovePos(float fTestHeight)
{
    CVector vec(0.0f, 0.0f, 0.0f);
    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)m_pRwObject);
    int32 bone = pHierarchy->getIndex(m_aPedFrames[PED_HEAD]->boneTag);
    rw::Matrix* pMatrix = pHierarchy->matrices + bone;
    rw::V3d::transformPoints((rw::V3d*)&vec, (rw::V3d*)&vec, 1, pMatrix);

    if (vec.z > GetPosition().z + fTestHeight)
        return true;
    return false;
}

void CPed::KillPedWithCar(CVehicle* pVehicle, float fImpulse, bool bAddAnims)
{
    const float fCarriedSpeedMult = 0.9f;
    int nActiveTaskType = CTaskTypes::TASK_NONE;
    if (GetPedIntelligence()->GetTaskActiveSimplest())
        nActiveTaskType = GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType();

    if (nActiveTaskType == CTaskTypes::TASK_SIMPLE_FALL || nActiveTaskType == CTaskTypes::TASK_SIMPLE_DIE)
    {
        if (m_pNOCollisionVehicle == NULL || pVehicle->GetStatus() == STATUS_PLAYER)
            m_pNOCollisionVehicle = pVehicle;
        return;
    }
    else if (nActiveTaskType == CTaskTypes::TASK_SIMPLE_DEAD)
        return;

    if (m_pEntityStandingOn && m_pEntityStandingOn->GetIsTypeVehicle())
    {
        if (((CVehicle*)m_pEntityStandingOn)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            return;
        if (IsPlayer())
            return;
    }
    else if (m_pMyVehicle && m_pMyVehicle == pVehicle && (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE))
        return;

    CVector vecDelta = GetPosition() - pVehicle->GetPosition();
    AnimationId nAnim = ANIM_STD_NUM;
    float fAnimBlendSpeed = 8.0f;
    float fAnimPlaySpeed = 1.0f;
    bool bApplyForceToVehicle = false;

    if (fImpulse > 12.0f && !IsPlayer())
    {
        uint8 nUDLR = 0;
        uint8 nForceUD = CGeneral::GetRandomNumber() & 3;
        eWeaponType nHitType = WEAPONTYPE_RAMMEDBYCAR;

        if (pVehicle == FindPlayerVehicle())
        {
            uint8 nFreq = MIN(250.0f, pVehicle->m_vecMoveSpeed.Magnitude() * 100.0f * 2000.0f / pVehicle->m_fMass + 80.0f);
            uint16 nLength = 40000 / nFreq;
            CPad::GetPad(0)->StartShake(nLength, nFreq, 0);
        }

        SetIsStanding(false);

        CVector2D dir2d(-pVehicle->m_vecMoveSpeed.x, -pVehicle->m_vecMoveSpeed.y);
        int32 dirOffset = GetLocalDirection(dir2d);

        float fCarRightSize = pVehicle->GetColModel().GetBoundBox().m_vecMax.x;
        float fPedSidePos = DotProduct(vecDelta, pVehicle->GetMatrix().GetRight());
        float fPedRelativeHeight = DotProduct(vecDelta, pVehicle->GetMatrix().GetUp());

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            nUDLR = 2;
            nHitType = WEAPONTYPE_RUNOVERBYCAR;
            m_vecMoveSpeed = pVehicle->m_vecMoveSpeed * fCarriedSpeedMult;
            m_vecMoveSpeed.z = 0.0f;
            if (dirOffset == 1 || dirOffset == 3)
                dirOffset = 2;
            pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
        }
        else if (DotProduct(pVehicle->m_vecMoveSpeed, pVehicle->GetMatrix().GetForward()) < 0.0f)
        {
            pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
        }
        else
        {
            if (ABS(fPedSidePos) > fCarRightSize * 0.99f)
            {
                if (fPedSidePos > 0.0f)
                    nUDLR = 4;
                else
                    nUDLR = 3;

                if (CMaths::Abs(DotProduct(vecDelta, pVehicle->GetMatrix().GetForward())) < pVehicle->GetColModel().GetBoundBox().m_vecMax.y * 0.85f)
                {
                    nHitType = WEAPONTYPE_RUNOVERBYCAR;
                    m_vecMoveSpeed = pVehicle->m_vecMoveSpeed * fCarriedSpeedMult;
                    m_vecMoveSpeed.z = 0.0f;
                    if (dirOffset == 1 || dirOffset == 3)
                        dirOffset = 2;
                }

                pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
            }
            else if ((nForceUD == 0 || (fPedRelativeHeight > 0.1f && nForceUD > 1)) && !(pVehicle->pHandling->mFlags & 8))
            {
                nUDLR = 1;
                float fVehicleFront = pVehicle->GetColModel().GetBoundBox().m_vecMax.y;
                float fVehicleRear = pVehicle->GetColModel().GetBoundBox().m_vecMin.y;
                float fVehicleTop = pVehicle->GetColModel().GetBoundBox().m_vecMax.z;

                if (pVehicle->GetMatrix().GetForward().z < -0.2f)
                {
                    fVehicleTop = (pVehicle->GetPosition() + fVehicleTop * pVehicle->GetMatrix().GetUp() + fVehicleRear * pVehicle->GetMatrix().GetForward()).z;
                    fVehicleRear = fVehicleFront - fVehicleRear;
                }
                else if (pVehicle->GetMatrix().GetForward().z > 0.1f)
                {
                    fVehicleTop = (pVehicle->GetPosition() + fVehicleTop * pVehicle->GetMatrix().GetUp() + fVehicleFront * pVehicle->GetMatrix().GetForward()).z;
                    fVehicleRear = fVehicleFront;
                    if (fVehicleTop - GetPosition().z > 0.0f)
                    {
                        GetMatrix().tz += (fVehicleTop - GetPosition().z) * 0.5f;
                        fVehicleTop += (fVehicleTop - GetPosition().z) * 0.25f;
                    }
                }
                else
                {
                    fVehicleTop = (pVehicle->GetPosition() + fVehicleTop * pVehicle->GetMatrix().GetUp()).z;
                    fVehicleRear = pVehicle->GetColModel().GetBoundBox().m_vecMax.y;
                }

                float fRiseTime = fVehicleRear / pVehicle->m_vecMoveSpeed.Magnitude();
                float fReqRiseSpeed = (fVehicleTop - GetPosition().z) / fRiseTime;
                fReqRiseSpeed *= (CGeneral::GetRandomNumber() & 255) * 0.002 + 1.5;
                vecDelta = pVehicle->GetMoveSpeed();
                vecDelta.Normalise();
                vecDelta = fReqRiseSpeed * 0.2f * vecDelta;
                vecDelta.z += fReqRiseSpeed;
                m_vecMoveSpeed = vecDelta;

                dirOffset += 2;
                if (dirOffset > 3)
                    dirOffset -= 4;

                if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    CPhysical* pBonnet = ((CAutomobile*)pVehicle)->RemoveBonnetInPedCollision();
                    if (pBonnet)
                    {
                        if (CGeneral::GetRandomNumber() & 1)
                            pBonnet->SetMoveSpeed(GetMoveSpeed() + 0.1f * pVehicle->GetMatrix().GetRight() + 0.5f * pVehicle->GetMatrix().GetUp());
                        else
                            pBonnet->SetMoveSpeed(GetMoveSpeed() - 0.1f * pVehicle->GetMatrix().GetRight() + 0.5f * pVehicle->GetMatrix().GetUp());
                        pBonnet->ApplyTurnForce(10.0f * pVehicle->GetMatrix().GetUp(), pVehicle->GetMatrix().GetForward());
                    }
                }

                vecDelta = GetPosition() - pVehicle->GetPosition();
                pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_BOUNCE, 0.0f);
            }
            else
            {
                nUDLR = 2;
                nHitType = WEAPONTYPE_RUNOVERBYCAR;
                m_vecMoveSpeed = pVehicle->m_vecMoveSpeed * fCarriedSpeedMult;
                m_vecMoveSpeed.z = 0.0f;
                if (dirOffset == 1 || dirOffset == 3)
                    dirOffset = 2;
                pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
            }
        }

        CPedDamageResponseCalculator damageResponseCalculator(pVehicle, 1000.0f, nHitType, PED_SPHERE_CHEST, false);
        CEventDamage event(pVehicle, CTimer::GetTimeInMilliseconds(), nHitType, PED_SPHERE_CHEST, dirOffset, false, m_nPedFlags.bInVehicle);

        uint8 nRand = CGeneral::GetRandomNumber() & 3;
        switch (dirOffset)
        {
            case 0:
                if (nUDLR == 3 && nRand > 1)
                    nAnim = ANIM_STD_HIGHIMPACT_LEFT;
                else if (nUDLR == 4 && nRand > 1)
                    nAnim = ANIM_STD_HIGHIMPACT_RIGHT;
                else
                    nAnim = ANIM_STD_HIGHIMPACT_FRONT;
                break;
            case 1:
                nAnim = ANIM_STD_SPINFORWARD_LEFT;
                break;
            case 2:
                if (nUDLR == 3 && nRand > 1)
                    nAnim = ANIM_STD_SPINFORWARD_LEFT;
                else if (nUDLR == 4 && nRand > 1)
                    nAnim = ANIM_STD_SPINFORWARD_RIGHT;
                else
                    nAnim = ANIM_STD_HIGHIMPACT_BACK;
                break;
            case 3:
                nAnim = ANIM_STD_SPINFORWARD_RIGHT;
                break;
        }

        if (event.AffectsPed(this))
        {
            if (nHitType == WEAPONTYPE_RAMMEDBYCAR)
                fAnimBlendSpeed = pVehicle->m_vecMoveSpeed.Magnitude() * 8.0f + 4.0f;
            else
            {
                fAnimBlendSpeed = pVehicle->m_vecMoveSpeed.Magnitude() * 12.0f + 4.0f;
                fAnimPlaySpeed = pVehicle->m_vecMoveSpeed.Magnitude() * 16.0f + 1.0;
            }

            damageResponseCalculator.ComputeDamageResponse(this, event.GetDamageResponseData(), true);
            event.SetAnimInfo(ANIM_STD_PED, nAnim, fAnimBlendSpeed, fAnimPlaySpeed);
            if (bAddAnims)
            {
                CAnimBlendAssociation* pAnim = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, ANIM_STD_PED, nAnim, fAnimBlendSpeed);
                pAnim->SetSpeed(fAnimPlaySpeed);
                event.SetAnimAdded();
            }
            GetPedIntelligence()->AddEvent(event, false);

            if (m_pNOCollisionVehicle == NULL)
                m_pNOCollisionVehicle = pVehicle;

            if (nUDLR == 1)
                m_nPedFlags.bKnockedUpIntoAir = true;
            else
                m_nPedFlags.bKnockedUpIntoAir = false;

            GetPedIntelligence()->GetCollisionScanner()->SetHitByCar();
        }
        else
            m_nPedFlags.bKnockedUpIntoAir = false;

        Say(CONTEXT_GLOBAL_PAIN_DEATH_HIGH, 0, 1.0f, false, false, false);
        bApplyForceToVehicle = true;
    }
    else if ((m_vecDamageNormal.z < -0.8f && fImpulse > 3.0f) || (fImpulse > 6.0f && (!IsPlayer() || fImpulse > 10.0f)))
    {
        SetIsStanding(false);

        CVector2D dir2d(-pVehicle->m_vecMoveSpeed.x, -pVehicle->m_vecMoveSpeed.y);
        int32 dirOffset = GetLocalDirection(dir2d);

        float fDamage = 30.0f;
        if (IsPlayer() && pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
            fDamage = 150.0f;

        CPedDamageResponseCalculator damageResponseCalculator(pVehicle, fDamage, WEAPONTYPE_RAMMEDBYCAR, PED_SPHERE_CHEST, false);
        CEventDamage event(pVehicle, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_RAMMEDBYCAR, PED_SPHERE_CHEST, dirOffset, false, m_nPedFlags.bInVehicle);
        nAnim = (AnimationId)(ANIM_STD_HIGHIMPACT_FRONT + dirOffset);

        bool bAffectsPed = false;
        if (event.AffectsPed(this))
        {
            bAffectsPed = true;
            damageResponseCalculator.ComputeDamageResponse(this, event.GetDamageResponseData(), true);
            event.SetAnimInfo(ANIM_STD_PED, nAnim, 8.0f, 1.0f);
            if (bAddAnims)
            {
                CAnimBlendAssociation* pAnim = CAnimManager::BlendAnimation((rw::Clump*)m_pRwObject, ANIM_STD_PED, nAnim, 8.0f);
                pAnim->SetSpeed(1.0f);
                event.SetAnimAdded();
            }
            GetPedIntelligence()->AddEvent(event, false);

            if (!IsPlayer() || m_nFlags.bHasHitWall || pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN || m_vecDamageNormal.z < -0.8f)
                m_pNOCollisionVehicle = pVehicle;
            GetPedIntelligence()->GetCollisionScanner()->SetHitByCar();
        }

        m_nPedFlags.bKnockedUpIntoAir = false;

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            if (m_nFlags.bHasHitWall)
                m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            else
            {
                CVector vecTrainMove = pVehicle->GetMoveSpeed();
                vecTrainMove.Normalise();
                m_vecMoveSpeed -= vecTrainMove * DotProduct(m_vecMoveSpeed, vecTrainMove);
                m_vecMoveSpeed += pVehicle->m_vecMoveSpeed * 0.3f;
            }
        }
        else if (!m_nFlags.bHasHitWall)
            m_vecMoveSpeed = pVehicle->m_vecMoveSpeed * 0.75f;
        m_vecMoveSpeed.z = 0.0f;

        pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_KNOCK_DOWN, 0.0f);

        Say(CONTEXT_GLOBAL_PAIN_LOW, 0, 1.0f, false, false, false);
        bApplyForceToVehicle = true;
    }

    static const float fScaleMass = 1600.0f;
    static const float fScaleImpact = -0.5f;
    static const float fScaleImpactBikes = -0.75f;
    static const float fScaleOffset = 0.25f;

    if (bApplyForceToVehicle)
    {
        vecDelta -= DotProduct(vecDelta, pVehicle->GetMatrix().GetUp()) * pVehicle->GetMatrix().GetUp();
        CVector vecImpact = vecDelta;
        vecImpact.Normalise();
        float fImpactSpeed = DotProduct(vecImpact, pVehicle->m_vecMoveSpeed);
        if (!m_nPedFlags.bKnockedUpIntoAir)
            vecImpact.z -= 0.2f;

        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            fImpactSpeed *= fScaleImpactBikes;
        else
            fImpactSpeed *= fScaleImpact;
        pVehicle->ApplyForce(CMaths::Min(pVehicle->m_fMass, fScaleMass) * fImpactSpeed * CMaths::Min(1.0f, pVehicle->m_fMass / fScaleMass) * vecImpact, vecDelta * fScaleOffset,
                             true);
    }
}
