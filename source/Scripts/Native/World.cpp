#include "World.h"

#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Rect.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Frontend.h"
#include "../../FrontEnd/Hud.h"
#include "../../FrontEnd/Messages.h"
#include "../../FrontEnd/Text.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Network/NetGame.h"
#include "../../Peds/Clothes/Clothes.h"
#include "../../Peds/Input/Pad.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Peds/Respawn.h"
#include "../../Peds/Stats.h"
#include "../../Peds/Tasks/TaskPlayer.h"
#include "../../Peds/Wanted.h"
#include "../../Renderer/World/Effects/FxManager.h"
#include "../../Vehicles/Heli.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/Buildings/IplStore.h"
#include "../../World/Camera/Camera.h"
#include "../../World/EntryExits.h"
#include "../../World/Garages.h"
#include "../../World/Objects/Object.h"
#include "../../World/Pools.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/Weather/Clock.h"
#include "../../World/Weather/Weather.h"
#include "../../World/World.h"
#include "../../World/ZoneCull.h"
#include "../Script.h"

#include <tracy/Tracy.hpp>

#include <string.h>

// on until the server turns it off
bool CScriptWorld::ms_bStuntBonusEnabled = true;

#define SCRIPT_MAX_ENTITIES_FOUND_WORLD 16
#define WORLD_ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))

enum
{
    OBJ_OFFSET = 0x01,       // create_object, not create_object_no_offset
    OBJ_NO_DAMAGE_FX = 0x02, // set_object_collision_damage_effect 0
    OBJ_FROZEN = 0x04,       // freeze_object_position 1
    OBJ_STATIC = 0x08,       // set_object_dynamic 0
    OBJ_PROOF = 0x10,        // set_object_proofs 1 1 1 1 1
    OBJ_HEADING = 0x20,      // set_object_heading
};

struct tWorldObject
{
    const char* pModel;
    float x, y, z;
    float heading;
    uint8 flags;
};

// INITIAL's doors, posters and shutters, in script order
static const tWorldObject s_initialObjects[] = {
    {"TRDCSGRGDOOR_LVS", 1903.38f, 967.62f, 11.438f, 0.0f, OBJ_HEADING},
    {"MD_POSTER", 2167.82f, -1518.19f, 20.237f, 0.0f, OBJ_HEADING},
    {"CR_DOOR_01", 2322.84f, 8.304f, 25.483f, 0.0f, OBJ_NO_DAMAGE_FX | OBJ_FROZEN},
    {"CR_DOOR_01", 2316.23f, 0.712f, 25.742f, 270.0f, OBJ_HEADING | OBJ_FROZEN | OBJ_NO_DAMAGE_FX},
    {"CR_DOOR_03", 2304.26f, -17.744f, 25.742f, 0.0f, OBJ_FROZEN | OBJ_NO_DAMAGE_FX},
    {"CR_DOOR_03", 2304.26f, -14.583f, 25.742f, 180.0f, OBJ_FROZEN | OBJ_HEADING | OBJ_NO_DAMAGE_FX},
    {"SHUTTER_VEGAS", 1055.63f, 2087.67f, 12.469f, 0.0f, 0},
    {"CR1_DOOR", 2352.85f, -1171.03f, 26.967f, 90.0f, OBJ_OFFSET | OBJ_HEADING | OBJ_STATIC | OBJ_NO_DAMAGE_FX | OBJ_PROOF},
    {"CT_GATEXR", -2179.35f, 661.232f, 50.214f, 0.0f, OBJ_NO_DAMAGE_FX},

    // portakabins
    {"PORTAKABIN", -2108.0f, 155.0f, 34.049f, 178.0f, OBJ_OFFSET | OBJ_HEADING | OBJ_STATIC},
    {"PORTAKABIN", -2089.0f, 172.0f, 34.049f, 267.0f, OBJ_OFFSET | OBJ_HEADING | OBJ_STATIC},
    {"PORTAKABIN", -2069.0f, 229.0f, 35.021f, 270.0f, OBJ_OFFSET | OBJ_HEADING | OBJ_STATIC},
    {"PORTAKABIN", -2077.0f, 271.0f, 33.748f, 0.0f, OBJ_OFFSET | OBJ_HEADING | OBJ_STATIC},
    {"PORTAKABIN", -2096.0f, 261.0f, 34.581f, 264.0f, OBJ_OFFSET | OBJ_HEADING | OBJ_STATIC},
    {"PORTAKABIN", -2129.0f, 306.0f, 33.724f, 0.0f, OBJ_OFFSET | OBJ_HEADING | OBJ_STATIC},

    // flat doors
    {"AD_FLATDOOR", 1833.36f, -1995.45f, 12.5f, 90.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1819.81f, -1994.66f, 12.5f, 0.0f, OBJ_OFFSET},
    {"AD_FLATDOOR", 1827.68f, -1980.0f, 12.5f, 270.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1851.84f, -1990.67f, 12.5f, 0.0f, OBJ_OFFSET},
    {"AD_FLATDOOR", 1867.29f, -1984.96f, 12.5f, 270.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1866.52f, -1998.53f, 12.5f, 90.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1899.75f, -1984.95f, 12.5f, 270.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1914.39f, -1992.82f, 12.5f, 180.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1899.01f, -1998.5f, 12.5f, 90.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1900.89f, -2020.11f, 12.5f, 0.0f, OBJ_OFFSET},
    {"AD_FLATDOOR", 1914.4f, -2020.91f, 12.5f, 180.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1906.54f, -2035.52f, 12.5f, 90.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1851.86f, -2020.14f, 12.5f, 0.0f, OBJ_OFFSET},
    {"AD_FLATDOOR", 1865.42f, -2020.89f, 12.5f, 180.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1857.55f, -2035.52f, 12.5f, 90.0f, OBJ_OFFSET | OBJ_HEADING},

    {"IMY_SHASH_WALL", 2522.01f, -1272.93f, 35.609f, 0.0f, OBJ_NO_DAMAGE_FX | OBJ_FROZEN},
};

