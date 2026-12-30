#include "EventHandler.h"

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimManager.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Audio/GlobalSpeechContexts.h"
#include "../../Collision/ColModel.h"
#include "../../Core/General.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/PedModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Vehicles/Bike.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/Weapon.h"
#include "../../World/Buildings/Building.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Scene/Effects/Fx.h"
#include "../../World/World.h"
#include "../IK/IKChain.h"
#include "../Ped.h"
#include "../PedGeometryAnalyser.h"
#include "../PedIntelligence.h"
#include "../PedTaskRecord.h"
#include "../Player.h"
#include "../PlayerPed.h"
#include "../Route.h"
#include "../Tasks/Task.h"
#include "../Tasks/TaskAnims.h"
#include "../Tasks/TaskAttack.h"
#include "../Tasks/TaskBasic.h"
#include "../Tasks/TaskCar.h"
#include "../Tasks/TaskCollisionResponse.h"
#include "../Tasks/TaskGoTo.h"
#include "../Tasks/TaskJumpFall.h"
#include "../Tasks/TaskSecondary.h"
#include "../Tasks/TaskTypes.h"
#include "../Wanted.h"
#include "EventTypes.h"
#include "Events.h"

CEventHandlerHistory::~CEventHandlerHistory()
{
    Flush();
}

void CEventHandlerHistory::Flush()
{
    ClearAllEvents();

    if (m_pStoredEventActive)
    {
        delete m_pStoredEventActive;
        m_pStoredEventActive = NULL;
    }
}

void CEventHandlerHistory::StoreActiveEvent()
{
    if (m_pStoredEventActive)
    {
        delete m_pStoredEventActive;
    }
    m_pStoredEventActive = m_pCurrentEventActive;
    m_storeTimer.Set(CTimer::GetTimeInMilliseconds(), 2000);
}

void CEventHandlerHistory::TickStoredEvent(CPed* pPed)
{
    if (m_pStoredEventActive)
    {
        if (m_pCurrentEventPassive == NULL)
        {
            m_pCurrentEventActive = m_pStoredEventActive;
            m_pStoredEventActive = NULL;
        }
    }
}

void CEventHandlerHistory::RecordCurrentEvent(CPed* pPed, const CEvent& rCurrentEvent)
{
    if (rCurrentEvent.GetEventType() == CEventTypes::EVENT_SCRIPT_COMMAND)
    {
        return;
    }

    if (!CEventHandler::IsTemporaryEvent(rCurrentEvent))
    {
        if (m_pCurrentEventActive)
        {
            delete m_pCurrentEventActive;
        }
        m_pCurrentEventActive = rCurrentEvent.Clone();
        if (m_pStoredEventActive)
        {
            delete m_pStoredEventActive;
        }
        m_pStoredEventActive = NULL;
        if (m_pCurrentEventPassive)
        {
            delete m_pCurrentEventPassive;
        }
        m_pCurrentEventPassive = NULL;
    }
    else
    {
        if (m_pCurrentEventActive)
        {
            StoreActiveEvent();
            m_pCurrentEventActive = NULL;
        }
        if (m_pCurrentEventPassive)
        {
            delete m_pCurrentEventPassive;
        }
        m_pCurrentEventPassive = rCurrentEvent.Clone();
    }
}

void CEventHandlerHistory::ClearAllEvents()
{
    ClearTempEvent();
    ClearNonTempEvent();
}

void CEventHandlerHistory::ClearTempEvent()
{
    if (m_pCurrentEventPassive)
        delete m_pCurrentEventPassive;
    m_pCurrentEventPassive = NULL;
}

void CEventHandlerHistory::ClearNonTempEvent()
{
    if (m_pCurrentEventActive)
        delete m_pCurrentEventActive;
    m_pCurrentEventActive = NULL;
}

CEvent* CEventHandlerHistory::GetCurrentEvent() const
{
    if (m_pCurrentEventPassive)
    {
        return m_pCurrentEventPassive;
    }
    else if (m_pCurrentEventActive)
    {
        return m_pCurrentEventActive;
    }
    return NULL;
}

bool CEventHandlerHistory::TakesPriorityOverCurrentEvent(const CEvent& newEvent)
{
    if (m_pCurrentEventActive)
    {
        return newEvent.TakesPriorityOver(*m_pCurrentEventActive);
    }
    else if (m_pCurrentEventPassive)
    {
        if (CEventHandler::IsTemporaryEvent(newEvent))
        {
            return newEvent.TakesPriorityOver(*m_pCurrentEventPassive);
        }
        else
        {
            return newEvent.TakesPriorityOver(*m_pCurrentEventPassive) && (!m_pStoredEventActive || newEvent.TakesPriorityOver(*m_pStoredEventActive));
        }
    }
    else
    {
        return true;
    }
}

CEventHandler::CEventHandler(CPed* pPed) : m_pPed(pPed)
{
    ResetResponse();
}

CEventHandler::~CEventHandler() {}

int CEventHandler::GetCurrentEventType() const
{
    int iCurrentEvent = -1;
    const CEvent* pEvent = m_history.GetCurrentEvent();
    if (pEvent)
    {
        iCurrentEvent = pEvent->GetEventType();
    }
    return iCurrentEvent;
}

