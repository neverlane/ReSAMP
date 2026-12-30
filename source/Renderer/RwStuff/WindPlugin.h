#pragma once

#include "../../Core/_types.h"

rw::bool32 WindPluginAttach();            // skygfx extended's 0xEDED plugin: the atomics a model marks to sway in the wind, their day vertex alpha the mask
bool IsAtomicWindShaded(rw::Atomic* pAtomic);
