#pragma once

#include "../../App/App.h"
#include "../../Core/_types.h"

#include <stdint.h>

class CControllerState;

// the numbers are the original gta_sa.set's
enum e_ControllerAction
{
    PED_FIREWEAPON,
    PED_FIREWEAPON_ALT,
    PED_CYCLE_WEAPON_RIGHT,
    PED_CYCLE_WEAPON_LEFT,
    GO_FORWARD,
    GO_BACK,
    GO_LEFT,
    GO_RIGHT,
    PED_SNIPER_ZOOM_IN,
    PED_SNIPER_ZOOM_OUT,
    VEHICLE_ENTER_EXIT,
    CAMERA_CHANGE_VIEW_ALL_SITUATIONS,
    PED_JUMPING,
    PED_SPRINT,
    PED_LOOKBEHIND,
    PED_DUCK,
    PED_ANSWER_PHONE,
    PED_WALK,
    VEHICLE_FIREWEAPON,
    VEHICLE_FIREWEAPON_ALT,
    VEHICLE_STEER_LEFT,
    VEHICLE_STEER_RIGHT,
    VEHICLE_STEER_UP,
    VEHICLE_STEER_DOWN,
    VEHICLE_ACCELERATE,
    VEHICLE_BRAKE,
    VEHICLE_RADIO_STATION_UP,
    VEHICLE_RADIO_STATION_DOWN,
    VEHICLE_RADIO_TRACK_SKIP,
    VEHICLE_HORN,
    TOGGLE_SUBMISSIONS,
    VEHICLE_HANDBRAKE,
    PED_1RST_PERSON_LOOK_LEFT,
    PED_1RST_PERSON_LOOK_RIGHT,
    VEHICLE_LOOKLEFT,
    VEHICLE_LOOKRIGHT,
    VEHICLE_LOOKBEHIND,
    VEHICLE_MOUSELOOK,
    VEHICLE_TURRETLEFT,
    VEHICLE_TURRETRIGHT,
    VEHICLE_TURRETUP,
    VEHICLE_TURRETDOWN,
    PED_CYCLE_TARGET_LEFT,
    PED_CYCLE_TARGET_RIGHT,
    PED_CENTER_CAMERA_BEHIND_PLAYER,
    PED_LOCK_TARGET,
    NETWORK_TALK,
    CONVERSATION_YES,
    CONVERSATION_NO,
    GROUP_CONTROL_FWD,
    GROUP_CONTROL_BWD,
    PED_1RST_PERSON_LOOK_UP,
    PED_1RST_PERSON_LOOK_DOWN,
    NUM_OF_1STPERSON_ACTIONS,
    TOGGLE_DPAD,
    SWITCH_DEBUG_CAM_ON,
    TAKE_SCREEN_SHOT,
    SHOW_MOUSE_POINTER_TOGGLE,
    SWITCH_CAM_DEBUG_MENU,
    NUM_OF_CONTROLLER_ACTIONS,
};

enum eMouseButtons
{
    NO_BUTTON,
    LEFT_MS_BUTTON,
    MIDDLE_MS_BUTTON,
    RIGHT_MS_BUTTON,
    WHEEL_MS_UP,
    WHEEL_MS_DOWN,
    FIRST_MS_X_BUTTON,
    SECOND_MS_X_BUTTON,
};

enum eJOY_BUTTONS
{
    NO_JOYBUTTONS,
    JOYBUTTON_ONE,
    JOYBUTTON_TWO,
    JOYBUTTON_THREE,
    JOYBUTTON_FOUR,
    JOYBUTTON_FIVE,
    JOYBUTTON_SIX,
    JOYBUTTON_SEVEN,
    JOYBUTTON_EIGHT,
    JOYBUTTON_NINE,
    JOYBUTTON_TEN,
    JOYBUTTON_ELEVEN,
    JOYBUTTON_TWELVE,
    JOYBUTTON_THIRTEEN,
    JOYBUTTON_FOURTEEN,
    JOYBUTTON_FIFTHTEEN,
    JOYBUTTON_SIXTEEN,
};

// the kinds of keys, an action has its own few of each
enum eControllerType
{
    KEYBOARD,
    MOUSE,
    JOY_STICK,
    NUM_CONTROLLER_TYPES,
};

// the game's actions as '+' commands for the binds, and the pad they make
class CControllerConfigManager
{
public:
    bool m_bJoyJustInitialised = false;
    JoyState m_OldJoyState = {};
    JoyState m_NewJoyState = {};

    void Init();
    // the original's settings file has the keys after its version. They become binds while there are no saved ones, false
    // if they aren't there
    bool LoadSettings(FILE* pFile);
    void ReinitControls();            // the actions' keys as they were at first, what else the keys do stays

    void AffectPad(bool bKeyboard);
    void AffectPadFromJoyInMenus(int32 padNumber);

    const char* GetActionName(int32 action);            // the name in "~k~~PED_DUCK~", NULL for an action without one
    void GetGxtStringOfCommandKeys(int32 action, char* pString, uint16 maximumLength);
    char* GetSettingText(int32 action, int32 index);            // the action's keys in the menu's words, NULL past the last one
    bool IsBoundTo(int32 action, int32 key);
    void ClearSettings(int32 action);
    void AddSetting(int32 action, int32 key);            // the menu's: the other actions of the same place (on foot, in a car) lose the key

    eJOY_BUTTONS GetJoyButtonJustDown();
};

extern CControllerConfigManager ControlsManager;
