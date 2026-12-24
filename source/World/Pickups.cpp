#include "Pickups.h"

#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Collision/ColLine.h"
#include "../Collision/Collision.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/WeaponModelInfo.h"
#include "../Network/NetGame.h"
#include "../Network/Pools/PickupPool.h"
#include "../Peds/Events/Events.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Tasks/TaskJumpFall.h"
#include "../Peds/Tasks/TaskTypes.h"
#include "../Renderer/Font.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/World/Coronas.h"
#include "../Renderer/World/PostEffects.h"
#include "../Renderer/World/Shadows.h"
#include "../Vehicles/Heli.h"
#include "../Weapons/Explosion.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponInfo.h"
#include "Camera/Camera.h"
#include "Garages.h"
#include "Objects/Object.h"
#include "Pools.h"
#include "Streaming/Streaming.h"
#include "Water/WaterLevel.h"
#include "Weather/Clock.h"
#include "World.h"

#include <tracy/Tracy.hpp>

#include <string.h>

typedef struct
{
    uint8 r;
    uint8 g;
    uint8 b;
    float scale;
} WeaponPickupDisplay;

CVector CPickups::StaticCamCoors;
int32 CollectPickupBuffer;
int32 CPickups::PlayerOnWeaponPickup;
CPickup CPickups::aPickUps[NUMPICKUPS];
CPickupMessage CPickups::aMessages[NUMPICKUPMESSAGES];
uint16 CPickups::NumMessages;
int32 CPickups::aPickUpsCollected[NUMCOLLECTEDPICKUPS];
uint16 CPickups::CollectedPickUpIndex;
bool CPickups::bPickUpcamActivated;
CEntity* CPickups::pPlayerVehicle;
uint32 CPickups::StaticCamStartTime;
uint8 CPickups::DisplayHelpMessage = 10;

uint16 AmmoForWeapon_OnStreet[47] = {0,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1, 1, 1,   1,   1, 8, 8,   8,   8,  4, 4, 30, 10,
                                     10, 15, 10, 10, 60, 60, 80, 80, 60, 20, 10, 4, 3, 100, 500, 5, 1, 500, 500, 36, 0, 0, 1};

static WeaponPickupDisplay aWeaponDisplay[54] = {
    {128, 128, 128, 1.0f}, {128, 128, 128, 1.0f}, {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f}, {97, 194, 247, 1.0f}, {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},
    {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},  {97, 194, 247, 1.0f},  {97, 97, 97, 1.0f},   {97, 97, 97, 1.0f},   {97, 97, 97, 1.0f},    {97, 97, 97, 1.0f},
    {97, 97, 97, 1.0f},    {97, 97, 97, 1.0f},    {27, 89, 130, 1.0f},   {27, 89, 130, 1.0f},  {27, 89, 130, 1.0f},  {27, 89, 130, 1.0f},   {27, 89, 130, 1.0f},
    {27, 89, 130, 1.0f},   {149, 194, 24, 1.0f},  {149, 194, 24, 1.0f},  {149, 194, 24, 1.0f}, {45, 155, 90, 1.0f},  {45, 155, 90, 1.0f},   {45, 155, 90, 1.0f},
    {255, 227, 79, 1.0f},  {255, 227, 79, 1.0f},  {254, 137, 0, 1.0f},   {254, 137, 0, 1.0f},  {255, 227, 79, 1.0f}, {249, 131, 215, 1.0f}, {249, 131, 215, 1.0f},
    {164, 40, 178, 1.0f},  {164, 40, 178, 1.0f},  {164, 40, 178, 1.0f},  {164, 40, 178, 1.0f}, {164, 40, 178, 1.0f}, {164, 40, 178, 1.0f},  {97, 194, 247, 1.0f},
    {69, 69, 69, 1.0f},    {69, 69, 69, 1.0f},    {69, 69, 69, 1.0f},    {69, 69, 69, 1.0f},   {69, 69, 69, 1.0f},   {255, 100, 100, 1.0f}, {128, 255, 128, 1.0f},
    {100, 100, 255, 1.0f}, {255, 255, 100, 1.0f}, {255, 100, 100, 1.0f}, {54, 104, 44, 1.0f},  {54, 104, 44, 1.0f}};

void CPickups::Init()
{
    int32 C;

    NumMessages = 0;
    for (C = 0; C < NUMPICKUPS; C++)
    {
        aPickUps[C].Type = PICKUP_NONE;
        aPickUps[C].ReferenceIndex = 1;
        aPickUps[C].pObject = NULL;
    }

    for (C = 0; C < NUMCOLLECTEDPICKUPS; C++)
    {
        aPickUpsCollected[C] = 0;
    }
    CollectedPickUpIndex = 0;

    DisplayHelpMessage = 10;
}

void CPickups::ReInit()
{
    int32 C;

    NumMessages = 0;
    for (C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type != PICKUP_NONE)
            aPickUps[C].Remove();
    }

    Init();
}

void CPickups::Update()
{
    ZoneScopedN("CPickups::Update");
    int32 Batch, Index;

    Batch = CTimer::m_FrameCounter % 32;
    for (Index = Batch * NUMPICKUPS / 32; Index < (Batch + 1) * NUMPICKUPS / 32; Index++)
    {
        if (aPickUps[Index].Type != PICKUP_NONE)
        {
            if (aPickUps[Index].IsPickUpCloseEnoughForObjects())
            {
                aPickUps[Index].bIsPickupNearby = true;
                if (aPickUps[Index].State == PUSTATE_ON)
                    if (!aPickUps[Index].pObject)
                    {
                        aPickUps[Index].GiveUsAPickUpObject(&aPickUps[Index].pObject, -1);
                        if (aPickUps[Index].pObject)
                            CWorld::Add(aPickUps[Index].pObject);
                    }
            }
            else
            {
                aPickUps[Index].bIsPickupNearby = false;
                if (aPickUps[Index].pObject)
                    aPickUps[Index].GetRidOfObjects();
            }
        }
    }

    if (CPad::GetPad(0)->CollectPickupJustDown())
        CollectPickupBuffer = 6;
    else
        CollectPickupBuffer = MAX(0, CollectPickupBuffer - 1);

    if (PlayerOnWeaponPickup)
        PlayerOnWeaponPickup = MAX(0, PlayerOnWeaponPickup - 1);

    if (CPad::GetPad(0)->GetTarget())
        CollectPickupBuffer = 0;

    bool bPlayer0CanPickUp;
    bPlayer0CanPickUp = CWorld::Players[0].pPed->PedCanPickUpPickUp();

    Batch = CTimer::m_FrameCounter % 6;
    for (Index = Batch * NUMPICKUPS / 6; Index < (Batch + 1) * NUMPICKUPS / 6; Index++)
    {
        if (aPickUps[Index].Type != PICKUP_NONE && aPickUps[Index].bIsPickupNearby)
        {
            if (bPlayer0CanPickUp && aPickUps[Index].Update(FindPlayerPed(), FindPlayerVehicle(), CWorld::PlayerInFocus))
            {
                AddToCollectedPickupsArray(Index);
            }
        }
    }
}

