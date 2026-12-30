#pragma once

#include "_types.h"

class CCpuInfo
{
public:
    static const char* GetName();
    static int32 GetNumThreads();
    static const char* GetInstructionSets();            // the simd sets both the processor and the system support, separated by spaces, empty if there are none
    static bool HasAVX2();                              // for picking a loop's version, see Maths/SIMD.h
    static bool HasPCLMUL();                            // and sse4.1 with it, for CRC32.cpp
};
