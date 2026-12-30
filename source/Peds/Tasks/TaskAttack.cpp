#include "TaskAttack.h"

#include "../../Animation/AnimBlendAssocGroup.h"
#include "../../Animation/AnimBlendClumpData.h"
#include "../../Animation/AnimManager.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Audio/AudioEngine.h"
#include "../../Audio/GameAudioEvents.h"
#include "../../Audio/GlobalSpeechContexts.h"
#include "../../Collision/ColModel.h"
#include "../../Collision/ColPoint.h"
#include "../../Collision/Collision.h"
#include "../../Core/FileMgr.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../ModLoader/DataMerge.h"
#include "../../ModelInfo/HierarchyIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/PedModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Renderer/RwStuff/Handy.h"
#include "../../Vehicles/Bike.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/PedShots.h"
#include "../../Weapons/Weapon.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Game.h"
#include "../../World/Glass.h"
#include "../../World/Objects/Object.h"
#include "../../World/Objects/ObjectData.h"
#include "../../World/Scene/Effects/Fx.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/World.h"
#include "../../World/ZoneCull.h"
#include "../Events/Events.h"
#include "../IK/IKChain.h"
#include "../Input/Pad.h"
#include "../Ped.h"
#include "../PedGeometryAnalyser.h"
#include "../PedIntelligence.h"
#include "../Player.h"
#include "../PlayerPed.h"
#include "../Stats.h"
#include "TaskAnims.h"
#include "TaskBasic.h"
#include "TaskCar.h"
#include "TaskCarUtils.h"
#include "TaskGoTo.h"
#include "TaskJumpFall.h"
#include "TaskSecondary.h"

#include <float.h>
#include <stdio.h>
#include <string.h>

#define GUN_CONTROL_ABORT_COUNTDOWN_FRAMES 10
#define GUN_CONTROL_URGENT_COUNTDOWN_FRAMES 2
#define GUN_CONTROL_FINISH_COUNTDOWN_FRAMES 4
#define GUN_CONTROL_NO_ATTACK_TIME 0xffffffff
#define GUN_CONTROL_MAX_SHOOT_RATE 100
#define GUN_CONTROL_BURST_SHOOT_RATE_MULT 4
#define GUN_CONTROL_BURST_SHOOT_RATE_DIV 30
#define GUN_CONTROL_ATTACK_TIME_RAND_MIN 0.75f
#define GUN_CONTROL_ATTACK_TIME_RAND_MAX 1.25f
#define GUN_CONTROL_SHOOT_RATE_SCALE 25.0f
#define GUN_CONTROL_MOVE_BACK_RANGE_SQR 6.0f

tMeleeComboSet CTaskSimpleFight::m_aComboData[MCOMBO_NUM - MCOMBO_UNARMED_1];
CVector CTaskSimpleFight::m_aHitOffset[MHIT_LEVEL_NUM];
CColModel CTaskSimpleFight::m_sStrikeColModel;
CCollisionData CTaskSimpleFight::m_sStrikeColData;
CColSphere CTaskSimpleFight::m_sStrikeSpheres[1];

static uint32 AE_DOUBLE_HIT_DELAYS_MS[3] = {300, 400, 500};

static const int CHAIN_COUNT_LIMIT = 2;

static const float FIGHT_CONTROL_TIME_TO_IDLE = 60000.0f;
static const float FIGHT_CONTROL_BLOCK_CHANCE = 2.0f;
static const int FIGHT_CONTROL_BLOCK_MINTIME = 500;
static const int FIGHT_CONTROL_BLOCK_MAXTIME = 2000;

float FIGHTING_MAX_HEADING_DIFF = PI / 12.0f;

static const float USE_GUN_REQ_PISTOL_WHIP_RANGE = 1.0f;
static const float USE_GUN_REQ_PISTOL_WHIP_ANGLE_TAN = 0.5773f;

static const float PISTOL_AIM_LEFT_LIMIT = DEGTORAD(115.0f);
static const float PISTOL_AIM_RIGHT_LIMIT = -DEGTORAD(130.0f);
static const float PISTOL_AIM_DEAD_TARGET = DEGTORAD(40.0f);

static const float FIRE_GUN_TWEAK_SHOTPOS_Z = 0.15f;

static const float ARM_IK_AIM_RATE = 0.5f;
static const int32 ARM_IK_AIM_BLEND_TIME = 250;

static const uint32 GANG_DRIVEBY_LOS_CHECK_TIME = 2000;

static const float STEALTH_KILL_RANGE_OFFSET = 1.0f;
static const float STEALTH_KILL_RANGE_ERROR = 0.02f;
static const float STEALTH_KILL_RANGE_MOVERATE = 0.05f;

void CTaskSimpleFight::LoadMeleeData()
{
    for (int32 i = 0; i < MCOMBO_NUM - MCOMBO_UNARMED_1; i++)
    {
        m_aComboData[i].nAnimGroup = ANIM_MELEE_UNARMED_1;
        m_aComboData[i].fGroupRange = 1.5f;
        for (int32 j = 0; j < 5; j++)
        {
            m_aComboData[i].aFireTime[j] = 100.0f;
            m_aComboData[i].aComboTime[j] = 100.0f;
            m_aComboData[i].aRadius[j] = 1.0f;
            m_aComboData[i].aHitLevel[j] = MHIT_LEVEL_NUM;
            m_aComboData[i].aDamage[j] = 0;

            m_aComboData[i].aHitSound[j] = 0;
            m_aComboData[i].aAltHitSound[j] = 0;
        }
        m_aComboData[i].aGroundLoopStart = 0.0f;
        m_aComboData[i].aBlockLoopStart = 100.0f;
        m_aComboData[i].aBlockLoopEnd = 100.0f;
        m_aComboData[i].nFlags = 0;
    }

    for (int32 i = 0; i < 7; i++)
    {
        m_aHitOffset[i] = CVector(0.0f, 0.75f, 0.0f);
    }

    uint8 lineNo = 0;

    char aDataType[32], aTempName[32];
    float fRange;
    float fHitTime, fChainTime, fRadius;
    int32 nDamage, nFlags;
    int32 nHitSound, nAltHitSound;
    float fGroundLoop;
    CVector vecHitLevel;

    FILE* fid = CFileMgr::OpenFile(CModData::GetPath("DATA\\melee.dat"), "rb");
    char* pLine;

    int32 nCurrentCombo = 0;
    int32 nCurrentLine = 0;
    int32 nCurrentAttack = 0;
    bool bReadingCombo = false;
    bool bReadingLevels = false;

    while ((pLine = CFileMgr::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (!strncmp(pLine, "END_MELEE_DATA", 14))
            break;

        if (bReadingCombo || bReadingLevels)
        {
            if (!strncmp(pLine, "END_COMBO", 9))
            {
                if (bReadingCombo)
                    nCurrentCombo++;
                nCurrentLine = 0;
                bReadingCombo = false;
                bReadingLevels = false;
            }
            else if (bReadingLevels)
            {
                sscanf(pLine, "%31s %f %f %f", aDataType, &vecHitLevel.x, &vecHitLevel.y, &vecHitLevel.z);
                m_aHitOffset[nCurrentLine] = vecHitLevel;
                nCurrentLine++;
            }
            else
            {
                nCurrentLine++;
                switch (nCurrentLine)
                {
                    case 1:
                        sscanf(pLine, "%31s %31s", aDataType, aTempName);
                        for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
                        {
                            if (!strcmp(aTempName, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
                            {
                                m_aComboData[nCurrentCombo].nAnimGroup = (AssocGroupId)i;
                                break;
                            }
                        }
                        break;
                    case 2:
                        sscanf(pLine, "%31s %f", aDataType, &fRange);
                        m_aComboData[nCurrentCombo].fGroupRange = fRange;
                        break;
                    case 3:
                    case 4:
                    case 5:
                    case 6:
                    case 7:
                        fGroundLoop = 0.0f;
                        sscanf(pLine, "%31s %f %f %f %31s %d %d %d %f", aDataType, &fHitTime, &fChainTime, &fRadius, aTempName, &nDamage, &nHitSound, &nAltHitSound, &fGroundLoop);
                        switch (nCurrentLine)
                        {
                            case 3:
                                nCurrentAttack = 0;
                                break;
                            case 4:
                                nCurrentAttack = 1;
                                break;
                            case 5:
                                nCurrentAttack = 2;
                                break;
                            case 6:
                                nCurrentAttack = 3;
                                break;
                            case 7:
                                nCurrentAttack = 4;
                                break;
                        }

                        m_aComboData[nCurrentCombo].aFireTime[nCurrentAttack] = fHitTime * (1.0f / 30.0f);
                        m_aComboData[nCurrentCombo].aComboTime[nCurrentAttack] = fChainTime * (1.0f / 30.0f);
                        m_aComboData[nCurrentCombo].aRadius[nCurrentAttack] = fRadius;
                        m_aComboData[nCurrentCombo].aHitLevel[nCurrentAttack] = GetHitLevel(aTempName);
                        m_aComboData[nCurrentCombo].aDamage[nCurrentAttack] = nDamage;
                        m_aComboData[nCurrentCombo].aHitSound[nCurrentAttack] = GetHitSound(nHitSound);
                        m_aComboData[nCurrentCombo].aAltHitSound[nCurrentAttack] = GetHitSound(nAltHitSound);

                        if (fGroundLoop > 0.0f)
                        {
                            m_aComboData[nCurrentCombo].aGroundLoopStart = fGroundLoop * (1.0f / 30.0f);
                        }
                        break;
                    case 8:
                        sscanf(pLine, "%31s %f %f", aDataType, &fHitTime, &fChainTime);
                        m_aComboData[nCurrentCombo].aBlockLoopStart = fHitTime * (1.0f / 30.0f);
                        m_aComboData[nCurrentCombo].aBlockLoopEnd = fChainTime * (1.0f / 30.0f);
                        break;
                    case 9:
                        sscanf(pLine, "%31s %x", aDataType, &nFlags);
                        m_aComboData[nCurrentCombo].nFlags = nFlags;
                        break;
                }
            }
        }
        else
        {
            if (!strncmp(pLine, "START_COMBO", 11))
                bReadingCombo = true;
            else if (!strncmp(pLine, "START_LEVELS", 12))
                bReadingLevels = true;
        }

        lineNo++;
    }

    CFileMgr::CloseFile(fid);
}

uint8 CTaskSimpleFight::GetHitLevel(const char* pString)
{
    if (pString[0] == 'H')
        return MHIT_LEVEL_HIGH;
    else if (pString[0] == 'L')
        return MHIT_LEVEL_LOW;
    else if (pString[0] == 'G')
        return MHIT_LEVEL_GROUND;
    else if (pString[0] == 'B')
        return MHIT_LEVEL_BEHIND;
    // the original's HL, LL and GL never matched (multi-character constants), so no move has the long levels: kept,
    // they'd give those moves more reach than other sa-mp clients

    return MHIT_LEVEL_NUM;
}

int16 CTaskSimpleFight::GetHitSound(const int32 nHitSound)
{
    tAudioEvent AudioEvent;
    switch (nHitSound)
    {
        case 1:
            AudioEvent = AUDIO_EVENT_PED_HIT_HIGH;
            break;
        case 2:
            AudioEvent = AUDIO_EVENT_PED_HIT_LOW;
            break;
        case 3:
            AudioEvent = AUDIO_EVENT_PED_HIT_GROUND;
            break;
        case 4:
            AudioEvent = AUDIO_EVENT_PED_HIT_GROUND_KICK;
            break;
        case 5:
            AudioEvent = AUDIO_EVENT_PED_HIT_HIGH_UNARMED;
            break;
        case 6:
            AudioEvent = AUDIO_EVENT_PED_HIT_LOW_UNARMED;
            break;
        case 7:
            AudioEvent = AUDIO_EVENT_PED_HIT_MARTIAL_PUNCH;
            break;
        case 8:
            AudioEvent = AUDIO_EVENT_PED_HIT_MARTIAL_KICK;
            break;
        default:
            AudioEvent = AUDIO_EVENT_PED_HIT_LOW;
            break;
    }

    return AudioEvent;
}

CTaskSimpleFight::CTaskSimpleFight(CEntity* pTargetEntity, int nCommand, uint32 nIdlePeriod) :
    CTaskSimple(), m_bIsFinished(false), m_bIsInControl(true), m_bAnimsReferenced(false), m_nRequiredAnimGroup(ANIM_MELEE_UNARMED_1), m_nComboSet(-1), m_nCurrentMove(-1),
    m_nLastCommand(MCOMMAND_IDLE), m_nNextCommand(nCommand), m_nIdleCounter(0), m_nContinueStrike(0), m_nChainCounter(0), m_pTargetEntity(pTargetEntity), m_pAnim(NULL),
    m_pIdleAnim(NULL), m_nNextChainsawStrikeTime(0)
{
    if (m_pTargetEntity)
        REGISTER_REFERENCE(m_pTargetEntity, &m_pTargetEntity);
    m_nIdlePeriod = nIdlePeriod > FIGHT_MAX_IDLE_PERIOD ? FIGHT_MAX_IDLE_PERIOD : nIdlePeriod;
}

CTaskSimpleFight::~CTaskSimpleFight()
{
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    if (m_pIdleAnim)
        m_pIdleAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    if (m_bAnimsReferenced && m_nRequiredAnimGroup != ANIM_MELEE_UNARMED_1)
    {
        CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
        int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_bAnimsReferenced = false;
    }
}

bool CTaskSimpleFight::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (pEvent && (pEvent->GetEventPriority() <= E_PRIORITY_POTENTAIL_WALK_INTO_FIRE || pEvent->GetEventPriority() == E_PRIORITY_PED_COLLISION_WITH_PED))
            return false;
        if (m_pAnim)
        {
            if (iPriority == ABORT_PRIORITY_IMMEDIATE)
                m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        if (m_pIdleAnim)
        {
            m_pIdleAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            if (m_pIdleAnim->GetBlendAmount() > 0.0f && m_pIdleAnim->GetBlendDelta() >= 0.0f)
            {
                if (iPriority == ABORT_PRIORITY_IMMEDIATE)
                    CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
                else
                    CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 16.0f);
            }
            m_pIdleAnim = NULL;
        }
        if (pPed)
        {
            pPed->GetPlayerData()->m_vecFightMovement = CVector2D(0.0f, 0.0f);
            SetPlayerMoveAnim((CPlayerPed*)pPed);
        }
        m_bIsFinished = true;
        return true;
    }
    m_nNextCommand = MCOMMAND_END_SLOW;
    return false;
}

bool CTaskSimpleFight::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
    {
        if (m_pIdleAnim)
        {
            m_pIdleAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            if (m_pIdleAnim->GetBlendAmount() > 0.0f && m_pIdleAnim->GetBlendDelta() >= 0.0f)
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 8.0f);
            m_pIdleAnim = NULL;
        }
        return true;
    }

    if (m_nComboSet == MCOMBO_IDLE || !m_bIsInControl)
        m_nIdleCounter += CTimer::GetTimeElapsedInMilliseconds();
    else
        m_nIdleCounter = 0;

    if (!m_bIsInControl && (m_nNextCommand < MCOMMAND_END_SLOW || (m_pAnim && m_pAnim->GetAnimId() == ANIM_STD_FIGHT_2IDLE)))
        return false;

    if (m_pIdleAnim == NULL &&
        (m_nLastCommand == MCOMMAND_END_SLOW || m_nLastCommand == MCOMMAND_END_QUICK || m_nLastCommand == MCOMMAND_END_RUNAWAY || m_nLastCommand == MCOMMAND_END_SPRINTAWAY))
    {
        m_bIsFinished = true;
    }
    else if (m_pIdleAnim == NULL && m_pAnim == NULL && pPed->GetMoveState() <= PEDMOVE_WALK)
    {
        m_nComboSet = GetAvailableComboSet(pPed, MCOMMAND_IDLE);
        m_pIdleAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup, ANIM_MELEE_IDLE, 4.0f);
        m_pIdleAnim->SetDeleteCallback(FinishMeleeAnimCB, this);
        pPed->SetMoveState(PEDMOVE_STILL);
        pPed->m_eMoveStateAnim = PEDMOVE_STILL;
        m_nComboSet = MCOMBO_IDLE;
        m_nLastCommand = MCOMMAND_IDLE;
    }

    if (m_nRequiredAnimGroup != ANIM_MELEE_UNARMED_1 && !m_bAnimsReferenced)
        GetAvailableComboSet(pPed, -1);

    if (m_pAnim == NULL)
    {
        if (m_nIdleCounter > m_nIdlePeriod && m_nNextCommand == MCOMMAND_IDLE && m_nComboSet == MCOMBO_IDLE)
            m_nNextCommand = MCOMMAND_END_SLOW;

        if ((m_nNextCommand != MCOMMAND_IDLE || m_nComboSet != MCOMBO_IDLE) && m_nLastCommand != MCOMMAND_END_RUNAWAY)
        {
            m_nComboSet = GetAvailableComboSet(pPed, m_nNextCommand);
            if (m_nNextCommand >= MCOMMAND_MOVE_FWD && m_nNextCommand <= MCOMMAND_MOVE_RIGHT)
                SetPlayerMoveAnim((CPlayerPed*)pPed);
            else
                StartAnim(pPed, ChooseAttackPlayer(pPed));
        }
    }
    else
    {
        tMeleeComboSet& currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
        if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW)
            pPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_ACTIVE);

        if (m_nComboSet < MCOMBO_UNARMED_1)
        {
            static const float SHUFFLE_SIDE_END_TIME = 0.4f;
            if ((m_nLastCommand == MCOMMAND_SHUFFLE_LEFT || m_nLastCommand == MCOMMAND_SHUFFLE_RIGHT) &&
                m_pAnim->GetCurrentTime() / m_pAnim->GetTotalTime() > SHUFFLE_SIDE_END_TIME && m_pAnim->GetBlendDelta() > -4.0f)
                m_pAnim->SetBlendDelta(-4.0f);
            else if (m_nLastCommand == MCOMMAND_MOVE_FWD)
            {
                if (m_nNextCommand == MCOMMAND_MOVE_FWD)
                    m_nNextCommand = MCOMMAND_IDLE;
                else if (m_pAnim->GetBlendDelta() > -4.0f)
                    m_pAnim->SetBlendDelta(-4.0f);
            }
        }
        else if (m_nLastCommand == MCOMMAND_BLOCK)
        {
            if (m_nNextCommand == MCOMMAND_BLOCK && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
            {
                if ((m_pAnim->GetCurrentTime() < currentCombo.aBlockLoopStart && m_pAnim->GetCurrentTime() + m_pAnim->GetTimeStep() >= currentCombo.aBlockLoopStart) ||
                    (m_pAnim->GetCurrentTime() < currentCombo.aBlockLoopEnd && m_pAnim->GetCurrentTime() + m_pAnim->GetTimeStep() >= currentCombo.aBlockLoopEnd))
                {
                    m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                    m_pAnim->SetCurrentTime(currentCombo.aBlockLoopStart);
                }
            }
            else if (m_nNextCommand != MCOMMAND_BLOCK)
            {
                if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
                {
                    if (m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f)
                        m_pAnim->SetBlendDelta(-4.0f);
                }

                if (m_nNextCommand >= MCOMMAND_ATTACK_1)
                {
                    m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                    m_pAnim = NULL;
                }
            }

            if (m_nNextCommand == MCOMMAND_BLOCK)
                m_nNextCommand = MCOMMAND_IDLE;
        }
        else if (m_pAnim->GetBlendAmount() > ATTACK_ANIM_BLENDED_IN && m_pAnim->GetBlendDelta() >= 0.0f)
        {
            if (m_pAnim->GetCurrentTime() > currentCombo.aFireTime[m_nCurrentMove] && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < currentCombo.aFireTime[m_nCurrentMove])
            {
                pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWING, 0.0f, 1.0f, NULL, 0, currentCombo.aHitSound[m_nCurrentMove], 0);
                if (m_nComboSet == MCOMBO_UNARMED_2 && m_nCurrentMove >= MATTACK_1 && m_nCurrentMove <= MATTACK_3)
                {
                    pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWING, 0.0f, 1.0f, NULL, 0, currentCombo.aHitSound[m_nCurrentMove],
                                                         AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);
                    if (m_nNextCommand >= MCOMMAND_ATTACK_1 && m_nNextCommand <= MCOMMAND_ATTACK_4)
                        m_nNextCommand = MCOMMAND_IDLE;
                }
                else if (m_nNextCommand >= MCOMMAND_ATTACK_1 && m_nNextCommand <= MCOMMAND_ATTACK_4)
                    m_nNextCommand = MCOMMAND_IDLE;

                // MHIT_LEVEL_NUM: a move that doesn't strike
                if (currentCombo.aHitLevel[m_nCurrentMove] != MHIT_LEVEL_NUM)
                {
                    CVector vec = pPed->GetMatrix() * m_aHitOffset[currentCombo.aHitLevel[m_nCurrentMove]];
                    if (m_nCurrentMove == MATTACK_MOVING)
                        vec += pPed->m_vecMoveSpeed * CTimer::GetTimeStep();
                    FightStrike(pPed, vec);
                }
            }
            else if (m_pAnim->GetCurrentTime() >= currentCombo.aComboTime[m_nCurrentMove] && m_nNextCommand >= MCOMMAND_ATTACK_1 && m_nNextCommand <= MCOMMAND_ATTACK_4)
            {
                if (m_nCurrentMove == MATTACK_1 || m_nCurrentMove == MATTACK_2)
                {
                    m_nComboSet = GetAvailableComboSet(pPed, m_nNextCommand);
                    StartAnim(pPed, ChooseAttackPlayer(pPed));
                }
                else if (m_nCurrentMove == MATTACK_GROUND)
                {
                    if (ChooseAttackPlayer(pPed) == MATTACK_GROUND)
                        StartAnim(pPed, MATTACK_GROUND);
                }
                else if (m_nCurrentMove == MATTACK_MOVING)
                {
                    if (m_nComboSet == MCOMBO_CHAINSAW)
                    {
                        // rewound for a strike only once per 30 fps strike period, else held just past
                        // the hit so it doesn't strike, as at 30 fps
                        uint32 nNow = CTimer::GetTimeInMilliseconds();
                        if (CTimer::GetTimeStep() >= TIMER_STEP_AT_30FPS || (int32)(nNow - m_nNextChainsawStrikeTime) >= 0)
                        {
                            m_pAnim->SetCurrentTime(currentCombo.aFireTime[m_nCurrentMove] - FIGHT_CHAINSAW_REWIND_TIME);
                            if ((int32)(nNow - m_nNextChainsawStrikeTime) > FIGHT_CHAINSAW_STRIKE_PERIOD_MS)
                                m_nNextChainsawStrikeTime = nNow;
                            m_nNextChainsawStrikeTime += FIGHT_CHAINSAW_STRIKE_PERIOD_MS;
                        }
                        else
                            m_pAnim->SetCurrentTime(currentCombo.aFireTime[m_nCurrentMove] + 0.001f);
                    }
                    else
                    {
                        m_nComboSet = GetAvailableComboSet(pPed, m_nNextCommand);
                        StartAnim(pPed, ChooseAttackPlayer(pPed));
                    }
                }
            }
        }
    }

    if (m_pTargetEntity)
    {
        CVector vecDir = m_pTargetEntity->GetPosition() - pPed->GetPosition();
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
    }
    else if (CCamera::m_bUseMouse3rdPerson && ((CPlayerPed*)pPed)->GetPadFromPlayer()->GetTarget())
    {
        CVector vecCamFwd = pPed->GetAim().vecFront;
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecCamFwd.x, vecCamFwd.y);
    }

    m_bIsInControl = false;
    return false;
}