void CEventHandler::SetEventResponseTask(const CEvent& event) const
{
    CPedIntelligence* pPedIntelligence = m_pPed->GetPedIntelligence();
    if (m_pTaskPhysResponse)
    {
        pPedIntelligence->AddTaskPhysResponse(m_pTaskPhysResponse, true);
    }
    if (m_pTaskEventResponse)
    {
        if (IsTemporaryEvent(event))
        {
            pPedIntelligence->AddTaskEventResponseTemp(m_pTaskEventResponse, false);
        }
        else
        {
            pPedIntelligence->AddTaskEventResponseTemp(NULL, false);
            pPedIntelligence->AddTaskEventResponseNonTemp(m_pTaskEventResponse, false);
        }
    }
    if (m_pTaskSecondaryAim)
    {
        if (pPedIntelligence->GetTaskSecondaryAttack())
        {
            pPedIntelligence->GetTaskSecondaryAttack()->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_URGENT, NULL);
        }
        pPedIntelligence->AddTaskSecondaryAttack(m_pTaskSecondaryAim);
    }
    if (m_pTaskSecondarySay)
    {
        pPedIntelligence->AddTaskSecondarySay(m_pTaskSecondarySay);
    }
    if (m_pTaskSecondaryPartialAnim)
    {
        pPedIntelligence->AddTaskSecondaryPartialAnim(m_pTaskSecondaryPartialAnim);
    }
}

void CEventHandler::HandleEvents()
{
    m_history.TickStoredEvent(m_pPed);

    CPedIntelligence* pPedIntelligence = m_pPed->GetPedIntelligence();
    CTask* pAbortedTaskEventResponse = m_history.GetAbortedTask();
    CTask* pTaskEventResponse = pPedIntelligence->GetTaskEventResponse();
    CTask* pTempTaskEventResponse = pPedIntelligence->GetTempTaskEventResponse();
    CTask* pNonTempTaskEventResponse = pPedIntelligence->GetNonTempTaskEventResponse();
    CEvent* pHighestPriorityEvent = pPedIntelligence->GetHighestPriorityEvent();
    pPedIntelligence->TickEvents();

    if (pAbortedTaskEventResponse)
    {
        if (pTaskEventResponse == NULL)
        {
            m_history.RecordAbortedTask(NULL);
        }
        else if (pAbortedTaskEventResponse == pTaskEventResponse)
        {
            m_history.RecordAbortedTask(pTaskEventResponse);
        }
        else
        {
            m_history.RecordAbortedTask(NULL);
        }
    }

    if (pTempTaskEventResponse == NULL && pNonTempTaskEventResponse == NULL)
    {
        m_history.RecordAbortedTask(NULL);
    }
    if (pTempTaskEventResponse == NULL)
    {
        m_history.ClearTempEvent();
    }
    if (pNonTempTaskEventResponse == NULL)
    {
        m_history.ClearNonTempEvent();
    }

    if (pHighestPriorityEvent && pHighestPriorityEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
    {
        m_pPed->SetIsStatic(false);
    }

    if (pHighestPriorityEvent == NULL)
    {
        if (pTaskEventResponse == NULL)
        {
            m_history.RecordAbortedTask(NULL);
            m_history.ClearAllEvents();
        }
    }
    else if (m_history.GetCurrentEvent() && !m_history.GetCurrentEvent()->CanBeInterruptedBySameEvent() &&
             m_history.GetCurrentEvent()->GetEventType() == pHighestPriorityEvent->GetEventType())
    {
        pPedIntelligence->RemoveEvent(pHighestPriorityEvent);
        pPedIntelligence->RemoveInvalidEvents(false);
        pPedIntelligence->ReorganiseEvents();
        pHighestPriorityEvent = NULL;
        if (pTaskEventResponse == NULL)
        {
            m_history.RecordAbortedTask(NULL);
            m_history.ClearAllEvents();
        }
    }
    else
    {
        if (m_history.TakesPriorityOverCurrentEvent(*pHighestPriorityEvent))
        {
            bool bReadyForNewTask = true;
            CTask* pTaskActive = pPedIntelligence->GetTaskActive();
            if (pTaskActive && pTaskActive->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_URGENT, pHighestPriorityEvent) == false)
            {
                bReadyForNewTask = false;
            }
            if (bReadyForNewTask == true)
            {
                pPedIntelligence->StopTimers(pHighestPriorityEvent);
            }

            if (pTaskEventResponse == NULL)
            {
                if (pAbortedTaskEventResponse == NULL)
                {
                    if (bReadyForNewTask == false)
                    {
                        pHighestPriorityEvent->UnTick();
                    }
                    else
                    {
                        ComputeEventResponseTask(pHighestPriorityEvent, NULL);
                        if (m_pTaskEventResponse)
                        {
                            m_history.RecordCurrentEvent(m_pPed, *pHighestPriorityEvent);
                        }
                        SetEventResponseTask(*pHighestPriorityEvent);
                        pPedIntelligence->RemoveEvent(pHighestPriorityEvent);
                    }
                }
                else
                {
                    ComputeEventResponseTask(pHighestPriorityEvent, pAbortedTaskEventResponse);
                    m_history.RecordAbortedTask(NULL);
                    if (m_pTaskEventResponse)
                    {
                        m_history.RecordCurrentEvent(m_pPed, *pHighestPriorityEvent);
                    }
                    SetEventResponseTask(*pHighestPriorityEvent);
                    pPedIntelligence->RemoveEvent(pHighestPriorityEvent);
                }
            }
            else
            {
                if (bReadyForNewTask)
                {
                    ComputeEventResponseTask(pHighestPriorityEvent, pAbortedTaskEventResponse);
                    m_history.RecordAbortedTask(NULL);
                    if (m_pTaskEventResponse)
                    {
                        m_history.RecordCurrentEvent(m_pPed, *pHighestPriorityEvent);
                    }
                    SetEventResponseTask(*pHighestPriorityEvent);
                    pPedIntelligence->RemoveEvent(pHighestPriorityEvent);
                }
                else
                {
                    pHighestPriorityEvent->UnTick();
                    pTaskActive->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_LEISURE, pHighestPriorityEvent);
                    m_history.RecordAbortedTask(pTaskEventResponse);
                }
            }
        }
        pPedIntelligence->RemoveInvalidEvents(false);
        pPedIntelligence->ReorganiseEvents();
    }
}

