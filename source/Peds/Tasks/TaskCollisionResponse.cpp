#include "TaskCollisionResponse.h"

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimManager.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Audio/GameAudioEvents.h"
#include "../../Collision/ColSphere.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Vehicles/Automobile.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/World.h"
#include "../Events/EventGroup.h"
#include "../Events/Events.h"
#include "../Input/Pad.h"
#include "../Ped.h"
#include "../PedGeometryAnalyser.h"
#include "../PedIntelligence.h"
#include "../Route.h"
#include "../Wanted.h"
#include "TaskAnims.h"
#include "TaskBasic.h"
#include "TaskCar.h"
#include "TaskCarUtils.h"
#include "TaskGoTo.h"
#include "TaskJumpFall.h"
#include "TaskManager.h"

const float CTaskComplexHitPedWithCar::ms_iDownTime = 1000.0f;
const float CTaskComplexHitPedWithCar::ms_fMinDamageImpulse = 6.0f;
const float CTaskComplexHitPedWithCar::ms_fMinDieImpulse = 12.0f;
const float CTaskComplexHitPedWithCar::ms_fMinPlayerDamageImpulse = 10.0f;
const float CTaskComplexHitPedWithCar::ms_fMinPlayerDieImpulse = 20.0f;

const float CTaskSimpleKillPedWithCar::ms_fDamage = 1000.0f;

const float CTaskSimpleHurtPedWithCar::ms_fDamage = 30.0f;

CTaskSimpleHitHead::CTaskSimpleHitHead() : CTaskSimple(), m_bIsFinished(false), m_pAnim(NULL) {}

CTaskSimpleHitHead::~CTaskSimpleHitHead()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleHitHead::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        return true;
    }
    if (m_pAnim)
        m_pAnim->SetBlendDelta(-4.0f);
    return false;
}

bool CTaskSimpleHitHead::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pAnim)
        StartAnim(pPed);
    return m_bIsFinished;
}

void CTaskSimpleHitHead::StartAnim(CPed* pPed)
{
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_HIT_WALL, 8.0f);
    m_pAnim->SetFinishCallback(FinishAnimHitHeadCB, this);
}

void CTaskSimpleHitHead::FinishAnimHitHeadCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleHitHead* p = (CTaskSimpleHitHead*)pData;
    p->m_pAnim = NULL;
    p->m_bIsFinished = true;
}

CTaskSimpleEvasiveStep::CTaskSimpleEvasiveStep(CEntity* pTargetEntity) : CTaskSimple(), m_pTargetEntity(pTargetEntity), m_pAnim(NULL), m_bIsFinished(false)
{
    if (m_pTargetEntity)
        REGISTER_REFERENCE(m_pTargetEntity, &m_pTargetEntity);
}

CTaskSimpleEvasiveStep::~CTaskSimpleEvasiveStep()
{
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    if (m_pTargetEntity)
        CLEAN_UP_REFERENCE(m_pTargetEntity, &m_pTargetEntity);
}

bool CTaskSimpleEvasiveStep::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    return false;
}

bool CTaskSimpleEvasiveStep::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (!m_pTargetEntity)
        return true;
    if (!m_pAnim)
        StartAnim(pPed);
    return false;
}

void CTaskSimpleEvasiveStep::StartAnim(CPed* pPed)
{
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_EVADE_STEP, 8.0f);
    m_pAnim->ClearFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
    m_pAnim->SetFinishCallback(FinishAnimEvasiveStepCB, this);
}

void CTaskSimpleEvasiveStep::FinishAnimEvasiveStepCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleEvasiveStep* p = (CTaskSimpleEvasiveStep*)pData;
    p->m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
    if (p->m_pAnim->GetBlendDelta() >= 0.0f)
        p->m_pAnim->SetBlendDelta(-4.0f);
    p->m_bIsFinished = true;
    p->m_pAnim = NULL;
}

