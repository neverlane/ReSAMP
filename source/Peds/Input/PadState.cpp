#include "PadState.h"

#include "../../App/App.h"
#include "../../App/Skeleton.h"
#include "../../FrontEnd/Frontend.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../../World/Camera/Camera.h"
#include "ControllerConfig.h"
#include "Pad.h"

#include <math.h>

// a key goes into CPad::TempKeyState, and with pad one mapped to pad two the letter keys drive pad two's
// PCTempKeyState
static RsEventStatus HandleKeyDown(RsKeyStatus* pKeyStatus)
{
    CPad* pad1 = CPad::GetPad(1);
    int32 c = pKeyStatus->keyCharCode;

    if (c != rsNULL)
    {
        switch (c)
        {
            case rsESC:
                CPad::TempKeyState.kESC = 255;
                break;
            case rsINS:
                CPad::TempKeyState.kINS = 255;
                break;
            case rsDEL:
                CPad::TempKeyState.kDEL = 255;
                break;
            case rsHOME:
                CPad::TempKeyState.kHOME = 255;
                break;
            case rsEND:
                CPad::TempKeyState.kEND = 255;
                break;
            case rsPGUP:
                CPad::TempKeyState.kPGUP = 255;
                break;
            case rsPGDN:
                CPad::TempKeyState.kPGDN = 255;
                break;
            case rsUP:
                CPad::TempKeyState.kUP = 255;
                break;
            case rsDOWN:
                CPad::TempKeyState.kDOWN = 255;
                break;
            case rsLEFT:
                CPad::TempKeyState.kLEFT = 255;
                break;
            case rsRIGHT:
                CPad::TempKeyState.kRIGHT = 255;
                break;
            case rsNUMLOCK:
                CPad::TempKeyState.kNUMPAD_NUMLOCK = 255;
                break;
            case rsNUMPAD_DOT:
                CPad::TempKeyState.kNUMPAD_DOT = 255;
                break;
            case rsNUMPAD_ONE:
                CPad::TempKeyState.kNUMPAD_ONE = 255;
                break;
            case rsNUMPAD_TWO:
                CPad::TempKeyState.kNUMPAD_TWO = 255;
                break;
            case rsNUMPAD_THREE:
                CPad::TempKeyState.kNUMPAD_THREE = 255;
                break;
            case rsNUMPAD_FOUR:
                CPad::TempKeyState.kNUMPAD_FOUR = 255;
                break;
            case rsNUMPAD_FIVE:
                CPad::TempKeyState.kNUMPAD_FIVE = 255;
                break;
            case rsNUMPAD_SIX:
                CPad::TempKeyState.kNUMPAD_SIX = 255;
                break;
            case rsNUMPAD_SEVEN:
                CPad::TempKeyState.kNUMPAD_SEVEN = 255;
                break;
            case rsNUMPAD_EIGHT:
                CPad::TempKeyState.kNUMPAD_EIGHT = 255;
                break;
            case rsNUMPAD_NINE:
                CPad::TempKeyState.kNUMPAD_NINE = 255;
                break;
            case rsNUMPAD_ZERO:
                CPad::TempKeyState.kNUMPAD_ZERO = 255;
                break;
            case rsNUMPAD_FRW_SLASH:
                CPad::TempKeyState.kNUMPAD_DIVIDE = 255;
                break;
            case rsNUMPAD_STAR:
                CPad::TempKeyState.kNUMPAD_TIMES = 255;
                break;
            case rsNUMPAD_MINUS:
                CPad::TempKeyState.kNUMPAD_MINUS = 255;
                break;
            case rsNUMPAD_ENTER:
                CPad::TempKeyState.kNUMPAD_ENTER = 255;
                break;
            case rsNUMPAD_PLUS_SIGN:
                CPad::TempKeyState.kNUMPAD_PLUS = 255;
                break;
            case rsENTER:
                CPad::TempKeyState.kENTER = 255;
                break;
            case rsSCROLL_LOCK:
                CPad::TempKeyState.kSCROLL_LOCK = 255;
                break;
            case rsPAUSE_BREAK:
                CPad::TempKeyState.kPAUSE_BREAK = 255;
                break;
            case rsBACKSP:
                CPad::TempKeyState.kBACKSP = 255;
                break;
            case rsTAB:
                CPad::TempKeyState.kTAB = 255;
                break;
            case rsCAPSLK:
                CPad::TempKeyState.kCAPSLK = 255;
                break;
            case rsLSHIFT:
                CPad::TempKeyState.kLSHIFT = 255;
                break;
            case rsSHIFT:
                CPad::TempKeyState.k98_SHIFT = 255;
                break;
            case rsRSHIFT:
                CPad::TempKeyState.kRSHIFT = 255;
                break;
            case rsLCTRL:
                CPad::TempKeyState.kLCTRL = 255;
                break;
            case rsRCTRL:
                CPad::TempKeyState.kRCTRL = 255;
                break;
            case rsLALT:
                CPad::TempKeyState.kLALT = 255;
                break;
            case rsRALT:
                CPad::TempKeyState.kRALT = 255;
                break;
            case rsLEFT_WINDOW_KEY:
                CPad::TempKeyState.kLEFT_WINDOW_KEY = 255;
                break;
            case rsRIGHT_WINDOW_KEY:
                CPad::TempKeyState.kRIGHT_WINDOW_KEY = 255;
                break;
            case rsRIGHT_CLICK_MENU:
                CPad::TempKeyState.kWINDOW_RIGHT_CLICK_KEY = 255;
                break;
            case rsF1:
            case rsF2:
            case rsF3:
            case rsF4:
            case rsF5:
            case rsF6:
            case rsF7:
            case rsF8:
            case rsF9:
            case rsF10:
            case rsF11:
            case rsF12:
                CPad::TempKeyState.kFunc[c - rsF1] = 255;
                break;
            default:
                if (c < 255)
                    CPad::TempKeyState.kAscii[c] = 255;
                break;
        }

        if (CPad::m_bMapPadOneToPadTwo)
        {
            if (c == 'D')
            {
                pad1->PCTempKeyState.LeftStickX = PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'A')
            {
                pad1->PCTempKeyState.LeftStickX = -PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'W')
            {
                pad1->PCTempKeyState.LeftStickY = PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'S')
            {
                pad1->PCTempKeyState.LeftStickY = -PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'J')
            {
                pad1->PCTempKeyState.RightStickX = PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'G')
            {
                pad1->PCTempKeyState.RightStickX = -PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'Y')
            {
                pad1->PCTempKeyState.RightStickY = PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'H')
            {
                pad1->PCTempKeyState.RightStickY = -PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'Z')
            {
                pad1->PCTempKeyState.LeftShoulder1 = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'X')
            {
                pad1->PCTempKeyState.LeftShoulder2 = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'C')
            {
                pad1->PCTempKeyState.RightShoulder1 = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'V')
            {
                pad1->PCTempKeyState.RightShoulder2 = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'O')
            {
                pad1->PCTempKeyState.DPadUp = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'L')
            {
                pad1->PCTempKeyState.DPadDown = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'K')
            {
                pad1->PCTempKeyState.DPadLeft = 255;
                return rsEVENTPROCESSED;
            }
            if (c == ';')
            {
                pad1->PCTempKeyState.DPadRight = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'B')
            {
                pad1->PCTempKeyState.Start = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'N')
            {
                pad1->PCTempKeyState.Select = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'M')
            {
                pad1->PCTempKeyState.ButtonSquare = 255;
                return rsEVENTPROCESSED;
            }
            if (c == ',')
            {
                pad1->PCTempKeyState.ButtonTriangle = 255;
                return rsEVENTPROCESSED;
            }
            if (c == '.')
            {
                pad1->PCTempKeyState.ButtonCross = 255;
                return rsEVENTPROCESSED;
            }
            if (c == '/')
            {
                pad1->PCTempKeyState.ButtonCircle = 255;
                return rsEVENTPROCESSED;
            }
            if (c == rsRSHIFT)
            {
                pad1->PCTempKeyState.ShockButtonL = 255;
                return rsEVENTPROCESSED;
            }
            if (c == rsRCTRL)
            {
                pad1->PCTempKeyState.ShockButtonR = 255;
                return rsEVENTPROCESSED;
            }
        }
    }

    return rsEVENTPROCESSED;
}