bool CTaskSimpleFight::ControlFight(CEntity* pTargetEntity, int8 nCommand)
{
    m_bIsInControl = true;
    if (pTargetEntity != m_pTargetEntity)
    {
        if (m_pTargetEntity)
            m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
        m_pTargetEntity = pTargetEntity;
        if (m_pTargetEntity)
            REGISTER_REFERENCE(m_pTargetEntity, &m_pTargetEntity);
    }
    if (nCommand > m_nNextCommand)
        m_nNextCommand = nCommand;
    return true;
}

bool CTaskSimpleFight::BeHitWhileBlocking(CPed* pPed, CPed* pAttacker, int8 nAttackCombo, int8 nAttackMove)
{
    if (m_nLastCommand == MCOMMAND_BLOCK && m_pAnim && !m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime())
    {
        bool bBreakBlock = false;
        if (DotProduct(pAttacker->GetPosition() - pPed->GetPosition(), pPed->m_pMat->GetForward()) < FIGHT_BLOCK_MIN_FACING_DOT)
            bBreakBlock = true;
        if (nAttackCombo == MCOMBO_BBALLBAT || nAttackCombo == MCOMBO_GOLFCLUB || nAttackCombo == MCOMBO_SWORD || nAttackCombo == MCOMBO_CHAINSAW)
        {
            if (m_nComboSet < MCOMBO_BBALLBAT || m_nComboSet > MCOMBO_CHAINSAW || m_nComboSet == MCOMBO_KNIFE)
                return false;
        }
        if (nAttackCombo == MCOMBO_KNIFE)
        {
            if (m_nComboSet < MCOMBO_BBALLBAT || m_nComboSet > MCOMBO_CHAINSAW)
                bBreakBlock = true;
        }
        else if (nAttackCombo == MCOMBO_UNARMED_4 && nAttackMove == MATTACK_2)
            bBreakBlock = true;
        if (!bBreakBlock)
        {
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            return true;
        }
    }
    return false;
}

float CTaskSimpleFight::GetStrikeDamage(CPed* pPed)
{
    float fStrikeDamage = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].aDamage[m_nCurrentMove];
    if (pPed->GetPlayerData()->m_bAdrenaline)
        fStrikeDamage = FIGHT_ADRENALINE_STRIKE_DAMAGE;
    else
        fStrikeDamage *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_FIGHT_DAMAGE);
    return fStrikeDamage;
}

void CTaskSimpleFight::StartAnim(CPed* pPed, int nNewMove)
{
    if (nNewMove < 0)
    {
        m_nNextCommand = MCOMMAND_IDLE;
        return;
    }

    if (m_pAnim)
    {
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }

    switch (m_nNextCommand)
    {
        case MCOMMAND_ATTACK_1:
        case MCOMMAND_ATTACK_2:
        case MCOMMAND_ATTACK_3:
        case MCOMMAND_ATTACK_4:
            m_nCurrentMove = nNewMove;
            m_nContinueStrike = 1;
            m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup,
                                                   (AnimationId)(ANIM_MELEE_ATTACK_1 + m_nCurrentMove), 8.0f);
            m_pAnim->SetFinishCallback(FinishMeleeAnimCB, this);
            if (m_nCurrentMove == MATTACK_GROUND && m_pAnim->GetCurrentTime() != 0.0f)
                m_pAnim->SetCurrentTime(m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].aGroundLoopStart);
            if (pPed->GetPlayerData())
            {
                m_pAnim->SetSpeed(CStats::GetFatAndMuscleModifier(STAT_MODIFIER_FIGHT_SPEED));
                if (m_nCurrentMove < MATTACK_MOVING)
                    pPed->SetMoveState(PEDMOVE_STILL);
            }
            break;
        case MCOMMAND_IDLE:
            m_nComboSet = MCOMBO_IDLE;
            m_nCurrentMove = 0;
            m_nContinueStrike = 0;
            if (pPed->GetMoveState() < PEDMOVE_WALK)
            {
                m_nComboSet = GetAvailableComboSet(pPed, MCOMMAND_IDLE);
                if (!m_pIdleAnim)
                {
                    m_pIdleAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup, ANIM_MELEE_IDLE, 8.0f);
                    m_pIdleAnim->SetDeleteCallback(FinishMeleeAnimCB, this);
                }
                else if (m_pIdleAnim->GetBlendAmount() < 1.0f && m_pIdleAnim->GetBlendDelta() <= 0.0f)
                {
                    m_pIdleAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup, ANIM_MELEE_IDLE, 8.0f);
                }
                pPed->GetPlayerData()->m_vecFightMovement = CVector2D(0.0f, 0.0f);
                SetPlayerMoveAnim((CPlayerPed*)pPed);
                m_nComboSet = MCOMBO_IDLE;
            }
            else
                m_bIsFinished = true;
            break;
        case MCOMMAND_MOVE_FWD:
        case MCOMMAND_MOVE_LEFT:
        case MCOMMAND_MOVE_BACK:
        case MCOMMAND_MOVE_RIGHT:
        case MCOMMAND_SHUFFLE_FWD:
        case MCOMMAND_SHUFFLE_LEFT:
        case MCOMMAND_SHUFFLE_BACK:
        case MCOMMAND_SHUFFLE_RIGHT:
            break;
        case MCOMMAND_BLOCK:
            m_nCurrentMove = 0;
            m_nContinueStrike = 0;
            if (!(m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nFlags & MCOMBO_FLAG_BLOCK))
                m_nComboSet = MCOMBO_UNARMED_1;
            m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup, ANIM_MELEE_BLOCK, 8.0f);
            m_pAnim->SetFinishCallback(FinishMeleeAnimCB, this);
            break;
        case MCOMMAND_END_SLOW:
        case MCOMMAND_END_QUICK:
        case MCOMMAND_END_RUNAWAY:
        case MCOMMAND_END_SPRINTAWAY:
        case MCOMMAND_END_DUCK:
        {
            int8 nStoredCommand = m_nNextCommand;
            if (pPed->GetPlayerData())
            {
                pPed->GetPlayerData()->m_vecFightMovement = CVector2D(0.0f, 0.0f);
                SetPlayerMoveAnim((CPlayerPed*)pPed);
                if (nStoredCommand == MCOMMAND_END_SPRINTAWAY)
                    pPed->GetPlayerData()->m_moveBlendRatio = 2.0f;
                else if (nStoredCommand == MCOMMAND_END_RUNAWAY)
                    pPed->GetPlayerData()->m_moveBlendRatio = 1.0f;
            }
            else
            {
                if (nStoredCommand == MCOMMAND_END_SPRINTAWAY)
                    pPed->SetMoveState(PEDMOVE_RUN);
                else if (nStoredCommand == MCOMMAND_END_RUNAWAY)
                    pPed->SetMoveState(PEDMOVE_WALK);
                else
                    pPed->SetMoveState(PEDMOVE_STILL);
                pPed->m_eMoveStateAnim = pPed->GetMoveState();
            }
            if (nStoredCommand == MCOMMAND_END_SPRINTAWAY)
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_RUN, 8.0f);
            else if (nStoredCommand == MCOMMAND_END_RUNAWAY)
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_WALK, 8.0f);
            else if (nStoredCommand == MCOMMAND_END_QUICK)
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 4.0f);
            // not one that's being aborted: with its anim back it would never end
            else if (nStoredCommand == MCOMMAND_END_DUCK && pPed->m_nPedFlags.bIsDucking && pPed->GetPedIntelligence()->GetTaskDuck(true) &&
                     !pPed->GetPedIntelligence()->GetTaskDuck(true)->GetIsAborting())
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_CROUCH, 4.0f);
            else
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 2.0f);
            if (m_pIdleAnim)
                m_pIdleAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            else
                m_bIsFinished = true;
            m_nNextCommand = MCOMMAND_END_RUNAWAY;
            break;
        }
    }
    m_nLastCommand = m_nNextCommand;
    m_nNextCommand = MCOMMAND_IDLE;
}

int8 CTaskSimpleFight::GetAvailableComboSet(CPed* pPed, int8 nNextCommand)
{
    int32 blockIndex;
    CAnimBlock* pAnimBlock;
    if (nNextCommand < MCOMMAND_IDLE)
    {
        if (m_nRequiredAnimGroup != ANIM_MELEE_UNARMED_1 && !m_bAnimsReferenced)
        {
            pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
            if (pAnimBlock == NULL)
                pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(m_nRequiredAnimGroup));
            blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
            if (pAnimBlock->m_loaded)
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_bAnimsReferenced = true;
            }
        }
        return MCOMBO_IDLE;
    }
    if (nNextCommand != MCOMMAND_BLOCK && nNextCommand != MCOMMAND_IDLE && (nNextCommand < MCOMMAND_ATTACK_1 || nNextCommand > MCOMMAND_ATTACK_4))
        return MCOMBO_IDLE;

    CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    int8 nComboSet = pWeaponInfo->GetMeleeCombo();
    if (nNextCommand == MCOMMAND_ATTACK_2)
        nComboSet = pPed->m_nExtraMeleeCombo;
    if (nNextCommand != MCOMMAND_ATTACK_2 && nComboSet == MCOMBO_UNARMED_1 && (nNextCommand == MCOMMAND_BLOCK || nNextCommand == MCOMMAND_IDLE))
        nComboSet = pPed->m_nExtraMeleeCombo;
    if (nNextCommand == MCOMMAND_IDLE && !(m_aComboData[nComboSet - MCOMBO_UNARMED_1].nFlags & MCOMBO_FLAG_IDLE))
        return MCOMBO_UNARMED_1;
    if (m_aComboData[nComboSet - MCOMBO_UNARMED_1].nAnimGroup != ANIM_MELEE_UNARMED_1)
    {
        if (m_aComboData[nComboSet - MCOMBO_UNARMED_1].nAnimGroup != m_nRequiredAnimGroup)
        {
            if (m_bAnimsReferenced)
            {
                CAnimManager::RemoveAnimBlockRef((int32)(CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock() - CAnimManager::ms_aAnimBlocks));
                m_bAnimsReferenced = false;
            }
            m_nRequiredAnimGroup = m_aComboData[nComboSet - MCOMBO_UNARMED_1].nAnimGroup;
        }
        else if (m_bAnimsReferenced)
            return nComboSet;
        pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
        if (pAnimBlock == NULL)
            pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(m_nRequiredAnimGroup));
        blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        if (pAnimBlock->m_loaded)
        {
            CAnimManager::AddAnimBlockRef(blockIndex);
            m_bAnimsReferenced = true;
        }
        else
        {
            CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            if (m_nNextCommand >= MCOMMAND_ATTACK_1 && m_nNextCommand <= MCOMMAND_ATTACK_4)
                m_nNextCommand = MCOMMAND_ATTACK_1;
            return MCOMBO_UNARMED_1;
        }
    }
    return nComboSet;
}

void CTaskSimpleFight::SetPlayerMoveAnim(CPlayerPed* pPlayerPed)
{
    CAnimBlendAssociation* pAnimFwd = RpAnimBlendClumpGetAssociation((rw::Clump*)pPlayerPed->m_pRwObject, ANIM_STD_MELEE_FWD);
    CAnimBlendAssociation* pAnimLeft = RpAnimBlendClumpGetAssociation((rw::Clump*)pPlayerPed->m_pRwObject, ANIM_STD_MELEE_LEFT);
    CAnimBlendAssociation* pAnimBack = RpAnimBlendClumpGetAssociation((rw::Clump*)pPlayerPed->m_pRwObject, ANIM_STD_MELEE_BACK);
    CAnimBlendAssociation* pAnimRight = RpAnimBlendClumpGetAssociation((rw::Clump*)pPlayerPed->m_pRwObject, ANIM_STD_MELEE_RIGHT);
    if ((m_nNextCommand == MCOMMAND_IDLE && m_nComboSet == MCOMBO_IDLE) || pPlayerPed->GetPlayerData()->m_vecFightMovement.Magnitude() < FIGHT_PLAYER_MIN_MOVE)
    {
        if (pAnimFwd)
            pAnimFwd->SetBlendDelta(-8.0f);
        if (pAnimLeft)
            pAnimLeft->SetBlendDelta(-8.0f);
        if (pAnimBack)
            pAnimBack->SetBlendDelta(-8.0f);
        if (pAnimRight)
            pAnimRight->SetBlendDelta(-8.0f);
        m_nComboSet = MCOMBO_IDLE;
        m_nLastCommand = m_nNextCommand = MCOMMAND_IDLE;
        return;
    }
    float fBlendLength = CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.x) + CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.y);
    float fBlendX = pPlayerPed->GetPlayerData()->m_vecFightMovement.x / fBlendLength;
    float fBlendY = pPlayerPed->GetPlayerData()->m_vecFightMovement.y / fBlendLength;
    if (fBlendX > 0.0f)
    {
        if (pAnimLeft)
            pAnimLeft->SetBlendAmount(0.0f);
        if (pAnimRight == NULL)
            pAnimRight = CAnimManager::AddAnimation((rw::Clump*)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_MELEE_RIGHT);
        pAnimRight->SetBlendAmount(fBlendX);
    }
    else if (fBlendX < 0.0f)
    {
        if (pAnimRight)
            pAnimRight->SetBlendAmount(0.0f);
        if (pAnimLeft == NULL)
            pAnimLeft = CAnimManager::AddAnimation((rw::Clump*)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_MELEE_LEFT);
        pAnimLeft->SetBlendAmount(-fBlendX);
    }
    if (fBlendY < 0.0f)
    {
        if (pAnimBack)
            pAnimBack->SetBlendAmount(0.0f);
        if (pAnimFwd == NULL)
            pAnimFwd = CAnimManager::AddAnimation((rw::Clump*)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_MELEE_FWD);
        pAnimFwd->SetBlendAmount(-fBlendY);
    }
    else if (fBlendY > 0.0f)
    {
        if (pAnimFwd)
            pAnimFwd->SetBlendAmount(0.0f);
        if (pAnimBack == NULL)
            pAnimBack = CAnimManager::AddAnimation((rw::Clump*)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_MELEE_BACK);
        pAnimBack->SetBlendAmount(fBlendY);
    }
    m_nComboSet = MCOMBO_MOVE;
    m_nLastCommand = m_nNextCommand;
    m_nNextCommand = MCOMMAND_IDLE;
}

CPed* CTaskSimpleFight::FightHitPed(CPed* pPed, CPed* pHitPed, CVector& vecHitPoint, CVector& vecDelta, int16 nColPieceType)
{
    if (pHitPed->IsPlayer() && pHitPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GET_UP)
        return NULL;

    if (pHitPed->GetPedIntelligence()->GetTaskFighting() && pHitPed->GetPedIntelligence()->GetTaskFighting()->BeHitWhileBlocking(pHitPed, pPed, m_nComboSet, m_nCurrentMove))
    {
        tMeleeComboSet& currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
        pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aAltHitSound[m_nCurrentMove], -FIGHT_BLOCKED_HIT_VOLUME_DROP, 1.0f, pHitPed, 0, 0, 0);
        if (m_nComboSet == MCOMBO_UNARMED_2 && m_nCurrentMove >= MATTACK_1 && m_nCurrentMove <= MATTACK_3)
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aAltHitSound[m_nCurrentMove], -FIGHT_BLOCKED_HIT_VOLUME_DROP, 1.0f, pHitPed, 0, 0,
                                                 AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);
        return NULL;
    }

    tMeleeComboSet& currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
    int32 nStrikeDamage = GetStrikeDamage(pPed);
    CVector vecStrikePos = vecHitPoint + vecDelta;
    m_nContinueStrike = -1;

    int nDirn = CPedGeometryAnalyser::ComputePedShotSide(*pHitPed, pPed->GetPosition());
    bool bHitPed = CWeapon::GenerateDamageEvent(pHitPed, pPed, pPed->GetWeapon()->GetWeaponType(), nStrikeDamage, (ePedPieceTypes)nColPieceType, nDirn);

    if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW)
        pPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_CUTTING);

    // nDirn: the side hit, 0 the front (then 1 left, 2 back, 3 right)
    if (nDirn == 0)
    {
        if (m_nComboSet == MCOMBO_UNARMED_2 && m_nCurrentMove >= MATTACK_1 && m_nCurrentMove <= MATTACK_3)
        {
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0, 0);
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0, AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);
        }
        else if (m_nComboSet == MCOMBO_UNARMED_4 && m_nCurrentMove == MATTACK_2)
        {
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0, AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0,
                                                 AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove] * FIGHT_DOUBLE_HIT_SECOND_DELAY_MULT);
        }
        else
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0, 0);
    }
    else
    {
        pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aAltHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0, 0);
        if (m_nComboSet == MCOMBO_UNARMED_2 && m_nCurrentMove >= MATTACK_1 && m_nCurrentMove <= MATTACK_3)
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aAltHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0, AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);
    }

    int32 bloodChance;
    if (m_nComboSet == MCOMBO_BBALLBAT || m_nComboSet == MCOMBO_KNIFE || m_nComboSet == MCOMBO_GOLFCLUB || m_nComboSet == MCOMBO_SWORD || m_nComboSet == MCOMBO_CHAINSAW)
        bloodChance = 100;
    else if (m_nComboSet == MCOMBO_UNARMED_1 && m_nCurrentMove == MATTACK_MOVING)
        bloodChance = -1;
    else
        bloodChance = 100.0f - pHitPed->GetHealth();

    if (CGeneral::GetRandomNumberInRange(0, 100) < bloodChance)
    {
        CVector bloodPos = vecHitPoint;
        CVector bloodDir = pPed->GetPosition() - pHitPed->GetPosition();
        bloodDir.Normalise();
        if (!pHitPed->IsAlive())
        {
            bloodDir.x = 0.0f;
            bloodDir.y = 0.0f;
            bloodDir.z = 2.0f;
        }
        int32 numBlood = FIGHT_NUM_BLOOD;
        if (m_nComboSet == MCOMBO_BBALLBAT || m_nComboSet == MCOMBO_KNIFE || m_nComboSet == MCOMBO_GOLFCLUB || m_nComboSet == MCOMBO_SWORD || m_nComboSet == MCOMBO_CHAINSAW)
        {
            numBlood = FIGHT_NUM_BLOOD_WEAPON;
            if (pHitPed->IsAlive())
                bloodDir *= FIGHT_BLOOD_WEAPON_SPEED_MULT;
        }
        g_fx.AddBlood(bloodPos, bloodDir, numBlood, pHitPed->m_lightingFromCollision);
    }

    if (bHitPed)
        return pHitPed;
    return NULL;
}