CTaskComplexEvasiveStep::CTaskComplexEvasiveStep(CEntity* pTargetEntity, const CVector& vMoveDir) : CTaskComplex(), m_pTargetEntity(pTargetEntity), m_vMoveDir(vMoveDir)
{
    if (m_pTargetEntity)
        REGISTER_REFERENCE(m_pTargetEntity, &m_pTargetEntity);
}

CTaskComplexEvasiveStep::~CTaskComplexEvasiveStep()
{
    if (m_pTargetEntity)
        CLEAN_UP_REFERENCE(m_pTargetEntity, &m_pTargetEntity);
}

float CTaskComplexEvasiveStep::ComputeTargetHeading() const
{
    float fTargetHeading = CMaths::GetRadianAngleBetweenPoints(-m_vMoveDir.x, -m_vMoveDir.y, 0.0f, 0.0f);
    return fTargetHeading;
}

CTask* CTaskComplexEvasiveStep::CreateSubTask(const int iSubTaskType) const
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
            pSubTask = new CTaskSimpleAchieveHeading(ComputeTargetHeading(), 2.0f, CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
            break;

        case CTaskTypes::TASK_SIMPLE_EVASIVE_STEP:
            pSubTask = new CTaskSimpleEvasiveStep(m_pTargetEntity);
            break;

        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTask* CTaskComplexEvasiveStep::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_EVASIVE_STEP);
            break;

        case CTaskTypes::TASK_SIMPLE_EVASIVE_STEP:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexEvasiveStep::CreateFirstSubTask(CPed* pPed)
{
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING);
}

CTask* CTaskComplexEvasiveStep::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

CTaskComplexHitPedWithCar::CTaskComplexHitPedWithCar(CVehicle* pVehicle, const float fImpulseMagnitude) :
    CTaskComplex(), m_pVehicle(pVehicle), m_fImpulseMagnitude(fImpulseMagnitude), m_iDownTime(ms_iDownTime)
{
    if (m_pVehicle)
        REGISTER_REFERENCE(m_pVehicle, (CEntity**)&m_pVehicle);
}

CTaskComplexHitPedWithCar::~CTaskComplexHitPedWithCar()
{
    if (m_pVehicle)
        CLEAN_UP_REFERENCE(m_pVehicle, (CEntity**)&m_pVehicle);
}

CTask* CTaskComplexHitPedWithCar::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_HURT_PED_WITH_CAR:
        {
            CTaskSimpleHurtPedWithCar* pTaskHurtPed = (CTaskSimpleHurtPedWithCar*)m_pSubTask;
            if (!pTaskHurtPed->WillKillPed())
                pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP);
            break;
        }

        case CTaskTypes::TASK_NONE:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;

        case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;

        case CTaskTypes::TASK_SIMPLE_HIT_BEHIND:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;

        case CTaskTypes::TASK_COMPLEX_EVASIVE_STEP:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;

        case CTaskTypes::TASK_SIMPLE_KILL_PED_WITH_CAR:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexHitPedWithCar::CreateSubTask(const int iSubTaskType)
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_KILL_PED_WITH_CAR:
            pSubTask = new CTaskSimpleKillPedWithCar(m_pVehicle, m_fImpulseMagnitude);
            break;
        case CTaskTypes::TASK_SIMPLE_HURT_PED_WITH_CAR:
            pSubTask = new CTaskSimpleHurtPedWithCar(m_pVehicle, m_fImpulseMagnitude);
            break;
        case CTaskTypes::TASK_COMPLEX_EVASIVE_STEP:
            pSubTask = new CTaskComplexEvasiveStep(m_pVehicle, m_vMoveDir);
            break;
        case CTaskTypes::TASK_SIMPLE_HIT_BEHIND:
            pSubTask = new CTaskSimpleHitFromBehind();
            break;
        case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
        {
            AnimationId animID;
            switch (m_iPedHitSide)
            {
                case 0:
                default:
                    animID = ANIM_STD_HIGHIMPACT_BACK;
                    break;
                case 2:
                    animID = ANIM_STD_HIGHIMPACT_FRONT;
                    break;
                case 1:
                    animID = ANIM_STD_HIGHIMPACT_LEFT;
                    break;
                case 3:
                    animID = ANIM_STD_HIGHIMPACT_RIGHT;
                    break;
            }
            pSubTask = new CTaskComplexFallAndGetUp(animID, ANIM_STD_PED, m_iDownTime);
            break;
        }
        case CTaskTypes::TASK_NONE:
            pSubTask = new CTaskSimpleNone();
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTask* CTaskComplexHitPedWithCar::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

