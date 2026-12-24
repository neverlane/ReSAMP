#include "WindPlugin.h"

// skygfx extended's atomic plugin: the vertex shader the atomic's drawn with (0 the default, 1 the wind's)
#define rwID_WINDPLUGIN 0xEDED
#define WIND_SHADER 1

static int32 gPluginOffset = -1;

static void* WindConstructor(void* atomic, int32 offset, int32 size)
{
    *(uint32*)((uint8*)atomic + offset) = 0;
    return atomic;
}

static void* WindCopy(void* pDst, void* pSrc, int32 offset, int32 size)
{
    *(uint32*)((uint8*)pDst + offset) = *(const uint32*)((const uint8*)pSrc + offset);
    return pDst;
}

static rw::Stream* WindStreamRead(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size)
{
    uint32 shader = 0;
    pStream->read8(&shader, len < (int32)sizeof(shader) ? len : sizeof(shader));
    if (len > (int32)sizeof(shader))
        pStream->seek(len - sizeof(shader));
    *(uint32*)((uint8*)pData + offset) = shader;
    return pStream;
}

static int32 WindStreamGetSize(void* pData, int32 offset, int32 size)
{
    return sizeof(uint32);
}

rw::bool32 WindPluginAttach()
{
    gPluginOffset = rw::Atomic::registerPlugin(sizeof(uint32), rwID_WINDPLUGIN, WindConstructor, NULL, WindCopy);
    if (gPluginOffset != -1 && rw::Atomic::registerPluginStream(rwID_WINDPLUGIN, WindStreamRead, NULL, WindStreamGetSize) < 0)
        gPluginOffset = -1;
    return gPluginOffset != -1;
}

bool IsAtomicWindShaded(rw::Atomic* pAtomic)
{
    return gPluginOffset != -1 && (*((uint8*)pAtomic + gPluginOffset)) == WIND_SHADER;
}