int32 CPickups::GenerateNewOne(CVector Coors, uint32 ModelIndex, uint8 Type, uint32 ArgMonetaryValue, uint32 ArgMoneyPerDay, bool bPingOutOfPlayer, char* pString)
{
    int32 FreeSlot;
    bool bFoundFreeSlot = false;

    if (!(Type != PICKUP_FLOATINGPACKAGE && Type != PICKUP_NAUTICAL_MINE_INACTIVE && bPingOutOfPlayer == false))
    {
        FreeSlot = NUMPICKUPS - 1;
        while (FreeSlot >= 0 && aPickUps[FreeSlot].Type != PICKUP_NONE)
            FreeSlot--;
        if (FreeSlot >= 0)
            bFoundFreeSlot = true;
    }

    if (!bFoundFreeSlot)
    {
        FreeSlot = 0;
        while (FreeSlot < NUMPICKUPS && aPickUps[FreeSlot].Type != PICKUP_NONE)
            FreeSlot++;
        if (FreeSlot < NUMPICKUPS)
            bFoundFreeSlot = true;
    }

    if (!bFoundFreeSlot)
    {
        FreeSlot = 0;
        while (FreeSlot < NUMPICKUPS && aPickUps[FreeSlot].Type != PICKUP_MONEY)
            FreeSlot++;

        if (FreeSlot >= NUMPICKUPS)
        {
            FreeSlot = 0;
            while (FreeSlot < NUMPICKUPS && aPickUps[FreeSlot].Type != PICKUP_ONCE_TIMEOUT && aPickUps[FreeSlot].Type != PICKUP_ONCE_TIMEOUT_SLOW)
                FreeSlot++;
        }

        if (FreeSlot >= NUMPICKUPS)
            return -1;
        aPickUps[FreeSlot].GetRidOfObjects();
    }

    if (FreeSlot >= NUMPICKUPS)
        return -1;

    aPickUps[FreeSlot].Type = Type;
    aPickUps[FreeSlot].State = PUSTATE_ON;
    aPickUps[FreeSlot].MonetaryValue = ArgMonetaryValue;
    aPickUps[FreeSlot].MoneyPerDay = ArgMoneyPerDay;
    aPickUps[FreeSlot].CurrentValue = 0.0f;
    aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds();
    aPickUps[FreeSlot].bHelpMessageDisplayed = false;
    aPickUps[FreeSlot].bNoAmmo = bPingOutOfPlayer;

    if (Type == PICKUP_ONCE_TIMEOUT)
    {
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + 20000;
    }
    if (Type == PICKUP_ONCE_TIMEOUT_SLOW)
    {
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + 120000;
    }
    if (Type == PICKUP_MONEY)
    {
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + 30000;
    }
    if (Type == PICKUP_MINE_INACTIVE || Type == PICKUP_MINE_ARMED)
    {
        aPickUps[FreeSlot].Type = PICKUP_MINE_INACTIVE;
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + 1500;
    }

    if (Type == PICKUP_NAUTICAL_MINE_INACTIVE || Type == PICKUP_NAUTICAL_MINE_ARMED)
    {
        aPickUps[FreeSlot].Type = PICKUP_NAUTICAL_MINE_INACTIVE;
        aPickUps[FreeSlot].RegenerationTime = CTimer::GetTimeInMilliseconds() + 1500;
    }

    aPickUps[FreeSlot].MI = ModelIndex;

    aPickUps[FreeSlot].TextIndex = CPickup::FindTextIndexForString(pString);

    aPickUps[FreeSlot].SetCoors(Coors);

    aPickUps[FreeSlot].bIsPickupNearby = aPickUps[FreeSlot].IsPickUpCloseEnoughForObjects();
    aPickUps[FreeSlot].pObject = NULL;

    if (aPickUps[FreeSlot].bIsPickupNearby)
    {
        aPickUps[FreeSlot].GiveUsAPickUpObject(&aPickUps[FreeSlot].pObject, -1);
        if (aPickUps[FreeSlot].pObject)
            CWorld::Add(aPickUps[FreeSlot].pObject);
    }

    return GetNewUniquePickupIndex(FreeSlot);
}

eWeaponType CPickups::WeaponForModel(int32 MI)
{
    CBaseModelInfo* pModelInfo;

    if (MI == MODEL_BODYARMOUR)
        return WEAPONTYPE_ARMOUR;
    if (MI == MODEL_HEALTH)
        return WEAPONTYPE_LAST_WEAPONTYPE;
    if (MI == MODEL_ADRENALINE)
        return WEAPONTYPE_ARMOUR;
    // the jetpack's model
    if (MI == MODEL_JETPACK)
        return WEAPONTYPE_LAST_WEAPONTYPE;
    if (MI != -1)
    {
        pModelInfo = CModelInfo::GetModelInfo(MI);
        if (pModelInfo->GetModelType() == MI_TYPE_WEAPON)
            return (eWeaponType)((CWeaponModelInfo*)pModelInfo)->GetWeaponInfo();
    }
    return WEAPONTYPE_UNARMED;
}

bool CPickups::IsPickUpPickedUp(int32 PickUpNum)
{
    uint32 loop;
    for (loop = 0; loop < NUMCOLLECTEDPICKUPS; loop++)
    {
        if (aPickUpsCollected[loop] == PickUpNum)
        {
            aPickUpsCollected[loop] = 0;
            return true;
        }
    }
    return false;
}

void CPickups::RemovePickUp(int32 PickUpNum)
{
    int32 ActualIndex;
    ActualIndex = GetActualPickupIndex(PickUpNum);
    if (ActualIndex == -1)
        return;
    aPickUps[ActualIndex].Remove();
}

void CPickups::UpdateMoneyPerDay(int32 PickUpNum, uint16 NewVal)
{
    int32 ActualIndex;
    ActualIndex = GetActualPickupIndex(PickUpNum);
    if (ActualIndex == -1)
        return;
    aPickUps[ActualIndex].MoneyPerDay = NewVal;
}