CTask* CTaskComplexHitPedWithCar::CreateFirstSubTask(CPed* pPed)
{
    m_iPedHitSide = CPedGeometryAnalyser::ComputePedHitSide(*pPed, *m_pVehicle);
    if (HitKillsPed(pPed))
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_KILL_PED_WITH_CAR);
    if (HitHurtsPed(pPed))
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_HURT_PED_WITH_CAR);
    m_vMoveDir = ComputeEvasiveStepMoveDir(*pPed, m_pVehicle);
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_EVASIVE_STEP);
}

bool CTaskComplexHitPedWithCar::HitKillsPed(CPed* pPed) const
{
    const float fMinDieDamageImpulse = pPed->IsPlayer() ? ms_fMinPlayerDieImpulse : ms_fMinDieImpulse;
    const bool bReturnValue = m_fImpulseMagnitude > fMinDieDamageImpulse;
    return bReturnValue;
}

bool CTaskComplexHitPedWithCar::HitHurtsPed(CPed* pPed) const
{
    const float fMinDamageImpulse = pPed->IsPlayer() ? ms_fMinPlayerDamageImpulse : ms_fMinDamageImpulse;
    if (m_fImpulseMagnitude > fMinDamageImpulse)
        return true;
    else if (pPed->m_vecDamageNormal.z < -HIT_PED_VERT_DAMAGE_NORMAL_Z && m_fImpulseMagnitude > HIT_PED_MIN_VERT_DAMAGE_IMPULSE)
        return true;
    else
        return false;
}

CVector CTaskComplexHitPedWithCar::ComputeEvasiveStepMoveDir(const CPed& ped, CVehicle* pVehicle)
{
    CVector vecMoveDirn;
    switch (CPedGeometryAnalyser::ComputeEntityHitSide(ped, *pVehicle))
    {
        case 1:
            vecMoveDirn = pVehicle->GetMatrix().GetRight();
            vecMoveDirn *= -1.0f;
            break;
        case 2:
            vecMoveDirn = pVehicle->GetMatrix().GetForward();
            vecMoveDirn *= -1.0f;
            break;
        case 3:
            vecMoveDirn = pVehicle->GetMatrix().GetRight();
            break;
        case 0:
            vecMoveDirn = pVehicle->GetMatrix().GetForward();
            break;
    }
    return vecMoveDirn;
}

CTaskSimpleKillPedWithCar::CTaskSimpleKillPedWithCar(CVehicle* pVehicle, const float fImpulseMagnitude) :
    CTaskSimple(), m_pVehicle(pVehicle), m_fImpulseMagnitude(fImpulseMagnitude)
{
    if (m_pVehicle)
        REGISTER_REFERENCE(m_pVehicle, (CEntity**)&m_pVehicle);
}

CTaskSimpleKillPedWithCar::~CTaskSimpleKillPedWithCar()
{
    if (m_pVehicle)
        CLEAN_UP_REFERENCE(m_pVehicle, (CEntity**)&m_pVehicle);
}

