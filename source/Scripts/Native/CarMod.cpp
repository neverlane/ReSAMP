#include "CarMod.h"

#include "../../Animation/RpAnimBlend.h"
#include "../../App/Skeleton.h"
#include "../../Audio/AudioEngine.h"
#include "../../Audio/Radio/RadioStations.h"
#include "../../Collision/ColStore.h"
#include "../../Core/General.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Frontend.h"
#include "../../FrontEnd/Hud.h"
#include "../../FrontEnd/MenuSystem.h"
#include "../../FrontEnd/Messages.h"
#include "../../FrontEnd/Radar.h"
#include "../../FrontEnd/Text.h"
#include "../../ModelInfo/AtomicModelInfo.h"
#include "../../ModelInfo/HierarchyIds.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Peds/Input/Pad.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Peds/Tasks/Task.h"
#include "../../Peds/Tasks/TaskTypes.h"
#include "../../Renderer/ScreenScale.h"
#include "../../Vehicles/Automobile.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../../World/Camera/Camera.h"
#include "../../World/EntryExits.h"
#include "../../World/Game.h"
#include "../../World/Garages.h"
#include "../../World/Shopping.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/Weather/TimeCycle.h"
#include "../../World/World.h"
#include "../Script.h"

#include <tracy/Tracy.hpp>

#include <string.h>

// is_button_pressed's buttons
#define CARMOD_BUTTON_TRIANGLE 15
#define CARMOD_BUTTON_CROSS 16

#define CARMOD_COLOUR_PRICE 150
#define CARMOD_PAINTJOB_PRICE 500

// report_mission_audio_event_at_position's sounds
#define CARMOD_SOUND_BUY_MOD 1133
#define CARMOD_SOUND_BUY_RESPRAY 1134
#define CARMOD_SOUND_REFUSED 1055

// the nitro help: never, due, shown. main.scm's 2758, kept for the session
static int NitroHelpState;

CarModEventHandler CCarMod::ms_EventHandler;

// print_now
static void PrintNow(const char* pKey, int Time, int Flag)
{
    char* pString = TheText.Get(pKey);
    if (!pString || pString[0] != '~' || pString[1] != 'z' || pString[2] != '~' || FrontEndMenuManager.m_PrefsShowSubtitles)
        CMessages::AddMessageJumpQ(pString, Time, Flag);
}
static CCarMod* pCarMod;

// each camera: position, then the point it looks at. The cameras are picked by mod type
static const float StreetRacerCams[15][6] = {
    {611.294f, -121.253f, 999.034f, 612.06f, -121.797f, 998.693f},  {612.551f, -126.877f, 997.675f, 613.169f, -126.092f, 997.632f},
    {615.771f, -126.883f, 998.787f, 616.112f, -125.981f, 998.52f},  {612.551f, -126.877f, 997.675f, 613.169f, -126.092f, 997.632f},
    {611.69f, -124.134f, 998.957f, 612.664f, -124.0f, 998.772f},    {610.869f, -123.946f, 998.829f, 611.82f, -123.847f, 998.537f},
    {618.915f, -125.908f, 997.267f, 618.078f, -125.365f, 997.326f}, {611.384f, -122.433f, 997.429f, 612.226f, -122.972f, 997.436f},
    {618.915f, -125.908f, 997.267f, 618.078f, -125.365f, 997.326f}, {611.137f, -124.28f, 998.132f, 612.136f, -124.23f, 998.148f},
    {610.821f, -126.015f, 997.332f, 611.626f, -125.423f, 997.318f}, {619.001f, -126.195f, 997.444f, 618.342f, -125.443f, 997.461f},
    {617.813f, -126.81f, 999.648f, 617.337f, -126.101f, 999.128f},  {611.294f, -121.253f, 999.034f, 612.06f, -121.797f, 998.693f},
    {611.294f, -121.253f, 999.034f, 612.06f, -121.797f, 998.693f},
};

// the last row is camera 14 for anything but the remington (534)
static const float LowRiderCams[16][6] = {
    {611.92f, -71.983f, 998.987f, 612.818f, -72.38f, 998.797f},   {613.505f, -77.61f, 997.677f, 614.004f, -76.753f, 997.802f},
    {617.662f, -77.58f, 998.585f, 618.012f, -76.679f, 998.329f},  {616.065f, -77.465f, 998.157f, 616.652f, -76.69f, 997.924f},
    {615.755f, -77.977f, 999.347f, 616.099f, -77.105f, 999.0f},   {612.339f, -74.645f, 998.718f, 613.331f, -74.593f, 998.606f},
    {620.776f, -76.608f, 997.237f, 620.051f, -75.949f, 997.438f}, {612.114f, -74.496f, 997.782f, 613.111f, -74.454f, 997.711f},
    {620.776f, -76.608f, 997.237f, 620.051f, -75.949f, 997.438f}, {612.114f, -74.496f, 997.782f, 613.111f, -74.454f, 997.711f},
    {612.114f, -74.496f, 997.782f, 613.111f, -74.454f, 997.711f}, {620.846f, -76.877f, 997.351f, 620.213f, -76.111f, 997.463f},
    {621.041f, -74.946f, 998.933f, 620.076f, -74.953f, 998.673f}, {612.258f, -72.185f, 998.882f, 613.129f, -72.67f, 998.796f},
    {612.114f, -74.496f, 997.782f, 613.111f, -74.454f, 997.711f}, {615.737f, -77.256f, 998.634f, 616.234f, -76.403f, 998.472f},
};

static const float TransfenderCams[15][6] = {
    {612.767f, 0.57f, 1002.11f, 613.666f, 0.164f, 1001.95f},    {614.438f, -4.576f, 1000.63f, 614.98f, -3.738f, 1000.57f},
    {618.187f, -5.388f, 1002.42f, 618.481f, -4.49f, 1002.1f},   {615.667f, -4.542f, 1000.27f, 616.239f, -3.743f, 1000.45f},
    {613.67f, -1.479f, 1002.23f, 614.647f, -1.531f, 1002.03f},  {613.535f, -1.792f, 1002.53f, 614.406f, -1.795f, 1002.03f},
    {621.91f, -3.627f, 1000.41f, 621.047f, -3.13f, 1000.31f},   {611.612f, -1.485f, 1001.78f, 612.603f, -1.507f, 1001.64f},
    {621.48f, -3.495f, 1000.33f, 620.591f, -3.05f, 1000.43f},   {612.612f, -1.765f, 1001.3f, 613.567f, -1.63f, 1001.04f},
    {611.612f, -1.485f, 1001.78f, 612.603f, -1.507f, 1001.64f}, {621.48f, -3.495f, 1000.33f, 620.591f, -3.05f, 1000.43f},
    {622.596f, -2.014f, 1003.02f, 621.766f, -2.017f, 1002.46f}, {612.767f, 0.57f, 1002.11f, 613.666f, 0.164f, 1001.95f},
    {613.584f, -0.713f, 1002.03f, 614.562f, -0.84f, 1001.86f},
};

// per mod type (get_vehicle_mod_type): the main menu's label and the camera that previews it, -1 for none
static const struct
{
    const char* pLabel;
    int Camera;
} ModTypes[17] = {
    {"CARM3", 5},   {"CARM17", 5},  {"CARM2", 2}, {"CARM4", 3},  {"CARM13", 10}, {"CARM14", 11}, {"CARM9", 9}, {"CARM10", 4},  {"CARM6", 12},
    {"CARM18", 13}, {"CARM16", 13}, {NULL, -1},   {"CARM12", 1}, {"CARM5", 6},   {"CARM7", 7},   {"CARM8", 8}, {"CARM15", 14},
};
// the order the script tests the types in, which is the order their entries reach the main menu
static const int ModTypeOrder[16] = {12, 3, 7, 13, 8, 2, 0, 1, 14, 15, 6, 4, 5, 16, 9, 10};

