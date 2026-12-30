#include "Shopping.h"

#include "../Animation/AnimManager.h"
#include "../Audio/Radio/AERadioTrackManager.h"
#include "../Core/FileMgr.h"
#include "../Core/KeyGen.h"
#include "../Core/Timer.h"
#include "../ModLoader/DataMerge.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/HierarchyIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Player.h"
#include "../Vehicles/Automobile.h"
#include "../Weapons/WeaponInfo.h"
#include "Streaming/Streaming.h"
#include "World.h"
#include "Zones.h"

#include <iterator>
#include <stdlib.h>
#include <string.h>

int32 CShopping::ms_numItemsInShop;
char CShopping::ms_shopLoaded[24];
int32 CShopping::ms_numPrices;
int32 CShopping::ms_priceSectionLoaded;
uint32 CShopping::ms_shopContents[300];
CShopping::ItemPrice CShopping::ms_prices[300];
static int16 gStoredVehicleMods[15];
static int8 gComponentDamageState[MAX_CAR_NODES];
const char* CShopping::ms_sectionNames[] = {"None", "CarMods", "CarPaintJobs", "Furniture", "Clothes", "Haircuts", "Tattoos", "Gifts", "Food", "Weapons", "Property"};

static float gPriceMultipliers[4] = {1.0f, 1.0f, 1.0f, 1.2f};

int32 CShopping::GetPriceSectionFromName(const char* pSectionName)
{
    for (int32 i = 0; i < NumberOfPrices; i++)
    {
        if (!StrICmp(pSectionName, ms_sectionNames[i]))
            return i;
    }
    return NoPrices;
}

uint32 CShopping::GetKey(const char* pTag, int32 section)
{
    // a paint job's has no key
    uint32 key = (uint32)-1;

    if (section == ClothesPrices || section == TattoosPrices || section == HaircutPrices)
        key = CKeyGen::GetUppercaseKey(pTag);
    else if (section == WeaponsPrices)
        key = CWeaponInfo::FindWeaponType(pTag);
    else if (section != CarPaintJobPrices)
        CModelInfo::GetModelInfo(pTag, (int32*)&key);

    return key;
}