// INITIL2's aircraft carrier lifts
static const tWorldObject s_carrierLifts[] = {
    {"CARRIER_LIFT2_SFSE", -1414.45f, 516.453f, 16.688f, 0.0f, OBJ_STATIC | OBJ_NO_DAMAGE_FX | OBJ_PROOF},
    {"CARRIER_LIFT1_SFSE", -1456.72f, 501.297f, 16.953f, 0.0f, OBJ_STATIC | OBJ_NO_DAMAGE_FX | OBJ_PROOF},
};

struct tSearchLight
{
    CVector source;
    CVector pointAt;
    float radius;
    CVector object;
};

// INITIL2's area 51 searchlights, source radius 0.5
static const tSearchLight s_searchLights[] = {
    {CVector(161.513f, 1932.98f, 35.391f), CVector(108.51f, 1917.27f, 17.63f), 12.5f, CVector(103.946f, 1901.05f, 36.246f)},
    {CVector(233.067f, 1934.89f, 33.139f), CVector(180.018f, 1904.21f, 17.255f), 10.5f, CVector(161.962f, 1933.04f, 36.246f)},
    {CVector(266.713f, 1894.98f, 34.139f), CVector(239.08f, 1904.09f, 16.899f), 10.5f, CVector(233.486f, 1934.79f, 36.246f)},
    {CVector(261.97f, 1808.07f, 34.05f), CVector(166.119f, 1857.38f, 16.764f), 10.5f, CVector(267.116f, 1895.24f, 36.246f)},
    {CVector(164.228f, 1837.89f, 34.05f), CVector(191.28f, 1822.46f, 16.83f), 10.5f, CVector(262.145f, 1807.62f, 36.246f)},
    {CVector(103.887f, 1901.06f, 35.723f), CVector(138.07f, 1823.01f, 16.88f), 10.5f, CVector(166.003f, 1849.94f, 36.246f)},
    {CVector(261.97f, 1808.07f, 36.05f), CVector(192.9f, 1809.56f, 16.8f), 10.5f, CVector(113.439f, 1814.41f, 36.246f)},
};

static const char* s_mainEntryExitsOn[] = {
    "CARLS",   "AMMUN1",  "AMMUN2", "AMMUN3", "AMMUN4", "AMMUN5", "BARBERS", "BARBER2", "BARBER3", "FDPIZA", "FDCHICK", "FDBURG", "TATTOO", "CSCHP",   "CSSPRT", "LACS1",
    "CLOTHGP", "CSDESGN", "CSEXL",  "GYM1",   "GYM2",   "GYM3",   "PDOMES",  "PDOMES2", "MADDOGS", "MDDOGS", "GANG",    "RCPLAY", "PAPER",  "ABATOIR", "LACRAK",
};

static const char* s_initialEntryExitsOff[] = {
    "FDREST1", "REST2", "DINER1", "DINER2", "TSDINER", "GF1", "GF2", "GF3", "GF4", "GF5", "GF6",
};

struct tGarageType
{
    const char* pName;
    uint8 type;
};

static const tGarageType s_garageTypes[] = {
    {"HBGDSFS", 19}, {"GHOSTDR", 19}, {"BODLAWN", 38}, {"MODLAST", 36}, {"MDSSFSE", 38}, {"MDS1SFS", 37}, {"VECMOD", 38},
};

static uint32 s_nNextStatReset;

// opcode helpers: each mirrors its handler in Scripts/script*.cpp

static int32 GetModelIndex(const char* pName)
{
    int32 index = -1;
    CModelInfo::GetModelInfo(pName, &index);
    return index;
}

