#include "Timer.h"

#include "Maths/Maths.h"

#include <SDL3/SDL_timer.h>
#include <tracy/Tracy.hpp>

#include <math.h>

// GetTickCount counts from boot, sdl from its start; an hour on top keeps tests like `now - last > n`
// against a zero-initialised last true from the start, as they are with the system's uptime
#define TICK_COUNT_BASE 3600000u

uint32 TickCount()
{
    return (uint32)SDL_GetTicks() + TICK_COUNT_BASE;
}

bool CTimer::bSkipProcessThisFrame;
uint32 CTimer::m_snTimeInMilliseconds;
uint32 CTimer::m_snTimeInMillisecondsNonClipped;
uint32 CTimer::m_snTimeInMillisecondsPauseMode;
uint32 CTimer::m_snPreviousTimeInMilliseconds;
float CTimer::ms_fTimeScale;
float CTimer::ms_fTimeStep;
float CTimer::ms_fTimeStepNonClipped;
float CTimer::game_FPS;
uint32 CTimer::m_FrameCounter;
bool CTimer::m_UserPause;
bool CTimer::m_CodePause;
uint32 CTimer::ms_nTimeStepMs;
uint32 CTimer::ms_nTimeStepMsNonClipped;
uint32 CTimer::ms_nTicks30;
uint32 CTimer::m_FrameCounter30;
uint32 CTimer::ms_nRealTicks30;
uint32 CTimer::m_RealFrameCounter30;
// fractional ms carried between frames, so the ms clocks keep the real rate at any frame rate as at 30 fps
static double gMsCarry;
static double gMsCarryNonClipped;
static double gMsCarryPauseMode;
static double gStepMsCarry;
static double gStepMsCarryNonClipped;
static double gTicks30Carry;
static double gRealTicks30Carry;
static uint32 TakeWholeMs(double& carry, double ms)
{
    carry += ms;
    uint32 whole = (uint32)carry;
    carry -= whole;
    return whole;
}
static uint32 gSuspendDepth;
static bool gTimerRunning;
static uint64 oldTimerValue;
static uint64 suspendTimerValue;
// 0 until Initialise
static uint32 cyclesPerMillisecond;

void CTimer::Initialise()
{
    m_UserPause = false;
    m_CodePause = false;
    bSkipProcessThisFrame = false;
    m_snTimeInMillisecondsNonClipped = 1;
    m_snTimeInMillisecondsPauseMode = 1;
    m_snPreviousTimeInMilliseconds = 0;
    ms_fTimeStep = ms_fTimeScale = 1.0f;
    m_snTimeInMilliseconds = 0;
    m_FrameCounter = 0;
    gSuspendDepth = 0;
    gTimerRunning = false;
    game_FPS = 0.0f;
    gMsCarry = gMsCarryNonClipped = gMsCarryPauseMode = gStepMsCarry = gStepMsCarryNonClipped = 0.0;
    gTicks30Carry = gRealTicks30Carry = 0.0;
    ms_nTimeStepMs = ms_nTimeStepMsNonClipped = 0;
    ms_nTicks30 = m_FrameCounter30 = ms_nRealTicks30 = m_RealFrameCounter30 = 0;

    // whole milliseconds would make the time step jump by 5% a frame
    cyclesPerMillisecond = (uint32)(SDL_GetPerformanceFrequency() / 1000);
    oldTimerValue = SDL_GetPerformanceCounter();
}

void CTimer::Shutdown()
{
    gTimerRunning = false;
}

