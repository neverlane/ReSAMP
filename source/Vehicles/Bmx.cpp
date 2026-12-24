#include "Bmx.h"

#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Quaternion.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Stats.h"
#include "../Renderer/World/Shadows.h"
#include "../World/Camera/Camera.h"
#include "Automobile.h"

CBmx::CBmx(int nModelIndex, uint8 CreatedBy) : CBike(nModelIndex, CreatedBy)
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(nModelIndex);

    m_vehicleType = VEHICLE_TYPE_BMX;

    RideAnimData.m_animGroup = CAnimManager::ms_aAnimBlocks[pModelInfo->GetAnimFileIndex()].m_firstAssocGroup;

    if (RideAnimData.m_animGroup < ANIM_BMX_PED || RideAnimData.m_animGroup > ANIM_CHOPPA_PED)
        RideAnimData.m_animGroup = ANIM_BMX_PED;

    m_fControlJump = 0.0f;
    m_fControlPedaling = 0.0f;
    m_fSprintLeanAngle = 0.0f;
    m_fCrankAngle = 0.0f;
    m_fPedalAngleL = 0.0f;
    m_fPedalAngleR = 0.0f;

    m_nFixLeftHand = 0;
    m_nFixRightHand = 0;

    m_bIsFreewheeling = false;

    CVector posnF, posnR;
    rw::Frame* pFrame;
    rw::Frame* pParentFrame;
    rw::Matrix tempNodeMatrx;

    pFrame = m_aBikeNodes[BMX_WHEEL_F];
    tempNodeMatrx = *(&pFrame->matrix);
    pParentFrame = pFrame->getParent();
    while (pParentFrame)
    {
        tempNodeMatrx.transform((&pParentFrame->matrix), rw::COMBINEPOSTCONCAT);
        pParentFrame = pParentFrame->getParent();
        if (pParentFrame == pFrame)
            pParentFrame = NULL;
    }
    posnF = CVector(tempNodeMatrx.pos);

    pFrame = m_aBikeNodes[BMX_WHEEL_R];
    tempNodeMatrx = *(&pFrame->matrix);
    pParentFrame = pFrame->getParent();
    while (pParentFrame)
    {
        tempNodeMatrx.transform((&pParentFrame->matrix), rw::COMBINEPOSTCONCAT);
        pParentFrame = pParentFrame->getParent();
        if (pParentFrame == pFrame)
            pParentFrame = NULL;
    }
    posnR = CVector(tempNodeMatrx.pos);

    m_fMidWheelDistY = posnF.y - posnR.y;

    m_fMidWheelFracY = posnF.y / m_fMidWheelDistY;
}

CBmx::~CBmx()
{
    m_VehicleAudioEntity.Terminate();
}

float BMX_SPRINT_LEANSTART = PI / 2.0f;
float BMX_SPRINT_LEANMULT = 0.3f;
float BMX_PEDAL_LEANMULT = 0.07f;
float MTB_SPRINT_LEANMULT = 0.087f;
float MTB_PEDAL_LEANMULT = 0.02f;
float BMX_PEDAL_LEANSTART;

static const float BMX_LEAN_TO_PITCH_SCALE = -0.05f;
static const float BMX_INAIR_ROTF = 0.002f;
static const float BMX_INAIR_ROTLIM = 0.04f;
static const float BMX_SPRINT_BOOST = 0.3f;
static const float BMX_SPRINT_TIRED_RELEASESUB = 0.4f;
static const float BMX_SPRINT_START_THRESHHOLD = 1.2f;
static const float BMX_SPRINT_AI_SPRINTINGSUB = 0.02f;
static const float BMX_SPRINT_AI_RECOVERINGSUB = 0.01f;
static const float BMX_PEDAL_BLENDOUTLIMIT = 0.4f;
static const float BMX_PEDAL_BLENDOUTLIMIT_SPRINT = 0.7f;
static const float BMX_PEDAL_BLENDOUTLEAN = 0.95f;
static const float BMX_PEDAL_SPEEDLOWLIM = 0.01f;
static const float BMX_PEDAL_ANIMSPEEDMULT = 3.0f;
static const float BMX_PEDAL_SPRINTSPEEDLIMIT = 2.5f;
static const float MTB_PEDAL_ANIMSPEEDMULT = 5.0f;
static const float MTB_PEDAL_SPRINTSPEEDLIMIT = 2.0f;
static const float BMX_CRANK_PEDALSTARTPOS = 0.0f;
static const float BMX_CRANK_TURNLEFTPOS = PI;
static const float BMX_CRANK_TURNRIGHTPOS = 0.0f;
static const float BMX_CRANK_BUNNYHOPPOS = PI / 2.0f;
static const float BMX_CRANK_RETURNRATE = 0.97f;
static const float MAX_JUMP_CONTROL = 25.0f;
static const float MAX_CROUCH_ANIM_POS = 0.2f;
static const float BMX_BUNNYHOP_FORCE = 0.06f;
static const float BMX_BUNNYHOP_TURNF = 0.01f;
static const float BMX_BUNNYHOP_JUMPPLAYSPEED = 1.5f;