// models the colour menu offers one colour for, and models it offers two for; any other keeps the last count
static const int32 OneColourModels[] = {401, 402, 404, 405, 409, 410, 411, 412, 413, 415, 418, 419, 421, 426, 434, 436, 440, 444, 445, 451, 457, 458, 461, 462, 463, 468, 474, 475,
                                        477, 478, 481, 482, 500, 506, 507, 510, 516, 518, 521, 526, 527, 529, 530, 531, 533, 534, 539, 540, 543, 545, 546, 547, 550, 551, 552, 555,
                                        556, 559, 560, 561, 509, 562, 558, 565, 571, 572, 574, 579, 580, 581, 582, 585, 586, 589, 587, 600, 602, 420, 400, 439, 535, 542, 549, 438};
static const int32 TwoColourModels[] = {422, 423, 424, 429, 442, 536, 466, 467, 471, 479, 483, 489, 491, 492, 494, 495, 496,
                                        502, 503, 504, 517, 522, 525, 480, 541, 554, 567, 573, 575, 576, 583, 603, 557};

static bool IsModelInList(int32 Model, const int32* pList, int Count)
{
    for (int i = 0; i < Count; i++)
    {
        if (pList[i] == Model)
            return true;
    }
    return false;
}

// ---- opcode helpers: each the engine code of its handler ----

static bool IsButtonPressed(int Button)
{
    CPad* pPad = CPad::GetPad(0);
    if (pPad->JustOutOfFrontEnd)
        return false;
    return Button == CARMOD_BUTTON_TRIANGLE ? pPad->GetButtonTriangle() != 0 : pPad->GetButtonCross() != 0;
}

static bool IsPedStopped(CPed* pPedToCheck)
{
    eMoveState PedMoveState;

    if (pPedToCheck->m_nPedFlags.bInVehicle && pPedToCheck->m_pMyVehicle)
    {
        if (pPedToCheck->m_pMyVehicle->GetDistanceTravelled() <= 0.01f * CTimer::GetTimeStep())
            return TRUE;
    }
    else
    {
        if (pPedToCheck->IsPlayer())
        {
            CAnimBlendAssociation* pTempAnim;

            pTempAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPedToCheck->m_pRwObject, ANIM_STD_RUNSTOP1);
            if (pTempAnim)
                return FALSE;
            pTempAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPedToCheck->m_pRwObject, ANIM_STD_RUNSTOP2);
            if (pTempAnim)
                return FALSE;
            pTempAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPedToCheck->m_pRwObject, ANIM_STD_JUMP_LAUNCH);
            if (pTempAnim)
                return FALSE;
            pTempAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPedToCheck->m_pRwObject, ANIM_STD_JUMP_GLIDE);
            if (pTempAnim)
                return FALSE;
        }

        PedMoveState = pPedToCheck->GetMoveState();

        if (PedMoveState >= PEDMOVE_WALK)
            return FALSE;

        if (!pPedToCheck->m_nPedFlags.bIsInTheAir && !pPedToCheck->m_nPedFlags.bIsLanding && pPedToCheck->m_nPedFlags.bIsStanding)
        {
            if (pPedToCheck->m_extractedVelocity.x == 0.0f && pPedToCheck->m_extractedVelocity.y == 0.0f)
                return TRUE;
        }
    }

    return FALSE;
}

// locate_stopped_char_in_car_3d and locate_char_in_car_3d. The id stands in for the script's address for the highlight
static bool LocateCharInCar(CPed* pPed, float x, float y, float z, float dx, float dy, float dz, bool bStopped, uintptr_t HighlightID)
{
    const CVector CharPos = pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle ? pPed->m_pMyVehicle->GetPosition() : pPed->GetPosition();
    bool bResult = false;
    if (!bStopped || IsPedStopped(pPed))
    {
        if (CharPos.x >= x - dx && CharPos.x <= x + dx && CharPos.y >= y - dy && CharPos.y <= y + dy && CharPos.z >= z - dz && CharPos.z <= z + dz)
            bResult = pPed->m_nPedFlags.bInVehicle != 0;
    }
    if (HighlightID)
        CTheScripts::HighlightImportantArea(HighlightID, x - dx, y - dy, x + dx, y + dy, z);
    return bResult;
}

static bool IsCharSittingInCar(CPed* pPed, CVehicle* pVehicle)
{
    if (!pPed->m_nPedFlags.bInVehicle || pPed->m_pMyVehicle != pVehicle)
        return false;
    CTask* pTask = pPed->GetPedIntelligence()->GetTaskActiveSimplest();
    return pTask && (pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE || pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY);
}

static bool IsSuitableVehicle(CVehicle* pVehicle)
{
    // is_char_in_flying_vehicle, is_char_in_any_boat, is_big_vehicle and is_emergency_services_vehicle
    const eVehicleAppearance Appearance = pVehicle->GetVehicleAppearance();
    if (Appearance == APR_PLANE || Appearance == APR_HELI || Appearance == APR_BOAT)
        return false;
    if (pVehicle->m_nVehicleFlags.bIsBig)
        return false;
    if (pVehicle->IsLawEnforcementVehicle())
        return false;
    const int32 Model = pVehicle->GetModelIndex();
    return Model != MODEL_AMBULAN && Model != MODEL_FIRETRUK && Model != MODEL_FIRELA;
}

static uint32 GetHandlingFlags(CVehicle* pVehicle)
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());
    return mod_HandlingManager.GetPointer(pModelInfo->GetHandlingId())->hFlags;
}

static bool IsCarLowRider(CVehicle* pVehicle)
{
    return (GetHandlingFlags(pVehicle) & HF_LOW_RIDER) != 0;
}

static bool IsCarStreetRacer(CVehicle* pVehicle)
{
    return (GetHandlingFlags(pVehicle) & HF_STREET_RACER) != 0;
}

static bool IsCarDead(CVehicle* pVehicle)
{
    return pVehicle == NULL || pVehicle->GetStatus() == STATUS_WRECKED || pVehicle->m_nVehicleFlags.bIsDrowning;
}

// get_vehicle_mod_type: anything else gives back the model
static int32 GetVehicleModType(int32 ModelIndex)
{
    CAtomicModelInfo* pUpgradeInfo = (CAtomicModelInfo*)CModelInfo::GetModelInfo(ModelIndex);
    const uint32 UpgradeID = pUpgradeInfo->GetUpgradeId();
    if (pUpgradeInfo->GetIsReplacementUpgrade())
    {
        switch (UpgradeID)
        {
            case CAR_CHASSIS:
                return VEHICLE_REPLACEMENT_CHASSIS;
            case CAR_WHEEL_RF:
                return VEHICLE_REPLACEMENT_WHEEL;
            case CAR_EXHAUST:
                return VEHICLE_REPLACEMENT_EXHAUST;
            case CAR_BUMPFRONT:
                return VEHICLE_REPLACEMENT_FRONT_BUMPER;
            case CAR_BUMPREAR:
                return VEHICLE_REPLACEMENT_REAR_BUMPER;
            case CAR_MISC_A:
            case CAR_MISC_B:
            case CAR_MISC_C:
                return VEHICLE_REPLACEMENT_MISC;
        }
    }
    else
    {
        switch (UpgradeID)
        {
            case VEH_UPGRADE_BONNET:
                return VEHICLE_UPGRADE_BONNET;
            case VEH_UPGRADE_BONNET_LEFT:
            case VEH_UPGRADE_BONNET_RIGHT:
                return VEHICLE_UPGRADE_BONNET_LEFT_RIGHT;
            case VEH_UPGRADE_SPOILER:
                return VEHICLE_UPGRADE_SPOILER;
            case VEH_UPGRADE_WING_LEFT:
            case VEH_UPGRADE_WING_RIGHT:
                return VEHICLE_UPGRADE_WING;
            case VEH_UPGRADE_FRONTBULLBAR:
                return VEHICLE_UPGRADE_FRONT_BULLBAR;
            case VEH_UPGRADE_BACKBULLBAR:
                return VEHICLE_UPGRADE_REAR_BULLBAR;
            case VEH_UPGRADE_FRONTLIGHTS:
                return VEHICLE_UPGRADE_FRONT_LIGHTS;
            case VEH_UPGRADE_ROOF:
                return VEHICLE_UPGRADE_ROOF;
            case VEH_UPGRADE_NITRO:
                return VEHICLE_UPGRADE_NITRO;
            case VEH_UPGRADE_HYDRAULICS:
                return VEHICLE_UPGRADE_HYDRAULICS;
            case VEH_UPGRADE_STEREO:
                return VEHICLE_UPGRADE_STEREO;
        }
    }
    return ModelIndex;
}