void CTaskSimpleFight::FightHitCar(CPed* pPed, CVehicle* pHitCar, CVector& vecHitPoint, CVector& vecDelta, int16 nColPieceType, uint8 nColSurfaceType)
{
    float HealthBefore = pHitCar->m_nHealth, HealthAfter;
    float fStrikeDamage = GetStrikeDamage(pPed);
    eWeaponType weaponType = pPed->GetWeapon()->GetWeaponType();
    if (weaponType == WEAPONTYPE_CHAINSAW)
    {
        CVector vecMoveSpeed(0.0f, 0.0f, 0.0f);
        rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)pPed->m_pRwObject);
        // bone 24: the right hand
        rw::Matrix* boneMat = &pHierarchy->matrices[pHierarchy->getIndex(BONETAG_R_HAND)];
        CVector sparkDir(boneMat->at);
        float sparkSpeed = 5.0f;
        g_fx.AddSparks(vecHitPoint, sparkDir, sparkSpeed, FIGHT_CHAINSAW_NUM_SPARKS, vecMoveSpeed, true, FIGHT_CHAINSAW_SPARK_SPREAD, 1.0f);
        pHitCar->VehicleDamage(FIGHT_CHAINSAW_CAR_DAMAGE_MULT * (pHitCar->pHandling->fMass) * fStrikeDamage, nColPieceType, pPed, &vecHitPoint, &vecDelta, WEAPONTYPE_CHAINSAW);
    }
    else
        pHitCar->VehicleDamage(FIGHT_CAR_DAMAGE_MULT * (pHitCar->pHandling->fMass) * fStrikeDamage, nColPieceType, pPed, &vecHitPoint, &vecDelta, weaponType);
    HealthAfter = pHitCar->m_nHealth;
    if (HealthAfter < HealthBefore)
    {
        pHitCar->LastDamagedWeaponType = weaponType;
        pHitCar->pLastDamageEntity = pPed;
        REGISTER_REFERENCE(pPed, &pHitCar->pLastDamageEntity);
    }
    {
        if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW)
            pPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_CUTTING);
        tMeleeComboSet& currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
        pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitCar, nColSurfaceType, 0, 0);
    }
    g_fx.AddPunchImpact(vecHitPoint, vecDelta, FIGHT_NUM_PUNCH_IMPACTS);
}

void CTaskSimpleFight::FightHitObj(CPed* pPed, CObject* pHitObj, CVector& vecHitPoint, CVector& vecDelta, int16 nColPieceType, uint8 nColSurfaceType)
{
    CVector vecNormal = vecDelta;
    float fStrikeDamage = GetStrikeDamage(pPed);
    if (pHitObj->m_nCollisionDamageEffect >= D_EFFECT_BREAKABLE)
    {
        pHitObj->ObjectDamage(fStrikeDamage * FIGHT_OBJECT_DAMAGE_MULT, &vecHitPoint, &vecNormal, pPed, pPed->GetWeapon()->GetWeaponType());
    }
    else if (!pHitObj->m_nPhysicalFlags.bInfiniteMass && pHitObj->m_pObjectInfo->m_fCollisionDamageMultiplier < FIGHT_OBJECT_UNPUSHABLE_DAMAGE_MULT)
    {
        if (pHitObj->GetIsStatic() && pHitObj->m_pObjectInfo->m_fUprootLimit <= 0.0f)
        {
            pHitObj->SetIsStatic(false);
            pHitObj->AddToMovingList();
        }
        if (!pHitObj->GetIsStatic())
        {
            float fShootForce = -FIGHT_OBJECT_PUSH_FORCE;
            if (pHitObj->m_nPhysicalFlags.bPoolBallPhysics)
                fShootForce = -FIGHT_POOL_BALL_PUSH_FORCE;
            pHitObj->ApplyForce(fShootForce * vecNormal, vecHitPoint - pHitObj->GetPosition(), true);
        }
        pHitObj->ObjectDamage(fStrikeDamage * FIGHT_OBJECT_DAMAGE_MULT, &vecHitPoint, &vecNormal, pPed, pPed->GetWeapon()->GetWeaponType());
    }
    else
    {
        pHitObj->ObjectDamage(fStrikeDamage * FIGHT_OBJECT_DAMAGE_MULT, &vecHitPoint, &vecNormal, pPed, pPed->GetWeapon()->GetWeaponType());
    }
    {
        if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW)
            pPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_CUTTING);
        tMeleeComboSet& currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
        pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitObj, nColSurfaceType, 0, 0);
    }
    g_fx.AddPunchImpact(vecHitPoint, vecNormal, FIGHT_NUM_PUNCH_IMPACTS);
}

uint8 CTaskSimpleFight::FightStrike(CPed* pPed, CVector& vec)
{
    CVector vecDelta;
    CVector vecPed2HitPed, vecTemp;
    float fTempDist;
    uint8 nHit = false;
    uint8 nColPieceType = 0;
    uint8 nSwingMissed = true;
    float fSphereDist = 0.0f, fBoundCentreDist = 0.0f;
    tMeleeComboSet& currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];

    CMatrix matTestPoint;

    if (pPed->IsPlayer() && pPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_UNARMED)
        CGlass::BreakGlassPhysically(vec, currentCombo.aRadius[m_nCurrentMove]);

    CEntity** ppClosePeds = pPed->GetPedIntelligence()->GetNearbyPeds();
    CEntity** ppCloseCars = pPed->GetPedIntelligence()->GetNearbyVehicles();
    CEntity* ppCloseObjects[FIGHT_MAX_CLOSE_OBJECTS];
    int16 nNumObj = 0;
    CPed* pConnectWithPed = NULL;
    CWorld::FindObjectsInRange(vec, FIGHT_CLOSE_OBJECTS_RANGE, true, &nNumObj, FIGHT_MAX_CLOSE_OBJECTS, ppCloseObjects, false, false, false, true, false);

    FightSetUpCol(currentCombo.aRadius[m_nCurrentMove]);
    CMatrix matTestStrike(pPed->GetMatrix());
    matTestStrike.SetTranslateOnly(vec);

    for (int i = 0; i < 2 * CEntityScanner::MAX_NUM_ENTITIES + nNumObj; i++)
    {
        CEntity* pCloseEntity;
        CPed* pHitPed = NULL;
        CVehicle* pHitCar = NULL;
        CObject* pHitObj = NULL;
        if (i < CEntityScanner::MAX_NUM_ENTITIES)
        {
            pCloseEntity = ppClosePeds[i];
            pHitPed = (CPed*)pCloseEntity;
        }
        else if (i < 2 * CEntityScanner::MAX_NUM_ENTITIES)
        {
            pCloseEntity = ppCloseCars[i - CEntityScanner::MAX_NUM_ENTITIES];
            pHitCar = (CVehicle*)pCloseEntity;
        }
        else
        {
            pCloseEntity = ppCloseObjects[i - 2 * CEntityScanner::MAX_NUM_ENTITIES];
            pHitObj = (CObject*)pCloseEntity;
        }

        if (pCloseEntity == NULL)
            continue;

        fTempDist = currentCombo.aRadius[m_nCurrentMove] + pCloseEntity->GetBoundRadius();
        if (pHitPed && currentCombo.aHitLevel[m_nCurrentMove] >= MHIT_LEVEL_HIGH_LONG)
            fTempDist += currentCombo.aRadius[m_nCurrentMove] * 0.5f;

        if ((pHitPed && (pHitPed->GetUsesCollision() || !pHitPed->IsAlive() ||
                         (pHitPed->m_nPedFlags.bInVehicle && pHitPed->m_pMyVehicle && pHitPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))) ||
            (pHitCar && pHitCar->GetBaseVehicleType() == VEHICLE_TYPE_CAR) || (pHitObj && pHitObj->GetUsesCollision()))
        {
            if (pHitPed)
                fBoundCentreDist = (pCloseEntity->GetBoundCentre() - vec).Magnitude2DSqr();
            else
                fBoundCentreDist = (pCloseEntity->GetBoundCentre() - vec).MagnitudeSqr();

            if (fBoundCentreDist < fTempDist * fTempDist)
            {
                if (pHitPed)
                {
                    int nCountLoops = 0;
                    CColModel* pColModel = ((CPedModelInfo*)CModelInfo::GetModelInfo(pHitPed->m_nModelIndex))->AnimatePedColModelSkinnedWorld((rw::Clump*)pHitPed->m_pRwObject);
                    CCollisionData* pColData = pColModel->GetCollisionData();
                    nHit = false;
                    while (nCountLoops < 2)
                    {
                        for (int j = 0; j < pColData->m_nNoOfSpheres; j++)
                        {
                            vecDelta = pColData->m_pSphereArray[j].m_vecCentre - vec;
                            fSphereDist = vecDelta.MagnitudeSqr();
                            fTempDist = pColData->m_pSphereArray[j].m_fRadius + currentCombo.aRadius[m_nCurrentMove];
                            fTempDist *= fTempDist;
                            if (fSphereDist < fTempDist)
                            {
                                nColPieceType = PED_SPHERE_CHEST;
                                CPed* pTempPed = FightHitPed(pPed, pHitPed, vec, vecDelta, nColPieceType);
                                if (pTempPed)
                                    pConnectWithPed = pTempPed;
                                nSwingMissed = false;
                                nHit = true;
                                break;
                            }
                        }
                        if (!nHit && currentCombo.aHitLevel[m_nCurrentMove] >= MHIT_LEVEL_HIGH_LONG)
                        {
                            vec += pPed->GetMatrix().GetForward() * FIGHT_LONG_STRIKE_STEP * currentCombo.aRadius[m_nCurrentMove];
                            nCountLoops++;
                        }
                        else
                            nCountLoops = 10;
                    }
                }
                else
                {
                    int32 nNumCols = CCollision::ProcessColModels(matTestStrike, m_sStrikeColModel, pCloseEntity->GetMatrix(), pCloseEntity->GetColModel(), CWorld::m_aTempColPts,
                                                                  NULL, NULL, false);
                    if (nNumCols > 0)
                    {
                        if (pHitCar)
                            FightHitCar(pPed, pHitCar, CWorld::m_aTempColPts[0].GetPosition(), CWorld::m_aTempColPts[0].GetNormal(), CWorld::m_aTempColPts[0].GetPieceTypeB(),
                                        CWorld::m_aTempColPts[0].GetSurfaceTypeB());
                        else if (pHitObj)
                            FightHitObj(pPed, pHitObj, CWorld::m_aTempColPts[0].GetPosition(), CWorld::m_aTempColPts[0].GetNormal(), CWorld::m_aTempColPts[0].GetPieceTypeB(),
                                        CWorld::m_aTempColPts[0].GetSurfaceTypeB());
                    }
                }
            }
        }
    }

    if (m_nComboSet == MCOMBO_UNARMED_4 && m_nCurrentMove == MATTACK_2 && m_pAnim)
    {
        CAnimBlendAssociation* pBeKneedAnim = NULL;
        if (pConnectWithPed)
            pBeKneedAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pConnectWithPed->m_pRwObject, ANIM_MELEE_HIT_2);
        if (pBeKneedAnim == NULL)
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        }
    }

    return false;
}

void CTaskSimpleFight::FightSetUpCol(float fRadius)
{
    if (m_sStrikeColModel.m_pColData == NULL)
    {
        m_sStrikeColModel.m_pColData = &m_sStrikeColData;
        m_sStrikeColData.m_pSphereArray = m_sStrikeSpheres;
        m_sStrikeColData.m_nNoOfSpheres = 1;
    }
    m_sStrikeColData.m_pSphereArray[0].Set(fRadius, CVector(0.0f, 0.0f, 0.0f), 0, 0, 255);
    m_sStrikeColModel.SetBoundRadius(fRadius);
    m_sStrikeColModel.SetBoundOffset(CVector(0.0f, 0.0f, 0.0f));
    m_sStrikeColModel.SetBoundBoxMin(CVector(-fRadius, -fRadius, -fRadius));
    m_sStrikeColModel.SetBoundBoxMax(CVector(fRadius, fRadius, fRadius));
}

int16 CTaskSimpleFight::ChooseAttackPlayer(CPed* pPed)
{
    int16 nChosenMove = -1;
    bool bLookForTarget = true;
    if (m_pTargetEntity)
        bLookForTarget = false;
    if (m_nNextCommand < MCOMMAND_ATTACK_1 || m_nNextCommand > MCOMMAND_ATTACK_4 || m_nComboSet < MCOMBO_UNARMED_1)
        nChosenMove = MATTACK_2;

    uint8 nCurrentComboFlags = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nFlags;
    if (m_nComboSet > MCOMBO_UNARMED_1 && m_nComboSet <= MCOMBO_UNARMED_4)
        nCurrentComboFlags &= pPed->m_nExtraMeleeComboFlags;

    if (nChosenMove < 0)
    {
        if (m_pAnim && m_nCurrentMove != MATTACK_GROUND && m_nCurrentMove != MATTACK_MOVING)
        {
            pPed->SetMoveState(PEDMOVE_STILL);
            int16 nMaxMove = 0;
            if (nCurrentComboFlags & MCOMBO_FLAG_ATTACK_3)
                nMaxMove = MATTACK_3;
            else if (nCurrentComboFlags & MCOMBO_FLAG_ATTACK_2)
                nMaxMove = MATTACK_2;
            if (FindTargetOnGround(pPed))
                nChosenMove = -1;
            else if (m_nNextCommand == m_nLastCommand || m_nChainCounter > CHAIN_COUNT_LIMIT)
            {
                nChosenMove = m_nCurrentMove + 1;
                if (nChosenMove > nMaxMove)
                    nChosenMove = -1;
            }
            else
            {
                m_nChainCounter++;
                int nSumStuff = m_nNextCommand - m_nLastCommand + m_nCurrentMove;
                if (nSumStuff & 1)
                    nChosenMove = MATTACK_1;
                else if (nSumStuff & 2)
                    nChosenMove = MATTACK_2;
                else
                    nChosenMove = MATTACK_3;
                if (nChosenMove > nMaxMove)
                    nChosenMove = MATTACK_1;
            }
        }
        else
        {
            if (pPed->GetMoveState() > PEDMOVE_WALK)
            {
                if (!(nCurrentComboFlags & MCOMBO_FLAG_MOVING_ATTACK))
                    m_nComboSet = MCOMBO_UNARMED_1;
                nChosenMove = MATTACK_MOVING;
            }
            else if (FindTargetOnGround(pPed))
            {
                if (m_pAnim && m_nNextCommand != m_nLastCommand)
                    nChosenMove = -1;
                else
                {
                    if (nCurrentComboFlags & MCOMBO_FLAG_GROUND_ATTACK)
                    {
                        if (m_pTargetEntity && m_pTargetEntity->GetIsTypePed() && ((CPed*)m_pTargetEntity)->m_nPedFlags.bIsDucking)
                            m_nComboSet = MCOMBO_UNARMED_1;
                        nChosenMove = MATTACK_GROUND;
                    }
                    else
                    {
                        m_nComboSet = MCOMBO_UNARMED_1;
                        nChosenMove = MATTACK_GROUND;
                    }
                }
                bLookForTarget = false;
            }
            else
            {
                nChosenMove = MATTACK_1;
                m_nChainCounter = 0;
            }
        }
    }

    static const float PLAYER_MELEE_SNAP_DISTANCE = 2.0f;
    if (bLookForTarget)
    {
        float fBestHeading = -1000.0f, fHeading;
        float fBestHeadingDiff = 1000.0f, fHeadingDiff;
        CEntity** ppClosePeds = pPed->GetPedIntelligence()->GetNearbyPeds();
        for (int32 i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
        {
            if (ppClosePeds[i] && ((CPed*)ppClosePeds[i])->IsAlive() &&
                (ppClosePeds[i]->GetPosition() - pPed->GetPosition()).MagnitudeSqr() < PLAYER_MELEE_SNAP_DISTANCE * PLAYER_MELEE_SNAP_DISTANCE)
            {
                fHeading = CMaths::ATan2(-(ppClosePeds[i]->GetPosition() - pPed->GetPosition()).x, (ppClosePeds[i]->GetPosition() - pPed->GetPosition()).y);
                fHeadingDiff = fHeading - pPed->GetCurrentHeading();
                if (fHeadingDiff > PI)
                    fHeadingDiff -= TWOPI;
                else if (fHeadingDiff < -PI)
                    fHeadingDiff += TWOPI;
                if (CMaths::Abs(fHeadingDiff) < fBestHeadingDiff)
                {
                    fBestHeadingDiff = CMaths::Abs(fHeadingDiff);
                    fBestHeading = fHeading;
                }
            }
        }
        if (fBestHeading > -10.0f)
            pPed->m_fDesiredHeading = fBestHeading;
    }
    return nChosenMove;
}

bool CTaskSimpleFight::FindTargetOnGround(CPed* pPed)
{
    CVector vecTorsoPos(0.0f, 0.0f, 0.0f);
    float fGroundRangeFwd = m_aHitOffset[MHIT_LEVEL_GROUND].y + m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].aRadius[MATTACK_GROUND];
    float fGroundRangeSide = fGroundRangeFwd + FIGHT_GROUND_TARGET_SIDE_MARGIN;
    fGroundRangeFwd += FIGHT_GROUND_TARGET_FWD_MARGIN;

    if (m_pTargetEntity)
    {
        if (m_pTargetEntity->GetIsTypePed())
        {
            ((CPed*)m_pTargetEntity)->GetBonePosition((rw::V3d&)vecTorsoPos, BONETAG_SPINE1, false);

            bool bPedOnGround = false;
            if (!((CPed*)m_pTargetEntity)->IsAlive() || vecTorsoPos.z < pPed->GetPosition().z - FIGHT_GROUND_TARGET_TORSO_DROP)
                bPedOnGround = true;
            else if (((CPed*)m_pTargetEntity)->m_nPedFlags.bIsDucking)
            {
                fGroundRangeFwd -= FIGHT_GROUND_TARGET_FWD_MARGIN;
                bPedOnGround = true;
            }

            if (bPedOnGround)
            {
                CTask* pTaskSimplest = ((CPed*)m_pTargetEntity)->GetPedIntelligence()->GetTaskActiveSimplest();
                if (pTaskSimplest && pTaskSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL && ((CTaskSimpleFall*)pTaskSimplest)->GetAnim() &&
                    ((CTaskSimpleFall*)pTaskSimplest)->GetAnim()->GetCurrentTime() < ((CTaskSimpleFall*)pTaskSimplest)->GetAnim()->GetTotalTime())
                    return false;

                if (CMaths::Abs(DotProduct(m_pTargetEntity->GetPosition() - pPed->GetPosition(), m_pTargetEntity->GetMatrix().GetForward())) < fGroundRangeFwd &&
                    CMaths::Abs(DotProduct(m_pTargetEntity->GetPosition() - pPed->GetPosition(), m_pTargetEntity->GetMatrix().GetRight())) < fGroundRangeSide)
                    return true;
            }
        }
        else if (m_pTargetEntity == pPed->m_pGroundPhysical)
            return true;
    }

    if (m_pTargetEntity == NULL)
    {
        float fHeading = 0.0f;
        float fHeadingDiff = 0.0f;
        CVector vecDelta;
        CPed* pTestPed;
        CPed* pStoredPed = NULL;
        float fStoredHeading = 0.0f;
        float fStoredHeadingDiff = PI;
        CEntity** ppClosePeds = pPed->GetPedIntelligence()->GetNearbyPeds();
        for (int32 i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
        {
            pTestPed = (CPed*)ppClosePeds[i];
            if (pTestPed == NULL)
                continue;

            pTestPed->GetBonePosition((rw::V3d&)vecTorsoPos, BONETAG_SPINE1, false);
            if (pTestPed->GetPedState() == PED_DEAD || vecTorsoPos.z < pPed->GetPosition().z - FIGHT_GROUND_TARGET_TORSO_DROP)
            {
                vecDelta = pTestPed->GetPosition() - pPed->GetPosition();
                if (CMaths::Abs(DotProduct(vecDelta, pTestPed->m_pMat->GetForward())) < fGroundRangeFwd &&
                    CMaths::Abs(DotProduct(vecDelta, pTestPed->m_pMat->GetRight())) < fGroundRangeSide)
                {
                    fHeading = CMaths::ATan2(-vecDelta.x, vecDelta.y);
                    fHeadingDiff = fHeading - pPed->GetCurrentHeading();
                    if (fHeadingDiff < -PI)
                        fHeadingDiff += TWOPI;
                    else if (fHeadingDiff > PI)
                        fHeadingDiff -= TWOPI;
                    if (fHeadingDiff < 0.0f)
                        fHeadingDiff *= -1.0f;

                    if (fHeadingDiff < PI / 3.0f)
                    {
                        if (pStoredPed == NULL || (pStoredPed->m_nHealth <= 0.0f && pTestPed->m_nHealth > 0.0) || fHeadingDiff < fStoredHeadingDiff)
                        {
                            pStoredPed = pTestPed;
                            fStoredHeading = fHeading;
                            fStoredHeadingDiff = fHeadingDiff;
                        }
                    }
                }
            }
        }

        if (pStoredPed)
        {
            pPed->SetDesiredHeading(fStoredHeading);
            return true;
        }
        if (pPed->m_pGroundPhysical && pPed->m_pGroundPhysical->GetIsTypeVehicle() && ((CVehicle*)pPed->m_pGroundPhysical)->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            return true;
    }
    return false;
}

void CTaskSimpleFight::FinishMeleeAnimCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleFight* pFightTask = (CTaskSimpleFight*)pData;
    if (pFightTask->m_pAnim == pAnim)
        pFightTask->m_pAnim = NULL;
    else if (pFightTask->m_pIdleAnim == pAnim)
        pFightTask->m_pIdleAnim = NULL;
    if (pAnim->GetAnimId() == ANIM_STD_FIGHT_2IDLE)
        pFightTask->m_bIsFinished = true;
    if (pFightTask->m_pIdleAnim == NULL && (pFightTask->m_nLastCommand == MCOMMAND_END_RUNAWAY || pFightTask->m_nLastCommand == MCOMMAND_END_SPRINTAWAY ||
                                            pFightTask->m_nLastCommand == MCOMMAND_END_QUICK || pFightTask->m_nLastCommand == MCOMMAND_END_SLOW))
        pFightTask->m_bIsFinished = true;
}

eMeleeCombo CTaskSimpleFight::GetComboType(char* pComboName)
{
    if (!strcmp(pComboName, "UNARMED"))
        return MCOMBO_UNARMED_1;
    if (!strcmp(pComboName, "BBALLBAT"))
        return MCOMBO_BBALLBAT;
    if (!strcmp(pComboName, "KNIFE"))
        return MCOMBO_KNIFE;
    if (!strcmp(pComboName, "GOLFCLUB"))
        return MCOMBO_GOLFCLUB;
    if (!strcmp(pComboName, "SWORD"))
        return MCOMBO_SWORD;
    if (!strcmp(pComboName, "CHAINSAW"))
        return MCOMBO_CHAINSAW;
    if (!strcmp(pComboName, "DILDO"))
        return MCOMBO_DILDO;
    if (!strcmp(pComboName, "FLOWERS"))
        return MCOMBO_FLOWERS;
    return MCOMBO_UNARMED_1;
}

CTaskSimpleUseGun::CTaskSimpleUseGun(CEntity* pTargetEntity, CVector vecTarget, int8 nCommand, int16 nBurstLength, bool bAimImmediate) : CTaskSimple()
{
    m_bIsFinished = false;
    m_bIsInControl = true;
    m_bMoveControl = false;
    m_bFiredGun = false;
    m_nFireGunThisFrame = 0;
    m_bSkipAim = false;
    m_bBlockedLOS = false;
    m_nNextCommand = nCommand;
    m_nLastCommand = -1;
    m_vecMoveCommand = CVector2D(0.0f, 0.0f);
    m_bLHandNext = false;
    m_pTargetEntity = pTargetEntity;
    if (m_pTargetEntity)
        REGISTER_REFERENCE(m_pTargetEntity, &m_pTargetEntity);
    m_vecCoords = vecTarget;
    m_pAnim = NULL;
    m_pWeaponInfo = NULL;
    m_nBurstLength = nBurstLength;
    m_nBurstShots = 0;
    m_nCountDownFrames = USE_GUN_NO_COUNTDOWN;
    m_armIkInUse = false;
    m_lookIkInUse = false;
    m_bAimImmediate = bAimImmediate;
}

CTaskSimpleUseGun::~CTaskSimpleUseGun()
{
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

void CTaskSimpleUseGun::Reset(CPed* pPed, CEntity* pTargetEntity, CVector vecTarget, int8 nCommand, int16 nBurstLength)
{
    m_vecCoords = vecTarget;
    m_nBurstLength = nBurstLength;
    m_nBurstShots = 0;
    m_nCountDownFrames = USE_GUN_NO_COUNTDOWN;
    m_bBlockedLOS = false;
    AbortIK(pPed);
    m_armIkInUse = false;
    m_lookIkInUse = false;
    if (pTargetEntity != m_pTargetEntity)
    {
        if (m_pTargetEntity)
            m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
        m_pTargetEntity = pTargetEntity;
        if (m_pTargetEntity)
            REGISTER_REFERENCE(m_pTargetEntity, &m_pTargetEntity);
    }
}

void CTaskSimpleUseGun::AbortIK(CPed* pPed)
{
    if (m_armIkInUse)
    {
        if (g_ikChainMan.IsArmPointing(USE_GUN_RIGHT_ARM, pPed))
            g_ikChainMan.AbortPointArm(USE_GUN_RIGHT_ARM, pPed, 250);
        if (g_ikChainMan.IsArmPointing(USE_GUN_LEFT_ARM, pPed))
            g_ikChainMan.AbortPointArm(USE_GUN_LEFT_ARM, pPed, 250);
        m_armIkInUse = false;
    }
    if (m_lookIkInUse)
    {
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed);
        m_lookIkInUse = false;
    }
    pPed->m_ik.ClearFlag(PEDIK_EVERYTHING_USED);
}

bool CTaskSimpleUseGun::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        RemoveStanceAnims(pPed, -4.0f);
        if (iPriority == ABORT_PRIORITY_IMMEDIATE)
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
        if (m_pAnim)
        {
            if (iPriority == ABORT_PRIORITY_IMMEDIATE)
                m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        AbortIK(pPed);
        if (pPed->GetPlayerData())
            pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
        return true;
    }
    m_nNextCommand = GCOMMAND_END_LEISURE;
    return false;
}