static CObject* CreateObject(const char* pModel, const CVector& pos, bool bOffset)
{
    int32 modelIndex = GetModelIndex(pModel);
    if (modelIndex < 0)
        return NULL;

    CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(modelIndex);
    pModelInfo->SetAlpha(255);
    CObject* pObject = CObject::Create(modelIndex, false);
    pObject->ObjectCreatedBy = MISSION_OBJECT;
    float z = pos.z;
    if (bOffset)
        z += pObject->GetDistanceFromCentreOfMassToBaseOfModel();
    pObject->SetPosition(pos.x, pos.y, z);
    pObject->SetOrientation(0.0f, 0.0f, 0.0f);
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    if (pModelInfo->AsLodAtomicModelInfoPtr())
        pObject->SetupBigBuilding();
    CWorld::ClearSpaceForMissionEntity(CVector(pos.x, pos.y, z), pObject);
    CWorld::Add(pObject);
    return pObject;
}

static void SetObjectHeading(CObject* pObj, float heading)
{
    CWorld::Remove(pObj);
    if (heading < 0.0f)
        heading += 360.0f;
    if (heading > 360.0f)
        heading -= 360.0f;
    pObj->SetHeading(DEGTORAD(heading));
    pObj->UpdateRwMatrix();
    pObj->UpdateRwFrame();
    CWorld::Add(pObj);
}

static float GetObjectHeading(CObject* pObj)
{
    float heading = RADTODEG(pObj->GetHeading());
    if (heading < 0.0f)
        heading += 360.0f;
    if (heading > 360.0f)
        heading -= 360.0f;
    return heading;
}

static void SetObjectRotation(CObject* pObj, float x, float y, float z)
{
    CWorld::Remove(pObj);
    pObj->SetOrientation(DEGTORAD(x), DEGTORAD(y), DEGTORAD(z));
    pObj->UpdateRwMatrix();
    pObj->UpdateRwFrame();
    CWorld::Add(pObj);
}

static CVector GetOffsetFromObject(CObject* pObj, const CVector& offset)
{
    CVector coors = Multiply3x3(pObj->GetMatrix(), offset);
    coors += pObj->GetPosition();
    return coors;
}

static void SetObjectStatic(CObject* pObj)
{
    if (!pObj->m_nFlags.bIsStatic)
    {
        pObj->SetIsStatic(true);
        pObj->RemoveFromMovingList();
    }
}

static void DisableCollisionDamageEffect(CObject* pObj)
{
    if (pObj->m_nCollisionDamageEffect)
    {
        pObj->m_nCollisionDamageEffect = D_EFFECT_NONE;
    }
}

static void ConnectLods(CObject* pObj, CObject* pLod)
{
    pObj->SetLod(pLod);
    pLod->AddLodChild();
    CWorld::Remove(pLod);
    pLod->SetupBigBuilding();
    CWorld::Add(pLod);
}

// create_object_no_offset at another object's position and heading, as the scm builds its lods
static CObject* CreateObjectAtObject(const char* pModel, CObject* pAt)
{
    CVector pos = pAt->GetPosition();
    float heading = GetObjectHeading(pAt);
    CObject* pObj = CreateObject(pModel, pos, false);
    if (pObj)
        SetObjectHeading(pObj, heading);
    return pObj;
}

static CObject* CreateObjectAtOffset(const char* pModel, CObject* pFrom, const CVector& offset)
{
    CVector pos = GetOffsetFromObject(pFrom, offset);
    float heading = GetObjectHeading(pFrom);
    CObject* pObj = CreateObject(pModel, pos, false);
    if (pObj)
        SetObjectHeading(pObj, heading);
    return pObj;
}

static CObject* CreateWorldObject(const tWorldObject& def)
{
    CObject* pObj = CreateObject(def.pModel, CVector(def.x, def.y, def.z), (def.flags & OBJ_OFFSET) != 0);
    if (!pObj)
        return NULL;
    if (def.flags & OBJ_HEADING)
        SetObjectHeading(pObj, def.heading);
    if (def.flags & OBJ_STATIC)
        SetObjectStatic(pObj);
    if (def.flags & OBJ_NO_DAMAGE_FX)
        DisableCollisionDamageEffect(pObj);
    if (def.flags & OBJ_FROZEN)
    {
        pObj->m_nPhysicalFlags.bInfiniteMass = true;
        pObj->m_nPhysicalFlags.bCoorsFrozenByScript = true;
    }
    if (def.flags & OBJ_PROOF)
    {
        pObj->m_nPhysicalFlags.bNotDamagedByBullets = true;
        pObj->m_nPhysicalFlags.bNotDamagedByFlames = true;
        pObj->m_nPhysicalFlags.bIgnoresExplosions = true;
        pObj->m_nPhysicalFlags.bNotDamagedByCollisions = true;
        pObj->m_nPhysicalFlags.bNotDamagedByMelee = true;
    }
    return pObj;
}

