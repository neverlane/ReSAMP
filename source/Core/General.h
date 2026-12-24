#pragma once

#include "_types.h"

#include <stdlib.h>
#include <string.h>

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
    // the game expects msvc's 15-bit rand, glibc's goes to 2^31 and overran the ranges
    static constexpr int32 RANDOM_MAX = 0x7fff;
    static int32 GetRandomNumber()
    {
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
    static float GetAngleBetweenPoints(float fX1, float fY1, float fX2, float fY2);
    static float GetRadianAngleBetweenPoints(float fX1, float fY1, float fX2, float fY2);
    static float LimitAngle(float fLimitAngle);
    static float LimitRadianAngle(float fLimitAngle);
    static float GetATanOfXY(float X, float Y);
    static int faststrcmp(const char* pString1, const char* pString2)
    {
        return strcmp(pString1, pString2);
    }
    static int faststricmp(const char* pString1, const char* pString2)
    {
        return StrICmp(pString1, pString2);
    }
    static bool SolveQuadratic(const float a, const float b, const float c, float& xminus, float& xplus);
};