// get_current_car_mod
static int32 GetCurrentCarMod(CVehicle* pVehicle, int32 Type)
{
    int32 ModelIndex = -1;
    switch (Type)
    {
        case VEHICLE_UPGRADE_BONNET:
            ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_BONNET);
            break;
        case VEHICLE_UPGRADE_BONNET_LEFT_RIGHT:
            ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_BONNET_LEFT);
            if (ModelIndex == -1)
                ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_BONNET_RIGHT);
            break;
        case VEHICLE_UPGRADE_SPOILER:
            ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_SPOILER);
            break;
        case VEHICLE_UPGRADE_WING:
            ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_WING_LEFT);
            if (ModelIndex == -1)
                ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_WING_RIGHT);
            break;
        case VEHICLE_UPGRADE_FRONT_BULLBAR:
            ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_FRONTBULLBAR);
            break;
        case VEHICLE_UPGRADE_REAR_BULLBAR:
            ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_BACKBULLBAR);
            break;
        case VEHICLE_UPGRADE_FRONT_LIGHTS:
            ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_FRONTLIGHTS);
            break;
        case VEHICLE_UPGRADE_ROOF:
            ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_ROOF);
            break;
        case VEHICLE_UPGRADE_NITRO:
            ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_NITRO);
            break;
        case VEHICLE_UPGRADE_HYDRAULICS:
            ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_HYDRAULICS);
            break;
        case VEHICLE_UPGRADE_STEREO:
            ModelIndex = pVehicle->GetUpgrade(VEH_UPGRADE_STEREO);
            break;
        case VEHICLE_REPLACEMENT_WHEEL:
            ModelIndex = pVehicle->GetReplacementUpgrade(CAR_WHEEL_RF);
            break;
        case VEHICLE_REPLACEMENT_EXHAUST:
            ModelIndex = pVehicle->GetReplacementUpgrade(CAR_EXHAUST);
            break;
        case VEHICLE_REPLACEMENT_FRONT_BUMPER:
            ModelIndex = pVehicle->GetReplacementUpgrade(CAR_BUMPFRONT);
            break;
        case VEHICLE_REPLACEMENT_REAR_BUMPER:
            ModelIndex = pVehicle->GetReplacementUpgrade(CAR_BUMPREAR);
            break;
        case VEHICLE_REPLACEMENT_MISC:
            ModelIndex = pVehicle->GetReplacementUpgrade(CAR_MISC_A);
            break;
    }
    return ModelIndex;
}

static void MarkVehicleModAsNoLongerNeeded(int32 ModelIndex)
{
    CStreaming::SetMissionDoesntRequireModel(ModelIndex);
    const int32 OtherModel = CVehicleModelInfo::ms_linkedUpgrades.FindOtherUpgrade(ModelIndex);
    if (OtherModel != -1)
        CStreaming::SetMissionDoesntRequireModel(OtherModel);
}

static void SetCarCoordinates(CVehicle* pVehicle, const CVector& Pos)
{
    pVehicle->SetCoordsOfScriptCar(Pos.x, Pos.y, Pos.z, false, true);
}

static void SetCarHeading(CVehicle* pVehicle, float fHeading)
{
    pVehicle->SetHeading(DEGTORAD(fHeading));
}

// request_collision and load_scene
static void LoadSceneAt(const CVector& Pos)
{
    CColStore::RequestCollision(CVector(Pos.x, Pos.y, 0.0f), CGame::currArea);
    CTimer::Stop();
    CStreaming::LoadScene(Pos);
    CTimer::Update();
}

// set_area_visible, set_char_area_visible and set_vehicle_area_visible for the player and his car
static void SetAreaVisible(CPed* pPlayerPed, CVehicle* pVehicle, int32 Area)
{
    CGame::currArea = Area;
    CStreaming::RemoveBuildingsNotInArea(Area);
    pPlayerPed->SetAreaCode(Area);
    if (Area == AREA_MAIN_MAP)
    {
        pPlayerPed->m_pLastEntryExit = NULL;
        CEntryExitManager::ClearEntryExitStack();
        CTimeCycle::StopExtraColour(false);
    }
    pVehicle->SetAreaCode(Area);
}

static void SetPlayerControl(bool bOn)
{
    CWorld::Players[0].MakePlayerSafe(!bOn, 10.0f);
}

static void DoFade(int Time, int InOrOut)
{
    TheCamera.Fade(Time / 1000.0f, InOrOut);
}

static void ReportAudioEvent(int Event)
{
    // the script's position globals 69-71 are never set
    CVector Pos(0.0f, 0.0f, 0.0f);
    AudioEngine.ReportMissionAudioEvent(Event, Pos);
}

static void ClearThisPrint(const char* pKey)
{
    CMessages::ClearThisPrint(TheText.Get(pKey));
}

static void CopyMenuLabel(char* pDest, const char* pLabel)
{
    pDest[0] = '\0';
    if (pLabel && StrICmp(pLabel, "DUMMY") != 0)
        strncpy(pDest, pLabel, 9);
}

// create_menu and create_menu_grid
static uint8 CreateMenu(uint8 Type, const char* pTitle, float x, float y, float ColumnSize, int Columns, bool bInput, bool bBorder, int Orientation)
{
    char Title[10];
    CopyMenuLabel(Title, pTitle);
    x *= RsGlobal.screenWidth / DEFAULT_SCREEN_WIDTH;
    ColumnSize *= RsGlobal.screenWidth / DEFAULT_SCREEN_WIDTH;
    y *= RsGlobal.screenHeight / DEFAULT_SCREEN_HEIGHT;
    return CMenuSystem::CreateNewMenu(Type, Title, x, y, ColumnSize, Columns, bInput, bBorder, Orientation);
}

// set_menu_column: a header and twelve items, NULL or DUMMY for none
static void SetMenuColumn(uint8 Menu, uint8 Column, const char* pHeader, const char* const* ppItems)
{
    char Header[10];
    char Items[12][10];
    CopyMenuLabel(Header, pHeader);
    for (int i = 0; i < 12; i++)
        CopyMenuLabel(Items[i], ppItems[i]);
    CMenuSystem::InsertItems(Menu, Column, Header, Items[0], Items[1], Items[2], Items[3], Items[4], Items[5], Items[6], Items[7], Items[8], Items[9], Items[10], Items[11]);
}

static void SetMenuItemWithNumber(uint8 Menu, uint8 Column, uint8 Row, const char* pKey, int32 Number)
{
    char Key[10];
    strncpy(Key, pKey, 10);
    CMenuSystem::InsertOneMenuItemWithNumber(Menu, Column, Row, Key, Number, -1);
}

static void SetMenuColumnWidth(uint8 Menu, uint8 Column, uint16 Width)
{
    Width = Width * (RsGlobal.screenWidth / DEFAULT_SCREEN_WIDTH);
    CMenuSystem::SetColumnWidth(Menu, Column, Width);
}

static int GetMenuItemSelected(uint8 Menu)
{
    const int Selected = CMenuSystem::CheckForSelected(Menu);
    return Selected < 0 ? 0 : Selected;
}

static void DeleteMenu(uint8& Menu, bool& bFlag)
{
    if (bFlag)
    {
        CMenuSystem::SwitchOffMenu(Menu);
        bFlag = false;
    }
}

// ---- the network commit point ----

// the script's 09c6, a no-op in single player
void CCarMod::CommitEvent(eCarModEvent Event, CVehicle* pVehicle, int32 Param1, int32 Param2)
{
    if (ms_EventHandler && pVehicle)
        ms_EventHandler(Event, pVehicle, Param1, Param2);
}

// ---- trigger ----

