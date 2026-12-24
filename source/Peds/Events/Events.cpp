#include "Events.h"

#include "../../Animation/RpAnimBlend.h"
#include "../../Audio/GlobalSpeechContexts.h"
#include "../../Core/General.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/PedModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Network/LocalPlayer.h"
#include "../../Network/RemotePlayer.h"
#include "../../Vehicles/Automobile.h"
#include "../../Vehicles/Bike.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/2dEffect.h"
#include "../../World/Buildings/Building.h"
#include "../../World/Objects/Object.h"
#include "../../World/Pools.h"
#include "../../World/Weather/Weather.h"
#include "../../World/World.h"
#include "../IK/IKChain.h"
#include "../Input/Pad.h"
#include "../Ped.h"
#include "../PedGeometryAnalyser.h"
#include "../PedIntelligence.h"
#include "../Player.h"
#include "../PlayerPed.h"
#include "../Stats.h"
#include "../Tasks/Task.h"
#include "../Tasks/TaskAnims.h"
#include "../Tasks/TaskAttack.h"
#include "../Tasks/TaskCar.h"
#include "../Tasks/TaskCarAccessories.h"
#include "../Tasks/TaskCarUtils.h"
#include "../Tasks/TaskCollisionResponse.h"
#include "../Tasks/TaskGoTo.h"
#include "../Tasks/TaskTypes.h"
#include "../Wanted.h"
#include "EventGroup.h"
#include "EventHandler.h"
#include "EventTypes.h"

#include <math.h>
// PED_LOCAL_DIR_*, for the hit directions
#include "../Tasks/TaskBasic.h"

const float CEventVehicleCollision::ms_fDamageThresholdSpeed = 0.05f;

float CPedDamageResponseCalculator::ms_fStealthKillDamage = 5555.55f;

static TweakFloat PEDHEALTH_KNOCKDOWN = 15.0f;
static TweakFloat PLAYERPED_KNOCKDOWN_BASIC = 10.0f;
static TweakFloat PLAYERPED_KNOCKDOWN_EXTRA = 10.0f;
static TweakFloat PLAYERPED_HITBREAK_SHORT = 1500.0f;
static TweakFloat PLAYERPED_HITBREAK_LONG = 2500.0f;

static TweakFloat FALL_FORCE_MULT = -0.3f;
static TweakFloat FALL_FORCE_Z_MIN = 3.0f;
static TweakFloat FALL_FORCE_Z_MAX = 5.0f;

static TweakFloat RAMMED_FORCE_MULT = -0.3f;
static TweakFloat RAMMED_FORCE_Z_MIN = 3.0f;
static TweakFloat RAMMED_FORCE_Z_MAX = 5.0f;

static TweakFloat RAMMED_FORCE_MULT_BMX = -0.2f;
static TweakFloat RAMMED_FORCE_Z_MIN_BMX = 3.0f;
static TweakFloat RAMMED_FORCE_Z_MAX_BMX = 6.0f;

CEvent::CEvent() : m_bIsPersistent(false), m_iAccumulatedTime(0) {}

CEvent::~CEvent() {}

void* CEvent::operator new(size_t nSize)
{
    void* mem = CPools::GetEventPool().New();
    return mem;
}

void CEvent::operator delete(void* pVoid)
{
    CPools::GetEventPool().Delete((CEvent*)pVoid);
}

bool CEvent::IsValid(CPed* pPed) const
{
    return m_bIsPersistent || m_iAccumulatedTime <= GetLifeTime();
}

CEventEditableResponse::CEventEditableResponse() : CEvent() {}

CEventEditableResponse::~CEventEditableResponse() {}

CEventVehicleCollision::CEventVehicleCollision(const uint16 nPieceType, const float fImpulseMagnitude, const CVehicle* pVehicle, const CVector& vNormal, const CVector& vPos,
                                               const int iMoveState) :
    CEvent(), m_iPieceType(nPieceType), m_fImpulseMagnitude(fImpulseMagnitude), m_pVehicle((CVehicle*)pVehicle), m_vNormal(vNormal), m_vPos(vPos), m_iMoveState(iMoveState)
{
    if (m_pVehicle)
        REGISTER_REFERENCE(m_pVehicle, (CEntity**)&m_pVehicle);
}

CEventVehicleCollision::~CEventVehicleCollision()
{
    if (m_pVehicle)
        m_pVehicle->CleanUpOldReference((CEntity**)&m_pVehicle);
}

bool CEventVehicleCollision::TakesPriorityOver(const CEvent& otherEvent) const
{
    return true;
}