bool CTaskSimpleUseGun::ProcessPed(CPed* pPed)
{
    if (m_lookIkInUse)
    {
        if (!g_ikChainMan.IsLooking(pPed))
            m_lookIkInUse = false;
    }
    if (m_armIkInUse)
    {
        if (!g_ikChainMan.IsArmPointing(USE_GUN_RIGHT_ARM, pPed))
            m_armIkInUse = false;
    }

    m_nFireGunThisFrame = 0;

    if (m_pWeaponInfo == NULL)
    {
        if (pPed->GetPlayerData() && pPed->GetPlayerData()->m_nChosenWeapon != pPed->m_nCurrentWeapon)
            return false;
        m_pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
        if (m_pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE || m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_THROW))
        {
            m_bIsFinished = true;
            m_pWeaponInfo = NULL;
            AbortIK(pPed);
            if (pPed->GetPlayerData())
                pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
            return true;
        }
        m_vecMoveCommand = CVector2D(0.0f, 0.0f);
    }
    else if (m_pWeaponInfo != CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill()))
        MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);

    if (!m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_FIRSTPERSON) || !pPed->GetPlayerData())
        pPed->m_nPedFlags.bTestForBlockedPositions = true;

    if (m_bIsFinished)
    {
        RemoveStanceAnims(pPed, -4.0f);
        AbortIK(pPed);
        if (pPed->GetPlayerData())
            pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
        return true;
    }

    if (pPed->GetPlayerData() && pPed->GetPlayerData()->m_fAttackButtonCounter > 0.0)
        pPed->GetPlayerData()->m_fAttackButtonCounter *= CMaths::Pow(WEAPON_RE_AIM_RATE, CTimer::GetTimeStep());

    if (m_bIsInControl)
    {
        m_nCountDownFrames = USE_GUN_NO_COUNTDOWN;
    }
    else
    {
        m_bFiredGun = false;
        m_vecMoveCommand = CVector2D(0.0f, 0.0f);
        if (m_nCountDownFrames-- == 0)
        {
            m_bIsFinished = true;
            RemoveStanceAnims(pPed, -4.0f);
            AbortIK(pPed);
            if (pPed->GetPlayerData())
                pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
            return true;
        }
        return false;
    }

    // the flag starts false, is set on the blocked path and cleared for a pistol whip
    bool bPositionBlocked = false;

    if ((pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bDuckRightArmBlocked) ||
        (!pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bRightArmBlocked && !m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM)))
    {
        bPositionBlocked = true;
        if (m_nLastCommand == GCOMMAND_PISTOLWHIP || (m_nNextCommand == GCOMMAND_PISTOLWHIP && m_pAnim == NULL))
            bPositionBlocked = false;
    }
    else if (m_nNextCommand == GCOMMAND_PISTOLWHIP && m_nLastCommand <= GCOMMAND_FIREBURST)
    {
        if (m_pAnim)
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
        AbortIK(pPed);
    }

    if (bPositionBlocked == true && (m_pAnim != NULL || (m_nNextCommand >= GCOMMAND_AIM && m_nNextCommand <= GCOMMAND_FIREBURST)))
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        }
        AbortIK(pPed);
        m_bBlockedLOS = true;
        if (m_nLastCommand == GCOMMAND_FIREBURST)
            m_nLastCommand = GCOMMAND_AIM;
    }
    else if (m_pAnim == NULL)
    {
        StartAnim(pPed);
        if (m_pAnim == NULL)
            AbortIK(pPed);
    }
    else
    {
        if (m_nLastCommand == GCOMMAND_RELOAD)
        {
            if (m_pAnim->GetAnimId() != ANIM_WEAPON_RELOAD && m_pAnim->GetAnimId() != ANIM_WEAPON_RELOAD_CROUCH && m_pAnim->GetBlendDelta() >= 0.0f)
                m_pAnim->SetBlendDelta(-4.0f);
        }
        else if (m_nLastCommand == GCOMMAND_PISTOLWHIP)
        {
            tMeleeComboSet& currentCombo = CTaskSimpleFight::m_aComboData[MCOMBO_PISTOL_WHIP - MCOMBO_UNARMED_1];
            int32 nAttack = pPed->m_nPedFlags.bIsDucking;

            if (m_pAnim->GetBlendAmount() > ATTACK_ANIM_BLENDED_IN && m_pAnim->GetBlendDelta() >= 0.0f && m_pAnim->GetCurrentTime() > currentCombo.aFireTime[nAttack] &&
                m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < currentCombo.aFireTime[nAttack])
            {
                CVector vec = pPed->GetMatrix() * CTaskSimpleFight::m_aHitOffset[currentCombo.aHitLevel[nAttack]];

                CTaskSimpleFight tempFightTask(m_pTargetEntity, MCOMMAND_ATTACK_1, USE_GUN_WHIP_IDLE_PERIOD);
                tempFightTask.m_nComboSet = MCOMBO_PISTOL_WHIP;
                tempFightTask.m_nCurrentMove = nAttack;
                tempFightTask.m_nLastCommand = MCOMMAND_ATTACK_1;
                tempFightTask.m_pAnim = m_pAnim;
                tempFightTask.FightStrike(pPed, vec);

                tempFightTask.m_pAnim = NULL;
            }

            CVector vecDir;
            if (m_pTargetEntity)
            {
                vecDir = m_pTargetEntity->GetPosition() - pPed->GetPosition();
                pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
            }
        }
        else if (m_nLastCommand > GCOMMAND_NONE && m_nLastCommand < GCOMMAND_RELOAD && m_pAnim->GetBlendDelta() >= 0.0f)
        {
            float fLoopStart = m_pWeaponInfo->GetAnimLoopStart(pPed->m_nPedFlags.bIsDucking);
            float fLoopEnd = m_pWeaponInfo->GetAnimLoopEnd(pPed->m_nPedFlags.bIsDucking);
            float fLoopFire = m_pWeaponInfo->GetAnimFireTime(pPed->m_nPedFlags.bIsDucking);
            float fLoopFire2 = fLoopFire + 0.5f * (fLoopEnd - fLoopStart);

            if (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST)
            {
                if (m_pAnim->GetBlendAmount() < USE_GUN_FIRE_ANIM_BLENDED_IN || pPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING)
                {
                    if (m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() >= fLoopStart && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < fLoopStart)
                    {
                        m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                        m_pAnim->SetCurrentTime(fLoopStart);
                    }
                }
                else if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() == fLoopStart)
                    m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            }

            if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CONTINUOUSFIRE))
            {
                if ((m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST) && m_pAnim->GetCurrentTime() > fLoopStart && m_pAnim->GetCurrentTime() < fLoopEnd &&
                    m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
                {
                    if (!m_bFiredGun || (m_nLastCommand == GCOMMAND_FIREBURST && m_nBurstShots > 0) || m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST)
                    {
                        m_nFireGunThisFrame |= 1;
                        m_bFiredGun = true;

                        if (m_nNextCommand > m_nLastCommand)
                            m_nLastCommand = m_nNextCommand;

                        m_nNextCommand = GCOMMAND_NONE;

                        if (m_nLastCommand == GCOMMAND_FIREBURST && m_nBurstShots > 0)
                            m_nBurstShots -= 1;
                        else
                            m_nBurstShots = 0;
                    }
                    else
                    {
                        m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                        m_pAnim->SetBlendDelta(-4.0f);
                    }
                }
            }
            else
            {
                if (m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() > fLoopFire && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= fLoopFire &&
                    (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST))
                {
                    m_nFireGunThisFrame |= 1;
                    m_bFiredGun = true;
                    if (m_nBurstShots > 0)
                        m_nBurstShots -= 1;
                }

                if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) &&
                    m_pAnim->GetCurrentTime() > fLoopFire2 && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= fLoopFire2 &&
                    (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST))
                {
                    m_nFireGunThisFrame |= 2;
                    m_bFiredGun = true;
                    if (m_nBurstShots > 0)
                        m_nBurstShots -= 1;
                }
            }

            if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && (m_nLastCommand != GCOMMAND_AIM || m_nNextCommand > GCOMMAND_AIM) &&
                (m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime() || m_pAnim->GetBlendDelta() >= 0.0f))
            {
                if (m_nLastCommand > GCOMMAND_RELOAD || m_nNextCommand > GCOMMAND_RELOAD)
                {
                    if (!m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_PLAYS_ANIM_OUT))
                        m_pAnim->SetBlendDelta(-4.0f);
                    else
                    {
                        m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                        if (m_pAnim->GetCurrentTime() <= fLoopStart)
                            m_pAnim->SetCurrentTime(fLoopEnd);
                    }
                }
                else if (m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f && pPed->GetWeapon()->GetWeaponState() != WEAPONSTATE_RELOADING)
                    m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);

                if (m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST)
                {
                    m_nLastCommand = m_nNextCommand;
                    m_nNextCommand = GCOMMAND_NONE;
                    if (m_nLastCommand == GCOMMAND_FIREBURST)
                        m_nBurstShots = m_nBurstLength;
                }
                else if (m_nLastCommand == GCOMMAND_AIM && m_nNextCommand != GCOMMAND_AIM)
                    m_nLastCommand = GCOMMAND_NONE;
            }
            else if (m_nLastCommand == GCOMMAND_AIM && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) &&
                     ((m_pAnim->GetCurrentTime() >= fLoopStart && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < fLoopStart) ||
                      m_pAnim->GetCurrentTime() + m_pAnim->GetTimeStep() >= fLoopStart))
            {
                m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                m_pAnim->SetCurrentTime(fLoopStart);
            }

            if (m_pAnim->GetCurrentTime() > fLoopEnd && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= fLoopEnd)
            {
                if (m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST ||
                    (m_nLastCommand == GCOMMAND_FIREBURST && m_nBurstShots > 0 && m_nNextCommand != GCOMMAND_RELOAD))
                {
                    m_pAnim->SetCurrentTime(fLoopStart);
                    if (pPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING)
                        m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                    else
                        m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);

                    if (m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST)
                    {
                        if (m_nNextCommand > m_nLastCommand)
                            m_nLastCommand = m_nNextCommand;
                        if (m_nNextCommand == GCOMMAND_FIREBURST && m_nBurstShots == 0)
                            m_nBurstShots = m_nBurstLength;
                        m_nNextCommand = GCOMMAND_NONE;
                    }
                }
                else if (m_nNextCommand == GCOMMAND_AIM)
                {
                    m_pAnim->SetCurrentTime(fLoopStart);
                    m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                    m_nLastCommand = GCOMMAND_AIM;
                    m_nNextCommand = GCOMMAND_NONE;
                }
            }

            if (m_pAnim->GetCurrentTime() > m_pWeaponInfo->m_animBreakoutTime && m_nNextCommand == GCOMMAND_END_NOW)
            {
                m_bIsFinished = true;
                if (!m_pAnim->IsFlagSet(ABA_FLAG_USER3))
                    m_pAnim->SetBlendDelta(-4.0f);
                else
                    m_pAnim->SetBlendDelta(-1.0f);
            }
        }
        else if (m_nLastCommand == GCOMMAND_NONE && m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f)
            m_pAnim->SetBlendDelta(-4.0f);

        bool targetDead = false;
        m_bSkipAim = false;
        if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
        {
            CVector vecTempTarget, vecTempStart;
            if (m_pTargetEntity)
            {
                if (m_pTargetEntity->GetIsTypePed())
                {
                    ((CPed*)m_pTargetEntity)->GetBonePosition((rw::V3d&)vecTempTarget, BONETAG_SPINE1, false);
                    if (((CPed*)m_pTargetEntity)->m_nHealth <= 0.0f)
                        targetDead = true;
                }
                else
                    vecTempTarget = m_pTargetEntity->GetPosition();
            }
            else if (pPed->GetAim().nMode == CCam::MODE_AIMWEAPON)
                CCamera::Find3rdPersonCamTargetVector(pPed->GetAim(), ATTACK_CAM_TARGET_RANGE, pPed->GetPosition() + CVector(0.0f, 0.0f, ATTACK_GUN_HEIGHT), vecTempStart,
                                                      vecTempTarget);
            else
                vecTempTarget = m_vecCoords;

            if (vecTempTarget.x != 0.0f || vecTempTarget.y != 0.0f)
            {
                vecTempTarget -= pPed->GetPosition();
                vecTempTarget.Normalise();

                float fTargetHeading = CMaths::ATan2(-vecTempTarget.x, vecTempTarget.y);
                fTargetHeading -= pPed->GetCurrentHeading();
                if (fTargetHeading > PI)
                    fTargetHeading -= TWOPI;
                else if (fTargetHeading < -PI)
                    fTargetHeading += TWOPI;

                // too far round to the left or right (a dead target narrows the arc): don't aim
                if (fTargetHeading > PISTOL_AIM_LEFT_LIMIT - targetDead * PISTOL_AIM_DEAD_TARGET || fTargetHeading < PISTOL_AIM_RIGHT_LIMIT + targetDead * PISTOL_AIM_DEAD_TARGET)
                    m_bSkipAim = true;

                float dotProd = DotProduct(pPed->GetUp(), vecTempTarget);
                if (targetDead && dotProd < -USE_GUN_DEAD_TARGET_BELOW_DOT)
                    m_bSkipAim = true;
            }

            if (!pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bRightArmBlocked)
                m_bSkipAim = true;
        }

        if (m_nLastCommand != GCOMMAND_NONE && m_nLastCommand < GCOMMAND_RELOAD && !m_bSkipAim)
            AimGun(pPed);
        else
            AbortIK(pPed);
    }

    if (!m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) || pPed->m_nPedFlags.bIsDucking || m_bMoveControl)
        SetMoveAnim(pPed);

    if (m_nNextCommand < GCOMMAND_END_LEISURE && !(m_nNextCommand == GCOMMAND_RELOAD && (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST)))
        m_nNextCommand = GCOMMAND_NONE;

    m_bIsInControl = false;
    return false;
}

bool CTaskSimpleUseGun::ControlGun(CPed* pPed, CEntity* pTargetEntity, int8 nCommand)
{
    m_bIsInControl = true;
    if (pTargetEntity != m_pTargetEntity)
    {
        if (m_pTargetEntity)
            m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
        m_pTargetEntity = pTargetEntity;
        if (m_pTargetEntity)
            REGISTER_REFERENCE(m_pTargetEntity, &m_pTargetEntity);
        AbortIK(pPed);
        m_armIkInUse = false;
        m_lookIkInUse = false;
    }
    if (nCommand > m_nNextCommand)
        m_nNextCommand = nCommand;
    return true;
}

bool CTaskSimpleUseGun::PlayerPassiveControlGun()
{
    m_bIsInControl = true;
    if (m_nLastCommand < GCOMMAND_FIRE && m_nNextCommand < GCOMMAND_FIRE)
    {
        m_nNextCommand = GCOMMAND_END_LEISURE;
        return true;
    }
    return false;
}