void CCarMod::Update()
{
    ZoneScopedN("CCarMod::Update");
    if (pCarMod && !pCarMod->Process())
    {
        delete pCarMod;
        pCarMod = NULL;
    }

    // main.scm: start the script while a mod garage is open
    if (CWorld::Players[0].PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING)
        return;
    static char GarageNames[5][8] = {"BODLAWN", "MODLAST", "MDSSFSE", "MDS1SFS", "VECMOD"};
    bool bOpen = false;
    for (int i = 0; i < 5; i++)
    {
        const int16 Garage = CGarages::FindGarageIndex(GarageNames[i]);
        if (Garage >= 0 && CGarages::IsGarageOpen(Garage))
            bOpen = true;
    }
    if (bOpen)
    {
        if (pCarMod == NULL)
            pCarMod = new CCarMod;
    }
    else if (pCarMod && pCarMod->m_Stage == 0 && pCarMod->m_Step == 0)
    {
        // the script would idle on until the player leaves his car; idle, it holds nothing
        delete pCarMod;
        pCarMod = NULL;
    }
}

void CCarMod::Shutdown()
{
    delete pCarMod;
    pCarMod = NULL;
}

CCarMod::CCarMod()
{
    m_Stage = 0;
    m_Step = 0;
    m_pCar = NULL;
    m_ExitPos = CVector(0.0f, 0.0f, 0.0f);
    m_Garage = 0;
    m_DoorLockState = 0;
    m_CarModelAtEntry = 0;
    m_CarModel = 0;
    m_bRefusalShown = false;
    m_bNoMoneyShown = false;
    m_bAlreadyOwnedShown = false;
    m_bSameColourShown = false;
    m_TimerStart = 0;
    m_Language = FrontEndMenuManager.m_PrefsLanguage;
    for (int i = 0; i < NUM_CAMERAS; i++)
        m_Cams[i][0] = m_Cams[i][1] = CVector(0.0f, 0.0f, 0.0f);
    m_PreviewCam[0] = m_PreviewCam[1] = CVector(0.0f, 0.0f, 0.0f);
    m_MainMenu = m_ItemMenu = m_GridMenu = m_BuyMenu = m_SlotMenu = 0;
    m_bMainMenu = m_bItemMenu = m_bGridMenu = m_bBuyMenu = m_bSlotMenu = false;
    m_LastMenuType = 0;
    memset(m_Labels, 0, sizeof(m_Labels));
    memset(m_Prices, 0, sizeof(m_Prices));
    memset(m_ItemModels, 0, sizeof(m_ItemModels));
    memset(m_ItemActive, 0, sizeof(m_ItemActive));
    memset(m_MenuTypes, 0, sizeof(m_MenuTypes));
    m_NumMainItems = 0;
    memset(m_TypeItems, 0, sizeof(m_TypeItems));
    memset(m_TypeCount, 0, sizeof(m_TypeCount));
    m_NumItemsInShop = 0;
    m_NumItems = 0;
    m_NumItemsToActivate = 0;
    m_NumAvailableMods = 0;
    m_SelMain = m_SelItem = m_SelSlot = m_SelColour = 0;
    m_bSlot1 = false;
    m_NumColourSlots = 0;
    m_NumColours = 0;
    m_NumPaintjobs = 0;
    m_Colour1 = m_Colour2 = 0;
    m_Paintjob = 0;
    m_NewPaintjob = 0;
    m_PaintjobNumber = 0;
    m_ModModel = 0;
    m_CurrentMod = 0;
}

CCarMod::~CCarMod() {}

// ---- gosubs ----

int CCarMod::MenuY(int Language1Y, int OtherY) const
{
    return m_Language == 1 || m_Language == 2 ? Language1Y : OtherY;
}

void CCarMod::SetCamera(const CVector* pCam)
{
    TheCamera.SetCamPositionForFixedMode(pCam[0], CVector(0.0f, 0.0f, 0.0f));
    TheCamera.TakeControlNoEntity(pCam[1], 2, 1);
}

// 2046: on foot, the last menu made goes
void CCarMod::DeleteMenusOnFoot()
{
    CPed* pPlayerPed = CWorld::Players[0].pPed;
    if (pPlayerPed && pPlayerPed->m_nPedFlags.bInVehicle)
        return;
    switch (m_LastMenuType)
    {
        case 1:
            CMenuSystem::SwitchOffMenu(m_MainMenu);
            break;
        case 2:
            CMenuSystem::SwitchOffMenu(m_ItemMenu);
            break;
        case 3:
            CMenuSystem::SwitchOffMenu(m_SlotMenu);
            break;
        case 4:
            CMenuSystem::SwitchOffMenu(m_BuyMenu);
            break;
    }
}

// 24183
void CCarMod::CountAvailableMods()
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_pCar->GetModelIndex());
    m_NumAvailableMods = 0;
    for (int i = 0; i < 16; i++)
    {
        // the script indexes with its never set array 10449, so always asks for upgrade 0
        if (pModelInfo->GetVehicleUpgrade(0) != -1)
            m_NumAvailableMods++;
    }
}

// 16081
void CCarMod::BuildMainMenu()
{
    m_NumMainItems = 0;
    memset(m_TypeCount, 0, sizeof(m_TypeCount));
    m_NumPaintjobs = 0;
    m_NumColours = 0;

    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_pCar->GetModelIndex());
    m_NumPaintjobs = pModelInfo->GetNumRemaps();
    if (m_NumPaintjobs != 0 && m_NumMainItems < NUM_MENU_ITEMS)
    {
        StrCopy(m_Labels[m_NumMainItems], "CARM11");
        m_MenuTypes[m_NumMainItems++] = TYPE_PAINTJOB;
    }
    m_NumColours = pModelInfo->GetNumPossibleColours();
    if (m_NumColours != 0 && m_NumMainItems < NUM_MENU_ITEMS)
    {
        StrCopy(m_Labels[m_NumMainItems], "CARM1");
        m_MenuTypes[m_NumMainItems++] = TYPE_COLOUR;
    }

    for (int i = 0; i < m_NumItemsInShop; i++)
    {
        const int32 Item = CShopping::GetItemInShop(i);
        const int32 Type = GetVehicleModType(Item);
        for (int t = 0; t < 16; t++)
        {
            if (ModTypeOrder[t] != Type)
                continue;
            if (m_TypeCount[Type] == 0 && m_NumMainItems < NUM_MENU_ITEMS)
            {
                StrCopy(m_Labels[m_NumMainItems], ModTypes[Type].pLabel);
                m_MenuTypes[m_NumMainItems++] = Type;
            }
            // the script's lists are 12 long, the next one following on
            if (m_TypeCount[Type] < NUM_MENU_ITEMS)
                m_TypeItems[Type][m_TypeCount[Type]++] = Item;
        }
    }
    PadItemList(m_NumMainItems);
}

// 21808
void CCarMod::PadItemList(int From)
{
    for (int i = From; i < NUM_MENU_ITEMS; i++)
    {
        m_ItemModels[i] = -1;
        m_Prices[i] = 0;
        StrCopy(m_Labels[i], "DUMMY");
    }
}

// 17867: the items of the main menu's choice and the camera to show them
void CCarMod::BuildItemList()
{
    const int32 Type = m_MenuTypes[m_SelMain];
    if (Type == TYPE_PAINTJOB)
    {
        m_NumItems = 0;
        m_NumItemsToActivate = m_NumPaintjobs;
        for (; m_NumItems < m_NumPaintjobs && m_NumItems < NUM_MENU_ITEMS; m_NumItems++)
        {
            StrCopy(m_Labels[m_NumItems], "PAINTJB");
            m_Prices[m_NumItems] = CARMOD_PAINTJOB_PRICE;
            m_ItemActive[m_NumItems] = m_Paintjob != m_NumItems;
        }
        PadItemList(m_NumPaintjobs);
        m_PreviewCam[0] = m_Cams[13][0];
        m_PreviewCam[1] = m_Cams[13][1];
    }
    else if (Type >= 0 && Type < NUM_MOD_TYPES && ModTypes[Type].pLabel)
    {
        const int Count = m_TypeCount[Type];
        m_NumItems = 0;
        m_NumItemsToActivate = Count;
        for (; m_NumItems < Count; m_NumItems++)
        {
            const int32 Item = m_TypeItems[Type][m_NumItems];
            memset(m_Labels[m_NumItems], 0, sizeof(m_Labels[m_NumItems]));
            strncpy(m_Labels[m_NumItems], CShopping::GetNameTag(Item), 8);
            m_Prices[m_NumItems] = CShopping::GetPrice(Item);
            m_ItemModels[m_NumItems] = Item;
            m_ItemActive[m_NumItems] = m_CurrentMod != Item;
        }
        PadItemList(Count);
        const int Camera = ModTypes[Type].Camera;
        m_PreviewCam[0] = m_Cams[Camera][0];
        m_PreviewCam[1] = m_Cams[Camera][1];
    }
}

