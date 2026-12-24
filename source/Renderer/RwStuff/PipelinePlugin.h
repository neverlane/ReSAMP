#pragma once

#include "../../Core/_types.h"

rw::bool32 PipelinePluginAttach();
const uint32 GetPipelineID(rw::Atomic* pAtomic);
uint32 SetPipelineID(rw::Atomic* pAtomic, uint32 pipelineID);