void CBmx::ProcessControl()
{
    CBike::ProcessControl();

    if (GetWasPostponed())
        return;

    if (GetStatus() == STATUS_PLAYER && pDriver)
    {
        CAnimBlendAssociation* pAnimSprint = RpAnimBlendClumpGetAssociation((rw::Clump*)pDriver->m_pRwObject, ANIM_BIKE_SPRINT);
        if (pAnimSprint && pAnimSprint->GetBlendAmount() > 0.01f)
        {
            float fSprintMult = BMX_SPRINT_LEANMULT;
            if (GetModelIndex() == MODEL_MTBIKE)
                fSprintMult = MTB_SPRINT_LEANMULT;

            m_fSprintLeanAngle =
                pAnimSprint->GetBlendAmount() * fSprintMult * CMaths::Sin(BMX_SPRINT_LEANSTART + pAnimSprint->GetCurrentTime() * TWOPI / pAnimSprint->GetTotalTime());
        }
        else
        {
            float fPedalLeanMult = BMX_PEDAL_LEANMULT;
            if (GetModelIndex() == MODEL_MTBIKE)
                fPedalLeanMult = MTB_PEDAL_LEANMULT;

            pAnimSprint = RpAnimBlendClumpGetAssociation((rw::Clump*)pDriver->m_pRwObject, ANIM_BIKE_PEDAL);
            if (pAnimSprint && pAnimSprint->GetBlendAmount() > 0.01f)
                RideAnimData.m_fLeanAngle +=
                    fPedalLeanMult * pAnimSprint->GetBlendAmount() * CMaths::Sin(BMX_PEDAL_LEANSTART + pAnimSprint->GetCurrentTime() * TWOPI / pAnimSprint->GetTotalTime());

            // per frame in the original: as at 30 fps
            m_fSprintLeanAngle *= CMaths::Pow(0.95f, CTimer::GetTimeStepRatio30());
        }
    }
}