void CTaskSimpleKillPedWithCar::SetPlayerPadJolt() const
{
    if (FindPlayerVehicle() == m_pVehicle)
    {
        const uint8 iFreq = MIN(KILL_PED_JOLT_MAX_FREQUENCY, m_pVehicle->m_vecMoveSpeed.Magnitude() * 100.0f * 2000.0f / m_pVehicle->m_fMass + KILL_PED_JOLT_MIN_FREQUENCY);
        const uint16 iLength = KILL_PED_JOLT_LENGTH_FREQUENCY / iFreq;
        CPad::GetPad(0)->StartShake(iLength, iFreq, 0);
    }
}

bool CTaskSimpleKillPedWithCar::ProcessPed(CPed* pPed)
{
    const CVector& vPedPos = pPed->GetPosition();
    const CVector& vVehPos = m_pVehicle->GetPosition();
    CVector vDiff;
    vDiff.FromSubtract(vPedPos, vVehPos);

    const CMatrix& mat = *m_pVehicle->m_pMat;
    const float fDistLat = DotProduct(vDiff, m_pVehicle->m_pMat->GetRight());
    const float fDistLong = DotProduct(vDiff, mat.GetForward());
    const float fDistVert = DotProduct(vDiff, mat.GetUp());

    const float fForwardSpeed = DotProduct(mat.GetForward(), m_pVehicle->m_vecMoveSpeed);

    const float fCarWidth = CModelInfo::GetColModel(m_pVehicle->GetModelIndex()).GetBoundBoxMax().x;
    const float fCarLengthToFront = CModelInfo::GetColModel(m_pVehicle->GetModelIndex()).GetBoundBoxMax().y;
    const float fCarLengthToBack = CModelInfo::GetColModel(m_pVehicle->GetModelIndex()).GetBoundBoxMin().y;
    const float fCarHeight = CModelInfo::GetColModel(m_pVehicle->GetModelIndex()).GetBoundBoxMax().z;

    int iPedHitSide = CPedGeometryAnalyser::ComputePedHitSide(*pPed, *m_pVehicle);

    int iPedPushDir;
    eWeaponType eHitType = WEAPONTYPE_RAMMEDBYCAR;
    if (CMaths::Abs(fDistLat) > fCarWidth * KILL_PED_WITH_CAR_SIDE_WIDTH_FRACTION)
    {
        if (fDistLat > 0.0f)
            iPedPushDir = KILL_PED_WITH_CAR_PUSH_RIGHT;
        else
            iPedPushDir = KILL_PED_WITH_CAR_PUSH_LEFT;

        const float fCarLength = fForwardSpeed > 0.0f ? fCarLengthToFront : fCarLengthToBack;
        if (CMaths::Abs(fDistLong) < CMaths::Abs(fCarLength * KILL_PED_WITH_CAR_RUN_OVER_LENGTH_FRACTION))
        {
            pPed->m_vecMoveSpeed = m_pVehicle->m_vecMoveSpeed * KILL_PED_WITH_CAR_RUN_OVER_SPEED_FRACTION;
            pPed->m_vecMoveSpeed.z = 0.0f;
            eHitType = WEAPONTYPE_RUNOVERBYCAR;
            m_pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
            if (iPedHitSide == 1 || iPedHitSide == 3)
                iPedHitSide = 0;
        }
    }
    else if (fDistVert > KILL_PED_WITH_CAR_KNOCK_UP_MIN_HEIGHT)
    {
        iPedPushDir = KILL_PED_WITH_CAR_PUSH_UP;
        eHitType = WEAPONTYPE_RAMMEDBYCAR;
        const CVector& vForward = mat.GetForward();
        const CVector& vUp = mat.GetUp();

        float fMaxHeight;
        float fLongDistanceToMaxHeightPoint;
        if (vForward.z < -KILL_PED_WITH_CAR_NOSE_DOWN_Z)
        {
            CVector vForwards;
            vForwards.FromMultiply(vForward, fCarLengthToBack);
            CVector vUpwards;
            vUpwards.FromMultiply(vUp, fCarHeight);
            CVector vTopPoint;
            vTopPoint.FromAdd(vForwards, vUpwards);
            vTopPoint += vVehPos;
            fMaxHeight = vTopPoint.z;
            fLongDistanceToMaxHeightPoint = fForwardSpeed > 0.0f ? fCarLengthToFront - fCarLengthToBack : -fCarLengthToBack;
        }
        else if (vForward.z > KILL_PED_WITH_CAR_NOSE_UP_Z)
        {
            CVector vForwards;
            vForwards.FromMultiply(vForward, fCarLengthToFront);
            CVector vUpwards;
            vUpwards.FromMultiply(vUp, fCarHeight);
            CVector vTopPoint;
            vTopPoint.FromAdd(vForwards, vUpwards);
            vTopPoint += vVehPos;
            fMaxHeight = vTopPoint.z;
            fLongDistanceToMaxHeightPoint = fForwardSpeed > 0.0f ? fCarLengthToFront : fCarLengthToFront - fCarLengthToBack;
        }
        else
        {
            CVector vUpwards;
            vUpwards.FromMultiply(vUp, fCarHeight);
            CVector vTopPoint = vUpwards;
            vTopPoint += vVehPos;
            fMaxHeight = vTopPoint.z;
            fLongDistanceToMaxHeightPoint = fForwardSpeed > 0.0f ? fCarLengthToFront : -fCarLengthToBack;
        }

        float fRiseTime = fLongDistanceToMaxHeightPoint / m_pVehicle->m_vecMoveSpeed.Magnitude();
        float fReqRiseSpeed = (fMaxHeight - pPed->GetPosition().z) / fRiseTime;

        CVector vRiseVelocity = m_pVehicle->m_vecMoveSpeed;
        vRiseVelocity.Normalise();
        vRiseVelocity *= fReqRiseSpeed;
        pPed->m_vecMoveSpeed = vRiseVelocity;

        DamageCarBonnet(pPed);
    }
    else
    {
        iPedPushDir = KILL_PED_WITH_CAR_PUSH_UNDER;
        eHitType = WEAPONTYPE_RUNOVERBYCAR;
        pPed->m_vecMoveSpeed = m_pVehicle->m_vecMoveSpeed * KILL_PED_WITH_CAR_RUN_OVER_SPEED_FRACTION;
        pPed->m_vecMoveSpeed.z = 0.0f;
        if (iPedHitSide == 1 || iPedHitSide == 3)
            iPedHitSide = 0;
        m_pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
    }

    CPedDamageResponseCalculator damageResponseCalculator(m_pVehicle, ms_fDamage, eHitType, PED_SPHERE_HEAD, false);
    CEventDamage event(m_pVehicle, CTimer::GetTimeInMilliseconds(), eHitType, PED_SPHERE_HEAD, iPedHitSide, false, pPed->m_nPedFlags.bInVehicle);
    switch (iPedPushDir)
    {
        case KILL_PED_WITH_CAR_PUSH_UNDER:
            event.SetHitZone(PED_SPHERE_HEAD);
            break;
        case KILL_PED_WITH_CAR_PUSH_UP:
            event.SetHitZone(PED_SPHERE_MIDSECTION);
            break;
        case KILL_PED_WITH_CAR_PUSH_LEFT:
            event.SetHitZone(PED_SPHERE_UPPERARM_L);
            break;
        case KILL_PED_WITH_CAR_PUSH_RIGHT:
            event.SetHitZone(PED_SPHERE_UPPERARM_R);
            break;
    }
    if (event.AffectsPed(pPed))
        damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
    else
        event.GetDamageResponseData().SetDamageCalculated();
    pPed->GetPedIntelligence()->AddEvent(event, false);
    SetPlayerPadJolt();
    pPed->SetIsStanding(false);
    if (iPedPushDir == KILL_PED_WITH_CAR_PUSH_UP)
        pPed->m_nPedFlags.bKnockedUpIntoAir = true;
    else
        pPed->m_nPedFlags.bKnockedUpIntoAir = false;

    CVector vForce = vDiff;
    vForce.Normalise();
    vForce *= MIN(1.0f, m_pVehicle->m_fMass / PED_WITH_CAR_FORCE_MASS) * -KILL_PED_WITH_CAR_PUSH_BACK_FORCE;
    m_pVehicle->ApplyMoveForce(vForce);
    return true;
}