bool CEventVehicleCollision::AffectsPed(CPed* pPed) const
{
    if (!pPed->IsAlive())
        return false;
    if (!m_pVehicle)
        return false;
    if (pPed->m_nPedFlags.bInVehicle)
        return false;
    if (m_pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        return false;
    const float fDot = -DotProduct(m_vNormal, pPed->GetMatrix().GetForward());
    if (fDot < VEHICLE_COLLISION_MIN_FACING_DOT)
        return false;
    CTask* pTaskActiveSimplest = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
    if (pTaskActiveSimplest && CTask::IsGoToTask(pTaskActiveSimplest))
    {
        CTaskSimpleGoToPoint* pTaskGoTo = (CTaskSimpleGoToPoint*)pTaskActiveSimplest;
        const CVector& vTargetPos = pTaskGoTo->GetTarget();
        const int iSide = CPedGeometryAnalyser::ComputeEntityHitSide(*pPed, *m_pVehicle);
        const int iTargetSide = CPedGeometryAnalyser::ComputeEntityHitSide(vTargetPos, *m_pVehicle);
        if (iSide == iTargetSide)
        {
            if (!m_pVehicle->m_pTowingVehicle && !m_pVehicle->m_pVehicleBeingTowed)
                return false;
            CVector normals[4];
            float dists[4];
            CPedGeometryAnalyser::ComputeEntityBoundingBoxPlanes(pPed->GetPosition().z, *m_pVehicle, normals, dists);
            int s;
            int t1 = 0, p1 = 0;
            for (s = 0; s < 4; s++)
            {
                if (DotProduct(vTargetPos, normals[s]) + dists[s] < 0.0f)
                    t1++;
                if (DotProduct(pPed->GetPosition(), normals[s]) + dists[s] < 0.0f)
                    p1++;
            }
            // the same side of a towing or towed vehicle: still in the way if the target or the ped is inside its
            // box (behind all four planes)
            if (t1 != 4 && p1 != 4)
                return false;
        }
    }
    CTask* pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
    if (pTaskActive)
    {
        if (pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_HIT_PED_WITH_CAR)
        {
            CTaskComplexHitPedWithCar* pTaskComplexHitPedWithCar = (CTaskComplexHitPedWithCar*)pTaskActive;
            if (pTaskComplexHitPedWithCar->GetVehicle() == m_pVehicle)
                return false;
        }
    }
    return true;
}

CPedDamageResponseCalculator::CPedDamageResponseCalculator(const CEntity* pInflictor, const float fRawDamage, const eWeaponType eWeaponUsed, const ePedPieceTypes ePieceType,
                                                           const bool bJumpedOutOfMovingCar) :
    m_pInflictor(pInflictor), m_fRawDamage(fRawDamage), m_eWeaponUsed(eWeaponUsed), m_eHitZone(ePieceType), m_bJumpedOutOfMovingCar(bJumpedOutOfMovingCar)
{}

CPedDamageResponseCalculator::~CPedDamageResponseCalculator() {}

void CPedDamageResponseCalculator::ComputeDamageResponse(CPed* pVictim, CPedDamageResponse& damageResponse, const bool bTriggerPainAudio)
{
    if (damageResponse.m_bDamageCalculated)
        return;
    damageResponse.m_fHealthLost = 0.0f;
    damageResponse.m_fArmourLost = 0.0f;
    damageResponse.m_bKilled = false;
    damageResponse.m_bInstantKill = false;
    damageResponse.m_bDamageCalculated = true;
    damageResponse.m_bAffectsPed = true;
    // sa-mp: damage is reported to / decided by the server
    CLocalPlayer* pLocal = NetLocalPlayer();
    if (pLocal && pLocal->OnPedDamage(pVictim, (CEntity*)m_pInflictor, m_eWeaponUsed, m_fRawDamage, m_eHitZone))
        return;
    AccountForPedDamageStats(pVictim, damageResponse);
    AccountForPedArmour(pVictim, damageResponse);
    ComputeWillKillPed(pVictim, damageResponse, bTriggerPainAudio);
    if (pVictim == FindPlayerPed())
        FindPlayerPed()->AnnoyPlayerPed(false);
    if (damageResponse.m_fHealthLost + damageResponse.m_fArmourLost > 0.0f)
    {
        if (IsBleedingWeapon(pVictim))
            pVictim->BleedingFrames = DAMAGE_BLEEDING_FRAMES;
        if (pVictim == FindPlayerPed())
            CWorld::Players[CWorld::PlayerInFocus].LastTimeEnergyLost = CTimer::GetTimeInMilliseconds();
        pVictim->LastDamagedWeaponType = m_eWeaponUsed;
        if (m_pInflictor)
        {
            pVictim->pLastDamageEntity = (CEntity*)m_pInflictor;
            REGISTER_REFERENCE(pVictim->pLastDamageEntity, &pVictim->pLastDamageEntity);
            pVictim->LastDamagedTime = CTimer::GetTimeInMilliseconds();
        }
    }
}

void CPedDamageResponseCalculator::AccountForPedDamageStats(CPed* pVictim, CPedDamageResponse& damageResponse)
{
    if (pVictim->IsPlayer())
        m_fRawDamage = PLAYER_DAMAGE_MULT * m_fRawDamage;
    else
        m_fRawDamage = pVictim->m_pPedStats->m_fDefendMult * m_fRawDamage;
    if (pVictim && pVictim->IsPlayer() && m_pInflictor && m_pInflictor->GetIsTypePed() && CPedIntelligence::AreFriends(*pVictim, *(CPed*)m_pInflictor))
        m_fRawDamage = CMaths::Min(FRIENDLY_DAMAGE_MAX, m_fRawDamage * FRIENDLY_DAMAGE_MULT);
}

void CPedDamageResponseCalculator::AccountForPedArmour(CPed* pVictim, CPedDamageResponse& damageResponse)
{
    if (pVictim->m_nArmour != 0.0f && m_eWeaponUsed != WEAPONTYPE_DROWNING && m_eWeaponUsed != WEAPONTYPE_FALL)
    {
        if (FindPlayerPed() == pVictim)
            CWorld::Players[CWorld::PlayerInFocus].LastTimeArmourLost = CTimer::GetTimeInMilliseconds();
        if (m_fRawDamage <= pVictim->m_nArmour)
        {
            damageResponse.m_fArmourLost = m_fRawDamage;
            pVictim->m_nArmour -= m_fRawDamage;
            m_fRawDamage = 0.0f;
        }
        else
        {
            m_fRawDamage -= pVictim->m_nArmour;
            damageResponse.m_fArmourLost = pVictim->m_nArmour;
            pVictim->m_nArmour = 0.0f;
        }
    }
}

void CPedDamageResponseCalculator::ComputeWillKillPed(CPed* pVictim, CPedDamageResponse& damageResponse, const bool bTriggerPainAudio)
{
    float fOldHealth = pVictim->m_nHealth;
    // sa-mp: a remote player only reacts, its health is synced and the server decides its death
    if (CRemotePlayer::FindFromPed(pVictim))
    {
        damageResponse.m_bKilled = false;
        damageResponse.m_fHealthLost = MIN(m_fRawDamage, fOldHealth);
        if (bTriggerPainAudio)
            pVictim->Say(m_fRawDamage < PAIN_LOW_MAX_DAMAGE ? CONTEXT_GLOBAL_PAIN_LOW : CONTEXT_GLOBAL_PAIN_HIGH, 0, 1.0f, false, false, false);
        return;
    }
    damageResponse.m_bInstantKill = ComputeWillForceDeath(pVictim, damageResponse);
    if (!damageResponse.m_bInstantKill)
    {
        if (m_eWeaponUsed == WEAPONTYPE_FALL && m_bJumpedOutOfMovingCar)
        {
            damageResponse.m_bKilled = false;
            pVictim->m_nHealth = MAX(FALL_OUT_OF_CAR_MIN_HEALTH, pVictim->m_nHealth - m_fRawDamage);
            damageResponse.m_fHealthLost = fOldHealth - pVictim->m_nHealth;
            if (bTriggerPainAudio)
                pVictim->Say(CONTEXT_GLOBAL_PAIN_LOW, 0, 1.0f, false, false, false);
        }
        else if (!(pVictim->m_nHealth - m_fRawDamage >= 1.0f))
        {
            damageResponse.m_bKilled = true;
            damageResponse.m_fHealthLost = pVictim->m_nHealth;
            pVictim->m_nHealth = 0.0f;
        }
        else
        {
            damageResponse.m_bKilled = false;
            damageResponse.m_fHealthLost = m_fRawDamage;
            pVictim->m_nHealth -= m_fRawDamage;
            if (bTriggerPainAudio)
            {
                if (m_eWeaponUsed == WEAPONTYPE_DROWNING)
                    pVictim->Say(CONTEXT_GLOBAL_PAIN_CJ_DROWNING, 0, 1.0f, false, false, false);
                else
                {
                    if (m_fRawDamage < PAIN_LOW_MAX_DAMAGE && pVictim->m_nHealth > PAIN_LOW_MIN_HEALTH)
                        pVictim->Say(CONTEXT_GLOBAL_PAIN_LOW, 0, 1.0f, false, false, false);
                    else
                        pVictim->Say(CONTEXT_GLOBAL_PAIN_HIGH, 0, 1.0f, false, false, false);
                }
            }
        }
    }
    else
    {
        damageResponse.m_bKilled = true;
        damageResponse.m_fHealthLost = pVictim->m_nHealth;
        pVictim->m_nHealth = 0.0f;
    }
}

CEventDamage::CEventDamage(const CEventDamage& src) : CEventEditableResponse()
{
    From(src);
}

bool CPedDamageResponseCalculator::ComputeWillForceDeath(CPed* pVictim, CPedDamageResponse& damageResponse)
{
    bool bWillForceDeath = false;
    if (pVictim->m_nPedFlags.bNoCriticalHits)
        return false;
    switch (m_eWeaponUsed)
    {
        case WEAPONTYPE_KATANA:
            if (m_pInflictor && m_pInflictor->GetIsTypePed() && ((CPed*)m_pInflictor)->IsPlayer())
            {
                CPed* pPed = (CPed*)m_pInflictor;
                if (pPed->GetPedIntelligence()->GetTaskFighting() && pPed->GetPedIntelligence()->GetTaskFighting()->GetCurrentCombo() == MCOMBO_SWORD &&
                    ((pPed->GetPedIntelligence()->GetTaskFighting()->GetCurrentMove() == MATTACK_3 && (CGeneral::GetRandomNumber() & 1)) || !(CGeneral::GetRandomNumber() & 7)))
                    bWillForceDeath = true;
            }
            break;
        case WEAPONTYPE_PISTOL:
        case WEAPONTYPE_PISTOL_SILENCED:
        case WEAPONTYPE_DESERT_EAGLE:
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_SAWNOFF_SHOTGUN:
        case WEAPONTYPE_SPAS12_SHOTGUN:
        case WEAPONTYPE_MICRO_UZI:
        case WEAPONTYPE_MP5:
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
        case WEAPONTYPE_TEC9:
        case WEAPONTYPE_COUNTRYRIFLE:
        case WEAPONTYPE_SNIPERRIFLE:
        case WEAPONTYPE_MINIGUN:
        case WEAPONTYPE_UZI_DRIVEBY:
        {
            int nExpHitChance;
            if (pVictim->IsPlayer() || pVictim->m_nPedFlags.bNoCriticalHits)
                nExpHitChance = 1;
            else if (m_eWeaponUsed == WEAPONTYPE_SNIPERRIFLE || m_eWeaponUsed == WEAPONTYPE_COUNTRYRIFLE)
                nExpHitChance = 0;
            else
                nExpHitChance = CGeneral::GetRandomNumber() & 7;
            if (((!(pVictim->IsPlayer()) && (m_pInflictor && m_pInflictor->GetIsTypePed() && ((CPed*)m_pInflictor)->IsPlayer())) &&
                 (((CPed*)m_pInflictor)->GetPlayerData()->m_nTargetBone == BONETAG_HEAD || ((CPed*)m_pInflictor)->GetPlayerData()->m_bFreeAiming)) ||
                nExpHitChance == 0)
            {
                if (m_eHitZone == PED_SPHERE_HEAD)
                    bWillForceDeath = true;
            }
            break;
        }
        case WEAPONTYPE_GRENADE:
        case WEAPONTYPE_ROCKETLAUNCHER:
        case WEAPONTYPE_ROCKETLAUNCHER_HS:
        case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
        case WEAPONTYPE_EXPLOSION:
            if (!pVictim->IsPlayer() && !pVictim->m_nPedFlags.bInVehicle && m_fRawDamage + 1.0f > pVictim->m_nHealth)
                bWillForceDeath = true;
            break;
        default:
            break;
    }
    return bWillForceDeath;
}

bool CPedDamageResponseCalculator::IsBleedingWeapon(CPed* pVictim)
{
    if (pVictim->IsPlayer())
        return false;
    if (m_eWeaponUsed == WEAPONTYPE_KNIFE || m_eWeaponUsed == WEAPONTYPE_KATANA || m_eWeaponUsed == WEAPONTYPE_CHAINSAW)
        return true;
    return false;
}

CEventDamage::CEventDamage(CEntity* pInflictor, const uint32 nTime, const eWeaponType eWeaponUsed, const ePedPieceTypes eHitZone, const uint8 iPedHitDir,
                           const bool bJumpedOutOfMovingCar, const bool bDamagedInVehicle) :
    CEventEditableResponse(), m_pInflictor(pInflictor), m_nDamageTime(nTime), m_eWeaponUsed(eWeaponUsed), m_eHitZone(eHitZone), m_iPedHitDir(iPedHitDir),
    m_bJumpedOutOfMovingCar(bJumpedOutOfMovingCar), m_bFallDown(false), m_bAnimAdded(false), m_nAnimGroup(ANIM_STD_PED), m_nAnimId(ANIM_STD_NUM), // no damage anim chosen yet
    m_fAnimBlendSpeed(8.0f), m_fAnimPlaySpeed(1.0f), m_bWitnessedInVehicle(bDamagedInVehicle), m_bStealthMode(false)
{
    if (m_pInflictor)
        REGISTER_REFERENCE(m_pInflictor, &m_pInflictor);
    m_bWitnessedInVehicle = true;
}

CEventDamage::~CEventDamage()
{
    if (m_pInflictor)
        m_pInflictor->CleanUpOldReference(&m_pInflictor);
}

CEvent* CEventDamage::CloneEditable() const
{
    CEventDamage* pEvent = new CEventDamage(*this);
    pEvent->m_nAnimId = m_nAnimId;
    pEvent->m_bStealthMode = m_bStealthMode;
    return pEvent;
}

CEventDamage& CEventDamage::operator=(const CEventDamage& src)
{
    From(src);
    return *this;
}

void CEventDamage::From(const CEventDamage& src)
{
    m_pInflictor = src.m_pInflictor;
    if (m_pInflictor)
        REGISTER_REFERENCE(m_pInflictor, &m_pInflictor);
    m_nDamageTime = src.m_nDamageTime;
    m_eWeaponUsed = src.m_eWeaponUsed;
    m_eHitZone = src.m_eHitZone;
    m_iPedHitDir = src.m_iPedHitDir;
    m_bJumpedOutOfMovingCar = src.m_bJumpedOutOfMovingCar;
    m_pedDamageResponse = src.m_pedDamageResponse;
    m_nAnimGroup = src.m_nAnimGroup;
    m_nAnimId = src.m_nAnimId;
    m_fAnimBlendSpeed = src.m_fAnimBlendSpeed;
    m_fAnimPlaySpeed = src.m_fAnimPlaySpeed;
    m_bAnimAdded = src.m_bAnimAdded;
    m_bFallDown = src.m_bFallDown;
    m_bWitnessedInVehicle = src.m_bWitnessedInVehicle;
    m_bStealthMode = src.m_bStealthMode;
}

CEntity* CEventDamage::GetSourceEntity() const
{
    if (m_pInflictor && m_pInflictor->GetType() == ENTITY_TYPE_VEHICLE && ((CVehicle*)m_pInflictor)->pDriver)
        return ((CVehicle*)m_pInflictor)->pDriver;
    return m_pInflictor;
}

// a stealth kill only alerts the group if a member can see the killer (lit) in front of them; bAccept is what's
// returned
bool CEventDamage::AffectsPed(CPed* pPed) const
{
    if (m_pedDamageResponse.m_bDamageCalculated && !m_pedDamageResponse.m_bAffectsPed)
        return true;
    if (!pPed->IsAlive())
        return false;
    if (pPed == FindPlayerPed() && !FindPlayerPed()->GetPlayerData()->bCanBeDamaged)
        return false;
    if (m_eWeaponUsed == WEAPONTYPE_DROWNING && !pPed->m_nPedFlags.bDrownsInWater)
        return false;
    if (pPed == FindPlayerPed() && CWorld::Players[CWorld::PlayerInFocus].FireProof && (m_eWeaponUsed == WEAPONTYPE_MOLOTOV || m_eWeaponUsed == WEAPONTYPE_FLAMETHROWER))
        return false;
    if (pPed->m_nPhysicalFlags.bOnlyDamagedByPlayer && GetSourceEntity() != FindPlayerPed() && m_eWeaponUsed != WEAPONTYPE_DROWNING && m_eWeaponUsed != WEAPONTYPE_EXPLOSION &&
        pPed->m_nHealth > 0.0f)
        return false;
    if (pPed->m_nPedFlags.bHasBulletProofVest && CWeaponInfo::GetWeaponInfo(m_eWeaponUsed, WEAPONSKILL_STD)->GetWeaponFireType() == FIRETYPE_INSTANT_HIT &&
        (m_eHitZone == PED_SPHERE_CHEST || m_eHitZone == PED_SPHERE_MIDSECTION))
        return false;
    bool bRespondsToWeapon = pPed->CanPhysicalBeDamaged(m_eWeaponUsed, NULL);
    if (m_eWeaponUsed == WEAPONTYPE_FALL)
    {
        if (pPed->m_nPhysicalFlags.bNotDamagedByCollisions || pPed->m_pAttachToEntity)
            bRespondsToWeapon = false;
        else if (pPed->m_nHealth > 0.0f && pPed->GetPedIntelligence()->GetTaskJetPack())
            bRespondsToWeapon = false;
    }
    return bRespondsToWeapon;
}

bool CEventDamage::TakesPriorityOver(const CEvent& otherEvent) const
{
    if (otherEvent.GetEventType() == CEventTypes::EVENT_IN_WATER && HasKilledPed())
        return true;
    if (otherEvent.GetEventType() == CEventTypes::EVENT_ON_FIRE && HasKilledPed())
        return true;
    if (otherEvent.GetEventType() == CEventTypes::EVENT_KNOCK_OFF_BIKE && HasKilledPed())
        return true;
    if (m_pInflictor && m_pInflictor->GetIsTypePed() && ((CPed*)m_pInflictor)->IsPlayer() && otherEvent.GetEventType() == CEventTypes::EVENT_DAMAGE)
    {
        const CEntity* pOtherEventSource = otherEvent.GetSourceEntity();
        if (pOtherEventSource != m_pInflictor)
            return true;
        if (HasKilledPed())
            return true;
        return CEvent::TakesPriorityOver(otherEvent);
    }
    if (otherEvent.GetEventType() == CEventTypes::EVENT_DAMAGE && GetSourceEntity() != otherEvent.GetSourceEntity())
        return true;
    else
        return CEvent::TakesPriorityOver(otherEvent);
}

void CEventDamage::ProcessDamage(CPed* pPed) const
{
    int iBodyPartToRemove = 0;
    ComputeBodyPartToRemove(iBodyPartToRemove);
    if (iBodyPartToRemove)
        pPed->RemoveBodyPart(iBodyPartToRemove, m_iPedHitDir);
}

void CEventDamage::ComputeBodyPartToRemove(int& iBodyPartToRemove) const
{
    iBodyPartToRemove = 0;
    switch (m_eWeaponUsed)
    {
        case WEAPONTYPE_UNARMED:
        case WEAPONTYPE_BRASSKNUCKLE:
        case WEAPONTYPE_GOLFCLUB:
        case WEAPONTYPE_NIGHTSTICK:
        case WEAPONTYPE_KNIFE:
        case WEAPONTYPE_BASEBALLBAT:
        case WEAPONTYPE_SHOVEL:
        case WEAPONTYPE_POOL_CUE:
        case WEAPONTYPE_KATANA:
        case WEAPONTYPE_CHAINSAW:
        case WEAPONTYPE_DILDO1:
        case WEAPONTYPE_DILDO2:
        case WEAPONTYPE_VIBE1:
        case WEAPONTYPE_VIBE2:
        case WEAPONTYPE_FLOWERS:
        case WEAPONTYPE_CANE:
        case WEAPONTYPE_PARACHUTE:
            if (m_pedDamageResponse.m_bInstantKill)
                iBodyPartToRemove = PED_HEAD;
            break;
        // empty cases; the values are a guess (any value the switch sends to its default will do)
        case WEAPONTYPE_PISTOL:
        case WEAPONTYPE_PISTOL_SILENCED:
            break;
        case WEAPONTYPE_DESERT_EAGLE:
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_SAWNOFF_SHOTGUN:
        case WEAPONTYPE_SPAS12_SHOTGUN:
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
        case WEAPONTYPE_COUNTRYRIFLE:
        case WEAPONTYPE_SNIPERRIFLE:
        case WEAPONTYPE_MINIGUN:
            if (m_pedDamageResponse.m_bInstantKill)
            {
                switch (m_eHitZone)
                {
                    case PED_SPHERE_HEAD:
                        iBodyPartToRemove = PED_HEAD;
                        break;
                    case PED_SPHERE_UPPERARM_L:
                        iBodyPartToRemove = PED_UPPERARML;
                        break;
                    case PED_SPHERE_UPPERARM_R:
                        iBodyPartToRemove = PED_UPPERARMR;
                        break;
                    case PED_SPHERE_LEG_L:
                        iBodyPartToRemove = PED_UPPERLEGL;
                        break;
                    case PED_SPHERE_LEG_R:
                        iBodyPartToRemove = PED_UPPERLEGR;
                        break;
                    default:
                        break;
                }
            }
            break;
        case WEAPONTYPE_GRENADE:
        case WEAPONTYPE_ROCKETLAUNCHER:
        case WEAPONTYPE_ROCKETLAUNCHER_HS:
        case WEAPONTYPE_EXPLOSION:
            if (m_pedDamageResponse.m_bInstantKill)
            {
                int bodyParts[5] = {PED_UPPERARML, PED_UPPERLEGR, PED_HEAD, PED_UPPERARMR, PED_UPPERLEGL};
                iBodyPartToRemove = bodyParts[CGeneral::GetRandomNumberInRange(0, 5)];
            }
            break;
        default:
            break;
    }
}

CEventDeath::CEventDeath(const bool bHasDrowned) : CEvent(), m_bHasDrowned(bHasDrowned)
{
    m_iTimeOfDeath = CTimer::GetTimeInMilliseconds();
}

CEventDeath::CEventDeath(const bool bHasDrowned, const int iTimeOfDeath) : CEvent(), m_bHasDrowned(bHasDrowned), m_iTimeOfDeath(iTimeOfDeath) {}

void CEventDamage::ComputeDeathAnim(CPed* pPed, bool bAtGenerateEventStage)
{
    m_nAnimGroup = ANIM_STD_PED;
    m_nAnimId = ANIM_STD_KO_FRONT;
    m_fAnimBlendSpeed = 4.0f;
    m_fAnimPlaySpeed = 1.0f;
    float fKnockDownForce = 0.0f;

    if (pPed->m_nPedFlags.bInVehicle)
    {
        m_nAnimId = ANIM_STD_NUM;
        return;
    }
    if (bAtGenerateEventStage && pPed->GetPedIntelligence()->GetTaskActive() &&
        !pPed->GetPedIntelligence()->GetTaskActive()->MakeAbortable(pPed, CTask::ABORT_PRIORITY_URGENT, this))
    {
        m_nAnimId = ANIM_STD_NUM;
        return;
    }
    if (m_eWeaponUsed == WEAPONTYPE_DROWNING || (pPed->m_nPhysicalFlags.bIsInWater && !pPed->GetIsStanding()))
    {
        m_nAnimId = ANIM_STD_DROWN;
        return;
    }
    CTaskSimpleFight* pTaskFight = NULL;
    if (m_pInflictor && m_pInflictor->GetIsTypePed())
        pTaskFight = ((CPed*)m_pInflictor)->GetPedIntelligence()->GetTaskFighting();
    CVector vecHeadPos(0.0f, 0.0f, 0.0f);
    pPed->GetBonePosition(vecHeadPos, BONETAG_HEAD, false);
    if (vecHeadPos.z < pPed->GetPosition().z - 0.2f && pPed->GetPedIntelligence()->GetTaskActiveSimplest() &&
        (pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL ||
         pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GET_UP))
    {
        m_bFallDown = true;
        if (RpAnimBlendClumpGetFirstAssociation((rw::Clump*)pPed->m_pRwObject, ABA_FLAG_USER4))
            m_nAnimId = ANIM_STD_HIT_FLOOR_FRONT;
        else
            m_nAnimId = ANIM_STD_HIT_FLOOR;
        return;
    }
    if (m_iPedHitDir == PED_LOCAL_DIR_FRONT && pTaskFight && pTaskFight->GetHitFallFlagSet() && pTaskFight->GetCurrentCombo() >= MCOMBO_UNARMED_1 &&
        pTaskFight->GetCurrentMove() <= MATTACK_3)
    {
        m_nAnimGroup = pTaskFight->GetAnimGroup();
        m_nAnimId = (AnimationId)(ANIM_MELEE_HIT_1 + pTaskFight->GetCurrentMove());
        m_fAnimBlendSpeed = 16.0f;
        fKnockDownForce = 1.0f;
    }
    else
    {
        switch (m_eWeaponUsed)
        {
            case WEAPONTYPE_UNARMED:
            case WEAPONTYPE_BRASSKNUCKLE:
            case WEAPONTYPE_NIGHTSTICK:
            case WEAPONTYPE_CHAINSAW:
            case WEAPONTYPE_PARACHUTE:
                fKnockDownForce = 0.5f;
                goto Melee;
            case WEAPONTYPE_GOLFCLUB:
            case WEAPONTYPE_BASEBALLBAT:
            case WEAPONTYPE_SHOVEL:
            case WEAPONTYPE_POOL_CUE:
            case WEAPONTYPE_KATANA:
            case WEAPONTYPE_DILDO1:
                fKnockDownForce = 1.5f;
                goto Melee;
            case WEAPONTYPE_KNIFE:
            case WEAPONTYPE_DILDO2:
            case WEAPONTYPE_VIBE1:
            case WEAPONTYPE_VIBE2:
            case WEAPONTYPE_FLOWERS:
            case WEAPONTYPE_CANE:
            Melee:
                if (m_pedDamageResponse.m_bInstantKill)
                {
                    m_nAnimId = ANIM_STD_KO_SHOT_FACE;
                    fKnockDownForce = 0.0f;
                }
                else
                {
                    switch (m_iPedHitDir)
                    {
                        case PED_LOCAL_DIR_FRONT:
                            m_nAnimId = ANIM_STD_HIGHIMPACT_FRONT;
                            break;
                        case PED_LOCAL_DIR_LEFT:
                            m_nAnimId = ANIM_STD_HIGHIMPACT_LEFT;
                            break;
                        case PED_LOCAL_DIR_BACK:
                            m_nAnimId = ANIM_STD_HIGHIMPACT_BACK;
                            break;
                        case PED_LOCAL_DIR_RIGHT:
                            m_nAnimId = ANIM_STD_HIGHIMPACT_RIGHT;
                            break;
                    }
                }
                if (m_pInflictor && m_pInflictor->GetIsTypePed() && ((CPed*)m_pInflictor)->GetPlayerData())
                {
                    if (((CPed*)m_pInflictor)->GetPlayerData()->m_bAdrenaline)
                        fKnockDownForce *= 5.0f;
                    else
                        fKnockDownForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_FIGHT_DAMAGE);
                }
                break;
            case WEAPONTYPE_DESERT_EAGLE:
                fKnockDownForce = 1.0f;
                goto Gun;
            case WEAPONTYPE_SHOTGUN:
            case WEAPONTYPE_SAWNOFF_SHOTGUN:
            case WEAPONTYPE_SPAS12_SHOTGUN:
            case WEAPONTYPE_MINIGUN:
                fKnockDownForce = 2.0f;
                goto Gun;
            case WEAPONTYPE_AK47:
            case WEAPONTYPE_M4:
                fKnockDownForce = 0.5f;
                goto Gun;
            case WEAPONTYPE_PISTOL:
            case WEAPONTYPE_PISTOL_SILENCED:
            case WEAPONTYPE_MICRO_UZI:
            case WEAPONTYPE_MP5:
            case WEAPONTYPE_TEC9:
            case WEAPONTYPE_COUNTRYRIFLE:
            case WEAPONTYPE_SNIPERRIFLE:
            case WEAPONTYPE_UZI_DRIVEBY:
            Gun:
                if (m_pedDamageResponse.m_bInstantKill)
                {
                    m_nAnimId = ANIM_STD_KO_FRONT;
                    fKnockDownForce = 0.0f;
                }
                else if (fKnockDownForce > 0.0f)
                {
                    switch (m_iPedHitDir)
                    {
                        case PED_LOCAL_DIR_FRONT:
                            m_nAnimId = ANIM_STD_HIGHIMPACT_FRONT;
                            break;
                        case PED_LOCAL_DIR_LEFT:
                            m_nAnimId = ANIM_STD_HIGHIMPACT_LEFT;
                            break;
                        case PED_LOCAL_DIR_BACK:
                            m_nAnimId = ANIM_STD_HIGHIMPACT_BACK;
                            break;
                        case PED_LOCAL_DIR_RIGHT:
                            m_nAnimId = ANIM_STD_HIGHIMPACT_RIGHT;
                            break;
                    }
                }
                else
                    m_nAnimId = ANIM_STD_KO_FRONT;
                break;
            case WEAPONTYPE_TEARGAS:
            case WEAPONTYPE_MOLOTOV:
            case WEAPONTYPE_FLAMETHROWER:
            case WEAPONTYPE_SPRAYCAN:
            case WEAPONTYPE_EXTINGUISHER:
                m_nAnimId = ANIM_STD_KO_FRONT;
                break;
            case WEAPONTYPE_GRENADE:
            case WEAPONTYPE_ROCKETLAUNCHER:
            case WEAPONTYPE_ROCKETLAUNCHER_HS:
            case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
            case WEAPONTYPE_EXPLOSION:
                switch (m_iPedHitDir)
                {
                    case PED_LOCAL_DIR_FRONT:
                        m_nAnimId = ANIM_STD_HIGHIMPACT_FRONT;
                        break;
                    case PED_LOCAL_DIR_LEFT:
                        m_nAnimId = ANIM_STD_HIGHIMPACT_LEFT;
                        break;
                    case PED_LOCAL_DIR_BACK:
                        m_nAnimId = ANIM_STD_HIGHIMPACT_BACK;
                        break;
                    case PED_LOCAL_DIR_RIGHT:
                        m_nAnimId = ANIM_STD_HIGHIMPACT_RIGHT;
                        break;
                }
                break;
            case WEAPONTYPE_FALL:
                m_nAnimId = ANIM_STD_KO_BACK;
                break;
            case WEAPONTYPE_RAMMEDBYCAR:
            case WEAPONTYPE_RUNOVERBYCAR:
                switch (m_iPedHitDir)
                {
                    case PED_LOCAL_DIR_BACK:
                        if (m_eHitZone == PED_SPHERE_UPPERARM_L)
                            m_nAnimId = ANIM_STD_SPINFORWARD_LEFT;
                        else if (m_eHitZone == PED_SPHERE_UPPERARM_R)
                            m_nAnimId = ANIM_STD_SPINFORWARD_RIGHT;
                        else
                            m_nAnimId = ANIM_STD_HIGHIMPACT_FRONT;
                        break;
                    case PED_LOCAL_DIR_LEFT:
                        m_nAnimId = ANIM_STD_HIGHIMPACT_LEFT;
                        break;
                    case PED_LOCAL_DIR_FRONT:
                        if (m_eHitZone == PED_SPHERE_UPPERARM_L)
                            m_nAnimId = ANIM_STD_SPINFORWARD_LEFT;
                        else if (m_eHitZone == PED_SPHERE_UPPERARM_R)
                            m_nAnimId = ANIM_STD_SPINFORWARD_RIGHT;
                        else
                            m_nAnimId = ANIM_STD_HIGHIMPACT_BACK;
                        break;
                    case PED_LOCAL_DIR_RIGHT:
                        m_nAnimId = ANIM_STD_HIGHIMPACT_RIGHT;
                        break;
                }
                break;
            case WEAPONTYPE_DROWNING:
                m_nAnimId = ANIM_STD_DROWN;
                break;
            default:
                break;
        }
    }
    if (fKnockDownForce > 0.0f && m_pInflictor)
    {
        CVector2D vec2DPedDist(m_pInflictor->GetPosition().x - pPed->GetPosition().x, m_pInflictor->GetPosition().y - pPed->GetPosition().y);
        vec2DPedDist.Normalise();
        pPed->SetIsStanding(false);
        pPed->SetWasStanding(false);
        vec2DPedDist *= -5.0f * fKnockDownForce;
        pPed->ApplyMoveForce(CVector(vec2DPedDist.x, vec2DPedDist.y, 5.0f));
    }
}