static RsEventStatus HandleKeyUp(RsKeyStatus* pKeyStatus)
{
    CPad* pad1 = CPad::GetPad(1);
    int32 c = pKeyStatus->keyCharCode;

    if (c != rsNULL)
    {
        switch (c)
        {
            case rsESC:
                CPad::TempKeyState.kESC = 0;
                break;
            case rsINS:
                CPad::TempKeyState.kINS = 0;
                break;
            case rsDEL:
                CPad::TempKeyState.kDEL = 0;
                break;
            case rsHOME:
                CPad::TempKeyState.kHOME = 0;
                break;
            case rsEND:
                CPad::TempKeyState.kEND = 0;
                break;
            case rsPGUP:
                CPad::TempKeyState.kPGUP = 0;
                break;
            case rsPGDN:
                CPad::TempKeyState.kPGDN = 0;
                break;
            case rsUP:
                CPad::TempKeyState.kUP = 0;
                break;
            case rsDOWN:
                CPad::TempKeyState.kDOWN = 0;
                break;
            case rsLEFT:
                CPad::TempKeyState.kLEFT = 0;
                break;
            case rsRIGHT:
                CPad::TempKeyState.kRIGHT = 0;
                break;
            case rsNUMLOCK:
                CPad::TempKeyState.kNUMPAD_NUMLOCK = 0;
                break;
            case rsNUMPAD_DOT:
                CPad::TempKeyState.kNUMPAD_DOT = 0;
                break;
            case rsNUMPAD_ONE:
                CPad::TempKeyState.kNUMPAD_ONE = 0;
                break;
            case rsNUMPAD_TWO:
                CPad::TempKeyState.kNUMPAD_TWO = 0;
                break;
            case rsNUMPAD_THREE:
                CPad::TempKeyState.kNUMPAD_THREE = 0;
                break;
            case rsNUMPAD_FOUR:
                CPad::TempKeyState.kNUMPAD_FOUR = 0;
                break;
            case rsNUMPAD_FIVE:
                CPad::TempKeyState.kNUMPAD_FIVE = 0;
                break;
            case rsNUMPAD_SIX:
                CPad::TempKeyState.kNUMPAD_SIX = 0;
                break;
            case rsNUMPAD_SEVEN:
                CPad::TempKeyState.kNUMPAD_SEVEN = 0;
                break;
            case rsNUMPAD_EIGHT:
                CPad::TempKeyState.kNUMPAD_EIGHT = 0;
                break;
            case rsNUMPAD_NINE:
                CPad::TempKeyState.kNUMPAD_NINE = 0;
                break;
            case rsNUMPAD_ZERO:
                CPad::TempKeyState.kNUMPAD_ZERO = 0;
                break;
            case rsNUMPAD_FRW_SLASH:
                CPad::TempKeyState.kNUMPAD_DIVIDE = 0;
                break;
            case rsNUMPAD_STAR:
                CPad::TempKeyState.kNUMPAD_TIMES = 0;
                break;
            case rsNUMPAD_MINUS:
                CPad::TempKeyState.kNUMPAD_MINUS = 0;
                break;
            case rsNUMPAD_ENTER:
                CPad::TempKeyState.kNUMPAD_ENTER = 0;
                break;
            case rsNUMPAD_PLUS_SIGN:
                CPad::TempKeyState.kNUMPAD_PLUS = 0;
                break;
            case rsENTER:
                CPad::TempKeyState.kENTER = 0;
                break;
            case rsSCROLL_LOCK:
                CPad::TempKeyState.kSCROLL_LOCK = 0;
                break;
            case rsPAUSE_BREAK:
                CPad::TempKeyState.kPAUSE_BREAK = 0;
                break;
            case rsBACKSP:
                CPad::TempKeyState.kBACKSP = 0;
                break;
            case rsTAB:
                CPad::TempKeyState.kTAB = 0;
                break;
            case rsCAPSLK:
                CPad::TempKeyState.kCAPSLK = 0;
                break;
            case rsLSHIFT:
                CPad::TempKeyState.kLSHIFT = 0;
                break;
            case rsSHIFT:
                CPad::TempKeyState.k98_SHIFT = 0;
                break;
            case rsRSHIFT:
                CPad::TempKeyState.kRSHIFT = 0;
                break;
            case rsLCTRL:
                CPad::TempKeyState.kLCTRL = 0;
                break;
            case rsRCTRL:
                CPad::TempKeyState.kRCTRL = 0;
                break;
            case rsLALT:
                CPad::TempKeyState.kLALT = 0;
                break;
            case rsRALT:
                CPad::TempKeyState.kRALT = 0;
                break;
            case rsLEFT_WINDOW_KEY:
                CPad::TempKeyState.kLEFT_WINDOW_KEY = 0;
                break;
            case rsRIGHT_WINDOW_KEY:
                CPad::TempKeyState.kRIGHT_WINDOW_KEY = 0;
                break;
            case rsRIGHT_CLICK_MENU:
                CPad::TempKeyState.kWINDOW_RIGHT_CLICK_KEY = 0;
                break;
            case rsF1:
            case rsF2:
            case rsF3:
            case rsF4:
            case rsF5:
            case rsF6:
            case rsF7:
            case rsF8:
            case rsF9:
            case rsF10:
            case rsF11:
            case rsF12:
                CPad::TempKeyState.kFunc[c - rsF1] = 0;
                break;
            default:
                if (c < 255)
                    CPad::TempKeyState.kAscii[c] = 0;
                break;
        }

        if (CPad::m_bMapPadOneToPadTwo)
        {
            if (c == 'D')
            {
                pad1->PCTempKeyState.LeftStickX = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'A')
            {
                pad1->PCTempKeyState.LeftStickX = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'W')
            {
                pad1->PCTempKeyState.LeftStickY = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'S')
            {
                pad1->PCTempKeyState.LeftStickY = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'J')
            {
                pad1->PCTempKeyState.RightStickX = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'G')
            {
                pad1->PCTempKeyState.RightStickX = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'Y')
            {
                pad1->PCTempKeyState.RightStickY = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'H')
            {
                pad1->PCTempKeyState.RightStickY = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'Z')
            {
                pad1->PCTempKeyState.LeftShoulder1 = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'X')
            {
                pad1->PCTempKeyState.LeftShoulder2 = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'C')
            {
                pad1->PCTempKeyState.RightShoulder1 = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'V')
            {
                pad1->PCTempKeyState.RightShoulder2 = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'O')
            {
                pad1->PCTempKeyState.DPadUp = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'L')
            {
                pad1->PCTempKeyState.DPadDown = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'K')
            {
                pad1->PCTempKeyState.DPadLeft = 0;
                return rsEVENTPROCESSED;
            }
            if (c == ';')
            {
                pad1->PCTempKeyState.DPadRight = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'B')
            {
                pad1->PCTempKeyState.Start = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'N')
            {
                pad1->PCTempKeyState.Select = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'M')
            {
                pad1->PCTempKeyState.ButtonSquare = 0;
                return rsEVENTPROCESSED;
            }
            if (c == ',')
            {
                pad1->PCTempKeyState.ButtonTriangle = 0;
                return rsEVENTPROCESSED;
            }
            if (c == '.')
            {
                pad1->PCTempKeyState.ButtonCross = 0;
                return rsEVENTPROCESSED;
            }
            if (c == '/')
            {
                pad1->PCTempKeyState.ButtonCircle = 0;
                return rsEVENTPROCESSED;
            }
            if (c == rsRSHIFT)
            {
                pad1->PCTempKeyState.ShockButtonL = 0;
                return rsEVENTPROCESSED;
            }
            if (c == rsRCTRL)
            {
                pad1->PCTempKeyState.ShockButtonR = 0;
                return rsEVENTPROCESSED;
            }
        }
    }

    return rsEVENTPROCESSED;
}