CTask* CEventHandler::ComputeEventResponseTask(const CPed& ped, const CEvent& rEvent)
{
    CTask* p = NULL;
    CEventHandler h((CPed*)&ped);
    h.ComputeEventResponseTask((CEvent*)&rEvent, NULL);
    if (h.m_pTaskEventResponse)
    {
        p = h.m_pTaskEventResponse;
        h.m_pTaskEventResponse = NULL;
    }
    h.Flush();
    return p;
}

void CEventHandler::Flush()
{
    if (m_pTaskPhysResponse)
        delete m_pTaskPhysResponse;
    m_pTaskPhysResponse = NULL;
    if (m_pTaskEventResponse)
        delete m_pTaskEventResponse;
    m_pTaskEventResponse = NULL;
    if (m_pTaskSecondaryAim)
        delete m_pTaskSecondaryAim;
    m_pTaskSecondaryAim = NULL;
    if (m_pTaskSecondarySay)
        delete m_pTaskSecondarySay;
    m_pTaskSecondarySay = NULL;
    if (m_pTaskSecondaryPartialAnim)
        delete m_pTaskSecondaryPartialAnim;
    m_pTaskSecondaryPartialAnim = NULL;
    m_history.Flush();
}

void CEventHandler::FlushImmediately()
{
    m_history.Flush();
}

void CEventHandler::ComputeEventResponseTask(CEvent* pEvent, CTask* pAbortedTaskEventResponse)
{
    ResetResponse();

    CTask* pTaskActive = m_pPed->GetPedIntelligence()->GetTaskActive();
    CTask* pTaskActiveSimplest = pTaskActive ? m_pPed->GetPedIntelligence()->GetTaskActiveSimplest() : NULL;

    switch (pEvent->GetEventType())
    {
        case CEventTypes::EVENT_VEHICLE_COLLISION:
            ComputeVehicleCollisionResponse(pEvent, pTaskActive, pTaskActiveSimplest);
            break;
        case CEventTypes::EVENT_DAMAGE:
            ComputeDamageResponse(pEvent, pTaskActive, pTaskActiveSimplest, pAbortedTaskEventResponse);
            break;
        case CEventTypes::EVENT_DEATH:
            ComputeDeathResponse(pEvent, pTaskActive, pTaskActiveSimplest);
            break;
        case CEventTypes::EVENT_KNOCK_OFF_BIKE:
            ComputeKnockOffBikeResponse(pEvent, pTaskActive, pTaskActiveSimplest);
            break;
        case CEventTypes::EVENT_SCRIPT_COMMAND:
            ComputeScriptCommandResponse(pEvent, pTaskActive, pTaskActiveSimplest);
            break;
        case CEventTypes::EVENT_IN_AIR:
            if (!m_pPed->GetIsStanding())
                m_pTaskEventResponse = new CTaskComplexInAirAndLand(false, false);
            break;
        case CEventTypes::EVENT_STUCK_IN_AIR:
            m_pTaskEventResponse = new CTaskComplexStuckInAir();
            break;
        case CEventTypes::EVENT_VEHICLE_DIED:
            ComputeVehicleDiedResponse(pEvent, pTaskActive, pTaskActiveSimplest);
            break;
        case CEventTypes::EVENT_ON_FIRE:
            ComputeOnFireResponse(pEvent, pTaskActive, pTaskActiveSimplest);
            break;
        case CEventTypes::EVENT_HIT_BY_WATER_CANNON:
            ComputeWaterCannonResponse(pEvent, pTaskActive, pTaskActiveSimplest);
            break;
        case CEventTypes::EVENT_IN_WATER:
            ComputeInWaterResponse(pEvent, pTaskActive, pTaskActiveSimplest);
            break;
        case CEventTypes::EVENT_CAR_UPSIDE_DOWN:
            ComputeCarUpsideDownResponse(pEvent, pTaskActive, pTaskActiveSimplest);
            break;
        case CEventTypes::EVENT_ON_ESCALATOR:
            ComputeOnEscalatorResponse(pEvent, pTaskActive, pTaskActiveSimplest);
            break;
    }
}

void CEventHandler::ComputeVehicleCollisionResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest)
{
    CEventVehicleCollision* pEventVehicleCollision = (CEventVehicleCollision*)pEvent;
    CVehicle* pVehicle = (CVehicle*)pEventVehicleCollision->GetVehicle();
    if (pVehicle == NULL)
    {
        return;
    }

    // sa-mp: only non-players get this event, and with no go-to tasks to walk round the car they only get knocked over
    m_pPed->m_nPedFlags.bPushedAlongByCar = false;

    const float fVehicleSpeed = pVehicle->m_vecMoveSpeed.Magnitude();
    if (fVehicleSpeed > CEventVehicleCollision::ms_fDamageThresholdSpeed)
    {
        m_pTaskEventResponse = new CTaskComplexHitPedWithCar(pVehicle, pEventVehicleCollision->GetDamageImpulseMagnitude());
        if (m_pPed->m_pNOCollisionVehicle != pVehicle)
        {
            m_pPed->m_nPedFlags.bPushedAlongByCar = true;
        }
    }
    else if (fVehicleSpeed > 0.001f)
    {
        m_pTaskEventResponse = new CTaskComplexHitPedWithCar(pVehicle, pEventVehicleCollision->GetDamageImpulseMagnitude());
    }
}

