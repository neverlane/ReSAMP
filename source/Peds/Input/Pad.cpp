#include "Pad.h"

#include "../../App/App.h"
#include "../../App/Input/Binds.h"
#include "../../App/Skeleton.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Frontend.h"
#include "../../GUI/DXUT/GuiBase.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Network/NetGame.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/Camera/Camera.h"
#include "../Ped.h"
#include "../PedIntelligence.h"
#include "../Player.h"
#include "../PlayerPed.h"
#include "../Tasks/Task.h"
#include "../Tasks/TaskTypes.h"
#include "ControllerConfig.h"
#include "PadState.h"

#include <tracy/Tracy.hpp>

#define MAX_PADS 2

CKeyboardState CPad::NewKeyState;
CKeyboardState CPad::OldKeyState;
CKeyboardState CPad::TempKeyState;
bool CPad::m_bMapPadOneToPadTwo = false;
bool CPad::bInvertLook4Pad = false;

CMouseControllerState CPad::PCTempMouseControllerState;
CMouseControllerState CPad::NewMouseControllerState;
CMouseControllerState CPad::OldMouseControllerState;
CPad Pads[MAX_PADS];

#include <string.h>

void CControllerState::Clear()
{
    RightStickY = 0;
    RightStickX = 0;
    LeftStickY = 0;
    LeftStickX = 0;
    RightShoulder2 = 0;
    RightShoulder1 = 0;
    LeftShoulder2 = 0;
    LeftShoulder1 = 0;
    DPadRight = 0;
    DPadLeft = 0;
    DPadDown = 0;
    DPadUp = 0;
    Select = 0;
    Start = 0;
    ButtonCircle = 0;
    ButtonCross = 0;
    ButtonTriangle = 0;
    ButtonSquare = 0;
    ShockButtonR = 0;
    ShockButtonL = 0;
    m_bChatIndicated = 0;
    m_bPedWalk = 0;
    m_bVehicleMouseLook = 0;
    m_bRadioTrackSkip = 0;
}

bool CControllerState::CheckForInput()
{
    return RightStickX || RightStickY || LeftStickX || LeftStickY || DPadUp || DPadDown || DPadLeft || DPadRight || ButtonTriangle || ButtonCross || ButtonCircle || ButtonSquare ||
           Start || Select || LeftShoulder1 || LeftShoulder2 || RightShoulder1 || RightShoulder2 || ShockButtonL || ShockButtonR;
}

void CKeyboardState::Clear()
{
    int16 i;

    for (i = 0; i < PAD_NUM_FUNCTION_KEYS; i++)
        kFunc[i] = 0;
    for (i = 0; i < PAD_NUM_ASCII_KEYS; i++)
        kAscii[i] = 0;
    kPGDN = 0;
    kPGUP = 0;
    kEND = 0;
    kHOME = 0;
    kDEL = 0;
    kINS = 0;
    kESC = 0;
    kRIGHT = 0;
    kLEFT = 0;
    kDOWN = 0;
    kUP = 0;
    kNUMPAD_NUMLOCK = 0;
    kNUMPAD_PLUS = 0;
    kNUMPAD_MINUS = 0;
    kNUMPAD_TIMES = 0;
    kNUMPAD_DIVIDE = 0;
    kNUMPAD_FOUR = 0;
    kNUMPAD_THREE = 0;
    kNUMPAD_TWO = 0;
    kNUMPAD_ONE = 0;
    kNUMPAD_DOT = 0;
    kNUMPAD_EIGHT = 0;
    kNUMPAD_SEVEN = 0;
    kNUMPAD_SIX = 0;
    kNUMPAD_FIVE = 0;
    kPAUSE_BREAK = 0;
    kSCROLL_LOCK = 0;
    kNUMPAD_ZERO = 0;
    kNUMPAD_NINE = 0;
    kENTER = 0;
    kCAPSLK = 0;
    kTAB = 0;
    kBACKSP = 0;
    kRALT = 0;
    kLALT = 0;
    kRCTRL = 0;
    kLCTRL = 0;
    kRSHIFT = 0;
    k98_SHIFT = 0;
    kLSHIFT = 0;
    kWINDOW_RIGHT_CLICK_KEY = 0;
    kRIGHT_WINDOW_KEY = 0;
    kLEFT_WINDOW_KEY = 0;
}

void CPad::ClearKeyBoardHistory()
{
    NewKeyState.Clear();
    OldKeyState.Clear();
    TempKeyState.Clear();
}

uint32 CPad::InputHowLongAgo()
{
    return CTimer::GetTimeInMilliseconds() - LastTimeTouched;
}

CMouseControllerState::CMouseControllerState()
{
    m_bLeftButton = false;
    m_bRightButton = false;
    m_bMiddleButton = false;
    m_bWheelMovedUp = false;
    m_bWheelMovedDown = false;
    m_fWheelMoved = 0.0f;
    m_AmountMoved.x = 0.0f;
    m_AmountMoved.y = 0.0f;
    m_bMsFirstXButton = false;
    m_bMsSecondXButton = false;
}

void CMouseControllerState::Clear()
{
    m_bLeftButton = false;
    m_bRightButton = false;
    m_bMiddleButton = false;
    m_bWheelMovedUp = false;
    m_bWheelMovedDown = false;
    m_bMsFirstXButton = false;
    m_bMsSecondXButton = false;
}

bool CMouseControllerState::CheckForInput()
{
    return m_bLeftButton || m_bRightButton || m_bMiddleButton || m_bWheelMovedUp || m_bWheelMovedDown || m_bMsFirstXButton || m_bMsSecondXButton || m_AmountMoved.x != 0.0f ||
           m_AmountMoved.y != 0.0f;
}

// the mouse's buttons and wheel from DirectInput's capabilities
CMouseControllerState CMousePointerStateHelper::GetMouseSetUp()
{
    CMouseControllerState MouseSetUp;

    if (!PSGLOBAL(mouse))
    {
        bool bExclusive = false;
        if (!FrontEndMenuManager.m_bMenuActive && isCurrentModeFullscreen() && !GuiCursorVisible())            // sa-mp: the gui cursor needs windows mouse messages
            bExclusive = true;
        DInput_InitMouseDevice(bExclusive);
    }

    // sdl doesn't tell a mouse's buttons and axes, it's taken to have three buttons and a wheel
    if (PSGLOBAL(mouse))
    {
        MouseSetUp.m_bMiddleButton = true;
        MouseSetUp.m_bRightButton = true;
        MouseSetUp.m_bLeftButton = true;
        MouseSetUp.m_bWheelMovedUp = true;
        MouseSetUp.m_bWheelMovedDown = true;
    }

    return MouseSetUp;
}

