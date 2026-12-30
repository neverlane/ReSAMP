#pragma once

#include "Platform/common.h"

#include <stddef.h>
#if defined(COMPILER_MSVC)
#include <sal.h>

#include <stdio.h>
#endif

#define _STR(x) #x
#define STR(x) _STR(x)
#define FILE_LINE __FILE__ "(" STR(__LINE__) ") : "            // "file(line) : " format, so vs makes it clickable in output

// usage: #pragma todo("text")
#define todo(msg) message(FILE_LINE "TODO: " msg)
#define fixme(msg) message(FILE_LINE "FIXME: " msg)

// gcc and clang don't expand an unknown pragma, so they skip these: quietly (gcc before 13 also needs
// -Wno-unknown-pragmas, its preprocessor ignores this)
#if defined(COMPILER_GCC) || defined(COMPILER_CLANG)
#pragma GCC diagnostic ignored "-Wunknown-pragmas"
#endif

// IC inlined if the compiler thinks it's worth it, ICF always: for small functions in long loops, ICN never. A debug build
// of msvc's needs /Ob1 for the file to inline (source/CMakeLists.txt)
#define IC inline
#if defined(COMPILER_MSVC)
#define ICF __forceinline
#define ICN __declspec(noinline)
#else
#define ICF inline __attribute__((always_inline))
#define ICN __attribute__((noinline))
#endif

// a failed check's report, a crash with the expression, the place and the text in the log and the window (Exceptions.cpp)
#if defined(COMPILER_MSVC)
[[noreturn]] void CheckFailed(const char* expression, const char* file, int line, _Printf_format_string_ const char* format, ...);
// cl reads the annotation only with /analyze, a normal build checks the crt's own printf: this one is never called
#define CHECK_FORMAT(...) ((void)sizeof(printf("" __VA_ARGS__)))
#else
[[noreturn]] __attribute__((format(printf, 4, 5))) void CheckFailed(const char* expression, const char* file, int line, const char* format, ...);
#define CHECK_FORMAT(...) ((void)0)
#endif

// for a bug in the code: what a server, a mod or a player's file gives is logged and skipped instead.
// usage: VERIFY(pFile); or with a printf text: VERIFY(pFile, "can't open %s", path);
#define VERIFY(expression, ...) ((expression) ? (void)0 : (CHECK_FORMAT(__VA_ARGS__), CheckFailed(#expression, __FILE__, __LINE__, "" __VA_ARGS__)))

// the build's configuration, cmake gives one of them. _DEBUG and NDEBUG are the compiler's and the libraries', not for our code
#if defined(RELEASE_BUILD) + defined(MIXED_BUILD) + defined(DEBUG_BUILD) != 1
#error "one of RELEASE_BUILD, MIXED_BUILD and DEBUG_BUILD has to be defined"
#endif

// the same, but not in what the players get: the expression isn't evaluated there
#ifdef RELEASE_BUILD
#define ASSERT(expression, ...) ((void)sizeof(!(expression)))
#else
#define ASSERT(expression, ...) VERIFY(expression, __VA_ARGS__)
#endif

// a struct's layout checked when it's compiled: what goes over the network or lies in the files byte for byte. The
// compiler's error has the file and the line itself. usage: VALIDATE_SIZE(AIM_SYNC_DATA, 31);
#define VALIDATE_SIZE(type, size) static_assert(sizeof(type) == (size), #type " has to be " #size " bytes")
#define VALIDATE_OFFSET(type, field, offset) static_assert(offsetof(type, field) == (offset), #type "::" #field " has to be at " #offset)
