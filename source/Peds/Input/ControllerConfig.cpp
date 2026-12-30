#include "ControllerConfig.h"

#include "../../App/App.h"
#include "../../App/Input/Binds.h"
#include "../../App/Skeleton.h"
#include "../../Core/Console.h"
#include "../../Core/FileMgr.h"
#include "../../FrontEnd/Frontend.h"
#include "../../FrontEnd/Messages.h"
#include "../../FrontEnd/Text.h"
#include "../../Renderer/Font.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../../World/Camera/Camera.h"
#include "../Player.h"
#include "../PlayerPed.h"
#include "Pad.h"

#include <tracy/Tracy.hpp>

#include <algorithm>
#include <iterator>
#include <stdio.h>
#include <string.h>
#include <vector>

CControllerConfigManager ControlsManager;

// where an action works, two actions that share a place can't share a key in the menu
enum eActionPlace
{
    PLACE_FOOT = 1 << 0,
    PLACE_AIMING = 1 << 1,            // the first person cameras
    PLACE_CAR = 1 << 2,
};

struct ControllerAction
{
    int32 action;
    const char* pName;            // in "~k~~PED_DUCK~"
    // without the '+', NULL for an action the pc never had
    const char* pCommand;
    const char* pDescription;
    int32 places;
};

static const ControllerAction s_aActions[] = {
    {GO_FORWARD, "GO_FORWARD", "forward", "walk forward", PLACE_FOOT | PLACE_AIMING},
    {GO_BACK, "GO_BACK", "back", "walk back", PLACE_FOOT | PLACE_AIMING},
    {GO_LEFT, "GO_LEFT", "left", "walk left", PLACE_FOOT | PLACE_AIMING},
    {GO_RIGHT, "GO_RIGHT", "right", "walk right", PLACE_FOOT | PLACE_AIMING},
    {PED_SPRINT, "PED_SPRINT", "sprint", "sprint", PLACE_FOOT},
    {PED_JUMPING, "PED_JUMPING", "jump", "jump, climb", PLACE_FOOT},
    {PED_DUCK, "PED_DUCK", "duck", "crouch", PLACE_FOOT | PLACE_AIMING},
    {PED_WALK, "SNEAK_ABOUT", "walk", "walk slowly", PLACE_FOOT | PLACE_AIMING},
    {PED_FIREWEAPON, "PED_FIREWEAPON", "attack", "fire, punch", PLACE_FOOT | PLACE_AIMING},
    {PED_FIREWEAPON_ALT, "PED_FIREWEAPON_ALT", "attack2", "secondary fire", PLACE_FOOT | PLACE_AIMING},
    {PED_LOCK_TARGET, "PED_LOCK_TARGET", "aim", "aim the weapon", PLACE_FOOT | PLACE_AIMING},
    {PED_CYCLE_WEAPON_RIGHT, "PED_CYCLE_WEAPON_RIGHT", "next_weapon", "next weapon", PLACE_FOOT},
    {PED_CYCLE_WEAPON_LEFT, "PED_CYCLE_WEAPON_LEFT", "prev_weapon", "previous weapon", PLACE_FOOT},
    {PED_SNIPER_ZOOM_IN, "PED_SNIPER_ZOOM_IN", "zoom_in", "zoom in with a scope or the camera", PLACE_AIMING},
    {PED_SNIPER_ZOOM_OUT, "PED_SNIPER_ZOOM_OUT", "zoom_out", "zoom out with a scope or the camera", PLACE_AIMING},
    {VEHICLE_ENTER_EXIT, "VEHICLE_ENTER_EXIT", "use", "get in or out of a car, sa-mp's enter key", PLACE_FOOT | PLACE_CAR},
    {PED_ANSWER_PHONE, "PED_ANSWER_PHONE", "action", "sa-mp's action key on foot", PLACE_FOOT},
    {CONVERSATION_YES, "CONVERSATION_YES", "yes", "yes, sa-mp's yes key", PLACE_FOOT | PLACE_AIMING},
    {CONVERSATION_NO, "CONVERSATION_NO", "no", "no, sa-mp's no key", PLACE_FOOT | PLACE_AIMING},
    {GROUP_CONTROL_FWD, "GROUP_CONTROL_FWD", "group_forward", "the group moves forward", PLACE_FOOT | PLACE_AIMING},
    {GROUP_CONTROL_BWD, "GROUP_CONTROL_BWD", "group_back", "the group moves back, sa-mp's ctrl back key", PLACE_FOOT | PLACE_AIMING},
    {CAMERA_CHANGE_VIEW_ALL_SITUATIONS, "CAMERA_CHANGE_VIEW_ALL_SITUATIONS", "camera", "change the camera's view", PLACE_FOOT | PLACE_AIMING | PLACE_CAR},
    {PED_LOOKBEHIND, "PED_LOOKBEHIND", "look_behind", "look behind on foot", PLACE_FOOT},
    {PED_1RST_PERSON_LOOK_LEFT, "PED_1RST_PERSON_LOOK_LEFT", "look_left", "turn the camera left", PLACE_FOOT | PLACE_AIMING},
    {PED_1RST_PERSON_LOOK_RIGHT, "PED_1RST_PERSON_LOOK_RIGHT", "look_right", "turn the camera right", PLACE_FOOT | PLACE_AIMING},
    {PED_1RST_PERSON_LOOK_UP, "PED_1RST_PERSON_LOOK_UP", "look_up", "turn the camera up, with the joypad controls", PLACE_FOOT | PLACE_AIMING},
    {PED_1RST_PERSON_LOOK_DOWN, "PED_1RST_PERSON_LOOK_DOWN", "look_down", "turn the camera down, with the joypad controls", PLACE_FOOT | PLACE_AIMING},
    {PED_CENTER_CAMERA_BEHIND_PLAYER, "PED_CENTER_CAMERA_BEHIND_PLAYER", "center_camera", "the camera goes behind the player, with the joypad controls", PLACE_FOOT},
    {VEHICLE_ACCELERATE, "VEHICLE_ACCELERATE", "accelerate", "accelerate", PLACE_CAR},
    {VEHICLE_BRAKE, "VEHICLE_BRAKE", "brake", "brake, reverse", PLACE_CAR},
    {VEHICLE_STEER_LEFT, "VEHICLE_STEERLEFT", "steer_left", "steer left", PLACE_CAR},
    {VEHICLE_STEER_RIGHT, "VEHICLE_STEERRIGHT", "steer_right", "steer right", PLACE_CAR},
    {VEHICLE_STEER_UP, "VEHICLE_STEERUP", "steer_up", "lean forward, a plane's nose down", PLACE_CAR},
    {VEHICLE_STEER_DOWN, "VEHICLE_STEERDOWN", "steer_down", "lean back, a plane's nose up", PLACE_CAR},
    {VEHICLE_HANDBRAKE, "VEHICLE_HANDBRAKE", "handbrake", "handbrake", PLACE_CAR},
    {VEHICLE_HORN, "VEHICLE_HORN", "horn", "horn, siren", PLACE_CAR},
    {TOGGLE_SUBMISSIONS, "TOGGLE_SUBMISSIONS", "submission", "vehicle missions, sa-mp's submission key", PLACE_CAR},
    {VEHICLE_FIREWEAPON, "VEHICLE_FIREWEAPON", "vehicle_attack", "fire from a vehicle", PLACE_CAR},
    {VEHICLE_FIREWEAPON_ALT, "VEHICLE_FIREWEAPON_ALT", "vehicle_attack2", "secondary fire from a vehicle", PLACE_CAR},
    {VEHICLE_LOOKLEFT, "VEHICLE_LOOKLEFT", "vehicle_look_left", "look left in a vehicle", PLACE_CAR},
    {VEHICLE_LOOKRIGHT, "VEHICLE_LOOKRIGHT", "vehicle_look_right", "look right in a vehicle", PLACE_CAR},
    {VEHICLE_LOOKBEHIND, "VEHICLE_LOOKBEHIND", "vehicle_look_behind", "look behind in a vehicle", PLACE_CAR},
    {VEHICLE_MOUSELOOK, "VEHICLE_MOUSELOOK", "mouse_look", "look around with the mouse where it steers", PLACE_CAR},
    {VEHICLE_TURRETLEFT, "VEHICLE_TURRETLEFT", "turret_left", "turn a turret left", PLACE_CAR},
    {VEHICLE_TURRETRIGHT, "VEHICLE_TURRETRIGHT", "turret_right", "turn a turret right", PLACE_CAR},
    {VEHICLE_TURRETUP, "VEHICLE_TURRETUP", "turret_up", "turn a turret up, tilt a jump jet's nozzles", PLACE_CAR},
    {VEHICLE_TURRETDOWN, "VEHICLE_TURRETDOWN", "turret_down", "turn a turret down, tilt a jump jet's nozzles", PLACE_CAR},
    {VEHICLE_RADIO_STATION_UP, "VEHICLE_RADIO_STATION_UP", "radio_next", "next radio station", PLACE_CAR},
    {VEHICLE_RADIO_STATION_DOWN, "VEHICLE_RADIO_STATION_DOWN", "radio_prev", "previous radio station", PLACE_CAR},
    {VEHICLE_RADIO_TRACK_SKIP, NULL, "radio_skip", "next track of the user track player", PLACE_CAR},
    // only names, with no key to show
    {PED_CYCLE_TARGET_LEFT, "PED_CYCLE_TARGET_LEFT"},
    {PED_CYCLE_TARGET_RIGHT, "PED_CYCLE_TARGET_RIGHT"},
    {NETWORK_TALK, "NETWORK_TALK"},
    {TOGGLE_DPAD, "TOGGLE_DPAD"},
    {SWITCH_DEBUG_CAM_ON, "SWITCH_DEBUG_CAM_ON"},
    {TAKE_SCREEN_SHOT, "TAKE_SCREEN_SHOT"},
    {SHOW_MOUSE_POINTER_TOGGLE, "SHOW_MOUSE_POINTER_TOGGLE"},
};

