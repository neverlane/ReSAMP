#pragma once

#include "Core/Platform/common.h"
#include "Core/_crt_extensions.h"

// #pragma todo("text") | fixme("text")
#define _STR(x) #x
#define STR(x) _STR(x)
// "file(line) : " format, so vs makes it clickable in output
#define FILE_LINE __FILE__ "(" STR(__LINE__) ") : "

// usage: #pragma todo("text")
#define todo(msg) message(FILE_LINE "TODO: " msg)
#define fixme(msg) message(FILE_LINE "FIXME: " msg)

// gcc and clang don't expand an unknown pragma, so they skip these: quietly (gcc before 13 also needs
// -Wno-unknown-pragmas, its preprocessor ignores this)
#if defined(COMPILER_GCC) || defined(COMPILER_CLANG)
#pragma GCC diagnostic ignored "-Wunknown-pragmas"
#endif

// clang-format off
#include <rw.h>
#include "Renderer/RwStuff/RwHelpers.h"
// clang-format on

#include "Animation/AnimManager.h"
#include "Collision/ColStore.h"
#include "Core/FileMgr.h"
#include "Core/Maths/Matrix.h"
#include "Core/Maths/Quaternion.h"
#include "Core/Timer.h"
#include "Renderer/Color.h"
#include "Renderer/Draw.h"
#include "Renderer/Pipes/CustomCarEnvMapPipeline.h"
#include "Renderer/RwStuff/TxdStore.h"
#include "Renderer/World/Effects/SpecialFX.h"
#include "Renderer/World/PointLights.h"
#include "Renderer/World/Renderer.h"
#include "World/EntryExits.h"
#include "World/Plants/PC_PlantsMgr.h"
#include "World/Streaming/Streaming.h"
#include "World/Weather/Clock.h"
#include "World/Weather/Weather.h"
