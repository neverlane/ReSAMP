#pragma once

#include "../../Core/_types.h"

// CPad::Phase's values, the PS2 pad's set-up steps
enum
{
    PAD_PHASE_START,
    PAD_PHASE_GET_INFO,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON_CHECK,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON_2ND_PASS,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON_CHECK_2ND_PASS,
    PAD_PHASE_FIND_DUALSHOCK_2,
    PAD_PHASE_SET_PRESSURE_SENSITIVE,
    PAD_PHASE_SET_PRESSURE_SENSITIVE_CHECK,
    PAD_PHASE_SET_VIBRATION,
    PAD_PHASE_GET_FINAL_STATE,
    PAD_PHASE_END,
};

// a stick's full deflection: its values run from -128 to 128, and the code scales it into -1..1 by dividing by the
// float
#define PAD_STICK_MAX 128
#define PAD_STICK_RANGE 128.0f
#define PAD_BUTTON_DOWN 255            // what a pressed button reads (CControllerState's buttons run from 0 to 255)
#define PAD_NUM_FUNCTION_KEYS 12
#define PAD_NUM_ASCII_KEYS 256
// CPad's SteeringLeftRightBuffer (the drunk driving delay's frames) and its horn history (HornHistory)
#define PAD_DRUNK_BUFFER_SIZE 10
#define PAD_HORN_HISTORY_SIZE 5
#define PAD_SHAKE_MAX_DIST 70.0f
// GetAnaloguePadUp/Down/Left/Right: the stick counts as pushed past this, once it was back within the release value
#define PAD_ANALOGUE_PAD_PRESS 15
#define PAD_ANALOGUE_PAD_RELEASE 5
// the sniper look's dead zone: the stick's range past it is stretched back over PAD_STICK_RANGE
#define PAD_SNIPER_DEAD_ZONE 35.0f
#define PAD_SNIPER_STICK_SCALE (PAD_STICK_RANGE / (PAD_STICK_RANGE - PAD_SNIPER_DEAD_ZONE))

// GetMeleeAttack's and MeleeAttackJustDown's results: the button that is (or was just) pressed (cross, square and
// triangle only when bAllAttacks is set)
#define PAD_MELEE_ATTACK_NONE 0
#define PAD_MELEE_ATTACK_CIRCLE 1
#define PAD_MELEE_ATTACK_CROSS 2
#define PAD_MELEE_ATTACK_SQUARE 3
#define PAD_MELEE_ATTACK_TRIANGLE 4

// DisablePlayerControls' bits: who has taken the player's controls away, each set and cleared by its
// DisableControls*/EnableControls* pair below
#define DISABLE_CONTROLS_CAMERA 0x1
#define DISABLE_CONTROLS_GARAGES 0x4
#define DISABLE_CONTROLS_PED_CODE 0x8
#define DISABLE_CONTROLS_SCRIPT 0x20
#define DISABLE_CONTROLS_PLUGIN 0x40

class CPed;
class CPlayerPed;

class CMouseControllerState
{
public:
    bool m_bLeftButton;
    bool m_bRightButton;
    bool m_bMiddleButton;
    bool m_bWheelMovedUp;
    bool m_bWheelMovedDown;
    bool m_bMsFirstXButton;
    bool m_bMsSecondXButton;
    float m_fWheelMoved;
    rw::V2d m_AmountMoved;
    CMouseControllerState();
    void Clear();
    bool CheckForInput();
};

class CMousePointerStateHelper
{
public:
    bool m_bLeftAndRightInverted;
    bool m_bUpAndDownInverted;
    uint8 _pad2[2];            // UpdateMouse reads all four bytes
    CMousePointerStateHelper()
    {
        Init();
    }
    void Init() {}
    CMouseControllerState GetMouseSetUp();
    bool GetLeftAndRightInverted()
    {
        return m_bLeftAndRightInverted;
    }
    bool GetUpAndDownInverted()
    {
        return m_bUpAndDownInverted;
    }
    void SetUpAndDownInverted(bool InvertedOrNot)
    {
        m_bUpAndDownInverted = InvertedOrNot;
    }
};

extern CMousePointerStateHelper MousePointerStateHelper;