bool gbPadKeyboardDisabled;
bool gbPadMouseDisabled;
bool gbPadMousePointersDisabled;

bool CPad::UpdateMouse()
{
    ZoneScopedN("CPad::UpdateMouse");
    if (!IsForeground())
        return false;

    if (!PsGlobal.mouse)
    {
        bool bExclusive = false;
        if (!FrontEndMenuManager.m_bMenuActive && isCurrentModeFullscreen() && !GuiCursorVisible())            // sa-mp: the gui cursor needs windows mouse messages
            bExclusive = true;
        DInput_InitMouseDevice(bExclusive);
        if (!PsGlobal.mouse)
            return false;
    }

    MouseState state;
    // sa-mp: while its cursor is up the read is skipped and the last state stays
    if (gbPadMouseDisabled || DInput8_GetMouseState(&state) < 0)
        return false;
    // windowed: clicks and drags on the frame stay out of the game
    if (IsMouseOutsideGameWindow())
        memset(&state, 0, sizeof(state));

    int32 xSign = 1;
    int32 ySign = 1;
    if (!FrontEndMenuManager.m_bMenuActive)
    {
        if (MousePointerStateHelper.GetUpAndDownInverted())
            ySign = -1;
        if (MousePointerStateHelper.GetLeftAndRightInverted())
            xSign = -1;
    }

    // sa-mp: cursor mode 4 sends these three stores to a dummy
    if (!gbPadMousePointersDisabled)
    {
        PCTempMouseControllerState.m_AmountMoved.x = state.lX * xSign;
        PCTempMouseControllerState.m_AmountMoved.y = state.lY * ySign;
        PCTempMouseControllerState.m_fWheelMoved = state.lZ;
    }
    PCTempMouseControllerState.m_bLeftButton = state.rgbButtons[0] & PAD_DI_BUTTON_DOWN;
    PCTempMouseControllerState.m_bRightButton = state.rgbButtons[1] & PAD_DI_BUTTON_DOWN;
    PCTempMouseControllerState.m_bMiddleButton = state.rgbButtons[2] & PAD_DI_BUTTON_DOWN;
    PCTempMouseControllerState.m_bWheelMovedUp = false;
    PCTempMouseControllerState.m_bWheelMovedDown = false;
    PCTempMouseControllerState.m_bMsFirstXButton = state.rgbButtons[3] & PAD_DI_BUTTON_DOWN;
    PCTempMouseControllerState.m_bMsSecondXButton = state.rgbButtons[4] & PAD_DI_BUTTON_DOWN;

    if (state.lZ > 0)
        PCTempMouseControllerState.m_bWheelMovedUp = true;
    else if (state.lZ < 0)
        PCTempMouseControllerState.m_bWheelMovedDown = true;

    OldMouseControllerState = NewMouseControllerState;
    NewMouseControllerState = PCTempMouseControllerState;

    if (NewMouseControllerState.CheckForInput())
        LastTimeTouched = CTimer::GetTimeInMilliseconds();
    return true;
}

CControllerState CPad::ReconcileTwoControllersInput(const CControllerState& From1rstController, const CControllerState& From2ndController)
{
    static CControllerState ReconState;

    ReconState.Clear();

    if (From1rstController.LeftShoulder1 || From2ndController.LeftShoulder1)
        ReconState.LeftShoulder1 = PAD_BUTTON_DOWN;
    if (From1rstController.LeftShoulder2 || From2ndController.LeftShoulder2)
        ReconState.LeftShoulder2 = PAD_BUTTON_DOWN;
    if (From1rstController.RightShoulder1 || From2ndController.RightShoulder1)
        ReconState.RightShoulder1 = PAD_BUTTON_DOWN;
    if (From1rstController.RightShoulder2 || From2ndController.RightShoulder2)
        ReconState.RightShoulder2 = PAD_BUTTON_DOWN;
    if (From1rstController.Start || From2ndController.Start)
        ReconState.Start = PAD_BUTTON_DOWN;
    if (From1rstController.Select || From2ndController.Select)
        ReconState.Select = PAD_BUTTON_DOWN;
    if (From1rstController.ButtonSquare || From2ndController.ButtonSquare)
        ReconState.ButtonSquare = PAD_BUTTON_DOWN;
    if (From1rstController.ButtonTriangle || From2ndController.ButtonTriangle)
        ReconState.ButtonTriangle = PAD_BUTTON_DOWN;
    if (From1rstController.ButtonCross || From2ndController.ButtonCross)
        ReconState.ButtonCross = PAD_BUTTON_DOWN;
    if (From1rstController.ButtonCircle || From2ndController.ButtonCircle)
        ReconState.ButtonCircle = PAD_BUTTON_DOWN;
    if (From1rstController.ShockButtonL || From2ndController.ShockButtonL)
        ReconState.ShockButtonL = PAD_BUTTON_DOWN;
    if (From1rstController.ShockButtonR || From2ndController.ShockButtonR)
        ReconState.ShockButtonR = PAD_BUTTON_DOWN;
    if (From1rstController.m_bChatIndicated || From2ndController.m_bChatIndicated)
        ReconState.m_bChatIndicated = PAD_BUTTON_DOWN;
    if (From1rstController.m_bPedWalk || From2ndController.m_bPedWalk)
        ReconState.m_bPedWalk = PAD_BUTTON_DOWN;
    if (From1rstController.m_bRadioTrackSkip || From2ndController.m_bRadioTrackSkip)
        ReconState.m_bRadioTrackSkip = PAD_BUTTON_DOWN;
    if (From1rstController.m_bVehicleMouseLook || From2ndController.m_bVehicleMouseLook)
        ReconState.m_bVehicleMouseLook = PAD_BUTTON_DOWN;

    if (From1rstController.LeftStickX >= 0 && From2ndController.LeftStickX >= 0)
        ReconState.LeftStickX = MAX(From1rstController.LeftStickX, From2ndController.LeftStickX);
    if (From1rstController.LeftStickX <= 0 && From2ndController.LeftStickX <= 0)
        ReconState.LeftStickX = MIN(From1rstController.LeftStickX, From2ndController.LeftStickX);
    if (From1rstController.LeftStickY >= 0 && From2ndController.LeftStickY >= 0)
        ReconState.LeftStickY = MAX(From1rstController.LeftStickY, From2ndController.LeftStickY);
    if (From1rstController.LeftStickY <= 0 && From2ndController.LeftStickY <= 0)
        ReconState.LeftStickY = MIN(From1rstController.LeftStickY, From2ndController.LeftStickY);

    if ((From1rstController.LeftStickX > 0 && From2ndController.LeftStickX < 0) || (From1rstController.LeftStickX < 0 && From2ndController.LeftStickX > 0))
        ReconState.LeftStickX = 0;
    if ((From1rstController.LeftStickY > 0 && From2ndController.LeftStickY < 0) || (From1rstController.LeftStickY < 0 && From2ndController.LeftStickY > 0))
        ReconState.LeftStickY = 0;

    if (From1rstController.RightStickX >= 0 && From2ndController.RightStickX >= 0)
        ReconState.RightStickX = MAX(From1rstController.RightStickX, From2ndController.RightStickX);
    if (From1rstController.RightStickX <= 0 && From2ndController.RightStickX <= 0)
        ReconState.RightStickX = MIN(From1rstController.RightStickX, From2ndController.RightStickX);
    if (From1rstController.RightStickY >= 0 && From2ndController.RightStickY >= 0)
        ReconState.RightStickY = MAX(From1rstController.RightStickY, From2ndController.RightStickY);
    if (From1rstController.RightStickY <= 0 && From2ndController.RightStickY <= 0)
        ReconState.RightStickY = MIN(From1rstController.RightStickY, From2ndController.RightStickY);

    if ((From1rstController.RightStickX > 0 && From2ndController.RightStickX < 0) || (From1rstController.RightStickX < 0 && From2ndController.RightStickX > 0))
        ReconState.RightStickX = 0;
    if ((From1rstController.RightStickY > 0 && From2ndController.RightStickY < 0) || (From1rstController.RightStickY < 0 && From2ndController.RightStickY > 0))
        ReconState.RightStickY = 0;

    if (From1rstController.DPadUp || From2ndController.DPadUp)
        ReconState.DPadUp = PAD_BUTTON_DOWN;
    if (From1rstController.DPadDown || From2ndController.DPadDown)
        ReconState.DPadDown = PAD_BUTTON_DOWN;
    if (From1rstController.DPadLeft || From2ndController.DPadLeft)
        ReconState.DPadLeft = PAD_BUTTON_DOWN;
    if (From1rstController.DPadRight || From2ndController.DPadRight)
        ReconState.DPadRight = PAD_BUTTON_DOWN;

    if ((ReconState.DPadUp || ReconState.LeftStickY < 0) && (ReconState.DPadDown || ReconState.LeftStickY > 0))
    {
        ReconState.DPadUp = 0;
        ReconState.DPadDown = 0;
        ReconState.LeftStickY = 0;
    }
    if ((ReconState.DPadLeft || ReconState.LeftStickX < 0) && (ReconState.DPadRight || ReconState.LeftStickX > 0))
    {
        ReconState.DPadLeft = 0;
        ReconState.DPadRight = 0;
        ReconState.LeftStickX = 0;
    }

    return ReconState;
}