static const ControllerAction* FindAction(int32 action)
{
    for (const ControllerAction& entry : s_aActions)
    {
        if (entry.action == action)
            return &entry;
    }
    return NULL;
}

static std::string GetCommand(const ControllerAction& action)
{
    return std::string("+") + action.pCommand;
}

static eControllerType GetKeyType(int32 key)
{
    return CBinds::IsJoy(key) ? JOY_STICK : CBinds::IsMouse(key) ? MOUSE : KEYBOARD;
}

struct HeldAction
{
    // the keys that hold it, BIND_KEY_NONE for a typed command
    std::vector<int32> aKeys;
    // pressed since the pad's last fill, so a press that's over already still counts for a frame
    bool abPressed[NUM_CONTROLLER_TYPES];
};

static HeldAction s_aHeld[NUM_OF_CONTROLLER_ACTIONS];

static void HoldAction(const char* pName, bool bDown)
{
    const ControllerAction* action =
        std::find_if(std::begin(s_aActions), std::end(s_aActions), [pName](const ControllerAction& entry) { return entry.pCommand && strcmp(entry.pCommand, pName) == 0; });
    HeldAction& held = s_aHeld[action->action];
    int32 key = CBinds::GetCurrentKey();

    // a key that goes up lets go of what it held itself, a '-' command of its own of everything
    if (!bDown && !CBinds::IsReleasing())
        held.aKeys.clear();
    else
        held.aKeys.erase(std::remove(held.aKeys.begin(), held.aKeys.end(), key), held.aKeys.end());
    if (bDown)
    {
        held.aKeys.push_back(key);
        held.abPressed[GetKeyType(key)] = true;
    }
}