bool CTaskSimpleUseGun::ControlGunMove(CVector2D* pMoveVec)
{
    // sa-mp repoints the time step operand to its own 250ms averaged time step times 3
    // a 30 fps frame's step every frame, so aiming walk works above ~105 fps as at 30 fps
    float maxAccel = USE_GUN_MOVE_MAX_ACCEL * TIMER_STEP_AT_30FPS * 3.0f;
    float diff = pMoveVec->y - m_vecMoveCommand.y;
    if (diff > maxAccel)
        m_vecMoveCommand.y += maxAccel;
    else if (diff < -maxAccel)
        m_vecMoveCommand.y -= maxAccel;
    else
        m_vecMoveCommand.y = pMoveVec->y;
    diff = pMoveVec->x - m_vecMoveCommand.x;
    if (diff > maxAccel)
        m_vecMoveCommand.x += maxAccel;
    else if (diff < -maxAccel)
        m_vecMoveCommand.x -= maxAccel;
    else
        m_vecMoveCommand.x = pMoveVec->x;
    m_bMoveControl = true;
    return true;
}

bool CTaskSimpleUseGun::SetPedPosition(CPed* pPed)
{
    if (m_pWeaponInfo == CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill()))
    {
        if (m_nFireGunThisFrame & 1)
        {
            // the twin uzis' and tec9s' continuous fire takes turns between the hands, a shot each, where all came from
            // the right one; the twin pistols' and sawnoffs' fire has its own left hand's shot
            bool bTwinContinuous =
                m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) && m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CONTINUOUSFIRE) && !pPed->m_nPedFlags.bLeftArmBlocked;
            int32 nAmmoInClip = pPed->GetWeapon()->m_nAmmoInClip;
            FireGun(pPed, bTwinContinuous && m_bLHandNext);
            if (bTwinContinuous && pPed->GetWeapon()->m_nAmmoInClip < nAmmoInClip)
                m_bLHandNext = !m_bLHandNext;
        }
        if (m_nFireGunThisFrame & 2)
            FireGun(pPed, true);
        m_nFireGunThisFrame = 0;
    }
    return false;
}

void CTaskSimpleUseGun::ClearAnim(CPed* pPed)
{
    if (m_pAnim && m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f)
        m_pAnim->SetBlendDelta(-8.0f);
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    m_pAnim = NULL;
    if (m_nLastCommand < GCOMMAND_END_LEISURE)
        m_nLastCommand = GCOMMAND_NONE;
    AbortIK(pPed);
}

bool CTaskSimpleUseGun::RequirePistolWhip(CPed* pPed, CEntity* pTargetEnt)
{
    CPed* pTestPed = NULL;
    CEntity** ppClosePeds = pPed->GetPedIntelligence()->GetNearbyPeds();
    int i = 0;
    if (pTargetEnt && pTargetEnt->GetIsTypePed())
    {
        // only the given target: one pass of the loop
        pTestPed = (CPed*)pTargetEnt;
        i = CEntityScanner::MAX_NUM_ENTITIES - 1;
    }

    CTaskSimpleUseGun* pTaskUseGun = pPed->GetPedIntelligence()->GetTaskUseGun();
    if (pTaskUseGun && pTaskUseGun->GetCurrentCommand() == GCOMMAND_PISTOLWHIP)
        return false;

    for (; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
    {
        if (pTestPed == NULL && ppClosePeds[i])
            pTestPed = (CPed*)ppClosePeds[i];
        if (pTestPed)
        {
            CVector vecHeadPos;
            pTestPed->GetBonePosition(vecHeadPos, BONETAG_HEAD, false);
            if (pTestPed->IsAlive() && vecHeadPos.z > pPed->GetPosition().z && vecHeadPos.z < pPed->GetPosition().z + USE_GUN_PISTOL_WHIP_MAX_HEAD_HEIGHT &&
                (!pTestPed->m_nPedFlags.bFallenDown || pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GET_UP))
            {
                // the target must be in front (fFwd) and within the whip's range and angle
                float fFwd = DotProduct(pTestPed->GetPosition() - pPed->GetPosition(), pPed->m_pMat->GetForward());
                if (fFwd > 0.0f && (pTestPed->GetPosition() - pPed->GetPosition()).Magnitude2D() < USE_GUN_REQ_PISTOL_WHIP_RANGE)
                {
                    float fRight = DotProduct(pTestPed->GetPosition() - pPed->GetPosition(), pPed->m_pMat->GetRight());
                    if (CMaths::Abs(fRight) / fFwd < USE_GUN_REQ_PISTOL_WHIP_ANGLE_TAN)
                        return true;
                }
            }
        }
        pTestPed = NULL;
    }
    return false;
}

void CTaskSimpleUseGun::StartAnim(CPed* pPed)
{
    CTaskSimpleDuck* pDuck = NULL;
    if (pPed->m_nPedFlags.bIsDucking)
        pDuck = pPed->GetPedIntelligence()->GetTaskDuck(true);

    if (m_pAnim)
    {
        if (m_nNextCommand == GCOMMAND_END_NOW && m_pAnim->GetBlendDelta() > -8.0f && m_pAnim->GetBlendAmount() > 0.0f && m_nLastCommand < GCOMMAND_RELOAD)
            m_pAnim->SetBlendDelta(-8.0f);
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }

    switch (m_nNextCommand)
    {
        case GCOMMAND_AIM:
        case GCOMMAND_FIRE:
        case GCOMMAND_FIREBURST:
            if (m_nNextCommand == GCOMMAND_AIM)
            {
                if (((m_vecMoveCommand.x != 0.0f || m_vecMoveCommand.y != 0.0f) && !m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_MOVEFIRE)) || (pDuck && pDuck->StopAimGun()))
                {
                    if (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST)
                        m_nLastCommand = GCOMMAND_AIM;
                    return;
                }
            }
            else
            {
                if (pDuck && pDuck->StopFireGun())
                    return;
            }
            if (m_nNextCommand == GCOMMAND_FIREBURST)
                m_nBurstShots = m_nBurstLength;
            if (pPed->m_nPedFlags.bIsDucking && m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CROUCHFIRE))
                m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_pWeaponInfo->GetAnimGroup(), ANIM_WEAPON_ATTACK_CROUCH, 8.0f);
            else
                m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_pWeaponInfo->GetAnimGroup(), ANIM_WEAPON_ATTACK, 8.0f);
            if (m_nLastCommand == GCOMMAND_RELOAD && m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_RELOAD2START))
            {
                m_pAnim->SetCurrentTime(m_pWeaponInfo->GetAnimLoopStart(pPed->m_nPedFlags.bIsDucking));
                m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            }
            m_pAnim->SetFinishCallback(FinishGunAnimCB, this);
            break;
        case GCOMMAND_RELOAD:
            if (pDuck && pDuck->StopFireGun())
                return;
            if (m_nLastCommand != GCOMMAND_RELOAD)
                m_nBurstShots = m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) ? 2 : 1;
            if (m_nBurstShots > 0)
            {
                if (pPed->m_nPedFlags.bIsDucking && m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CROUCHFIRE))
                    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_pWeaponInfo->GetAnimGroup(), ANIM_WEAPON_RELOAD_CROUCH, 8.0f);
                else
                    m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_pWeaponInfo->GetAnimGroup(), ANIM_WEAPON_RELOAD, 8.0f);
                m_pAnim->Start(0.0f);
                m_pAnim->SetFinishCallback(FinishGunAnimCB, this);
                m_nBurstShots--;
            }
            else
                m_nNextCommand = GCOMMAND_NONE;
            break;
        case GCOMMAND_PISTOLWHIP:
        {
            if (pDuck && pDuck->StopAimGun())
                return;
            tMeleeComboSet& currentCombo = CTaskSimpleFight::m_aComboData[MCOMBO_PISTOL_WHIP - MCOMBO_UNARMED_1];
            AnimationId animId = pPed->m_nPedFlags.bIsDucking ? ANIM_MELEE_ATTACK_2 : ANIM_MELEE_ATTACK_1;
            m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, currentCombo.nAnimGroup, animId, 8.0f);
            m_pAnim->SetFinishCallback(FinishGunAnimCB, this);
        }
        break;
        case GCOMMAND_NONE:
        case GCOMMAND_END_LEISURE:
            RemoveStanceAnims(pPed, 4.0f);
            m_bIsFinished = true;
            break;
        case GCOMMAND_END_NOW:
            RemoveStanceAnims(pPed, 8.0f);
            m_bIsFinished = true;
            break;
    }
    m_nLastCommand = m_nNextCommand;
    m_nNextCommand = GCOMMAND_NONE;
}

void CTaskSimpleUseGun::SetMoveAnim(CPed* pPed)
{
    float fMoveLength, fRealMoveLength;
    CAnimBlendAssociation* pAnimStance = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_WEAPON_STANCE);
    CAnimBlendAssociation* pAnimFwd = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_WEAPON_FWD);
    CAnimBlendAssociation* pAnimLeft = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_WEAPON_LEFT);
    CAnimBlendAssociation* pAnimBack = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_WEAPON_BACK);
    CAnimBlendAssociation* pAnimRight = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_WEAPON_RIGHT);

    if (pPed->m_nPedFlags.bIsDucking)
    {
        CTaskSimpleDuck* pDuck = pPed->GetPedIntelligence()->GetTaskDuck(true);
        if (pDuck && (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST || m_nLastCommand == GCOMMAND_RELOAD))
            pDuck->ForceStopMove();
        m_vecMoveCommand = CVector2D(0.0f, 0.0f);
        m_bMoveControl = false;
        return;
    }
    if (m_bMoveControl && (m_nLastCommand != GCOMMAND_FIRE || m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_MOVEFIRE)))
    {
        fMoveLength = CMaths::Abs(m_vecMoveCommand.x) + CMaths::Abs(m_vecMoveCommand.y);
        fRealMoveLength = m_vecMoveCommand.Magnitude();
    }
    else
    {
        fMoveLength = 0.0f;
        fRealMoveLength = 0.0f;
    }

    float fBlendAmountForMovement = 1.0f;
    if (fMoveLength < USE_GUN_MIN_MOVE)
    {
        if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        {
            pPed->SetMoveState(PEDMOVE_STILL);
            pAnimStance = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 8.0f);
        }
        else
            pAnimStance = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_STANCE, 8.0f);

        if (pAnimFwd)
            pAnimFwd->ClearFlag(ABA_FLAG_ISPLAYING);
        if (pAnimLeft)
            pAnimLeft->ClearFlag(ABA_FLAG_ISPLAYING);
        if (pAnimBack)
            pAnimBack->ClearFlag(ABA_FLAG_ISPLAYING);
        if (pAnimRight)
            pAnimRight->ClearFlag(ABA_FLAG_ISPLAYING);

        if (pAnimStance && pAnimStance->GetBlendAmount() > USE_GUN_STANCE_BLENDED_IN)
        {
            if (pAnimFwd)
                pAnimFwd->SetCurrentTime(0.0f);
            if (pAnimLeft)
                pAnimLeft->SetCurrentTime(0.0f);
            if (pAnimBack)
                pAnimBack->SetCurrentTime(0.0f);
            if (pAnimRight)
                pAnimRight->SetCurrentTime(0.0f);
        }
        // keeps the move below USE_GUN_MIN_MOVE between frames: above ~105 fps a frame's slew never gets
        // past it from zero and the ped can't walk while aiming, sa-mp's frame limiter hid this
        m_bMoveControl = false;
        return;
    }
    else if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
    {
        // pAnimFwd holds whichever move anim is blended in
        if (m_vecMoveCommand.x > USE_GUN_SIDE_MOVE)
            pAnimFwd = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_RIGHT, 8.0f);
        else if (m_vecMoveCommand.x < -USE_GUN_SIDE_MOVE)
            pAnimFwd = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_LEFT, 8.0f);
        else if (m_vecMoveCommand.y > 0.0f)
            pAnimFwd = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_BACK, 8.0f);
        else
            pAnimFwd = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_FWD, 8.0f);
        pAnimFwd->SetFlag(ABA_FLAG_ISPLAYING);
        pPed->SetMoveState(PEDMOVE_NONE);
        return;
    }
    if (pAnimStance)
    {
        if (pAnimStance->GetBlendDelta() >= 0.0f)
        {
            pAnimStance->SetBlendDelta(0.0f);
            pAnimStance->SetBlendAmount(MAX(0.0f, pAnimStance->GetBlendAmount() + -8.0f * CTimer::GetTimeStep() / 50.0f));
        }
        fBlendAmountForMovement = 1.0f - CLAMP(pAnimStance->GetBlendAmount() + pAnimStance->GetBlendDelta() * CTimer::GetTimeStep() / 50.0f, 0.0f, 1.0f);
    }

    float fBlendX = fBlendAmountForMovement * m_vecMoveCommand.x / fMoveLength;
    float fBlendY = fBlendAmountForMovement * m_vecMoveCommand.y / fMoveLength;

    if (fBlendX > 0.0f)
    {
        if (pAnimLeft)
        {
            pAnimLeft->SetBlendAmount(0.0f);
            pAnimLeft->SetBlendDelta(0.0f);
        }
        if (pAnimRight == NULL)
            pAnimRight = CAnimManager::AddAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_RIGHT);
        pAnimRight->SetBlendAmount(fBlendX);
        pAnimRight->SetBlendDelta(0.0f);
        pAnimRight->SetSpeed(m_pWeaponInfo->GetMoveSpeed() * fRealMoveLength);
        pAnimRight->SetFlag(ABA_FLAG_ISPLAYING);
    }
    else if (fBlendX < 0.0f)
    {
        if (pAnimRight)
        {
            pAnimRight->SetBlendAmount(0.0f);
            pAnimRight->SetBlendDelta(0.0f);
        }
        if (pAnimLeft == NULL)
            pAnimLeft = CAnimManager::AddAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_LEFT);
        pAnimLeft->SetBlendAmount(-fBlendX);
        pAnimLeft->SetBlendDelta(0.0f);
        pAnimLeft->SetSpeed(m_pWeaponInfo->GetMoveSpeed() * fRealMoveLength);
        pAnimLeft->SetFlag(ABA_FLAG_ISPLAYING);
    }

    if (fBlendY < 0.0f)
    {
        if (pAnimBack)
        {
            pAnimBack->SetBlendAmount(0.0f);
            pAnimBack->SetBlendDelta(0.0f);
        }
        if (pAnimFwd == NULL)
            pAnimFwd = CAnimManager::AddAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_FWD);
        pAnimFwd->SetBlendAmount(-fBlendY);
        pAnimFwd->SetBlendDelta(0.0f);
        pAnimFwd->SetSpeed(m_pWeaponInfo->GetMoveSpeed() * fRealMoveLength);
        pAnimFwd->SetFlag(ABA_FLAG_ISPLAYING);
    }
    else if (fBlendY > 0.0f)
    {
        if (pAnimFwd)
        {
            pAnimFwd->SetBlendAmount(0.0f);
            pAnimFwd->SetBlendDelta(0.0f);
        }
        if (pAnimBack == NULL)
            pAnimBack = CAnimManager::AddAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_BACK);
        pAnimBack->SetBlendAmount(fBlendY);
        pAnimBack->SetBlendDelta(0.0f);
        pAnimBack->SetSpeed(m_pWeaponInfo->GetMoveSpeed() * fRealMoveLength);
        pAnimBack->SetFlag(ABA_FLAG_ISPLAYING);
    }

    if (m_nLastCommand == GCOMMAND_AIM && m_pAnim && m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f && !m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_MOVEAIM))
        m_pAnim->SetBlendDelta(-4.0f);
    m_bMoveControl = false;
}

void CTaskSimpleUseGun::RemoveStanceAnims(CPed* pPed, float fBlendDelta)
{
    if (m_pAnim && !m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime())
    {
        if (m_pWeaponInfo && m_pWeaponInfo->m_animLoopStart == m_pAnim->GetCurrentTime())
            m_pAnim->SetCurrentTime(m_pWeaponInfo->m_animLoopEnd);
        m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
    }

    CAnimBlendAssociation* pAnim;
    bool bFoundAnim = false;

    if ((pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_WEAPON_STANCE)))
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    if ((pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_WEAPON_FWD)))
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    if ((pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_WEAPON_LEFT)))
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    if ((pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_WEAPON_BACK)))
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    if ((pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_WEAPON_RIGHT)))
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    pPed->SetMoveState(PEDMOVE_STILL);
    pPed->m_eMoveStateAnim = PEDMOVE_STILL;

    if (bFoundAnim)
    {
        CPad* pPad;
        if ((pPad = ((CPlayerPed*)pPed)->GetPadFromPlayer()) &&
            (pPad->GetPedWalkUpDown() > USE_GUN_PAD_WALK_THRESHOLD || pPad->GetPedWalkUpDown() < -USE_GUN_PAD_WALK_THRESHOLD ||
             pPad->GetPedWalkLeftRight() > USE_GUN_PAD_WALK_THRESHOLD || pPad->GetPedWalkLeftRight() < -USE_GUN_PAD_WALK_THRESHOLD))
        {
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_WALK, 8.0f)->SetFlag(ABA_FLAG_ISPLAYING);
            pPed->SetMoveState(PEDMOVE_WALK);
            pPed->m_eMoveStateAnim = PEDMOVE_WALK;
            if (pPed->GetPlayerData())
                pPed->GetPlayerData()->m_moveBlendRatio = 1.0f;
        }
        else
        {
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 8.0f)->SetFlag(ABA_FLAG_ISPLAYING);
            if (m_nNextCommand == GCOMMAND_END_LEISURE && pPed->m_motionAnimGroup != ANIM_PLAYER_ROCKET_PED && pPed->m_motionAnimGroup != ANIM_PLAYER_FAT_ROCKET_PED &&
                pPed->m_motionAnimGroup != ANIM_PLAYER_MUSCLE_ROCKET_PED)
                CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_2IDLE, 8.0f);
        }
    }
}

void CTaskSimpleUseGun::FireGun(CPed* pPed, bool bLHand)
{
    CVector vecShotPos(0.0f, 0.0f, 0.0f);
    CVector vecBarrelPos = m_pWeaponInfo->GetWeaponFireOffset();
    if (!pPed->m_nPedFlags.bCalledPreRender)
    {
        vecShotPos = pPed->GetPosition();
        vecShotPos.z += ATTACK_GUN_HEIGHT;
        vecBarrelPos = vecShotPos;
        if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
            pPed->m_ik.SetFlag(PEDIK_GUN_REACHED_TARGET);
    }
    else if (bLHand)
    {
        pPed->GetBonePosition(vecShotPos, BONETAG_L_HAND, false);
        vecShotPos.z += vecBarrelPos.z + FIRE_GUN_TWEAK_SHOTPOS_Z;
        pPed->GetTransformedBonePosition(vecBarrelPos, BONETAG_L_HAND, false);

        if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
        {
            if (g_ikChainMan.IsFacingTarget(pPed, 2))
                pPed->m_ik.SetFlag(PEDIK_GUN_REACHED_TARGET);
            else
                pPed->m_ik.ClearFlag(PEDIK_GUN_REACHED_TARGET);
        }
    }
    else
    {
        pPed->GetBonePosition(vecShotPos, BONETAG_R_HAND, false);
        vecShotPos.z += vecBarrelPos.z + FIRE_GUN_TWEAK_SHOTPOS_Z;
        pPed->GetTransformedBonePosition(vecBarrelPos, BONETAG_R_HAND, false);

        if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
        {
            if (g_ikChainMan.IsFacingTarget(pPed, 1))
                pPed->m_ik.SetFlag(PEDIK_GUN_REACHED_TARGET);
            else
                pPed->m_ik.ClearFlag(PEDIK_GUN_REACHED_TARGET);
        }
    }

    // sa-mp's shot from the hand that fires
    SetLocalShotHand(bLHand);
    bool bFired;
    if (m_vecCoords.x != 0.0f && m_vecCoords.y != 0.0f)
        bFired = pPed->GetWeapon()->Fire(pPed, &vecShotPos, &vecBarrelPos, m_pTargetEntity, &m_vecCoords, NULL);
    else
        bFired = pPed->GetWeapon()->Fire(pPed, &vecShotPos, &vecBarrelPos, m_pTargetEntity, NULL, NULL);
    SetLocalShotHand(false);

    // silentpatch: the last bullet leaves the weapon reloading, so check whether it fired
    if (!bFired)
        return;
    static uint16 nDuration = 250;
    pPed->DoGunFlash(nDuration, bLHand);
}