void CPad::SetDrunkInputDelay(int32 FrameDelay)
{
    DrunkDrivingBufferUsed = FrameDelay;
}

void CPad::StartShake(int16 Duration, uint8 Frequency, uint32 DelayAfterThisOne)
{
    if (!FrontEndMenuManager.m_PrefsUseVibration)
        return;
    if (Frequency == 0)
    {
        ShakeDur = 0;
        ShakeFreq = 0;
        return;
    }

    if (CTimer::GetTimeInMilliseconds() < NoShakeBeforeThis && Frequency <= NoShakeFreq)
        return;

    if (Duration > ShakeDur)
    {
        ShakeDur = Duration;
        ShakeFreq = Frequency;
    }
    NoShakeBeforeThis = CTimer::GetTimeInMilliseconds() + DelayAfterThisOne;
    NoShakeFreq = Frequency;
}

void CPad::StartShake_Distance(int16 Duration, uint8 Frequency, float X, float Y, float Z)
{
    float Distance = 0.0f;

    if (!FrontEndMenuManager.m_PrefsUseVibration)
        return;

    Distance = CMaths::Sqrt((TheCamera.GetPosition().x - X) * (TheCamera.GetPosition().x - X) + (TheCamera.GetPosition().y - Y) * (TheCamera.GetPosition().y - Y) +
                            (TheCamera.GetPosition().z - Z) * (TheCamera.GetPosition().z - Z));

    if (Distance < PAD_SHAKE_MAX_DIST)
    {
        if (Frequency == 0)
        {
            ShakeDur = 0;
            ShakeFreq = 0;
        }
        else if (Duration > ShakeDur)
        {
            ShakeDur = Duration;
            ShakeFreq = Frequency;
        }
    }
}

CPad* CPad::GetPad(int32 nPadNumber)
{
    return &Pads[nPadNumber];
}

int16 CPad::GetSteeringLeftRight()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
        case 0:
            SteeringLeftRightBuffer[0] = NewState.LeftStickX;
            return SteeringLeftRightBuffer[DrunkDrivingBufferUsed];
        case 1:
            SteeringLeftRightBuffer[0] = NewState.LeftStickX;
            return SteeringLeftRightBuffer[DrunkDrivingBufferUsed];
        case 2:
            SteeringLeftRightBuffer[0] = NewState.LeftStickX;
            return SteeringLeftRightBuffer[DrunkDrivingBufferUsed];
        case 3:
            SteeringLeftRightBuffer[0] = NewState.LeftStickX;
            return SteeringLeftRightBuffer[DrunkDrivingBufferUsed];
    }
    return 0;
}

int16 CPad::GetSteeringUpDown()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
        case 0:
            return NewState.LeftStickY;
        case 1:
            return NewState.LeftStickY;
        case 2:
            return NewState.LeftStickY;
        case 3:
            return NewState.LeftStickY;
    }
    return 0;
}

int16 CPad::GetCarGunUpDown()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
        case 0:
        case 1:
        case 2:
            return NewState.RightStickY;
        case 3:
            return (NewState.DPadUp - NewState.DPadDown) / 2;
    }
    return 0;
}

int16 CPad::GetCarGunLeftRight()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
        case 0:
        case 1:
        case 2:
            return NewState.RightStickX;
        case 3:
            return (NewState.DPadRight - NewState.DPadLeft) / 2;
    }
    return 0;
}