bool CBmx::ProcessAI(uint32& nProcContFlags)
{
    m_bIsFreewheeling = false;

    switch (GetStatus())
    {
        case STATUS_PLAYER:
            nProcContFlags += 2;
            m_nBikeFlags.bGettingPickedUp = false;

            if (pDriver && pDriver->IsPlayer())
            {
                ProcessControlInputs(pDriver->GetPedType());

                CPad* pPad = ((CPlayerPed*)pDriver)->GetPadFromPlayer();
                CPlayerPed* pPlayerPed = (CPlayerPed*)pDriver;

                float fLeanForce = 0.0f;
                if (RideAnimData.m_fLeanFwd < 0.0f)
                {
                    m_vecCOM.y = pHandling->CentreOfMass.y + RideAnimData.m_fLeanFwd * pBikeHandling->fLeanBakCOMMult;

                    if ((GetBrakePedal() == 0.0f && !GetIsHandbrakeOn()) || nNoOfContactWheels == 0)
                    {
                        if (GetModelIndex() == MODEL_SANCHEZ)
                            fLeanForce =
                                (0.3f + 0.7f * GetGasPedal()) * pBikeHandling->fLeanBakForceMult * m_fTurnMass * RideAnimData.m_fLeanFwd * MIN(0.1f, m_vecMoveSpeed.Magnitude());
                        else
                            fLeanForce =
                                pBikeHandling->fLeanBakForceMult * ((GetGasPedal() + 1.0f) * 0.5f) * m_fTurnMass * RideAnimData.m_fLeanFwd * MIN(0.1f, m_vecMoveSpeed.Magnitude());

                        ApplyTurnForce(-fLeanForce * CTimer::GetTimeStep() * GetMatrix().GetUp(), m_vecCOM + GetMatrix().GetForward());
                    }
                }
                else
                {
                    m_vecCOM.y = pHandling->CentreOfMass.y + RideAnimData.m_fLeanFwd * pBikeHandling->fLeanFwdCOMMult;

                    if (GetBrakePedal() < 0.0f || nNoOfContactWheels == 0)
                    {
                        fLeanForce = pBikeHandling->fLeanFwdForceMult * m_fTurnMass * MIN(0.1f, m_vecMoveSpeed.Magnitude()) * RideAnimData.m_fLeanFwd;
                        ApplyTurnForce(-fLeanForce * CTimer::GetTimeStep() * GetMatrix().GetUp(), m_vecCOM + GetMatrix().GetForward());
                    }
                }

                PruneReferences();

                if (GetStatus() == STATUS_PLAYER)
                    DoDriveByShootings();

                DoSoftGroundResistance(nProcContFlags);

                if (m_aWheelRatios[0] == 1.0f && m_aWheelRatios[1] == 1.0f && m_aWheelRatios[2] == 1.0f && m_aWheelRatios[3] == 1.0f)
                {
                    float fZRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetUp());
                    if ((fZRotSpeed < BMX_INAIR_ROTLIM && pPad->GetSteeringLeftRight() < 0.0f) || (fZRotSpeed > -BMX_INAIR_ROTLIM && pPad->GetSteeringLeftRight() > 0.0f))
                        ApplyTurnForce(m_fTurnMass * (pPad->GetSteeringLeftRight() / PAD_STICK_RANGE) * CTimer::GetTimeStep() * BMX_INAIR_ROTF * GetMatrix().GetRight(),
                                       GetMatrix().GetForward());
                }

                ProcessBunnyHop();

                CAnimBlendAssociation* pAnimSprint = RpAnimBlendClumpGetAssociation((rw::Clump*)pDriver->m_pRwObject, ANIM_BIKE_SPRINT);
                if (pPlayerPed->ControlButtonSprint(SPRINT_ON_BMX) > BMX_SPRINT_START_THRESHHOLD ||
                    (pPlayerPed->GetButtonSprintResults(SPRINT_ON_BMX) > 1.0f && pAnimSprint && pAnimSprint->GetBlendAmount() > 0.5f))
                {
                    m_nBikeFlags.bPlayerBoost = true;
                    m_fControlPedaling = pPlayerPed->GetPlayerData()->m_fSprintControlCounter;
                }
                else
                {
                    pPlayerPed->HandleSprintEnergy(false, CMaths::Max(0.5f, 1.0f - 0.5f * (pPad->GetAccelerate() / 255.0f)));
                    if (pPlayerPed->GetButtonSprintResults(SPRINT_ON_BMX) > 0.0f)
                    {
                        m_fControlPedaling = 4.9f;
                        if (GetGasPedal() == 0.0f && GetBrakePedal() == 0.0f)
                            SetGasPedal(1.0f);
                    }
                    else if (pPlayerPed->GetPlayerData()->m_fSprintEnergy < 0.0f)
                    {
                        if (pPad->GetAccelerateJustDown())
                            m_fControlPedaling = 4.9f;
                        else
                            m_fControlPedaling = CMaths::Max(0.0f, m_fControlPedaling - BMX_SPRINT_TIRED_RELEASESUB);
                    }
                    else
                        m_fControlPedaling = 0.0f;
                }
            }
            break;
        case STATUS_PLAYER_PLAYBACKFROMBUFFER:
            nProcContFlags += 2;
            break;
        case STATUS_PHYSICS:
            CDriverlessControl::Process(this);
            nProcContFlags += 2;
            m_nBikeFlags.bWheelieForCamera = false;

            if (m_nVehicleFlags.bIsBeingCarJacked)
            {
                SetGasPedal(0.0f);
                SetBrakePedal(1.0f);
                SetIsHandbrakeOn(true);
            }
            else
                m_nBikeFlags.bGettingPickedUp = false;

            if (m_fControlPedaling > 0.0f)
            {
                if (m_fControlPedaling > 5.0f)
                    m_fControlPedaling -= CTimer::GetTimeStep() * BMX_SPRINT_AI_SPRINTINGSUB;
                else if (m_nVehicleFlags.bUseCarCheats)
                    m_fControlPedaling -= CTimer::GetTimeStep() * BMX_SPRINT_AI_RECOVERINGSUB * 2.0f;
                else
                    m_fControlPedaling -= CTimer::GetTimeStep() * BMX_SPRINT_AI_RECOVERINGSUB;

                if (m_fControlPedaling < 0.0f)
                    m_fControlPedaling = 0.0f;
            }
            break;
        case STATUS_ABANDONED:
            SetBrakePedal(0.0f);
            if (m_vecMoveSpeed.MagnitudeSqr() < 0.01f || m_nBikeFlags.bOnSideStand)
                SetIsHandbrakeOn(true);
            else
                SetIsHandbrakeOn(false);

            SetGasPedal(0.0f);
            // the alarm sounds on with no one on it, as a car's
            if (!IsAlarmActivated())
                m_cHorn = 0;

            if ((pDriver || pPassengers[0] || m_nVehicleFlags.bIsBeingCarJacked) && !m_nBikeFlags.bOnSideStand)
                nProcContFlags += 2;

            RideAnimData.m_fAnimLeanLeft = 0.0f;
            RideAnimData.m_fAnimLeanFwd = 0.0f;
            m_nBikeFlags.bWheelieForCamera = false;
            m_fControlPedaling = 0.0f;

            if (m_nVehicleFlags.bIsBeingCarJacked)
            {
                SetGasPedal(0.0f);
                SetBrakePedal(1.0f);
                SetIsHandbrakeOn(true);
            }
            break;
        case STATUS_PLAYER_DISABLED:
            if (m_vecMoveSpeed.MagnitudeSqr() < 0.01f)
            {
                SetBrakePedal(1.0f);
                SetIsHandbrakeOn(true);
            }
            else
            {
                SetBrakePedal(0.0f);
                SetIsHandbrakeOn(false);
            }
            SetSteerAngle(0.0f);
            SetGasPedal(0.0f);
            // the alarm sounds on with no one on it, as a car's
            if (!IsAlarmActivated())
                m_cHorn = 0;
            nProcContFlags += 2;
            m_nBikeFlags.bWheelieForCamera = false;
            m_fControlPedaling = 0.0f;
            break;
        case STATUS_WRECKED:
            SetBrakePedal(0.05f);
            SetIsHandbrakeOn(true);
            SetSteerAngle(0.0f);
            SetGasPedal(0.0f);
            // the alarm sounds on with no one on it, as a car's
            if (!IsAlarmActivated())
                m_cHorn = 0;
            m_nBikeFlags.bWheelieForCamera = false;
            m_fControlPedaling = 0.0f;

            RideAnimData.m_fAnimLeanLeft = 0.0f;
            RideAnimData.m_fAnimLeanFwd = 0.0f;
            break;
    }

    CAnimBlendAssociation* pAnimLean = NULL;
    CAnimBlendAssociation* pAnimDriveBy = NULL;

    if (pDriver)
    {
        pAnimLean = RpAnimBlendClumpGetAssociation((rw::Clump*)pDriver->m_pRwObject, ANIM_BIKE_LEANF);
        if (!pAnimLean || pAnimLean->GetBlendAmount() < 0.5f)
            pAnimLean = RpAnimBlendClumpGetAssociation((rw::Clump*)pDriver->m_pRwObject, ANIM_BIKE_LEANB);

        pAnimDriveBy = RpAnimBlendClumpGetAssociation((rw::Clump*)pDriver->m_pRwObject, ANIM_BIKE_DRIVEBY_LHS);
        if (!pAnimDriveBy || pAnimDriveBy->GetBlendAmount() < 0.5f)
            pAnimDriveBy = RpAnimBlendClumpGetAssociation((rw::Clump*)pDriver->m_pRwObject, ANIM_BIKE_DRIVEBY_RHS);
        if (!pAnimDriveBy || pAnimDriveBy->GetBlendAmount() < 0.5f)
            pAnimDriveBy = RpAnimBlendClumpGetAssociation((rw::Clump*)pDriver->m_pRwObject, ANIM_BIKE_DRIVEBY_FORWARD);
    }

    if ((pAnimLean && pAnimLean->GetBlendAmount() > 0.5f) || (pAnimDriveBy && pAnimDriveBy->GetBlendAmount() > 0.5f))
    {
        SetGasPedal(0.0f);

        if (!GetIsHandbrakeOn() && (m_aWheelRatios[0] < 1.0f || m_aWheelRatios[1] < 1.0f || m_aWheelRatios[2] < 1.0f || m_aWheelRatios[3] < 1.0f))
            m_bIsFreewheeling = true;
    }
    else if (m_fControlPedaling > 5.0f && (m_aWheelRatios[2] < 1.0f || m_aWheelRatios[3] < 1.0f))
    {
        float fBoostPercentage = 2.4f - DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()) / pHandling->Transmission.m_fMaxFlatVelocity * 1.5f;
        if (fBoostPercentage > 2.0f)
            fBoostPercentage = 2.0f;
        else if (fBoostPercentage < 0.0f)
            fBoostPercentage = 0.0f;

        if (GetStatus() == STATUS_PLAYER)
            fBoostPercentage *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BMX_SPRINT_SPEED);
        else if (m_nVehicleFlags.bUseCarCheats)
            fBoostPercentage *= 1.25f;

        ApplyMoveForce(fBoostPercentage * (CTimer::GetTimeStep() * m_fMass * BMX_SPRINT_BOOST) * PHYSICAL_GRAVITY * GetMatrix().GetForward());
    }

    return true;
}

