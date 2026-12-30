#include "FxInterp.h"

#include <stddef.h>

#define FX_LERP(a, b, t) ((a) + (t) * ((b) - (a)))

FxInterpInfo_c::FxInterpInfo_c()
{
    m_looped = false;
    m_times = NULL;
}

FxInterpInfo_c::~FxInterpInfo_c() {}

FxInterpInfoFloat_c::FxInterpInfoFloat_c()
{
    m_keys = NULL;
}

FxInterpInfoFloat_c::~FxInterpInfoFloat_c() {}

void FxInterpInfoFloat_c::GetVal(float* values, float t)
{
    if (m_numKeys == 1)
    {
        for (int32 v = 0; v < m_numAttribs; v++)
            values[v] = m_keys[v][0];
        return;
    }

    if (m_looped)
    {
        float loopTime = FX_DIV256(m_times[m_numKeys - 1]);
        int32 numMults = (int32)(t / loopTime);
        t -= loopTime * numMults;
    }

    for (int32 i = 1; i < m_numKeys; i++)
    {
        float timeThis = FX_DIV256(m_times[i]);
        if (t < timeThis)
        {
            float timeLast = FX_DIV256(m_times[i - 1]);
            float d = (t - timeLast) / (timeThis - timeLast);
            for (int32 v = 0; v < m_numAttribs; v++)
                values[v] = m_keys[v][i - 1] + d * (m_keys[v][i] - m_keys[v][i - 1]);
            return;
        }
    }

    for (int32 v = 0; v < m_numAttribs; v++)
        values[v] = m_keys[v][m_numKeys - 1];
}

float FxInterpInfoFloat_c::GetVal(int32 attribId, float t, float dt)
{
    float time1;
    float val1 = 0.0f;
    int32 i;
    float count = 0.0f;

    if (m_numKeys == 1)
        return m_keys[attribId][0] * dt;

    time1 = t - dt;

    for (i = 0; i < m_numKeys; i++)
    {
        float timeThis = FX_DIV256(m_times[i]);
        if (time1 < timeThis)
        {
            if (i > 0)
            {
                float timeLast = FX_DIV256(m_times[i - 1]);
                float d = (time1 - timeLast) / (timeThis - timeLast);
                val1 = (m_keys[attribId][i - 1] + d * (m_keys[attribId][i] - m_keys[attribId][i - 1]));
            }
            else
            {
                val1 = m_keys[attribId][i];
            }
            break;
        }
    }

    if (i == m_numKeys)
        return m_keys[attribId][i - 1] * dt;

    for (; i < m_numKeys; i++)
    {
        float timeThis = FX_DIV256(m_times[i]);
        float timeLast = FX_DIV256(m_times[i - 1]);

        if (timeThis == t)
        {
            count += (val1 + (m_keys[attribId][i] - val1) * 0.5f) * (timeThis - time1);
            break;
        }
        else if (timeThis < t)
        {
            count += (val1 + (m_keys[attribId][i] - val1) * 0.5f) * (timeThis - time1);
            time1 = timeThis;
            val1 = m_keys[attribId][i];
        }
        else if (timeThis > t)
        {
            float d = (t - timeLast) / (timeThis - timeLast);
            float val2 = m_keys[attribId][i - 1] + d * (m_keys[attribId][i] - m_keys[attribId][i - 1]);
            count += (val1 + (val2 - val1) * 0.5f) * (t - time1);
            break;
        }
    }

    if (i == m_numKeys)
        count += (val1 + (m_keys[attribId][i - 1] - val1) * 0.5f) * (FX_DIV256(m_times[i - 1]) - time1);

    return count;
}

FxInterpInfoU255_c::FxInterpInfoU255_c()
{
    m_keys = NULL;
}

FxInterpInfoU255_c::~FxInterpInfoU255_c() {}