int16 CPad::GetPedWalkLeftRight()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
        case 0:
            return NewState.LeftStickX;
        case 1:
            return NewState.LeftStickX;
        case 2:
            return NewState.LeftStickX;
        case 3:
            return NewState.LeftStickX;
    }
    return 0;
}

int16 CPad::GetPedWalkUpDown()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
        case 0:
            return NewState.LeftStickY;
        case 1:
            return NewState.LeftStickY;
        case 2:
            return NewState.LeftStickY;
        case 3:
            return NewState.LeftStickY;
    }
    return 0;
}

bool CPad::GetLookLeft()
{
    if (DisablePlayerControls)
        return false;

    if (LeftShoulder2JustDown())
        return false;
    if (RightShoulder2JustUp())
        return false;

    return NewState.LeftShoulder2 && !NewState.RightShoulder2;
}

bool CPad::GetLookRight()
{
    if (DisablePlayerControls)
        return false;

    if (RightShoulder2JustDown())
        return false;
    if (LeftShoulder2JustUp())
        return false;

    return NewState.RightShoulder2 && !NewState.LeftShoulder2;
}

bool CPad::GetLookBehindForCar()
{
    if (DisablePlayerControls)
        return false;

    bool bLeft = NewState.LeftShoulder2 || OldState.LeftShoulder2;
    bool bRight = NewState.RightShoulder2 || OldState.RightShoulder2;
    return bLeft && bRight;
}

bool CPad::GetLookBehindForPed()
{
    if (DisablePlayerControls)
        return false;

    return NewState.ShockButtonR != 0;
}

bool CPad::GetHorn()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
        case 0:
            return NewState.ShockButtonL != 0;
        case 3:
            return NewState.ShockButtonL != 0;
        case 1:
            return NewState.LeftShoulder1 != 0;
        case 2:
            return NewState.RightShoulder1 != 0;
    }
    return false;
}

bool CPad::HornJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
        case 0:
            return ShockButtonLJustDown();
        case 1:
            return LeftShoulder1JustDown();
        case 2:
            return RightShoulder1JustDown();
        case 3:
            return ShockButtonLJustDown();
    }
    return false;
}

bool CPad::GetHydraulicJump()
{
    if (DisablePlayerControls)
        return false;

    return NewState.ShockButtonR != 0;
}

int16 CPad::GetCarGunFired()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
        case 0:
        case 1:
        case 2:
            if (NewState.ButtonCircle)
                return 1;
            if (!bDisablePlayerFireWeaponWithL1 && NewState.LeftShoulder1)
                return 2;
            break;
        case 3:
            if (NewState.RightShoulder1)
                return 1;
            break;
    }
    return 0;
}

int16 CPad::CarGunJustDown()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
        case 0:
        case 1:
        case 2:
            if (NewState.ButtonCircle && !OldState.ButtonCircle)
                return 1;
            if (!bDisablePlayerFireWeaponWithL1 && LeftShoulder1JustDown())
                return 2;
            break;
        case 3:
            if (NewState.RightShoulder1 && !OldState.RightShoulder1)
                return 1;
            break;
    }
    return 0;
}

int16 CPad::GetHandBrake()
{
    // sa-mp: the handbrake still works with the controls disabled
    if (DisablePlayerControls && !pNetGame)
        return 0;

    switch (Mode)
    {
        case 0:
        case 1:
            return NewState.RightShoulder1;
        case 2:
            return NewState.ButtonTriangle;
        case 3:
            return NewState.LeftShoulder1;
    }
    return 0;
}

int16 CPad::GetBrake()
{
    if (DisablePlayerControls)
        return 0;

    switch (Mode)
    {
        case 0:
            return NewState.ButtonSquare;
        case 1:
            return NewState.ButtonSquare;
        case 2:
            return NewState.ButtonSquare;
        case 3:
            return NewState.RightStickY * 2 < 0 ? 0 : NewState.RightStickY * 2;
    }
    return 0;
}

bool CPad::GetExitVehicle()
{
    if (DisablePlayerControls || bDisablePlayerEnterCar)
        return false;

    switch (Mode)
    {
        case 0:
            return NewState.ButtonTriangle != 0;
        case 1:
            return NewState.ButtonTriangle != 0;
        case 2:
            return NewState.LeftShoulder1 != 0;
        case 3:
            return NewState.ButtonTriangle != 0;
    }
    return false;
}

bool CPad::ExitVehicleJustDown()
{
    if (DisablePlayerControls || bDisablePlayerEnterCar)
        return false;

    switch (Mode)
    {
        case 0:
        case 1:
        case 3:
            return NewState.ButtonTriangle && !OldState.ButtonTriangle;
        case 2:
            return LeftShoulder1JustDown();
    }
    return false;
}

int32 CPad::GetWeapon(CPlayerPed* pPed)
{
    if (DisablePlayerControls)
        return 0;
    if (bDisablePlayerFireWeapon)
        return 0;

    bool bShoulderPossible = false;
    if (pPed)
    {
        if (pPed->GetPedIntelligence()->GetTaskUseGun())
            bShoulderPossible = true;
        else if (pPed->GetPedIntelligence()->GetTaskActiveSimplest() && pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)
            bShoulderPossible = true;
        else if (pPed->m_pAttachToEntity)
            bShoulderPossible = true;
    }

    if (bDisablePlayerFireWeaponWithL1)
        bShoulderPossible = false;

    int32 Fire = 0;

    switch (Mode)
    {
        case 0:
        case 1:
            Fire = NewState.ButtonCircle;
            if (bShoulderPossible)
                Fire += NewState.LeftShoulder1;
            break;
        case 2:
            Fire = NewState.ButtonCross;
            break;
        case 3:
            Fire = NewState.RightShoulder1;
            break;
    }

    return Fire;
}

bool CPad::WeaponJustDown(CPlayerPed* pPed)
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerFireWeapon)
        return false;

    bool bShoulderPossible = false;
    if (pPed &&
        (pPed->GetPedIntelligence()->GetTaskUseGun() ||
         (pPed->GetPedIntelligence()->GetTaskActiveSimplest() && pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY) ||
         pPed->m_pAttachToEntity))
        bShoulderPossible = true;

    if (bDisablePlayerFireWeaponWithL1)
        bShoulderPossible = false;

    switch (Mode)
    {
        case 0:
        case 1:
            return (ButtonCircleJustDown() || (bShoulderPossible && LeftShoulder1JustDown())) ? 1 : 0;
        case 2:
            return ButtonCrossJustDown();
        case 3:
            return RightShoulder1JustDown();
    }

    return false;
}