// 22833: how many colours the model's colour menu offers
void CCarMod::FindNumColourSlots()
{
    if (IsModelInList(m_CarModel, OneColourModels, sizeof(OneColourModels) / sizeof(OneColourModels[0])))
        m_NumColourSlots = 1;
    if (IsModelInList(m_CarModel, TwoColourModels, sizeof(TwoColourModels) / sizeof(TwoColourModels[0])))
        m_NumColourSlots = 2;
}

// 14650
void CCarMod::CreateMainMenu()
{
    if (m_bMainMenu)
        return;
    m_MainMenu = CreateMenu(MENU_TYPE_STANDARD, "UPGRADE", 29.0f, (float)MenuY(165, 145), 186.0f, 1, true, true, 1);
    m_LastMenuType = 1;
    CMenuSystem::SetColumnOrientation(m_MainMenu, 0, 1);
    const char* Items[NUM_MENU_ITEMS];
    for (int i = 0; i < NUM_MENU_ITEMS; i++)
        Items[i] = m_Labels[i];
    SetMenuColumn(m_MainMenu, 0, "DUMMY", Items);
    m_bMainMenu = true;
}

// 15087
void CCarMod::CreateItemMenu()
{
    if (m_bItemMenu)
        return;
    m_ItemMenu = CreateMenu(MENU_TYPE_STANDARD, "UPGRADE", 29.0f, (float)MenuY(165, 145), 186.0f, 1, true, true, 1);
    m_LastMenuType = 2;
    CMenuSystem::SetColumnOrientation(m_ItemMenu, 0, 1);
    const char* Items[NUM_MENU_ITEMS];
    for (int i = 0; i < NUM_MENU_ITEMS; i++)
        Items[i] = m_Labels[i];
    SetMenuColumn(m_ItemMenu, 0, "DUMMY", Items);
    if (m_MenuTypes[m_SelMain] == TYPE_PAINTJOB)
    {
        for (int i = 0; i < m_NumPaintjobs && i < NUM_MENU_ITEMS; i++)
            SetMenuItemWithNumber(m_ItemMenu, 0, i, "PJOB", i + 1);
        for (int i = 0; i < m_NumPaintjobs && i < NUM_MENU_ITEMS; i++)
            CMenuSystem::ActivateOneItem(m_ItemMenu, i, m_ItemActive[i]);
    }
    else
    {
        for (int i = 0; i < m_NumItemsToActivate && i < NUM_MENU_ITEMS; i++)
            CMenuSystem::ActivateOneItem(m_ItemMenu, i, m_ItemActive[i]);
    }
    m_bItemMenu = true;
}

// 15740
void CCarMod::CreateColourGrid()
{
    if (m_bGridMenu)
        return;
    m_GridMenu = CreateMenu(MENU_TYPE_GRID, "CARM1", 29.0f, m_Language == 2 ? 155.0f : 145.0f, 25.7f, 8, true, true, 1);
    m_bGridMenu = true;
}

// 21882
void CCarMod::CreateColourSlotMenu()
{
    if (m_bSlotMenu)
        return;
    const char* pSlot2 = m_NumColourSlots == 1 ? "DUMMY" : "CARCOL2";
    m_SlotMenu = CreateMenu(MENU_TYPE_STANDARD, "UPGRADE", 29.0f, (float)MenuY(165, 145), 93.0f, 2, true, true, 1);
    m_LastMenuType = 3;
    CMenuSystem::SetColumnOrientation(m_SlotMenu, 0, 1);
    const char* Items[NUM_MENU_ITEMS] = {"CARCOL1", pSlot2, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL};
    SetMenuColumn(m_SlotMenu, 0, "UPGRADE", Items);
    CMenuSystem::SetColumnOrientation(m_SlotMenu, 1, 1);
    const char* NoItems[NUM_MENU_ITEMS] = {NULL};
    SetMenuColumn(m_SlotMenu, 1, "COST", NoItems);
    SetMenuItemWithNumber(m_SlotMenu, 1, 0, "DOLLAR", CARMOD_COLOUR_PRICE);
    if (m_NumColourSlots != 1)
        SetMenuItemWithNumber(m_SlotMenu, 1, 1, "DOLLAR", CARMOD_COLOUR_PRICE);
    SetMenuColumnWidth(m_SlotMenu, 0, 140);
    SetMenuColumnWidth(m_SlotMenu, 1, 46);
    m_bSlotMenu = true;
}

// 24279: the buy box, then the car's colours go out as the script's tail does on every call
void CCarMod::CreateBuyMenu()
{
    if (!m_bBuyMenu)
    {
        m_BuyMenu = CreateMenu(MENU_TYPE_STANDARD, "UPGRADE", 29.0f, (float)MenuY(165, 145), 93.0f, 2, false, true, 1);
        m_LastMenuType = 4;
        CMenuSystem::SetColumnOrientation(m_BuyMenu, 0, 1);
        const char* Items[NUM_MENU_ITEMS] = {m_Labels[m_SelItem]};
        SetMenuColumn(m_BuyMenu, 0, "UPGRADE", Items);
        if (m_MenuTypes[m_SelMain] == TYPE_PAINTJOB)
            SetMenuItemWithNumber(m_BuyMenu, 0, 0, "PJOB", m_PaintjobNumber);
        CMenuSystem::SetColumnOrientation(m_BuyMenu, 1, 2);
        const char* NoItems[NUM_MENU_ITEMS] = {NULL};
        SetMenuColumn(m_BuyMenu, 1, "COST", NoItems);
        SetMenuItemWithNumber(m_BuyMenu, 1, 0, "DOLLAR", m_Prices[m_SelItem]);
        SetMenuColumnWidth(m_BuyMenu, 0, 140);
        SetMenuColumnWidth(m_BuyMenu, 1, 46);
        m_bBuyMenu = true;
    }

    // the script spins here, without waiting, until the player is in a car
    CPed* pPlayerPed = CWorld::Players[0].pPed;
    if (pPlayerPed && pPlayerPed->m_nPedFlags.bInVehicle && pPlayerPed->m_pMyVehicle)
    {
        CVehicle* pVehicle = pPlayerPed->m_pMyVehicle;
        CommitEvent(CARMOD_EVENT_COLOURS, pVehicle, pVehicle->m_colour1, pVehicle->m_colour2);
    }
}

void CCarMod::DeleteShopMenus()
{
    DeleteMenu(m_ItemMenu, m_bItemMenu);
    DeleteMenu(m_GridMenu, m_bGridMenu);
    DeleteMenu(m_BuyMenu, m_bBuyMenu);
    DeleteMenu(m_SlotMenu, m_bSlotMenu);
}

// after a purchase: the menus go and the main menu comes back
void CCarMod::BackToMainMenu()
{
    m_Step = 0;
    m_Stage = 3;
    DeleteShopMenus();
    if (!m_bMainMenu)
    {
        BuildMainMenu();
        CreateMainMenu();
    }
    SetCamera(m_Cams[0]);
}

// 14285, which ends the script
void CCarMod::CleanUp()
{
    DeleteMenu(m_MainMenu, m_bMainMenu);
    DeleteShopMenus();
    m_bSlot1 = false;
    m_bRefusalShown = false;
    m_bAlreadyOwnedShown = false;
    m_bNoMoneyShown = false;
    m_bSameColourShown = false;
    m_Garage = 0;
    m_Stage = 0;
    m_Step = 0;
    CRadar::ms_bPlayerIsOffTheMap = false;
    if (NitroHelpState == 1)
    {
        NitroHelpState = 2;
    }
    CPed* pPlayerPed = CWorld::Players[0].pPed;
    if (pPlayerPed && pPlayerPed->m_nPedFlags.bInVehicle && pPlayerPed->m_pMyVehicle)
    {
        CVehicle* pVehicle = pPlayerPed->m_pMyVehicle;
        CommitEvent(CARMOD_EVENT_COLOURS, pVehicle, pVehicle->m_colour1, pVehicle->m_colour2);
    }
}