void CEventDamage::ComputeDamageAnim(CPed* pPed, bool bAtGenerateEventStage)
{
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponUsed, WEAPONSKILL_STD);
        if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE && m_eWeaponUsed != WEAPONTYPE_UNARMED && m_eWeaponUsed != WEAPONTYPE_BRASSKNUCKLE &&
            m_eWeaponUsed != WEAPONTYPE_PARACHUTE)
            m_bFallDown = true;
        else if (pWeaponInfo->GetWeaponDamage() > KNOCKDOWN_WEAPON_DAMAGE)
            m_bFallDown = true;
        m_nAnimId = ANIM_STD_NUM;
        return;
    }
    eMoveState moveState = pPed->GetMoveState();
    bool bShotgun = m_eWeaponUsed == WEAPONTYPE_SPAS12_SHOTGUN || m_eWeaponUsed == WEAPONTYPE_SHOTGUN || m_eWeaponUsed == WEAPONTYPE_SAWNOFF_SHOTGUN ||
                    m_eWeaponUsed == WEAPONTYPE_DESERT_EAGLE || m_eWeaponUsed == WEAPONTYPE_COUNTRYRIFLE;
    if (pPed->m_nPedFlags.bUpperBodyDamageAnimsOnly)
        bShotgun = false;
    float fMeleeStrengthMult = 1.0f;
    float fMeleeKnockDownHealth = PEDHEALTH_KNOCKDOWN;
    float fApplyForceMult = 0.0f;
    CTaskSimpleFight* pTaskFight = NULL;
    CTaskSimpleUseGun* pTaskUseGun = NULL;
    if (m_pInflictor && m_pInflictor->GetIsTypePed())
    {
        pTaskFight = ((CPed*)m_pInflictor)->GetPedIntelligence()->GetTaskFighting();
        if (!pTaskFight)
            pTaskUseGun = ((CPed*)m_pInflictor)->GetPedIntelligence()->GetTaskUseGun();
        if (((CPed*)m_pInflictor)->GetPlayerData())
        {
            if (((CPed*)m_pInflictor)->GetPlayerData()->m_bAdrenaline)
                fMeleeStrengthMult = 2.0f;
            else
            {
                fMeleeStrengthMult = 0.5f + 0.5f * CStats::GetFatAndMuscleModifier(STAT_MODIFIER_FIGHT_DAMAGE);
                fMeleeKnockDownHealth = PLAYERPED_KNOCKDOWN_EXTRA * 0.5f + PLAYERPED_KNOCKDOWN_BASIC;
            }
        }
    }
    CVector vecHeadPos(0.0f, 0.0f, 0.0f);
    pPed->GetBonePosition(vecHeadPos, BONETAG_HEAD, false);
    CTask* pTaskSimplest = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
    if (vecHeadPos.z < pPed->GetPosition().z && !pPed->IsPlayer() && pTaskSimplest &&
        (pTaskSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL || pTaskSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_GET_UP))
    {
        m_bFallDown = true;
        if (RpAnimBlendClumpGetFirstAssociation((rw::Clump*)pPed->m_pRwObject, ABA_FLAG_USER4))
            m_nAnimId = ANIM_STD_HIT_FLOOR_FRONT;
        else
            m_nAnimId = ANIM_STD_HIT_FLOOR;
    }
    else if (m_eHitZone == PED_SPHERE_CHEST)
    {
        bool bWeaponKnockDown = false;
        if (pTaskUseGun && pTaskUseGun->GetCurrentCommand() == GCOMMAND_PISTOLWHIP)
        {
            if (m_iPedHitDir)
                bWeaponKnockDown = true;
            if (pPed->IsPlayer())
                bWeaponKnockDown = false;
        }
        else if (bShotgun && !pPed->IsPlayer())
            bWeaponKnockDown = true;
        if (pPed->m_nPedFlags.bUpperBodyDamageAnimsOnly || pPed->m_nPedFlags.bIsDucking || pPed->m_pAttachToEntity || !bWeaponKnockDown || !m_pInflictor)
        {
            if (m_eWeaponUsed < WEAPONTYPE_CHAINSAW && pPed->m_nHealth < fMeleeKnockDownHealth)
            {
                m_bFallDown = true;
                fApplyForceMult = fMeleeStrengthMult * 5.0f;
            }
            else if (m_eWeaponUsed == WEAPONTYPE_FALL && m_pInflictor && m_pInflictor->GetIsTypeObject())
                m_bFallDown = true;
            else if (pTaskFight && pTaskFight->GetCurrentMove() == MATTACK_MOVING && !pPed->IsPlayer() && pPed->GetMoveState() > PEDMOVE_WALK)
                m_bFallDown = true;
        }
        else
        {
            m_bFallDown = true;
            fApplyForceMult = 5.0f;
        }
    }
    bool bDoFallForce = false;
    if (m_bFallDown && !(m_iPedHitDir == PED_LOCAL_DIR_FRONT && pTaskFight && (pTaskFight->GetHitFallFlagSet() || pTaskFight->GetNoHitFallFlagSet())))
        bDoFallForce = true;
    else
    {
        m_bFallDown = false;
        if (m_iPedHitDir == PED_LOCAL_DIR_FRONT && pTaskFight && pTaskFight->GetCurrentCombo() >= MCOMBO_UNARMED_1 && pTaskFight->GetCurrentMove() <= MATTACK_3)
        {
            m_nAnimGroup = pTaskFight->GetAnimGroup();
            m_nAnimId = (AnimationId)(ANIM_MELEE_HIT_1 + pTaskFight->GetCurrentMove());
            m_fAnimBlendSpeed = 16.0f;
            if (pTaskFight->GetHitFallFlagSet())
                m_bFallDown = true;
        }
        else if (m_iPedHitDir == PED_LOCAL_DIR_FRONT && pTaskUseGun && pTaskUseGun->GetCurrentCommand() == GCOMMAND_PISTOLWHIP)
        {
            m_nAnimGroup = CTaskSimpleFight::m_aComboData[0].nAnimGroup;
            m_nAnimId = ANIM_MELEE_HIT_2;
            m_fAnimBlendSpeed = 16.0f;
        }
        else if (m_eWeaponUsed >= WEAPONTYPE_PISTOL && m_eWeaponUsed <= WEAPONTYPE_COUNTRYRIFLE && (!bShotgun || pPed->IsPlayer()) &&
                 ((pPed->IsPlayer() && !bShotgun) || moveState > PEDMOVE_STILL || pPed->m_nPedFlags.bIsDucking || pPed->m_nPedFlags.bUpperBodyDamageAnimsOnly))
        {
            m_nAnimGroup = ANIM_STD_PED;
            m_fAnimBlendSpeed = 8.0f;
            m_nAnimId = (AnimationId)(ANIM_STD_HITBYGUN_FRONT + m_iPedHitDir);
            if (pPed->IsPlayer())
            {
                if (CTimer::GetTimeInMilliseconds() > pPed->GetPlayerData()->m_nHitAnimDelayTimer && pPed->GetPedState() != PED_DRIVING)
                {
                    if (m_eWeaponUsed == WEAPONTYPE_M4)
                        pPed->GetPlayerData()->m_nHitAnimDelayTimer = CTimer::GetTimeInMilliseconds() + PLAYERPED_HITBREAK_LONG;
                    else
                        pPed->GetPlayerData()->m_nHitAnimDelayTimer = CTimer::GetTimeInMilliseconds() + PLAYERPED_HITBREAK_SHORT;
                }
                else
                    m_nAnimId = ANIM_STD_NUM;
            }
        }
        else
        {
            bool bSkipAnim = false;
            if (pPed->IsPlayer() && m_eWeaponUsed >= WEAPONTYPE_PISTOL)
            {
                if (CTimer::GetTimeInMilliseconds() <= pPed->GetPlayerData()->m_nHitAnimDelayTimer || pPed->GetPedState() == PED_DRIVING)
                    bSkipAnim = true;
                else
                    pPed->GetPlayerData()->m_nHitAnimDelayTimer = CTimer::GetTimeInMilliseconds() + PLAYERPED_HITBREAK_LONG;
            }
            if (bSkipAnim)
                m_nAnimId = ANIM_STD_NUM;
            else
            {
                if (m_eWeaponUsed >= WEAPONTYPE_PISTOL && m_eWeaponUsed <= WEAPONTYPE_LAST_WEAPONTYPE)
                {
                    AnimationId currAnimId = (AnimationId)-1;
                    CEvent* pCurrEvent = pPed->GetPedIntelligence()->GetCurrentEvent();
                    if (pCurrEvent && pCurrEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
                        currAnimId = ((CEventDamage*)pCurrEvent)->m_nAnimId;
                    if (m_eHitZone == PED_SPHERE_UPPERARM_L)
                    {
                        if (m_iPedHitDir == PED_LOCAL_DIR_BACK)
                            m_nAnimId = ANIM_STD_DAM_ARML_B;
                        else if (m_iPedHitDir == PED_LOCAL_DIR_LEFT)
                            m_nAnimId = ANIM_STD_DAM_ARML_L;
                        else
                            m_nAnimId = ANIM_STD_DAM_ARML_F;
                        while (m_nAnimId == currAnimId)
                            m_nAnimId = (AnimationId)(ANIM_STD_DAM_ARML_B + CGeneral::GetRandomNumberInRange(0, 3));
                    }
                    else if (m_eHitZone == PED_SPHERE_UPPERARM_R)
                    {
                        if (m_iPedHitDir == PED_LOCAL_DIR_BACK)
                            m_nAnimId = ANIM_STD_DAM_ARMR_B;
                        else if (m_iPedHitDir == PED_LOCAL_DIR_RIGHT)
                            m_nAnimId = ANIM_STD_DAM_ARMR_R;
                        else
                            m_nAnimId = ANIM_STD_DAM_ARMR_F;
                        while (m_nAnimId == currAnimId)
                            m_nAnimId = (AnimationId)(ANIM_STD_DAM_ARMR_B + CGeneral::GetRandomNumberInRange(0, 3));
                    }
                    else if (m_eHitZone == PED_SPHERE_LEG_L)
                    {
                        if (m_iPedHitDir == PED_LOCAL_DIR_BACK)
                            m_nAnimId = ANIM_STD_DAM_LEGL_B;
                        else if (m_iPedHitDir == PED_LOCAL_DIR_LEFT)
                            m_nAnimId = ANIM_STD_DAM_LEGL_L;
                        else
                            m_nAnimId = ANIM_STD_DAM_LEGL_F;
                        while (m_nAnimId == currAnimId)
                            m_nAnimId = (AnimationId)(ANIM_STD_DAM_LEGL_B + CGeneral::GetRandomNumberInRange(0, 3));
                    }
                    else if (m_eHitZone == PED_SPHERE_LEG_R)
                    {
                        if (m_iPedHitDir == PED_LOCAL_DIR_BACK)
                            m_nAnimId = ANIM_STD_DAM_LEGR_B;
                        else if (m_iPedHitDir == PED_LOCAL_DIR_RIGHT)
                            m_nAnimId = ANIM_STD_DAM_LEGR_R;
                        else
                            m_nAnimId = ANIM_STD_DAM_LEGR_F;
                        while (m_nAnimId == currAnimId)
                            m_nAnimId = (AnimationId)(ANIM_STD_DAM_LEGR_B + CGeneral::GetRandomNumberInRange(0, 3));
                    }
                    else if (m_eHitZone == PED_SPHERE_CHEST || m_eHitZone == PED_SPHERE_MIDSECTION)
                    {
                        if (m_iPedHitDir == PED_LOCAL_DIR_FRONT)
                            m_nAnimId = ANIM_STD_DAM_STOMACH_F;
                        else if (m_iPedHitDir == PED_LOCAL_DIR_LEFT)
                            m_nAnimId = ANIM_STD_DAM_STOMACH_L;
                        else if (m_iPedHitDir == PED_LOCAL_DIR_BACK)
                            m_nAnimId = ANIM_STD_DAM_STOMACH_B;
                        else if (m_iPedHitDir == PED_LOCAL_DIR_RIGHT)
                            m_nAnimId = ANIM_STD_DAM_STOMACH_R;
                        while (m_nAnimId == currAnimId)
                            m_nAnimId = (AnimationId)(ANIM_STD_DAM_STOMACH_B + CGeneral::GetRandomNumberInRange(0, 4));
                    }
                    else
                        m_nAnimId = (AnimationId)(ANIM_STD_HIT_FRONT + m_iPedHitDir);
                }
                else
                {
                    m_nAnimId = (AnimationId)(ANIM_STD_HIT_FRONT + m_iPedHitDir);
                    if (m_iPedHitDir == PED_LOCAL_DIR_FRONT && GetDamageApplied() > 20.0f)
                        m_nAnimId = ANIM_STD_HIT_WALK;
                    else if (m_iPedHitDir == PED_LOCAL_DIR_BACK && m_eWeaponUsed <= WEAPONTYPE_CANE)
                        m_nAnimId = ANIM_STD_HIT_BEHIND;
                }
            }
        }
    }
    if (bAtGenerateEventStage && pPed->GetPedIntelligence()->GetTaskActive() &&
        !pPed->GetPedIntelligence()->GetTaskActive()->MakeAbortable(pPed, CTask::ABORT_PRIORITY_URGENT, this))
    {
        m_nAnimGroup = ANIM_STD_PED;
        m_nAnimId = ANIM_DOOR_OPENLEFT;
        m_bFallDown = false;
    }
    if (m_bFallDown && bDoFallForce)
    {
        m_nAnimId = (AnimationId)(ANIM_STD_HIGHIMPACT_FRONT + m_iPedHitDir);
        if (fApplyForceMult > 0.0f)
        {
            CVector2D vec2DPedDist(m_pInflictor->GetPosition().x - pPed->GetPosition().x, m_pInflictor->GetPosition().y - pPed->GetPosition().y);
            vec2DPedDist.Normalise();
            pPed->SetIsStanding(false);
            pPed->SetWasStanding(false);
            pPed->ApplyMoveForce(CVector(-fApplyForceMult * vec2DPedDist.x, -fApplyForceMult * vec2DPedDist.y, 5.0f));
        }
    }
}