static RsEventStatus KeyboardHandler(RsEvent event, void* param)
{
    switch (event)
    {
        case rsKEYDOWN:
            return HandleKeyDown((RsKeyStatus*)param);

        case rsKEYUP:
            return HandleKeyUp((RsKeyStatus*)param);

        default:
            return rsEVENTNOTPROCESSED;
    }
}

// a button goes straight to the controller state unless the menu is up or pad one is mapped to pad two
static RsEventStatus HandlePadButtonDown(int32* pPadID)
{
    bool UsingDebugPad = false;
    int32 PadID;
    eJOY_BUTTONS JoyButtonPressed;
    int32 ButtonNum;

    PadID = *pPadID;
    CPad::GetPad(PadID);

    if (CPad::m_bMapPadOneToPadTwo)
        PadID = 1;
    else
        PadID = 0;

    if (CPad::m_bMapPadOneToPadTwo)
        UsingDebugPad = true;

    ControlsManager.UpdateJoyButtonState(PadID);

    for (ButtonNum = 0; ButtonNum < 16; ButtonNum++)
    {
        JoyButtonPressed = NO_JOYBUTTONS;
        if (ControlsManager.m_arrJoyButtonState[ButtonNum] == true)
            JoyButtonPressed = (eJOY_BUTTONS)(ButtonNum + 1);

        if (!FrontEndMenuManager.m_field5c && !UsingDebugPad)
            ControlsManager.AffectControllerStateOn_ButtonDown(JoyButtonPressed, JOY_STICK);
        else
            ControlsManager.UpdateJoyInConfigMenus_ButtonDown(JoyButtonPressed, PadID);
    }

    return rsEVENTPROCESSED;
}