static void SetVisibilityOfClosestObjectOfType(const CVector& pos, float radius, const char* pModel, bool bVisible)
{
    int32 modelIndex = GetModelIndex(pModel);
    if (modelIndex < 0)
        return;

    int16 numEntities;
    CEntity* apEntities[SCRIPT_MAX_ENTITIES_FOUND_WORLD];
    CWorld::FindObjectsOfTypeInRange(modelIndex, pos, radius, true, &numEntities, SCRIPT_MAX_ENTITIES_FOUND_WORLD, apEntities, true, false, false, true, true);
    if (numEntities == 0)
        CWorld::FindLodOfTypeInRange(modelIndex, pos, radius, true, &numEntities, SCRIPT_MAX_ENTITIES_FOUND_WORLD, apEntities);

    CEntity* pClosest = NULL;
    float closestDist = radius * 2.0f;
    for (int16 i = 0; i < numEntities; i++)
    {
        float dist = (apEntities[i]->GetPosition() - pos).Magnitude();
        if (dist < closestDist)
        {
            closestDist = dist;
            pClosest = apEntities[i];
        }
    }
    if (pClosest)
    {
        pClosest->m_nFlags.bUsesCollision = bVisible;
        pClosest->m_nFlags.bIsVisible = bVisible;
    }
}

static void ChangeGarageType(const char* pName, uint8 type)
{
    char name[16];
    strncpy(name, pName, sizeof(name));
    int16 index = CGarages::FindGarageIndex(name);
    if (index >= 0)
        CGarages::ChangeGarageType(index, type, 0);
}

static void PrintWithNumbers(const char* pLabel, uint32 duration, uint16 colour, int32 n1, int32 n2 = -1, int32 n3 = -1, int32 n4 = -1, int32 n5 = -1, int32 n6 = -1)
{
    CMessages::AddMessageWithNumber(TheText.Get(pLabel), duration, colour, n1, n2, n3, n4, n5, n6);
}

void CScriptWorld::Init()
{
    s_nNextStatReset = 0;

    InitMain();
    InitInitial();
    InitInitil2();

    // MAIN, after the missions
    CHud::bScriptDontDisplayAreaName = true;
    CWeather::ForceWeatherNow(14);

    // sa-mp's main.scm: frozen player, fixed camera over the beach until the server takes over; a plain start
    // without the launcher's arguments stays a normal game
    if (NetIsNetworkLaunch())
    {
        CPad::GetPad(0)->DisableControlsScript();
        TheCamera.SetCamPositionForFixedMode(CVector(1093.0f, -2036.0f, 90.0f), CVector(0.0f, 0.0f, 0.0f));
        TheCamera.TakeControlNoEntity(CVector(384.0f, -1557.0f, 20.0f), 2, 1);
    }
}

// main.scm's create_player: the camera and everything after init need player 0
void CScriptWorld::CreatePlayer(const CVector& pos)
{
    if (CWorld::Players[0].pPed)
        return;
    if (!CStreaming::HasModelLoaded(0))
    {
        CStreaming::RequestSpecialModel(0, "player", STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
        CStreaming::LoadAllRequestedModels(true);
    }
    // player.dff is only a skeleton: cj's body is built from player.img once, before the ped takes the clump
    CPedClothesDesc clothesDesc;
    CClothes::BuildDefaultPlayer(clothesDesc);
    CPlayerPed::SetupPlayerPed(0);
    CPlayerPed* pPed = CWorld::Players[0].pPed;
    *CWorld::Players[0].PlayerPedData.m_pClothes = clothesDesc;
    CWorld::Players[0].MaxHealth += 100;
    pPed->m_nHealth = CWorld::Players[0].MaxHealth;
    pPed->SetCharCreatedBy(MISSION_CHAR);
    CPlayerPed::DeactivatePlayerPed(0);
    float z = pos.z <= SCRIPT_FIND_GROUND_Z ? CWorld::FindGroundZForCoord(pos.x, pos.y) : pos.z;
    z += pPed->GetDistanceFromCentreOfMassToBaseOfModel();
    pPed->SetPosition(pos.x, pos.y, z);
    CWorld::ClearSpaceForMissionEntity(CVector(pos.x, pos.y, z), pPed);
    CPlayerPed::ReactivatePlayerPed(0);
    pPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimplePlayerOnFoot(), false);
}