bool CEventDeath::AffectsPed(CPed* pPed) const
{
    return true;
}

CEventDeath::~CEventDeath() {}

CEventKnockOffBike::CEventKnockOffBike() :
    CEvent(), m_pVehicle(NULL), m_fCollisionImpulse(0.0f), m_fPedDamage(0.0f), m_eWeaponUsed(0), m_nDirn(0), m_nDownTime(0), m_pDraggingPed(NULL), m_bWasDriver(false),
    m_nExitDoor(0)
{}

CEventKnockOffBike::CEventKnockOffBike(CVehicle* pVehicle, const CVector& vecSpeed, const CVector& vecNorm, float fImpulse, float fPedDamage, eWeaponType nWeaponType, int8 nDirn,
                                       const int nDownTime, CPed* pDraggingPed, const bool bWasDriver, const bool bForce) :
    CEvent(), m_pVehicle(pVehicle), m_vecColSpeed(vecSpeed), m_vecColNormal(vecNorm), m_fCollisionImpulse(fImpulse), m_fPedDamage(fPedDamage), m_eWeaponUsed(nWeaponType),
    m_nDirn(nDirn), m_nDownTime(nDownTime), m_pDraggingPed(pDraggingPed), m_bWasDriver(bWasDriver), m_bForce(bForce), m_nExitDoor(0)
{
    if (m_pVehicle)
        REGISTER_REFERENCE(m_pVehicle, (CEntity**)&m_pVehicle);
    if (m_pDraggingPed)
        REGISTER_REFERENCE(m_pDraggingPed, (CEntity**)&m_pDraggingPed);
}