// as HandlePadButtonDown, and none of it during a fixed or fly-by camera
static RsEventStatus HandlePadButtonUp(int32* pPadID)
{
    bool UsingDebugPad = false;
    bool InCutScene = false;
    int32 PadID;
    eJOY_BUTTONS JoyButtonReleased;
    int32 ButtonNum;

    PadID = *pPadID;
    CPad::GetPad(PadID);

    if (CPad::m_bMapPadOneToPadTwo)
        PadID = 1;
    else
        PadID = 0;

    if (CPad::m_bMapPadOneToPadTwo)
        UsingDebugPad = true;

    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FIXED)
        InCutScene = true;

    ControlsManager.UpdateJoyButtonState(PadID);

    for (ButtonNum = 1; ButtonNum < 16; ButtonNum++)
    {
        JoyButtonReleased = NO_JOYBUTTONS;
        if (ControlsManager.m_arrJoyButtonState[ButtonNum] == false)
            JoyButtonReleased = (eJOY_BUTTONS)(ButtonNum + 1);

        if (!FrontEndMenuManager.m_field5c && !UsingDebugPad && !InCutScene)
            ControlsManager.AffectControllerStateOn_ButtonUp(JoyButtonReleased, JOY_STICK);
        else
            ControlsManager.UpdateJoyInConfigMenus_ButtonUp(JoyButtonReleased, PadID);
    }

    return rsEVENTPROCESSED;
}

