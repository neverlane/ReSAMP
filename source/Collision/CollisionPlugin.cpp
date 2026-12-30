#include "CollisionPlugin.h"

#include "../Core/MemoryMgr.h"
#include "../Vehicles/HandlingMgr.h"
#include "ColLoader.h"

#include <vector>

// the plugin's RenderWare ID: Rockstar's vendor ID (0x253F2) and plugin 0xFA
#define rwID_COLLISIONPLUGIN 0x253F2FA

#define COL_PLUGIN_MIN_BUFFER 16384

static thread_local std::optional<CColModel>* s_pCollision;
static int32 gPluginOffset;

void* ClumpCollisionConstructor(void* pClump, int32 offset, int32 size)
{
    return pClump;
}

void* ClumpCollisionCopyConstructor(void* pDestClump, void* pSrcClump, int32 offset, int32 size)
{
    return pDestClump;
}

void* ClumpCollisionDestructor(void* pClump, int32 offset, int32 size)
{
    return pClump;
}

static rw::Stream* ClumpCollisionStreamRead(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size)
{
    // as big as the data, the original's buffer was 16 kb and bigger collision ran past it
    std::vector<uint8> buffer(len > COL_PLUGIN_MIN_BUFFER ? len : COL_PLUGIN_MIN_BUFFER);
    uint8* pBuffer = buffer.data();
    pStream->read8(pBuffer, len);

    if (!s_pCollision)
        return pStream;
    CColModel& colModel = s_pCollision->emplace();

    // a col file's record, or without its tag the first version's model alone
    tColHeader* pHeader = (tColHeader*)pBuffer;
    if (CColLoader::IsColTag(pHeader->tag))
        CColLoader::LoadModel(pHeader->tag, pBuffer + sizeof(tColHeader), pHeader->size - COL_HEADER_SIZE_COUNTED, colModel);
    else
        CColLoader::LoadModel(COL_FILE_TAG_COLL, pBuffer, len, colModel);

    colModel.MakeMultipleAlloc();

    return pStream;
}

static rw::Stream* ClumpCollisionStreamWrite(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size)
{
    return pStream;
}

static int32 ClumpCollisionStreamGetSize(void* pData, int32 offset, int32 size)
{
    return -1;
}

bool CCollisionPlugin::PluginAttach()
{
    gPluginOffset = rw::Clump::registerPlugin(0, rwID_COLLISIONPLUGIN, ClumpCollisionConstructor, ClumpCollisionDestructor, ClumpCollisionCopyConstructor);

    rw::Clump::registerPluginStream(rwID_COLLISIONPLUGIN, ClumpCollisionStreamRead, ClumpCollisionStreamWrite, ClumpCollisionStreamGetSize);

    return true;
}

void CCollisionPlugin::ReadInto(std::optional<CColModel>* pCollision)
{
    s_pCollision = pCollision;
}