CEventKnockOffBike::CEventKnockOffBike(const CEventKnockOffBike& src)
{
    From(src);
}

CEventKnockOffBike& CEventKnockOffBike::operator=(const CEventKnockOffBike& src)
{
    From(src);
    return *this;
}

void CEventKnockOffBike::From(const CEventKnockOffBike& src)
{
    m_pVehicle = src.m_pVehicle;
    m_vecColSpeed = src.m_vecColSpeed;
    m_vecColNormal = src.m_vecColNormal;
    m_fCollisionImpulse = src.m_fCollisionImpulse;
    m_fPedDamage = src.m_fPedDamage;
    m_eWeaponUsed = src.m_eWeaponUsed;
    m_nDirn = src.m_nDirn;
    m_nDownTime = src.m_nDownTime;
    m_pDraggingPed = src.m_pDraggingPed;
    m_bWasDriver = src.m_bWasDriver;
    m_nExitDoor = src.m_nExitDoor;
    if (m_pVehicle)
        REGISTER_REFERENCE(m_pVehicle, (CEntity**)&m_pVehicle);
    if (m_pDraggingPed)
        REGISTER_REFERENCE(m_pDraggingPed, (CEntity**)&m_pDraggingPed);
}

CEventKnockOffBike::~CEventKnockOffBike()
{
    if (m_pVehicle)
        m_pVehicle->CleanUpOldReference((CEntity**)&m_pVehicle);
    if (m_pDraggingPed)
        CLEAN_UP_REFERENCE(m_pDraggingPed, (CEntity**)&m_pDraggingPed);
}