bool CPickup::Update(CPlayerPed* pPlayerPed, CVehicle* pPlayerVehicle, int32 PlayerNum)
{
    float DistanceSqr, TempZ;
    bool bMineExplodes;
    CVehicle* pVeh;
    int32 i;
    bool ReturnValue = false;

    if (pObject)
        pObject->SetPosition(GetCoors());

    if (Type == PICKUP_ASSET_REVENUE)
    {
        uint32 TimeExpired = CTimer::GetTimeInMilliseconds() - RegenerationTime;
        RegenerationTime = CTimer::GetTimeInMilliseconds();

        if ((FindPlayerCoors() - GetCoors()).Magnitude() > 10.0f)
            CurrentValue += (MoneyPerDay * TimeExpired) / 1440000.0f;

        CurrentValue = CMaths::Min(CurrentValue, MonetaryValue);
        if (pObject)
        {
            if (CurrentValue < 10.0f)
                pObject->ObjectMessageAmount = 0;
            else
                pObject->ObjectMessageAmount = CurrentValue / 5.0f;
        }
    }

    if (State == PUSTATE_ON)
    {
        if (pObject == NULL)
        {
            GiveUsAPickUpObject(&pObject, -1);
            if (pObject)
                CWorld::Add(pObject);
        }

        if (pObject)
        {
            if (Type == PICKUP_MINE_INACTIVE || Type == PICKUP_MINE_ARMED || Type == PICKUP_NAUTICAL_MINE_INACTIVE || Type == PICKUP_NAUTICAL_MINE_ARMED ||
                Type == PICKUP_FLOATINGPACKAGE || Type == PICKUP_FLOATINGPACKAGE_FLOATING)
            {
                switch (Type)
                {
                    case PICKUP_MINE_INACTIVE:
                        if (pPlayerVehicle && !pPlayerVehicle->IsSphereTouchingVehicle(pObject->GetPosition().x, pObject->GetPosition().y, pObject->GetPosition().z, 2.0f))
                        {
                            Type = PICKUP_MINE_ARMED;
                            RegenerationTime = CTimer::GetTimeInMilliseconds() + 10000;
                        }
                        break;
                    case PICKUP_NAUTICAL_MINE_ARMED:
                        if (CWaterLevel::GetWaterLevel(pObject->m_pMat->GetTranslate().x, pObject->m_pMat->GetTranslate().y, pObject->m_pMat->GetTranslate().z + 5.0f, &TempZ, true,
                                                       NULL))
                            pObject->m_pMat->GetTranslate().z = TempZ + 0.6f;

                        pObject->UpdateRwMatrix();
                        pObject->UpdateRwFrame();
                    case PICKUP_MINE_ARMED:
                    {
                        bMineExplodes = false;
                        if (CTimer::GetTimeInMilliseconds() > RegenerationTime)
                            bMineExplodes = true;

                        CVehiclePool& VehiclePool = CPools::GetVehiclePool();

                        i = VehiclePool.GetSize();
                        while (i--)
                        {
                            pVeh = VehiclePool.GetSlot(i);
                            if (pVeh && pVeh->IsSphereTouchingVehicle(pObject->GetPosition().x, pObject->GetPosition().y, pObject->GetPosition().z, 1.5f))
                                bMineExplodes = true;
                        }

                        if (bMineExplodes)
                        {
                            CExplosion::AddExplosion(NULL, NULL, EXP_TYPE_MINE, pObject->GetPosition(), 0, true, -1.0f, false);
                            Remove();
                        }
                        break;
                    }
                    case PICKUP_NAUTICAL_MINE_INACTIVE:
                    {
                        if (CWaterLevel::GetWaterLevel(pObject->m_pMat->GetTranslate().x, pObject->m_pMat->GetTranslate().y, pObject->m_pMat->GetTranslate().z + 5.0f, &TempZ, true,
                                                       NULL))
                            pObject->m_pMat->GetTranslate().z = TempZ + 0.6f;

                        pObject->UpdateRwMatrix();
                        pObject->UpdateRwFrame();

                        CVehiclePool& VehiclePool2 = CPools::GetVehiclePool();
                        bool bTouchingSomeOne = false;
                        i = VehiclePool2.GetSize();
                        while (i--)
                        {
                            pVeh = VehiclePool2.GetSlot(i);
                            if (pVeh && pVeh->IsSphereTouchingVehicle(pObject->GetPosition().x, pObject->GetPosition().y, pObject->GetPosition().z, 2.0f))
                                bTouchingSomeOne = true;
                        }

                        if (!bTouchingSomeOne)
                        {
                            Type = PICKUP_NAUTICAL_MINE_ARMED;
                            RegenerationTime = CTimer::GetTimeInMilliseconds() + 10000;
                        }
                        break;
                    }
                    case PICKUP_FLOATINGPACKAGE:
                        pObject->m_vecMoveSpeed.z -= CTimer::GetTimeStep() * 0.01f;
                        pObject->SetPosition(pObject->GetPosition() + pObject->m_vecMoveSpeed * CTimer::GetTimeStep());
                        pObject->UpdateRwMatrix();
                        pObject->UpdateRwFrame();

                        if (CWaterLevel::GetWaterLevel(pObject->m_pMat->GetTranslate().x, pObject->m_pMat->GetTranslate().y, pObject->m_pMat->GetTranslate().z + 5.0f, &TempZ, true,
                                                       NULL))
                        {
                            if (TempZ >= pObject->m_pMat->GetTranslate().z)
                                Type = PICKUP_FLOATINGPACKAGE_FLOATING;
                        }
                        break;
                    case PICKUP_FLOATINGPACKAGE_FLOATING:
                        if (CWaterLevel::GetWaterLevel(pObject->m_pMat->GetTranslate().x, pObject->m_pMat->GetTranslate().y, pObject->m_pMat->GetTranslate().z + 5.0f, &TempZ, true,
                                                       NULL))
                            pObject->m_pMat->GetTranslate().z = TempZ;

                        pObject->UpdateRwMatrix();
                        pObject->UpdateRwFrame();

                        if (pPlayerVehicle && pPlayerVehicle->IsSphereTouchingVehicle(pObject->GetPosition().x, pObject->GetPosition().y, pObject->GetPosition().z, 2.0f))
                        {
                            Remove();
                            ReturnValue = true;
                            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_DRUGS, 0.0f, 1.0f);
                        }
                        break;
                }
            }
            else
            {
                bool bPickedUp = false;

                if (pObject->GetModelIndex() == MODEL_BRIBE)
                {
                    if (pPlayerVehicle)
                    {
                        if (pPlayerVehicle->IsSphereTouchingVehicle(pObject->GetPosition().x, pObject->GetPosition().y, pObject->GetPosition().z, 2.0f))
                            bPickedUp = true;
                    }
                    else
                    {
                        if (ABS(pPlayerPed->GetPosition().z - pObject->GetPosition().z) < 2.0f &&
                            (pPlayerPed->GetPosition().x - pObject->GetPosition().x) * (pPlayerPed->GetPosition().x - pObject->GetPosition().x) +
                                    (pPlayerPed->GetPosition().y - pObject->GetPosition().y) * (pPlayerPed->GetPosition().y - pObject->GetPosition().y) <
                                1.8f)
                            bPickedUp = true;
                    }
                }
                else if (pObject->GetModelIndex() == MODEL_CAMERAPICKUP)
                {
                    bPickedUp = false;
                }
                else if ((pObject->GetModelIndex() != MODEL_PICKUPSAVE && pObject->GetModelIndex() != MODEL_KILLFRENZY2PLYR) || pPlayerPed->CanPlayerStartMission())
                {
                    if (pPlayerVehicle == NULL && pPlayerPed->IsAlive())
                    {
                        if (ABS(pPlayerPed->GetPosition().z - pObject->GetPosition().z) < 2.0f)
                            if ((pPlayerPed->GetPosition().x - pObject->GetPosition().x) * (pPlayerPed->GetPosition().x - pObject->GetPosition().x) +
                                    (pPlayerPed->GetPosition().y - pObject->GetPosition().y) * (pPlayerPed->GetPosition().y - pObject->GetPosition().y) <
                                1.8f)
                                bPickedUp = true;
                    }
                }

                if (pObject->m_nObjectFlags.bDoPreRenderButDontRender)
                    bPickedUp = false;

                if (pPlayerPed->GetPadFromPlayer() && pPlayerPed->GetPadFromPlayer()->IsDisabled() && pObject->GetModelIndex() == MODEL_JETPACK)
                    bPickedUp = false;

                if (bPickedUp)
                {
                    if (pNetGame && pNetGame->GetPickupPool()) // sa-mp: report pickup to server
                        pNetGame->GetPickupPool()->PickedUp((int32)(this - CPickups::aPickUps));
                    if (Type != PICKUP_COLLECTABLE1 && Type != PICKUP_MONEY && Type != PICKUP_MINE_INACTIVE && Type != PICKUP_MINE_ARMED && Type != PICKUP_NAUTICAL_MINE_INACTIVE &&
                        Type != PICKUP_FLOATINGPACKAGE && Type != PICKUP_FLOATINGPACKAGE_FLOATING && Type != PICKUP_ASSET_REVENUE && Type != PICKUP_PROPERTY_LOCKED &&
                        Type != PICKUP_PROPERTY_FORSALE && Type != PICKUP_MONEY_DOESNTDISAPPEAR)
                    {
                        eWeaponType weaponType = CPickups::WeaponForModel(pObject->GetModelIndex());

                        if (weaponType >= 0 && weaponType < WEAPONTYPE_LAST_WEAPONTYPE)
                        {
                            if (weaponType != WEAPONTYPE_UNARMED)
                            {
                                int32 Slot = CWeaponInfo::GetWeaponInfo(weaponType, WEAPONSKILL_STD)->m_nWeaponSlot;
                                int32 PlayersWeaponInSlot = pPlayerPed->m_WeaponSlots[Slot].m_eWeaponType;

                                if (PlayersWeaponInSlot != weaponType)
                                {
                                    if (CStreaming::HasModelLoaded(pObject->GetModelIndex()) != true)
                                    {
                                        bPickedUp = false;
                                    }
                                    else if (PlayersWeaponInSlot != WEAPONTYPE_UNARMED &&
                                             (pPlayerPed->m_WeaponSlots[Slot].m_nAmmoTotal != 0 || CWeapon::WeaponGroupSharesAmmo(Slot)))
                                    {
                                        CPickups::PlayerOnWeaponPickup = 6;

                                        if (CWeapon::WeaponGroupSharesAmmo(Slot) &&
                                            (Type == PICKUP_ONCE_TIMEOUT || Type == PICKUP_ONCE || Type == PICKUP_ON_STREET || Type == PICKUP_ONCE_FOR_MISSION))
                                        {
                                            ExtractAmmoFromPickup(pPlayerPed);
                                            pPlayerPed->m_WeaponSlots[Slot].Reload(NULL);
                                        }

                                        if (!CPickups::PlayerCanPickUpThisWeaponTypeAtThisMoment(weaponType))
                                            bPickedUp = false;
                                        else
                                        {
                                            if (!CPad::GetPad(0)->GetTarget() && CPickups::DisplayHelpMessage && !bHelpMessageDisplayed)
                                            {
                                                if (CPickups::DisplayHelpMessage > 0)
                                                    CPickups::DisplayHelpMessage--;
                                                bHelpMessageDisplayed = true;
                                            }
                                        }

                                        if (CollectPickupBuffer == 0)
                                            bPickedUp = false;

                                        if (CTimer::GetTimeInMilliseconds() - pPlayerPed->GetPlayerData()->m_LastTimeFiring < 1500)
                                            bPickedUp = false;
                                    }
                                    else
                                    {
                                        if (CTimer::GetTimeInMilliseconds() - pPlayerPed->GetPlayerData()->m_LastTimeFiring < 1500 ||
                                            !CPickups::PlayerCanPickUpThisWeaponTypeAtThisMoment(weaponType))
                                        {
                                            CPickups::PlayerOnWeaponPickup = 6;
                                            bPickedUp = false;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                if (bPickedUp)
                {
                    if (!((pObject->GetModelIndex() == MODEL_BODYARMOUR && pPlayerPed->m_nArmour > CWorld::Players[PlayerNum].MaxArmour - 0.2f) ||
                          (pObject->GetModelIndex() == MODEL_HEALTH && pPlayerPed->m_nHealth > CWorld::Players[PlayerNum].MaxHealth - 0.2f) ||
                          pObject->GetModelIndex() == MODEL_BRIBE || (pObject->GetModelIndex() == MODEL_JETPACK && pPlayerPed->GetPedIntelligence()->GetTaskJetPack()) ||
                          (Type == PICKUP_ASSET_REVENUE && CurrentValue < 10.0f)))
                    {
                        if (pObject->GetModelIndex() != MODEL_PROPERTY_LOCKED && pObject->GetModelIndex() != MODEL_PROPERTY_FSALE && Type != PICKUP_2P)
                            CPad::GetPad(0)->StartShake(120, 100, 0);

                        eWeaponType weaponType = CPickups::WeaponForModel(pObject->GetModelIndex());

                        switch (Type)
                        {
                            case PICKUP_ON_STREET:
                            case PICKUP_ON_STREET_SLOW:
                                if (!CPickups::GivePlayerGoodiesWithPickUpMI(pObject->GetModelIndex(), PlayerNum))
                                {
                                    if (!pPlayerPed->DoesPlayerWantNewWeapon(weaponType, false))
                                        break;

                                    if (weaponType != WEAPONTYPE_UNARMED)
                                    {
                                        if (MonetaryValue != 0)
                                        {
                                            pPlayerPed->GiveDelayedWeapon(weaponType, MonetaryValue);

                                            if (pPlayerPed->GetPlayerData()->m_nChosenWeapon == pPlayerPed->GetWeaponSlot(WEAPONTYPE_UNARMED))
                                                pPlayerPed->GetPlayerData()->m_nChosenWeapon = pPlayerPed->GetWeaponSlot(weaponType);
                                        }
                                        else
                                        {
                                            if (!bNoAmmo)
                                                pPlayerPed->GiveDelayedWeapon(weaponType, AmmoForWeapon_OnStreet[weaponType]);
                                            else
                                                pPlayerPed->GiveDelayedWeapon(weaponType, 0);

                                            if (pPlayerPed->GetPlayerData()->m_nChosenWeapon == pPlayerPed->GetWeaponSlot(WEAPONTYPE_UNARMED))
                                                pPlayerPed->GetPlayerData()->m_nChosenWeapon = pPlayerPed->GetWeaponSlot(weaponType);
                                        }
                                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_WEAPON, 0.0f, 1.0f);
                                    }
                                    else if (pObject->GetModelIndex() == MODEL_CAMERAPICKUP && pPlayerVehicle)
                                    {
                                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);

                                        CPickups::bPickUpcamActivated = true;
                                        CPickups::pPlayerVehicle = FindPlayerVehicle();
                                        CPickups::StaticCamCoors = pObject->GetPosition();
                                        CPickups::StaticCamStartTime = CTimer::GetTimeInMilliseconds();
                                    }
                                }

                                switch (Type)
                                {
                                    case PICKUP_ON_STREET:
                                        RegenerationTime = CTimer::GetTimeInMilliseconds() + 30000;
                                        break;
                                    case PICKUP_ON_STREET_SLOW:
                                        if (pObject->GetModelIndex() == MODEL_BRIBE)
                                            RegenerationTime = CTimer::GetTimeInMilliseconds() + 300000;
                                        else
                                            RegenerationTime = CTimer::GetTimeInMilliseconds() + 360000;
                                        break;
                                }

                                ReturnValue = true;
                                GetRidOfObjects();
                                State = PUSTATE_OFF;
                                break;
                            case PICKUP_ONCE:
                            case PICKUP_ONCE_TIMEOUT:
                            case PICKUP_ONCE_TIMEOUT_SLOW:
                            case PICKUP_ONCE_FOR_MISSION:
                                if (!CPickups::GivePlayerGoodiesWithPickUpMI(pObject->GetModelIndex(), PlayerNum))
                                {
                                    if (!pPlayerPed->DoesPlayerWantNewWeapon(weaponType, false))
                                    {
                                        ExtractAmmoFromPickup(pPlayerPed);
                                        break;
                                    }

                                    if (weaponType != WEAPONTYPE_UNARMED)
                                    {
                                        if (MonetaryValue != 0)
                                            pPlayerPed->GiveDelayedWeapon(weaponType, MonetaryValue);
                                        else
                                        {
                                            if (bNoAmmo)
                                                pPlayerPed->GiveDelayedWeapon(weaponType, 0);
                                            else
                                                pPlayerPed->GiveDelayedWeapon(weaponType, AmmoForWeapon_OnStreet[weaponType]);
                                        }

                                        if (pPlayerPed->GetPlayerData()->m_nChosenWeapon == pPlayerPed->GetWeaponSlot(WEAPONTYPE_UNARMED))
                                            pPlayerPed->GetPlayerData()->m_nChosenWeapon = pPlayerPed->GetWeaponSlot(weaponType);
                                    }

                                    if (pObject->GetModelIndex() != MODEL_PICKUPSAVE)
                                    {
                                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_WEAPON, 0.0f, 1.0f);
                                    }
                                }
                                ReturnValue = true;
                                Remove();
                                break;
                            case PICKUP_MONEY:
                            case PICKUP_MONEY_DOESNTDISAPPEAR:
                                CWorld::Players[0].Score += MonetaryValue;
                                ReturnValue = true;
                                Remove();
                                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_MONEY, 0.0f, 1.0f);
                                break;
                            case PICKUP_ASSET_REVENUE:
                                CWorld::Players[PlayerNum].Score += CurrentValue;
                                CurrentValue = 0.0f;
                                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_MONEY, 0.0f, 1.0f);
                                break;
                            case PICKUP_PROPERTY_LOCKED:
                                if (!bHelpMessageDisplayed)
                                {
                                    bHelpMessageDisplayed = true;
                                }
                                break;
                            case PICKUP_PROPERTY_FORSALE:
                                if (CollectPickupBuffer && CWorld::Players[CWorld::PlayerInFocus].Score >= MonetaryValue)
                                {
                                    CWorld::Players[CWorld::PlayerInFocus].Score -= MonetaryValue;
                                    ReturnValue = true;
                                    Remove();
                                }
                                break;
                            case PICKUP_2P:
                                if (CPad::GetPad(1)->InputHowLongAgo() < 500)
                                {
                                    CHud::m_Wants_To_Draw_Hud = true;
                                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_MONEY, 0.0f, 1.0f);
                                    ReturnValue = true;
                                    Remove();
                                }
                                else if (!bHelpMessageDisplayed)
                                {
                                    bHelpMessageDisplayed = true;
                                }
                                break;
                        }
                    }
                }
            }

            if (State == PUSTATE_ON)
            {
                if ((Type == PICKUP_ONCE_TIMEOUT || Type == PICKUP_ONCE_TIMEOUT_SLOW || Type == PICKUP_MONEY) && CTimer::GetTimeInMilliseconds() > RegenerationTime)
                    Remove();
            }
        }
    }
    else if (CTimer::GetTimeInMilliseconds() > RegenerationTime)
    {
        DistanceSqr = ((FindPlayerCoors().x) - GetCoorsX()) * (FindPlayerCoors().x - GetCoorsX()) + (FindPlayerCoors().y - GetCoorsY()) * (FindPlayerCoors().y - GetCoorsY());

        if (DistanceSqr > 100.0f || (Type == PICKUP_IN_SHOP && DistanceSqr > 2.4f))
        {
            GiveUsAPickUpObject(&pObject, -1);
            if (pObject)
            {
                CWorld::Add(pObject);
                State = PUSTATE_ON;
            }
        }
    }

    return ReturnValue;
}

