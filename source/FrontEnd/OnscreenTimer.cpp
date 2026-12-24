#include "OnscreenTimer.h"

#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Core/Timer.h"
#include "../Scripts/Script.h"
#include "../World/Camera/Camera.h"
#include "Hud.h"
#include "HudColour.h"

#include <stdio.h>
#include <string.h>

COnscreenTimer OnscreenTimer;

static int32& ScriptVar(uint32 Index)
{
    return *(int32*)&CTheScripts::ScriptSpace[Index];
}

void COnscreenTimerEntry::ProcessForDisplayClock()
{
    int32 TotalSeconds = ScriptVar(ClockIndex) / 1000;
    sprintf(ClockString, "%02d:%02d", (TotalSeconds / 60) % 100, TotalSeconds % 60);
}

void COnscreenCounterEntry::ProcessForDisplayCounter()
{
    int32 CounterValue1 = ScriptVar(CounterIndex);
    if (CounterValue1 < 0)
        CounterValue1 = 0;

    if (CounterDisplayMethod == COUNTER_DISPLAY_NUMBER_NUMBER)
        sprintf(CounterString, "%d / %d", CounterValue1, ScriptVar(CounterIndex2));
    else
        sprintf(CounterString, "%d", CounterValue1);
}

void COnscreenTimerEntry::Process()
{
    if (ClockIndex == 0)
        return;

    int32 TimeStep = CTimer::GetTimeElapsedInMilliseconds();
    int32 OldTimeInSeconds = ScriptVar(ClockIndex) / 1000;

    if (bCountDown)
    {
        ScriptVar(ClockIndex) -= TimeStep;
        if (ScriptVar(ClockIndex) < 0)
        {
            ScriptVar(ClockIndex) = 0;
            ClockIndex = 0;
            ClockTextKey[0] = 0;
            Clock = false;
        }
        else if (OldTimeInSeconds < (int32)SecsToStartBeeping && !TheCamera.m_WideScreenOn)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_TIMER_COUNT, 0.0f, 1.0f);
    }
    else
        ScriptVar(ClockIndex) += TimeStep;
}

void COnscreenTimer::Init()
{
    FreezeTimers = false;
    ClockOrCountersToDisplay = false;

    for (int32 i = 0; i < NUM_ONSCREEN_COUNTERS; i++)
    {
        COnscreenCounterEntry& entry = CounterEntry[i];
        entry.CounterIndex = 0;
        entry.CounterIndex2 = 0;
        memset(entry.CounterTextKey, 0, sizeof(entry.CounterTextKey));
        entry.CounterDisplayMethod = COUNTER_DISPLAY_NUMBER;
        entry.Counter = false;
        entry.bFlashWhenFirstDisplayed = true;
        entry.ColourID = HUD_COLOUR_LIGHTBLUE;
    }

    for (int32 i = 0; i < NUM_ONSCREEN_TIMERS; i++)
    {
        COnscreenTimerEntry& entry = TimerEntry[i];
        entry.ClockIndex = 0;
        memset(entry.ClockTextKey, 0, sizeof(entry.ClockTextKey));
        entry.Clock = false;
        entry.bCountDown = true;
        entry.SecsToStartBeeping = ONSCREEN_TIMER_BEEP_SECS;
    }
}

void COnscreenTimer::ProcessForDisplay()
{
    if (!CHud::m_Wants_To_Draw_Hud)
        return;

    ClockOrCountersToDisplay = false;

    for (int32 i = 0; i < NUM_ONSCREEN_TIMERS; i++)
    {
        COnscreenTimerEntry& entry = TimerEntry[i];
        entry.Clock = false;
        if (entry.ClockIndex > 0)
        {
            entry.ProcessForDisplayClock();
            entry.Clock = true;
            ClockOrCountersToDisplay = true;
        }
    }

    for (int32 i = 0; i < NUM_ONSCREEN_COUNTERS; i++)
    {
        COnscreenCounterEntry& entry = CounterEntry[i];
        entry.Counter = false;
        if (entry.CounterIndex > 0)
        {
            entry.ProcessForDisplayCounter();
            entry.Counter = true;
            ClockOrCountersToDisplay = true;
        }
    }
}

void COnscreenTimer::Process()
{
    if (FreezeTimers)
        return;

    for (int32 i = 0; i < NUM_ONSCREEN_TIMERS; i++)
        TimerEntry[i].Process();
}

void COnscreenTimer::AddClock(uint32 NewClockIndex, const char* pTextKey, bool bCountdown)
{
    for (int32 i = 0; i < NUM_ONSCREEN_TIMERS; i++)
    {
        COnscreenTimerEntry& entry = TimerEntry[i];
        if (entry.ClockIndex == 0)
        {
            entry.ClockIndex = NewClockIndex;
            entry.bCountDown = bCountdown;
            if (pTextKey)
                strncpy(entry.ClockTextKey, pTextKey, ONSCREEN_TEXT_KEY_LENGTH);
            else
                entry.ClockTextKey[0] = 0;
            return;
        }
    }
}

void COnscreenTimer::AddCounter(uint32 NewCounterIndex, uint16 DisplayMethod, const char* pTextKey, uint16 CounterSlot)
{
    if (CounterSlot >= NUM_ONSCREEN_COUNTERS)
        return;

    COnscreenCounterEntry& entry = CounterEntry[CounterSlot];
    if (entry.CounterIndex != 0)
        return;

    entry.CounterIndex = NewCounterIndex;
    if (pTextKey)
        strncpy(entry.CounterTextKey, pTextKey, ONSCREEN_TEXT_KEY_LENGTH);
    else
        entry.CounterTextKey[0] = 0;
    entry.CounterIndex2 = 0;
    entry.CounterDisplayMethod = DisplayMethod;
    entry.bFlashWhenFirstDisplayed = true;
    entry.ColourID = HUD_COLOUR_LIGHTBLUE;
}

void COnscreenTimer::ClearClock(uint32 ClockIndex)
{
    for (int32 i = 0; i < NUM_ONSCREEN_TIMERS; i++)
    {
        COnscreenTimerEntry& entry = TimerEntry[i];
        if (entry.ClockIndex == ClockIndex)
        {
            entry.ClockIndex = 0;
            entry.ClockTextKey[0] = 0;
            entry.Clock = false;
            entry.bCountDown = true;
        }
    }
}

void COnscreenTimer::ClearCounter(uint32 CounterIndex)
{
    for (int32 i = 0; i < NUM_ONSCREEN_COUNTERS; i++)
    {
        COnscreenCounterEntry& entry = CounterEntry[i];
        if (entry.CounterIndex == CounterIndex)
        {
            entry.CounterIndex = 0;
            entry.CounterIndex2 = 0;
            entry.CounterTextKey[0] = 0;
            entry.CounterDisplayMethod = COUNTER_DISPLAY_NUMBER;
            entry.Counter = false;
        }
    }
}

void COnscreenTimer::SetCounterFlashWhenFirstDisplayed(uint32 CounterIndex, bool bFlash)
{
    for (int32 i = 0; i < NUM_ONSCREEN_COUNTERS; i++)
    {
        if (CounterEntry[i].CounterIndex == CounterIndex)
            CounterEntry[i].bFlashWhenFirstDisplayed = bFlash;
    }
}

void COnscreenTimer::SetClockBeepCountdownSecs(uint32 TimerIndex, uint32 Secs)
{
    for (int32 i = 0; i < NUM_ONSCREEN_TIMERS; i++)
    {
        if (TimerEntry[i].ClockIndex == TimerIndex)
            TimerEntry[i].SecsToStartBeeping = Secs;
    }
}