void CEventHandler::ComputeDamageResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest, CTask* pAbortedTaskEventResponse)
{
    if (!m_pPed->IsAlive())
    {
        return;
    }

    CEventDamage* pEventDamage = (CEventDamage*)pEvent;

    CEntity* pInflictor = pEventDamage->GetInflictor();
    const eWeaponType eWeaponUsed = pEventDamage->GetWeaponUsed();

    pEventDamage->ProcessDamage(m_pPed);

    bool bFallToDeath = false;
    bool bOverRailing = false;
    int iFallDir = 0;

    if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle &&
        (m_pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || m_pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))
    {
        if (pEventDamage->GetFallDown() || pEventDamage->HasKilledPed())
        {
            ComputeKnockOffBikeResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        }
    }
    // killed (or knocked down inside a vehicle): a die task, with its death anim, a fall over a railing for a gun kill
    // by the player or a mission ped, and the kill registered
    else if (pEventDamage->HasKilledPed() || m_pPed->m_nHealth < 1.0f || (m_pPed->m_nPedFlags.bInVehicle && pEventDamage->GetFallDown()))
    {
        if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle &&
            (m_pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || m_pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))
        {
            ComputeKnockOffBikeResponse(pEvent, pTaskActive, pTaskActiveSimplest);
            return;
        }

        // 192: one past ANIM_STD_NUM, no name in the headers
        if (pEventDamage->GetAnimId() == ANIM_STD_NUM || pEventDamage->GetAnimId() == (AnimationId)(ANIM_STD_NUM + 1))
        {
            if (pTaskActiveSimplest && pTaskActiveSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL)
            {
                if (pEventDamage->GetWeaponUsed() == WEAPONTYPE_FALL && pEventDamage->GetDamageApplied() > 20.0f)
                {
                    CVector vel(0.0f, 0.0f, 2.0f);
                    for (int32 i = 0; i < 10; i++)
                    {
                        CVector pos = m_pPed->GetPosition();
                        pos.x += CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);
                        pos.y += CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);
                        g_fx.AddBlood(pos, vel, 10, m_pPed->m_lightingFromCollision);
                    }
                }

                CAnimBlendAssociation* pAnim = ((CTaskSimpleFall*)pTaskActiveSimplest)->GetAnim();
                if (pAnim && pAnim->GetBlendAmount() > 0.5f && pAnim->GetBlendDelta() >= 0.0f && pAnim->GetCurrentTime() < pAnim->GetTotalTime())
                {
                    pEventDamage->SetAnimInfo((AssocGroupId)pAnim->GetAnimGrp(), (AnimationId)pAnim->GetAnimId(), 4.0f, 1.0f);
                }
                else if (((CTaskSimpleFall*)pTaskActiveSimplest)->GetIsFinished())
                {
                    if (RpAnimBlendClumpGetFirstAssociation((rw::Clump*)m_pPed->m_pRwObject, ABA_FLAG_USER4))
                    {
                        pEventDamage->SetAnimInfo(ANIM_STD_PED, ANIM_STD_HIT_FLOOR_FRONT, 4.0f, 1.0f);
                    }
                    else
                    {
                        pEventDamage->SetAnimInfo(ANIM_STD_PED, ANIM_STD_HIT_FLOOR, 4.0f, 1.0f);
                    }
                }
            }
            else if (pTaskActiveSimplest && pTaskActiveSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_GET_UP)
            {
                CAnimBlendAssociation* pAnim = ((CTaskSimpleGetUp*)pTaskActiveSimplest)->GetAnim();
                if (pAnim && pAnim->GetCurrentTime() / pAnim->GetTotalTime() < 0.5f)
                {
                    if (pAnim->GetAnimId() == ANIM_STD_GET_UP_FRONT)
                    {
                        pEventDamage->SetAnimInfo(ANIM_STD_PED, ANIM_STD_HIT_FLOOR_FRONT, 4.0f, 1.0f);
                    }
                    else
                    {
                        pEventDamage->SetAnimInfo(ANIM_STD_PED, ANIM_STD_HIT_FLOOR, 4.0f, 1.0f);
                    }
                }
                else if (!((CTaskSimpleGetUp*)pTaskActiveSimplest)->HasPedGotUp())
                {
                    if (RpAnimBlendClumpGetFirstAssociation((rw::Clump*)m_pPed->m_pRwObject, ABA_FLAG_USER4))
                    {
                        pEventDamage->SetAnimInfo(ANIM_STD_PED, ANIM_STD_HIT_FLOOR_FRONT, 4.0f, 1.0f);
                    }
                    else
                    {
                        pEventDamage->SetAnimInfo(ANIM_STD_PED, ANIM_STD_HIT_FLOOR, 4.0f, 1.0f);
                    }
                }
            }

            if (pEventDamage->GetAnimId() == ANIM_STD_NUM || pEventDamage->GetAnimId() == (AnimationId)(ANIM_STD_NUM + 1))
            {
                pEventDamage->ComputeDeathAnim(m_pPed, false);
            }

            eWeaponType weapon = pEventDamage->GetWeaponUsed();
            bool bKilledByGun = (weapon >= WEAPONTYPE_PISTOL && weapon <= WEAPONTYPE_COUNTRYRIFLE) || weapon == WEAPONTYPE_MINIGUN;
            if (!m_pPed->IsPlayer() && pInflictor && bKilledByGun && pInflictor->GetType() == ENTITY_TYPE_PED)
            {
                bFallToDeath = CTaskComplexFallToDeath::CalcFall(m_pPed, iFallDir, bOverRailing);
            }
        }

        bool bBeingKilledByStealth = false;
        if (pTaskActive && pTaskActive->GetTaskType() == CTaskTypes::TASK_SIMPLE_STEALTH_KILL)
        {
            CTaskSimpleStealthKill* pTaskStealthKill = (CTaskSimpleStealthKill*)pTaskActive;
            bBeingKilledByStealth = !pTaskStealthKill->GetIsAttacker();
        }

        m_pTaskEventResponse = new CTaskComplexDie(eWeaponUsed, pEventDamage->GetAnimGroup(), pEventDamage->GetAnimId(), pEventDamage->GetAnimBlend(), pEventDamage->GetAnimSpeed(),
                                                   bBeingKilledByStealth, bFallToDeath, iFallDir, bOverRailing);

        if (m_pPed->GetPedIntelligence()->GetTaskPhysResponse())
        {
            if (m_pPed->GetPedIntelligence()->GetTaskPhysResponse()->GetTaskType() != CTaskTypes::TASK_SIMPLE_CHOKING ||
                !(eWeaponUsed == WEAPONTYPE_SPRAYCAN || eWeaponUsed == WEAPONTYPE_EXTINGUISHER || eWeaponUsed == WEAPONTYPE_TEARGAS))
            {
                m_pPed->GetPedIntelligence()->AddTaskPhysResponse(NULL, false);
            }
        }
    }
    // hurt by a real weapon: on foot, the physical response (stealth-killed, choking on gas, knocked down, a hit anim);
    // then the personality response to the attacker
    else if (pInflictor && eWeaponUsed < WEAPONTYPE_LAST_WEAPONTYPE)
    {
        if (!m_pPed->m_nPedFlags.bInVehicle)
        {
            CPed* pInflictorPed = NULL;
            if (pInflictor->GetIsTypePed())
            {
                pInflictorPed = (CPed*)pInflictor;
            }
            if (pInflictorPed && pInflictorPed->GetPedIntelligence()->GetTaskActive() &&
                pInflictorPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() == CTaskTypes::TASK_SIMPLE_STEALTH_KILL)
            {
                m_pTaskPhysResponse =
                    new CTaskSimpleStealthKill(false, pInflictorPed, ((CTaskSimpleStealthKill*)pInflictorPed->GetPedIntelligence()->GetTaskActive())->GetAnimGroup());
                m_pPed->SetPedState(PED_DIE_BY_STEALTH);
                return;
            }

            if (pEventDamage->GetAnimId() == ANIM_STD_NUM)
            {
                pEventDamage->ComputeDamageAnim(m_pPed, false);
            }

            if ((eWeaponUsed == WEAPONTYPE_SPRAYCAN || eWeaponUsed == WEAPONTYPE_EXTINGUISHER || eWeaponUsed == WEAPONTYPE_TEARGAS) &&
                (!pInflictorPed || !pInflictorPed->GetPedIntelligence()->GetTaskUseGun() ||
                 pInflictorPed->GetPedIntelligence()->GetTaskUseGun()->GetCurrentCommand() != GCOMMAND_PISTOLWHIP))
            {
                if (m_pPed->GetPedIntelligence()->GetTaskPhysResponse() && m_pPed->GetPedIntelligence()->GetTaskPhysResponse()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CHOKING)
                {
                    ((CTaskSimpleChoking*)m_pPed->GetPedIntelligence()->GetTaskPhysResponse())->UpdateChoke(m_pPed, pInflictorPed, eWeaponUsed == WEAPONTYPE_TEARGAS);
                }
                else
                {
                    m_pTaskPhysResponse = new CTaskSimpleChoking(pInflictorPed, eWeaponUsed == WEAPONTYPE_TEARGAS);
                }
            }
            else if (pEventDamage->GetFallDown())
            {
                m_pTaskPhysResponse = new CTaskComplexFallAndGetUp(pEventDamage->GetAnimId(), pEventDamage->GetAnimGroup(), (int)(1000.0f / (m_pPed->m_nShootRate / 40.0f)));
            }
            else if (pEventDamage->GetAnimId() != ANIM_STD_NUM && pEventDamage->GetAnimId() != (AnimationId)(ANIM_STD_NUM + 1))
            {
                CAnimBlendStaticAssociation* pAssoc = CAnimManager::GetAnimAssociation(pEventDamage->GetAnimGroup(), pEventDamage->GetAnimId());
                // a hit anim flagged USER3 is just blended over what the ped is doing; the others play in a be-hit task
                if (pAssoc->IsFlagSet(ABA_FLAG_USER3))
                {
                    if (!pEventDamage->GetAnimAdded())
                    {
                        CAnimBlendAssociation* pNewAnim;
                        if (pEventDamage->GetAnimId() >= ANIM_STD_HITBYGUN_FRONT && pEventDamage->GetAnimId() <= ANIM_STD_HITBYGUN_RIGHT)
                        {
                            pNewAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pPed->m_pRwObject, pEventDamage->GetAnimId());
                            if (pNewAnim == NULL)
                            {
                                pNewAnim = CAnimManager::AddAnimation((rw::Clump*)m_pPed->m_pRwObject, pEventDamage->GetAnimGroup(), pEventDamage->GetAnimId());
                            }
                            pNewAnim->SetBlendAmount(0.0f);
                            pNewAnim->SetBlendDelta(pEventDamage->GetAnimBlend());
                            pNewAnim->SetSpeed(pEventDamage->GetAnimSpeed());
                            pNewAnim->SetCurrentTime(0.0f);
                            pEventDamage->SetAnimAdded();
                        }
                        else
                        {
                            pNewAnim = CAnimManager::BlendAnimation((rw::Clump*)m_pPed->m_pRwObject, pEventDamage->GetAnimGroup(), pEventDamage->GetAnimId(),
                                                                    pEventDamage->GetAnimBlend());
                            pNewAnim->SetSpeed(pEventDamage->GetAnimSpeed());
                            pNewAnim->SetCurrentTime(0.0f);
                            pEventDamage->SetAnimAdded();
                        }
                    }
                }
                else
                {
                    m_pTaskPhysResponse = new CTaskSimpleBeHit(pInflictorPed, pEventDamage->GetHitZone(), pEventDamage->GetPedHitDir(), (int)pEventDamage->GetDamageApplied());
                    ((CTaskSimpleBeHit*)m_pTaskPhysResponse)->AnimAdded(pEventDamage->GetAnimId(), pEventDamage->GetAnimGroup(), pEventDamage->GetAnimAdded());
                }
            }
        }
    }
    // hurt by a car or a fall (the pseudo weapons after WEAPONTYPE_PARACHUTE): knocked over, and told which car did it
    else if (pInflictor && !m_pPed->m_nPedFlags.bInVehicle)
    {
        if (pEventDamage->GetAnimId() != ANIM_STD_NUM && pEventDamage->GetAnimId() != (AnimationId)(ANIM_STD_NUM + 1) &&
            (eWeaponUsed == WEAPONTYPE_RAMMEDBYCAR || eWeaponUsed == WEAPONTYPE_RUNOVERBYCAR || eWeaponUsed == WEAPONTYPE_FALL))
        {
            m_pTaskPhysResponse = new CTaskComplexFallAndGetUp(pEventDamage->GetAnimId(), pEventDamage->GetAnimGroup(), m_pPed->GetPlayerData() ? 500 : 1000);
        }
    }
}

