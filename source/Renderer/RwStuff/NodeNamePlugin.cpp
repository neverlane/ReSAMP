
#include <string.h>

#define rwID_NODENAMEPLUGIN 0x0253F2FE

// a frame's name in the plugin, terminator included
#define NODE_NAME_SIZE 24

static int32 gPluginOffset;

static void* NodeNameConstructor(void* frame, int32 offset, int32 size)
{
    if (gPluginOffset > 0)
    {
        char* pExtData = (char*)frame + gPluginOffset;

        pExtData[0] = '\0';
    }

    return frame;
}

static void* NodeNameDestructor(void* frame, int32 offset, int32 size)
{
    return frame;
}

static void* NodeNameCopy(void* pDst, void* pSrc, int32 offset, int32 size)
{
    strncpy((char*)pDst + gPluginOffset, (const char*)pSrc + gPluginOffset, NODE_NAME_SIZE - 1);
    // fix: a name of full length had no end
    ((char*)pDst + gPluginOffset)[NODE_NAME_SIZE - 1] = '\0';
    return pDst;
}

static rw::Stream* NodeNameStreamWrite(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size)
{
    char* pExtData = (char*)pData + gPluginOffset;

    pStream->write8(pExtData, len);

    return pStream;
}

static rw::Stream* NodeNameStreamRead(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size)
{
    char* pExtData = (char*)pData + gPluginOffset;

    // a model's longer name is cut
    int32 nRead = len < NODE_NAME_SIZE ? len : NODE_NAME_SIZE - 1;
    pStream->read8(pExtData, nRead);
    pStream->seek(len - nRead);

    pExtData[nRead] = '\0';

    return pStream;
}

static int32 NodeNameStreamGetSize(void* pData, int32 offset, int32 size)
{
    char* pExtData = (char*)pData + gPluginOffset;

    if (pExtData)
    {
        return (int32)strlen(pExtData);
    }

    return 0;
}

rw::bool32 NodeNamePluginAttach()
{
    gPluginOffset = rw::Frame::registerPlugin(NODE_NAME_SIZE, rwID_NODENAMEPLUGIN, NodeNameConstructor, NodeNameDestructor, NodeNameCopy);

    rw::Frame::registerPluginStream(rwID_NODENAMEPLUGIN, NodeNameStreamRead, NodeNameStreamWrite, NodeNameStreamGetSize);

    return gPluginOffset != -1;
}

const char* GetFrameNodeName(rw::Frame* pFrame)
{
    char* pExtData = PLUGINOFFSET(char, pFrame, gPluginOffset);

    if (gPluginOffset > 0)
        return pExtData;
    return NULL;
}

void SetFrameNodeName(rw::Frame* pFrame, const char* pName)
{
    char* pExtData = PLUGINOFFSET(char, pFrame, gPluginOffset);

    strncpy(pExtData, pName, NODE_NAME_SIZE - 1);
    pExtData[NODE_NAME_SIZE - 1] = '\0';
}
