#pragma once

#include "_types.h"

class CKeyGen
{
protected:
    static uint32 keyTable[];

public:
    static uint32 GetKey(const char* data, int32 len);
    static uint32 GetKey(const char* pString);
    static uint32 GetUppercaseKey(const char* pString);
    static uint32 AppendStringToKey(uint32 key, const char* pString);
};