void CTaskSimpleUseGun::AimGun(CPed* pPed)
{
    float armIKAimRate = ARM_IK_AIM_RATE;
    int32 armIKBlendTime = ARM_IK_AIM_BLEND_TIME;
    if (m_bAimImmediate)
    {
        armIKAimRate = 1.0f;
        armIKBlendTime = 0;
        m_bAimImmediate = false;
    }
    if (pPed->m_nPedFlags.bIsDucking || !m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
    {
        if (!pPed->m_ik.IsFlagSet(PEDIK_EVERYTHING_USED))
            AbortIK(pPed);
        pPed->m_ik.ClearFlag(PEDIK_USE_ARM);
        pPed->m_ik.SetFlag(PEDIK_EVERYTHING_USED);
    }
    else
    {
        pPed->m_ik.SetFlag(PEDIK_USE_ARM);
        pPed->m_ik.ClearFlag(PEDIK_EVERYTHING_USED);
    }
    if (m_pTargetEntity)
    {
        CVector posn;
        if (m_pTargetEntity->GetIsTypePed())
        {
            if (pPed->GetPlayerData())
            {
                posn = pPed->GetPlayerData()->m_vecTargetBoneOffset;
                ((CPed*)m_pTargetEntity)->GetTransformedBonePosition((rw::V3d&)posn, pPed->GetPlayerData()->m_nTargetBone, false);
            }
            else
                ((CPed*)m_pTargetEntity)->GetBonePosition((rw::V3d&)posn, BONETAG_SPINE1, false);
        }
        else
            posn = m_pTargetEntity->GetPosition();
        if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
        {
            if (!m_armIkInUse || !m_lookIkInUse)
            {
                int32 offsetBoneTag = -1;
                if (m_pTargetEntity->GetIsTypePed())
                    offsetBoneTag = pPed->GetPlayerData()->m_nTargetBone;
                if (!m_lookIkInUse && m_pAnim->GetBlendAmount() > USE_GUN_IK_ANIM_BLENDED_IN)
                {
                    g_ikChainMan.LookAt("TaskUseGun", pPed, m_pTargetEntity, USE_GUN_LOOK_TIME, offsetBoneTag, NULL, true, LOOK_AT_DEFAULT_SPEED, 250, LOOK_AT_DEFAULT_PRIORITY,
                                        false);
                    m_lookIkInUse = true;
                }
                if (!m_armIkInUse)
                {
                    g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_RIGHT_ARM, pPed, m_pTargetEntity, offsetBoneTag, NULL, armIKAimRate, armIKBlendTime,
                                          USE_GUN_POINT_ARM_CULL_DIST);
                    if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked)
                        g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_LEFT_ARM, pPed, m_pTargetEntity, offsetBoneTag, NULL, armIKAimRate, armIKBlendTime,
                                              USE_GUN_POINT_ARM_CULL_DIST);
                    m_armIkInUse = true;
                }
            }
            pPed->m_ik.RotateTorsoForArm(m_pTargetEntity->GetPosition());
        }
        else
            pPed->m_ik.PointGunAtPosition(posn, m_pAnim->GetBlendAmount());
    }
    else if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
    {
        const SPlayerAim aim = pPed->GetAim();
        if (pPed->GetPlayerData() && pPed->GetPlayerData()->m_bFreeAiming && m_vecCoords.x == 0.0f && m_vecCoords.y == 0.0f &&
            (aim.nMode == CCam::MODE_AIMWEAPON || aim.nMode == CCam::MODE_AIMWEAPON_ATTACHED))
        {
            CVector vecStart, vecTarget;
            CCamera::Find3rdPersonCamTargetVector(aim, ATTACK_CAM_TARGET_RANGE, pPed->GetPosition() + CVector(0.0f, 0.0f, ATTACK_GUN_HEIGHT), vecStart, vecTarget);
            if (m_pAnim->GetBlendAmount() > USE_GUN_IK_ANIM_BLENDED_IN)
            {
                g_ikChainMan.LookAt("TaskUseGun", pPed, NULL, USE_GUN_LOOK_TIME, -1, (rw::V3d*)&vecTarget, true, LOOK_AT_DEFAULT_SPEED, 250, LOOK_AT_DEFAULT_PRIORITY, false);
                m_lookIkInUse = true;
            }
            g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_RIGHT_ARM, pPed, NULL, -1, (rw::V3d*)&vecTarget, armIKAimRate, armIKBlendTime, USE_GUN_POINT_ARM_CULL_DIST);
            if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked)
                g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_LEFT_ARM, pPed, NULL, -1, (rw::V3d*)&vecTarget, armIKAimRate, armIKBlendTime, USE_GUN_POINT_ARM_CULL_DIST);
            m_armIkInUse = true;
            pPed->m_ik.RotateTorsoForArm(vecTarget);
        }
        else if (!m_armIkInUse || !m_lookIkInUse)
        {
            if (m_vecCoords.x != 0.0f && m_vecCoords.y != 0.0f)
            {
                if (m_pAnim->GetBlendAmount() > USE_GUN_IK_ANIM_BLENDED_IN)
                    g_ikChainMan.LookAt("TaskUseGun", pPed, NULL, USE_GUN_LOOK_TIME, -1, (rw::V3d*)&m_vecCoords, true, LOOK_AT_DEFAULT_SPEED, 250, LOOK_AT_DEFAULT_PRIORITY, false);
                g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_RIGHT_ARM, pPed, NULL, -1, (rw::V3d*)&m_vecCoords, armIKAimRate, armIKBlendTime, USE_GUN_POINT_ARM_CULL_DIST);
                if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked)
                    g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_LEFT_ARM, pPed, NULL, -1, (rw::V3d*)&m_vecCoords, armIKAimRate, armIKBlendTime, USE_GUN_POINT_ARM_CULL_DIST);
            }
            else
            {
                rw::V3d offset = {0.0f, 2.0f, 0.0f};
                if (m_pAnim->GetBlendAmount() > USE_GUN_IK_ANIM_BLENDED_IN && !m_lookIkInUse)
                {
                    g_ikChainMan.LookAt("TaskUseGun", pPed, pPed, USE_GUN_LOOK_TIME, BONETAG_R_UPPERARM, &offset, true, LOOK_AT_DEFAULT_SPEED, 250, LOOK_AT_DEFAULT_PRIORITY,
                                        false);
                    m_lookIkInUse = true;
                }
                g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_RIGHT_ARM, pPed, pPed, BONETAG_R_UPPERARM, &offset, armIKAimRate, armIKBlendTime, USE_GUN_POINT_ARM_CULL_DIST);
                if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked)
                    g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_LEFT_ARM, pPed, pPed, BONETAG_R_UPPERARM, &offset, armIKAimRate, armIKBlendTime,
                                          USE_GUN_POINT_ARM_CULL_DIST);
            }
            m_armIkInUse = true;
        }
    }
    else if (m_vecCoords.x != 0.0f && m_vecCoords.y != 0.0f)
        pPed->m_ik.PointGunAtPosition(m_vecCoords, m_pAnim->GetBlendAmount());
    else
        pPed->m_ik.PointGunInDirection(pPed->m_fCurrentHeading, pPed->GetPlayerData()->m_fLookPitch, false, m_pAnim->GetBlendAmount());
    if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) && pPed->m_nPedFlags.bLeftArmBlocked && g_ikChainMan.IsArmPointing(USE_GUN_LEFT_ARM, pPed))
        g_ikChainMan.AbortPointArm(USE_GUN_LEFT_ARM, pPed, 250);
}

void CTaskSimpleUseGun::FinishGunAnimCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleUseGun* pFightTask = (CTaskSimpleUseGun*)pData;
    if (pFightTask->m_nBurstShots > 0 && (pAnim->GetAnimId() == ANIM_WEAPON_RELOAD || pAnim->GetAnimId() == ANIM_WEAPON_RELOAD_CROUCH) &&
        pFightTask->m_nLastCommand == GCOMMAND_RELOAD)
    {
        if (pFightTask->m_nNextCommand < GCOMMAND_END_LEISURE)
            pFightTask->m_nNextCommand = GCOMMAND_RELOAD;
    }
    if (pFightTask->m_pAnim == pAnim)
        pFightTask->m_pAnim = NULL;
}

CTaskSimpleThrowProjectile::CTaskSimpleThrowProjectile(CEntity* pTargetEntity, CVector vecTargetPos) :
    CTaskSimple(), m_bIsFinished(false), m_bStartThrowFinished(false), m_bButtonReleased(false), m_pTargetEntity(pTargetEntity), m_vecTargetPos(vecTargetPos), m_pAnim(NULL)
{
    if (m_pTargetEntity)
        REGISTER_REFERENCE(m_pTargetEntity, &m_pTargetEntity);
    m_nButtonCounter = CTimer::GetTimeInMilliseconds();
}

CTaskSimpleThrowProjectile::~CTaskSimpleThrowProjectile()
{
    if (m_pAnim)
    {
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
}

bool CTaskSimpleThrowProjectile::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim = NULL;
        }
        return true;
    }
    if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
    {
        if (((CEventDamage*)pEvent)->HasKilledPed() || ((CEventDamage*)pEvent)->GetFallDown())
        {
            if (m_pAnim)
            {
                m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim->SetBlendDelta(-4.0f);
                m_pAnim = NULL;
            }
            m_bIsFinished = true;
        }
    }
    return true;
}

bool CTaskSimpleThrowProjectile::ProcessPed(CPed* pPed)
{
    CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    if (m_bIsFinished)
        return true;

    if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_THROW))
        return true;

    if (m_pAnim == NULL)
        StartAnim(pPed);
    else if (m_pAnim->GetAnimId() == ANIM_WEAPON_THROW_LO || m_pAnim->GetAnimId() == ANIM_WEAPON_THROW_HI)
    {
        {
            float fFireTime = pWeaponInfo->GetAnimFireTime(false);
            if (m_pAnim->GetAnimId() == ANIM_WEAPON_THROW_HI)
                fFireTime = pWeaponInfo->GetAnim2FireTime();
            if (m_pAnim->GetCurrentTime() > fFireTime && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= fFireTime && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
            {
                if (!m_bButtonReleased)
                    m_nButtonCounter = CTimer::GetTimeInMilliseconds() - m_nButtonCounter;
                if (m_nButtonCounter > THROW_MAX_BUTTON_TIME)
                    m_nButtonCounter = THROW_MAX_BUTTON_TIME;
                pPed->GetPlayerData()->m_fAttackButtonCounter = m_nButtonCounter * 50.0f / 1000.0f;

                if (m_pTargetEntity)
                    m_vecTargetPos = m_pTargetEntity->GetPosition();

                CVector vec = pWeaponInfo->GetWeaponFireOffset();
                rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)pPed->m_pRwObject);
                int32 nBone = pHierarchy->getIndex(pPed->m_aPedFrames[PED_HANDR]->boneTag);
                rw::Matrix* pMatrix = pHierarchy->matrices + nBone;
                rw::V3d::transformPoints(&vec, &vec, 1, pMatrix);

                if (m_vecTargetPos != CVector(0.0f, 0.0f, 0.0f))
                    pPed->GetWeapon()->Fire(pPed, &vec, &vec, NULL, &m_vecTargetPos, NULL);
                else
                    pPed->GetWeapon()->Fire(pPed, &vec, &vec, NULL, NULL, NULL);
            }
        }
    }
    return false;
}

bool CTaskSimpleThrowProjectile::ControlThrow(bool bButtonReleased, CEntity* pEntity, CVector* pVecCoords)
{
    if (m_bIsFinished)
        return true;
    if (bButtonReleased && !m_bButtonReleased)
    {
        m_nButtonCounter = CTimer::GetTimeInMilliseconds() - m_nButtonCounter;
        m_bButtonReleased = true;
    }
    if (pEntity && pEntity != m_pTargetEntity)
    {
        if (m_pTargetEntity)
            m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
        m_pTargetEntity = pEntity;
        REGISTER_REFERENCE(m_pTargetEntity, &m_pTargetEntity);
    }
    if (pVecCoords)
        m_vecTargetPos = *pVecCoords;
    return false;
}

void CTaskSimpleThrowProjectile::StartAnim(CPed* pPed)
{
    CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);

    if (!m_bStartThrowFinished)
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pWeaponInfo->GetAnimGroup(), ANIM_WEAPON_THROW_START, 16.0f);
    else if ((m_pTargetEntity && (m_pTargetEntity->GetPosition() - pPed->GetPosition()).MagnitudeSqr() > THROW_HIGH_RANGE_SQR) ||
             (m_vecTargetPos != CVector(0.0f, 0.0f, 0.0f) && (m_vecTargetPos - pPed->GetPosition()).MagnitudeSqr() > THROW_HIGH_RANGE_SQR) ||
             (!m_bButtonReleased && pPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_REMOTE_SATCHEL_CHARGE))
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pWeaponInfo->GetAnimGroup(), ANIM_WEAPON_THROW_HI, 1000.0f);
    else
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, pWeaponInfo->GetAnimGroup(), ANIM_WEAPON_THROW_LO, 1000.0f);

    m_pAnim->SetFinishCallback(FinishAnimThrowProjectileCB, this);
}

void CTaskSimpleThrowProjectile::FinishAnimThrowProjectileCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleThrowProjectile* pTask = (CTaskSimpleThrowProjectile*)pData;
    if (!pTask->m_bStartThrowFinished)
        pTask->m_bStartThrowFinished = true;
    else
        pTask->m_bIsFinished = true;
    pTask->m_pAnim = NULL;
}

CTaskSimpleChoking::CTaskSimpleChoking(CPed* pAttacker, bool isTeargas) : CTaskSimple(), m_pAttacker(pAttacker), m_pAnim(NULL), m_bIsFinished(false), m_bIsTeargas(isTeargas)
{
    if (m_pAttacker)
        REGISTER_REFERENCE(m_pAttacker, (CEntity**)&m_pAttacker);
    m_nTimeRemaining = CGeneral::GetRandomNumberInRange(CHOKING_MIN_TIME, CHOKING_MAX_TIME);
    m_nTimeStarted = CTimer::GetTimeInMilliseconds();
}

CTaskSimpleChoking::~CTaskSimpleChoking()
{
    if (m_pAnim)
    {
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    }
    if (m_pAttacker)
        m_pAttacker->CleanUpOldReference((CEntity**)&m_pAttacker);
}

bool CTaskSimpleChoking::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (pEvent && pEvent->GetEventPriority() < E_PRIORITY_BUILDING_COLLISION)
            return false;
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
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }
    return true;
}

void CTaskSimpleChoking::DeleteAnimChokeCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleChoking* pTask = (CTaskSimpleChoking*)pData;
    pTask->m_pAnim = NULL;
    pTask->m_bIsFinished = true;
}

bool CTaskSimpleChoking::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (m_pAttacker && !pPed->IsPlayer() && !m_bIsTeargas)
    {
        CVector vecDir = m_pAttacker->GetPosition() - pPed->GetPosition();
        if (DotProduct(vecDir, pPed->m_pMat->GetForward()) > 0.0f)
            pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
    }
    if (m_nTimeRemaining > CTimer::GetTimeElapsedInMilliseconds())
        m_nTimeRemaining -= CTimer::GetTimeElapsedInMilliseconds();
    else
        m_nTimeRemaining = 0;
    if (m_pAnim == NULL)
    {
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CHOKING_GAS, 4.0f);
        m_pAnim->SetFinishCallback(DeleteAnimChokeCB, this);
        m_pAnim->SetSpeed(CGeneral::GetRandomNumberInRange(CHOKING_ANIM_MIN_SPEED, 1.0f));
    }
    else if (m_nTimeRemaining == 0)
    {
        if (m_pAnim->GetAnimId() == ANIM_STD_CHOKING_GAS)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_IDLE_TIRED, 4.0f);
            m_pAnim->SetFinishCallback(DeleteAnimChokeCB, this);
            m_nTimeRemaining = CTimer::GetTimeInMilliseconds() - m_nTimeStarted;
            m_nTimeRemaining = m_nTimeRemaining < (uint32)CGeneral::GetRandomNumberInRange(CHOKING_TIRED_MIN_TIME, CHOKING_TIRED_MAX_TIME)
                                   ? m_nTimeRemaining
                                   : CGeneral::GetRandomNumberInRange(CHOKING_TIRED_MIN_TIME, CHOKING_TIRED_MAX_TIME);
        }
        else
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        }
    }
    pPed->Say(CONTEXT_GLOBAL_PAIN_COUGH, 0, 1.0f, false, false, false);
    return false;
}

void CTaskSimpleChoking::UpdateChoke(CPed* pPed, CPed* pAttacker, bool isTeargas)
{
    m_bIsTeargas = isTeargas;
    if (pAttacker != m_pAttacker)
    {
        if (m_pAttacker)
            m_pAttacker->CleanUpOldReference((CEntity**)&m_pAttacker);
        m_pAttacker = pAttacker;
        if (m_pAttacker)
            REGISTER_REFERENCE(m_pAttacker, (CEntity**)&m_pAttacker);
    }
    if (m_bIsFinished)
        m_bIsFinished = false;
    if (m_pAnim && m_pAnim->GetAnimId() != ANIM_STD_CHOKING_GAS)
    {
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CHOKING_GAS, 4.0f);
        m_pAnim->SetFinishCallback(DeleteAnimChokeCB, this);
        m_pAnim->SetSpeed(CGeneral::GetRandomNumberInRange(CHOKING_RESTART_ANIM_MIN_SPEED, CHOKING_RESTART_ANIM_MAX_SPEED));
        m_nTimeStarted = CTimer::GetTimeInMilliseconds() - m_nTimeRemaining;
        m_nTimeRemaining = CGeneral::GetRandomNumberInRange(CHOKING_MIN_TIME, CHOKING_MAX_TIME);
    }
    else
        m_nTimeRemaining = CGeneral::GetRandomNumberInRange(CHOKING_MIN_TIME, CHOKING_MAX_TIME);
}

CTaskSimpleBeHit::CTaskSimpleBeHit(CPed* pAttacker, const ePedPieceTypes eHitZone, const int nDir, const int nHitPower) :
    CTaskSimple(), m_pAttacker(pAttacker), m_bIsFinished(false), m_bAnimAdded(false), m_nAnimId(ANIM_STD_NUM), m_nAnimGroup(ANIM_STD_PED), m_eHitZone(eHitZone),
    m_nHitPower(nHitPower), m_nDirn(nDir), m_pAnim(NULL)
{
    if (m_pAttacker)
        REGISTER_REFERENCE(m_pAttacker, (CEntity**)&m_pAttacker);
}

CTaskSimpleBeHit::~CTaskSimpleBeHit()
{
    if (m_pAnim)
    {
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    }
    if (m_pAttacker)
        m_pAttacker->CleanUpOldReference((CEntity**)&m_pAttacker);
}

bool CTaskSimpleBeHit::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (pEvent && pEvent->GetEventPriority() < E_PRIORITY_IN_WATER)
            return false;
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        return true;
    }
    if (m_pAnim && !m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
    }
    return false;
}

void CTaskSimpleBeHit::FinishAnimBeHitCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleBeHit* pTask = (CTaskSimpleBeHit*)pData;
    pTask->m_pAnim = NULL;
    pTask->m_bIsFinished = true;
}

void CTaskSimpleBeHit::StartAnim(CPed* pPed)
{
    CTaskSimpleFight* pTaskFight;
    if (m_nAnimId == ANIM_STD_NUM)
    {
        if (m_nDirn == 0 && m_pAttacker && (pTaskFight = m_pAttacker->GetPedIntelligence()->GetTaskFighting()) != NULL && pTaskFight->GetCurrentCombo() >= MCOMBO_UNARMED_1 &&
            pTaskFight->GetCurrentMove() <= MATTACK_3)
        {
            tMeleeComboSet& MeleeData = CTaskSimpleFight::m_aComboData[pTaskFight->GetCurrentCombo() - MCOMBO_UNARMED_1];
            m_nAnimId = (AnimationId)(ANIM_MELEE_HIT_1 + pTaskFight->GetCurrentMove());
            m_nAnimGroup = MeleeData.nAnimGroup;
        }
        else
        {
            switch (m_eHitZone)
            {
                case PED_SPHERE_CHEST:
                    m_nAnimId = ANIM_STD_HIT_FRONT;
                    break;
                default:
                    switch (m_nDirn)
                    {
                        case 1:
                            m_nAnimId = ANIM_STD_HIT_LEFT;
                            break;
                        case 2:
                            m_nAnimId = ANIM_STD_HIT_BACK;
                            break;
                        case 3:
                            m_nAnimId = ANIM_STD_HIT_RIGHT;
                            break;
                        default:
                            if (m_nHitPower > BE_HIT_HARD_HIT_POWER)
                                m_nAnimId = ANIM_STD_HIT_WALK;
                            else
                                m_nAnimId = ANIM_STD_HIT_FRONT;
                            break;
                    }
                    break;
            }
        }
    }
    if (!m_bAnimAdded)
    {
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_nAnimGroup, m_nAnimId, 8.0f);
        m_pAnim->SetCurrentTime(0.0f);
        m_bAnimAdded = true;
    }
    else
    {
        m_pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, m_nAnimId);
        if (m_pAnim == NULL)
        {
            m_bIsFinished = true;
            return;
        }
    }
    m_pAnim->SetFinishCallback(FinishAnimBeHitCB, this);
}

bool CTaskSimpleBeHit::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    if (m_nDirn == 0 && m_pAttacker && !pPed->IsPlayer())
    {
        CVector vecDir = m_pAttacker->GetPosition() - pPed->GetPosition();
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
    }
    if (m_pAnim == NULL)
    {
        pPed->Say(CONTEXT_GLOBAL_PAIN_LOW, 0, 1.0f, false, false, false);
        StartAnim(pPed);
    }
    return false;
}