void CControllerConfigManager::Init()
{
    for (const ControllerAction& action : s_aActions)
    {
        if (action.pCommand)
            CConsole::AddHoldCommand(action.pCommand, action.pDescription, HoldAction);
    }
}

// both at once make neither
static int16 GetStick(bool bMinus, bool bPlus)
{
    return bMinus == bPlus ? 0 : bPlus ? PAD_STICK_MAX : -PAD_STICK_MAX;
}

static bool IsDriving()
{
    CPlayerPed* pPlayerPed = FindPlayerVehicle() ? FindPlayerPed() : NULL;
    return pPlayerPed && pPlayerPed->GetPedState() == PED_DRIVING && CPad::GetPad(0)->DisablePlayerControls == 0;
}

static bool IsInFirstPersonMode()
{
    switch (TheCamera.Cams[TheCamera.ActiveCam].Mode)
    {
        case CCam::MODE_1STPERSON:
        case CCam::MODE_SNIPER:
        case CCam::MODE_ROCKETLAUNCHER:
        case CCam::MODE_ROCKETLAUNCHER_HS:
        case CCam::MODE_M16_1STPERSON:
        case CCam::MODE_CAMERA:
            return true;
    }
    return false;
}

static void FillState(const bool (&abDown)[NUM_OF_CONTROLLER_ACTIONS], CControllerState& state)
{
    auto press = [&abDown](int32 action, int16& button) {
        if (abDown[action])
            button = PAD_BUTTON_DOWN;
    };
    // the second one wins
    auto stick = [&abDown](int32 minus, int32 plus, int16& axis) {
        if (abDown[plus])
            axis = PAD_STICK_MAX;
        else if (abDown[minus])
            axis = -PAD_STICK_MAX;
    };
    const bool bJoypadControls = FrontEndMenuManager.m_ControlMethod == CONTROL_METHOD_JOYPAD;

    if (IsDriving())
    {
        press(VEHICLE_ENTER_EXIT, state.ButtonTriangle);
        press(VEHICLE_FIREWEAPON, state.ButtonCircle);
        press(VEHICLE_FIREWEAPON_ALT, state.LeftShoulder1);
        press(VEHICLE_LOOKBEHIND, state.LeftShoulder2);
        press(VEHICLE_LOOKBEHIND, state.RightShoulder2);
        press(VEHICLE_LOOKLEFT, state.LeftShoulder2);
        press(VEHICLE_LOOKRIGHT, state.RightShoulder2);
        press(VEHICLE_MOUSELOOK, state.m_bVehicleMouseLook);
        press(VEHICLE_HORN, state.ShockButtonL);
        press(VEHICLE_HANDBRAKE, state.RightShoulder1);
        press(VEHICLE_ACCELERATE, state.ButtonCross);
        press(VEHICLE_BRAKE, state.ButtonSquare);
        stick(VEHICLE_STEER_UP, VEHICLE_STEER_DOWN, state.LeftStickY);
        stick(VEHICLE_STEER_LEFT, VEHICLE_STEER_RIGHT, state.LeftStickX);
        press(VEHICLE_RADIO_STATION_UP, state.DPadUp);
        press(VEHICLE_RADIO_STATION_DOWN, state.DPadDown);
        press(VEHICLE_RADIO_TRACK_SKIP, state.m_bRadioTrackSkip);
        press(TOGGLE_SUBMISSIONS, state.ShockButtonR);
        if (abDown[VEHICLE_TURRETLEFT] || abDown[VEHICLE_TURRETRIGHT])
            state.RightStickX = GetStick(abDown[VEHICLE_TURRETLEFT], abDown[VEHICLE_TURRETRIGHT]);
        if (abDown[VEHICLE_TURRETUP] || abDown[VEHICLE_TURRETDOWN])
            state.RightStickY = GetStick(abDown[VEHICLE_TURRETDOWN], abDown[VEHICLE_TURRETUP]);
    }
    else
    {
        press(PED_FIREWEAPON, state.ButtonCircle);
        press(PED_FIREWEAPON_ALT, state.LeftShoulder1);
        press(PED_LOCK_TARGET, state.RightShoulder1);
        stick(GO_FORWARD, GO_BACK, state.LeftStickY);
        stick(GO_LEFT, GO_RIGHT, state.LeftStickX);
        press(PED_WALK, state.m_bPedWalk);
        press(PED_DUCK, state.ShockButtonL);
        if (abDown[GROUP_CONTROL_FWD] != abDown[GROUP_CONTROL_BWD])
        {
            press(GROUP_CONTROL_FWD, state.DPadUp);
            press(GROUP_CONTROL_BWD, state.DPadDown);
        }
        if (abDown[PED_1RST_PERSON_LOOK_LEFT] || abDown[PED_1RST_PERSON_LOOK_RIGHT])
            state.RightStickX = GetStick(abDown[PED_1RST_PERSON_LOOK_LEFT], abDown[PED_1RST_PERSON_LOOK_RIGHT]);
        if (bJoypadControls && (abDown[PED_1RST_PERSON_LOOK_UP] || abDown[PED_1RST_PERSON_LOOK_DOWN]))
            state.RightStickY = GetStick(abDown[PED_1RST_PERSON_LOOK_DOWN], abDown[PED_1RST_PERSON_LOOK_UP]);

        if (IsInFirstPersonMode())
        {
            press(PED_SNIPER_ZOOM_IN, state.ButtonSquare);
            press(PED_SNIPER_ZOOM_OUT, state.ButtonCross);
        }
        else
        {
            press(VEHICLE_ENTER_EXIT, state.ButtonTriangle);
            press(PED_LOOKBEHIND, state.ShockButtonR);
            press(PED_JUMPING, state.ButtonSquare);
            press(PED_ANSWER_PHONE, state.LeftShoulder1);
            press(PED_CYCLE_WEAPON_LEFT, state.LeftShoulder2);
            press(PED_CYCLE_WEAPON_RIGHT, state.RightShoulder2);
            press(PED_SPRINT, state.ButtonCross);
            if (bJoypadControls)
                press(PED_CENTER_CAMERA_BEHIND_PLAYER, state.LeftShoulder1);
        }
    }

    press(CAMERA_CHANGE_VIEW_ALL_SITUATIONS, state.Select);
    if (abDown[CONVERSATION_NO] != abDown[CONVERSATION_YES])
    {
        press(CONVERSATION_NO, state.DPadLeft);
        press(CONVERSATION_YES, state.DPadRight);
    }
}