void CEventHandler::ComputeDeathResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest)
{
    CEventDeath* pEventDeath = (CEventDeath*)pEvent;
    const int iTimeOfDeath = pEventDeath->GetTimeOfDeath();
    const bool bHasDrowned = pEventDeath->HasDrowned();
    m_pTaskEventResponse = new CTaskSimpleDead(iTimeOfDeath, bHasDrowned);
}

void CEventHandler::ComputeKnockOffBikeResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest)
{
    CEventKnockOffBike* pEventKnockOffBike = NULL;

    CEventKnockOffBike event;
    if (pEvent->GetEventType() == CEventTypes::EVENT_KNOCK_OFF_BIKE)
    {
        pEventKnockOffBike = (CEventKnockOffBike*)pEvent;
        CEventDamage damageEvent((CEntity*)pEventKnockOffBike->GetVehicle(), CTimer::GetTimeInMilliseconds(), WEAPONTYPE_FALL, PED_SPHERE_CHEST, 2, true, false);
        if (damageEvent.AffectsPed(m_pPed))
        {
            CPedDamageResponseCalculator damageResponseCalculator(pEventKnockOffBike->GetVehicle(), pEventKnockOffBike->m_fPedDamage, WEAPONTYPE_FALL, PED_SPHERE_CHEST, true);
            damageResponseCalculator.ComputeDamageResponse(m_pPed, damageEvent.GetDamageResponseData(), true);
        }
    }
    else if (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
    {
        CEventDamage* pEventDamage = (CEventDamage*)pEvent;
        CVector vecSpeed = m_pPed->m_pMyVehicle->m_vecMoveSpeed * 0.75f;
        CVector vecNorm;
        // the hit directions (0-3) pick the normal
        if (pEventDamage->GetPedHitDir() == 0)
            vecNorm = -1.0f * m_pPed->GetMatrix().GetForward();
        else if (pEventDamage->GetPedHitDir() == 1)
            vecNorm = m_pPed->GetMatrix().GetRight();
        else if (pEventDamage->GetPedHitDir() == 2)
            vecNorm = m_pPed->GetMatrix().GetForward();
        else
            vecNorm = -1.0f * m_pPed->GetMatrix().GetRight();

        event = CEventKnockOffBike(m_pPed->m_pMyVehicle, vecSpeed, vecNorm, 50.0f, 0.0f, pEventDamage->GetWeaponUsed(), pEventDamage->GetPedHitDir(), 0, NULL, false, false);
        pEventKnockOffBike = &event;
    }
    else if (pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_DIED)
    {
        CVector vecSpeed = m_pPed->m_pMyVehicle->m_vecMoveSpeed * 0.75f;
        CVector vecNorm;
        const int iDir = CGeneral::GetRandomNumberInRange(0, 4);
        if (iDir == 0)
            vecNorm = -1.0f * m_pPed->GetMatrix().GetForward();
        else if (iDir == 1)
            vecNorm = m_pPed->GetMatrix().GetRight();
        else if (iDir == 2)
            vecNorm = m_pPed->GetMatrix().GetForward();
        else
            vecNorm = -1.0f * m_pPed->GetMatrix().GetRight();

        event = CEventKnockOffBike(m_pPed->m_pMyVehicle, vecSpeed, vecNorm, 50.0f, 0.0f, WEAPONTYPE_EXPLOSION, iDir, 0, NULL, false, false);
        pEventKnockOffBike = &event;
    }

    CVehicle* pVehicle = (CVehicle*)pEventKnockOffBike->GetVehicle();
    const int iDownTime = pEventKnockOffBike->GetDownTime();
    if (pVehicle == NULL)
    {
        return;
    }

    if (pVehicle->pDriver != m_pPed && pVehicle->pPassengers[0] != m_pPed && pVehicle->pPassengers[1] != m_pPed && pVehicle->pPassengers[2] != m_pPed)
    {
        return;
    }

    if (pEventKnockOffBike->SetPedSafePosition(m_pPed))
    {
        pEventKnockOffBike->SetPedOutCar(m_pPed);
    }
    else
    {
        if (m_pPed->m_nPedFlags.bInVehicle)
        {
            m_pPed->SetUsesCollision(false);
        }
        return;
    }

    AnimationId nAnim = pEventKnockOffBike->CalcForcesAndAnims(m_pPed);

    bool bAddEventDraggedOutCar = true;

    if (pEventKnockOffBike->GetWeaponUsed() == WEAPONTYPE_DROWNING)
    {
        m_pPed->SetIsStanding(false);
        m_pPed->SetWasStanding(false);
        m_pPed->m_nPedFlags.bIsInTheAir = true;
        m_pPed->m_nPhysicalFlags.bIsInWater = true;
        m_pPed->m_nPhysicalFlags.bForceFullWaterCheck = true;

        if (m_pPed->m_nHealth > 0.0f)
        {
            m_pTaskEventResponse = new CTaskComplexInAirAndLand(false, false);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexDie(pEventKnockOffBike->GetWeaponUsed(), ANIM_STD_PED, nAnim, 4.0f, 0.0f, false, false, 0, false);
        }
    }
    else if (m_pPed->m_nHealth <= 0.0f)
    {
        if (nAnim == ANIM_STD_NUM)
        {
            switch (pEventKnockOffBike->m_nDirn)
            {
                case 0:
                    nAnim = ANIM_STD_BIKE_FALLBACK;
                    break;
                case 1:
                    nAnim = ANIM_STD_HIGHIMPACT_LEFT;
                    break;
                case 2:
                    nAnim = ANIM_STD_HIGHIMPACT_LEFT;
                    break;
                case 3:
                    nAnim = ANIM_STD_HIGHIMPACT_RIGHT;
                    break;
            }
        }
        m_pTaskEventResponse = new CTaskComplexDie(pEventKnockOffBike->GetWeaponUsed(), ANIM_STD_PED, nAnim, 4.0f, 0.0f, false, false, 0, false);
        bAddEventDraggedOutCar = false;
        m_pPed->SetIsStanding(false);
    }
    else
    {
        if (pEventKnockOffBike->GetWeaponUsed() != WEAPONTYPE_UNARMED)
        {
            m_pTaskEventResponse = new CTaskComplexFallAndGetUp(nAnim, ANIM_STD_PED, iDownTime);

            m_pPed->SetIsStanding(false);
        }
    }

    if (bAddEventDraggedOutCar && pEventKnockOffBike->GetDraggingPed())
    {
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            ((CBike*)pVehicle)->m_nBikeFlags.bOnSideStand = true;
        }
    }
    else
    {
        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            ((CBike*)pVehicle)->m_nBikeFlags.bOnSideStand = false;
        }
    }
}