bool CEventKnockOffBike::AffectsPed(CPed* pPed) const
{
    if (!pPed->IsAlive())
        return false;
    if (pPed->m_nPedFlags.CantBeKnockedOffBike == KNOCKOFFBIKE_NEVER && !m_bForce)
        return false;
    if (m_pVehicle && (m_pVehicle->pDriver == pPed || m_pVehicle->pPassengers[0] == pPed || m_pVehicle->pPassengers[1] == pPed || m_pVehicle->pPassengers[2] == pPed))
    {
        if (m_pVehicle->pDriver == pPed)
            m_bWasDriver = true;
        return true;
    }
    return false;
}

void CEventKnockOffBike::SetPedOutCar(CPed* pPed)
{
    m_nExitDoor = CAR_DOOR_LF;
    if (m_pVehicle->pDriver == pPed)
        m_nExitDoor = CAR_DOOR_LF;
    else if (m_pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        m_nExitDoor = CAR_DOOR_LR;
    else if (m_pVehicle->pPassengers[0] == pPed)
        m_nExitDoor = CAR_DOOR_RF;
    else if (m_pVehicle->pPassengers[1] == pPed)
        m_nExitDoor = CAR_DOOR_LR;
    else if (m_pVehicle->pPassengers[2] == pPed)
        m_nExitDoor = CAR_DOOR_RR;
    CTaskSimpleCarSetPedOut taskSetPedOut(m_pVehicle, m_nExitDoor, true);
    taskSetPedOut.SetKnockedOffBike();
    taskSetPedOut.ProcessPed(pPed);
    CCarEnterExit::RemoveCarSitAnim(*pPed);
}

AnimationId CEventKnockOffBike::CalcForcesAndAnims(CPed* pPed)
{
    AnimationId nAnim = ANIM_STD_KO_FRONT;
    float fColForceMult = pPed->m_fMass / m_pVehicle->m_fMass;
    int8 nContactWheels = 0;
    if (m_pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        nContactWheels = ((CBike*)m_pVehicle)->nNoOfContactWheels;
    else if (m_pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        nContactWheels = ((CAutomobile*)m_pVehicle)->nNoOfContactWheels;
    switch (m_eWeaponUsed)
    {
        case WEAPONTYPE_FALL:
            pPed->SetMoveSpeed(m_vecColSpeed);
            pPed->ApplyMoveForce(FALL_FORCE_MULT * fColForceMult * m_fCollisionImpulse * m_vecColNormal.x, FALL_FORCE_MULT * fColForceMult * m_fCollisionImpulse * m_vecColNormal.y,
                                 CGeneral::GetRandomNumberInRange(FALL_FORCE_Z_MIN, FALL_FORCE_Z_MAX));
            pPed->m_pNOCollisionVehicle = m_pVehicle;
            switch (m_nDirn)
            {
                case 0:
                    nAnim = ANIM_STD_HIGHIMPACT_BACK;
                    break;
                case 1:
                    nAnim = ANIM_STD_SPINFORWARD_RIGHT;
                    break;
                case 2:
                    nAnim = ANIM_STD_BIKE_FALLBACK;
                    break;
                case 3:
                    nAnim = ANIM_STD_SPINFORWARD_LEFT;
                    break;
            }
            if (nContactWheels == 0)
                pPed->m_nPedFlags.bKnockedOffBike = true;
            break;
        case WEAPONTYPE_RAMMEDBYCAR:
        {
            pPed->SetMoveSpeed(m_vecColSpeed);
            float fForceMult = RAMMED_FORCE_MULT;
            if (m_pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX)
                fForceMult = RAMMED_FORCE_MULT_BMX;
            pPed->ApplyMoveForce(fForceMult * fColForceMult * m_fCollisionImpulse * m_vecColNormal.x, fForceMult * fColForceMult * m_fCollisionImpulse * m_vecColNormal.y, 0.0f);
            float fZMin = m_pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX ? RAMMED_FORCE_Z_MIN_BMX : RAMMED_FORCE_Z_MIN;
            float fZMax = m_pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX ? RAMMED_FORCE_Z_MAX_BMX : RAMMED_FORCE_Z_MAX;
            pPed->m_vecMoveSpeed.z += CGeneral::GetRandomNumberInRange(fZMin, fZMax) / 70.0f;
            pPed->m_pNOCollisionVehicle = m_pVehicle;
            switch (m_nDirn)
            {
                case 0:
                    nAnim = ANIM_STD_HIGHIMPACT_BACK;
                    break;
                case 1:
                    nAnim = ANIM_STD_SPINFORWARD_RIGHT;
                    break;
                case 2:
                    nAnim = ANIM_STD_HIGHIMPACT_FRONT;
                    break;
                case 3:
                    nAnim = ANIM_STD_SPINFORWARD_LEFT;
                    break;
            }
            pPed->m_nPedFlags.bKnockedOffBike = true;
            break;
        }
        case WEAPONTYPE_UNARMED:
        case WEAPONTYPE_UNIDENTIFIED:
            pPed->SetMoveSpeed(m_vecColSpeed);
            nAnim = ANIM_STD_NUM;
            pPed->m_pNOCollisionVehicle = m_pVehicle;
            break;
        case WEAPONTYPE_DROWNING:
            // the vehicle's horizontal speed, scaled down
            pPed->SetMoveSpeed(0.2f * m_pVehicle->m_vecMoveSpeed);
            pPed->m_vecMoveSpeed.z = 0.0f;
            nAnim = ANIM_STD_FALL;
            pPed->m_pNOCollisionVehicle = m_pVehicle;
            break;
        default:
            switch (m_nDirn)
            {
                case 0:
                    nAnim = ANIM_STD_BIKE_FALLBACK;
                    if (m_pVehicle->m_vecMoveSpeed.MagnitudeSqr() < 0.09f)
                        pPed->ApplyMoveForce(-6.0f * m_pVehicle->GetMatrix().GetForward() + 5.0f * m_pVehicle->GetMatrix().GetUp());
                    pPed->m_pNOCollisionVehicle = m_pVehicle;
                    break;
                case 1:
                case 2:
                    if (m_pVehicle->m_vecMoveSpeed.MagnitudeSqr() > 0.09f)
                    {
                        nAnim = ANIM_STD_HIGHIMPACT_LEFT;
                        pPed->SetMoveSpeed(m_pVehicle->m_vecMoveSpeed * 0.3f);
                        pPed->ApplyMoveForce(6.0f * m_pVehicle->GetMatrix().GetRight() + 5.0f * m_pVehicle->GetMatrix().GetUp());
                    }
                    else
                    {
                        nAnim = ANIM_STD_SPINFORWARD_LEFT;
                        pPed->SetMoveSpeed(m_pVehicle->m_vecMoveSpeed);
                        pPed->ApplyMoveForce(8.0f * m_pVehicle->GetMatrix().GetRight() + 4.0f * m_pVehicle->GetMatrix().GetUp());
                    }
                    break;
                case 3:
                    if (m_pVehicle->m_vecMoveSpeed.MagnitudeSqr() > 0.09f)
                    {
                        nAnim = ANIM_STD_HIGHIMPACT_RIGHT;
                        pPed->SetMoveSpeed(m_pVehicle->m_vecMoveSpeed * 0.3f);
                        pPed->ApplyMoveForce(-6.0f * m_pVehicle->GetMatrix().GetRight() + 5.0f * m_pVehicle->GetMatrix().GetUp());
                    }
                    else
                    {
                        nAnim = ANIM_STD_SPINFORWARD_RIGHT;
                        pPed->SetMoveSpeed(m_pVehicle->m_vecMoveSpeed);
                        pPed->ApplyMoveForce(-8.0f * m_pVehicle->GetMatrix().GetRight() + 4.0f * m_pVehicle->GetMatrix().GetUp());
                    }
                    break;
            }
            break;
    }
    return nAnim;
}

bool CEventKnockOffBike::SetPedSafePosition(CPed* pPed)
{
    if (m_pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike*)m_pVehicle)->RideAnimData.m_fLeanAngle = 0.0f;
        ((CBike*)m_pVehicle)->m_bLeanMatrix = false;
        pPed->SetPedPositionInCar();
    }
    if (m_pVehicle->GetMatrix().GetUp().z < 0.0f)
        pPed->m_fDesiredHeading = CGeneral::LimitRadianAngle(m_pVehicle->GetHeading() + PI);
    else
        pPed->m_fDesiredHeading = m_pVehicle->GetHeading();
    pPed->m_fCurrentHeading = pPed->m_fDesiredHeading;
    pPed->SetHeading(pPed->m_fCurrentHeading);
    if (m_pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE && !m_bWasDriver)
    {
        float fDotProd = DotProduct(m_pVehicle->GetMatrix().GetForward(), pPed->GetMatrix().GetForward());
        float fMovePassenger = (1.0f - CMaths::Abs(fDotProd)) * 0.8f;
        pPed->SetPosition(pPed->GetPosition() - fMovePassenger * pPed->GetMatrix().GetForward());
    }
    bool bFoundSafePos = true;
    bool bAllowNodes = false;
    if (pPed->GetHealth() <= 0.0f || m_pDraggingPed)
        bAllowNodes = true;
    CWorld::pIgnoreEntity = m_pVehicle;
    pPed->m_pNOCollisionVehicle = m_pVehicle;
    CVector vecOriginalPos = pPed->GetPosition();
    if (pPed->TestCollision(false) || !CWorld::GetIsLineOfSightClear(m_pVehicle->GetPosition(), pPed->GetPosition(), true, false, false, true, false, false, false))
    {
        pPed->GetMatrix().tz += 0.6f;
        if (pPed->TestCollision(false) || !CWorld::GetIsLineOfSightClear(m_pVehicle->GetPosition(), pPed->GetPosition(), true, false, false, true, false, false, false))
        {
            pPed->SetPosition(vecOriginalPos);
            pPed->GetMatrix().tz -= 0.6f;
            if (pPed->TestCollision(false) || !CWorld::GetIsLineOfSightClear(m_pVehicle->GetPosition(), pPed->GetPosition(), true, false, false, true, false, false, false))
            {
                bFoundSafePos = pPed->PositionPedOutOfCollision(m_nExitDoor, m_pVehicle, bAllowNodes);
            }
        }
        if (bFoundSafePos)
            pPed->m_pNOCollisionVehicle = m_pVehicle;
    }
    else if (m_eWeaponUsed == WEAPONTYPE_RAMMEDBYCAR)
    {
        pPed->GetMatrix().tz += 0.5f;
        if (pPed->TestCollision(false) || !CWorld::GetIsLineOfSightClear(m_pVehicle->GetPosition(), pPed->GetPosition(), true, false, false, true, false, false, false))
            pPed->SetPosition(vecOriginalPos);
    }
    if (bFoundSafePos)
    {
        pPed->m_nPedFlags.bKnockedOffBike = true;
        if (pPed->m_pGroundPhysical)
        {
            pPed->m_pGroundPhysical->CleanUpOldReference((CEntity**)&pPed->m_pGroundPhysical);
            pPed->m_pGroundPhysical = NULL;
        }
        pPed->m_nPedFlags.bIsStanding = false;
        pPed->SetWasStanding(false);
    }
    CWorld::pIgnoreEntity = NULL;
    return bFoundSafePos;
}

CEventScriptCommand::CEventScriptCommand(const int iTaskPriority, CTask* pTask, const bool bAcceptWhenDead) :
    CEvent(), m_iTaskPriority(iTaskPriority), m_pTask(pTask), m_bAcceptWhenDead(bAcceptWhenDead)
{}

CEventScriptCommand::~CEventScriptCommand()
{
    delete m_pTask;
}

CEvent* CEventScriptCommand::Clone() const
{
    CTask* p = CloneScriptTask();
    return new CEventScriptCommand(m_iTaskPriority, p, m_bAcceptWhenDead);
}

CTask* CEventScriptCommand::CloneScriptTask() const
{
    CTask* p = NULL;
    if (m_pTask)
        p = m_pTask->Clone();
    return p;
}

bool CEventScriptCommand::IsValid(CPed* pPed) const
{
    if (!pPed)
        return CEvent::IsValid(pPed);
    return pPed->IsAlive();
}

bool CEventScriptCommand::AffectsPed(CPed* pPed) const
{
    return pPed->IsAlive() || m_bAcceptWhenDead;
}

int CEventScriptCommand::GetEventPriority() const
{
    if (m_bAcceptWhenDead)
        return E_PRIORITY_MAX;
    else if (m_pTask)
    {
        if (m_pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_NAMED_ANIM && ((CTaskSimpleRunNamedAnim*)m_pTask)->GetIsDontInterrupt())
            return E_PRIORITY_SCRIPT_COMMAND_SP;
        else if (m_pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_DIE)
            return E_PRIORITY_SCRIPT_COMMAND_SP;
        else if (m_pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_SWIM)
            return E_PRIORITY_SCRIPT_COMMAND_SP;
        else if (m_pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE)
            return E_PRIORITY_SCRIPT_COMMAND_SP;
        else if (m_pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_DIE)
            return E_PRIORITY_SCRIPT_COMMAND_SP;
    }
    return E_PRIORITY_SCRIPT_COMMAND;
}

bool CEventScriptCommand::TakesPriorityOver(const CEvent& otherEvent) const
{
    if (m_bAcceptWhenDead && otherEvent.GetEventType() == CEventTypes::EVENT_DEATH)
        return true;
    else if (m_bAcceptWhenDead && otherEvent.GetEventType() == CEventTypes::EVENT_DAMAGE)
        return true;
    else
        return CEvent::TakesPriorityOver(otherEvent);
}

bool CEventInAir::AffectsPed(CPed* pPed) const
{
    CTask* pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
    if (pTaskActive &&
        (pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_USE_SWAT_ROPE || pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_DIVE_FROM_ATTACHED_ENTITY_AND_GET_UP ||
         pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_IN_AIR_AND_LAND))
        return false;
    CTask* pTaskActiveSimplest = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
    if (pTaskActiveSimplest && pTaskActiveSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL)
        return false;
    if (pPed->GetDamageEntity())
        return false;
    if (!pPed->GetUsesCollision())
        return false;
    if (pPed->m_pAttachToEntity)
        return false;
    if (!CPedGeometryAnalyser::IsInAir(*pPed))
        return false;
    if (!pPed->IsAlive())
        return false;
    return true;
}

CEventInAir::CEventInAir() : CEvent() {}

CEventInAir::~CEventInAir() {}

CEventVehicleDied::CEventVehicleDied(CVehicle* pDeadVehicle) : CEvent(), m_pDeadVehicle(pDeadVehicle), m_bLeavingVehicle(false)
{
    REGISTER_REFERENCE(m_pDeadVehicle, (CEntity**)&m_pDeadVehicle);
}

CEventVehicleDied::~CEventVehicleDied()
{
    if (m_pDeadVehicle)
        m_pDeadVehicle->CleanUpOldReference((CEntity**)&m_pDeadVehicle);
}

bool CEventVehicleDied::AffectsPed(CPed* pPed) const
{
    if (!pPed->IsAlive())
        return false;
    if (!m_bLeavingVehicle)
        m_bLeavingVehicle = pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR) != NULL;
    if (!m_bLeavingVehicle && !pPed->m_nPedFlags.bInVehicle)
        return false;
    if (!m_pDeadVehicle)
        return false;
    if (pPed->m_pMyVehicle != m_pDeadVehicle)
        return false;
    return true;
}

