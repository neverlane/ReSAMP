#include "Respawn.h"

#include "../Collision/ColStore.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/Messages.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponEffects.h"
#include "../World/Buildings/IplStore.h"
#include "../World/Camera/Camera.h"
#include "../World/EntryExits.h"
#include "../World/Fire.h"
#include "../World/Game.h"
#include "../World/Garages.h"
#include "../World/References.h"
#include "../World/Scene/PostEffects.h"
#include "../World/Shopping.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Weather/TimeCycle.h"
#include "../World/World.h"
#include "Input/Pad.h"
#include "Player.h"
#include "PlayerPed.h"

#include <tracy/Tracy.hpp>

#define RESPAWN_WAIT 3000            // ms from the death
#define RESPAWN_CLEAR_AREA_RANGE 4000.0f

static CVector s_point;
static float s_heading;
static uint32 s_timeOfDeath;

void CRespawn::SetPoint(const CVector& point, float heading)
{
    s_point = point;
    s_heading = heading;
}

static void LeaveVehicle(CPlayerPed* pPed)
{
    CVehicle* pVehicle = pPed->m_pMyVehicle;
    if (pPed->m_nPedFlags.bInVehicle && pVehicle)
    {
        if (pVehicle->pDriver == pPed)
        {
            CLEAR_REFERENCE(pVehicle->pDriver);
            pVehicle->pDriver = NULL;
            if (pVehicle->GetStatus() != STATUS_WRECKED)
                pVehicle->SetStatus(STATUS_ABANDONED);
        }
        else
            pVehicle->RemovePassenger(pPed);
    }

    pPed->m_nPedFlags.bInVehicle = false;
    CLEAR_REFERENCE(pPed->m_pMyVehicle);
    pPed->m_pMyVehicle = NULL;
}

static void RevivePed(CPlayerInfo* pPlayer)
{
    CPlayerPed* pPed = pPlayer->pPed;

    pPed->ClearWeapons();
    LeaveVehicle(pPed);

    pPed->m_nHealth = pPlayer->MaxHealth;
    pPed->m_nArmour = 0.0f;
    pPed->m_nTimeOfDeath = 0;
    pPed->m_nFlags.bIsVisible = true;
    pPed->m_nFlags.bRemoveFromWorld = false;
    pPed->m_nPedFlags.bDoBloodyFootprints = false;
    pPed->m_nPhysicalFlags.bRenderScorched = false;
    pPed->GetPlayerData()->m_nDrunkenness = 0;
    pPed->GetPlayerData()->m_bFadeDrunkenness = false;
    pPed->ResetSprintEnergy();

    if (pPed->m_pFire)
    {
        pPed->m_pFire->m_bCreatedByScript = false;
        pPed->m_pFire->Extinguish();
        pPed->m_pFire = NULL;
    }
    pPed->m_PedAudioEntity.TurnOffJetPack();

    pPed->RestartNonPartialAnims();
    pPlayer->MakePlayerSafe(false, PLAYER_SAFE_EXTINGUISH_RANGE);
    pPed->ClearWeaponTarget();
    pPed->SetInitialState();

    pPed->Teleport(s_point + CVector(0.0f, 0.0f, 1.0f), false);
    pPed->m_fCurrentHeading = DEGTORAD(s_heading);
    pPed->m_fDesiredHeading = pPed->m_fCurrentHeading;
    pPed->SetHeading(pPed->m_fCurrentHeading);
    pPed->RestoreHeadingRate();

    pPed->SetAreaCode(AREA_MAIN_MAP);
    pPed->m_pLastEntryExit = NULL;
}

static void ResetGame()
{
    CWorld::ClearExcitingStuffFromArea(s_point, RESPAWN_CLEAR_AREA_RANGE, true);
    CReferences::RemoveReferencesToPlayer();
    CGarages::PlayerArrestedOrDied();
    CShopping::RemoveLoadedShop();
    CEntryExitManager::ClearEntryExitStack();
    CGame::currArea = AREA_MAIN_MAP;
    CStreaming::RemoveBuildingsNotInArea(AREA_MAIN_MAP);

    CMessages::ClearMessages(false);
    CHud::ResetWastedText();
    CWeaponEffects::ClearCrossHairs();
    CPostEffects::EffectsOff();
    CTimeCycle::StopExtraColour(false);

    TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
    TheCamera.RestoreWithJumpCut();
    TheCamera.ResetCamShakeForce();
    TheCamera.SetMotionBlur(0, 0, 0, 0, 0);
    CPad::GetPad(0)->DisablePlayerControls = 0;
}

// optimisation: all that's around the point is asked for from the death on. sa-mp read it when the ped was there already
// and stood still meanwhile
static void PreloadPoint()
{
    CColStore::AddCollisionNeededAtPosn(s_point);
    CIplStore::AddIplsNeededAtPosn(s_point);
    CStreaming::AddModelsToRequestList(s_point, 0);
}

void CRespawn::Update()
{
    ZoneScopedN("CRespawn::Update");
    CPlayerInfo* pPlayer = &CWorld::Players[0];
    CPlayerPed* pPed = pPlayer->pPed;
    if (!pPed)
        return;

    if (pPlayer->PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING)
    {
        if (pPed->GetPedState() == PED_DEAD || (pPed->GetPedState() == PED_DIE && pPed->m_nPedFlags.bIsDyingStuck))
        {
            pPed->ClearAdrenaline();
            pPlayer->PlayerState = CPlayerInfo::PLAYERSTATE_HASDIED;
            s_timeOfDeath = CTimer::GetTimeInMilliseconds();
        }
        return;
    }

    CWeaponEffects::ClearCrossHairs();

    // sa-mp: a server that spawns the player itself before the restart (an injured system) is done, the restart would put
    // the ped at the spawn point on top of that, without weapons. what's left of it is what the spawn doesn't reset
    if (pPed->m_nHealth > 0.0f && pPed->GetPedState() != PED_DIE && pPed->GetPedState() != PED_DEAD)
    {
        pPed->m_nTimeOfDeath = 0;
        pPed->m_nPedFlags.bDoBloodyFootprints = false;
        pPed->m_nPhysicalFlags.bRenderScorched = false;
        pPlayer->PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
        return;
    }

    if (CTimer::GetTimeInMilliseconds() - s_timeOfDeath <= RESPAWN_WAIT)
    {
        PreloadPoint();
        return;
    }

    pPlayer->PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
    RevivePed(pPlayer);
    ResetGame();
}
