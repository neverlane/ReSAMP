#pragma once

#include "CustomPipelinesCommon.h"

// the pipeline's ID (GetPipelineID)
#define CUSTOM_BUILDING_PIPE_ID 0x53F2009C

class CCustomBuildingPipeline
{
    static rwpipe::ObjPipeline* ObjPipeline;

public:
    CCustomBuildingPipeline();
    ~CCustomBuildingPipeline();
    static rw::bool32 CreatePipe();
    static void DestroyPipe();
    static rw::Atomic* CustomPipeAtomicSetup(rw::Atomic* pAtomic);

private:
    static rw::Material* CustomPipeMaterialSetup(rw::Material* pMaterial, void* __unused__);

public:
    static void SetFxEnvTexture(rw::Material* pMaterial, rw::Texture* fxTexture);
    static rw::Texture* GetFxEnvTexture(rw::Material* pMaterial);
    static float GetFxEnvShininess(rw::Material* pMaterial);

private:
#ifndef RW_METAL
    static void CustomPipeRenderCB(rw::Atomic* atomic, rwpipe::InstanceDataHeader* header);
#endif
    static rwpipe::ObjPipeline* CreateCustomObjPipe();
};
