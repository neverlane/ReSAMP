#include "Clock.h"

#include "../../Core/Timer.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../Camera/Camera.h"

#include <tracy/Tracy.hpp>

uint8 CClock::daysInMonth[12] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
uint32 CClock::ms_nMillisecondsPerGameMinute;
uint32 CClock::ms_nLastClockTick;
uint8 CClock::ms_nGameClockMonths;
uint8 CClock::ms_nGameClockDays;
uint8 CClock::ms_nGameClockHours;
uint8 CClock::ms_nGameClockMinutes;
uint16 CClock::ms_nGameClockSeconds;
uint8 CClock::CurrentDay;
uint8 CClock::ms_Stored_nGameClockMonths;
uint8 CClock::ms_Stored_nGameClockDays;
uint8 CClock::ms_Stored_nGameClockHours;
uint8 CClock::ms_Stored_nGameClockMinutes;
uint16 CClock::ms_Stored_nGameClockSeconds;
bool CClock::bClockHasBeenStored;

void CClock::Initialise(uint32 nMillisecondsPerGameMinute)
{
    ms_nMillisecondsPerGameMinute = nMillisecondsPerGameMinute;
    ms_nLastClockTick = CTimer::GetTimeInMilliseconds();
    ms_nGameClockMonths = 1;
    ms_nGameClockDays = 1;
    ms_nGameClockHours = 12;
    ms_nGameClockMinutes = 0;
    ms_nGameClockSeconds = 0;
    bClockHasBeenStored = false;

    CurrentDay = 4;
}

void CClock::SetGameClock(uint8 nHours, uint8 nMinutes, uint8 nDay)
{
    ms_nLastClockTick = CTimer::GetTimeInMilliseconds();
    ms_nGameClockHours = nHours;
    ms_nGameClockMinutes = nMinutes;
    if (nDay > 0)
    {
        CurrentDay = nDay;
        ms_nGameClockDays++;
    }
    ms_nGameClockSeconds = 0;
    NormaliseGameClock();
}

void CClock::NormaliseGameClock()
{
    while (ms_nGameClockSeconds >= 60)
    {
        ms_nGameClockSeconds -= 60;
        ms_nGameClockMinutes++;
    }
    while (ms_nGameClockMinutes >= 60)
    {
        ms_nGameClockMinutes -= 60;
        ms_nGameClockHours++;
    }
    while (ms_nGameClockHours >= 24)
    {
        ms_nGameClockDays++;
        ms_nGameClockHours -= 24;
    }
    while (ms_nGameClockDays > 31)
    {
        ms_nGameClockMonths++;
        ms_nGameClockDays = 1;
    }
    while (ms_nGameClockMonths > 12)
        ms_nGameClockMonths = 1;
}

uint32 CClock::GetGameClockMinutesUntil(uint8 nHours, uint8 nMinutes)
{
    uint32 nCurrentTimeInMinutes;
    uint32 nTargetTimeInMinutes;

    nCurrentTimeInMinutes = (ms_nGameClockHours * 60) + ms_nGameClockMinutes;
    nTargetTimeInMinutes = (nHours * 60) + nMinutes;
    if (nTargetTimeInMinutes < nCurrentTimeInMinutes)
        nTargetTimeInMinutes += 24 * 60;
    return nTargetTimeInMinutes - nCurrentTimeInMinutes;
}

bool CClock::GetIsTimeInRange(uint8 nStartHour, uint8 nEndHour)
{
    if (nStartHour <= nEndHour)
    {
        if (ms_nGameClockHours >= nStartHour && ms_nGameClockHours < nEndHour)
            return true;
    }
    else
    {
        if (ms_nGameClockHours >= nStartHour || ms_nGameClockHours < nEndHour)
            return true;
    }
    return false;
}

void CClock::Update()
{
    ZoneScopedN("CClock::Update");
    if ((int32)(CTimer::GetTimeInMilliseconds() - ms_nLastClockTick) > (int32)ms_nMillisecondsPerGameMinute)
    {
        ms_nGameClockMinutes++;
        ms_nLastClockTick += ms_nMillisecondsPerGameMinute;
        if (ms_nGameClockMinutes >= 60)
        {
            ms_nGameClockMinutes = 0;
            ms_nGameClockHours++;
            if (ms_nGameClockHours >= 24)
            {
                ms_nGameClockHours = 0;
                ms_nGameClockDays++;
                if (CurrentDay == 7)
                    CurrentDay = 1;
                else
                    CurrentDay++;
                if (ms_nGameClockDays >= daysInMonth[ms_nGameClockMonths - 1])
                {
                    ms_nGameClockDays = 1;
                    ms_nGameClockMonths++;
                    if (ms_nGameClockMonths > 12)
                        ms_nGameClockMonths = 1;
                }
            }
        }
    }
    ms_nGameClockSeconds = (CTimer::GetTimeInMilliseconds() - ms_nLastClockTick) * 60 / ms_nMillisecondsPerGameMinute;
}

void CClock::StoreClock()
{
    ms_Stored_nGameClockMonths = ms_nGameClockMonths;
    ms_Stored_nGameClockDays = ms_nGameClockDays;
    ms_Stored_nGameClockHours = ms_nGameClockHours;
    ms_Stored_nGameClockMinutes = ms_nGameClockMinutes;
    ms_Stored_nGameClockSeconds = ms_nGameClockSeconds;
    bClockHasBeenStored = true;
}

void CClock::RestoreClock()
{
    ms_nGameClockMonths = ms_Stored_nGameClockMonths;
    ms_nGameClockDays = ms_Stored_nGameClockDays;
    ms_nGameClockHours = ms_Stored_nGameClockHours;
    ms_nGameClockMinutes = ms_Stored_nGameClockMinutes;
    ms_nGameClockSeconds = ms_Stored_nGameClockSeconds;
}

void CClock::OffsetClockByADay(bool bForward)
{
    if (bForward)
    {
        ms_nGameClockDays++;
        if (ms_nGameClockDays > daysInMonth[ms_nGameClockMonths - 1])
        {
            ms_nGameClockDays = 1;
            ms_nGameClockMonths++;
            if (ms_nGameClockMonths > 12)
                ms_nGameClockMonths = 1;
        }
        CurrentDay++;
        if (CurrentDay > 7)
            CurrentDay = 1;
    }
    else
    {
        ms_nGameClockDays--;
        if (ms_nGameClockDays == 0)
        {
            ms_nGameClockMonths--;
            if (ms_nGameClockMonths == 0)
                ms_nGameClockMonths = 12;
            ms_nGameClockDays = daysInMonth[ms_nGameClockMonths - 1];
        }
        CurrentDay--;
        if (CurrentDay == 0)
            CurrentDay = 7;
    }
}