CTaskSimpleGangDriveBy::CTaskSimpleGangDriveBy(float fAbortRange, int8 FrequencyPercentage, int8 nDrivebyStyle, bool bSeatRHS) :
    CTaskSimple(), m_bIsFinished(false), m_bAnimsReferenced(false), m_bSeatRHS(bSeatRHS), m_bInRangeToShoot(false), m_bInWeaponRange(false), m_bReachedAbortRange(false),
    m_bFromScriptCommand(false), m_fAbortRange(fAbortRange), m_nFrequencyPercentage(FrequencyPercentage), m_nDrivebyStyle(nDrivebyStyle)
{
    m_nLastCommand = GCOMMAND_NONE;
    m_nNextCommand = GCOMMAND_AIM;
    m_nBurstShots = -1;
    m_nFakeShootDirn = -1;
    m_nAttackTimer = -1;
    m_nLOSCheckTime = 0;
    m_pAnim = NULL;
    m_nRequiredAnim = ANIM_STD_NUM;
    m_nRequiredAnimGroup = ANIM_STD_PED;
    m_pWeaponInfo = NULL;
}

CTaskSimpleGangDriveBy::~CTaskSimpleGangDriveBy()
{
    if (m_bAnimsReferenced)
    {
        CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
        int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        CAnimManager::RemoveAnimBlockRef(blockIndex);
    }
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleGangDriveBy::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE && (!((const CEventDamage*)pEvent)->HasKilledPed()))
            return false;
        m_nNextCommand = GCOMMAND_END_NOW;
        if (ManageAnim(pPed))
        {
            m_nLastCommand = m_nNextCommand;
            if (iPriority == ABORT_PRIORITY_IMMEDIATE)
                m_pAnim->SetBlendDelta(-1000.0f);
            else if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
                m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
        }
        if (pPed->GetPlayerData())
            pPed->GetPlayerData()->m_bFreeAiming = true;
        if (((CPlayerPed*)pPed)->GetPlayerInfoForThisPlayerPed())
            ((CPlayerPed*)pPed)->GetPlayerInfoForThisPlayerPed()->bCanDoDriveBy = true;
        if (m_pAnim)
        {
            if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && (m_pAnim->GetBlendDelta() > 0.0f || (m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f)))
                m_pAnim->SetBlendDelta(-8.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        return true;
    }
    m_nNextCommand = GCOMMAND_END_LEISURE;
    return false;
}

bool CTaskSimpleGangDriveBy::ProcessPed(CPed* pPed)
{
    CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    if (pWeaponInfo && pWeaponInfo->GetWeaponFireType() != FIRETYPE_INSTANT_HIT)
        return true;
    if (pPed->m_pMyVehicle && !pPed->m_pMyVehicle->CanPedLeanOut(pPed))
        return true;
    if (m_bIsFinished)
        return true;
    if (m_nLOSCheckTime == 0)
        m_nLOSCheckTime = CTimer::GetTimeInMilliseconds() + CGeneral::GetRandomNumberInRange(0, GANG_DRIVEBY_LOS_CHECK_START_TIME);
    if (m_pWeaponInfo == NULL)
        m_pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    if (!pPed->m_nPedFlags.bInVehicle || !pPed->m_pMyVehicle || pPed->m_nHealth < 1.0f)
    {
        MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        return true;
    }
    if (m_nRequiredAnimGroup == ANIM_STD_PED)
    {
        if (pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        {
            m_nRequiredAnimGroup = ANIM_QUAD_DRIVEBY;
            m_bSeatRHS = false;
        }
        else if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            // any rider of a bike with the ped ride anims drives by one-handed, the group is named after cops only
            if (((CBike*)pPed->m_pMyVehicle)->RideAnimData.m_animGroup == ANIM_BIKE_PED && pPed->m_pMyVehicle->pDriver == pPed)
                m_nRequiredAnimGroup = ANIM_COP_DRIVEBY;
            else
                m_nRequiredAnimGroup = ANIM_BIKE_DRIVEBY;
            m_bSeatRHS = false;
        }
        else
        {
            if (pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_CAR)
            {
                uint8 nDoor = 0;
                if (pPed == pPed->m_pMyVehicle->pPassengers[0])
                {
                    nDoor = CAR_DOOR_RF;
                    m_bSeatRHS = true;
                }
                else if (pPed == pPed->m_pMyVehicle->pPassengers[1])
                {
                    nDoor = CAR_DOOR_LR;
                    m_bSeatRHS = false;
                }
                else if (pPed == pPed->m_pMyVehicle->pPassengers[2])
                {
                    nDoor = CAR_DOOR_RR;
                    m_bSeatRHS = true;
                }
                if (nDoor != CAR_NULL)
                    pPed->m_pMyVehicle->SetWindowOpenFlag(nDoor);
            }
            m_nRequiredAnimGroup = ANIM_GANG_DRIVEBY;
        }
    }
    PlayerTarget(pPed);
    if (m_nRequiredAnimGroup == ANIM_COP_DRIVEBY && pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        ((CBike*)pPed->m_pMyVehicle)->m_nFixLeftHand = true;
    if (ManageAnim(pPed))
    {
        if (m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() > ANIM_LOOP_FIRE && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= ANIM_LOOP_FIRE &&
            (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST))
            FireGun(pPed);
        if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_nAttackTimer <= 0 && (m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST) &&
            (m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime() || m_pAnim->GetBlendDelta() >= 0.0f))
        {
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            m_nBurstShots = CGeneral::GetRandomNumberInRange(1, (int32)(m_pWeaponInfo->GetWeaponAmmo() * 0.5f));
            m_nLastCommand = m_nNextCommand;
            m_nNextCommand = GCOMMAND_NONE;
        }
        else if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_nNextCommand == GCOMMAND_END_NOW)
        {
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            m_nLastCommand = m_nNextCommand;
            m_nNextCommand = GCOMMAND_END_NOW;
        }
        else if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetAnimId() != m_nRequiredAnim)
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
        else if (m_nLastCommand == GCOMMAND_AIM && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetAnimId() == m_nRequiredAnim &&
                 m_pAnim->GetCurrentTime() > ANIM_LOOP_START && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= ANIM_LOOP_START)
        {
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            m_pAnim->SetCurrentTime(ANIM_LOOP_START);
        }
        if (m_pAnim->GetAnimId() == m_nRequiredAnim && m_pAnim->GetCurrentTime() > ANIM_LOOP_END && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= ANIM_LOOP_END)
        {
            if (pPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING && m_nNextCommand <= GCOMMAND_FIRE)
            {
                m_nNextCommand = GCOMMAND_FIRE;
                m_nAttackTimer = GANG_DRIVEBY_RELOAD_ATTACK_TIME;
            }
            else if ((m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST || (m_nLastCommand == GCOMMAND_FIREBURST && m_nBurstShots > 0)) && m_bInRangeToShoot)
            {
                m_pAnim->SetCurrentTime(ANIM_LOOP_START);
                m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                if (m_nNextCommand > m_nLastCommand)
                    m_nLastCommand = m_nNextCommand;
                m_nNextCommand = GCOMMAND_NONE;
                if (m_nLastCommand == GCOMMAND_FIREBURST)
                    m_nBurstShots -= 1;
                else
                    m_nBurstShots = 0;
            }
            else if (m_nNextCommand == GCOMMAND_AIM)
            {
                m_pAnim->SetCurrentTime(ANIM_LOOP_START);
                m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                m_nLastCommand = GCOMMAND_AIM;
                m_nNextCommand = GCOMMAND_NONE;
                m_nAttackTimer = -1;
            }
        }
    }
    if (m_nLastCommand != GCOMMAND_NONE && m_nLastCommand < GCOMMAND_RELOAD && m_pAnim &&
        (m_pAnim->GetBlendAmount() > 0.5f || (m_pAnim->GetBlendDelta() > 0.0f && !m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))))
        AimGun(pPed);
    if (m_nAttackTimer < 0)
        m_nAttackTimer = CGeneral::GetRandomNumberInRange(GANG_DRIVEBY_MIN_ATTACK_TIME, (100 - m_nFrequencyPercentage) * GANG_DRIVEBY_ATTACK_TIME_PER_PERCENT);
    else
        m_nAttackTimer -= CTimer::GetTimeElapsedInMilliseconds();
    if (m_nNextCommand < GCOMMAND_RELOAD)
    {
        m_nAttackTimer = 0;
        CPad* pPad = ((CPlayerPed*)pPed)->GetPadFromPlayer();
        if (pPad->GetWeapon((CPlayerPed*)pPed))
            m_nNextCommand = GCOMMAND_FIRE;
        else
            m_nNextCommand = GCOMMAND_AIM;
    }
    else if (m_nNextCommand == GCOMMAND_NONE)
    {
        switch (m_nLastCommand)
        {
            case GCOMMAND_NONE:
                if (m_bInWeaponRange)
                    m_nNextCommand = GCOMMAND_AIM;
                break;
            case GCOMMAND_AIM:
                if (m_nFrequencyPercentage == 0 && m_bInWeaponRange)
                    m_nNextCommand = GCOMMAND_AIM;
                else if (m_bInRangeToShoot)
                    m_nNextCommand = GCOMMAND_FIREBURST;
                else if (m_nAttackTimer <= 0)
                    m_nAttackTimer = 2 * CTimer::GetTimeElapsedInMilliseconds();
                break;
            case GCOMMAND_END_LEISURE:
            case GCOMMAND_END_NOW:
                m_nNextCommand = GCOMMAND_END_NOW;
                break;
            case GCOMMAND_FIRE:
            case GCOMMAND_FIREBURST:
            case GCOMMAND_RELOAD:
                if (m_bInWeaponRange)
                    m_nNextCommand = GCOMMAND_AIM;
                break;
            default:
                if (m_bInWeaponRange)
                    m_nNextCommand = GCOMMAND_AIM;
                break;
        }
    }
    if (m_nLastCommand != GCOMMAND_RELOAD && m_pAnim == NULL && (m_nLastCommand == GCOMMAND_END_NOW || m_nNextCommand == GCOMMAND_END_NOW))
        m_bIsFinished = true;
    pPed->GetWeapon()->Update(pPed);
    return false;
}

void CTaskSimpleGangDriveBy::PlayerTarget(CPed* pPed)
{
    const SPlayerAim aim = pPed->GetAim();
    if (aim.nMode == CCam::MODE_AIMWEAPON_FROMCAR)
    {
        m_bInRangeToShoot = true;
        m_bInWeaponRange = true;
        int8 nChosenFireDirection = -1;
        CVector vecFront = aim.vecFront;
        float fCameraAngle = CMaths::ATan2(-vecFront.x, vecFront.y);
        float fAngle = fCameraAngle - pPed->m_pMyVehicle->GetHeading();
        if (fAngle > PI)
            fAngle -= TWOPI;
        else if (fAngle < -PI)
            fAngle += TWOPI;
        fAngle += PI / 4.0f;
        if (fAngle < 0.0f)
            fAngle += TWOPI;
        nChosenFireDirection = (int32)(fAngle / HALFPI);
        switch (nChosenFireDirection)
        {
            case 0:
                if (m_bSeatRHS)
                    m_nRequiredAnim = ANIM_GANGDB_FWD_RHS;
                else
                    m_nRequiredAnim = ANIM_GANGDB_FWD_LHS;
                break;
            case 1:
                if (m_bSeatRHS)
                    m_nRequiredAnim = ANIM_GANGDB_ROOF_RHS;
                else
                    m_nRequiredAnim = ANIM_GANGDB_WINDOW_LHS;
                break;
            case 2:
                if (m_bSeatRHS)
                    m_nRequiredAnim = ANIM_GANGDB_BAK_RHS;
                else
                    m_nRequiredAnim = ANIM_GANGDB_BAK_LHS;
                break;
            case 3:
                if (m_bSeatRHS)
                    m_nRequiredAnim = ANIM_GANGDB_WINDOW_RHS;
                else
                    m_nRequiredAnim = ANIM_GANGDB_ROOF_LHS;
                break;
        }
    }
    else
    {
        m_bInRangeToShoot = false;
        m_bInWeaponRange = true;
    }
    // sa-mp: a remote player's cam mode comes from its aim sync
    if (pPed == CWorld::Players[0].pPed)
        TheCamera.SetNewPlayerWeaponMode(CCam::MODE_AIMWEAPON_FROMCAR, 0, 0);
    if (pPed->GetPlayerData())
        pPed->GetPlayerData()->m_bFreeAiming = true;
    if (((CPlayerPed*)pPed)->GetPlayerInfoForThisPlayerPed())
        ((CPlayerPed*)pPed)->GetPlayerInfoForThisPlayerPed()->bCanDoDriveBy = false;
}

bool CTaskSimpleGangDriveBy::ManageAnim(CPed* pPed)
{
    CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
    if (pAnimBlock == NULL)
        pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(m_nRequiredAnimGroup));
    int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
    if (pAnimBlock->m_loaded != true)
    {
        CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
        return false;
    }
    if (!m_bAnimsReferenced)
    {
        CAnimManager::AddAnimBlockRef(blockIndex);
        m_bAnimsReferenced = true;
    }
    if (m_nRequiredAnim == ANIM_STD_NUM && m_pAnim == NULL)
        return false;
    if ((m_pAnim == NULL && m_nAttackTimer <= 0 && m_bInWeaponRange) ||
        (m_pAnim && m_pAnim->GetAnimId() != m_nRequiredAnim && (m_nNextCommand == GCOMMAND_AIM || m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST) &&
         m_nLastCommand < GCOMMAND_RELOAD))
    {
        bool bStraightToStart = false;
        if (m_pAnim)
        {
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            bStraightToStart = true;
        }
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_nRequiredAnimGroup, m_nRequiredAnim, 4.0f);
        m_pAnim->SetDeleteCallback(FinishAnimGangDriveByCB, this);
        if (m_nNextCommand == GCOMMAND_FIREBURST && m_nBurstShots <= 1)
            m_nBurstShots = CGeneral::GetRandomNumberInRange(2, m_pWeaponInfo->m_nAmmo);
        if (bStraightToStart)
        {
            m_pAnim->SetCurrentTime(ANIM_LOOP_START);
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            m_nLastCommand = GCOMMAND_AIM;
            m_nNextCommand = GCOMMAND_NONE;
        }
        else
        {
            m_nLastCommand = m_nNextCommand;
            m_nNextCommand = GCOMMAND_NONE;
        }
    }
    if (m_pAnim && m_pAnim->GetBlendAmount() > ATTACK_ANIM_BLENDED_IN && m_pAnim->GetBlendDelta() >= 0.0f)
        return true;
    return false;
}

void CTaskSimpleGangDriveBy::FireGun(CPed* pPed)
{
    CVector vec = m_pWeaponInfo->GetWeaponFireOffset();
    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)pPed->m_pRwObject);
    int32 nBone = pHierarchy->getIndex(pPed->m_aPedFrames[PED_HANDR]->boneTag);
    rw::Matrix* pMatrix = pHierarchy->matrices + nBone;
    rw::V3d::transformPoints((rw::V3d*)&vec, (rw::V3d*)&vec, 1, pMatrix);
    CColModel& colModel = CModelInfo::GetColModel(pPed->m_pMyVehicle->GetModelIndex());
    float fOffset, fSideFrac;
    CVector vecShot, vecOffset;
    vecOffset = vec - pPed->m_pMyVehicle->GetPosition();
    float fRange = ATTACK_CAM_TARGET_RANGE;
    const SPlayerAim aim = pPed->GetAim();
    if (aim.nMode != CCam::MODE_AIMWEAPON_FROMCAR)
        return;
    CVector vecStart;
    CCamera::Find3rdPersonCamTargetVector(aim, fRange, vec, vecStart, vecShot);
    vecShot -= vec;
    pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
    vecShot.Normalise();
    if ((m_pAnim && (m_pAnim->GetAnimId() == ANIM_GANGDB_WINDOW_LHS || m_pAnim->GetAnimId() == ANIM_GANGDB_ROOF_RHS)) || m_nFakeShootDirn == 1)
    {
        fOffset = DotProduct(vecOffset, pPed->m_pMyVehicle->GetMatrix().GetRight());
        fOffset = colModel.GetBoundBoxMin().x - fOffset - GANG_DRIVEBY_SHOT_CLEARANCE;
        fSideFrac = -DotProduct(vecShot, pPed->m_pMyVehicle->GetMatrix().GetRight());
        if (fSideFrac > GANG_DRIVEBY_MIN_SHOT_SIDE_FRAC)
        {
            fOffset = fOffset / fSideFrac;
            vecOffset = vec + fOffset * vecShot;
        }
        else
            vecOffset = vec;
    }
    else if ((m_pAnim && (m_pAnim->GetAnimId() == ANIM_GANGDB_WINDOW_RHS || m_pAnim->GetAnimId() == ANIM_GANGDB_ROOF_LHS)) || m_nFakeShootDirn == 3)
    {
        fOffset = DotProduct(vecOffset, pPed->m_pMyVehicle->GetMatrix().GetRight());
        fOffset = colModel.GetBoundBoxMax().x - fOffset + GANG_DRIVEBY_SHOT_CLEARANCE;
        fSideFrac = DotProduct(vecShot, pPed->m_pMyVehicle->GetMatrix().GetRight());
        if (fSideFrac > GANG_DRIVEBY_MIN_SHOT_SIDE_FRAC)
        {
            fOffset = fOffset / fSideFrac;
            vecOffset = vec + fOffset * vecShot;
        }
        else
            vecOffset = vec;
    }
    else if ((m_pAnim && (m_pAnim->GetAnimId() == ANIM_GANGDB_BAK_LHS || m_pAnim->GetAnimId() == ANIM_GANGDB_BAK_RHS)) || m_nFakeShootDirn == 2)
    {
        fOffset = DotProduct(vecOffset, pPed->m_pMyVehicle->GetMatrix().GetForward());
        fOffset = colModel.GetBoundBoxMin().y - fOffset - GANG_DRIVEBY_SHOT_CLEARANCE;
        fSideFrac = -DotProduct(vecShot, pPed->m_pMyVehicle->GetMatrix().GetForward());
        if (fSideFrac > GANG_DRIVEBY_MIN_SHOT_SIDE_FRAC)
        {
            fOffset = fOffset / fSideFrac;
            vecOffset = vec + fOffset * vecShot;
        }
        else
            vecOffset = vec;
    }
    else
    {
        fOffset = DotProduct(vecOffset, pPed->m_pMyVehicle->GetMatrix().GetForward());
        fOffset = colModel.GetBoundBoxMax().y - fOffset + GANG_DRIVEBY_SHOT_CLEARANCE;
        fSideFrac = DotProduct(vecShot, pPed->m_pMyVehicle->GetMatrix().GetForward());
        if (fSideFrac > GANG_DRIVEBY_MIN_SHOT_SIDE_FRAC)
        {
            fOffset = fOffset / fSideFrac;
            vecOffset = vec + fOffset * vecShot;
        }
        else
            vecOffset = vec;
    }
    pPed->m_ik.SetFlag(PEDIK_GUN_REACHED_TARGET);
    pPed->GetWeapon()->Fire(pPed, &vec, &vec, NULL, NULL, &vecOffset);
    static uint16 nDuration = 250;
    pPed->DoGunFlash(nDuration, false);
}

void CTaskSimpleGangDriveBy::AimGun(CPed* pPed)
{
    pPed->m_ik.ClearFlag(PEDIK_USE_ARM);
    CVector vecAimAt(0.0f, 0.0f, 0.0f);
    float fRange = ATTACK_CAM_TARGET_RANGE;
    const SPlayerAim aim = pPed->GetAim();
    if (aim.nMode != CCam::MODE_AIMWEAPON_FROMCAR)
        return;
    CVector vecStart;
    CCamera::Find3rdPersonCamTargetVector(aim, fRange, pPed->GetPosition() + CVector(0.0f, 0.0f, ATTACK_GUN_HEIGHT), vecStart, vecAimAt);
    CVector vecAimFrom(0.0f, 0.0f, 0.0f);
    pPed->GetBonePosition(vecAimFrom, BONETAG_R_UPPERARM, false);
    vecAimFrom.x = pPed->GetPosition().x;
    vecAimFrom.y = pPed->GetPosition().y;
    float desiredYaw = CMaths::GetRadianAngleBetweenPoints(vecAimAt.x, vecAimAt.y, vecAimFrom.x, vecAimFrom.y);
    float desiredPitch = 0.0f;
    if (pPed->m_pMyVehicle && pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        float xD = vecAimFrom.x - vecAimAt.x;
        float yD = vecAimFrom.y - vecAimAt.y;
        float xyMag = CMaths::Sqrt(xD * xD + yD * yD);
        desiredPitch = CMaths::GetRadianAngleBetweenPoints(vecAimAt.z, xyMag, vecAimFrom.z, 0.0f);
        float fSideAngle = desiredYaw - pPed->m_pMyVehicle->GetHeading();
        fSideAngle = CMaths::Sin(fSideAngle);
        desiredPitch += fSideAngle * ((CBike*)pPed->m_pMyVehicle)->RideAnimData.m_fLeanAngle;
        fSideAngle = desiredYaw - pPed->m_pMyVehicle->GetHeading();
        fSideAngle = CMaths::Cos(fSideAngle);
        desiredPitch += fSideAngle * CMaths::ASin(MIN(1.0f, MAX(-1.0f, pPed->m_pMyVehicle->GetMatrix().GetForward().z)));
    }
    bool bApplyPitchToRoll = false;
    if (m_pAnim->GetAnimId() == ANIM_GANGDB_WINDOW_LHS || m_pAnim->GetAnimId() == ANIM_GANGDB_ROOF_RHS)
    {
        desiredYaw -= HALFPI;
        desiredPitch *= -1.0f;
        bApplyPitchToRoll = true;
    }
    else if (m_pAnim->GetAnimId() == ANIM_GANGDB_WINDOW_RHS || m_pAnim->GetAnimId() == ANIM_GANGDB_ROOF_LHS)
    {
        desiredYaw += HALFPI;
        bApplyPitchToRoll = true;
    }
    else if (m_pAnim->GetAnimId() == ANIM_GANGDB_BAK_LHS || m_pAnim->GetAnimId() == ANIM_GANGDB_BAK_RHS)
    {
        desiredYaw -= PI;
        desiredPitch *= -1.0f;
    }
    pPed->m_ik.PointGunInDirection(desiredYaw, desiredPitch, bApplyPitchToRoll, -1.0f);
}