void CTaskSimpleKillPedWithCar::DamageCarBonnet(const CPed* pPed) const
{
    if (m_pVehicle->GetVehicleType() != VEHICLE_TYPE_CAR)
        return;
    CPhysical* pBonnet = ((CAutomobile*)m_pVehicle)->RemoveBonnetInPedCollision();
    if (!pBonnet)
        return;
    if (CGeneral::GetRandomNumberInRange(0.0f, 1.0f) > 0.5f)
        pBonnet->SetMoveSpeed(pPed->m_vecMoveSpeed + BONNET_SIDE_SPEED * m_pVehicle->GetMatrix().GetRight() + BONNET_UP_SPEED * m_pVehicle->GetMatrix().GetUp());
    else
        pBonnet->SetMoveSpeed(pPed->m_vecMoveSpeed - BONNET_SIDE_SPEED * m_pVehicle->GetMatrix().GetRight() + BONNET_UP_SPEED * m_pVehicle->GetMatrix().GetUp());
    pBonnet->ApplyTurnForce(BONNET_TURN_FORCE * m_pVehicle->GetMatrix().GetUp(), m_pVehicle->GetMatrix().GetForward());
}

CTaskSimpleHurtPedWithCar::CTaskSimpleHurtPedWithCar(CVehicle* pVehicle, const float fImpulseMagnitude) :
    CTaskSimple(), m_pVehicle(pVehicle), m_fImpulseMagnitude(fImpulseMagnitude), m_bWillKillPed(false)
{
    if (m_pVehicle)
        REGISTER_REFERENCE(m_pVehicle, (CEntity**)&m_pVehicle);
}

