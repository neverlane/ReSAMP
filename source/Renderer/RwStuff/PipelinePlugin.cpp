#include "PipelinePlugin.h"

#define rwID_PIPELINEPLUGIN 0x0253F2F3

static int32 gPluginOffset = -1;

static void* PipelineConstructor(void* atomic, int32 offset, int32 size)
{
    if (gPluginOffset > 0)
    {
        uint32* pipelineID = (uint32*)((uint8*)atomic + gPluginOffset);
        *pipelineID = 0;
    }

    return atomic;
}

static void* PipelineCopy(void* pDst, void* pSrc, int32 offset, int32 size)
{
    *(uint32*)((uint8*)pDst + gPluginOffset) = *(const uint32*)((const uint8*)pSrc + gPluginOffset);
    return pDst;
}

static rw::Stream* PipelineStreamRead(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size)
{
    char* pipelineID = (char*)pData + gPluginOffset;

    pStream->read8(pipelineID, len);

    return pStream;
}

// gives the ID's size whatever it holds; there's no write callback
static int32 PipelineStreamGetSize(void* pData, int32 offset, int32 size)
{
    return sizeof(uint32);
}

rw::bool32 PipelinePluginAttach()
{
    gPluginOffset = rw::Atomic::registerPlugin(sizeof(uint32), rwID_PIPELINEPLUGIN, PipelineConstructor, NULL, PipelineCopy);

    if (gPluginOffset != -1)
    {
        if (rw::Atomic::registerPluginStream(rwID_PIPELINEPLUGIN, PipelineStreamRead, NULL, PipelineStreamGetSize) < 0)
        {
            gPluginOffset = -1;
        }
    }

    return gPluginOffset != -1;
}

const uint32 GetPipelineID(rw::Atomic* pAtomic)
{
    uint32 pipelineID = *(uint32*)((uint8*)pAtomic + gPluginOffset);
    return pipelineID;
}

uint32 SetPipelineID(rw::Atomic* pAtomic, uint32 pipelineID)
{
    *(uint32*)((uint8*)pAtomic + gPluginOffset) = pipelineID;
    return pipelineID;
}