void CScriptWorld::InitMain()
{
    CClock::SetGameClock(1, 0, 0);

    CStats::SetStatValue(BODY_MUSCLE, 0.0f);
    CStats::SetStatValue(STAMINA, 999.0f);
    CStats::SetStatValue(UNDERWATER_BREATH_STAMINA, 999.0f);
    CStats::SetStatValue(FAT, 0.0f);
    CStats::SetStatValue(DRIVING_SKILL, 0.0f);
    CStats::SetStatValue(CITIES_PASSED, 4.0f);
    CStats::SetStatValue(RESPECT, 0.0f);
    CStats::SetStatValue(SEX_APPEAL_CLOTHES, 10.0f);

    CreatePlayer(CVector(1505.07f, -892.11f, 58.73f));
    CWorld::Players[0].pPed->SetHeadingDeg(262.0f);

    for (uint32 i = 0; i < WORLD_ARRAY_SIZE(s_mainEntryExitsOn); i++)
        CEntryExitManager::SetEnabledByName(s_mainEntryExitsOn[i], true);

    CCullZones::bMilitaryZonesDisabled = true;

    // san fierro crack factory, intact
    CIplStore::RequestIplAndIgnore(CIplStore::FindIplSlot("CRACK"));
    SetVisibilityOfClosestObjectOfType(CVector(-2166.86f, -236.5f, 40.86f), 40.0f, "CRACKFACT_SFS", true);
    SetVisibilityOfClosestObjectOfType(CVector(-2185.49f, -215.55f, 34.31f), 40.0f, "CF_EXT_DEM_SFS", false);
    SetVisibilityOfClosestObjectOfType(CVector(-2166.86f, -236.5f, 40.86f), 40.0f, "LODCRACKFACT_SFS", true);
    SetVisibilityOfClosestObjectOfType(CVector(-2185.49f, -215.55f, 34.31f), 40.0f, "LODEXT_DEM_SFS", false);
}

void CScriptWorld::InitInitial()
{
    char garage[16] = "CN2GAR2";
    int16 garageIndex = CGarages::FindGarageIndex(garage);
    if (garageIndex >= 0)
        CGarages::DeActivateGarage(garageIndex);

    CRespawn::SetPoint(CVector(2488.56f, -1666.86f, 12.8757f), 200.0f);

    CObject* pObj;
    for (uint32 i = 0; i < WORLD_ARRAY_SIZE(s_initialObjects); i++)
    {
        CreateWorldObject(s_initialObjects[i]);

        // the casino door sits in the four dragons interior, right after the portakabins
        if (i == 14)
        {
            pObj = CreateObject("AB_CASDORLOK", CVector(2168.64f, 1619.43f, 1000.3f), false);
            if (pObj)
            {
                pObj->SetAreaCode(1);
                SetObjectHeading(pObj, 270.0f);
            }
        }
    }

    // san fierro tower crane
    CObject* pCraneA = CreateObject("TWRCRANE_M_04", CVector(-2080.44f, 256.015f, 66.869f), false);
    CObject* pCraneB = CreateObject("TWRCRANE_M_01", CVector(-2080.44f, 256.007f, 99.408f), false);
    CreateObject("TWRCRANE_M_02", CVector(-2080.44f, 296.46f, 102.861f), false);
    if (pCraneA && pCraneB)
    {
        CObject* pLodA = CreateObjectAtObject("LODCRANE_M_04", pCraneA);
        CObject* pLodB = CreateObjectAtObject("LODCRANE_M_01", pCraneB);
        if (pLodA)
            ConnectLods(pCraneA, pLodA);
        if (pLodB)
            ConnectLods(pCraneB, pLodB);
    }

    // san fierro docks magnet crane
    CObject* pMagnoA = CreateObject("MAGNOCRANE_01", CVector(-1547.98f, 123.988f, 26.933f), false);
    if (pMagnoA)
    {
        SetObjectHeading(pMagnoA, 45.0f);
        CObject* pMagnoB = CreateObject("MAGNOCRANE_02", GetOffsetFromObject(pMagnoA, CVector(0.0f, 0.0f, 0.0f)), false);
        if (pMagnoB)
        {
            SetObjectHeading(pMagnoB, 140.0f);
            float heading = GetObjectHeading(pMagnoB);
            CObject* pMagnoC = CreateObject("MAGNOCRANE_03", GetOffsetFromObject(pMagnoB, CVector(0.0f, -2.185f, 8.51f)), false);
            if (pMagnoC)
            {
                SetObjectRotation(pMagnoC, 15.0f, 0.0f, heading);

                CObject* pLodA = CreateObjectAtObject("LODNOCRANE_01", pMagnoA);
                CObject* pLodB = CreateObjectAtObject("LODNOCRANE_02", pMagnoB);
                CObject* pLodC = CreateObjectAtObject("LODNOCRANE_03", pMagnoC);
                if (pLodC)
                    SetObjectRotation(pLodC, 15.0f, 0.0f, GetObjectHeading(pMagnoC));
                if (pLodA)
                    ConnectLods(pMagnoA, pLodA);
                if (pLodB)
                    ConnectLods(pMagnoB, pLodB);
                if (pLodC)
                    ConnectLods(pMagnoC, pLodC);
            }
        }
    }

    // hunter quarry crane
    CObject* pQuarryBase = CreateObject("QUARRY_CRANEBASE", CVector(709.45f, 915.93f, -19.66f), false);
    if (pQuarryBase)
    {
        SetObjectHeading(pQuarryBase, 135.0f);
        CObject* pQuarryCrane = CreateObjectAtOffset("QUARRY_CRANE", pQuarryBase, CVector(0.0f, 0.0f, 4.069f));
        if (pQuarryCrane)
        {
            float heading = GetObjectHeading(pQuarryCrane);
            CObject* pQuarryArm = CreateObjectAtOffset("QUARRY_CRANEARM", pQuarryCrane, CVector(0.0f, 0.0f, 1.021f));
            if (pQuarryArm)
                SetObjectRotation(pQuarryArm, 0.0f, 45.0f, heading);
        }
    }

    // las venturas tower crane
    pCraneA = CreateObject("TWRCRANE_M_04", CVector(2399.2f, 1879.14f, 37.55f), false);
    if (pCraneA)
    {
        SetObjectHeading(pCraneA, 0.0f);
        pCraneB = CreateObjectAtOffset("TWRCRANE_M_01", pCraneA, CVector(0.0f, 0.0f, 32.521f));
        if (pCraneB)
        {
            CreateObjectAtOffset("TWRCRANE_M_02", pCraneB, CVector(0.0f, 20.0f, 3.789f));
            CObject* pLodA = CreateObjectAtObject("LODCRANE_M_04", pCraneA);
            CObject* pLodB = CreateObjectAtObject("LODCRANE_M_01", pCraneB);
            if (pLodA)
                ConnectLods(pCraneA, pLodA);
            if (pLodB)
                ConnectLods(pCraneB, pLodB);
        }
    }

    for (uint32 i = 0; i < WORLD_ARRAY_SIZE(s_garageTypes); i++)
        ChangeGarageType(s_garageTypes[i].pName, s_garageTypes[i].type);

    for (uint32 i = 0; i < WORLD_ARRAY_SIZE(s_initialEntryExitsOff); i++)
        CEntryExitManager::SetEnabledByName(s_initialEntryExitsOff[i], false);
}