void CBmx::ProcessDrivingAnims(CPed* pPed, bool playRadioAnim)
{
    if (m_nFlags.bOffscreen && (pPed == NULL || !pPed->IsPlayer()))
        return;

    m_nFixLeftHand = true;
    m_nFixRightHand = true;

    CAnimBlendAssociation* pAnimHop = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_BIKE_BUNNYHOP);
    if (pAnimHop)
    {
        m_fCrankAngle = (1.0f - pAnimHop->GetBlendAmount()) * m_fCrankAngle + BMX_CRANK_BUNNYHOPPOS * pAnimHop->GetBlendAmount();
        m_fPedalAngleL = -m_fCrankAngle;
        m_fPedalAngleR = -m_fCrankAngle;
        return;
    }

    if (pPed->GetPlayerData())
        pPed->SetMoveState(PEDMOVE_NONE);

    float fForwardSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
    CAnimBlendAssociation* pAnimPedal = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_BIKE_PEDAL);
    CAnimBlendAssociation* pAnimSprint = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_BIKE_SPRINT);
    CAnimBlendAssociation* pAnimLeanLeft = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_BIKE_LEFT);
    CAnimBlendAssociation* pAnimLeanRight = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_BIKE_RIGHT);
    CAnimBlendAssociation* pAnimLeanFwd = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_BIKE_LEANF);
    CAnimBlendAssociation* pAnimDriveBy = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_BIKE_DRIVEBY_LHS);
    if (pAnimDriveBy == NULL)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_BIKE_DRIVEBY_RHS);
    if (pAnimDriveBy == NULL)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_BIKE_DRIVEBY_FORWARD);

    float fLeanBlendLimit;
    if (m_fControlPedaling > 5.0f)
        fLeanBlendLimit = BMX_PEDAL_BLENDOUTLIMIT_SPRINT;
    else
        fLeanBlendLimit = BMX_PEDAL_BLENDOUTLIMIT;

    if (CMaths::Abs(RideAnimData.m_fLeanAngle) < fLeanBlendLimit && RideAnimData.m_fLeanFwd < fLeanBlendLimit && fForwardSpeed > BMX_PEDAL_SPEEDLOWLIM && pAnimDriveBy == NULL)
    {
        float fPedalSpeed;
        float fSprintSpeedMax;
        if (GetModelIndex() == MODEL_MTBIKE)
        {
            if (m_nCurrentGear < 1)
                fPedalSpeed = 0.0f;
            else
                fPedalSpeed = MTB_PEDAL_ANIMSPEEDMULT * fForwardSpeed / (m_nCurrentGear * pHandling->Transmission.m_fMaxFlatVelocity - 0.25f);
            fSprintSpeedMax = MTB_PEDAL_SPRINTSPEEDLIMIT;
        }
        else
        {
            fPedalSpeed = BMX_PEDAL_ANIMSPEEDMULT * fForwardSpeed;
            fSprintSpeedMax = BMX_PEDAL_SPRINTSPEEDLIMIT;
        }

        bool bJustBlendedAnim = false;
        if (m_fControlPedaling > 5.0f && fPedalSpeed < fSprintSpeedMax)
        {
            if (pAnimSprint == NULL || (pAnimSprint->GetBlendAmount() < 1.0f && pAnimSprint->GetBlendDelta() <= 0.0f))
            {
                pAnimSprint = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, RideAnimData.m_animGroup, ANIM_BIKE_SPRINT, 4.0f);
                bJustBlendedAnim = true;
            }

            pAnimSprint->SetFlag(ABA_FLAG_ISPLAYING);
            if (pAnimPedal)
            {
                pAnimPedal->SetFlag(ABA_FLAG_ISPLAYING);
                pAnimPedal->SetSpeed(fPedalSpeed);
            }
            else
            {
                pAnimSprint->SetSpeed(fPedalSpeed);
                pAnimPedal = pAnimSprint;
            }
        }
        else if (GetGasPedal() != 0.0f || m_fControlPedaling > 0.0f)
        {
            if (pAnimPedal == NULL || (pAnimPedal->GetBlendAmount() < 1.0f && pAnimPedal->GetBlendDelta() <= 0.0f))
            {
                pAnimPedal = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, RideAnimData.m_animGroup, ANIM_BIKE_PEDAL, 4.0f);
                bJustBlendedAnim = true;
            }

            pAnimPedal->SetFlag(ABA_FLAG_ISPLAYING);
            pAnimPedal->SetSpeed(fPedalSpeed);
        }
        else
        {
            if (pAnimPedal == NULL || (pAnimPedal->GetBlendAmount() < 1.0f && pAnimPedal->GetBlendDelta() <= 0.0f))
            {
                pAnimPedal = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, RideAnimData.m_animGroup, ANIM_BIKE_PEDAL, 4.0f);
                bJustBlendedAnim = true;
            }

            pAnimPedal->ClearFlag(ABA_FLAG_ISPLAYING);

            if (!GetIsHandbrakeOn() && (m_aRatioHistory[0] < 1.0f || m_aRatioHistory[1] < 1.0f || m_aRatioHistory[2] < 1.0f || m_aRatioHistory[3] < 1.0f))
                m_bIsFreewheeling = true;
        }

        if (pAnimPedal)
        {
            float fDesiredCrankAngle = -1000.0f;
            if (bJustBlendedAnim)
            {
                if (pAnimLeanLeft && pAnimLeanLeft->GetBlendAmount() > 0.5f)
                    fDesiredCrankAngle = BMX_CRANK_TURNLEFTPOS;
                else if (pAnimLeanRight && pAnimLeanRight->GetBlendAmount() > 0.5f)
                    fDesiredCrankAngle = BMX_CRANK_TURNRIGHTPOS;
                else if (pAnimLeanFwd && pAnimLeanFwd->GetBlendAmount() > 0.5f)
                    fDesiredCrankAngle = BMX_CRANK_BUNNYHOPPOS;
            }

            if (fDesiredCrankAngle > -1000.0f)
            {
                fDesiredCrankAngle = (BMX_CRANK_PEDALSTARTPOS - fDesiredCrankAngle) / TWOPI;
                if (fDesiredCrankAngle < 0.0f)
                    fDesiredCrankAngle += 1.0f;

                pAnimPedal->SetCurrentTime(pAnimPedal->GetTotalTime() * fDesiredCrankAngle);
                m_fCrankAngle = fDesiredCrankAngle;
            }
            else
            {
                m_fCrankAngle = BMX_CRANK_PEDALSTARTPOS - pAnimPedal->GetCurrentTime() / pAnimPedal->GetTotalTime() * TWOPI;
            }
        }
        else
        {
            m_fCrankAngle *= CMaths::Pow(BMX_CRANK_RETURNRATE, CTimer::GetTimeStep());
        }

        if (CMaths::Abs(RideAnimData.m_fAnimLeanLeft) > 0.05f || CMaths::Abs(RideAnimData.m_fAnimLeanFwd) > 0.05f)
        {
            // per frame in the original: as at 30 fps
            float fBlendOutLean = CMaths::Pow(BMX_PEDAL_BLENDOUTLEAN, CTimer::GetTimeStepRatio30());
            RideAnimData.m_fAnimLeanLeft *= fBlendOutLean;
            RideAnimData.m_fAnimLeanFwd *= fBlendOutLean;
        }
    }
    else
    {
        if ((pAnimPedal && pAnimPedal->GetBlendDelta() >= 0.0f && pAnimPedal->GetBlendAmount() > 0.0f) ||
            (pAnimSprint && pAnimSprint->GetBlendDelta() >= 0.0f && pAnimSprint->GetBlendAmount() > 0.0f))
        {
            if (pAnimPedal)
            {
                pAnimPedal->SetBlendDelta(-8.0f);
                pAnimPedal->ClearFlag(ABA_FLAG_ISPLAYING);
            }

            if (pAnimSprint)
            {
                pAnimSprint->SetBlendDelta(-8.0f);
                pAnimSprint->ClearFlag(ABA_FLAG_ISPLAYING);
            }

            RideAnimData.m_fAnimLeanLeft *= BMX_PEDAL_BLENDOUTLEAN;
            RideAnimData.m_fAnimLeanFwd *= BMX_PEDAL_BLENDOUTLEAN;
        }
        else
        {
            CBike::ProcessRiderAnims(pPed, this, &RideAnimData, pBikeHandling, 0);
        }

        if (pAnimPedal || pAnimSprint)
        {
            if (pAnimPedal == NULL)
                pAnimPedal = pAnimSprint;

            m_fCrankAngle = BMX_CRANK_PEDALSTARTPOS - pAnimPedal->GetCurrentTime() / pAnimPedal->GetTotalTime() * TWOPI;
        }
        else
        {
            m_fCrankAngle = 0.0f;
        }

        if (pAnimLeanLeft && pAnimLeanLeft->GetBlendAmount() > 0.1f)
        {
            m_fCrankAngle = (1.0f - pAnimLeanLeft->GetBlendAmount()) * m_fCrankAngle + BMX_CRANK_TURNLEFTPOS * pAnimLeanLeft->GetBlendAmount();
            m_bIsFreewheeling = true;
        }
        else if (pAnimLeanRight && pAnimLeanRight->GetBlendAmount() > 0.1f)
        {
            m_fCrankAngle = (1.0f - pAnimLeanRight->GetBlendAmount()) * m_fCrankAngle + BMX_CRANK_TURNRIGHTPOS * pAnimLeanRight->GetBlendAmount();
            m_bIsFreewheeling = true;
        }
        else if (pAnimLeanFwd && pAnimLeanFwd->GetBlendAmount() > 0.1f)
        {
            m_fCrankAngle = (1.0f - pAnimLeanFwd->GetBlendAmount()) * m_fCrankAngle + BMX_CRANK_BUNNYHOPPOS * pAnimLeanFwd->GetBlendAmount();
        }
        else
        {
            m_fCrankAngle = CMaths::Pow(BMX_CRANK_RETURNRATE, CTimer::GetTimeStep()) * m_fCrankAngle;
        }

        if (pAnimDriveBy)
        {
            m_nFixRightHand = false;
            m_bIsFreewheeling = true;
        }
    }

    if (pPed->IsPlayer())
    {
        m_nBikeFlags.bWheelieForCamera = false;

        if (m_aWheelCounts[0] <= 0.0f && m_aWheelCounts[1] <= 0.0f && GetMatrix().GetForward().z > 0.0f && (m_aWheelCounts[2] > 0.0f || m_aWheelCounts[3] > 0.0))
        {
            float fWheelieAngle = pBikeHandling->fWheelieBalancePoint - GetMatrix().GetForward().z;
            if (fWheelieAngle < pBikeHandling->fWheelieBalancePoint * 0.5f)
                m_nBikeFlags.bWheelieForCamera = true;
        }
        else if (m_aWheelCounts[2] <= 0.0f && m_aWheelCounts[3] <= 0.0f && GetMatrix().GetForward().z < 0.0f && (m_aWheelCounts[0] > 0.0f || m_aWheelCounts[1] > 0.0f))
        {
            float fStoppieAngle = pBikeHandling->fStoppieBalancePoint - GetMatrix().GetForward().z;
            if (fStoppieAngle > pBikeHandling->fStoppieBalancePoint * 0.6f)
                m_nBikeFlags.bWheelieForCamera = true;
        }
    }

    m_fPedalAngleL = -m_fCrankAngle;
    m_fPedalAngleR = -m_fCrankAngle;
}