class CControllerState
{
public:
    int16 LeftStickX;
    int16 LeftStickY;
    int16 RightStickX;
    int16 RightStickY;
    int16 LeftShoulder1;
    int16 LeftShoulder2;
    int16 RightShoulder1;
    int16 RightShoulder2;
    int16 DPadUp;
    int16 DPadDown;
    int16 DPadLeft;
    int16 DPadRight;
    int16 Start;
    int16 Select;
    int16 ButtonSquare;
    int16 ButtonTriangle;
    int16 ButtonCross;
    int16 ButtonCircle;
    int16 ShockButtonL;
    int16 ShockButtonR;
    int16 m_bChatIndicated;
    int16 m_bPedWalk;
    int16 m_bVehicleMouseLook;
    int16 m_bRadioTrackSkip;
    void Clear();
    bool CheckForInput();
};

class CKeyboardState
{
public:
    int16 kFunc[PAD_NUM_FUNCTION_KEYS];
    int16 kAscii[PAD_NUM_ASCII_KEYS];
    int16 kESC;
    int16 kINS;
    int16 kDEL;
    int16 kHOME;
    int16 kEND;
    int16 kPGUP;
    int16 kPGDN;
    int16 kUP;
    int16 kDOWN;
    int16 kLEFT;
    int16 kRIGHT;
    int16 kSCROLL_LOCK;
    int16 kPAUSE_BREAK;
    int16 kNUMPAD_NUMLOCK;
    int16 kNUMPAD_DIVIDE;
    int16 kNUMPAD_TIMES;
    int16 kNUMPAD_MINUS;
    int16 kNUMPAD_PLUS;
    int16 kNUMPAD_ENTER;
    int16 kNUMPAD_DOT;
    int16 kNUMPAD_ONE;
    int16 kNUMPAD_TWO;
    int16 kNUMPAD_THREE;
    int16 kNUMPAD_FOUR;
    int16 kNUMPAD_FIVE;
    int16 kNUMPAD_SIX;
    int16 kNUMPAD_SEVEN;
    int16 kNUMPAD_EIGHT;
    int16 kNUMPAD_NINE;
    int16 kNUMPAD_ZERO;
    int16 kBACKSP;
    int16 kTAB;
    int16 kCAPSLK;
    int16 kENTER;
    int16 kLSHIFT;
    int16 kRSHIFT;
    int16 k98_SHIFT;
    int16 kLCTRL;
    int16 kRCTRL;
    int16 kLALT;
    int16 kRALT;
    int16 kLEFT_WINDOW_KEY;
    int16 kRIGHT_WINDOW_KEY;
    int16 kWINDOW_RIGHT_CLICK_KEY;
    void Clear();
};