void CScriptWorld::InitInitil2()
{
    for (uint32 i = 0; i < WORLD_ARRAY_SIZE(s_carrierLifts); i++)
        CreateWorldObject(s_carrierLifts[i]);

    for (uint32 i = 0; i < WORLD_ARRAY_SIZE(s_searchLights); i++)
    {
        const tSearchLight& light = s_searchLights[i];
        int32 lightIndex =
            CTheScripts::AddScriptSearchLight(light.source.x, light.source.y, light.source.z, NULL, light.pointAt.x, light.pointAt.y, light.pointAt.z, light.radius, 0.5f);
        CObject* pBulb = CreateObject("A51_SPOTBULB", light.object, false);
        CObject* pHousing = CreateObject("A51_SPOTHOUSING", light.object, false);
        CObject* pBase = CreateObject("A51_SPOTBASE", light.object, false);
        if (!pBulb || !pHousing || !pBase)
            continue;

        CTheScripts::AttachSearchlightToSearchlightObject(lightIndex, pBase, pHousing, pBulb, 0.0f, 1.181f, 0.768f);
        pBulb->m_fHealth = 5000.0f;
        pBulb->m_nPhysicalFlags.bOnlyDamagedByPlayer = TRUE;

        // the effect shot lights play, attached to the bulb
        rw::V3d fxPos = {0.0f, 1.181f, 0.768f};
        if (!pBulb->GetRwObject())
            pBulb->CreateRwObject();
        rw::Matrix* pParentMat = pBulb->GetRwMatrix();
        if (pParentMat)
        {
            char fxName[] = "SHOOTLIGHT";
            g_fxMan.CreateFxSystem(fxName, &fxPos, pParentMat, true);
        }
    }
}

void CScriptWorld::Process()
{
    ZoneScopedN("CScriptWorld::Process");
    ProcessStatReset();
    ProcessStuntBonus();
}

// keeps the player thin and unmuscled, every 100ms
void CScriptWorld::ProcessStatReset()
{
    if (CTimer::m_snTimeInMilliseconds < s_nNextStatReset)
        return;
    s_nNextStatReset = CTimer::m_snTimeInMilliseconds + 100;

    if (CWorld::Players[0].PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING)
        return;

    CStats::SetStatValue(FAT, 0.0f);
    CStats::SetStatValue(BODY_MUSCLE, 0.0f);
}

// HJ: the insane stunt and wheelie bonuses. the engine has no native stunt bonus (stunts.cpp is empty)

enum
{
    HJ_IDLE,
    HJ_IN_AIR,
};

static int32 s_hjState = HJ_IDLE;
static int32 s_hjVehicle = -1;
static int32 s_hjFrames;       // $1301
static bool s_hjStarted;       // $1291
static bool s_hjUpsideDown;    // $1295
static int32 s_hjFlips;        // $1296
static float s_hjHeading;      // $1314
static float s_hjLastHeading;  // $1315
static float s_hjRotation;     // $1318
static int32 s_hjSpins;        // $1300
static CVector s_hjStart;      // $1308-$1310
static float s_hjZ;            // $1307
static float s_hjMaxZ;         // $1304
static int32 s_hjTwoWheelFeet; // $1322, which the scm's metric message prints stale