void CControllerConfigManager::AffectPad(bool bKeyboard)
{
    ZoneScopedN("CControllerConfigManager::AffectPad");

    if (bKeyboard)
    {
        RsKeyCodes key;
        gtaTranslateShiftKey(&key, 0);
    }

    bool abDown[NUM_CONTROLLER_TYPES][NUM_OF_CONTROLLER_ACTIONS] = {};
    bool abAny[NUM_CONTROLLER_TYPES] = {};
    for (int32 action = 0; action < NUM_OF_CONTROLLER_ACTIONS; action++)
    {
        HeldAction& held = s_aHeld[action];
        for (int32 type = 0; type < NUM_CONTROLLER_TYPES; type++)
        {
            abDown[type][action] = held.abPressed[type];
            held.abPressed[type] = false;
        }
        for (int32 key : held.aKeys)
            abDown[GetKeyType(key)][action] = true;
        for (int32 type = 0; type < NUM_CONTROLLER_TYPES; type++)
            abAny[type] |= abDown[type][action];
    }
    if (CPad::GetMapPadOneToPadTwo() || FrontEndMenuManager.IsMenuActive())
        return;

    CPad* pPad = CPad::GetPad(0);
    if (bKeyboard && abAny[KEYBOARD])
        FillState(abDown[KEYBOARD], pPad->PCTempKeyState);
    if (abAny[MOUSE])
        FillState(abDown[MOUSE], pPad->PCTempMouseState);
    if (abAny[JOY_STICK])
        FillState(abDown[JOY_STICK], pPad->PCTempJoyState);
}