class CPad
{
public:
    CControllerState NewState;
    CControllerState OldState;
    int16 SteeringLeftRightBuffer[PAD_DRUNK_BUFFER_SIZE];
    int32 DrunkDrivingBufferUsed;
    CControllerState PCTempKeyState;
    CControllerState PCTempJoyState;
    CControllerState PCTempMouseState;
    uint8 Phase;
    uint16 Mode;
    int16 ShakeDur;
    uint16 DisablePlayerControls;
    uint8 ShakeFreq;
    uint8 HornHistory[PAD_HORN_HISTORY_SIZE];            // whether the horn was on, a frame each
    uint8 HornHistoryIndex;                              // where in it this frame goes
    uint8 JustOutOfFrontEnd;
    bool bApplyBrakes;
    bool bDisablePlayerEnterCar;
    bool bDisablePlayerDuck;
    bool bDisablePlayerFireWeapon;
    bool bDisablePlayerFireWeaponWithL1;
    bool bDisablePlayerCycleWeapon;
    bool bDisablePlayerJump;
    uint32 LastTimeTouched;
    int32 AverageWeapon;
    int32 AverageEntries;
    uint32 NoShakeBeforeThis;
    uint8 NoShakeFreq;
    static CKeyboardState NewKeyState;
    static CKeyboardState OldKeyState;
    static CKeyboardState TempKeyState;
    static CMouseControllerState PCTempMouseControllerState;
    static CMouseControllerState NewMouseControllerState;
    static CMouseControllerState OldMouseControllerState;
    static bool m_bMapPadOneToPadTwo;
    static void ClearKeyBoardHistory();
    // reads both Enter keys from the keyboard state
    bool GetReturnJustDown()
    {
        return (NewKeyState.kNUMPAD_ENTER && !OldKeyState.kNUMPAD_ENTER) || (NewKeyState.kENTER && !OldKeyState.kENTER);
    }
    bool GetFunctionKeyJustDown(int FunctionKeyNumOneLess)
    {
        return NewKeyState.kFunc[FunctionKeyNumOneLess] && !OldKeyState.kFunc[FunctionKeyNumOneLess];
    }
    CPad();
    ~CPad() {}
    static void Initialise();
    static CPad* GetPad(int32 nPadNumber);
    static void UpdatePads();
    static void SetMapPadOneToPadTwo(bool OnOrOff)
    {
        m_bMapPadOneToPadTwo = OnOrOff;
    }
    bool RightStickJustMoved()
    {
        return NewState.RightStickY && !OldState.RightStickY;
    }
    static bool GetMapPadOneToPadTwo()
    {
        return m_bMapPadOneToPadTwo;
    }
    void SetDrunkInputDelay(int32 FrameDelay);
    void StartShake(int16 Duration, uint8 Frequency, uint32 DelayAfterThisOne);
    void StartShake_Distance(int16 Duration, uint8 Frequency, float X, float Y, float Z);
    int16 GetLeftStickX()
    {
        return NewState.LeftStickX;
    }
    int16 GetLeftStickY()
    {
        return NewState.LeftStickY;
    }
    int16 GetRightStickX()
    {
        return NewState.RightStickX;
    }
    int16 GetRightStickY()
    {
        return NewState.RightStickY;
    }
    int16 GetLeftShoulder1()
    {
        return NewState.LeftShoulder1;
    }
    int16 GetRightShoulder1()
    {
        return NewState.RightShoulder1;
    }
    int32 GetShockButtonL()
    {
        return NewState.ShockButtonL;
    }
    int32 GetShockButtonR()
    {
        return NewState.ShockButtonR;
    }
    int16 GetLeftShoulder2()
    {
        return NewState.LeftShoulder2;
    }
    int16 GetRightShoulder2()
    {
        return NewState.RightShoulder2;
    }
    int32 GetDPadUp()
    {
        return NewState.DPadUp;
    }
    int32 GetDPadDown()
    {
        return NewState.DPadDown;
    }
    int32 GetDPadLeft()
    {
        return NewState.DPadLeft;
    }
    int32 GetDPadRight()
    {
        return NewState.DPadRight;
    }
    int32 GetStart()
    {
        return NewState.Start;
    }
    int32 GetSelect()
    {
        return NewState.Select;
    }
    int32 GetButtonSquare()
    {
        return NewState.ButtonSquare;
    }
    int32 GetButtonTriangle()
    {
        return NewState.ButtonTriangle;
    }
    int32 GetButtonCross()
    {
        return NewState.ButtonCross;
    }
    int32 GetButtonCircle()
    {
        return NewState.ButtonCircle;
    }
    bool LeftShoulder1JustDown()
    {
        return NewState.LeftShoulder1 && !OldState.LeftShoulder1;
    }
    bool LeftShoulder2JustDown()
    {
        return NewState.LeftShoulder2 && !OldState.LeftShoulder2;
    }
    bool LeftShoulder2JustUp()
    {
        return !NewState.LeftShoulder2 && OldState.LeftShoulder2;
    }
    bool RightShoulder1JustDown()
    {
        return NewState.RightShoulder1 && !OldState.RightShoulder1;
    }
    bool RightShoulder2JustDown()
    {
        return !!(NewState.RightShoulder2 && !OldState.RightShoulder2);
    }
    bool RightShoulder2JustUp()
    {
        return !NewState.RightShoulder2 && OldState.RightShoulder2;
    }
    bool DPadUpJustDown()
    {
        return NewState.DPadUp && !OldState.DPadUp;
    }
    bool DPadUpJustUp()
    {
        return !NewState.DPadUp && OldState.DPadUp;
    }
    bool DPadDownJustDown()
    {
        return NewState.DPadDown && !OldState.DPadDown;
    }
    bool DPadDownJustUp()
    {
        return !NewState.DPadDown && OldState.DPadDown;
    }
    bool DPadLeftJustDown()
    {
        return NewState.DPadLeft && !OldState.DPadLeft;
    }
    bool DPadRightJustDown()
    {
        return NewState.DPadRight && !OldState.DPadRight;
    }
    bool SelectJustDown()
    {
        return NewState.Select && !OldState.Select;
    }
    bool ButtonSquareJustDown()
    {
        return NewState.ButtonSquare && !OldState.ButtonSquare;
    }
    bool ButtonTriangleJustDown()
    {
        return NewState.ButtonTriangle && !OldState.ButtonTriangle;
    }
    bool ButtonCrossJustDown()
    {
        return NewState.ButtonCross && !OldState.ButtonCross;
    }
    bool ButtonCircleJustDown()
    {
        return NewState.ButtonCircle && !OldState.ButtonCircle;
    }
    bool ShockButtonLJustDown()
    {
        return NewState.ShockButtonL && !OldState.ShockButtonL;
    }
    bool GetPedWalk()
    {
        return NewState.m_bPedWalk ? true : false;
    }
    bool GetVehicleMouseLook()
    {
        return NewState.m_bVehicleMouseLook ? true : false;
    }
    void ClearMouseHistory();
    int16 AimWeaponLeftRight(CPed* pPed);
    int16 AimWeaponUpDown(CPed* pPed);
    int16 LookAroundLeftRight();
    int16 LookAroundUpDown();
    int16 GetSteeringLeftRight();
    int16 GetSteeringUpDown();
    int16 GetCarGunLeftRight();
    int16 GetCarGunUpDown();
    int16 GetPedWalkLeftRight();
    int16 GetPedWalkUpDown();
    bool GetLookLeft();
    bool GetLookRight();
    bool GetLookBehindForCar();
    bool GetLookBehindForPed();
    bool GetHorn();
    bool HornJustDown();
    bool GetHydraulicJump();
    int16 GetCarGunFired();
    int16 CarGunJustDown();
    int16 GetHandBrake();
    int16 GetBrake();
    bool GetExitVehicle();
    bool ExitVehicleJustDown();
    int8 GetMeleeAttack(bool bAllAttacks = false);
    int8 MeleeAttackJustDown(bool bAllAttacks = false);
    static bool bInvertLook4Pad;
    CControllerState ReconcileTwoControllersInput(const CControllerState& From1rstController, const CControllerState& From2ndController);
    void Update(int16 PadNum);
    void Clear(bool bOkToClearTheDisableFlag, bool bReinit);
    void ClearPad(bool bOkToClearTheDisableFlag, bool bReinit);            // without the keyboard and the mouse, they are all pads'
    uint32 InputHowLongAgo();
    // the stick a ped walks with in first person, or 0 if he's attached to something
    // (CTaskSimplePlayerOnFoot::PlayerControlZeldaWeapon); for SniperModeLookLeftRight
    int16 SniperModeMoveLeftRight(CPed* pPed);
    int16 SniperModeMoveUpDown(CPed* pPed);            // the same for SniperModeLookUpDown
    bool ShockButtonRJustDown()
    {
        return NewState.ShockButtonR && !OldState.ShockButtonR;
    }
    bool UpdateMouse();            // false if the mouse stays as it was
    int32 GetWeapon(CPlayerPed* pPed);
    bool WeaponJustDown(CPlayerPed* pPed);
    int16 GetAccelerate();
    bool GetAccelerateJustDown();
    bool CycleCameraModeUpJustDown();
    bool CycleCameraModeDownJustDown();
    bool CycleCameraModeJustDown();
    bool NextStationJustUp();
    bool LastStationJustUp();
    bool UserTrackSkipButtonJustPressed()
    {
        return NewState.m_bRadioTrackSkip && !OldState.m_bRadioTrackSkip;
    }
    bool CycleWeaponLeftJustDown();
    bool CycleWeaponRightJustDown();
    bool GetTarget();
    bool TargetJustDown();
    bool GetDuck();
    bool DuckJustDown();
    bool GetJump();
    bool JumpJustDown();
    bool GetSprint();
    bool SprintJustDown();
    bool CollectPickupJustDown();
    bool GetForceCameraBehindPlayer();
    bool SniperZoomIn();
    bool SniperZoomOut();
    int16 SniperModeLookLeftRight(CPed* pPed);
    int16 SniperModeLookUpDown(CPed* pPed);
    static constexpr bool bSniperAllowMovement = false;
    static constexpr bool bSniperAimWithRightStick = true;
    bool GetAnaloguePadUp();
    bool GetAnaloguePadDown();
    bool GetAnaloguePadLeft();
    bool GetAnaloguePadRight();
    bool GetEscapeJustDown()
    {
        if (NewKeyState.kESC && !OldKeyState.kESC)
            return true;
        return false;
    }
    bool GetReturnJustUp()
    {
        return (!NewKeyState.kNUMPAD_ENTER && OldKeyState.kNUMPAD_ENTER) || (!NewKeyState.kENTER && OldKeyState.kENTER);
    }
    bool GetBackspaceJustDown()
    {
        if (NewKeyState.kBACKSP && !OldKeyState.kBACKSP)
            return true;
        return false;
    }
    bool GetUpArrowJustDown()
    {
        return NewKeyState.kUP && !OldKeyState.kUP;
    }
    bool GetDownArrowJustDown()
    {
        return NewKeyState.kDOWN && !OldKeyState.kDOWN;
    }
    bool GetLeftArrowJustDown()
    {
        return NewKeyState.kLEFT && !OldKeyState.kLEFT;
    }
    bool GetRightArrowJustDown()
    {
        return NewKeyState.kRIGHT && !OldKeyState.kRIGHT;
    }
    static int32* EditCodesForControls(int32* pRwKeyCode, int32 MaxCodeLength);
    bool DPadLeftDown()
    {
        return NewState.DPadLeft ? true : false;
    }
    bool DPadRightDown()
    {
        return NewState.DPadRight ? true : false;
    }
    bool ButtonCrossJustUp()
    {
        return !NewState.ButtonCross && OldState.ButtonCross;
    }
    bool GetLeftMouseButtonOn()
    {
        return NewMouseControllerState.m_bLeftButton;
    }
    bool GetMsWheelBackward()
    {
        return NewMouseControllerState.m_bWheelMovedDown;
    }
    bool GetMsWheelForward()
    {
        return NewMouseControllerState.m_bWheelMovedUp;
    }
    float GetAmountWheelMoved()
    {
        return NewMouseControllerState.m_fWheelMoved;
    }
    bool GetLeftMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bLeftButton && !OldMouseControllerState.m_bLeftButton;
    }
    bool GetLeftMouseButtonJustUp()
    {
        return !NewMouseControllerState.m_bLeftButton && OldMouseControllerState.m_bLeftButton;
    }
    bool GetRightMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bRightButton && !OldMouseControllerState.m_bRightButton;
    }
    bool GetMiddleMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bMiddleButton && !OldMouseControllerState.m_bMiddleButton;
    }
    bool GetMouseWheelForwardJustDown()
    {
        return NewMouseControllerState.m_bWheelMovedUp && !OldMouseControllerState.m_bWheelMovedUp;
    }
    bool GetMouseWheelBackwardJustDown()
    {
        return NewMouseControllerState.m_bWheelMovedDown && !OldMouseControllerState.m_bWheelMovedDown;
    }
    bool GetFirstXButtonMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bMsFirstXButton && !OldMouseControllerState.m_bMsFirstXButton;
    }
    bool GetSecondXButtonMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bMsSecondXButton && !OldMouseControllerState.m_bMsSecondXButton;
    }
    rw::V2d GetAmountMouseMoved()
    {
        return NewMouseControllerState.m_AmountMoved;
    }
    bool IsDisabled()
    {
        return DisablePlayerControls != 0 ? true : false;
    }
    void DisableControlsCamera()
    {
        DisablePlayerControls |= DISABLE_CONTROLS_CAMERA;
    }
    void EnableControlsCamera()
    {
        DisablePlayerControls &= ~DISABLE_CONTROLS_CAMERA;
    }
    void DisableControlsGarages()
    {
        DisablePlayerControls |= DISABLE_CONTROLS_GARAGES;
    }
    void EnableControlsGarages()
    {
        DisablePlayerControls &= ~DISABLE_CONTROLS_GARAGES;
    }
    void DisableControlsPedCode()
    {
        DisablePlayerControls |= DISABLE_CONTROLS_PED_CODE;
    }
    void EnableControlsPedCode()
    {
        DisablePlayerControls &= ~DISABLE_CONTROLS_PED_CODE;
    }
    void DisableControlsScript()
    {
        DisablePlayerControls |= DISABLE_CONTROLS_SCRIPT;
    }
    void EnableControlsScript()
    {
        DisablePlayerControls &= ~DISABLE_CONTROLS_SCRIPT;
    }
};

extern CPad Pads[];

// sa-mp: what its SetCursorMode patches out of the pad update
extern bool gbPadKeyboardDisabled;                 // UpdatePads' keyboard binds
extern bool gbPadMouseDisabled;                    // UpdateMouse's device read
extern bool gbPadMousePointersDisabled;            // UpdateMouse's movement and wheel stores