void CPickup::Remove()
{
    int32 UniqueIndex, ActualIndex;

    ActualIndex = (int32)(this - CPickups::aPickUps);
    UniqueIndex = CPickups::GetUniquePickupIndex(ActualIndex);

    CRadar::ClearBlipForEntity(BLIPTYPE_PICKUP, UniqueIndex);
    GetRidOfObjects();
    Type = PICKUP_NONE;
    State = PUSTATE_OFF;
}

void CPickup::ExtractAmmoFromPickup(CPlayerPed* pPlayerPed)
{
    eWeaponType weaponType = CPickups::WeaponForModel(pObject->GetModelIndex());
    int32 slot = CWeaponInfo::GetWeaponInfo(weaponType, WEAPONSKILL_STD)->m_nWeaponSlot;

    if (Type != PICKUP_IN_SHOP)
    {
        if (CWeapon::WeaponGroupSharesAmmo(slot))
        {
            if (MonetaryValue)
            {
                pPlayerPed->GrantAmmo(weaponType, MonetaryValue);
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_WEAPON, 0.0f, 1.0f);
            }
            else if (!bNoAmmo)
            {
                pPlayerPed->GrantAmmo(weaponType, AmmoForWeapon_OnStreet[weaponType]);
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_WEAPON, 0.0f, 1.0f);
            }
            MonetaryValue = 0;
            bNoAmmo = true;
        }
    }
}