// ---- the garages outside ----

static const struct
{
    const char* pName;
    float Locations[3][3];
    int NumLocations;
    float Height;
    // the interior: its area, where the car goes and the extra z of the exit
    int Area;
    CVector InteriorPos;
} Garages[3] = {
    {"CARMOD1", {{1042.01f, -1019.93f, 31.127f}, {-1935.53f, 247.029f, 33.561f}, {2387.07f, 1050.51f, 9.812f}}, 3, 2.0f, 1, CVector(617.536f, -1.99f, 999.98f)},
    {"CARMOD2", {{2645.11f, -2045.74f, 12.607f}}, 1, 4.0f, 2, CVector(616.783f, -74.815f, 997.014f)},
    {"CARMOD3", {{-2723.84f, 217.804f, 3.585f}}, 1, 1.0f, 3, CVector(615.286f, -124.239f, 996.995f)},
};

// the outside block of one garage (1 Transfender, 2 Loco Low Co., 3 Wheel Arch Angels)
bool CCarMod::DetectGarage(int Garage, CPed* pPlayerPed)
{
    const int g = Garage - 1;
    bool bAt = false;
    for (int i = 0; i < Garages[g].NumLocations; i++)
    {
        const float* p = Garages[g].Locations[i];
        if (LocateCharInCar(pPlayerPed, p[0], p[1], p[2], 4.0f, 4.0f, Garages[g].Height, true, (uintptr_t)this + Garage * 8 + i))
            bAt = true;
    }

    if (!bAt || !IsCharSittingInCar(pPlayerPed, m_pCar))
    {
        CEntryExitManager::SetEnabledByName(Garages[g].pName, false);
        m_bRefusalShown = false;
        return false;
    }

    if (!IsSuitableVehicle(m_pCar))
    {
        // loco low's refusal here prints every frame, as the script forgets its flag
        if (!m_bRefusalShown)
        {
            PrintNow("MODNO2", 5000, 1);
            if (Garage != 2)
                m_bRefusalShown = true;
            m_Stage = 0;
        }
        return false;
    }

    CountAvailableMods();
    if (m_NumAvailableMods == 0)
    {
        if (!m_bRefusalShown)
        {
            PrintNow("MODNO2", 5000, 1);
            m_bRefusalShown = true;
            m_Stage = 0;
        }
        return false;
    }

    bool bRightShop;
    if (Garage == 1)
        bRightShop = !IsCarStreetRacer(m_pCar) && !IsCarLowRider(m_pCar);
    else if (Garage == 2)
        bRightShop = IsCarLowRider(m_pCar);
    else
        bRightShop = IsCarStreetRacer(m_pCar);
    if (!bRightShop)
    {
        if (!m_bRefusalShown)
        {
            PrintNow("MODNO", 5000, 1);
            m_bRefusalShown = true;
            m_Stage = 0;
        }
        return false;
    }

    if (m_Step == 0)
    {
        SetPlayerControl(false);
        AudioEngine.RetuneRadio(RS_CLASSIC_HIP_HOP); // sa-mp: no favourite station stat, its empty list gave this
        m_DoorLockState = m_pCar->m_eDoorLockState;
        m_pCar->SetCarDoorLocks(CARLOCK_LOCKED_PLAYER_INSIDE);
        if (Garage == 2)
            m_CarModelAtEntry = m_pCar->GetModelIndex();
        DoFade(1000, 0);
        m_Step = 1;
    }
    if (m_Step == 1 && !TheCamera.GetFading())
    {
        CHud::SetZoneName(TheText.Get(Garages[g].pName));
        m_Step = 2;
    }
    if (m_Step == 2)
        EnterGarage(Garage);
    return true;
}

void CCarMod::EnterGarage(int Garage)
{
    const int g = Garage - 1;
    CPed* pPlayerPed = CWorld::Players[0].pPed;

    // the exit is where the car stands; transfender looks for which of its doors, keeping the last when none
    if (Garage == 1)
    {
        for (int i = 0; i < 3; i++)
        {
            const float* p = Garages[g].Locations[i];
            if (LocateCharInCar(pPlayerPed, p[0], p[1], p[2], 4.0f, 4.0f, 2.0f, true, 0))
            {
                m_ExitPos = m_pCar->GetPosition();
                break;
            }
        }
    }
    else
    {
        m_ExitPos = m_pCar->GetPosition();
        if (Garage == 2)
            m_ExitPos.z = 12.5f;
    }

    CommitEvent(CARMOD_EVENT_SHOP, m_pCar, 1, Garages[g].Area);
    SetAreaVisible(pPlayerPed, m_pCar, Garages[g].Area);
    CShopping::LoadShop(Garages[g].pName);
    CShopping::LoadPrices("CARMODS");
    LoadSceneAt(Garages[g].InteriorPos);
    SetCarCoordinates(m_pCar, Garages[g].InteriorPos);
    SetCarHeading(m_pCar, 90.0f);
    m_Garage = Garage;
    m_bRefusalShown = false;
    m_Step = 0;
    m_Stage = 1;
}

// stage 1: the cameras of the shop the car suits
void CCarMod::SetUpCameras()
{
    CTimeCycle::StartExtraColour(4 - 1, false);

    const float(*pTable)[6];
    if (IsCarStreetRacer(m_pCar))
        pTable = StreetRacerCams;
    else if (IsCarLowRider(m_pCar))
        pTable = LowRiderCams;
    else
        pTable = TransfenderCams;
    for (int i = 0; i < NUM_CAMERAS; i++)
    {
        const float* p = pTable[i];
        // loco low's camera 14 is its own for the remington
        if (pTable == LowRiderCams && i == 14 && m_CarModelAtEntry != MODEL_REMINGTN)
            p = LowRiderCams[15];
        m_Cams[i][0] = CVector(p[0], p[1], p[2]);
        m_Cams[i][1] = CVector(p[3], p[4], p[5]);
    }

    m_TimerStart = CTimer::GetTimeInMilliseconds();
    CHud::bScriptDontDisplayRadar = TRUE;
    SetCamera(m_Cams[0]);
    m_Step = 0;
    m_Stage = 2;
}

// ---- buying ----

