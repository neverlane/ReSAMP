// what is left of renderware's skeleton: the app's globals and events, the engine's start and end
#pragma once

enum RsInputDeviceType
{
    rsKEYBOARD,
    rsPAD,
};

enum RsEventStatus
{
    rsEVENTERROR,
    rsEVENTPROCESSED,
    rsEVENTNOTPROCESSED,
};

enum RsEvent
{
    rsCAMERASIZE,
    rsINPUTDEVICEATTACH,
    rsPLUGINATTACH,
    rsRWINITIALIZE,
    rsRWTERMINATE,
    rsINITIALIZE,
    rsTERMINATE,
    rsIDLE,
    rsKEYDOWN,
    rsKEYUP,
    rsQUITAPP,
    rsPADBUTTONDOWN,
    rsPADBUTTONUP,
};

typedef RsEventStatus (*RsInputEventHandler)(RsEvent, void*);

struct RsInputDevice
{
    rw::bool32 used;
    RsInputEventHandler inputEventHandler;
};

struct RsGlobalType
{
    const char* appName;
    int32 screenWidth; // set by RsSetScreenSize
    int32 screenHeight;
    int32 maxFPS;
    rw::bool32 quit;
    void* ps; // the platform's globals (psGlobalType)
    RsInputDevice keyboard;
    RsInputDevice pad;
};

extern RsGlobalType RsGlobal;

// the low level renderer's copy too
void RsSetScreenSize(int32 width, int32 height);

enum RsKeyCodes
{
    rsESC = 1000,
    rsF1,
    rsF2,
    rsF3,
    rsF4,
    rsF5,
    rsF6,
    rsF7,
    rsF8,
    rsF9,
    rsF10,
    rsF11,
    rsF12,
    rsINS,
    rsDEL,
    rsHOME,
    rsEND,
    rsPGUP,
    rsPGDN,
    rsUP,
    rsDOWN,
    rsLEFT,
    rsRIGHT,
    rsNUMPAD_FRW_SLASH,
    rsNUMPAD_STAR,
    rsNUMPAD_PLUS_SIGN,
    rsNUMPAD_MINUS,
    rsNUMPAD_DOT,
    rsNUMPAD_ONE,
    rsNUMPAD_TWO,
    rsNUMPAD_THREE,
    rsNUMPAD_FOUR,
    rsNUMPAD_FIVE,
    rsNUMLOCK,
    rsNUMPAD_SIX,
    rsNUMPAD_SEVEN,
    rsNUMPAD_EIGHT,
    rsNUMPAD_NINE,
    rsNUMPAD_ZERO,
    rsNUMPAD_ENTER,
    rsSCROLL_LOCK,
    rsPAUSE_BREAK,
    rsBACKSP,
    rsTAB,
    rsCAPSLK,
    rsENTER,
    rsLSHIFT,
    rsRSHIFT,
    rsSHIFT,
    rsLCTRL,
    rsRCTRL,
    rsLALT,
    rsRALT,
    rsLEFT_WINDOW_KEY,
    rsRIGHT_WINDOW_KEY,
    rsRIGHT_CLICK_MENU,
    rsNULL,
};

struct RsKeyStatus
{
    int32 keyCharCode;
};

RsEventStatus RsEventHandler(RsEvent event, void* param);
// defined in Frame.cpp
RsEventStatus AppEventHandler(RsEvent event, void* param);

rw::bool32 RsInputDeviceAttach(RsInputDeviceType inputDevice, RsInputEventHandler inputEventHandler);
RsEventStatus RsKeyboardEventHandler(RsEvent event, void* param);
RsEventStatus RsPadEventHandler(RsEvent event, void* param);

rw::bool32 RsRwInitialize(void* displayID);
void RsRwTerminate();

// main.cpp
rw::bool32 RsInitialize();
rw::bool32 RsCameraBeginUpdate(rw::Camera* camera);
void RsCameraShowRaster(rw::Camera* camera);
rw::Image* RsGrabScreen(rw::Camera* camera);

// Window.cpp
rw::bool32 RsSelectDevice();

// Input.cpp
void RsMouseSetPos(rw::V2d* pos);
// sa-mp: its cursor modes turn RsMouseSetPos into a ret (0x6194a0)
extern bool gbMouseSetPosDisabled;