bool CEventOnFire::AffectsPed(CPed* pPed) const
{
    if (!pPed->m_pFire)
        return false;
    if (pPed->m_nPhysicalFlags.bNotDamagedByFlames)
        return false;
    // already responding to the fire (in the partial-anim slot)
    CTask* pTaskActive = pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim();
    if (pTaskActive)
    {
        const int iTaskType = pTaskActive->GetTaskType();
        if (iTaskType == CTaskTypes::TASK_SIMPLE_PLAYER_ON_FIRE)
            return false;
    }
    if (pPed->IsAlive())
        return true;
    return false;
}

CEventHitByWaterCannon::CEventHitByWaterCannon(const CVector& vPos, const CVector& vVel) : CEvent(), m_vPos(vPos), m_vVel(vVel) {}

CEventHitByWaterCannon::~CEventHitByWaterCannon() {}

bool CEventHitByWaterCannon::AffectsPed(CPed* pPed) const
{
    if (!pPed->IsAlive())
        return false;
    CTask* pTask = pPed->GetPedIntelligence()->GetTaskActive();
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP)
        return false;
    return true;
}

CEventInWater::CEventInWater(float fBuoyancyFraction) : CEvent(), m_fBuoyancyFraction(fBuoyancyFraction) {}

CEventInWater::~CEventInWater() {}