void CShopping::LoadPrices(const char* pSectionName)
{
    int32 section = GetPriceSectionFromName(pSectionName);

    if (section == ms_priceSectionLoaded)
        return;

    if (ms_priceSectionLoaded)
        RemoveLoadedPrices();

    ms_priceSectionLoaded = section;
    ms_numPrices = 0;

    ms_numItemsInShop = 0;

    CTimer::Suspend();

    FILE* fid = CFileMgr::OpenFile(CModData::GetPath("data\\shopping.dat"), "r");

    const bool bFound = FindSectionInSection(fid, "prices", pSectionName);

    char* pLine;
    char* pItem;
    char* pPrice;
    char* pNameTag;

    while (bFound && ms_numPrices < (int32)std::size(ms_prices) && (pLine = CFileMgr::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
            break;

        pItem = strtok(pLine, " \t,");

        ms_prices[ms_numPrices].key = GetKey(pItem, ms_priceSectionLoaded);

        pNameTag = strtok(NULL, " \t,");
        strncpy(ms_prices[ms_numPrices].nameTag, pNameTag, 8);

        // sa-mp: only the car mods' prices and name tags are used; the section's own fields (ammo, clothes model,
        // tattoo) and the two stat changes before the price are skipped
        int32 numSkipped = 4;
        if (ms_priceSectionLoaded == WeaponsPrices)
            numSkipped += 1;
        else if (ms_priceSectionLoaded == ClothesPrices || ms_priceSectionLoaded == HaircutPrices || ms_priceSectionLoaded == TattoosPrices)
            numSkipped += 2;
        for (int32 i = 0; i < numSkipped; i++)
            strtok(NULL, " \t,");

        pPrice = strtok(NULL, " \t,");

        ms_prices[ms_numPrices].price = atoi(pPrice);

        ms_numPrices++;
    }

    CFileMgr::CloseFile(fid);

    int32 animBlockId = CAnimManager::GetAnimationBlockIndex(ms_sectionNames[ms_priceSectionLoaded]);
    if (animBlockId != -1)
    {
        CStreaming::RequestAnimations(animBlockId, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD | STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(true);
    }

    CTimer::Resume();
}

static bool IsValidModForVehicle(uint32 modelId, CVehicle* pVehicle)
{
    CVehicleModelInfo* pVehicleModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());
    CAtomicModelInfo* pModelInfo = (CAtomicModelInfo*)CModelInfo::GetModelInfo(modelId);

    if (pModelInfo->GetIsReplacementUpgrade() && pModelInfo->GetUpgradeId() == CAR_WHEEL_RF)
    {
        int32 wheelClass = pVehicleModelInfo->GetWheelUpgradeClass();

        for (int32 i = 0; i < CVehicleModelInfo::GetNumWheelUpgrades(wheelClass); i++)
        {
            if (CVehicleModelInfo::GetWheelUpgrade(wheelClass, i) == (int32)modelId)
                return true;
        }
    }
    else if (!pModelInfo->GetIsReplacementUpgrade() && pModelInfo->GetUpgradeId() == VEH_UPGRADE_STEREO)
    {
        if (pVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.RadioType == 0 &&
            (pVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting != BASS_BOOST || pVehicle->m_nVehicleFlags.bUpgradedStereo))
            return true;
        return false;
    }
    else
    {
        for (int32 i = 0; i < VEH_UPGRADE_MAX; i++)
        {
            if (pVehicleModelInfo->GetVehicleUpgrade(i) == (int32)modelId)
                return true;
        }
    }

    return false;
}

void CShopping::LoadShop(const char* pShopName)
{
    if (!StrICmp(pShopName, ms_shopLoaded))
        return;

    StrCopy(ms_shopLoaded, pShopName);

    CTimer::Suspend();

    ms_numItemsInShop = 0;

    // sa-mp: no "bought" wardrobe shop
    FILE* fid = CFileMgr::OpenFile(CModData::GetPath("data\\shopping.dat"), "r");

    const bool bFound = FindSectionInSection(fid, "shops", pShopName);

    char* pToken;
    char sectionName[32];
    int32 key;
    char* pLine;

    while (bFound && ms_numItemsInShop < (int32)std::size(ms_shopContents) && (pLine = CFileMgr::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
            break;

        pToken = strtok(pLine, " \t");

        if (!strcmp("type", pToken))
        {
            pToken = strtok(NULL, " \t");

            StrCopy(sectionName, pToken);
            LoadPrices(sectionName);
        }
        else if (!strcmp("item", pToken))
        {
            pToken = strtok(NULL, " \t");
            key = GetKey(pToken, ms_priceSectionLoaded);

            if (ms_priceSectionLoaded == CarModsPrices)
            {
                CVehicle* pVehicle = FindPlayerVehicle();

                // the server can name a mod shop for a player on foot
                if (!pVehicle || key == -1 || !IsValidModForVehicle(key, pVehicle))
                    continue;
            }

            ms_shopContents[ms_numItemsInShop] = key;
            ms_numItemsInShop++;
        }
    }

    CFileMgr::CloseFile(fid);

    CTimer::Resume();
}

void CShopping::RemoveLoadedPrices()
{
    int32 animBlockId = CAnimManager::GetAnimationBlockIndex(ms_sectionNames[ms_priceSectionLoaded]);
    if (animBlockId != -1)
        CStreaming::SetAnimationsAreDeletable(animBlockId);

    ms_priceSectionLoaded = NoPrices;
}

int32 CShopping::FindItem(uint32 key)
{
    for (int32 i = 0; i < ms_numPrices; i++)
    {
        if (ms_prices[i].key == key)
            return i;
    }

    return -1;
}

int32 CShopping::GetPrice(uint32 key)
{
    int32 item = FindItem(key);
    if (item == -1)
        return 0;

    int32 level = CTheZones::GetLevelPlayerIsIn();
    int32 price = ms_prices[item].price;

    return price * gPriceMultipliers[level];
}

const char* CShopping::GetNameTag(uint32 key)
{
    int32 item = FindItem(key);

    return item == -1 ? "" : ms_prices[item].nameTag;
}

void CShopping::RemoveLoadedShop()
{
    ms_shopLoaded[0] = '\0';
    RemoveLoadedPrices();
}

bool CShopping::FindSection(FILE* fid, const char* pSectionName)
{
    const char* seps = " \t";
    char* pToken;
    int32 inSection = 0;
    char* pLine;

    while ((pLine = CFileMgr::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (!strncmp(pLine, "section", 7))
        {
            inSection++;

            pToken = strtok(pLine, seps);
            pToken = strtok(NULL, seps);

            if (inSection == 1 && !StrICmp(pSectionName, pToken))
                return true;
        }
        else if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
        {
            inSection--;
            if (inSection < 0)
                return false;
        }
    }

    return false;
}

bool CShopping::FindSectionInSection(FILE* fid, const char* pParentSectionName, const char* pSectionName)
{
    if (FindSection(fid, pParentSectionName))
    {
        if (FindSection(fid, pSectionName))
            return true;
    }

    return false;
}

static void BuyCarMod(uint32 modelId)
{
    CVehicle* pVehicle = FindPlayerVehicle();
    CVehicleModelInfo* pVehicleModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());
    CAtomicModelInfo* pModelInfo = (CAtomicModelInfo*)CModelInfo::GetModelInfo(modelId);

    pVehicle->AddVehicleUpgrade(modelId);

    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CAutomobile* pCar = (CAutomobile*)pVehicle;
        int32 comp;

        if (pModelInfo->GetIsReplacementUpgrade())
            comp = pModelInfo->GetUpgradeId();
        else
            comp = pVehicleModelInfo->GetUpgradeDescriptor((VehicleUpgradePosn)pModelInfo->GetUpgradeId()).parentCompId;

        switch (comp)
        {
            case CAR_WHEEL_RF:
                pCar->FixTyre(FRONT_LEFT_WHEEL);
                pCar->FixTyre(FRONT_RIGHT_WHEEL);
                pCar->FixTyre(REAR_LEFT_WHEEL);
                pCar->FixTyre(REAR_RIGHT_WHEEL);
                break;
            case CAR_BUMPFRONT:
                pCar->FixPanel(CAR_BUMPFRONT, FRONT_BUMPER);
                break;
            case CAR_BUMPREAR:
                pCar->FixPanel(CAR_BUMPREAR, REAR_BUMPER);
                break;
            case CAR_BONNET:
                pCar->FixDoor(CAR_BONNET, BONNET);
                break;
            case CAR_BOOT:
                pCar->FixDoor(CAR_BOOT, BOOT);
                break;
        }
    }
}

void CShopping::Buy(uint32 key)
{
    int32 price = GetPrice(key);
    CWorld::Players[CWorld::PlayerInFocus].Score -= price;

    // sa-mp: only the mod shops buy through here
    if (ms_priceSectionLoaded == CarModsPrices)
        BuyCarMod(key);
}

void CShopping::StoreVehicleMods()
{
    CVehicle* pVehicle = FindPlayerVehicle();
    if (!pVehicle)
        return;

    int32 i;

    for (i = 0; i < 15; i++)
        gStoredVehicleMods[i] = pVehicle->m_upgrades[i];

    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CAutomobile* pCar = (CAutomobile*)pVehicle;

        for (i = 0; i < MAX_CAR_NODES; i++)
        {
            switch (i)
            {
                case CAR_WHEEL_LF:
                    gComponentDamageState[i] = pCar->Damage.GetWheelStatus(FRONT_LEFT_WHEEL);
                    break;
                case CAR_WHEEL_LR:
                    gComponentDamageState[i] = pCar->Damage.GetWheelStatus(REAR_LEFT_WHEEL);
                    break;
                case CAR_WHEEL_RF:
                    gComponentDamageState[i] = pCar->Damage.GetWheelStatus(FRONT_RIGHT_WHEEL);
                    break;
                case CAR_WHEEL_RR:
                    gComponentDamageState[i] = pCar->Damage.GetWheelStatus(REAR_RIGHT_WHEEL);
                    break;
                case CAR_BUMPFRONT:
                    gComponentDamageState[i] = pCar->Damage.GetPanelStatus(FRONT_BUMPER);
                    break;
                case CAR_BUMPREAR:
                    gComponentDamageState[i] = pCar->Damage.GetPanelStatus(REAR_BUMPER);
                    break;
                case CAR_BONNET:
                    gComponentDamageState[i] = pCar->Damage.GetDoorStatus(BONNET);
                    break;
                case CAR_BOOT:
                    gComponentDamageState[i] = pCar->Damage.GetDoorStatus(BOOT);
                    break;
                default:
                    gComponentDamageState[i] = 0;
                    break;
            }
        }
    }
}