bool CPickup::IsPickUpCloseEnoughForObjects()
{
    return (TheCamera.GetPosition() - GetCoors()).Magnitude2D() < 10000.0f; // 100 in the original
}

void CPickup::GetRidOfObjects()
{
    if (pObject)
    {
        CWorld::Remove(pObject);
        delete pObject;
        pObject = NULL;
    }
}

bool CPickup::PickUpShouldBeInvisible()
{
    if (TheCamera.m_WideScreenOn && Type != PICKUP_ASSET_REVENUE && MI != MODEL_FIRE_EX)
        return true;

    return false;
}

void CPickups::DoPickUpEffects(CEntity* pEntity)
{
    CVector Coors;
    int16 Index = WEAPONTYPE_LAST_WEAPONTYPE; // into aWeaponDisplay: a weapon type, or one of the slots past the weapons for the other pickups
    float a, ca, sa;
    float Distance;
    bool bShine = false;

    CPickup* pPickUp = FindPickUpForThisObject((CObject*)pEntity);

    if (pEntity->GetModelIndex() == MODEL_CAMERAPICKUP)
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA)
        {
            ((CObject*)pEntity)->m_nObjectFlags.bDoPreRenderButDontRender = false;
            bShine = true;
        }
        else
        {
            ((CObject*)pEntity)->m_nObjectFlags.bDoPreRenderButDontRender = true;

            if (CClock::GetGameClockHours() < 5 || CPostEffects::IsVisionFXActive())
            {
                int32 Colour = CGeneral::GetRandomNumberInRange(100, 150);
                float Size = (CMaths::Sin((CTimer::GetTimeInMilliseconds() & 8191) * (6.28f / 8192.0f)) + 1.7f) * 3.7f;
                CCoronas::RegisterCorona((uintptr_t)pPickUp + 29, NULL, Colour, Colour * 0.7f, Colour * 0.7f, 255, pEntity->GetPosition(), Size, 100.0f,
                                         CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, 0, 0.0f, false,
                                         CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
            }
        }
    }
    else
    {
        ((CObject*)pEntity)->m_nObjectFlags.bDoPreRenderButDontRender = pPickUp->PickUpShouldBeInvisible();
    }

    if (((CObject*)pEntity)->m_nObjectFlags.bDoPreRenderButDontRender)
        return;

    // the pickups that aren't weapons keep the first slot past the weapons
    int32 mi = pEntity->GetModelIndex();
    if (mi == MODEL_BODYARMOUR)
        Index = WEAPONTYPE_ARMOUR;
    else if (mi == MODEL_BIGDOLLAR)
        Index = 53; // aWeaponDisplay's last slot
    else if (mi != MODEL_ADRENALINE && mi != MODEL_BRIBE && mi != MODEL_INFO && mi != MODEL_KILLFRENZY && mi != MODEL_HEALTH && mi != MODEL_BONUS && mi != MODEL_PROPERTY_LOCKED &&
             mi != MODEL_PROPERTY_FSALE && mi != MODEL_PICKUPSAVE && mi != MODEL_CLOTHESP)
        Index = WeaponForModel(mi);

    if (((CObject*)pEntity)->m_nObjectFlags.bPickUpCostsMoney || ((CObject*)pEntity)->m_nObjectFlags.bPickUpOutOfStock || ((CObject*)pEntity)->ObjectMessage ||
        ((CObject*)pEntity)->ObjectMessageAmount)
    {
        Distance = CMaths::Sqrt((TheCamera.GetPosition().x - pEntity->GetPosition().x) * (TheCamera.GetPosition().x - pEntity->GetPosition().x) +
                                (TheCamera.GetPosition().y - pEntity->GetPosition().y) * (TheCamera.GetPosition().y - pEntity->GetPosition().y));
        if (Distance < 14.0f)
        {
            if (NumMessages < NUMPICKUPMESSAGES)
            {
                rw::V3d ScreenCoors, In;
                float ScaleX, ScaleY;

                In.x = pEntity->GetPosition().x;
                In.y = pEntity->GetPosition().y;
                In.z = pEntity->GetPosition().z + 0.7f;

                if (CSprite::CalcScreenCoors(In, &ScreenCoors, &ScaleX, &ScaleY, true, true))
                {
                    aMessages[NumMessages].ScreenX = ScreenCoors.x;
                    aMessages[NumMessages].ScreenY = ScreenCoors.y;
                    aMessages[NumMessages].ScaleX = ScaleX;
                    aMessages[NumMessages].ScaleY = ScaleY;
                    aMessages[NumMessages].R = aWeaponDisplay[Index].r;
                    aMessages[NumMessages].G = aWeaponDisplay[Index].g;
                    aMessages[NumMessages].B = aWeaponDisplay[Index].b;
                    aMessages[NumMessages].A = (1.0f - Distance / 14.0f) * 255.0f;
                    if (((CObject*)pEntity)->m_nObjectFlags.bPickUpOutOfStock)
                    {
                        aMessages[NumMessages].bOutOfStock = true;
                    }
                    else
                    {
                        aMessages[NumMessages].bOutOfStock = false;
                    }

                    aMessages[NumMessages].MessageNumber = ((CObject*)pEntity)->ObjectMessage;
                    aMessages[NumMessages].Amount = ((CObject*)pEntity)->ObjectMessageAmount * 5;

                    if (pEntity->GetModelIndex() == MODEL_PROPERTY_LOCKED)
                    {
                        aMessages[NumMessages].pGxtString = TheText.Get(CPickup::FindStringForTextIndex(FindPickUpForThisObject((CObject*)pEntity)->TextIndex));
                        aMessages[NumMessages].bInsertAmountInString = false;
                    }
                    else if (pEntity->GetModelIndex() == MODEL_PROPERTY_FSALE)
                    {
                        aMessages[NumMessages].pGxtString = TheText.Get(CPickup::FindStringForTextIndex(FindPickUpForThisObject((CObject*)pEntity)->TextIndex));
                        aMessages[NumMessages].bInsertAmountInString = true;
                    }
                    else
                    {
                        aMessages[NumMessages].pGxtString = NULL;
                        aMessages[NumMessages].bInsertAmountInString = false;
                    }

                    NumMessages++;
                }
            }
        }
    }

    float SizeX = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMax.x - CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMin.x;
    float SizeY = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMax.y - CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMin.y;
    float SizeZ = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMax.z - CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBox().m_vecMin.z;
    float Size = MAX(SizeX, MAX(SizeY, SizeZ));

    float Scale = (MAX(1.0f, 1.2f / Size) - 1.0f) * 0.6f + 1.0f;

    if (pEntity->GetModelIndex() == MODEL_MINIGUN)
        Scale = 1.2f;

    a = (CTimer::GetTimeInMilliseconds() & 2047) * (6.26f / 2048.0f);
    ca = CMaths::Cos(a) * Scale;
    sa = CMaths::Sin(a) * Scale;

    pEntity->GetMatrix().GetRight().x = ca;
    pEntity->GetMatrix().GetRight().y = sa;
    pEntity->GetMatrix().GetRight().z = 0.0f;
    pEntity->GetMatrix().GetForward().x = -sa;
    pEntity->GetMatrix().GetForward().y = ca;
    pEntity->GetMatrix().GetForward().z = 0.0f;
    pEntity->GetMatrix().GetUp().x = 0.0f;
    pEntity->GetMatrix().GetUp().y = 0.0f;
    pEntity->GetMatrix().GetUp().z = Scale;
}