CTaskSimpleHurtPedWithCar::~CTaskSimpleHurtPedWithCar()
{
    if (m_pVehicle)
        CLEAN_UP_REFERENCE(m_pVehicle, (CEntity**)&m_pVehicle);
}

bool CTaskSimpleHurtPedWithCar::ProcessPed(CPed* pPed)
{
    const int iPedHitDir = CPedGeometryAnalyser::ComputePedHitSide(*pPed, *m_pVehicle);
    CPedDamageResponseCalculator damageResponseCalculator(m_pVehicle, ms_fDamage, WEAPONTYPE_RAMMEDBYCAR, PED_SPHERE_CHEST, false);
    CEventDamage event(m_pVehicle, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_RAMMEDBYCAR, PED_SPHERE_CHEST, iPedHitDir, false, pPed->m_nPedFlags.bInVehicle);
    if (event.AffectsPed(pPed))
        damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
    m_bWillKillPed = event.GetDamageResponseData().m_bKilled;
    if (m_bWillKillPed)
        pPed->GetPedIntelligence()->AddEvent(event, false);
    pPed->SetIsStanding(false);
    pPed->m_nPedFlags.bKnockedUpIntoAir = false;
    pPed->m_vecMoveSpeed = m_pVehicle->m_vecMoveSpeed * HURT_PED_WITH_CAR_SPEED_FRACTION;
    pPed->m_vecMoveSpeed.z = 0.0f;
    CVector vForce;
    vForce.FromSubtract(pPed->GetPosition(), m_pVehicle->GetPosition());
    vForce.Normalise();
    vForce *= MIN(1.0f, m_pVehicle->m_fMass / PED_WITH_CAR_FORCE_MASS) * -HURT_PED_WITH_CAR_PUSH_BACK_FORCE;
    m_pVehicle->ApplyMoveForce(vForce);
    return true;
}