static RsEventStatus PadHandler(RsEvent event, void* param)
{
    switch (event)
    {
        case rsPADBUTTONDOWN:
        {
            return HandlePadButtonDown((int32*)param);
        }

        case rsPADBUTTONUP:
        {
            return HandlePadButtonUp((int32*)param);
        }

        default:
        {
            return rsEVENTNOTPROCESSED;
        }
    }
}

static float padX2;
static float padY2;
static float padX1;
static float padY1;

int CapturePad(unsigned int padID)
{
    JoyState state;

    if (!ReadPad(padID, &state))
        return 0;

    if (ControlsManager.m_bJoyJustInitialised == true)
    {
        ControlsManager.m_OldJoyState = state;
        ControlsManager.m_NewJoyState = state;
        ControlsManager.m_bJoyJustInitialised = false;
    }
    else
    {
        ControlsManager.m_OldJoyState = ControlsManager.m_NewJoyState;
        ControlsManager.m_NewJoyState = state;
    }

    RsPadEventHandler(rsPADBUTTONUP, &padID);

    padX1 = state.lX * 0.0005f;
    padY1 = state.lY * 0.0005f;

    uint32 pov = state.rgdwPOV[0];

    if ((uint16)pov != 0xffff)
    {
        float degrees = pov * 0.01f;
        float angle = degrees * 0.017453292f;

        padX1 = sinf(angle);
        padY1 = cosf(angle) * -1.0f;
    }

    if (AllValidWinJoys.JoyStickNum[padID].bZRotPresent && AllValidWinJoys.JoyStickNum[padID].bZAxisPresent)
    {
        padX2 = state.lZ * 0.0005f;
        padY2 = state.lRz * 0.0005f;
    }

    padID = CPad::GetMapPadOneToPadTwo() != 0;

    RsPadEventHandler(rsPADBUTTONUP, &padID);
    RsPadEventHandler(rsPADBUTTONDOWN, &padID);

    padID = CPad::GetMapPadOneToPadTwo() != 0;

    CPad* pPad = CPad::GetPad(padID);

    if (fabs(padX1) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyLeftXInvert)
        {
            padX1 = -padX1;
        }

        if (!FrontEndMenuManager.m_PrefsJoyLeftAxisInvert)
        {
            pPad->PCTempJoyState.LeftStickX = padX1 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.LeftStickY = padX1 * PAD_STICK_RANGE;
        }
    }

    if (fabs(padY1) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyLeftYInvert)
        {
            padY1 = -padY1;
        }

        if (!FrontEndMenuManager.m_PrefsJoyLeftAxisInvert)
        {
            pPad->PCTempJoyState.LeftStickY = padY1 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.LeftStickX = padY1 * PAD_STICK_RANGE;
        }
    }

    if (fabs(padX2) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyRightXInvert)
        {
            padX2 = -padX2;
        }

        if (!FrontEndMenuManager.m_PrefsJoyRightAxisInvert)
        {
            pPad->PCTempJoyState.RightStickX = padX2 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.RightStickY = padX2 * PAD_STICK_RANGE;
        }
    }

    if (fabs(padY2) > 0.3f)
    {
        if (FrontEndMenuManager.m_PrefsJoyRightYInvert)
        {
            padY2 = -padY2;
        }

        if (!FrontEndMenuManager.m_PrefsJoyRightAxisInvert)
        {
            pPad->PCTempJoyState.RightStickY = padY2 * PAD_STICK_RANGE;
        }
        else
        {
            pPad->PCTempJoyState.RightStickX = padY2 * PAD_STICK_RANGE;
        }
    }

    return 0;
}

rw::bool32 AttachInputDevices()
{
    RsInputDeviceAttach(rsKEYBOARD, KeyboardHandler);
    RsInputDeviceAttach(rsPAD, PadHandler);

    return TRUE;
}