// the menu's own buttons, whatever they're bound to
void CControllerConfigManager::AffectPadFromJoyInMenus(int32 padNumber)
{
    static int16 CControllerState::* const aButtons[] = {
        &CControllerState::ButtonCircle,  &CControllerState::ButtonCross,    &CControllerState::ButtonSquare,  &CControllerState::ButtonTriangle,
        &CControllerState::LeftShoulder2, &CControllerState::RightShoulder2, &CControllerState::LeftShoulder1, &CControllerState::RightShoulder1,
        &CControllerState::Select,        &CControllerState::ShockButtonL,   &CControllerState::ShockButtonR,  &CControllerState::Start,
        &CControllerState::DPadUp,        &CControllerState::DPadRight,      &CControllerState::DPadDown,      &CControllerState::DPadLeft,
    };

    CControllerState& state = CPad::GetPad(padNumber)->PCTempJoyState;
    for (int32 button = JOYBUTTON_ONE; button <= JOYBUTTON_SIXTEEN; button++)
    {
        // start opens the menu, only the second pad has it
        if ((m_NewJoyState.rgbButtons[button - 1] & PAD_DI_BUTTON_DOWN) && (button != JOYBUTTON_TWELVE || padNumber == 1))
            state.*aButtons[button - 1] = PAD_BUTTON_DOWN;
    }
}

