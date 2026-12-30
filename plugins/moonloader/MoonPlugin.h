#pragma once

#include <Core/Platform/common.h>
#include <resamp_plugin.h>
#include <stdint.h>

#include <stdio.h>

typedef int8_t int8;
typedef int16_t int16;
typedef int32_t int32;
typedef int64_t int64;
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint64_t uint64;

// usage: #pragma todo("text")
#define MOON_STR2(x) #x
#define MOON_STR(x) MOON_STR2(x)
#define todo(msg) message(__FILE__ "(" MOON_STR(__LINE__) ") : TODO: " msg)

#define GAME_MAX_PATH 260
#ifdef PLATFORM_WINDOWS
#define PATH_SEPARATOR_STRING "\\"
#else
#define PATH_SEPARATOR_STRING "/"
#endif

extern IReSAMP* g_resamp;            // there from OnLoad on

uint64_t ClockNanoseconds();
uint32_t TickCount();
FILE* GameFOpen(const char* path, const char* mode);