bool CEventInWater::AffectsPed(CPed* pPed) const
{
    CTask* pTask = pPed->GetPedIntelligence()->GetTaskActive();
    if (!pPed->IsPlayer() && pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_IN_WATER)
        return false;
    return pPed->IsAlive() ? true : false;
}

bool CEventInWater::TakesPriorityOver(const CEvent& otherEvent) const
{
    if (otherEvent.GetEventType() == CEventTypes::EVENT_KNOCK_OFF_BIKE || otherEvent.GetEventType() == CEventTypes::EVENT_DAMAGE ||
        (otherEvent.GetEventType() == CEventTypes::EVENT_STUCK_IN_AIR && m_fBuoyancyFraction > 1.0f))
        return true;
    return CEvent::TakesPriorityOver(otherEvent);
}

CEventStuckInAir::CEventStuckInAir(CPed* pPed) : CEvent(), m_pPed(pPed)
{
    if (m_pPed)
        REGISTER_REFERENCE(m_pPed, (CEntity**)&m_pPed);
}

CEventStuckInAir::~CEventStuckInAir()
{
    if (m_pPed)
        m_pPed->CleanUpOldReference((CEntity**)&m_pPed);
}

bool CEventStuckInAir::AffectsPed(CPed* pPed) const
{
    if (pPed->GetIsStanding())
        return false;
    return pPed->GetPedIntelligence()->IsPedStuckInAir();
}

bool CEventStuckInAir::TakesPriorityOver(const CEvent& otherEvent) const
{
    if (otherEvent.GetEventPriority() < 74 && otherEvent.GetEventType() != CEventTypes::EVENT_STUCK_IN_AIR)
        return true;
    return CEvent::TakesPriorityOver(otherEvent);
}

int CEventStuckInAir::GetEventPriority() const
{
    if (m_pPed && m_pPed->GetPedIntelligence()->GetCurrentEventType() != CEventTypes::EVENT_STUCK_IN_AIR && m_pPed->GetPedIntelligence()->GetNumEventsInQueue() > 1)
        return E_PRIORITY_MAX;
    return E_PRIORITY_STUCK_IN_AIR;
}

CEventCarUpsideDown::CEventCarUpsideDown(CVehicle* pVehicle) : CEvent(), m_pVehicle(pVehicle)
{
    if (m_pVehicle)
        REGISTER_REFERENCE(m_pVehicle, (CEntity**)&m_pVehicle);
}

CEventCarUpsideDown::~CEventCarUpsideDown()
{
    // The original registers the reference again here instead of cleaning it up (a bug in the game).
    if (m_pVehicle)
        REGISTER_REFERENCE(m_pVehicle, (CEntity**)&m_pVehicle);
}

bool CEventCarUpsideDown::AffectsPed(CPed* pPed) const
{
    if (pPed->IsPlayer())
        return false;
    if (!pPed->m_nPedFlags.bGetOutUpsideDownCar || !pPed->m_nPedFlags.bInVehicle)
        return false;
    if (!pPed->m_pMyVehicle || pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        return false;
    if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_QUADBIKE)
        return false;
    if (pPed->IsAlive())
        return true;
    return false;
}

bool CEventEscalator::AffectsPed(CPed* pPed) const
{
    if (!pPed->IsAlive())
        return false;
    if (pPed->IsPlayer())
        return false;
    return pPed->m_pEntityStandingOn && (pPed->m_pEntityStandingOn->GetModelIndex() == MODEL_ESC_STEP || pPed->m_pEntityStandingOn->GetModelIndex() == MODEL_ESC_STEP8);
}

bool CEventEscalator::TakesPriorityOver(const CEvent& otherEvent) const
{
    if (otherEvent.GetEventType() != GetEventType())
        return true;
    return false;
}
