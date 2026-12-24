#include "PlayerSlots.h"

#include "../World/Streaming/Streaming.h"
#include "../World/World.h"
#include "Ped.h"
#include "PedIntelligence.h"
#include "PedSpecialActions.h"
#include "Player.h"
#include "PlayerPed.h"
#include "Tasks/TaskPlayer.h"

static bool bSlotUsed[MAX_PLAYER_SLOTS];

CPlayerPed* GetLocalPed()
{
    return CWorld::Players[0].pPed;
}

int AllocPlayerSlot()
{
    for (int i = FIRST_REMOTE_PLAYER_SLOT; i < MAX_PLAYER_SLOTS; i++)
    {
        if (!bSlotUsed[i] && !CWorld::Players[i].pPed)
        {
            bSlotUsed[i] = true;
            return i;
        }
    }
    return -1;
}

void FreePlayerSlot(int iSlot)
{
    if (iSlot >= FIRST_REMOTE_PLAYER_SLOT && iSlot < MAX_PLAYER_SLOTS)
        bSlotUsed[iSlot] = false;
}

// same steps as COMMAND_CREATE_PLAYER followed by COMMAND_SET_PLAYER_MODEL
CPlayerPed* CreatePlayerPedInSlot(int iSlot, int iSkin, const CVector& vecPos, float fRotation)
{
    if (iSlot < FIRST_REMOTE_PLAYER_SLOT || iSlot >= MAX_PLAYER_SLOTS)
        return nullptr;
    if (!CStreaming::HasModelLoaded(0))
    {
        CStreaming::RequestSpecialModel(0, "player", STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
        CStreaming::LoadAllRequestedModels(true);
    }

    CPlayerPed::SetupPlayerPed(iSlot);
    CPlayerPed* pPed = CWorld::Players[iSlot].pPed;
    if (!pPed)
        return nullptr;
    pPed->SetCharCreatedBy(MISSION_CHAR);
    // sa-mp: no critical hits, explosion proof
    pPed->m_nPedFlags.bNoCriticalHits = true;
    pPed->m_nPhysicalFlags.bIgnoresExplosions = true;
    CPlayerPed::DeactivatePlayerPed(iSlot);
    CVector vecPlace = vecPos;
    vecPlace.z += pPed->GetDistanceFromCentreOfMassToBaseOfModel();
    pPed->SetPosition(vecPlace);
    CPlayerPed::ReactivatePlayerPed(iSlot);
    pPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimplePlayerOnFoot(), false);

    pPed->SetSkin(iSkin);
    pPed->SetHeadingDeg(fRotation);
    return pPed;
}

void DestroyPlayerPedInSlot(int iSlot)
{
    if (iSlot < FIRST_REMOTE_PLAYER_SLOT || iSlot >= MAX_PLAYER_SLOTS)
        return;
    CPlayerPed* pPed = CWorld::Players[iSlot].pPed;
    if (pPed)
        pPed->ResetSpecialState();
    if (pPed && pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        pPed->RemoveFromVehicle();
    CPlayerPed::RemovePlayerPed(iSlot);
    CWorld::Players[iSlot].Clear();
}

int FindPlayerSlot(CPed* pPed)
{
    if (!pPed)
        return -1;
    for (int i = 0; i < MAX_PLAYER_SLOTS; i++)
        if (CWorld::Players[i].pPed == pPed)
            return i;
    return -1;
}

// sa-mp's CPed::SetControllable: COMMAND_SET_PLAYER_CONTROL + COMMAND_FREEZE_CHAR_POSITION,
// re-placed where it stands once given back
void SetLocalControllable(bool bControllable)
{
    CPlayerPed* pPed = GetLocalPed();
    if (!pPed)
        return;
    CWorld::Players[0].MakePlayerSafe(!bControllable, 10.0f);
    pPed->m_nPhysicalFlags.bCoorsFrozenByScript = !bControllable;
    if (bControllable && !pPed->m_nPedFlags.bInVehicle)
        pPed->Teleport(pPed->GetPosition(), false);
}

// sa-mp's CGame::CountUsedPlayerSlots: remote player peds in game slots 2..209
int CountUsedPlayerSlots()
{
    int iCount = 0;
    for (int i = FIRST_REMOTE_PLAYER_SLOT; i < MAX_PLAYER_SLOTS; i++)
        if (CWorld::Players[i].pPed)
            iCount++;
    return iCount;
}
