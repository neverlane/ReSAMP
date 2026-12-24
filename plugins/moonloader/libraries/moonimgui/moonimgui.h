// moonimgui's dear imgui 1.52 in its own namespace, mimgui and the game's menu have newer ones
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
#else
#include <alloca.h>
#endif

// the clipboard is the game's, set by the back-end
#define IMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS
#define IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS
#define MOONIMGUI_NAMESPACE

namespace moonimgui
{
struct ImPlacementNewDummy {};
}
inline void* operator new(size_t, moonimgui::ImPlacementNewDummy, void* ptr) { return ptr; }
inline void operator delete(void*, moonimgui::ImPlacementNewDummy, void*) {}
#define IM_PLACEMENT_NEW(_PTR) new(moonimgui::ImPlacementNewDummy(), _PTR)

namespace moonimgui
{
#include "imgui/imgui.h"

// the game's side: textures are the game's
struct Backend;
Backend* BackendCreate();
void BackendDestroy(Backend* pBackend);
void BackendNewFrame(Backend* pBackend);
void BackendRender(Backend* pBackend, ImDrawData* pData);
void BackendInvalidateFonts(Backend* pBackend);
// a WM_CHAR's character, in the server's charset
void BackendInputCharacter(unsigned int character);
void* BackendCreateTextureFromFile(const char* path);
void* BackendCreateTextureFromMemory(const void* pData, size_t size);
void BackendReleaseTexture(void* pTexture);
}
