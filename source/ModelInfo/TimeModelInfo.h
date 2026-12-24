#pragma once

#include "../Core/_types.h"
#include "AtomicModelInfo.h"
#include "LodAtomicModelInfo.h"

class CTimeInfo
{
protected:
    uint8 m_on;
    uint8 m_off;
    int16 m_otherModel;

public:
    CTimeInfo()
    {
        m_otherModel = -1;
    }
    void SetTimes(uint8 timeOn, uint8 timeOff)
    {
        m_on = timeOn;
        m_off = timeOff;
    }
    int32 GetTimeOn()
    {
        return m_on;
    }
    int32 GetTimeOff()
    {
        return m_off;
    }
    CTimeInfo* FindOtherTimeModel(const char* pName);
    void SetOtherTimeModel(int32 index)
    {
        m_otherModel = index;
    }
    int32 GetOtherTimeModel()
    {
        return m_otherModel;
    }
};

class CTimeModelInfo : public CAtomicModelInfo
{
protected:
    CTimeInfo m_time;

public:
    CTimeModelInfo() {}
    virtual uint8 GetModelType()
    {
        return MI_TYPE_TIME;
    }
    virtual CTimeInfo* GetTimeInfo()
    {
        return &m_time;
    }
};

class CLodTimeModelInfo : public CLodAtomicModelInfo
{
protected:
    CTimeInfo m_time;

public:
    CLodTimeModelInfo() {}
    virtual uint8 GetModelType()
    {
        return MI_TYPE_TIME;
    }
    virtual CTimeInfo* GetTimeInfo()
    {
        return &m_time;
    }
};