int8 CPad::GetMeleeAttack(bool bAllAttacks)
{
    if (DisablePlayerControls)
        return PAD_MELEE_ATTACK_NONE;

    if (NewState.ButtonCircle)
        return PAD_MELEE_ATTACK_CIRCLE;

    if (bAllAttacks)
    {
        if (NewState.ButtonCross)
            return PAD_MELEE_ATTACK_CROSS;
        if (NewState.ButtonSquare)
            return PAD_MELEE_ATTACK_SQUARE;
        if (NewState.ButtonTriangle)
            return PAD_MELEE_ATTACK_TRIANGLE;
    }
    return PAD_MELEE_ATTACK_NONE;
}

int8 CPad::MeleeAttackJustDown(bool bAllAttacks)
{
    if (DisablePlayerControls)
        return PAD_MELEE_ATTACK_NONE;

    if (ButtonCircleJustDown())
        return PAD_MELEE_ATTACK_CIRCLE;

    if (bAllAttacks)
    {
        if (ButtonCrossJustDown())
            return PAD_MELEE_ATTACK_CROSS;
        if (NewState.ButtonSquare)
            return PAD_MELEE_ATTACK_SQUARE;
        if (ButtonTriangleJustDown())
            return PAD_MELEE_ATTACK_TRIANGLE;
    }
    return PAD_MELEE_ATTACK_NONE;
}

// disabled player controls don't block accelerate
int16 CPad::GetAccelerate()
{
    switch (Mode)
    {
        case 0:
            return NewState.ButtonCross;
        case 1:
            return NewState.ButtonCross;
        case 2:
            return NewState.ButtonCross;
        case 3:
            return -NewState.RightStickY * 2 < 0 ? 0 : -NewState.RightStickY * 2;
    }
    return 0;
}

bool CPad::GetAccelerateJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
        case 0:
        case 2:
            return NewState.ButtonCross && !OldState.ButtonCross;
        case 1:
            return ButtonCrossJustDown();
        case 3:
            return RightStickJustMoved();
    }
    return false;
}

bool CPad::CycleCameraModeUpJustDown()
{
    switch (Mode)
    {
        case 0:
        case 2:
        case 3:
            return SelectJustDown();
        case 1:
            return DPadUpJustDown();
    }
    return false;
}

bool CPad::CycleCameraModeDownJustDown()
{
    switch (Mode)
    {
        case 1:
            return DPadDownJustDown();
        case 0:
        case 2:
        case 3:
            return false;
    }
    return false;
}

bool CPad::CycleCameraModeJustDown()
{
    return CycleCameraModeUpJustDown() || CycleCameraModeDownJustDown();
}

bool CPad::NextStationJustUp()
{
    if (DisablePlayerControls)
        return false;

    return DPadUpJustUp();
}

bool CPad::LastStationJustUp()
{
    if (DisablePlayerControls)
        return false;

    return DPadDownJustUp();
}

bool CPad::CycleWeaponLeftJustDown()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerCycleWeapon)
        return false;

    return LeftShoulder2JustDown();
}

bool CPad::CycleWeaponRightJustDown()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerCycleWeapon)
        return false;

    return NewState.RightShoulder2 && !OldState.RightShoulder2;
}

bool CPad::GetTarget()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
        case 0:
        case 1:
        case 2:
            return NewState.RightShoulder1 != 0;
        case 3:
            return NewState.LeftShoulder1 != 0;
    }
    return false;
}

bool CPad::TargetJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
        case 0:
        case 1:
        case 2:
            return NewState.RightShoulder1 && !OldState.RightShoulder1;
        case 3:
            return NewState.LeftShoulder1 && !OldState.LeftShoulder1;
    }
    return false;
}

bool CPad::GetDuck()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerDuck)
        return false;

    return NewState.ShockButtonL != 0;
}

bool CPad::DuckJustDown()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerDuck)
        return false;

    return NewState.ShockButtonL && !OldState.ShockButtonL;
}

bool CPad::GetJump()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerJump)
        return false;

    return NewState.ButtonSquare != 0;
}

bool CPad::JumpJustDown()
{
    if (DisablePlayerControls)
        return false;
    if (bDisablePlayerJump)
        return false;

    return ButtonSquareJustDown();
}

bool CPad::GetSprint()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
        case 0:
            return NewState.ButtonCross != 0;
        case 1:
            return NewState.ButtonCross != 0;
        case 2:
            return NewState.ButtonCircle != 0;
        case 3:
            return NewState.ButtonCross != 0;
    }
    return false;
}

bool CPad::SprintJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
        case 0:
        case 1:
        case 3:
            return NewState.ButtonCross && !OldState.ButtonCross;
        case 2:
            return NewState.ButtonCircle && !OldState.ButtonCircle;
    }
    return false;
}

bool CPad::GetAnaloguePadUp()
{
    static int16 oldfStickY = 0;

    int16 Stick = GetPad(0)->NewState.LeftStickY;
    if (Stick < -PAD_ANALOGUE_PAD_PRESS && oldfStickY >= -PAD_ANALOGUE_PAD_RELEASE)
    {
        oldfStickY = Stick;
        return true;
    }
    oldfStickY = Stick;
    return false;
}

bool CPad::GetAnaloguePadDown()
{
    static int16 oldfStickY = 0;

    int16 Stick = GetPad(0)->NewState.LeftStickY;
    if (Stick > PAD_ANALOGUE_PAD_PRESS && oldfStickY <= PAD_ANALOGUE_PAD_RELEASE)
    {
        oldfStickY = Stick;
        return true;
    }
    oldfStickY = Stick;
    return false;
}

bool CPad::GetAnaloguePadLeft()
{
    static int16 oldfStickX = 0;

    int16 Stick = GetPad(0)->NewState.LeftStickX;
    if (Stick < -PAD_ANALOGUE_PAD_PRESS && oldfStickX >= -PAD_ANALOGUE_PAD_RELEASE)
    {
        oldfStickX = Stick;
        return true;
    }
    oldfStickX = Stick;
    return false;
}

bool CPad::GetAnaloguePadRight()
{
    static int16 oldfStickX = 0;

    int16 Stick = GetPad(0)->NewState.LeftStickX;
    if (Stick > PAD_ANALOGUE_PAD_PRESS && oldfStickX <= PAD_ANALOGUE_PAD_RELEASE)
    {
        oldfStickX = Stick;
        return true;
    }
    oldfStickX = Stick;
    return false;
}