void CPickups::DoCollectableEffects(CEntity* pEntity)
{
    CVector Coors;
    float Brightness, ColourMult, a, ca, sa;
    float DistToPlayer;

    Coors = pEntity->GetPosition();

    DistToPlayer = (TheCamera.GetPosition() - Coors).Magnitude();

    if (DistToPlayer < 14.0f)
    {
        Brightness = 0.5f + 0.5f * CMaths::Sin(((CTimer::GetTimeInMilliseconds() + (uint32)(uintptr_t)pEntity) & 2047) * (6.28f / 2048.0f));
        ColourMult = (14.0f - DistToPlayer) * Brightness / 14.0f;
        CShadows::StoreStaticShadow((uintptr_t)pEntity, SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &Coors, 2.0f, 0.0f, 0.0f, -2.0f, 0, (uint8)(ColourMult * 255.0f),
                                    (uint8)(ColourMult * 255.0f), (uint8)(ColourMult * 255.0f), 4.0f, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);
        CCoronas::RegisterCorona((uintptr_t)pEntity, NULL, (uint8)(ColourMult * 255.0f), (uint8)(ColourMult * 255.0f), (uint8)(ColourMult * 255.0f), 255, Coors, 0.6f, 40.0f,
                                 CCoronas::CORONATYPE_TORUS, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, 0, 0.0f, false,
                                 CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
    }

    a = (CTimer::GetTimeInMilliseconds() & 4095) * (6.26f / 4096.0f);
    ca = CMaths::Cos(a);
    sa = CMaths::Sin(a);

    pEntity->GetMatrix().GetRight().x = ca;
    pEntity->GetMatrix().GetRight().y = sa;
    pEntity->GetMatrix().GetRight().z = 0.0f;
    pEntity->GetMatrix().GetForward().x = -sa;
    pEntity->GetMatrix().GetForward().y = ca;
    pEntity->GetMatrix().GetForward().z = 0.0f;
    pEntity->GetMatrix().GetUp().x = 0.0f;
    pEntity->GetMatrix().GetUp().y = 0.0f;
    pEntity->GetMatrix().GetUp().z = 1.0f;
}

void CPickups::DoMoneyEffects(CEntity* pEntity)
{
    CVector Coors;
    float a, ca, sa;

    a = (CTimer::GetTimeInMilliseconds() & 2047) * (6.26f / 2048.0f);
    ca = CMaths::Cos(a);
    sa = CMaths::Sin(a);

    pEntity->GetMatrix().GetRight().x = ca;
    pEntity->GetMatrix().GetRight().y = sa;
    pEntity->GetMatrix().GetRight().z = 0.0f;
    pEntity->GetMatrix().GetForward().x = -sa;
    pEntity->GetMatrix().GetForward().y = ca;
    pEntity->GetMatrix().GetForward().z = 0.0f;
    pEntity->GetMatrix().GetUp().x = 0.0f;
    pEntity->GetMatrix().GetUp().y = 0.0f;
    pEntity->GetMatrix().GetUp().z = 1.0f;
}

void CPickups::DoMineEffects(CEntity* pEntity)
{
    CVector Coors;
    float Brightness, ColourMult, a, ca, sa;
    float DistToPlayer;

    Coors = pEntity->GetPosition();

    DistToPlayer = (TheCamera.GetPosition() - Coors).Magnitude();

    if (DistToPlayer < 20.0f)
    {
        Brightness = 0.5f + 0.5f * CMaths::Sin(((CTimer::GetTimeInMilliseconds() + (uint32)(uintptr_t)pEntity) & 511) * (6.28f / 512.0f));
        ColourMult = (20.0f - DistToPlayer) * Brightness / 20.0f;
        CShadows::StoreStaticShadow((uintptr_t)pEntity, SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &Coors, 2.0f, 0.0f, 0.0f, -2.0f, 0, (uint8)(ColourMult * 64.0f), 0, 0, 4.0f, 1.0f,
                                    STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);
        CCoronas::RegisterCorona((uintptr_t)pEntity, NULL, (uint8)(ColourMult * 64.0f), 0, 0, 255, Coors, 0.6f, 60.0f, CCoronas::CORONATYPE_TORUS, CCoronas::FLARETYPE_NONE,
                                 CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, 0, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
    }

    a = (CTimer::GetTimeInMilliseconds() & 1023) * (6.26f / 1024.0f);
    ca = CMaths::Cos(a);
    sa = CMaths::Sin(a);

    pEntity->GetMatrix().GetRight().x = ca;
    pEntity->GetMatrix().GetRight().y = sa;
    pEntity->GetMatrix().GetRight().z = 0.0f;
    pEntity->GetMatrix().GetForward().x = -sa;
    pEntity->GetMatrix().GetForward().y = ca;
    pEntity->GetMatrix().GetForward().z = 0.0f;
    pEntity->GetMatrix().GetUp().x = 0.0f;
    pEntity->GetMatrix().GetUp().y = 0.0f;
    pEntity->GetMatrix().GetUp().z = 1.0f;
}

void CPickups::RenderPickUpText()
{
    int16 Index;
    char* StringToPrint;
    CPickupMessage* pPickUpMsg;

    if (NumMessages >= 1)
    {
        pPickUpMsg = aMessages;
        for (Index = 0; Index < NumMessages; pPickUpMsg++, Index++)
        {
            StringToPrint = NULL;
            if (pPickUpMsg->Amount)
            {
                char amount[16];
                StrPrintf(amount, "$%d", pPickUpMsg->Amount);
                AsciiToGxtChar(amount, gGxtString);
                StringToPrint = gGxtString;
            }
            else if (pPickUpMsg->pGxtString)
            {
                if (pPickUpMsg->bInsertAmountInString)
                {
                    CMessages::InsertNumberInString(pPickUpMsg->pGxtString, pPickUpMsg->Amount, 0, 0, 0, 0, 0, gGxtString);
                    StringToPrint = gGxtString;
                }
                else
                    StringToPrint = pPickUpMsg->pGxtString;
            }
            if (!StringToPrint)
                continue;

            CFont::SetProportional(true);
            CFont::SetBackground(false, false);
            CFont::SetScale(MIN((float)(RsGlobal.screenWidth / 640), pPickUpMsg->ScaleX / 30.0f), MIN((float)(RsGlobal.screenWidth / 640), pPickUpMsg->ScaleY / 30.0f));
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetCentreSize(RsGlobal.screenWidth);
            CFont::SetColor(CRGBA(pPickUpMsg->R, pPickUpMsg->G, pPickUpMsg->B, pPickUpMsg->A));
            CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
            CFont::PrintString(pPickUpMsg->ScreenX, pPickUpMsg->ScreenY, StringToPrint);
        }

        NumMessages = 0;
    }
}

CPickup* CPickups::FindPickUpForThisObject(CObject* pObj)
{
    int32 C;

    for (C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type != PICKUP_NONE && aPickUps[C].pObject == pObj)
            return &aPickUps[C];
    }
    return aPickUps;
}

void CPickups::RemoveUnnecessaryPickups(const CVector& Centre, float Radius)
{
    int32 Pickup;

    for (Pickup = 0; Pickup < NUMPICKUPS; Pickup++)
    {
        if (aPickUps[Pickup].Type == PICKUP_ONCE_TIMEOUT || aPickUps[Pickup].Type == PICKUP_MONEY)
        {
            if ((aPickUps[Pickup].GetCoors() - Centre).Magnitude() < Radius)
                aPickUps[Pickup].Remove();
        }
    }
}

void CPickups::CreateSomeMoney(CVector PickUpCoors, int32 Amount)
{
    int32 Number, i;
    bool bOnGround;

    Number = Amount / 20 + 1;
    Number = MIN(Number, 7);
    Amount /= Number; // each pickup's share

    for (i = 0; i < Number; i++)
    {
        PickUpCoors.x += 1.5f * CMaths::Sin((CGeneral::GetRandomNumber() & 255) * (TWOPI / 256.0f));
        PickUpCoors.y += 1.5f * CMaths::Cos((CGeneral::GetRandomNumber() & 255) * (TWOPI / 256.0f));
        PickUpCoors.z = 0.5f + CWorld::FindGroundZFor3DCoord(PickUpCoors.x, PickUpCoors.y, PickUpCoors.z, &bOnGround, NULL);

        if (bOnGround)
        {
            GenerateNewOne(PickUpCoors, MODEL_MONEY, PICKUP_MONEY, Amount + (CGeneral::GetRandomNumber() & 3), 0, false, NULL);
        }
    }
}

void CPickups::CreatePickupCoorsCloseToCoors(float InX, float InY, float InZ, float* pResultX, float* pResultY, float* pResultZ)
{
    const CVector StartCoors(InX, InY, InZ);
    CVector Temp, Temp2, PickUpCoors;
    int32 i = 0;
    float RandomAngle, Dist;
    bool bOnGround;

    for (i = 0; i < 32; i++)
    {
        PickUpCoors = StartCoors;
        RandomAngle = (CGeneral::GetRandomNumber() & 255) * (TWOPI / 256.0f);
        PickUpCoors.x += 1.5f * CMaths::Sin(RandomAngle);
        PickUpCoors.y += 1.5f * CMaths::Cos(RandomAngle);

        PickUpCoors.z = 0.5f + CWorld::FindGroundZFor3DCoord(PickUpCoors.x, PickUpCoors.y, PickUpCoors.z, &bOnGround, NULL);

        if (bOnGround)
        {
            Temp = StartCoors;
            Temp.z += 0.3f;

            Temp2 = PickUpCoors;
            Temp2 = Temp + (PickUpCoors - Temp) * (((PickUpCoors - Temp).Magnitude() + 0.4f) / (PickUpCoors - Temp).Magnitude());

            Dist = CMaths::Sqrt((PickUpCoors.x - FindPlayerCoors().x) * (PickUpCoors.x - FindPlayerCoors().x) +
                                (PickUpCoors.y - FindPlayerCoors().y) * (PickUpCoors.y - FindPlayerCoors().y));

            if (Dist > 2.0f || i > 16)
            {
                if (i > 16 || !TestForPickupsInBubble(PickUpCoors, 1.3f))
                {
                    if (CWorld::GetIsLineOfSightClear(Temp2, Temp, true, i < 16, false, i < 16, false, false, false))
                    {
                        if (i > 16 || !CWorld::TestSphereAgainstWorld(PickUpCoors, 1.2f, NULL, false, true, false, false, false, false))
                        {
                            *pResultX = PickUpCoors.x;
                            *pResultY = PickUpCoors.y;
                            *pResultZ = PickUpCoors.z;
                            return;
                        }
                    }
                }
            }
        }
    }

    *pResultX = InX;
    *pResultY = InY;
    *pResultZ = InZ + 0.4f;
}

bool CPickups::TestForPickupsInBubble(CVector TestCoors, float Radius)
{
    int32 Pickup;

    for (Pickup = 0; Pickup < NUMPICKUPS; Pickup++)
    {
        if ((aPickUps[Pickup].GetCoors() - TestCoors).Magnitude() < Radius)
            return true;
    }
    return false;
}

bool CPickups::GivePlayerGoodiesWithPickUpMI(uint16 MI, int32 Player)
{
    CPlayerPed* pPlayerPed;

    if (Player > 0)
        pPlayerPed = CWorld::Players[Player].pPed;
    else
        pPlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;

    if (MI == MODEL_ADRENALINE)
    {
        pPlayerPed->GetPlayerData()->m_bAdrenaline = true;
        pPlayerPed->GetPlayerData()->m_AdrenalineEndTime = CTimer::GetTimeInMilliseconds() + 20000;
        pPlayerPed->ResetSprintEnergy();
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_ADRENALINE, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MODEL_BODYARMOUR)
    {
        pPlayerPed->m_nArmour = CWorld::Players[Player].MaxArmour;
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_BODY_ARMOUR, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MODEL_INFO)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MODEL_HEALTH)
    {
        pPlayerPed->m_nHealth = CWorld::Players[Player].MaxHealth;
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_HEALTH, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MODEL_BONUS)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MODEL_BRIBE)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MODEL_KILLFRENZY)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }
    else if (MI == MODEL_JETPACK)
    {
        CTask* pTask = new CTaskSimpleJetPack(NULL, 10.0f, 0, NULL);
        CEventScriptCommand cEvent(TASK_PRIORITY_PRIMARY, pTask, false);
        pPlayerPed->GetPedIntelligence()->AddEvent(cEvent, false);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PICKUP_INFO, 0.0f, 1.0f);
        return true;
    }

    return false;
}

