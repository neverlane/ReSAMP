#include "ActorPool.h"

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimManager.h"
#include "../../Collision/ColLine.h"
#include "../../Collision/ColModel.h"
#include "../../Collision/ColSphere.h"
#include "../../Collision/Collision.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../GUI/Gui.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/ModelUtil.h"
#include "../../Peds/CivilianPed.h"
#include "../../Peds/Events/Events.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/Tasks/TaskAnims.h"
#include "../../Peds/Tasks/TaskBasic.h"
#include "../../Peds/Tasks/TaskManager.h"
#include "../../Weapons/WeaponInfo.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Pools.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/World.h"

CActorPool::~CActorPool()
{
    for (int i = 0; i < MAX_ACTORS; i++)
        Delete((uint16)i);
}

bool CActorPool::New(const NEW_ACTOR* pNewActor)
{
    uint16 wActorID = pNewActor->wActorID;
    if (wActorID >= MAX_ACTORS)
        return false;
    if (GetSlotState(wActorID))
    {
        if (pChatWindow)
            pChatWindow->AddDebugMessage("Warning: actor %u was not deleted", wActorID);
        Delete(wActorID);
    }
    if (!LoadModel(pNewActor->iSkinID))
        return false;

    CPed* pPed = CPed::CreateScriptActor(pNewActor->iSkinID, pNewActor->vecPos, pNewActor->fRotation);

    pPed->SetActorHealth(pNewActor->fHealth);
    pPed->SetActorProofs(pNewActor->bInvulnerable != 0);

    NetActor* pNet = TakeSlot(wActorID);
    pNet->pPed = pPed;
    pPed->m_wNetPoolID = wActorID;
    pNet->iSkin = pNewActor->iSkinID;
    pNet->fHealth = pNewActor->fHealth;
    pNet->bInvulnerable = pNewActor->bInvulnerable != 0;

    return true;
}

bool CActorPool::Delete(uint16 wActorID)
{
    if (!GetSlotState(wActorID))
        return false;

    // CWorld::RemoveThisPed, actors never sit in vehicles
    CPed* pPed = m_aSlots[wActorID].pPed;
    if (pPed)
        CPed::DestroyScriptActor(pPed);
    FreeSlot(wActorID);
    return true;
}

uint16 CActorPool::FindIDFromGtaPtr(CPed* pGtaPed)
{
    // optimisation: the id the pool gave the actor, not a search of the pool
    if (!pGtaPed)
        return INVALID_ACTOR_ID;
    uint16 id = pGtaPed->m_wNetPoolID;
    return GetAt(id) == pGtaPed ? id : INVALID_ACTOR_ID;
}

void CActorPool::ApplyAnimation(uint16 wActorID, const char* szAnimLib, const char* szAnimName, float fDelta, bool bLoop, bool bLockX, bool bLockY, bool bFreeze, int iTime)
{
    CPed* pPed = GetAt(wActorID);
    if (pPed)
        pPed->ApplyScriptAnimation(szAnimLib, szAnimName, fDelta, bLoop, bLockX, bLockY, bFreeze, iTime);
}

void CActorPool::ClearAnimations(uint16 wActorID)
{
    CPed* pPed = GetAt(wActorID);
    if (!pPed)
        return;
    pPed->ClearTasksImmediately();
}

void CActorPool::SetFacingAngle(uint16 wActorID, float fAngle)
{
    CPed* pPed = GetAt(wActorID);
    if (!pPed)
        return;
    pPed->SetActorRotation(fAngle);
}

void CActorPool::SetPos(uint16 wActorID, CVector vecPos)
{
    CPed* pPed = GetAt(wActorID);
    if (pPed)
        pPed->TeleportTo(vecPos);
}

void CActorPool::SetHealth(uint16 wActorID, float fHealth)
{
    NetActor* pNet = GetSlot(wActorID);
    if (!pNet || !pNet->pPed)
        return;
    pNet->fHealth = fHealth;
    pNet->pPed->SetActorHealth(fHealth);
}
