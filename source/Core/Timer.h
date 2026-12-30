#pragma once

#include "_types.h"

#define TIMER_STEPS_PER_SECOND 50.0f                                    // the time step is a 50th of a second (20 ms): a speed per step times this is per second
#define TIMER_STEP_AT_30FPS (TIMER_STEPS_PER_SECOND / 30.0f)            // the time step of one frame at 30 fps, the rate the game's per-frame logic was tuned at

uint32 TickCount();            // milliseconds, wrapping at 32 bits as GetTickCount does (the network code compares these by subtraction)

class CTimer
{
public:
    static uint32 m_snTimeInMilliseconds;
    static uint32 m_snTimeInMillisecondsNonClipped;
    static uint32 m_snPreviousTimeInMilliseconds;
    static uint32 m_snTimeInMillisecondsPauseMode;
    static float game_FPS;
    static float ms_fTimeScale;
    static float ms_fTimeStep;
    static float ms_fTimeStepNonClipped;
    static uint32 m_FrameCounter;
    static bool m_UserPause;
    static bool m_CodePause;
    static bool bSkipProcessThisFrame;
    static void Initialise();
    static void Shutdown();
    static void Stop();
    static void Update();
    static void UpdateVariables(float timeElapsed);
    static void Suspend();
    static void Resume();
    static uint32 GetTimeInMilliseconds()
    {
        return m_snTimeInMilliseconds;
    }
    static uint32 GetPreviousTimeInMilliseconds()
    {
        return m_snPreviousTimeInMilliseconds;
    }
    // the time times a rate as an angle in [0, 2pi), worked out in double: as a float a big time loses its precision
    static float GetTimeAngle(float fRadiansPerMs)
    {
        return GetAngleAt(m_snTimeInMilliseconds, fRadiansPerMs);
    }
    static float GetAngleAt(uint32 nTime, float fRadiansPerMs);
    static float GetTimeStep()
    {
        return ms_fTimeStep;
    }
    // whole ms of this frame's step with the fraction carried across frames (set in UpdateVariables), so
    // timers advance at the real rate at any frame rate as at 30 fps
    static uint32 ms_nTimeStepMs;
    static uint32 ms_nTimeStepMsNonClipped;
    static uint32 GetTimeElapsedInMilliseconds()
    {
        return ms_nTimeStepMs;
    }
    // helpers to run per-frame logic at any frame rate as at 30 fps. The ratio of this frame's step to a
    // 30 fps frame's (1 at 30 fps): scale per-frame steps by it, and raise per-frame factors to its power
    static float GetTimeStepRatio30()
    {
        return ms_fTimeStep / TIMER_STEP_AT_30FPS;
    }
    // whole 1/30 s ticks of game time this frame (fraction carried), for per-frame events, and their running count
    static uint32 ms_nTicks30;
    static uint32 m_FrameCounter30;
    static uint32 GetTicks30()
    {
        return ms_nTicks30;
    }
    // whether this frame's 30 Hz ticks reach a multiple of period, as `(m_FrameCounter % period) == offset` at 30 fps
    static bool IsTick30Period(uint32 period, uint32 offset = 0)
    {
        uint32 counter = m_FrameCounter30 + period - offset;
        return counter / period != (counter - ms_nTicks30) / period;
    }
    // what `now > last + ms` takes at 30 fps, where it's seen only once a frame: the first whole frame past it
    static uint32 GetIntervalAt30(uint32 ms)
    {
        return (ms * 30 / 1000 + 1) * 1000 / 30;
    }
    // the same in real time, running while paused as m_FrameCounter does, for presentation (hud and menu flashes)
    static uint32 ms_nRealTicks30;
    static uint32 m_RealFrameCounter30;
    static uint32 GetTimeElapsedInMillisecondsNonClipped()
    {
        return ms_nTimeStepMsNonClipped;
    }
    static float GetTimeScale()
    {
        return ms_fTimeScale;
    }
    static void SetTimeScale(float fTimeScale)
    {
        ms_fTimeScale = fTimeScale;
    }
    static void SetTimeStep(float timeStep)
    {
        if (timeStep <= 0.00001f)
            timeStep = 0.00001f;
        ms_fTimeStep = timeStep;
    }
    static float GetTimeStepInSeconds()
    {
        return (ms_fTimeStep / TIMER_STEPS_PER_SECOND);
    }
    static float GetTimeStepInSecondsNonClipped()
    {
        return (ms_fTimeStepNonClipped / TIMER_STEPS_PER_SECOND);
    }
    static uint32 GetCyclesPerMillisecond();
    static uint32 GetCurrentTimeInCycles();
    static uint32 GetCurrentTimeInMilleseconds()
    {
        return GetCurrentTimeInCycles() / GetCyclesPerMillisecond();
    }
    static uint32 GetCurrentTimeInPauseMode()
    {
        return m_snTimeInMillisecondsPauseMode;
    }
    static bool GetIsSlowMotionActive();
    static void StartUserPause();
    static void EndUserPause();
};

#define TIMER_PAUSED (CTimer::m_UserPause || CTimer::m_CodePause)
#define TIMER_NOT_PAUSED (!CTimer::m_UserPause && !CTimer::m_CodePause)