void CPickup::GiveUsAPickUpObject(CObject** ppObject, int32 ForcedObjectIndex)
{
    *ppObject = NULL;

    if (CModelInfo::GetModelInfo(MI)->GetModelType() == MI_TYPE_WEAPON)
    {
    }

    if (ForcedObjectIndex >= 0)
    {
        CPools::MakeSureSlotInObjectPoolIsEmpty(ForcedObjectIndex);
        if (*ppObject == NULL)
            *ppObject = new (ForcedObjectIndex << 8) CObject(MI, false);
    }
    else
    {
        *ppObject = CObject::Create(MI, false);
    }

    if (*ppObject)
    {
        (*ppObject)->ObjectCreatedBy = GAME_OBJECT;
        (*ppObject)->SetPosition(GetCoors());
        if ((*ppObject)->GetModelIndex() == MODEL_CJ_OYSTER)
            (*ppObject)->m_nFlags.bUnderwater = true;
        (*ppObject)->SetOrientation(0.0f, 0.0f, -HALFPI);
        (*ppObject)->UpdateRwMatrix();
        (*ppObject)->UpdateRwFrame();
        (*ppObject)->m_nPhysicalFlags.bDoGravity = false;
        (*ppObject)->SetIgnoresExplosions(true);
        (*ppObject)->m_nFlags.bUsesCollision = false;
        (*ppObject)->m_nObjectFlags.bIsPickUp = true;
        (*ppObject)->m_nObjectFlags.bNoPickUpEffects = bNoAmmo;
        (*ppObject)->m_nFlags.bHasPreRenderEffects = true;
        (*ppObject)->m_nObjectFlags.bDoPreRenderButDontRender = PickUpShouldBeInvisible();
        (*ppObject)->m_nFlags.bTunnelTransition = true;

        REGISTER_REFERENCE(*ppObject, (CEntity**)ppObject);

        if (MI == MODEL_BONUS)
            (*ppObject)->ObjectMessage = MonetaryValue;
        else if (MI == MODEL_CLOTHESP)
            (*ppObject)->ObjectMessage = MonetaryValue;
        else
            (*ppObject)->ObjectMessage = 0;

        switch (Type)
        {
            case PICKUP_IN_SHOP_OUT_OF_STOCK:
                (*ppObject)->m_nObjectFlags.bPickUpOutOfStock = true;
                (*ppObject)->m_nPhysicalFlags.bRenderScorched = true;
                break;
            case PICKUP_PROPERTY_FORSALE:
                (*ppObject)->m_nObjectFlags.bPickUpCostsMoney = true;
                (*ppObject)->ObjectMessageAmount = MonetaryValue / 5;
                break;
        }
    }
}