eJOY_BUTTONS CControllerConfigManager::GetJoyButtonJustDown()
{
    for (int32 button = JOYBUTTON_ONE; button <= JOYBUTTON_SIXTEEN; button++)
    {
        if ((m_NewJoyState.rgbButtons[button - 1] & PAD_DI_BUTTON_DOWN) && !(m_OldJoyState.rgbButtons[button - 1] & PAD_DI_BUTTON_DOWN))
            return (eJOY_BUTTONS)button;
    }
    return NO_JOYBUTTONS;
}

// each action's keys, the keyboard's, the mouse's and the joypad's in turn
static const std::vector<int32>& GetKeys(int32 action)
{
    static std::vector<int32> s_aKeys[NUM_OF_CONTROLLER_ACTIONS];
    static uint32 s_version;

    if (s_version != CBinds::GetVersion())
    {
        s_version = CBinds::GetVersion();
        for (const ControllerAction& entry : s_aActions)
        {
            if (entry.pCommand)
                s_aKeys[entry.action] = CBinds::GetKeysOf(GetCommand(entry).c_str());
        }
        for (std::vector<int32>& keys : s_aKeys)
            std::stable_sort(keys.begin(), keys.end(), [](int32 a, int32 b) { return GetKeyType(a) < GetKeyType(b); });
    }
    return s_aKeys[action];
}

bool CControllerConfigManager::IsBoundTo(int32 action, int32 key)
{
    const std::vector<int32>& keys = GetKeys(action);
    return std::find(keys.begin(), keys.end(), key) != keys.end();
}

void CControllerConfigManager::ClearSettings(int32 action)
{
    const ControllerAction* entry = FindAction(action);
    if (!entry || !entry->pCommand)
        return;
    // a copy, the keys change on the way
    const std::vector<int32> keys = GetKeys(action);
    for (int32 key : keys)
        CBinds::RemoveCommand(key, GetCommand(*entry).c_str());
}

// the camera's, that only the joypad's controls use
static bool IsJoypadAction(int32 action)
{
    return action == PED_1RST_PERSON_LOOK_LEFT || action == PED_1RST_PERSON_LOOK_RIGHT || action == PED_1RST_PERSON_LOOK_UP || action == PED_1RST_PERSON_LOOK_DOWN ||
           action == PED_CENTER_CAMERA_BEHIND_PLAYER;
}

void CControllerConfigManager::AddSetting(int32 action, int32 key)
{
    const ControllerAction* entry = FindAction(action);
    if (!entry || !entry->pCommand)
        return;
    const bool bJoypadControls = FrontEndMenuManager.m_ControlMethod == CONTROL_METHOD_JOYPAD;

    for (const ControllerAction& other : s_aActions)
    {
        if (&other == entry || !other.pCommand || !(other.places & entry->places))
            continue;
        if (IsJoypadAction(other.action) && !bJoypadControls)
            continue;
        // the joypad has these two on one button
        if (bJoypadControls && ((action == PED_ANSWER_PHONE && other.action == PED_FIREWEAPON_ALT) || (action == PED_FIREWEAPON_ALT && other.action == PED_ANSWER_PHONE)))
            continue;
        CBinds::RemoveCommand(key, GetCommand(other).c_str());
    }

    if (!IsBoundTo(action, key))
    {
        // two of the keyboard, one of the others: another takes the last one's place
        std::vector<int32> same;
        for (int32 current : GetKeys(action))
        {
            if (GetKeyType(current) == GetKeyType(key))
                same.push_back(current);
        }
        for (size_t i = GetKeyType(key) == KEYBOARD ? 1 : 0; i < same.size(); i++)
            CBinds::RemoveCommand(same[i], GetCommand(*entry).c_str());
        CBinds::AddCommand(key, GetCommand(*entry).c_str());
    }
    CBinds::Save();
}