void CEventHandler::ComputeScriptCommandResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest)
{
    CEventScriptCommand* pEventScriptCommand = (CEventScriptCommand*)pEvent;
    const int iPriority = pEventScriptCommand->GetTaskPriority();

    if (iPriority == TASK_PRIORITY_PRIMARY)
    {
        CTask* pTaskPrimary = m_pPed->GetPedIntelligence()->GetTaskPrimary();
        if (pTaskPrimary && !pTaskPrimary->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_URGENT, pEvent))
        {
            pTaskPrimary->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_LEISURE, pEvent);
            CEventScriptCommand* pClonedEvent = (CEventScriptCommand*)m_pPed->GetPedIntelligence()->AddEvent(*pEvent, false);
            CPedScriptedTaskRecordData* pTaskRecordData = CPedScriptedTaskRecord::GetRecordAssociatedWithEvent(pEventScriptCommand);
            if (pTaskRecordData)
            {
                pTaskRecordData->AssociateWithEvent(pClonedEvent);
            }
        }
        else
        {
            CTask* pScriptTask = pEventScriptCommand->CloneScriptTask();
            m_pPed->GetPedIntelligence()->ClearTaskEventResponse();
            m_pPed->GetPedIntelligence()->AddTaskPrimary(pScriptTask, true);
            CPedScriptedTaskRecordData* pTaskRecordData = CPedScriptedTaskRecord::GetRecordAssociatedWithEvent(pEventScriptCommand);
            if (pTaskRecordData)
            {
                pTaskRecordData->AssociateWithTask(pScriptTask);
            }
        }
    }
    else
    {
        CTask* pTaskDefault = m_pPed->GetPedIntelligence()->GetTaskDefault();
        if (pTaskDefault && !pTaskDefault->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_URGENT, pEvent))
        {
            pTaskDefault->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_LEISURE, pEvent);
            CEventScriptCommand* pClonedEvent = (CEventScriptCommand*)m_pPed->GetPedIntelligence()->AddEvent(*pEvent, false);
            CPedScriptedTaskRecordData* pTaskRecordData = CPedScriptedTaskRecord::GetRecordAssociatedWithEvent(pEventScriptCommand);
            if (pTaskRecordData)
            {
                pTaskRecordData->AssociateWithEvent(pClonedEvent);
            }
        }
        else
        {
            CTask* pScriptTask = pEventScriptCommand->CloneScriptTask();
            m_pPed->GetPedIntelligence()->ClearTaskEventResponse();
            m_pPed->GetPedIntelligence()->AddTaskDefault(pScriptTask, true);
            CPedScriptedTaskRecordData* pTaskRecordData = CPedScriptedTaskRecord::GetRecordAssociatedWithEvent(pEventScriptCommand);
            if (pTaskRecordData)
            {
                pTaskRecordData->AssociateWithTask(pScriptTask);
            }
        }
    }
}