bool CPad::CollectPickupJustDown()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
        case 0:
        case 1:
            return NewState.LeftShoulder1 && !OldState.LeftShoulder1;
        case 2:
            return NewState.ButtonTriangle && !OldState.ButtonTriangle;
        case 3:
            return NewState.ButtonCircle && !OldState.ButtonCircle;
    }
    return false;
}

bool CPad::GetForceCameraBehindPlayer()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
        case 0:
        case 1:
            return NewState.LeftShoulder1 != 0;
        case 2:
            return NewState.ButtonTriangle != 0;
        case 3:
            return NewState.ButtonCircle != 0;
    }
    return false;
}

bool CPad::SniperZoomIn()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
        case 0:
        case 1:
        case 3:
            return (NewState.LeftShoulder2 || NewState.ButtonSquare) ? TRUE : FALSE;
        case 2:
            return NewState.ButtonTriangle != 0;
    }
    return false;
}

bool CPad::SniperZoomOut()
{
    if (DisablePlayerControls)
        return false;

    switch (Mode)
    {
        case 0:
        case 1:
        case 3:
            return (NewState.RightShoulder2 || NewState.ButtonCross) ? TRUE : FALSE;
        case 2:
            return NewState.ButtonSquare != 0;
    }
    return false;
}

int16 CPad::SniperModeLookLeftRight(CPed* pPed)
{
    if (DisablePlayerControls)
        return 0;

    int16 Stick, OtherStick;
    if (bSniperAimWithRightStick)
    {
        Stick = NewState.RightStickX;
        OtherStick = NewState.LeftStickX;
    }
    else
    {
        Stick = NewState.LeftStickX;
        OtherStick = NewState.RightStickX;
    }

    if (!CCamera::m_bUseMouse3rdPerson)
    {
        if (bSniperAllowMovement)
        {
            if (pPed && pPed->m_pAttachToEntity)
            {
                if (CMaths::Abs(OtherStick) > CMaths::Abs(Stick))
                    Stick = OtherStick;
            }
        }
        else
        {
            if (CMaths::Abs(OtherStick) > CMaths::Abs(Stick))
                Stick = OtherStick;
        }
    }

    float fStick = Stick;
    return CMaths::Abs(fStick) > PAD_SNIPER_DEAD_ZONE
               ? (fStick > 0.0f ? (int32)((fStick - PAD_SNIPER_DEAD_ZONE) * PAD_SNIPER_STICK_SCALE) : (int32)((fStick + PAD_SNIPER_DEAD_ZONE) * PAD_SNIPER_STICK_SCALE))
               : 0;
}

int16 CPad::SniperModeLookUpDown(CPed* pPed)
{
    if (DisablePlayerControls)
        return 0;

    int16 Stick, OtherStick;
    if (bSniperAimWithRightStick)
    {
        Stick = NewState.RightStickY;
        OtherStick = NewState.LeftStickY;
    }
    else
    {
        Stick = NewState.LeftStickY;
        OtherStick = NewState.RightStickY;
    }

    if (!CCamera::m_bUseMouse3rdPerson)
    {
        if (bSniperAllowMovement)
        {
            if (pPed && pPed->m_pAttachToEntity)
            {
                if (CMaths::Abs(OtherStick) > CMaths::Abs(Stick))
                    Stick = OtherStick;
            }
        }
        else
        {
            if (CMaths::Abs(OtherStick) > CMaths::Abs(Stick))
                Stick = OtherStick;
        }
    }

    if (bInvertLook4Pad)
        Stick = -Stick;

    float fStick = Stick;
    return CMaths::Abs(fStick) > PAD_SNIPER_DEAD_ZONE
               ? (fStick > 0.0f ? (int32)((fStick - PAD_SNIPER_DEAD_ZONE) * PAD_SNIPER_STICK_SCALE) : (int32)((fStick + PAD_SNIPER_DEAD_ZONE) * PAD_SNIPER_STICK_SCALE))
               : 0;
}

// the stick the ped walks with while aiming in first person, the one SniperModeLookLeftRight doesn't look with, when
// he may move (or the mouse aims) and isn't attached to anything
int16 CPad::SniperModeMoveLeftRight(CPed* pPed)
{
    if (DisablePlayerControls)
        return 0;
    int16 Stick = 0;
    if (bSniperAllowMovement || CCamera::m_bUseMouse3rdPerson)
    {
        if (pPed && pPed->m_pAttachToEntity)
            Stick = 0;
        else if (bSniperAimWithRightStick)
            Stick = NewState.LeftStickX;
        else
            Stick = NewState.RightStickX;
    }
    return Stick;
}

// as SniperModeMoveLeftRight, for SniperModeLookUpDown's axis
int16 CPad::SniperModeMoveUpDown(CPed* pPed)
{
    if (DisablePlayerControls)
        return 0;
    int16 Stick = 0;
    if (bSniperAllowMovement || CCamera::m_bUseMouse3rdPerson)
    {
        if (pPed && pPed->m_pAttachToEntity)
            Stick = 0;
        else if (bSniperAimWithRightStick)
            Stick = NewState.LeftStickY;
        else
            Stick = NewState.RightStickY;
    }
    return Stick;
}

int16 CPad::LookAroundLeftRight()
{
    float StickX = Pads[0].GetRightStickX();

    if (ABS(StickX) > 100.0f && !GetLookBehindForPed())
    {
        if (StickX > 0.0f)
            return (int16)(StickX - 100.0f + 50.0f);
        return (int16)(StickX + 100.0f - 50.0f);
    }

    if (TheCamera.Cams[0].Using3rdPersonMouseCam() && ABS(StickX) > 50.0f)
    {
        if (StickX > 0.0f)
            return (int16)((StickX - 50.0f) * 0.5f);
        return (int16)((StickX + 50.0f) * 0.5f);
    }

    return 0;
}

int16 CPad::LookAroundUpDown()
{
    int16 StickY = Pads[0].GetRightStickY();

    if (bInvertLook4Pad)
        StickY = -StickY;

    if (ABS(StickY) > 100 && !GetLookBehindForPed())
    {
        if (StickY > 0)
            return StickY - 50;
        return StickY + 50;
    }

    if (TheCamera.Cams[0].Using3rdPersonMouseCam() && ABS(StickY) > 50)
    {
        if (StickY > 0)
            return (int16)((StickY - 50) * 0.5f);
        return (int16)((StickY + 50) * 0.5f);
    }

    return 0;
}