void CBmx::ProcessBunnyHop()
{
    CAnimBlendAssociation* pAnimHop = NULL;
    if (pDriver)
        pAnimHop = RpAnimBlendClumpGetAssociation((rw::Clump*)pDriver->m_pRwObject, ANIM_BIKE_BUNNYHOP);

    if (GetStatus() == STATUS_PLAYER && pDriver && pDriver->IsPlayer())
    {
        CPad* pPad = ((CPlayerPed*)pDriver)->GetPadFromPlayer();

        if (pPad->NewState.LeftShoulder1 && !pPad->OldState.LeftShoulder1 && !pPad->DisablePlayerControls && m_fControlJump == 0.0f)
        {
            m_fControlJump += CTimer::GetTimeStep();
            pAnimHop = CAnimManager::BlendAnimation((rw::Clump*)pDriver->m_pRwObject, RideAnimData.m_animGroup, ANIM_BIKE_BUNNYHOP, 8.0f);
            pAnimHop->SetCurrentTime(0.0f);
            pAnimHop->ClearFlag(ABA_FLAG_ISPLAYING);
        }

        if (m_fControlJump > 0.0f)
        {
            if (pPad->DisablePlayerControls)
            {
                m_fControlJump = 0.0f;
                if (pAnimHop)
                {
                    pAnimHop->SetFlag(ABA_FLAG_ISPLAYING);
                    pAnimHop->SetBlendDelta(-8.0f);
                    pAnimHop->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                }
            }
            else if (pAnimHop == NULL)
            {
                m_fControlJump = 0.0f;
            }
            else if (pPad->NewState.LeftShoulder1 && !pAnimHop->IsFlagSet(ABA_FLAG_ISPLAYING))
            {
                m_fControlJump += CTimer::GetTimeStep();
                if (m_fControlJump > MAX_JUMP_CONTROL)
                    m_fControlJump = MAX_JUMP_CONTROL;

                pAnimHop->SetCurrentTime(m_fControlJump / MAX_JUMP_CONTROL * MAX_CROUCH_ANIM_POS);
            }
            else if (!pAnimHop->IsFlagSet(ABA_FLAG_ISPLAYING))
            {
                if (pAnimHop->GetCurrentTime() < MAX_CROUCH_ANIM_POS)
                {
                    float fNewTime = (MAX_CROUCH_ANIM_POS - pAnimHop->GetCurrentTime()) / MAX_CROUCH_ANIM_POS;
                    fNewTime *= pAnimHop->GetTotalTime() - MAX_CROUCH_ANIM_POS;
                    fNewTime += MAX_CROUCH_ANIM_POS;
                    pAnimHop->SetCurrentTime(fNewTime);
                }

                pAnimHop->SetSpeed(BMX_BUNNYHOP_JUMPPLAYSPEED);
                pAnimHop->SetFlag(ABA_FLAG_ISPLAYING);
                pAnimHop->SetFinishCallback(LaunchBunnyHopCB, this);
            }
        }
        else if (pAnimHop)
        {
            pAnimHop->SetFlag(ABA_FLAG_ISPLAYING);
            pAnimHop->SetBlendDelta(-8.0f);
            pAnimHop->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        }

        if (pAnimHop && pAnimHop->GetBlendAmount() > 0.5f)
        {
            SetGasPedal(0.0f);
            FindPlayerPed()->GetPlayerData()->m_fSprintControlCounter = 0.0f;

            if (!GetIsHandbrakeOn() && (m_aWheelRatios[0] < 1.0f || m_aWheelRatios[1] < 1.0f || m_aWheelRatios[2] < 1.0f || m_aWheelRatios[3] < 1.0f))
                m_bIsFreewheeling = true;
        }
    }
    else if (pAnimHop)
    {
        pAnimHop->SetFlag(ABA_FLAG_ISPLAYING);
        pAnimHop->SetBlendDelta(-8.0f);
        pAnimHop->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
    }
}

