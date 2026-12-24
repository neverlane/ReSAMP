#pragma once

#include "../../App/App.h"
#include "../../Core/_types.h"

#include <stdint.h>

class CControllerState;
class CMouseControllerState;

enum eWhatThePedIsDoing
{
    NO_STATE_YET,
    PED_IS_DRIVING = 0,
    PED_IN_FIRSTPERSON,
    PED_IN_THIRDPERSON,
};

// the classic controls' actions, as the controller setup screen lists them
enum
{
    CONT_FIRE,
    CONT_FIRE_ALT,
    CONT_NEXT_WEP,
    CONT_PREV_WEP,
    CONT_FORWARD,
    CONT_BACKWARD,
    CONT_LEFT,
    CONT_RIGHT,
    CONT_UP,
    CONT_DOWN,
    CONT_CONVERSATION_YES,
    CONT_CONVERSATION_NO,
    CONT_GROUP_CONTROL_FWD,
    CONT_GROUP_CONTROL_BWD,
    CONT_ZOOM_IN,
    CONT_ZOOM_OUT,
    CONT_VEHICLE_ENTER_EXIT,
    CONT_CHANGE_RADIO_STATION_UP,
    CONT_CHANGE_RADIO_STATION_DN,
    CONT_RADIO_TRACK_SKIP,
    CONT_HORN,
    CONT_SUBMISSIONS,
    CONT_CAMERA,
    CONT_JUMPING,
    CONT_SPRINT,
    CONT_HANDBRAKE,
    CONT_TARGET,
    CONT_DUCK,
    CONT_ANSWER_PHONE,
    CONT_WALK,
    CONT_TURRETLEFT,
    CONT_TURRETRIGHT,
    CONT_TURRETUP,
    CONT_TURRETDOWN,
    CONT_LOOKBEHIND,
    CONT_MOUSELOOK,
    CONT_LOOKLEFT,
    CONT_LOOKRIGHT,
    CONT_1RST_PERSON_LOOK_UP,
    CONT_1RST_PERSON_LOOK_DN,
    CONT_NEXT_TARGET,
    CONT_PREV_TARGET,
    CONT_CAM_CENTRE,
    NUM_OF_CLASSIC_ACTIONS,
};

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

enum eControllerType
{
    KEYBOARD,
    OPTIONAL_EXTRA_KEY,
    MOUSE,
    JOY_STICK,
};

enum eContSetOrder
{
    NO_ORDER_SET,
    FIRST,
    SECOND,
    THIRD,
    FOURTH,
};

const int NUM_OR_ORDER_STATES = 5;
const int MAX_WAYS_OF_CONTROL = 4;
const int MAX_NO_POSSIBLE_BUTTON_RESPONSES = 17;

// the length of a controller action's name, in GXT characters (m_arrControllerActionName's rows)
#define CONTROLLER_ACTION_NAME_LEN 40
// the one joypad (by its DirectInput vendor and product ids) whose face buttons InitDefaultControlConfigJoyPad
// and UpdateJoyInConfigMenus_ButtonDown/Up number another way
#define CONTROLLER_SPECIAL_JOY_VENDOR_ID 0x3427
#define CONTROLLER_SPECIAL_JOY_PRODUCT_ID 0x1190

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

enum eACTION_TYPE
{
    FIRST_PERSON,
    THIRD_PERSON,
    IN_CAR,
    IN_CAR_THIRD_PERSON,
    COMMON_CONTROLS,
    FIRST_THIRD_PERSON,
    NO_ACTION_TYPE,
};

class CControllerConfig
{
public:
    uint32 m_uiActionInitiator;
    eContSetOrder m_uiSetOrder;
    CControllerConfig()
    {
        m_uiActionInitiator = 0;
        m_uiSetOrder = NO_ORDER_SET;
    }
};

