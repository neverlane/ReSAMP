#pragma once

#include "../../Core/_types.h"

#define NUM_DIRT_TEXTURES 16            // the dirt levels, from clean to the full grunge texture

class CCarFXRenderer
{
    static rw::Texture* ms_aDirtTextures[NUM_DIRT_TEXTURES];

public:
    // pHasNoExtraPasses: whether an atomic goes without the env maps (the lods, what's far)
    static rw::bool32 Initialise(bool (*pHasNoExtraPasses)(rw::Atomic*));
    static rw::bool32 RegisterPlugins();
    static void Shutdown();
    static rw::Clump* CustomCarPipeClumpSetup(rw::Clump* pClump);
    static rw::Atomic* CustomCarPipeAtomicSetup(rw::Atomic* pAtomic);
    static rw::bool32 IsCCPCPipelineAttached(rw::Atomic* pAtomic);
    static rw::Atomic* SetCustomFXAtomicRenderPipelinesVMICB(rw::Atomic* pAtomic, void* pData);
    static void SetFxEnvMapLightMult(float m);
    static rw::bool32 InitialiseDirtTexture();
    static rw::Texture* GetDirtTexture(uint32 dirtLevel)
    {
        return ms_aDirtTextures[dirtLevel];
    }
};