void CBmx::LaunchBunnyHopCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CBmx* pBmx = (CBmx*)pData;

    if ((pBmx->m_aWheelCounts[0] > 0.0f || pBmx->m_aWheelCounts[1] > 0.0f) && (pBmx->m_aWheelCounts[2] > 0.0f || pBmx->m_aWheelCounts[3] > 0.0f))
    {
        float fJumpForce = MIN(1.0f, pBmx->m_fControlJump / MAX_JUMP_CONTROL) + 1.0f;

        if (pBmx->GetStatus() == STATUS_PLAYER)
            fJumpForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BMX_BUNNYHOP);

        pBmx->ApplyMoveForce(BMX_BUNNYHOP_FORCE * pBmx->m_fMass * fJumpForce * pBmx->GetMatrix().GetUp());
        pBmx->ApplyTurnForce(BMX_BUNNYHOP_TURNF * pBmx->m_fTurnMass * fJumpForce * pBmx->GetMatrix().GetUp(), pBmx->GetMatrix().GetForward());
    }
}

void CBmx::GetFrameOffset(float& fZOffset, float& fAngleOffset)
{
    float fMoveFront = m_aWheelSuspensionHeights[0] - m_aWheelOrigHeights[0];
    float fMoveRear = m_aWheelSuspensionHeights[1] - m_aWheelOrigHeights[1];
    fZOffset = m_fMidWheelFracY * fMoveRear + fMoveFront * (1.0f - m_fMidWheelFracY);
    fAngleOffset = CMaths::ATan2(fMoveFront - fMoveRear, m_fMidWheelDistY);
}

