#pragma once

#include "../Core/_types.h"

#define NUM_ONSCREEN_TIMERS 1
#define NUM_ONSCREEN_COUNTERS 4
#define ONSCREEN_TEXT_KEY_LENGTH 10
#define ONSCREEN_STRING_LENGTH 42
#define ONSCREEN_TIMER_BEEP_SECS 12 // a countdown beeps under this many seconds left

enum
{
    COUNTER_DISPLAY_NUMBER,
    COUNTER_DISPLAY_BAR,
    COUNTER_DISPLAY_NUMBER_NUMBER,
};

class COnscreenCounterEntry
{
public:
    uint32 CounterIndex;
    uint32 CounterIndex2;
    char CounterTextKey[ONSCREEN_TEXT_KEY_LENGTH];
    uint16 CounterDisplayMethod;
    char CounterString[ONSCREEN_STRING_LENGTH];
    bool Counter;
    bool bFlashWhenFirstDisplayed;
    uint8 ColourID;

    void ProcessForDisplayCounter();
};

class COnscreenTimerEntry
{
public:
    uint32 ClockIndex;
    char ClockTextKey[ONSCREEN_TEXT_KEY_LENGTH];
    char ClockString[ONSCREEN_STRING_LENGTH];
    bool Clock;
    bool bCountDown;
    uint32 SecsToStartBeeping;

    void ProcessForDisplayClock();
    void Process();
};

// the script's onscreen clock and counters, showing global variables
class COnscreenTimer
{
public:
    COnscreenTimerEntry TimerEntry[NUM_ONSCREEN_TIMERS];
    COnscreenCounterEntry CounterEntry[NUM_ONSCREEN_COUNTERS];
    bool ClockOrCountersToDisplay;
    bool FreezeTimers;

    void Init();
    void ProcessForDisplay();
    void Process();
    void AddClock(uint32 NewClockIndex, const char* pTextKey, bool bCountdown);
    void AddCounter(uint32 NewCounterIndex, uint16 DisplayMethod, const char* pTextKey, uint16 CounterSlot);
    void ClearClock(uint32 ClockIndex);
    void ClearCounter(uint32 CounterIndex);
    void SetCounterFlashWhenFirstDisplayed(uint32 CounterIndex, bool bFlash);
    void SetClockBeepCountdownSecs(uint32 TimerIndex, uint32 Secs);
};

extern COnscreenTimer OnscreenTimer;