// stage 5's cross on the buy box
void CCarMod::Buy()
{
    CPlayerInfo& Player = CWorld::Players[0];
    const int32 Score = Player.Score;
    const int32 Type = m_MenuTypes[m_SelMain];

    if (Type == TYPE_COLOUR)
    {
        if (Score >= CARMOD_COLOUR_PRICE)
        {
            const int32 OldColour = m_bSlot1 ? m_Colour1 : m_Colour2;
            if (OldColour != m_SelColour)
            {
                Player.Score -= CARMOD_COLOUR_PRICE;
                m_pCar->SetBodyDirtLevel(0.0f);
                m_Colour1 = m_pCar->m_colour1;
                m_Colour2 = m_pCar->m_colour2;
                ReportAudioEvent(CARMOD_SOUND_BUY_RESPRAY);
                m_pCar->Fix();
                m_pCar->m_nHealth = 1000.0f;
                CShopping::StoreVehicleMods();
                BackToMainMenu();
            }
            else if (!m_bSameColourShown)
            {
                ReportAudioEvent(CARMOD_SOUND_REFUSED);
                PrintNow("COLORNO", 3000, 1);
                m_Step = 2;
                m_bSameColourShown = true;
            }
        }
        else if (!m_bNoMoneyShown)
        {
            ReportAudioEvent(CARMOD_SOUND_REFUSED);
            PrintNow("SHOPNO", 3000, 1);
            m_Step = 2;
            m_bNoMoneyShown = true;
        }
    }
    else if (Type == TYPE_PAINTJOB)
    {
        if (Score >= CARMOD_PAINTJOB_PRICE)
        {
            if (m_NewPaintjob == m_Paintjob)
            {
                if (!m_bAlreadyOwnedShown)
                {
                    ReportAudioEvent(CARMOD_SOUND_REFUSED);
                    PrintNow("CLTHNO2", 3000, 1);
                    m_Step = 2;
                    m_bAlreadyOwnedShown = true;
                }
            }
            else
            {
                Player.Score -= CARMOD_PAINTJOB_PRICE;
                m_pCar->SetBodyDirtLevel(0.0f);
                m_pCar->Fix();
                m_pCar->m_nHealth = 1000.0f;
                CShopping::StoreVehicleMods();
                m_Paintjob = m_NewPaintjob;
                m_Colour1 = m_pCar->m_colour1;
                m_Colour2 = m_pCar->m_colour2;
                ReportAudioEvent(CARMOD_SOUND_BUY_RESPRAY);
                BackToMainMenu();
            }
        }
        else if (!m_bNoMoneyShown)
        {
            ReportAudioEvent(CARMOD_SOUND_REFUSED);
            PrintNow("SHOPNO", 3000, 1);
            m_Step = 2;
            m_bNoMoneyShown = true;
        }
    }
    else
    {
        if (Score >= m_Prices[m_SelItem])
        {
            if (m_CurrentMod != m_ModModel)
            {
                ReportAudioEvent(CARMOD_SOUND_BUY_MOD);
                // the shop takes the money and does the stats
                CShopping::Buy(m_ModModel);
                m_pCar->SetBodyDirtLevel(0.0f);
                CShopping::StoreVehicleMods();
                m_CurrentMod = m_ModModel;
                CommitEvent(CARMOD_EVENT_COMPONENT, m_pCar, m_ModModel, 0);
                // the script tests the list's first label
                if (NitroHelpState == 0 && (!StrICmp(m_Labels[0], "BMBSM") || !StrICmp(m_Labels[0], "BMBTN") || !StrICmp(m_Labels[0], "BMBLN")))
                    NitroHelpState = 1;
                BackToMainMenu();
            }
            else if (!m_bAlreadyOwnedShown)
            {
                ReportAudioEvent(CARMOD_SOUND_REFUSED);
                PrintNow("CLTHNO2", 3000, 1);
                m_Step = 2;
                m_bAlreadyOwnedShown = true;
            }
        }
        else if (!m_bNoMoneyShown)
        {
            ReportAudioEvent(CARMOD_SOUND_REFUSED);
            PrintNow("SHOPNO", 3000, 1);
            m_Step = 2;
            m_bNoMoneyShown = true;
        }
    }
}

// ---- the script's loop ----