CTaskSimpleEvasiveDive::CTaskSimpleEvasiveDive(CVehicle* pTargetVehicle) : CTaskSimple(), m_bIsFinished(false), m_pTargetVehicle(pTargetVehicle), m_pAnim(NULL)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskSimpleEvasiveDive::~CTaskSimpleEvasiveDive()
{
    TIDYREF(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
    if (m_pAnim)
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleEvasiveDive::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
            m_pAnim->SetBlendDelta(-ANIM_INSTANT_BLEND_DELTA);
        return true;
    }
    if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
    {
        const CEventDamage* pDamageEvent = (const CEventDamage*)pEvent;
        if (pDamageEvent->GetInflictor() && pDamageEvent->GetInflictor()->GetType() == ENTITY_TYPE_VEHICLE &&
            (pDamageEvent->GetWeaponUsed() == WEAPONTYPE_RAMMEDBYCAR || pDamageEvent->GetWeaponUsed() == WEAPONTYPE_RUNOVERBYCAR))
            return true;
    }
    return false;
}

bool CTaskSimpleEvasiveDive::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (m_pAnim)
        return false;
    StartAnim(pPed);
    return false;
}

void CTaskSimpleEvasiveDive::StartAnim(CPed* pPed)
{
    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_EVADE_DIVE, 8.0f);
    m_pAnim->SetFinishCallback(FinishAnimEvasiveDiveCB, this);
}

void CTaskSimpleEvasiveDive::FinishAnimEvasiveDiveCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleEvasiveDive* p = (CTaskSimpleEvasiveDive*)pData;
    p->m_bIsFinished = true;
    p->m_pAnim = NULL;
}

CTaskComplexEvasiveDiveAndGetUp::CTaskComplexEvasiveDiveAndGetUp(CVehicle* pTargetVehicle, const int iUnconsciousTime, const CVector& vDiveDir, bool bAchieveHeadingFirst) :
    CTaskComplex(), m_pTargetVehicle(pTargetVehicle), m_iUnconsciousTime(iUnconsciousTime), m_vDiveDir(vDiveDir), m_bAchieveHeadingFirst(bAchieveHeadingFirst)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

CTaskComplexEvasiveDiveAndGetUp::~CTaskComplexEvasiveDiveAndGetUp()
{
    if (m_pTargetVehicle)
        CLEAN_UP_REFERENCE(m_pTargetVehicle, (CEntity**)&m_pTargetVehicle);
}

bool CTaskComplexEvasiveDiveAndGetUp::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    const bool b = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    if (b && iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_EVADE_DIVE);
        if (pAnim)
            pAnim->SetBlendDelta(-ANIM_INSTANT_BLEND_DELTA);
    }
    return b;
}

float CTaskComplexEvasiveDiveAndGetUp::ComputeTargetHeading() const
{
    float fTargetHeading = CMaths::GetRadianAngleBetweenPoints(m_vDiveDir.x, m_vDiveDir.y, 0.0f, 0.0f);
    return fTargetHeading;
}

CTask* CTaskComplexEvasiveDiveAndGetUp::CreateNextSubTask(CPed* pPed)
{
    CTask* pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_GET_UP:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED);
            break;
        case CTaskTypes::TASK_SIMPLE_PAUSE:
        {
            float fHeading = CMaths::LimitRadianAngle(pPed->m_fCurrentHeading) - (double)HALFPI;
            pPed->m_fCurrentHeading = fHeading;
            pPed->m_fDesiredHeading = fHeading;
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GET_UP);
            break;
        }
        case CTaskTypes::TASK_SIMPLE_EVASIVE_DIVE:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE);
            break;
        case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_EVASIVE_DIVE);
            break;
    }
    return pNextSubTask;
}

CTask* CTaskComplexEvasiveDiveAndGetUp::CreateFirstSubTask(CPed* pPed)
{
    if (m_bAchieveHeadingFirst)
        return CreateSubTask(CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING);
    return CreateSubTask(CTaskTypes::TASK_SIMPLE_EVASIVE_DIVE);
}

