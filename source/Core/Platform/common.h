// what the game is built for and with: one PLATFORM_, one COMPILER_ and one ARCH_, plus the shared ones
#pragma once

// android defines __linux__ too, so it goes first
#if defined(_WIN32)
#define PLATFORM_WINDOWS
#elif defined(__ANDROID__)
#define PLATFORM_ANDROID
#elif defined(__linux__)
#define PLATFORM_LINUX
#elif defined(__APPLE__)
#define PLATFORM_MACOS
#else
#error "unknown platform"
#endif

#if !defined(PLATFORM_WINDOWS)
#define PLATFORM_POSIX
#endif

// clang defines __GNUC__ too, and _MSC_VER as clang-cl, so it goes first
#if defined(__clang__)
#define COMPILER_CLANG
#elif defined(__GNUC__)
#define COMPILER_GCC
#elif defined(_MSC_VER)
#define COMPILER_MSVC
#else
#error "unknown compiler"
#endif

// clang with msvc's options, headers and runtime, beside COMPILER_CLANG
#if defined(COMPILER_CLANG) && defined(_MSC_VER)
#define COMPILER_CLANG_CL
#endif

// gcc or clang with mingw's headers and runtime, beside COMPILER_GCC or COMPILER_CLANG
#if defined(__MINGW32__)
#define COMPILER_MINGW
#endif

#if defined(_M_X64) || defined(__x86_64__)
#define ARCH_X64
#elif defined(_M_IX86) || defined(__i386__)
#define ARCH_X86
#elif defined(_M_ARM64) || defined(__aarch64__)
#define ARCH_ARM64
#elif defined(_M_ARM) || defined(__arm__)
#define ARCH_ARM
#else
#error "unknown architecture"
#endif

#if defined(ARCH_X64) || defined(ARCH_ARM64)
#define ARCH_64BIT
#else
#define ARCH_32BIT
#endif