void CPickups::AddToCollectedPickupsArray(int32 ArrayIndex)
{
    int32 UniqueIndex;

    UniqueIndex = ArrayIndex | (aPickUps[ArrayIndex].ReferenceIndex << 16);

    aPickUpsCollected[CollectedPickUpIndex] = UniqueIndex;
    CollectedPickUpIndex++;
    if (CollectedPickUpIndex >= NUMCOLLECTEDPICKUPS)
        CollectedPickUpIndex = 0;
}

int32 CPickups::GetNewUniquePickupIndex(int32 ArrayIndex)
{
    if (aPickUps[ArrayIndex].ReferenceIndex < 0xfffe)
        aPickUps[ArrayIndex].ReferenceIndex++;
    else
        aPickUps[ArrayIndex].ReferenceIndex = 1;

    return GetUniquePickupIndex(ArrayIndex);
}

int32 CPickups::GetUniquePickupIndex(int32 ArrayIndex)
{
    int32 UniqueId;

    UniqueId = ArrayIndex | (aPickUps[ArrayIndex].ReferenceIndex << 16);

    return UniqueId;
}

int32 CPickups::GetActualPickupIndex(int32 Index)
{
    uint32 ReferenceIndexOfThisPickup;
    int32 ArrayIndex;

    if (Index == -1)
        return -1;

    ArrayIndex = Index & 0xffff;
    ReferenceIndexOfThisPickup = (uint32)Index >> 16;

    if (ReferenceIndexOfThisPickup != aPickUps[ArrayIndex].ReferenceIndex)
        return -1;

    return ArrayIndex;
}

bool CPickups::PlayerCanPickUpThisWeaponTypeAtThisMoment(eWeaponType WeaponType)
{
    CWeaponInfo* pWeaponInfo = CWeaponInfo::GetWeaponInfo(WeaponType, WEAPONSKILL_STD);

    if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
    {
        if (FindPlayerPed()->GetPedIntelligence()->GetTaskJetPack())
            return false;
    }
    return true;
}

int32 CPickup::FindTextIndexForString(char* pString)
{
    if (pString == NULL)
        return 0;

    if (!StrICmp("PROP_3", pString))
        return 1;
    if (!StrICmp("PROP_4", pString))
        return 2;

    return 0;
}

const char* CPickup::FindStringForTextIndex(int32 TextIndex)
{
    switch (TextIndex)
    {
        case 1:
            return "PROP_3";
        case 2:
            return "PROP_4";
    }
    return "FESZ_CA";
}

bool CPed::PedCanPickUpPickUp()
{
    return !CWorld::Players[0].pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER) &&
           !CWorld::Players[0].pPed->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE);
}

void CPickups::RemoveMissionPickUps()
{
    for (int32 C = 0; C < NUMPICKUPS; C++)
    {
        if (aPickUps[C].Type == PICKUP_ONCE_FOR_MISSION)
            aPickUps[C].Remove();
    }
}

int32 CPickups::ModelForWeapon(eWeaponType WeaponType)
{
    return CWeaponInfo::GetWeaponInfo(WeaponType, WEAPONSKILL_STD)->GetModelId();
}
