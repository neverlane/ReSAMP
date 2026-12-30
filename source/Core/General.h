#pragma once

#include "Threading/JobManager.h"
#include "_types.h"

#include <stdlib.h>

inline int32 align4bytes(int32 value)
{
    return (value + 3) & ~3;
}

class CGeneral
{
public:
    static void SetRandomSeed(uint32 seed)
    {
        srand(seed);
    }
    static int32 GetRandomNumber16()
    {
        return GetRandomNumber();
    }
    static constexpr int32 RANDOM_MAX = 0x7fff;            // the game expects msvc's 15-bit rand, glibc's goes to 2^31 and overran the ranges
    static int32 GetRandomNumber()
    {
        // each thread has its own row, a job's would depend on which one ran it
        ASSERT_NOT_IN_JOB();
        return rand() & RANDOM_MAX;
    }
    static bool GetRandomTrueFalse()
    {
        if (GetRandomNumber() < RANDOM_MAX / 2)
            return true;
        else
            return false;
    }
    static float GetRandomNumberInRange(float min, float max)
    {
        float num = GetRandomNumber() / 32767.0f;
        return (num * (max - min)) + min;
    }
    static int32 GetRandomNumberInRange(int32 min, int32 max)
    {
        float num = GetRandomNumber16() * (1.0f / 32768.0f);
        return (int32)(num * (max - min)) + min;
    }
};
