// mimgui's dear imgui 1.72 in its own namespace, the game's menu has a newer one
#pragma once

#include <assert.h>
#include <ctype.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#include <malloc.h>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <imm.h>
#else
#include <alloca.h>
#endif

// mimgui's build: the cdefs scripts see were generated without the obsolete functions
#define IMGUI_DISABLE_OBSOLETE_FUNCTIONS 1
#define IM_ASSERT(_EXPR) assert(_EXPR)
#define MIMGUI_NAMESPACE

namespace mimgui
{
struct ImNewDummy {};
}
inline void* operator new(size_t, mimgui::ImNewDummy, void* ptr) { return ptr; }
inline void operator delete(void*, mimgui::ImNewDummy, void*) {}

namespace mimgui
{
#include "cimgui/imgui/imgui.h"
}