void CControllerConfigManager::ReinitControls()
{
    for (const ControllerAction& action : s_aActions)
        ClearSettings(action.action);
    CBinds::AddGameDefaults();
    CBinds::Save();
}

static const int32 NUM_SETTING_COLUMNS = 4;
static const int32 s_aColumnKeyBase[NUM_SETTING_COLUMNS] = {0, 0, BIND_KEY_MOUSE, BIND_KEY_JOY};

struct SavedSetting
{
    int32 action;
    int32 key;
    int32 order;            // its place in the menu's row
};
static_assert(NUM_OF_CONTROLLER_ACTIONS == 59 && sizeof(SavedSetting) == 12, "gta_sa.set");

bool CControllerConfigManager::LoadSettings(FILE* pFile)
{
    SavedSetting aColumns[NUM_SETTING_COLUMNS][NUM_OF_CONTROLLER_ACTIONS];

    if (CFileMgr::Read(pFile, (char*)aColumns, sizeof(aColumns)) != sizeof(aColumns))
        return false;
    for (const auto& column : aColumns)
    {
        for (int32 action = 0; action < NUM_OF_CONTROLLER_ACTIONS; action++)
        {
            if (column[action].action != action)
                return false;
        }
    }
    if (CBinds::HasSaved())
        return true;

    bool bJoy = false;
    for (int32 column = 0; column < NUM_SETTING_COLUMNS; column++)
    {
        for (const ControllerAction& action : s_aActions)
        {
            int32 button = aColumns[column][action.action].key;
            if (!action.pCommand || button <= 0 || button == rsNULL)
                continue;
            // a number that's no key's is left out there
            CBinds::AddCommand(s_aColumnKeyBase[column] + button, GetCommand(action).c_str());
            bJoy |= s_aColumnKeyBase[column] == BIND_KEY_JOY;
        }
    }
    // saved without a joypad
    if (!bJoy)
        CBinds::AddGameDefaults(true);
    return true;
}