void FxInterpInfoU255_c::GetVal(float* values, float t)
{
    if (m_numKeys == 1)
    {
        for (int32 v = 0; v < m_numAttribs; v++)
            values[v] = FX_DIV256(m_keys[v][0]);
        return;
    }

    if (m_looped)
    {
        float loopTime = FX_DIV256(m_times[m_numKeys - 1]);
        int32 numMults = (int32)(t / loopTime);
        t -= loopTime * numMults;
    }

    for (int32 i = 1; i < m_numKeys; i++)
    {
        float timeThis = FX_DIV256(m_times[i]);
        if (t < timeThis)
        {
            float timeLast = FX_DIV256(m_times[i - 1]);
            float d = (t - timeLast) / (timeThis - timeLast);
            for (int32 v = 0; v < m_numAttribs; v++)
                values[v] = FX_LERP(FX_DIV256(m_keys[v][i - 1]), FX_DIV256(m_keys[v][i]), d);
            return;
        }
    }

    for (int32 v = 0; v < m_numAttribs; v++)
        values[v] = FX_DIV256(m_keys[v][m_numKeys - 1]);
}

FxInterpInfo32_c::FxInterpInfo32_c()
{
    m_keys = NULL;
}

FxInterpInfo32_c::~FxInterpInfo32_c() {}

void FxInterpInfo32_c::GetVal(float* values, float t)
{
    if (m_numKeys == 1)
    {
        for (int32 v = 0; v < m_numAttribs; v++)
            values[v] = m_keys[v][0] / FX_KEY32_SCALE;
        return;
    }

    if (m_looped)
    {
        float loopTime = FX_DIV256(m_times[m_numKeys - 1]);
        int32 numMults = (int32)(t / loopTime);
        t -= loopTime * numMults;
    }

    for (int32 i = 1; i < m_numKeys; i++)
    {
        float timeThis = FX_DIV256(m_times[i]);
        if (t < timeThis)
        {
            float timeLast = FX_DIV256(m_times[i - 1]);
            float d = (t - timeLast) / (timeThis - timeLast);
            for (int32 v = 0; v < m_numAttribs; v++)
                values[v] = m_keys[v][i - 1] / FX_KEY32_SCALE + d * (m_keys[v][i] / FX_KEY32_SCALE - m_keys[v][i - 1] / FX_KEY32_SCALE);
            return;
        }
    }

    for (int32 v = 0; v < m_numAttribs; v++)
        values[v] = m_keys[v][m_numKeys - 1] / FX_KEY32_SCALE;
}

FxInterpInfo255_c::FxInterpInfo255_c()
{
    m_keys = NULL;
}

FxInterpInfo255_c::~FxInterpInfo255_c() {}

void FxInterpInfo255_c::GetVal(float* values, float t)
{
    if (m_numKeys == 1)
    {
        for (int32 v = 0; v < m_numAttribs; v++)
            values[v] = m_keys[v][0] / FX_KEY255_SCALE;
        return;
    }

    if (m_looped)
    {
        float loopTime = FX_DIV256(m_times[m_numKeys - 1]);
        int32 numMults = (int32)(t / loopTime);
        t -= loopTime * numMults;
    }

    for (int32 i = 1; i < m_numKeys; i++)
    {
        float timeThis = FX_DIV256(m_times[i]);
        if (t < timeThis)
        {
            float timeLast = FX_DIV256(m_times[i - 1]);
            float d = (t - timeLast) / (timeThis - timeLast);
            for (int32 v = 0; v < m_numAttribs; v++)
                values[v] = m_keys[v][i - 1] / FX_KEY255_SCALE + d * (m_keys[v][i] / FX_KEY255_SCALE - m_keys[v][i - 1] / FX_KEY255_SCALE);
            return;
        }
    }

    for (int32 v = 0; v < m_numAttribs; v++)
        values[v] = m_keys[v][m_numKeys - 1] / FX_KEY255_SCALE;
}