class CControllerConfigManager
{
public:
    bool m_bJoyJustInitialised;
    JoyState m_OldJoyState;                                                                   // 0x04
    JoyState m_NewJoyState;                                                                   // 0x114
    char m_arrControllerActionName[NUM_OF_CONTROLLER_ACTIONS][CONTROLLER_ACTION_NAME_LEN];    // 0x224
    bool m_arrJoyButtonState[MAX_NO_POSSIBLE_BUTTON_RESPONSES];                               // 0xb5c
    CControllerConfig ConfigurationForAction[NUM_OF_CONTROLLER_ACTIONS][MAX_WAYS_OF_CONTROL]; // 0xb70
    bool m_bStickL_X_Rgh_Lft_MovementBothDown[MAX_WAYS_OF_CONTROL];
    bool m_bStickL_Up_Dwn_MovementBothDown[MAX_WAYS_OF_CONTROL];
    bool m_bStickR_X_Rgh_Lft_MovementBothDown[MAX_WAYS_OF_CONTROL];
    bool m_bStickR_Up_Dwn_MovementBothDown[MAX_WAYS_OF_CONTROL];
    bool MouseFoundInitSet;
    CControllerConfigManager()
    {
        m_bJoyJustInitialised = false;
        MouseFoundInitSet = false;
        InitialiseControllerActionNameArray();
        MakeControllerActionsBlank();
        InitDefaultControlConfiguration();
    }
    eJOY_BUTTONS GetJoyButtonJustDown();
    void InitialiseControllerActionNameArray();
    void InitDefaultControlConfiguration();
    void InitDefaultControlConfigMouse(const CMouseControllerState& MouseSetUp, bool bMouseControls);
    void InitDefaultControlConfigJoyPad(uint32 NumButtons);
    void UpdateJoyInConfigMenus_ButtonDown(int32 ButtonPress, int PadNumber);
    void AffectControllerStateOn_ButtonDown(int32 ButtonPress, eControllerType ControllerType);
    void AffectControllerStateOn_ButtonDown_Driving(int32 ButtonPress, eControllerType ControllerType, CControllerState& ControllerToUpdate);
    void AffectControllerStateOn_ButtonDown_FirstPersonOnly(int32 ButtonPress, eControllerType ControllerType, CControllerState& ControllerToUpdate);
    void AffectControllerStateOn_ButtonDown_ThirdPersonOnly(int32 ButtonPress, eControllerType ControllerType, CControllerState& ControllerToUpdate);
    void AffectControllerStateOn_ButtonDown_FirstAndThirdPersonOnly(int32 ButtonPress, eControllerType ControllerType, CControllerState& ControllerToUpdate);
    void AffectControllerStateOn_ButtonDown_VehicleAndThirdPersonOnly(int32 ButtonPress, eControllerType ControllerType, CControllerState& ControllerToUpdate);
    void AffectControllerStateOn_ButtonDown_AllStates(int32 ButtonPress, eControllerType ControllerType, CControllerState& ControllerToUpdate);
    void ClearSimButtonPressCheckers();
    eACTION_TYPE GetActionType(e_ControllerAction Action);
    void UpdateJoyInConfigMenus_ButtonUp(int32 ButtonPress, int PadNumber);
    void AffectControllerStateOn_ButtonUp(int32 ButtonPress, eControllerType ControllerType);
    void AffectControllerStateOn_ButtonUp_All_Player_States(int32 ButtonPress, eControllerType ControllerType, CControllerState& ControllerToUpdate);
    void ClearSettingsAssociatedWithAction(e_ControllerAction Action, eControllerType ArrayToEnter);
    void MakeControllerActionsBlank();
    void ReinitControls();
    bool GetIsActionAButtonCombo(e_ControllerAction Action);
    char* GetButtonComboText(e_ControllerAction Action);
    char* GetControllerSettingTextKeyBoard(e_ControllerAction Action, eControllerType ArrayToEnter);
    char* GetControllerSettingTextMouse(e_ControllerAction Action);
    char* GetControllerSettingTextJoystick(e_ControllerAction Action);
    void UpdateJoyButtonState(int PadID);
    uint32 GetNumOfSettingsForAction(e_ControllerAction Action);
    void GetGxtStringOfCommandKeys(uint16 KeyIndex, char* pStringToFill, uint16 MaximumLength);
    char* GetControllerSettingTextWithOrderNumber(e_ControllerAction Action, eContSetOrder OrderSet);
    void SetControllerKeyAssociatedWithAction(e_ControllerAction Action, int32 RwKeyCode, eControllerType ControllerArraytoEnter);
    int32 GetControllerKeyAssociatedWithAction(e_ControllerAction Action, eControllerType ControllerArraytoEnter);
    void SetMouseButtonAssociatedWithAction(e_ControllerAction Action, int32 MouseAction);
    int32 GetMouseButtonAssociatedWithAction(e_ControllerAction Action);
    void DeleteMatchingActionInitiators(e_ControllerAction Action, int32 KeyToBeChecked, eControllerType ControllerTypeToBeChecked);
    void AffectPadFromKeyBoard();
    void AffectPadFromMouse();
    bool GetIsKeyboardKeyDown(RsKeyCodes RwKeyCodeToCheck);
    bool GetIsMouseButtonDown(RsKeyCodes RwKeyCodeToCheck);
    bool GetIsMouseButtonUp(RsKeyCodes RwKeyCodeToCheck);
    void ResetSettingOrder(e_ControllerAction Action);
    void SaveSettings(FILE* FileHandle);
    bool LoadSettings(FILE* FileHandle);

protected:
    void DeleteMatchingCommonControls(e_ControllerAction Action, int32 KeyToBeChecked, eControllerType ControllerTypeToBeChecked);
    void DeleteMatching3rdPersonControls(e_ControllerAction Action, int32 KeyToBeChecked, eControllerType ControllerTypeToBeChecked);
    void DeleteMatchingVehicleControls(e_ControllerAction Action, int32 KeyToBeChecked, eControllerType ControllerTypeToBeChecked);
    void DeleteMatchingVehicle_3rdPersonControls(e_ControllerAction Action, int32 KeyToBeChecked, eControllerType ControllerTypeToBeChecked);
    void DeleteMatching1rstPersonControls(e_ControllerAction Action, int32 KeyToBeChecked, eControllerType ControllerTypeToBeChecked);
    void DeleteMatching1rst3rdPersonControls(e_ControllerAction Action, int32 KeyToBeChecked, eControllerType ControllerTypeToBeChecked);
    bool GetIsKeyBlank(int32 KeyToBeChecked, eControllerType ControllerTypeToBeChecked);
};

extern CControllerConfigManager ControlsManager;