static char* GetKeyText(int32 key)
{
    static const struct
    {
        int32 key;
        const char* pText;
        int32 number;
    } aTexts[] = {
        {'*', "FEC_AST"},
        {' ', "FEC_SPC"},
        {rsINS, "FEC_IRT"},
        {rsDEL, "FEC_DLL"},
        {rsHOME, "FEC_HME"},
        {rsEND, "FEC_END"},
        {rsPGUP, "FEC_PGU"},
        {rsPGDN, "FEC_PGD"},
        {rsUP, "FEC_UPA"},
        {rsDOWN, "FEC_DWA"},
        {rsLEFT, "FEC_LFA"},
        {rsRIGHT, "FEC_RFA"},
        {rsNUMPAD_FRW_SLASH, "FEC_FWS"},
        {rsNUMPAD_STAR, "FECSTAR"},
        {rsNUMPAD_PLUS_SIGN, "FEC_PLS"},
        {rsNUMPAD_MINUS, "FEC_MIN"},
        {rsNUMPAD_DOT, "FEC_DOT"},
        {rsNUMPAD_ZERO, "FEC_NMN", 0},
        {rsNUMPAD_ONE, "FEC_NMN", 1},
        {rsNUMPAD_TWO, "FEC_NMN", 2},
        {rsNUMPAD_THREE, "FEC_NMN", 3},
        {rsNUMPAD_FOUR, "FEC_NMN", 4},
        {rsNUMPAD_FIVE, "FEC_NMN", 5},
        {rsNUMPAD_SIX, "FEC_NMN", 6},
        {rsNUMPAD_SEVEN, "FEC_NMN", 7},
        {rsNUMPAD_EIGHT, "FEC_NMN", 8},
        {rsNUMPAD_NINE, "FEC_NMN", 9},
        {rsNUMPAD_ENTER, "FEC_ETR"},
        {rsNUMLOCK, "FEC_NLK"},
        {rsSCROLL_LOCK, "FEC_SLK"},
        {rsPAUSE_BREAK, "FEC_PSB"},
        {rsBACKSP, "FEC_BSP"},
        {rsTAB, "FEC_TAB"},
        {rsCAPSLK, "FEC_CLK"},
        {rsENTER, "FEC_RTN"},
        {rsLSHIFT, "FEC_LSF"},
        {rsRSHIFT, "FEC_RSF"},
        {rsLCTRL, "FEC_LCT"},
        {rsRCTRL, "FEC_RCT"},
        {rsLALT, "FEC_LAL"},
        {rsRALT, "FEC_RAL"},
        {rsLEFT_WINDOW_KEY, "FEC_LWD"},
        {rsRIGHT_WINDOW_KEY, "FEC_RWD"},
        {rsRIGHT_CLICK_MENU, "FEC_WRC"},
        {BIND_KEY_MOUSE + LEFT_MS_BUTTON, "FEC_MSL"},
        {BIND_KEY_MOUSE + MIDDLE_MS_BUTTON, "FEC_MSM"},
        {BIND_KEY_MOUSE + RIGHT_MS_BUTTON, "FEC_MSR"},
        {BIND_KEY_MOUSE + WHEEL_MS_UP, "FEC_MWF"},
        {BIND_KEY_MOUSE + WHEEL_MS_DOWN, "FEC_MWB"},
        {BIND_KEY_MOUSE + FIRST_MS_X_BUTTON, "FEC_MXO"},
        {BIND_KEY_MOUSE + SECOND_MS_X_BUTTON, "FEC_MXT"},
    };
    static char s_text[50];

    for (const auto& text : aTexts)
    {
        if (text.key != key)
            continue;
        if (strcmp(text.pText, "FEC_NMN") != 0)
            return TheText.Get(text.pText);
        CMessages::InsertNumberInString(TheText.Get(text.pText), text.number, -1, -1, -1, -1, -1, s_text);
        return s_text;
    }
    if (key >= rsF1 && key <= rsF12)
    {
        CMessages::InsertNumberInString(TheText.Get("FEC_FNC"), key - rsF1 + 1, -1, -1, -1, -1, -1, s_text);
        return s_text;
    }
    if (CBinds::IsJoy(key))
    {
        CMessages::InsertNumberInString(TheText.Get("FEC_JBO"), key - BIND_KEY_JOY, -1, -1, -1, -1, -1, s_text);
        return s_text;
    }

    char character = CFont::character_code((uint8)key);
    if (key == '^' && FrontEndMenuManager.m_PrefsKeyboardLanguage == LANGUAGE_GERMAN)
        character = '|';
    else if (key == 0xb2 && FrontEndMenuManager.m_PrefsKeyboardLanguage == LANGUAGE_FRENCH)
        character = '2';
    s_text[0] = character ? character : CFont::character_code('#');
    s_text[1] = 0;
    return s_text;
}

char* CControllerConfigManager::GetSettingText(int32 action, int32 index)
{
    for (int32 key : GetKeys(action))
    {
        // without a joypad its buttons are of no use there
        if (CBinds::IsJoy(key) && !AllValidWinJoys.JoyStickNum[0].bJoyAttachedToPort)
            continue;
        if (index-- == 0)
            return GetKeyText(key);
    }
    return NULL;
}

const char* CControllerConfigManager::GetActionName(int32 action)
{
    const ControllerAction* entry = FindAction(action);
    return entry ? entry->pName : NULL;
}

// a mouse's button first, or a joypad's with its controls, then the keyboard's
void CControllerConfigManager::GetGxtStringOfCommandKeys(int32 action, char* pString, uint16 maximumLength)
{
    static const eControllerType aMouseOrder[] = {MOUSE, KEYBOARD, JOY_STICK};
    static const eControllerType aJoypadOrder[] = {JOY_STICK, KEYBOARD, MOUSE};

    // no key bound to it (anyone's chat can name such an action)
    pString[0] = 0;
    for (eControllerType type : FrontEndMenuManager.m_ControlMethod == CONTROL_METHOD_JOYPAD ? aJoypadOrder : aMouseOrder)
    {
        for (int32 key : GetKeys(action))
        {
            if (GetKeyType(key) != type)
                continue;
            char* pText = GetKeyText(key);
            CMessages::GxtStringCopy(pString, pText, maximumLength - CMessages::GetGxtStringLength(pText));
            return;
        }
    }
}