void CTimer::Update()
{
    ZoneScopedN("CTimer::Update");
    if (!cyclesPerMillisecond)
        return;

    gTimerRunning = true;
    m_snPreviousTimeInMilliseconds = m_snTimeInMilliseconds;

    uint64 time = SDL_GetPerformanceCounter();

    float timeElapsed;

    timeElapsed = (time - oldTimerValue);

    if (!m_UserPause && !m_CodePause)
        timeElapsed *= ms_fTimeScale;

    oldTimerValue = time;
    // carry the fraction at any frame rate as at 30 fps
    m_snTimeInMillisecondsPauseMode += TakeWholeMs(gMsCarryPauseMode, (double)timeElapsed / cyclesPerMillisecond);
    // real-time 30 Hz ticks, capped as the game step is, for presentation at any frame rate as at 30 fps
    double realMs = (double)timeElapsed / cyclesPerMillisecond;
    // the whole ms clocks can stand still for a frame at a high frame rate, the real time can't
    if (realMs > 0.0)
        game_FPS = (float)(1000.0 / realMs);
    ms_nRealTicks30 = TakeWholeMs(gRealTicks30Carry, MIN(realMs, 60.0) * 30.0 / 1000.0);
    m_RealFrameCounter30 += ms_nRealTicks30;

    if (m_UserPause || m_CodePause)
        timeElapsed = 0.0f;

    UpdateVariables(timeElapsed);

    m_FrameCounter++;
}

void CTimer::UpdateVariables(float timeElapsed)
{
    float millisecondsElapsed = (timeElapsed / cyclesPerMillisecond);

    // the clocks carry the fractional ms, so they advance at the real rate at any frame rate as at 30 fps
    m_snTimeInMillisecondsNonClipped += TakeWholeMs(gMsCarryNonClipped, millisecondsElapsed);
    ms_fTimeStepNonClipped = millisecondsElapsed / 20.0f;

    uint32 wholeMs = TakeWholeMs(gMsCarry, millisecondsElapsed);
    m_snTimeInMilliseconds += MIN(300, wholeMs);

    if (ms_fTimeStepNonClipped < 0.01f && !m_UserPause && !m_CodePause)
        ms_fTimeStepNonClipped = 0.01f;

    SetTimeStep(CMaths::Min(ms_fTimeStepNonClipped, 3.0f));

    // one whole-ms step per frame with the fraction carried, for GetTimeElapsedInMilliseconds at any
    // frame rate as at 30 fps
    ms_nTimeStepMs = TakeWholeMs(gStepMsCarry, (double)ms_fTimeStep / TIMER_STEPS_PER_SECOND * 1000.0);
    ms_nTimeStepMsNonClipped = TakeWholeMs(gStepMsCarryNonClipped, (double)ms_fTimeStepNonClipped / TIMER_STEPS_PER_SECOND * 1000.0);
    // game-time 30 Hz ticks for per-frame events at any frame rate as at 30 fps
    ms_nTicks30 = TakeWholeMs(gTicks30Carry, (double)ms_fTimeStep / TIMER_STEP_AT_30FPS);
    m_FrameCounter30 += ms_nTicks30;
}

void CTimer::Suspend()
{
    if (gTimerRunning)
    {
        gSuspendDepth++;
        if (gSuspendDepth <= 1)
            suspendTimerValue = SDL_GetPerformanceCounter();
    }
}

void CTimer::Resume()
{
    if (!gTimerRunning)
        return;

    gSuspendDepth--;
    if (gSuspendDepth != 0)
        return;

    uint64 time = SDL_GetPerformanceCounter();
    oldTimerValue += time - suspendTimerValue;
}

uint32 CTimer::GetCyclesPerMillisecond()
{
    return cyclesPerMillisecond;
}

uint32 CTimer::GetCurrentTimeInCycles()
{
    // saturate instead of wrapping, which a fast counter does after seconds and the frame limiter
    // would read as a frame that just began
    uint64 cycles = SDL_GetPerformanceCounter() - oldTimerValue;
    return (uint32)MIN(cycles, (uint64)UINT32_MAX);
}

void CTimer::Stop()
{
    m_snPreviousTimeInMilliseconds = m_snTimeInMilliseconds;
    gTimerRunning = false;
}

bool CTimer::GetIsSlowMotionActive()
{
    if (ms_fTimeScale < 1.0f)
        return true;
    return false;
}

void CTimer::StartUserPause()
{
    m_UserPause = true;
}

void CTimer::EndUserPause()
{
    m_UserPause = false;
}

float CTimer::GetTimeAngle(float fRadiansPerMs)
{
    return (float)fmod(m_snTimeInMilliseconds * (double)fRadiansPerMs, 6.283185307179586);
}