int16 CPad::AimWeaponLeftRight(CPed* pPed)
{
    if (DisablePlayerControls)
        return 0;

    int16 RightStick = NewState.RightStickX;
    int16 LeftStick = NewState.LeftStickX;

    if (!CCamera::m_bUseMouse3rdPerson && pPed && (pPed->m_pAttachToEntity || (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver != pPed)))
    {
        float fLeft = fabs((float)LeftStick);
        float fRight = fabs((float)RightStick);
        if (fLeft > fRight)
            RightStick = LeftStick;
    }

    return RightStick;
}

int16 CPad::AimWeaponUpDown(CPed* pPed)
{
    if (DisablePlayerControls)
        return 0;

    int16 RightStick = NewState.RightStickY;
    int16 LeftStick = NewState.LeftStickY;

    if (!CCamera::m_bUseMouse3rdPerson && pPed && (pPed->m_pAttachToEntity || (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver != pPed)))
    {
        float fLeft = fabs((float)LeftStick);
        float fRight = fabs((float)RightStick);
        if (fLeft > fRight)
            RightStick = LeftStick;
    }

    if (bInvertLook4Pad)
        RightStick = -RightStick;

    return RightStick;
}

int32* CPad::EditCodesForControls(int32* pRwKeyCode, int32 MaxCodeLength)
{
    int32 Key;
    *pRwKeyCode = rsNULL;

    for (Key = 0; Key < 255; Key++)
    {
        // not GetKeyJustDown: its char parameter would truncate the int counter
        if (NewKeyState.kAscii[Key] && !OldKeyState.kAscii[Key])
            *pRwKeyCode = Key;
    }

    int FunctionKeyCheck;
    for (FunctionKeyCheck = 0; FunctionKeyCheck < 12; FunctionKeyCheck++)
    {
        if (NewKeyState.kFunc[FunctionKeyCheck] && !OldKeyState.kFunc[FunctionKeyCheck])
            *pRwKeyCode = rsF1 + FunctionKeyCheck;
    }

    if (NewKeyState.kESC && !OldKeyState.kESC)
        *pRwKeyCode = rsESC;
    if (NewKeyState.kINS && !OldKeyState.kINS)
        *pRwKeyCode = rsINS;
    if (NewKeyState.kDEL && !OldKeyState.kDEL)
        *pRwKeyCode = rsDEL;
    if (NewKeyState.kHOME && !OldKeyState.kHOME)
        *pRwKeyCode = rsHOME;
    if (NewKeyState.kEND && !OldKeyState.kEND)
        *pRwKeyCode = rsEND;
    if (NewKeyState.kPGUP && !OldKeyState.kPGUP)
        *pRwKeyCode = rsPGUP;
    if (NewKeyState.kPGDN && !OldKeyState.kPGDN)
        *pRwKeyCode = rsPGDN;
    if (NewKeyState.kUP && !OldKeyState.kUP)
        *pRwKeyCode = rsUP;
    if (NewKeyState.kDOWN && !OldKeyState.kDOWN)
        *pRwKeyCode = rsDOWN;
    if (NewKeyState.kLEFT && !OldKeyState.kLEFT)
        *pRwKeyCode = rsLEFT;
    if (NewKeyState.kRIGHT && !OldKeyState.kRIGHT)
        *pRwKeyCode = rsRIGHT;
    if (NewKeyState.kSCROLL_LOCK && !OldKeyState.kSCROLL_LOCK)
        *pRwKeyCode = rsSCROLL_LOCK;
    if (NewKeyState.kPAUSE_BREAK && !OldKeyState.kPAUSE_BREAK)
        *pRwKeyCode = rsPAUSE_BREAK;
    if (NewKeyState.kNUMPAD_NUMLOCK && !OldKeyState.kNUMPAD_NUMLOCK)
        *pRwKeyCode = rsNUMLOCK;
    if (NewKeyState.kNUMPAD_DIVIDE && !OldKeyState.kNUMPAD_DIVIDE)
        *pRwKeyCode = rsNUMPAD_FRW_SLASH;
    if (NewKeyState.kNUMPAD_TIMES && !OldKeyState.kNUMPAD_TIMES)
        *pRwKeyCode = rsNUMPAD_STAR;
    if (NewKeyState.kNUMPAD_MINUS && !OldKeyState.kNUMPAD_MINUS)
        *pRwKeyCode = rsNUMPAD_MINUS;
    if (NewKeyState.kNUMPAD_PLUS && !OldKeyState.kNUMPAD_PLUS)
        *pRwKeyCode = rsNUMPAD_PLUS_SIGN;
    if (NewKeyState.kNUMPAD_ENTER && !OldKeyState.kNUMPAD_ENTER)
        *pRwKeyCode = rsNUMPAD_ENTER;
    if (NewKeyState.kNUMPAD_DOT && !OldKeyState.kNUMPAD_DOT)
        *pRwKeyCode = rsNUMPAD_DOT;
    if (NewKeyState.kNUMPAD_ONE && !OldKeyState.kNUMPAD_ONE)
        *pRwKeyCode = rsNUMPAD_ONE;
    if (NewKeyState.kNUMPAD_TWO && !OldKeyState.kNUMPAD_TWO)
        *pRwKeyCode = rsNUMPAD_TWO;
    if (NewKeyState.kNUMPAD_THREE && !OldKeyState.kNUMPAD_THREE)
        *pRwKeyCode = rsNUMPAD_THREE;
    if (NewKeyState.kNUMPAD_FOUR && !OldKeyState.kNUMPAD_FOUR)
        *pRwKeyCode = rsNUMPAD_FOUR;
    if (NewKeyState.kNUMPAD_FIVE && !OldKeyState.kNUMPAD_FIVE)
        *pRwKeyCode = rsNUMPAD_FIVE;
    if (NewKeyState.kNUMPAD_SIX && !OldKeyState.kNUMPAD_SIX)
        *pRwKeyCode = rsNUMPAD_SIX;
    if (NewKeyState.kNUMPAD_SEVEN && !OldKeyState.kNUMPAD_SEVEN)
        *pRwKeyCode = rsNUMPAD_SEVEN;
    if (NewKeyState.kNUMPAD_EIGHT && !OldKeyState.kNUMPAD_EIGHT)
        *pRwKeyCode = rsNUMPAD_EIGHT;
    if (NewKeyState.kNUMPAD_NINE && !OldKeyState.kNUMPAD_NINE)
        *pRwKeyCode = rsNUMPAD_NINE;
    if (NewKeyState.kNUMPAD_ZERO && !OldKeyState.kNUMPAD_ZERO)
        *pRwKeyCode = rsNUMPAD_ZERO;
    if (NewKeyState.kBACKSP && !OldKeyState.kBACKSP)
        *pRwKeyCode = rsBACKSP;
    if (NewKeyState.kTAB && !OldKeyState.kTAB)
        *pRwKeyCode = rsTAB;
    if (NewKeyState.kCAPSLK && !OldKeyState.kCAPSLK)
        *pRwKeyCode = rsCAPSLK;
    if (NewKeyState.kENTER && !OldKeyState.kENTER)
        *pRwKeyCode = rsENTER;
    if (NewKeyState.kLSHIFT && !OldKeyState.kLSHIFT)
        *pRwKeyCode = rsLSHIFT;
    if (NewKeyState.k98_SHIFT && !OldKeyState.k98_SHIFT)
        *pRwKeyCode = rsSHIFT;
    if (NewKeyState.kRSHIFT && !OldKeyState.kRSHIFT)
        *pRwKeyCode = rsRSHIFT;
    if (NewKeyState.kLCTRL && !OldKeyState.kLCTRL)
        *pRwKeyCode = rsLCTRL;
    if (NewKeyState.kRCTRL && !OldKeyState.kRCTRL)
        *pRwKeyCode = rsRCTRL;
    if (NewKeyState.kLALT && !OldKeyState.kLALT)
        *pRwKeyCode = rsLALT;
    if (NewKeyState.kRALT && !OldKeyState.kRALT)
        *pRwKeyCode = rsRALT;
    if (NewKeyState.kLEFT_WINDOW_KEY && !OldKeyState.kLEFT_WINDOW_KEY)
        *pRwKeyCode = rsLEFT_WINDOW_KEY;
    if (NewKeyState.kRIGHT_WINDOW_KEY && !OldKeyState.kRIGHT_WINDOW_KEY)
        *pRwKeyCode = rsRIGHT_WINDOW_KEY;
    if (NewKeyState.kWINDOW_RIGHT_CLICK_KEY && !OldKeyState.kWINDOW_RIGHT_CLICK_KEY)
        *pRwKeyCode = rsRIGHT_CLICK_MENU;

    return pRwKeyCode;
}