bool CCarMod::Process()
{
    CPlayerInfo& Player = CWorld::Players[0];
    CPed* pPlayerPed = Player.pPed;

    if (Player.PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING || pPlayerPed == NULL)
        return false;

    // the script's 2332 is never set by sa-mp's main.scm
    if (m_Stage > 0 && FrontEndMenuManager.HasLanguageChanged())
    {
        if (m_bMainMenu)
            CMenuSystem::SwitchOffMenu(m_MainMenu);
        if (m_bItemMenu)
            CMenuSystem::SwitchOffMenu(m_ItemMenu);
        if (m_bGridMenu)
            CMenuSystem::SwitchOffMenu(m_GridMenu);
        if (m_bBuyMenu)
            CMenuSystem::SwitchOffMenu(m_BuyMenu);
        if (m_bSlotMenu)
            CMenuSystem::SwitchOffMenu(m_SlotMenu);
        m_bMainMenu = m_bItemMenu = m_bGridMenu = m_bBuyMenu = m_bSlotMenu = false;
        m_Language = FrontEndMenuManager.m_PrefsLanguage;
    }

    if (!pPlayerPed->m_nPedFlags.bInVehicle || pPlayerPed->m_pMyVehicle == NULL)
        return true;
    // sa-mp's driver opcode hook: only the driver gets the shop, not a passenger
    if (pPlayerPed->m_pMyVehicle->pDriver != pPlayerPed)
        return true;
    m_pCar = pPlayerPed->m_pMyVehicle;

    // sa-mp's 09d3: only the driver shops
    if (m_pCar->pDriver != pPlayerPed)
        return false;

    if (m_Stage == 0)
    {
        DetectGarage(1, pPlayerPed);
        DetectGarage(2, pPlayerPed);
        DetectGarage(3, pPlayerPed);
    }

    if (m_Stage == 1)
        SetUpCameras();

    if (m_Stage == 2)
    {
        if (m_Step == 0)
        {
            m_NumItemsInShop = CShopping::GetNumItemsInShop();
            m_Colour1 = m_pCar->m_colour1;
            m_Colour2 = m_pCar->m_colour2;
            m_Paintjob = m_pCar->GetRemapIndex();
            m_CarModel = m_pCar->GetModelIndex();
            // reset_vehicle_hydraulics
            if ((m_pCar->hFlagsLocal & HF_HYDRAULICS_INSTALLED) && m_pCar->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                ((CAutomobile*)m_pCar)->m_nSuspensionHydraulics = 0;
            CShopping::StoreVehicleMods();
            m_Step = 1;
        }
        if (m_Step == 1 && CTimer::GetTimeInMilliseconds() - m_TimerStart > 2000)
        {
            DoFade(1000, 1);
            m_Step = 2;
        }
        if (m_Step == 2 && !TheCamera.GetFading())
        {
            CRadar::ms_bPlayerIsOffTheMap = true;
            m_Step = 0;
            m_Stage = 3;
        }
    }

    // the main menu
    if (m_Stage == 3)
    {
        if (m_Step == 0)
        {
            if (!m_bMainMenu)
            {
                BuildMainMenu();
                CreateMainMenu();
            }
            if (IsButtonPressed(CARMOD_BUTTON_CROSS))
            {
                DeleteMenusOnFoot();
                m_bSlot1 = false;
                m_SelMain = GetMenuItemSelected(m_MainMenu);
                const int32 Type = m_MenuTypes[m_SelMain];
                if (Type != TYPE_COLOUR)
                {
                    if (Type != TYPE_PAINTJOB)
                        m_CurrentMod = GetCurrentCarMod(m_pCar, Type);
                    else
                        m_Paintjob = m_pCar->GetRemapIndex();
                    BuildItemList();
                }
                else
                {
                    m_PreviewCam[0] = m_Cams[0][0];
                    m_PreviewCam[1] = m_Cams[0][1];
                    // the script writes this price at its stale item count
                    if (m_NumItems >= 0 && m_NumItems < NUM_MENU_ITEMS)
                        m_Prices[m_NumItems] = CARMOD_COLOUR_PRICE;
                    m_CarModel = m_pCar->GetModelIndex();
                    FindNumColourSlots();
                }
                m_Step = 5;
            }
            if (IsButtonPressed(CARMOD_BUTTON_TRIANGLE))
            {
                DeleteMenusOnFoot();
                m_Step = 1;
            }
        }

        // leaving
        if (m_Step == 1 && !IsButtonPressed(CARMOD_BUTTON_TRIANGLE))
        {
            DeleteMenusOnFoot();
            DeleteMenu(m_MainMenu, m_bMainMenu);
            TheCamera.SetFadeColour(0, 0, 0);
            DoFade(1000, 0);
            m_Step = 2;
        }
        if (m_Step == 2 && !TheCamera.GetFading())
        {
            CommitEvent(CARMOD_EVENT_SHOP, m_pCar, 0, 0);
            SetAreaVisible(pPlayerPed, m_pCar, AREA_MAIN_MAP);
            CTimeCycle::StopExtraColour(false);
            CShopping::RestoreVehicleMods();
            LoadSceneAt(m_ExitPos);
            SetCarCoordinates(m_pCar, m_ExitPos);
            if (m_Garage == 1)
                SetCarHeading(m_pCar, 0.0f);
            if (m_Garage == 2)
                SetCarHeading(m_pCar, 180.0f);
            if (m_Garage == 3)
                SetCarHeading(m_pCar, 90.0f);
            if (m_Garage >= 1 && m_Garage <= 3)
                TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
            CWorld::ManageAllObjectsAndDummies();
            TheCamera.RestoreWithJumpCut();
            CShopping::RemoveLoadedShop();
            TheCamera.SetFadeColour(0, 0, 0);
            DoFade(1000, 1);
            m_Step = 3;
        }
        if (m_Step == 3 && !TheCamera.GetFading())
        {
            SetPlayerControl(true);
            m_pCar->SetCarDoorLocks((eCarLockState)m_DoorLockState);
            CHud::bScriptDontDisplayRadar = FALSE;
            CRadar::ms_bPlayerIsOffTheMap = false;
            m_Step = 4;
        }
        if (m_Step == 4 && !LocateCharInCar(pPlayerPed, m_ExitPos.x, m_ExitPos.y, m_ExitPos.z, 4.0f, 4.0f, 4.0f, false, 0))
        {
            m_bRefusalShown = false;
            CleanUp();
            return false;
        }

        // on to the item menu
        if (m_Step == 5 && !IsButtonPressed(CARMOD_BUTTON_CROSS))
        {
            DeleteMenusOnFoot();
            DeleteMenu(m_MainMenu, m_bMainMenu);
            SetCamera(m_PreviewCam);
            m_Stage = 4;
            m_Step = 0;
        }
    }

    // the item menu, or the colour slots
    if (m_Stage == 4)
    {
        if (IsCarDead(m_pCar))
        {
            CleanUp();
            return false;
        }
        const int32 Type = m_MenuTypes[m_SelMain];
        if (Type == TYPE_COLOUR)
            CreateColourSlotMenu();
        else
            CreateItemMenu();

        if (m_Step == 0)
        {
            if (IsButtonPressed(CARMOD_BUTTON_TRIANGLE))
            {
                DeleteMenusOnFoot();
                m_bNoMoneyShown = m_bAlreadyOwnedShown = m_bSameColourShown = false;
                m_Step = 1;
            }
            if (IsButtonPressed(CARMOD_BUTTON_CROSS))
            {
                DeleteMenusOnFoot();
                if (Type == TYPE_COLOUR)
                {
                    m_SelSlot = GetMenuItemSelected(m_SlotMenu);
                    if (m_SelSlot == 0)
                        m_bSlot1 = true;
                }
                else
                {
                    m_SelItem = GetMenuItemSelected(m_ItemMenu);
                    if (Type != TYPE_PAINTJOB)
                    {
                        m_ModModel = m_ItemModels[m_SelItem];
                        CStreaming::RequestVehicleUpgrade(m_ModModel, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
                    }
                }
                m_bNoMoneyShown = m_bAlreadyOwnedShown = m_bSameColourShown = false;
                m_Step = 0;
                m_Stage = 5;
            }
        }
        // back to the main menu
        if (m_Stage == 4 && m_Step == 1 && !IsButtonPressed(CARMOD_BUTTON_TRIANGLE))
        {
            DeleteMenusOnFoot();
            DeleteMenu(m_ItemMenu, m_bItemMenu);
            DeleteMenu(m_GridMenu, m_bGridMenu);
            DeleteMenu(m_SlotMenu, m_bSlotMenu);
            if (!m_bMainMenu)
            {
                BuildMainMenu();
                CreateMainMenu();
            }
            SetCamera(m_Cams[0]);
            m_bRefusalShown = false;
            m_Step = 0;
            m_Stage = 3;
        }
    }

    // the preview and the buy box
    if (m_Stage == 5)
    {
        if (IsCarDead(m_pCar))
        {
            CleanUp();
            return false;
        }
        const int32 Type = m_MenuTypes[m_SelMain];

        if (m_Step == 0 && !IsButtonPressed(CARMOD_BUTTON_CROSS))
        {
            DeleteMenusOnFoot();
            if (Type == TYPE_COLOUR || Type == TYPE_PAINTJOB || CStreaming::HasVehicleUpgradeLoaded(m_ModModel))
                m_Step = 1;
            if (m_Step == 1)
                DeleteMenu(m_ItemMenu, m_bItemMenu);
        }

        if (m_Step == 1)
        {
            if (Type == TYPE_COLOUR)
            {
                DeleteMenu(m_SlotMenu, m_bSlotMenu);
                CreateColourGrid();
            }
            else
            {
                if (Type == TYPE_PAINTJOB)
                {
                    m_NewPaintjob = m_SelItem;
                    m_PaintjobNumber = m_SelItem + 1;
                    m_pCar->SetRemap(m_NewPaintjob);
                    CommitEvent(CARMOD_EVENT_PAINTJOB, m_pCar, m_NewPaintjob, 0);
                }
                else
                {
                    // the preview: restore_car_mod_state takes it off again
                    m_pCar->AddVehicleUpgrade(m_ModModel);
                    MarkVehicleModAsNoLongerNeeded(m_ModModel);
                }
                CreateBuyMenu();
            }
            m_Step = 2;
        }

        if (m_Step == 2)
        {
            if (Type == TYPE_COLOUR)
            {
                m_SelColour = GetMenuItemSelected(m_GridMenu);
                const uint8 Colour = CMenuSystem::GetCarColourFromGrid(m_GridMenu, m_SelColour);
                if (m_bSlot1)
                {
                    m_pCar->m_colour1 = Colour;
                    // these two have one colour for both
                    if (m_CarModel == 542 || m_CarModel == 549)
                        m_pCar->m_colour2 = Colour;
                }
                else
                    m_pCar->m_colour2 = Colour;
                CreateColourGrid();
            }
            else if (!m_bBuyMenu)
                CreateBuyMenu();

            if (IsButtonPressed(CARMOD_BUTTON_TRIANGLE))
            {
                DeleteMenusOnFoot();
                m_Step = 3;
            }
            if (IsButtonPressed(CARMOD_BUTTON_CROSS))
            {
                DeleteMenusOnFoot();
                ClearThisPrint("CLTHNO2");
                ClearThisPrint("COLORNO");
                ClearThisPrint("SHOPNO");
                m_bAlreadyOwnedShown = m_bSameColourShown = m_bNoMoneyShown = false;
                m_Step = 4;
            }
        }

        // back out of the preview
        if (m_Step == 3 && !IsButtonPressed(CARMOD_BUTTON_TRIANGLE))
        {
            DeleteMenusOnFoot();
            if (Type == TYPE_COLOUR)
            {
                m_pCar->m_colour1 = m_Colour1;
                m_pCar->m_colour2 = m_Colour2;
                if (m_Paintjob > -1)
                {
                    m_pCar->SetRemap(m_Paintjob);
                    CommitEvent(CARMOD_EVENT_PAINTJOB, m_pCar, m_Paintjob, 0);
                }
            }
            else
            {
                if (Type == TYPE_PAINTJOB)
                {
                    if (m_Paintjob < 0)
                    {
                        m_pCar->SetRemap(-1);
                        m_pCar->m_colour1 = m_Colour1;
                        m_pCar->m_colour2 = m_Colour2;
                        CommitEvent(CARMOD_EVENT_PAINTJOB, m_pCar, -1, 0);
                    }
                    else
                    {
                        m_pCar->SetRemap(m_Paintjob);
                        CommitEvent(CARMOD_EVENT_PAINTJOB, m_pCar, m_Paintjob, 0);
                    }
                }
                else
                    CShopping::RestoreVehicleMods();
                DeleteMenu(m_BuyMenu, m_bBuyMenu);
            }
            DeleteMenu(m_GridMenu, m_bGridMenu);
            DeleteMenu(m_SlotMenu, m_bSlotMenu);
            if (Type == TYPE_COLOUR)
                CreateColourSlotMenu();
            else if (!m_bItemMenu)
            {
                BuildItemList();
                CreateItemMenu();
            }
            m_bSlot1 = false;
            m_Step = 0;
            m_Stage = 4;
        }

        if (m_Step == 4 && !IsButtonPressed(CARMOD_BUTTON_CROSS))
        {
            DeleteMenusOnFoot();
            Buy();
        }
    }

    return true;
}