void CShopping::RestoreVehicleMods()
{
    CVehicle* pVehicle = FindPlayerVehicle();
    if (!pVehicle)
        return;

    int32 i;

    for (i = 0; i < 15; i++)
    {
        if (pVehicle->m_upgrades[i] != -1)
            pVehicle->RemoveVehicleUpgrade(pVehicle->m_upgrades[i]);

        pVehicle->m_upgrades[i] = gStoredVehicleMods[i];
        if (gStoredVehicleMods[i] != -1)
            CStreaming::RequestVehicleUpgrade(gStoredVehicleMods[i], STRFLAG_FORCE_LOAD | STRFLAG_DONTDELETE);
    }

    CStreaming::LoadAllRequestedModels(false);

    pVehicle->SetupUpgradesAfterLoad();

    for (i = 0; i < 15; i++)
    {
        if (gStoredVehicleMods[i] != -1)
            CStreaming::SetModelIsDeletable(gStoredVehicleMods[i]);
    }

    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CAutomobile* pCar = (CAutomobile*)pVehicle;

        for (i = 0; i < MAX_CAR_NODES; i++)
        {
            if (gComponentDamageState[i] <= 0)
                continue;

            switch (i)
            {
                case CAR_WHEEL_LF:
                    pCar->Damage.SetWheelStatus(FRONT_LEFT_WHEEL, gComponentDamageState[i]);
                    break;
                case CAR_WHEEL_LR:
                    pCar->Damage.SetWheelStatus(REAR_LEFT_WHEEL, gComponentDamageState[i]);
                    break;
                case CAR_WHEEL_RF:
                    pCar->Damage.SetWheelStatus(FRONT_RIGHT_WHEEL, gComponentDamageState[i]);
                    break;
                case CAR_WHEEL_RR:
                    pCar->Damage.SetWheelStatus(REAR_RIGHT_WHEEL, gComponentDamageState[i]);
                    break;
                case CAR_BUMPFRONT:
                    pCar->Damage.SetPanelStatus(FRONT_BUMPER, gComponentDamageState[i]);
                    pCar->SetPanelDamage(FRONT_BUMPER, true);
                    break;
                case CAR_BUMPREAR:
                    pCar->Damage.SetPanelStatus(REAR_BUMPER, gComponentDamageState[i]);
                    pCar->SetPanelDamage(REAR_BUMPER, true);
                    break;
                case CAR_BONNET:
                    pCar->Damage.SetDoorStatus(BONNET, gComponentDamageState[i]);
                    pCar->SetDoorDamage(BONNET, true);
                    break;
                case CAR_BOOT:
                    pCar->Damage.SetDoorStatus(BOOT, gComponentDamageState[i]);
                    pCar->SetDoorDamage(BOOT, true);
                    break;
            }
        }
    }
}