void CTaskSimpleGangDriveBy::FinishAnimGangDriveByCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleGangDriveBy* pTaskDriveBy = (CTaskSimpleGangDriveBy*)pData;
    if (pTaskDriveBy->m_pAnim == pAnim)
        pTaskDriveBy->m_pAnim = NULL;
}

CTaskSimpleStealthKill::CTaskSimpleStealthKill(bool bAttacker, CPed* pPed, AssocGroupId nAnimGroup) :
    CTaskSimple(), m_bAttacker(bAttacker), m_pOtherPed(pPed), m_nAnimGroup(nAnimGroup), m_bIsFinished(false), m_bAnimAdded(false), m_pAnim(NULL), m_nWaitForAnimCounter(0)
{
    if (m_pOtherPed)
        REGISTER_REFERENCE(m_pOtherPed, (CEntity**)&m_pOtherPed);
}

CTaskSimpleStealthKill::~CTaskSimpleStealthKill()
{
    if (m_pOtherPed)
        m_pOtherPed->CleanUpOldReference((CEntity**)&m_pOtherPed);
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleStealthKill::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        return true;
    }
    else if (iPriority == ABORT_PRIORITY_URGENT && !m_bAttacker && m_pAnim && m_pAnim->GetAnimId() == ANIM_STEALTH_HIT_PART2 && pEvent &&
             pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE && ((CEventDamage*)pEvent)->GetInflictor() == m_pOtherPed)
    {
        m_bIsFinished = true;
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
        return true;
    }
    return false;
}

bool CTaskSimpleStealthKill::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished || m_pOtherPed == NULL)
        return true;
    if (m_pAnim == NULL)
    {
        if (!m_bAttacker)
            pPed->SetPedState(PED_DIE_BY_STEALTH);
        ManageAnim(pPed);
    }
    if (m_pAnim || !m_bAnimAdded)
    {
        pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
        CVector vecDelta = m_pOtherPed->GetPosition() - pPed->GetPosition();
        if (m_bAttacker)
        {
            // the attacker closes in to STEALTH_KILL_RANGE_OFFSET from the victim
            float fDist = vecDelta.Magnitude() - STEALTH_KILL_RANGE_OFFSET;
            if (CMaths::Abs(fDist) > STEALTH_KILL_RANGE_ERROR)
            {
                float fMove = CTimer::GetTimeStep() * STEALTH_KILL_RANGE_MOVERATE;
                if (fDist > fMove)
                    fDist = fMove;
                pPed->m_extractedVelocity.x = 0.0f;
                pPed->m_extractedVelocity.y = fDist;
            }
            pPed->m_fDesiredHeading = CMaths::ATan2(-vecDelta.x, vecDelta.y);
        }
        else if (m_pAnim == NULL || m_pAnim->GetAnimId() == ANIM_STEALTH_HIT_PART1)
        {
            // the victim turns its back on the attacker
            vecDelta *= -1.0f;
            pPed->m_fDesiredHeading = CMaths::ATan2(-vecDelta.x, vecDelta.y);
        }
    }
    return false;
}

void CTaskSimpleStealthKill::ManageAnim(CPed* pPed)
{
    CAnimBlock* pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nAnimGroup)->GetAnimBlock();
    if (pAnimBlock == NULL || !pAnimBlock->m_loaded)
    {
        m_nWaitForAnimCounter += CTimer::GetTimeElapsedInMilliseconds();
        if (m_nWaitForAnimCounter > STEALTH_KILL_ANIM_WAIT_TIME)            // give up after 10 s without the anim block
            m_bIsFinished = true;
        return;
    }
    if (m_bAttacker)
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_nAnimGroup, ANIM_STEALTH_ATTACK, 8.0f);
    else if (!m_bAnimAdded)
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_nAnimGroup, ANIM_STEALTH_HIT_PART1, 8.0f);
    else
    {
        m_pAnim = CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, m_nAnimGroup, ANIM_STEALTH_HIT_PART2, 8.0f);
        CPedDamageResponseCalculator damageResponseCalculator(m_pOtherPed, CPedDamageResponseCalculator::ms_fStealthKillDamage, m_pOtherPed->GetWeapon()->GetWeaponType(),
                                                              PED_SPHERE_CHEST, false);
        CEventDamage event(m_pOtherPed, CTimer::GetTimeInMilliseconds(), m_pOtherPed->GetWeapon()->GetWeaponType(), PED_SPHERE_CHEST, 0, false, pPed->m_nPedFlags.bInVehicle);
        if (event.AffectsPed(pPed))
        {
            damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
            event.SetAnimInfo(m_nAnimGroup, ANIM_STEALTH_HIT_PART2, 8.0f, 1.0f);
            event.SetAnimAdded();
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
    }
    m_pAnim->SetFinishCallback(FinishAnimStealthKillCB, this);
    m_bAnimAdded = true;
}

void CTaskSimpleStealthKill::FinishAnimStealthKillCB(CAnimBlendAssociation* pAnim, void* pData)
{
    CTaskSimpleStealthKill* pTask = (CTaskSimpleStealthKill*)pData;
    if (pAnim->GetAnimId() == ANIM_STEALTH_ATTACK || pAnim->GetAnimId() == ANIM_STEALTH_HIT_PART2)
        pTask->m_bIsFinished = true;
    pTask->m_pAnim = NULL;
}

CTaskSimpleGunControl::CTaskSimpleGunControl(CEntity* pTargetEntity, const CVector* pTargetPos, const CVector* pMoveTarget, int8 nFiringTask, int16 nBurstLength,
                                             int32 nMaxDuration) : CTaskSimple(), m_pTargetEntity(NULL), m_vecTargetPos(0.0f, 0.0f, 0.0f), m_vecMoveTarget(0.0f, 0.0f, 0.0f)
{
    m_bIsFinished = false;
    m_pTargetEntity = pTargetEntity;
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    if (pTargetPos)
        m_vecTargetPos = *pTargetPos;
    if (pMoveTarget)
        m_vecMoveTarget = *pMoveTarget;
    m_nFiringTask = nFiringTask;
    m_nBurstLength = nBurstLength;
    m_fAttackFreq = 1.0f;
    m_nNextAttackTime = 0;
    m_nDuration = nMaxDuration;
    m_bFirstTime = true;
    m_bBlockedLOS = false;
    m_bAimImmediate = false;
}

CTaskSimpleGunControl::~CTaskSimpleGunControl()
{
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
}

bool CTaskSimpleGunControl::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT && pEvent &&
        (pEvent->GetEventPriority() < E_PRIORITY_PED_LIKE ||
         (pEvent->GetEventType() >= CEventTypes::EVENT_VEHICLE_COLLISION && pEvent->GetEventType() <= CEventTypes::EVENT_BUILDING_COLLISION)))
        return false;
    if (pPed->GetPedIntelligence()->GetTaskUseGun())
    {
        uint8 nFrames = GUN_CONTROL_ABORT_COUNTDOWN_FRAMES;
        if (iPriority == ABORT_PRIORITY_URGENT)
            nFrames = GUN_CONTROL_URGENT_COUNTDOWN_FRAMES;
        ((CTaskSimpleUseGun*)pPed->GetPedIntelligence()->GetTaskSecondaryAttack())->StartCountDown(nFrames, false);
    }
    if (pPed->m_nPedFlags.bIsDucking && pPed->GetPedIntelligence()->GetTaskDuck(true))
        pPed->GetPedIntelligence()->GetTaskDuck(true)->ForceStopMove();
    return true;
}

bool CTaskSimpleGunControl::ProcessPed(CPed* pPed)
{
    CTaskSimpleUseGun* pTaskUseGun;
    if (m_bIsFinished)
    {
        if ((pTaskUseGun = pPed->GetPedIntelligence()->GetTaskUseGun()))
            pTaskUseGun->StartCountDown(GUN_CONTROL_FINISH_COUNTDOWN_FRAMES, true);
        if (pPed->m_nPedFlags.bIsDucking && pPed->GetPedIntelligence()->GetTaskDuck(true))
            pPed->GetPedIntelligence()->GetTaskDuck(true)->ForceStopMove();
        return true;
    }
    pPed->SetMoveState(PEDMOVE_STILL);
    int16 nCommand = GCOMMAND_NONE;
    bool bMonitorFiring = false;
    if (m_nFiringTask < FTASK_END)
    {
        if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack() == NULL)
        {
            pPed->GetPedIntelligence()->AddTaskSecondaryAttack(new CTaskSimpleUseGun(m_pTargetEntity, m_vecTargetPos, GCOMMAND_AIM, m_nBurstLength, m_bAimImmediate));
            m_nNextAttackTime = 0;
            m_bFirstTime = false;
            m_bAimImmediate = false;
        }
        else if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() != CTaskTypes::TASK_SIMPLE_USE_GUN)
        {
            pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
            return false;
        }
        else if (m_bFirstTime)
        {
            m_nNextAttackTime = 0;
            m_bFirstTime = false;
            pTaskUseGun = (CTaskSimpleUseGun*)pPed->GetPedIntelligence()->GetTaskSecondaryAttack();
            pTaskUseGun->Reset(pPed, m_pTargetEntity, m_vecTargetPos, GCOMMAND_AIM, m_nBurstLength);
        }
    }
    pTaskUseGun = pPed->GetPedIntelligence()->GetTaskUseGun();
    // silentpatch: cops don't hold a one-handed gun tilted like gangsters
    if ((pPed->GetPedType() >= PEDTYPE_GANG1 && pPed->GetPedType() <= PEDTYPE_DEALER) ||
        (pPed->GetPedType() == PEDTYPE_CRIMINAL && pPed->GetMoveState() == PEDMOVE_STILL && pPed->m_eMoveStateAnim == PEDMOVE_STILL && pTaskUseGun &&
         pTaskUseGun->GetWeaponInfo() && pTaskUseGun->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM)))
    {
        CAnimBlendAssociation* pSpecialIdle = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_GANG_WEAPON_IDLE);
        if (!pSpecialIdle || (pSpecialIdle->GetBlendAmount() < 1.0f && pSpecialIdle->GetBlendDelta() <= 0.0f))
            CAnimManager::BlendAnimation((rw::Clump*)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_GANG_WEAPON_IDLE, 4.0f);
    }
    if (pTaskUseGun)
        m_bBlockedLOS = pTaskUseGun->IsLineOfSightBlocked();
    CWeaponInfo* pWeaponInfo;
    if (pTaskUseGun && pTaskUseGun->GetWeaponInfo())
        pWeaponInfo = pTaskUseGun->GetWeaponInfo();
    else
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    if (pPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING && pWeaponInfo->GetReloadAnim())
        nCommand = GCOMMAND_RELOAD;
    else
    {
        switch (m_nFiringTask)
        {
            case FTASK_AIM:
                nCommand = GCOMMAND_AIM;
                break;
            case FTASK_FIRE_1_BURST:
            case FTASK_FIRE_1_THEN_AIM:
                if (m_nNextAttackTime == 0)
                    nCommand = GCOMMAND_FIREBURST;
                else
                {
                    nCommand = GCOMMAND_AIM;
                    if (m_nFiringTask == FTASK_FIRE_1_BURST)
                        bMonitorFiring = true;
                }
                break;
            case FTASK_FIRE_RANDOM_BURSTS:
                if (CTimer::GetTimeInMilliseconds() >= m_nNextAttackTime)
                {
                    nCommand = GCOMMAND_FIREBURST;
                    m_nNextAttackTime = GUN_CONTROL_NO_ATTACK_TIME;
                    m_nBurstLength = pWeaponInfo->GetWeaponAmmo();
                    if (m_nBurstLength > 1 && pPed->m_nShootRate < GUN_CONTROL_MAX_SHOOT_RATE)
                    {
                        m_nBurstLength = MIN(m_nBurstLength, pPed->m_nShootRate * GUN_CONTROL_BURST_SHOOT_RATE_MULT / GUN_CONTROL_BURST_SHOOT_RATE_DIV);
                        m_nBurstLength = MAX(1, m_nBurstLength - CGeneral::GetRandomNumberInRange(0, 2));
                    }
                    if (pTaskUseGun)
                        pTaskUseGun->SetBurstLength(m_nBurstLength);
                }
                else
                {
                    if (m_nNextAttackTime == GUN_CONTROL_NO_ATTACK_TIME && pTaskUseGun && pTaskUseGun->GetCurrentCommand() != GCOMMAND_FIREBURST)
                        m_nNextAttackTime = 0;
                    nCommand = GCOMMAND_AIM;
                }
                break;
            case FTASK_FIRE_CLIP:
                if (pTaskUseGun && pTaskUseGun->GetCurrentCommand() == GCOMMAND_RELOAD)
                {
                    nCommand = GCOMMAND_END_LEISURE;
                    m_nFiringTask = FTASK_END;
                }
                else
                    nCommand = GCOMMAND_FIREBURST;
                break;
            case FTASK_FIRE_CONTINUOUS:
                nCommand = GCOMMAND_FIREBURST;
                break;
            case FTASK_END:
                nCommand = GCOMMAND_END_LEISURE;
                bMonitorFiring = true;
                break;
        }
    }
    if (m_nDuration > -1)
        m_nDuration = MAX(0, m_nDuration - (int32)CTimer::GetTimeElapsedInMilliseconds());
    if (bMonitorFiring || m_nDuration == 0)
    {
        if (pTaskUseGun == NULL)
            m_bIsFinished = true;
        else if (m_nFiringTask == FTASK_END && pTaskUseGun->GetIsFinished())
            m_bIsFinished = true;
        else if (pTaskUseGun->GetDoneFiring())
        {
            pTaskUseGun->StartCountDown(2, false);
            m_bIsFinished = true;
        }
        if (m_bIsFinished)
        {
            if (pPed->m_nPedFlags.bIsDucking && pPed->GetPedIntelligence()->GetTaskDuck(true))
                pPed->GetPedIntelligence()->GetTaskDuck(true)->ForceStopMove();
            return true;
        }
        if (m_nDuration == 0 && pTaskUseGun)
        {
            m_nFiringTask = FTASK_END;
            pTaskUseGun->ControlGun(pPed, m_pTargetEntity, GCOMMAND_END_LEISURE);
        }
    }
    if (m_nNextAttackTime == 0)
    {
        m_nNextAttackTime = DEFAULT_GUN_ATTACK_PERIOD;
        if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_PROJECTILE)
            m_nNextAttackTime *= 2;
        m_nNextAttackTime = m_nNextAttackTime * CGeneral::GetRandomNumberInRange(GUN_CONTROL_ATTACK_TIME_RAND_MIN, GUN_CONTROL_ATTACK_TIME_RAND_MAX) /
                            (m_fAttackFreq * pPed->m_nShootRate / GUN_CONTROL_SHOOT_RATE_SCALE);
        m_nNextAttackTime += CTimer::GetTimeInMilliseconds();
    }
    bool bMoveBackBecauseOfBlockedPoint = false;
    if (nCommand == GCOMMAND_FIREBURST && CTaskSimpleUseGun::RequirePistolWhip(pPed, m_pTargetEntity))
        nCommand = GCOMMAND_PISTOLWHIP;
    else if ((pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bDuckRightArmBlocked) || (!pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bRightArmBlocked))
    {
        nCommand = GCOMMAND_AIM;
        bMoveBackBecauseOfBlockedPoint = true;
    }
    if (pTaskUseGun)
        pTaskUseGun->ControlGun(pPed, m_pTargetEntity, nCommand);
    if (m_pTargetEntity || m_vecTargetPos.x != 0.0f || m_vecTargetPos.y != 0.0f)
    {
        CVector vecDir;
        if (m_pTargetEntity)
            vecDir = m_pTargetEntity->GetPosition() - pPed->GetPosition();
        else
            vecDir = m_vecTargetPos - pPed->GetPosition();
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
        float fDistSqr = vecDir.MagnitudeSqr();
        if (pTaskUseGun &&
            ((fDistSqr < GUN_CONTROL_MOVE_BACK_RANGE_SQR && (pTaskUseGun->GetCurrentCommand() != GCOMMAND_FIREBURST || pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_MOVEFIRE))) ||
             bMoveBackBecauseOfBlockedPoint) &&
            !pPed->m_nPedFlags.bStayInSamePlace)
        {
            CVector2D vecMove(0.0f, 1.0f);
            pTaskUseGun->ControlGunMove(&vecMove);
        }
        else if (m_pTargetEntity && !pPed->m_nPedFlags.bIgnoreWeaponRange && fDistSqr > pWeaponInfo->GetWeaponRange() * pWeaponInfo->GetWeaponRange())
            m_nDuration = 0;
    }
    return false;
}

void CTaskSimpleGunControl::ChangeFiringTask(int8 nFiringTask, CEntity* pTargetEntity, CVector* pTargetPos, CVector* pMoveTarget)
{
    if (nFiringTask != m_nFiringTask)
    {
        m_nFiringTask = nFiringTask;
        m_nNextAttackTime = 0;
    }
    if (pTargetEntity)
    {
        if (m_pTargetEntity && m_pTargetEntity != pTargetEntity)
            m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
        m_pTargetEntity = pTargetEntity;
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    }
    if (pTargetPos)
        m_vecTargetPos = *pTargetPos;
    if (pMoveTarget)
        m_vecMoveTarget = *pMoveTarget;
}

bool CTaskSimpleSetCharIgnoreWeaponRangeFlag::ProcessPed(CPed* pPed)
{
    pPed->m_nPedFlags.bIgnoreWeaponRange = m_bIgnoreRange;
    return true;
}

CTaskSimpleThrowControl::CTaskSimpleThrowControl(CEntity* pTargetEntity, const CVector* pTargetPos) :
    CTaskSimple(), m_pTargetEntity(pTargetEntity), m_vecTargetPos(0.0f, 0.0f, 0.0f)
{
    m_bIsFinished = false;
    m_bStartedThrowTask = false;

    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    if (pTargetPos)
        m_vecTargetPos = *pTargetPos;
}

CTaskSimpleThrowControl::~CTaskSimpleThrowControl()
{
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
}

bool CTaskSimpleThrowControl::MakeAbortable(CPed* pPed, const int iPriority, const CEvent* pEvent)
{
    if (pPed->GetPedIntelligence()->GetTaskThrow())
        return pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, iPriority, pEvent);
    return true;
}

bool CTaskSimpleThrowControl::ProcessPed(CPed* pPed)
{
    if (m_bIsFinished)
        return true;
    pPed->SetMoveState(PEDMOVE_STILL);

    if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack() == NULL)
    {
        if (m_bStartedThrowTask)
            return true;

        pPed->GetPedIntelligence()->AddTaskSecondaryAttack(new CTaskSimpleThrowProjectile(m_pTargetEntity, m_vecTargetPos));
        m_bStartedThrowTask = true;
    }
    else if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() != CTaskTypes::TASK_SIMPLE_THROW)
    {
        pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        return false;
    }

    CTaskSimpleThrowProjectile* pTaskThrow = pPed->GetPedIntelligence()->GetTaskThrow();
    CVector* pVecTarget = NULL;
    if (m_vecTargetPos != CVector(0.0f, 0.0f, 0.0f))
        pVecTarget = &m_vecTargetPos;

    CVector vecDir;
    if (m_pTargetEntity || pVecTarget)
    {
        if (m_pTargetEntity)
            vecDir = m_pTargetEntity->GetPosition() - pPed->GetPosition();
        else
            vecDir = m_vecTargetPos - pPed->GetPosition();
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
    }

    if (m_bStartedThrowTask && pTaskThrow->ControlThrow(false, NULL, pVecTarget))
        return true;
    return false;
}
