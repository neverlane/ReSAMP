#include "CpuInfo.h"

#include <SDL3/SDL.h>

#include <stdio.h>
#include <string>

#if defined(PLATFORM_MACOS)
#include <sys/sysctl.h>
#endif
#if defined(ARCH_X64)
#define HAVE_CPUID
#ifdef COMPILER_MSVC
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#endif

static void ReadName(char* name, size_t size)
{
    snprintf(name, size, "unknown");
#if defined(PLATFORM_MACOS)
    // cpuid is x86's only, this one names apple's too
    char brand[64];
    size_t length = sizeof(brand);
    if (sysctlbyname("machdep.cpu.brand_string", brand, &length, NULL, 0) == 0)
        snprintf(name, size, "%s", brand);
#elif defined(HAVE_CPUID)
    uint32 regs[13] = {};
#ifdef COMPILER_MSVC
    int info[4];
    __cpuid(info, 0x80000000);
    if ((uint32)info[0] < 0x80000004)
        return;
    for (int32 i = 0; i < 3; i++)
        __cpuid((int*)&regs[i * 4], 0x80000002 + i);
#else
    if (__get_cpuid_max(0x80000000, NULL) < 0x80000004)
        return;
    for (int32 i = 0; i < 3; i++)
        __get_cpuid(0x80000002 + i, &regs[i * 4], &regs[i * 4 + 1], &regs[i * 4 + 2], &regs[i * 4 + 3]);
#endif
    // intel's has spaces ahead
    const char* brand = (const char*)regs;
    while (*brand == ' ')
        brand++;
    if (*brand)
        snprintf(name, size, "%s", brand);
#endif
}

static std::string ReadInstructionSets()
{
    // sdl asks the system about avx too, it has to save the wider registers
    const struct
    {
        const char* name;
        bool bPresent;
    } aSets[] = {
        {"sse2", SDL_HasSSE2()}, {"sse3", SDL_HasSSE3()}, {"sse4.1", SDL_HasSSE41()},    {"sse4.2", SDL_HasSSE42()},
        {"avx", SDL_HasAVX()},   {"avx2", SDL_HasAVX2()}, {"avx512f", SDL_HasAVX512F()}, {"neon", SDL_HasNEON()},
    };
    std::string sets;
    for (const auto& set : aSets)
    {
        if (!set.bPresent)
            continue;
        if (!sets.empty())
            sets += ' ';
        sets += set.name;
    }
    return sets;
}

const char* CCpuInfo::GetName()
{
    static const std::string name = [] {
        char buffer[64];
        ReadName(buffer, sizeof(buffer));
        return std::string(buffer);
    }();
    return name.c_str();
}

int32 CCpuInfo::GetNumThreads()
{
    return SDL_GetNumLogicalCPUCores();
}

const char* CCpuInfo::GetInstructionSets()
{
    static const std::string sets = ReadInstructionSets();
    return sets.c_str();
}

bool CCpuInfo::HasAVX2()
{
    return SDL_HasAVX2();
}

bool CCpuInfo::HasPCLMUL()
{
#ifdef HAVE_CPUID
    // sdl doesn't tell about it
    const uint32 PCLMUL_BIT = 1 << 1;
#ifdef COMPILER_MSVC
    int info[4];
    __cpuid(info, 1);
    const uint32 features = (uint32)info[2];
#else
    uint32 eax, ebx, features = 0, edx;
    if (!__get_cpuid(1, &eax, &ebx, &features, &edx))
        return false;
#endif
    return (features & PCLMUL_BIT) && SDL_HasSSE41();
#else
    return false;
#endif
}