CTask* CTaskComplexEvasiveDiveAndGetUp::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}

CTask* CTaskComplexEvasiveDiveAndGetUp::CreateSubTask(const int iSubTaskType) const
{
    CTask* pSubTask = NULL;
    switch (iSubTaskType)
    {
        case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
            pSubTask = new CTaskSimpleAchieveHeading(ComputeTargetHeading(), 2.0f, CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
            break;
        case CTaskTypes::TASK_SIMPLE_EVASIVE_DIVE:
            pSubTask = new CTaskSimpleEvasiveDive(m_pTargetVehicle);
            break;
        case CTaskTypes::TASK_SIMPLE_PAUSE:
            pSubTask = new CTaskSimplePause(m_iUnconsciousTime);
            break;
        case CTaskTypes::TASK_SIMPLE_GET_UP:
            pSubTask = new CTaskSimpleGetUp();
            break;
        case CTaskTypes::TASK_FINISHED:
            pSubTask = NULL;
            break;
    }
    return pSubTask;
}

CTask* CTaskComplexDiveFromAttachedEntityAndGetUp::CreateNextSubTask(CPed* pPed)
{
    switch (m_pSubTask->GetTaskType())
    {
        case CTaskTypes::TASK_SIMPLE_ACHIEVE_HEADING:
            pPed->DettachPedFromEntity();
            break;
    }
    return CTaskComplexEvasiveDiveAndGetUp::CreateNextSubTask(pPed);
}

CTask* CTaskComplexDiveFromAttachedEntityAndGetUp::CreateFirstSubTask(CPed* pPed)
{
    if (pPed->m_pAttachToEntity)
    {
        const int iEntitySide = CPedGeometryAnalyser::ComputeEntityHitSide(*pPed, *pPed->m_pAttachToEntity);
        CVector dirs[WALK_ROUND_NUM_BOX_SIDES];
        CPedGeometryAnalyser::ComputeEntityDirs(*pPed->m_pAttachToEntity, dirs);
        m_vDiveDir = dirs[iEntitySide];
        if (pPed->m_pAttachToEntity->GetType() == ENTITY_TYPE_VEHICLE && (iEntitySide == ENTITY_SIDE_BACK || iEntitySide == ENTITY_SIDE_FRONT))
        {
            CVehicle* pVehicle = (CVehicle*)pPed->m_pAttachToEntity;
            if (DotProduct(pVehicle->m_vecMoveSpeed, m_vDiveDir) > 0.0f)
            {
                CVector normals[WALK_ROUND_NUM_BOX_SIDES];
                float ds[WALK_ROUND_NUM_BOX_SIDES];
                CPedGeometryAnalyser::ComputeEntityBoundingBoxPlanes(pPed->GetPosition().z, *pPed->m_pAttachToEntity, normals, ds);
                if (CMaths::Abs(DotProduct(normals[ENTITY_SIDE_LEFT], pPed->GetPosition()) + ds[ENTITY_SIDE_LEFT]) <
                    CMaths::Abs(DotProduct(normals[ENTITY_SIDE_RIGHT], pPed->GetPosition()) + ds[ENTITY_SIDE_RIGHT]))
                    m_vDiveDir = dirs[ENTITY_SIDE_LEFT];
                else
                    m_vDiveDir = dirs[ENTITY_SIDE_RIGHT];
            }
        }
    }
    else
        m_vDiveDir = pPed->GetMatrix().GetForward();
    if (pPed->m_pAttachToEntity)
        pPed->m_fAttachHeadingLimit = TWOPI;
    return CTaskComplexEvasiveDiveAndGetUp::CreateFirstSubTask(pPed);
}

CTask* CTaskComplexDiveFromAttachedEntityAndGetUp::ControlSubTask(CPed* pPed)
{
    return m_pSubTask;
}