void CBmx::PreRender()
{
    // nothing writes it
    static bool bMoveWheels;

    CVehicle::PreRender();

    CColModel& colModel = GetColModel();
    CCollisionData* pColData = colModel.GetCollisionData();

    if (m_nVehicleFlags.bVehicleColProcessed)
    {
        DoBurstAndSoftGroundRatios();

        float ratio = 1.0f - m_fSuspensionLength[0] / m_fLineLength[0];
        if (m_aWheelRatios[1] < m_aWheelRatios[0])
            ratio = (m_aWheelRatios[1] - ratio) / (1.0f - ratio);
        else
            ratio = (m_aWheelRatios[0] - ratio) / (1.0f - ratio);

        float fHeight = pColData->m_pLineArray[0].m_vecStart.z;
        if (ratio > 0.0f)
            fHeight -= m_fSuspensionLength[0] * ratio;

        m_aWheelSuspensionHeights[0] += (fHeight - m_aWheelSuspensionHeights[0]) * 0.75f;

        ratio = 1.0f - m_fSuspensionLength[2] / m_fLineLength[2];
        if (m_aWheelRatios[3] < m_aWheelRatios[2])
            ratio = (m_aWheelRatios[3] - ratio) / (1.0f - ratio);
        else
            ratio = (m_aWheelRatios[2] - ratio) / (1.0f - ratio);

        fHeight = pColData->m_pLineArray[2].m_vecStart.z;
        if (ratio > 0.0f)
            fHeight -= m_fSuspensionLength[2] * ratio;

        m_aWheelSuspensionHeights[1] += (fHeight - m_aWheelSuspensionHeights[1]) * 0.75f;
    }

    if (GetStatus() == STATUS_PHYSICS || GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_PLAYBACKFROMBUFFER)
    {
        float fTempSpeed = m_vecMoveSpeed.Magnitude();
        float fOutsideVector;
        uint32 nWheelParticleFlags;
        int32 nUseWheelLine;
        CVector vecWheelColPoint;

        for (int32 i = 0; i < NUM_BIKE_WHEELS; i++)
        {
            if (i == 0)
            {
                nUseWheelLine = 0;
                if (m_aRatioHistory[0] >= BILLS_EXTENSION_LIMIT && m_aRatioHistory[1] < BILLS_EXTENSION_LIMIT)
                    nUseWheelLine = 1;
            }
            else
            {
                nUseWheelLine = 3;
                if (m_aRatioHistory[3] >= BILLS_EXTENSION_LIMIT && m_aRatioHistory[2] < BILLS_EXTENSION_LIMIT)
                    nUseWheelLine = 2;
            }
            nWheelParticleFlags = 0;
            if (i == 0 || m_aWheelState[1] == WS_LOCKED)
                nWheelParticleFlags = 4;

            float fTyreTouchSide = GetColModel().GetBoundBoxMin().z * 0.8f * CMaths::Sin(RideAnimData.m_fLeanAngle);
            CVector vecRearWheelColPoint = m_aWheelColPoints[nUseWheelLine].GetPosition();
            vecRearWheelColPoint += fTyreTouchSide * GetMatrix().GetRight();

            if (bWheelBloody[i])
                nWheelParticleFlags += 1;

            if (bMoreSkidMarks[i])
                nWheelParticleFlags += 2;

            if (RideAnimData.m_fLeanAngle > 0.0f)
                fOutsideVector = -1.0f;
            else
                fOutsideVector = 1.0f;

            AddSingleWheelParticles(m_aWheelState[i], m_nWheelStatus[i], m_aRatioHistory[nUseWheelLine], fTempSpeed, &m_aWheelColPoints[nUseWheelLine], &vecRearWheelColPoint,
                                    fOutsideVector, i, aWheelSkidmarkType[i], &bWheelBloody[i], nWheelParticleFlags);
        }
    }

    m_bLeanMatrix = false;
    CalculateLeanMatrix();

    CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_BIKE);

    CMatrix matrix;
    CVector posn;
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_nModelIndex);
    CVector vecWheelSpeed;
    CVector vecWheelOffset;
    float fSin = CMaths::Sin(m_fSteerAngle);
    float fCos = CMaths::Cos(m_fSteerAngle);
    CVector vecFrontForward = Multiply3x3(GetMatrix(), CVector(-fSin, fCos, 0.0f));
    CVector vecRearForward = GetMatrix().GetForward();

    if (m_aWheelCounts[0] > 0.0f || m_aWheelCounts[1] > 0.0f)
    {
        vecWheelOffset.x = 0.0f;
        vecWheelOffset.y = 0.5f * (pColData->m_pLineArray[0].m_vecStart.y + pColData->m_pLineArray[1].m_vecStart.y);
        vecWheelOffset.z = pColData->m_pLineArray[0].m_vecStart.z - MIN(m_aRatioHistory[0], m_aRatioHistory[1]) * m_fSuspensionLength[0] - pModelInfo->m_wheelScale * 0.5f;
        vecWheelSpeed = GetSpeed(vecWheelOffset);

        m_aWheelAngularVelocity[0] = ProcessWheelRotation(WS_ROLLING, vecFrontForward, vecWheelSpeed, pModelInfo->m_wheelScale * 0.5f);
        m_aWheelPitchAngles[0] += m_aWheelAngularVelocity[0] * CTimer::GetTimeStep();
    }

    if (m_aWheelCounts[2] > 0.0f || m_aWheelCounts[3] > 0.0f)
    {
        vecWheelOffset.x = 0.0f;
        vecWheelOffset.y = 0.5f * (pColData->m_pLineArray[2].m_vecStart.y + pColData->m_pLineArray[3].m_vecStart.y);
        vecWheelOffset.z = pColData->m_pLineArray[2].m_vecStart.z - MIN(m_aRatioHistory[2], m_aRatioHistory[3]) * m_fSuspensionLength[2] - pModelInfo->m_wheelScale * 0.5f;
        vecWheelSpeed = GetSpeed(vecWheelOffset);

        m_aWheelAngularVelocity[1] = ProcessWheelRotation(m_aWheelState[1], vecRearForward, vecWheelSpeed, pModelInfo->m_wheelScaleRear * 0.5f);
        m_aWheelPitchAngles[1] += m_aWheelAngularVelocity[1] * CTimer::GetTimeStep();
    }

    if (m_aBikeNodes[BMX_FORKS])
    {
        matrix.Attach((&m_aBikeNodes[BMX_FORKS]->matrix), false);
        posn = matrix.GetTranslate();

        CMatrix tempMat;
        rw::Matrix tempRwMat;
        tempMat.m_pRwMat = &tempRwMat;
        tempMat.SetUnity();
        tempMat.UpdateRW();

        CQuaternion tempQuat;
        CVector vecRotAxis(0.0f, CMaths::Sin(DEGTORAD(pModelInfo->GetSteerAngle())), -CMaths::Cos(DEGTORAD(pModelInfo->GetSteerAngle())));
        vecRotAxis.Normalise();

        tempQuat.Set(&vecRotAxis, -RideAnimData.m_fBarSteerAngle);
        tempQuat.Get(tempMat.m_pRwMat);
        tempMat.Update();

        matrix.SetUnity();
        matrix *= tempMat;
        matrix.Translate(posn);
        matrix.UpdateRW();

        if (m_aBikeNodes[BMX_HANDLEBARS])
        {
            matrix.Attach((&m_aBikeNodes[BMX_HANDLEBARS]->matrix), false);
            posn = matrix.GetTranslate();
            if (GetStatus() == STATUS_ABANDONED || GetStatus() == STATUS_WRECKED)
            {
                matrix.SetUnity();
                matrix *= tempMat;
                matrix.Translate(posn);
            }
            else
            {
                matrix.SetTranslate(posn);
            }
            matrix.UpdateRW();
        }
    }

    if (m_aBikeNodes[BMX_SWINGARM])
    {
        float fRotateAng = CMaths::ASin((m_aWheelSuspensionHeights[1] - m_aWheelOrigHeights[1]) / m_fSwingArmLength) * -1.0f;
        matrix.Attach((&m_aBikeNodes[BMX_SWINGARM]->matrix), false);
        posn = matrix.GetTranslate();
        matrix.SetRotate(fRotateAng, 0.0f, 0.0f);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    matrix.Attach((&m_aBikeNodes[BMX_WHEEL_F]->matrix), false);
    posn = matrix.GetTranslate();
    if (bMoveWheels)
    {
        posn.z = m_aWheelSuspensionHeights[0] - m_fForkZOffset;
        posn.y = (pColData->m_pLineArray[0].m_vecStart.y + pColData->m_pLineArray[1].m_vecStart.y) * 0.5f - m_fForkYOffset -
                 (m_aWheelSuspensionHeights[0] - m_aWheelOrigHeights[0]) * m_fSteerAngleTan;
    }
    if (m_nWheelStatus[0] == DT_WHEEL_BURST)
        matrix.SetRotate(m_aWheelPitchAngles[0], 0.0f, CMaths::Sin(m_aWheelPitchAngles[0]) * 0.02f);
    else
        matrix.SetRotateX(m_aWheelPitchAngles[0]);
    matrix.Translate(posn);
    matrix.UpdateRW();

    matrix.Attach((&m_aBikeNodes[BMX_WHEEL_R]->matrix), false);
    posn = matrix.GetTranslate();
    if (bMoveWheels && m_aBikeNodes[BMX_SWINGARM] == NULL)
        posn.z = m_aWheelSuspensionHeights[1];
    if (m_nWheelStatus[1] == DT_WHEEL_BURST)
        matrix.SetRotate(m_aWheelPitchAngles[1], 0.0f, CMaths::Sin(m_aWheelPitchAngles[1]) * 0.04f);
    else
        matrix.SetRotateX(m_aWheelPitchAngles[1]);
    matrix.Translate(posn);
    matrix.UpdateRW();

    if (m_aBikeNodes[BMX_CHASSIS])
    {
        float fMoveChassisZ = 0.0f;
        float fRotateChassisX = 0.0f;
        if (!bMoveWheels)
            GetFrameOffset(fMoveChassisZ, fRotateChassisX);

        matrix.Attach((&m_aBikeNodes[BMX_CHASSIS]->matrix), false);
        posn = matrix.GetTranslate();
        posn.z = fMoveChassisZ + colModel.GetBoundBoxMin().z * 0.9f * (1.0f - CMaths::Cos(RideAnimData.m_fLeanAngle));
        matrix.SetRotateX(CMaths::Abs(RideAnimData.m_fLeanAngle) * BMX_LEAN_TO_PITCH_SCALE + fRotateChassisX);
        matrix.RotateY(RideAnimData.m_fLeanAngle + m_fSprintLeanAngle);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aBikeNodes[BMX_CHAINSET])
    {
        matrix.Attach((&m_aBikeNodes[BMX_CHAINSET]->matrix), false);
        posn = matrix.GetTranslate();
        matrix.SetRotate(m_fCrankAngle, 0.0f, 0.0f);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aBikeNodes[BMX_PEDAL_L])
    {
        matrix.Attach((&m_aBikeNodes[BMX_PEDAL_L]->matrix), false);
        posn = matrix.GetTranslate();
        matrix.SetRotate(m_fPedalAngleL, 0.0f, 0.0f);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aBikeNodes[BMX_PEDAL_R])
    {
        matrix.Attach((&m_aBikeNodes[BMX_PEDAL_R]->matrix), false);
        posn = matrix.GetTranslate();
        matrix.SetRotate(m_fPedalAngleR, 0.0f, 0.0f);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }
}

float CBmx::FindWheelWidth(bool bRear)
{
    return 0.07f;
}

void CBmx::BlowUpCar(CEntity* pCulprit, bool bInACutscene) {}