static CVehicle* GetHJVehicle()
{
    return s_hjVehicle >= 0 ? CPools::GetVehiclePool().GetAt(s_hjVehicle) : NULL;
}

static bool IsCarInAirProper(CVehicle* pVehicle)
{
    for (int32 i = 0; i < pVehicle->m_nNoOfCollisionRecords; i++)
    {
        CEntity* pEntity = pVehicle->m_aCollisionRecordPtrs[i];
        if (pEntity && (pEntity->GetIsTypeBuilding() || pEntity->GetIsTypeVehicle()))
            return false;
    }
    return true;
}

static float GetCarHeading(CVehicle* pVehicle)
{
    float heading = RADTODEG(pVehicle->GetHeading());
    if (heading < 0.0f)
        heading += 360.0f;
    if (heading > 360.0f)
        heading -= 360.0f;
    return heading;
}

static bool IsCarDead(CVehicle* pVehicle)
{
    if (!pVehicle)
        return true;
    if (pVehicle->GetStatus() == STATUS_WRECKED)
        return true;
    return pVehicle->m_nVehicleFlags.bIsDrowning;
}

static void ProcessWheelieStats(CPlayerInfo* pPlayer)
{
    int32 twoWheelsTime = pPlayer->nBestCarTwoWheelsTimeMs;
    float twoWheelsDist = pPlayer->fBestCarTwoWheelsDistM;
    int32 wheelieTime = pPlayer->nBestBikeWheelieTimeMs;
    float wheelieDist = pPlayer->fBestBikeWheelieDistM;
    int32 stoppieTime = pPlayer->nBestBikeStoppieTimeMs;
    float stoppieDist = pPlayer->fBestBikeStoppieDistM;
    pPlayer->nBestCarTwoWheelsTimeMs = 0;
    pPlayer->fBestCarTwoWheelsDistM = 0.0f;
    pPlayer->nBestBikeWheelieTimeMs = 0;
    pPlayer->fBestBikeWheelieDistM = 0.0f;
    pPlayer->nBestBikeStoppieTimeMs = 0;
    pPlayer->fBestBikeStoppieDistM = 0.0f;

    if (twoWheelsDist > 0.0f)
    {
        twoWheelsTime /= 1000;
        int32 dist = (int32)twoWheelsDist;
        int32 bonus = (twoWheelsTime + dist) / 2;
        pPlayer->Score += bonus;
        if (!FrontEndMenuManager.IsMetric())
            s_hjTwoWheelFeet = (int32)(twoWheelsDist / 0.3f);
        PrintWithNumbers("WHEEL02", 3000, 1, bonus, s_hjTwoWheelFeet, twoWheelsTime);
    }

    if (wheelieDist > 0.0f)
    {
        wheelieTime /= 1000;
        int32 dist = (int32)wheelieDist;
        int32 frac = (int32)((wheelieDist - (float)dist) * 100.0f);
        int32 bonus = dist * 2 / 5 / 2;
        pPlayer->Score += bonus;
        if (FrontEndMenuManager.IsMetric())
            PrintWithNumbers("WHEEL06", 3000, 1, bonus, dist, frac, wheelieTime);
        else
            PrintWithNumbers("WHEEL07", 3000, 1, bonus, (int32)(wheelieDist / 0.3f), wheelieTime);
    }

    if (stoppieDist > 0.0f)
    {
        stoppieTime /= 1000;
        int32 dist = (int32)stoppieDist;
        int32 frac = (int32)((stoppieDist - (float)dist) * 100.0f);
        int32 bonus = dist / 2;
        pPlayer->Score += bonus;
        if (FrontEndMenuManager.IsMetric())
            PrintWithNumbers("WHEEL11", 3000, 1, bonus, dist, frac, stoppieTime);
        else
            PrintWithNumbers("WHEEL12", 3000, 1, bonus, (int32)(stoppieDist / 0.3f), stoppieTime);
    }
}

// the jump loop's part before its wait
static void HJSample(CVehicle* pVehicle)
{
    s_hjFrames++;
    CVector pos = pVehicle->GetPosition();
    s_hjZ = pos.z;
    s_hjLastHeading = s_hjHeading;
    if (!s_hjStarted)
    {
        s_hjLastHeading = GetCarHeading(pVehicle);
        s_hjStart = pos;
        s_hjStarted = true;
    }
}

