#pragma once

#include "../../Core/Timer.h"
#include "../../Core/_types.h"

class CTaskTimer
{
    int m_iStartTime;
    int m_iDuration;
    uint8 m_bIsActive;
    uint8 m_bIsStopped;

public:
    CTaskTimer()
    {
        m_iStartTime = 0;
        m_iDuration = 0;
        m_bIsActive = false;
        m_bIsStopped = false;
    }
    CTaskTimer(const int, const int);
    void Set(const int iStartTime, const int iDuration)
    {
        m_iStartTime = iStartTime;
        m_iDuration = iDuration;
        m_bIsActive = true;
    }
    void AddTime(const int iExtraTime)
    {
        Set(CTimer::GetTimeInMilliseconds(), iExtraTime);
    }
    void Unset()
    {
        m_bIsActive = false;
    }
    bool IsSet() const
    {
        return m_bIsActive;
    }
    bool IsOutOfTime() const
    {
        if (m_bIsActive)
        {
            // a stopped timer restarts when asked (const, but it writes)
            if (m_bIsStopped)
            {
                const_cast<CTaskTimer*>(this)->m_iStartTime = CTimer::GetTimeInMilliseconds();
                const_cast<CTaskTimer*>(this)->m_bIsStopped = false;
            }
            return (uint32)(m_iStartTime + m_iDuration) <= CTimer::GetTimeInMilliseconds();
        }
        return false;
    }
    int32 GetTimeLeft() const
    {
        if (m_bIsActive)
            return m_iStartTime + m_iDuration - CTimer::GetTimeInMilliseconds();
        return 0;
    }
    int32 GetTimeElapsed() const
    {
        if (m_bIsActive)
            return CTimer::GetTimeInMilliseconds() - m_iStartTime;
        return 0;
    }
    void Stop()
    {
        if (m_bIsActive)
        {
            m_bIsStopped = true;
            m_iDuration = m_iDuration - GetTimeElapsed();
        }
    }
};

class CTickCounter
{
    int m_iCount;
    int m_iPeriod;

public:
    CTickCounter()
    {
        m_iCount = 0;
        m_iPeriod = 0;
    }
    ~CTickCounter() {}
    void SetPeriod(const int iPeriod)
    {
        m_iPeriod = iPeriod;
    }
    bool Tick()
    {
        bool bReturnValue = false;
        if (m_iCount == 0)
            bReturnValue = true;
        m_iCount++;
        if (m_iCount > m_iPeriod)
            m_iCount = 0;
        return bReturnValue;
    }
    void SetCount(int c)
    {
        m_iCount = c;
    }
};