void CEventHandler::ComputeVehicleDiedResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest)
{
    CEventVehicleDied* pEventVehicleDie = (CEventVehicleDied*)pEvent;
    CVehicle* pDeadVehicle = pEventVehicleDie->GetDeadVehicle();
    if (pDeadVehicle)
    {
        m_pPed->m_nPhysicalFlags.bRenderScorched = true;
        m_pPed->m_nHealth = 0.0f;
        if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle &&
            (m_pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || m_pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE))
        {
            ComputeKnockOffBikeResponse(pEvent, pTaskActive, pTaskActiveSimplest);
        }
        else
        {
            m_pTaskEventResponse = new CTaskComplexDie(WEAPONTYPE_EXPLOSION, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f, 0.0f, false, false, 0, false);
        }
    }
}

void CEventHandler::ComputeOnFireResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest)
{
    // actors burn in place as players do, they don't run from the player
    if (m_pPed->GetPedIntelligence()->GetTaskSecondaryPartialAnim() == NULL)
    {
        m_pTaskSecondaryPartialAnim = new CTaskSimplePlayerOnFire();
    }
}

void CEventHandler::ComputeWaterCannonResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest)
{
    CEventHitByWaterCannon* pEventWaterCannon = (CEventHitByWaterCannon*)pEvent;
    const CVector& vVel = pEventWaterCannon->GetVelocity();

    m_pPed->Say(CONTEXT_GLOBAL_PAIN_HIGH, 0, 1.0f, false, false, false);

    const int iPedHitDir = CPedGeometryAnalyser::ComputePedHitSide(*m_pPed, vVel);
    m_pTaskEventResponse = new CTaskComplexFallAndGetUp(iPedHitDir, 0);

    m_pPed->ApplyMoveForce(CVector(0.0f, 0.0f, 2.0f * TIMER_STEP_AT_30FPS));

    m_pPed->m_vecMoveSpeed.x = (m_pPed->m_vecMoveSpeed.x + (vVel.x * 0.6f)) * 0.5f;
    m_pPed->m_vecMoveSpeed.y = (m_pPed->m_vecMoveSpeed.y + (vVel.y * 0.6f)) * 0.5f;

    const float fTempMag2d = m_pPed->m_vecMoveSpeed.Magnitude2D();
    if (fTempMag2d > 0.2f)
    {
        m_pPed->m_vecMoveSpeed.x *= 0.2f / fTempMag2d;
        m_pPed->m_vecMoveSpeed.y *= 0.2f / fTempMag2d;
    }
}