void CPad::Clear(bool bOkToClearTheDisableFlag, bool bReinit)
{
    ClearPad(bOkToClearTheDisableFlag, bReinit);

    NewKeyState.Clear();
    OldKeyState.Clear();
    TempKeyState.Clear();

    NewMouseControllerState.Clear();
    OldMouseControllerState.Clear();
    PCTempMouseControllerState.Clear();
}

void CPad::ClearPad(bool bOkToClearTheDisableFlag, bool bReinit)
{
    NewState.Clear();
    OldState.Clear();
    PCTempKeyState.Clear();
    PCTempJoyState.Clear();
    PCTempMouseState.Clear();

    if (bReinit)
        Phase = PAD_PHASE_START;

    ShakeFreq = 0;
    ShakeDur = 0;

    for (int32 C = 0; C < PAD_DRUNK_BUFFER_SIZE; C++)
        SteeringLeftRightBuffer[C] = 0;
    DrunkDrivingBufferUsed = 0;

    if (bOkToClearTheDisableFlag)
    {
        DisablePlayerControls = 0;
        bDisablePlayerEnterCar = false;
        bDisablePlayerDuck = false;
        bDisablePlayerFireWeapon = false;
        bDisablePlayerFireWeaponWithL1 = false;
        bDisablePlayerCycleWeapon = false;
        bDisablePlayerJump = false;
    }

    JustOutOfFrontEnd = 0;
    bApplyBrakes = false;

    for (int32 C = 0; C < PAD_HORN_HISTORY_SIZE; C++)
        HornHistory[C] = 0;
    HornHistoryIndex = 0;

    AverageWeapon = 0;
    AverageEntries = 0;
    LastTimeTouched = 0;
    NoShakeBeforeThis = 0;
    NoShakeFreq = 0;
}

void CPad::ClearMouseHistory()
{
    PCTempMouseControllerState.Clear();
    NewMouseControllerState.Clear();
    OldMouseControllerState.Clear();
}

void CPad::Update(int16 PadNum)
{
    ZoneScopedN("CPad::Update");
    OldState = NewState;
    NewState = ReconcileTwoControllersInput(PCTempKeyState, PCTempJoyState);
    NewState = ReconcileTwoControllersInput(PCTempMouseState, NewState);
    PCTempJoyState.Clear();
    PCTempKeyState.Clear();
    PCTempMouseState.Clear();

    if (NewState.CheckForInput())
        LastTimeTouched = CTimer::GetTimeInMilliseconds();

    HornHistoryIndex++;
    if (HornHistoryIndex >= PAD_HORN_HISTORY_SIZE)
        HornHistoryIndex = 0;

    HornHistory[HornHistoryIndex] = GetHorn();

    // shifted once per 30 Hz tick, so the drunk steering delay lasts as at 30 fps
    for (uint32 nTick = 0; nTick < CTimer::GetTicks30() && nTick < PAD_DRUNK_BUFFER_SIZE; nTick++)
    {
        for (int32 C = PAD_DRUNK_BUFFER_SIZE - 1; C > 0; C--)
            SteeringLeftRightBuffer[C] = SteeringLeftRightBuffer[C - 1];
    }

    if (JustOutOfFrontEnd)
        JustOutOfFrontEnd--;
}

CPad::CPad()
{
    // remote players' pads come and go while we play
    ClearPad(true, true);
    Mode = 0;
}

void CPad::Initialise()
{
    for (int32 C = 0; C < MAX_PADS; C++)
    {
        Pads[C].Clear(true, true);
        Pads[C].Mode = 0;
    }

    SetMapPadOneToPadTwo(false);
}

void CPad::UpdatePads()
{
    ZoneScopedN("CPad::UpdatePads");
    const bool bNewMouse = Pads[0].UpdateMouse();
    CapturePad(0);

    CBinds::Update(Pads[0].NewMouseControllerState, bNewMouse, ControlsManager.m_NewJoyState);
    // sa-mp: the chat, dialogs and class selection keep the keyboard from the pad
    ControlsManager.AffectPad(!gbPadKeyboardDisabled);

    Pads[0].Update(0);
    Pads[1].Update(1);

    OldKeyState = NewKeyState;
    NewKeyState = TempKeyState;
}