static void HJFinish(CPlayerInfo* pPlayer, CVehicle* pVehicle)
{
    int32 distance = 0;     // $1299
    int32 distanceFrac = 0; // $1298
    int32 height = 0;       // $1292
    int32 heightFrac = 0;   // $1297

    if (s_hjStarted)
    {
        CVector pos = pVehicle->GetPosition();
        float dist = (CVector2D(pos) - CVector2D(s_hjStart)).Magnitude();
        distance = (int32)dist;
        s_hjMaxZ -= s_hjStart.z;
        height = (int32)s_hjMaxZ;
        distanceFrac = (int32)((dist - (float)distance) * 100.0f);
        s_hjMaxZ -= (float)height;
        heightFrac = (int32)(s_hjMaxZ * 100.0f);
    }

    // the scm tests the height's fraction here, so this one never counts
    int32 stunts = 0;
    if (s_hjMaxZ > 4.0f)
        stunts++;
    if (distance > 40)
        stunts++;
    if (s_hjFlips > 1)
        stunts++;
    if (s_hjSpins > 360)
        stunts++;
    if (stunts <= 0)
        return;

    int32 bonus = s_hjFlips * 180 + s_hjSpins + distance * 6 + height * 45;
    bonus = bonus * stunts / 3 / 5;
    pPlayer->Score += bonus;

    static const char* s_labels[] = {"HJ_IS", "HJ_DIS", "HJ_TIS", "HJ_QIS"};
    if (stunts <= 4)
    {
        PrintWithNumbers(s_labels[stunts - 1], 2000, 1, bonus);
    }

    if (FrontEndMenuManager.IsMetric())
        PrintWithNumbers("HJSTAT", 5000, 5, distance, distanceFrac, height, heightFrac, s_hjFlips, s_hjSpins);
    else
        PrintWithNumbers("HJSTATF", 5000, 5, (int32)(distance / 0.3f), (int32)(height / 0.3f), s_hjFlips, s_hjSpins);
}

void CScriptWorld::ProcessStuntBonus()
{
    CPlayerInfo* pPlayer = &CWorld::Players[0];
    CPlayerPed* pPed = pPlayer->pPed;

    if (s_hjState == HJ_IN_AIR)
    {
        // the jump loop's part after its wait
        CVehicle* pVehicle = GetHJVehicle();
        if (IsCarDead(pVehicle) || pPlayer->PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING || !pPed || !pPed->m_nPedFlags.bInVehicle)
        {
            s_hjState = HJ_IDLE;
            return;
        }

        bool bUpright = pVehicle->GetMatrix().GetUp().z >= 0.0f;
        if (!bUpright && !s_hjUpsideDown)
            s_hjUpsideDown = true;
        if (bUpright && s_hjUpsideDown)
        {
            s_hjFlips++;
            s_hjUpsideDown = false;
        }

        s_hjHeading = GetCarHeading(pVehicle);
        float turn = s_hjHeading - s_hjLastHeading;
        if (turn > 180.0f)
            turn = 360.0f - turn;
        else if (turn < -180.0f)
            turn = 360.0f + turn;
        if (turn < 0.0f)
            turn = -turn;
        s_hjRotation += turn;
        s_hjSpins = (int32)s_hjRotation;

        if (s_hjZ > s_hjMaxZ)
            s_hjMaxZ = s_hjZ;
        s_hjZ = 0.0f;

        if (IsCarInAirProper(pVehicle) || s_hjFrames < 10)
        {
            HJSample(pVehicle);
            return;
        }

        s_hjState = HJ_IDLE;
        HJFinish(pPlayer, pVehicle);
        return;
    }

    if (pPlayer->PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING || !pPed)
        return;
    if (!pPed->m_nPedFlags.bInVehicle || !pPed->m_pMyVehicle)
        return;

    CVehicle* pVehicle = pPed->m_pMyVehicle;
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        return;
    if (pVehicle->GetVehicleAppearance() == APR_PLANE || pVehicle->GetVehicleAppearance() == APR_HELI || pVehicle->GetVehicleAppearance() == APR_BOAT)
        return;
    if (pVehicle->m_nModelIndex == 539) // vortex
        return;
    if (CPad::GetPad(0)->DisablePlayerControls & DISABLE_CONTROLS_SCRIPT)
        return;
    if (!IsStuntBonusEnabled())
        return;

    s_hjVehicle = CPools::GetVehiclePool().GetIndex(pVehicle);
    ProcessWheelieStats(pPlayer);

    if (!IsCarInAirProper(pVehicle))
        return;

    s_hjSpins = 0;
    s_hjHeading = 0.0f;
    s_hjFlips = 0;
    s_hjUpsideDown = false;
    s_hjStarted = false;
    s_hjMaxZ = -100.0f;
    s_hjZ = 0.0f;
    s_hjStart = CVector(0.0f, 0.0f, 0.0f);
    s_hjRotation = 0.0f;
    s_hjLastHeading = 0.0f;
    s_hjFrames = 0;

    HJSample(pVehicle);
    s_hjState = HJ_IN_AIR;
}