void CEventHandler::ComputeInWaterResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest)
{
    m_pTaskEventResponse = new CTaskComplexInWater();
}

// Knocks the ped off a bike. The event is a real knock-off (the damage is applied here), or one is built on the stack
// from a damage event (the hit direction) or a dying or burning vehicle (a random direction). The ped is then put off
// the vehicle if there's a safe position, and gets a fall or a die task; a group's follower gets back on, a leader

void CEventHandler::ComputeCarUpsideDownResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest)
{
    CEventCarUpsideDown* pEventCarUpsideDown = (CEventCarUpsideDown*)pEvent;
    CVehicle* pVehicle = pEventCarUpsideDown->GetVehicle();
    if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle && m_pPed->m_pMyVehicle == pVehicle)
    {
        m_pTaskEventResponse = new CTaskComplexLeaveCar(m_pPed->m_pMyVehicle, 0, CGeneral::GetRandomNumberInRange(100, 400), true, false);
    }
}

void CEventHandler::ComputeOnEscalatorResponse(CEvent* pEvent, CTask* pTaskActive, CTask* pTaskActiveSimplest)
{
    m_pTaskEventResponse = new CTaskSimpleOnEscalator();
}

bool CEventHandler::IsTemporaryEvent(const CEvent& event)
{
    const int iEventType = event.GetEventType();
    return iEventType == CEventTypes::EVENT_VEHICLE_COLLISION || iEventType == CEventTypes::EVENT_OBJECT_COLLISION || iEventType == CEventTypes::EVENT_BUILDING_COLLISION ||
           iEventType == CEventTypes::EVENT_IN_AIR || iEventType == CEventTypes::EVENT_STUCK_IN_AIR || iEventType == CEventTypes::EVENT_ON_ESCALATOR;
}
