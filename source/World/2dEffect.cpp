#include "2dEffect.h"

#include "../Core/MemoryMgr.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../Vehicles/HandlingMgr.h"
#include "Camera/Camera.h"

#include <string.h>

int32 g2dEffectPluginOffset;

// the plugin's RenderWare ID: Rockstar's vendor ID (0x253F2) and plugin 0xF8
#define rwID_2DEFFECTPLUGIN 0x253F2F8

typedef struct
{
    rw::RGBA m_colour;
    float m_lodDistance;
    float m_size;
    float m_coronaSize;
    float m_shadowSize;
    uint8 m_flashiness;
    uint8 m_reflectionType;
    uint8 m_lensFlareType;
    uint8 m_shadowAlpha;
    uint8 m_flags;
    char m_coronaTex[EFFECT_TEXTURE_NAME_LENGTH];
    char m_shadowTex[EFFECT_TEXTURE_NAME_LENGTH];
    uint8 m_shadowDepth;
    uint8 m_extraFlags;
} OldLightAttrFileStructure;

typedef struct
{
    rw::RGBA m_colour;
    float m_lodDistance;
    float m_size;
    float m_coronaSize;
    float m_shadowSize;
    uint8 m_flashiness;
    uint8 m_reflectionType;
    uint8 m_lensFlareType;
    uint8 m_shadowAlpha;
    uint8 m_flags;
    char m_coronaTex[EFFECT_TEXTURE_NAME_LENGTH];
    char m_shadowTex[EFFECT_TEXTURE_NAME_LENGTH];
    uint8 m_shadowDepth;
    uint8 m_extraFlags;
    int8 m_lightDirX;
    int8 m_lightDirY;
    int8 m_lightDirZ;
} LightAttrFileStructure;

typedef struct
{
    char m_name[EFFECT_PARTICLE_NAME_LENGTH];
} ParticleAttrFileStructure;

typedef struct
{
    int32 type;
    float dx;
    float dy;
    float dz;
    float dx2;
    float dy2;
    float dz2;
    float dx3;
    float dy3;
    float dz3;
    char cScriptName[PEDQUEUE_SCRIPT_NAME_LENGTH];
    int32 interest;
    int16 lookAt;
    int16 flags;
} PedQueueAttrFileStructure;

struct RoadsignAttrFileStructure
{
    float width;
    float height;
    float rotX;
    float rotY;
    float rotZ;
    uint16 flags;
    char textTabPtr[ROADSIGN_TEXT_SIZE];
};

static void* RpGeometry2dEffectConstructor(void* pGeometry, int32 offset, int32 size)
{
    *PLUGINOFFSET(void*, pGeometry, g2dEffectPluginOffset) = NULL;
    return pGeometry;
}

static void* RpGeometry2dEffectDestructor(void* pGeometry, int32 offset, int32 size)
{
    for (int32 i = 0; (uint32)i < RpGeometryGetNum2dEffects((rw::Geometry*)pGeometry); i++)
        RpGeometryGet2dEffect((rw::Geometry*)pGeometry, i)->Shutdown();

    if (*PLUGINOFFSET(void*, pGeometry, g2dEffectPluginOffset))
        CMemoryMgr::Free(*PLUGINOFFSET(void*, pGeometry, g2dEffectPluginOffset));

    return pGeometry;
}

static void* RpGeometry2dEffectCopy(void* pGeometry, void* pOtherGeometry, int32 offset, int32 size)
{
    *PLUGINOFFSET(void*, pGeometry, g2dEffectPluginOffset) = NULL;
    return pGeometry;
}

static rw::Stream* RpGeometry2dEffectStreamRead(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size)
{
    uint32 num;
    uint32 effectFileSize;
    uint32 type;
    static int32 particleTxdSlot = -1;

    if (particleTxdSlot == -1)
        particleTxdSlot = CTxdStore::FindTxdSlot("particle");

    pStream->read8(&num, sizeof(num));

    if (num > 0)
    {
        // the geometry's effects: their count, then the effects themselves (RpGeometryGet2dEffect)
        void* pBuffer = CMemoryMgr::Malloc(num * sizeof(C2dEffect) + sizeof(uint32), 0);
        C2dEffect* pEffects = (C2dEffect*)((uint8*)pBuffer + sizeof(uint32));

        for (int32 i = 0; (uint32)i < num; i++)
        {
            bool bFail = false;

            pStream->read8(&pEffects[i].m_posn, sizeof(CVector));
            pStream->read8(&type, sizeof(type));
            pEffects[i].m_type = type;
            pStream->read8(&effectFileSize, sizeof(effectFileSize));

            if (pEffects[i].m_type == ET_LIGHT)
            {
                LightAttrFileStructure light;

                if (effectFileSize == sizeof(LightAttrFileStructure))
                {
                    pStream->read8(&light, sizeof(LightAttrFileStructure));
                    // the two flag bytes are added, not ORed
                    pEffects[i].attr.l.m_colour = light.m_colour;
                    pEffects[i].attr.l.m_lodDistance = light.m_lodDistance;
                    pEffects[i].attr.l.m_size = light.m_size;
                    pEffects[i].attr.l.m_coronaSize = light.m_coronaSize;
                    pEffects[i].attr.l.m_shadowSize = light.m_shadowSize;
                    pEffects[i].attr.l.m_flashiness = light.m_flashiness;
                    pEffects[i].attr.l.m_reflectionType = light.m_reflectionType;
                    pEffects[i].attr.l.m_lensFlareType = light.m_lensFlareType;
                    pEffects[i].attr.l.m_shadowAlpha = light.m_shadowAlpha;
                    pEffects[i].attr.l.m_flags = light.m_flags + (light.m_extraFlags << 8);
                    pEffects[i].attr.l.m_shadowDepth = light.m_shadowDepth;
                    pEffects[i].attr.l.m_lightDirX = light.m_lightDirX;
                    pEffects[i].attr.l.m_lightDirY = light.m_lightDirY;
                    pEffects[i].attr.l.m_lightDirZ = light.m_lightDirZ;

                    CTxdStore::PushCurrentTxd();
                    CTxdStore::SetCurrentTxd(particleTxdSlot);
                    pEffects[i].attr.l.m_pCoronaTex = rw::Texture::read(light.m_coronaTex, NULL);
                    pEffects[i].attr.l.m_pShadowTex = rw::Texture::read(light.m_shadowTex, NULL);
                    CTxdStore::PopCurrentTxd();
                }
                else if (effectFileSize == sizeof(OldLightAttrFileStructure))
                {
                    // the old format has no light direction: it defaults to (0, 0, 100)
                    pStream->read8(&light, sizeof(OldLightAttrFileStructure));
                    pEffects[i].attr.l.m_colour = light.m_colour;
                    pEffects[i].attr.l.m_lodDistance = light.m_lodDistance;
                    pEffects[i].attr.l.m_size = light.m_size;
                    pEffects[i].attr.l.m_coronaSize = light.m_coronaSize;
                    pEffects[i].attr.l.m_shadowSize = light.m_shadowSize;
                    pEffects[i].attr.l.m_flashiness = light.m_flashiness;
                    pEffects[i].attr.l.m_reflectionType = light.m_reflectionType;
                    pEffects[i].attr.l.m_lensFlareType = light.m_lensFlareType;
                    pEffects[i].attr.l.m_shadowAlpha = light.m_shadowAlpha;
                    pEffects[i].attr.l.m_flags = light.m_flags + (light.m_extraFlags << 8);
                    pEffects[i].attr.l.m_shadowDepth = light.m_shadowDepth;
                    pEffects[i].attr.l.m_lightDirX = 0;
                    pEffects[i].attr.l.m_lightDirY = 0;
                    pEffects[i].attr.l.m_lightDirZ = EFFECT_LIGHT_DEFAULT_DIR_Z;

                    CTxdStore::PushCurrentTxd();
                    CTxdStore::SetCurrentTxd(particleTxdSlot);
                    pEffects[i].attr.l.m_pCoronaTex = rw::Texture::read(light.m_coronaTex, NULL);
                    pEffects[i].attr.l.m_pShadowTex = rw::Texture::read(light.m_shadowTex, NULL);
                    CTxdStore::PopCurrentTxd();
                }
                else
                {
                    bFail = true;
                }
            }
            else if (pEffects[i].m_type == ET_PARTICLE)
            {
                ParticleAttrFileStructure particle;

                if (effectFileSize == sizeof(ParticleAttrFileStructure))
                {
                    pStream->read8(&particle, sizeof(ParticleAttrFileStructure));
                    StrCopy(pEffects[i].attr.p.m_name, particle.m_name);
                }
                else
                {
                    bFail = true;
                }
            }
            else if (pEffects[i].m_type == ET_ROADSIGN)
            {
                RoadsignAttrFileStructure fsRoadsign;

                if (effectFileSize == sizeof(RoadsignAttrFileStructure))
                {
                    pStream->read8(&fsRoadsign, sizeof(RoadsignAttrFileStructure));

                    CRoadsignAttr* attrRoadsign = &pEffects[i].attr.rs;
                    attrRoadsign->width = fsRoadsign.width;
                    attrRoadsign->height = fsRoadsign.height;
                    attrRoadsign->rotX = fsRoadsign.rotX;
                    attrRoadsign->rotY = fsRoadsign.rotY;
                    attrRoadsign->rotZ = fsRoadsign.rotZ;
                    attrRoadsign->flags = fsRoadsign.flags;
                    attrRoadsign->m_rsAtomic = NULL;

                    char* dstTextTabPtr = (char*)CMemoryMgr::Malloc(sizeof(fsRoadsign.textTabPtr), 0);
                    attrRoadsign->textTabPtr = dstTextTabPtr;

                    char* srcText = fsRoadsign.textTabPtr;
                    char* dstText = dstTextTabPtr;
                    memcpy(dstText, srcText, sizeof(fsRoadsign.textTabPtr));
                }
                else
                {
                    bFail = true;
                }
            }
            else if (pEffects[i].m_type == ET_ENTRYEXIT)
            {
                // the shorter, older format stops after cTitle: open all day, no extra flags
                CEntryExitAttr entryexit;
                entryexit.openTime = 0;
                entryexit.shutTime = ENTRYEXIT_OPEN_ALL_DAY_SHUT_TIME;

                if (effectFileSize == sizeof(CEntryExitAttr) || effectFileSize == sizeof(CEntryExitAttr) - 4)
                {
                    pStream->read8(&entryexit, effectFileSize);

                    CEntryExitAttr* attrEntryExit = &pEffects[i].attr.e;
                    attrEntryExit->prot = entryexit.prot;
                    attrEntryExit->wx = entryexit.wx;
                    attrEntryExit->wy = entryexit.wy;
                    attrEntryExit->spawnx = entryexit.spawnx;
                    attrEntryExit->spawny = entryexit.spawny;
                    attrEntryExit->spawnz = entryexit.spawnz;
                    attrEntryExit->spawnrot = entryexit.spawnrot;
                    attrEntryExit->areacode = entryexit.areacode;
                    attrEntryExit->flags = entryexit.flags;
                    attrEntryExit->extracol = entryexit.extracol;
                    strncpy(attrEntryExit->cTitle, entryexit.cTitle, ENTRYEXIT_TITLE_LENGTH);
                    attrEntryExit->openTime = entryexit.openTime;
                    attrEntryExit->shutTime = entryexit.shutTime;
                    attrEntryExit->extraFlags = entryexit.extraFlags;
                }
                else
                {
                    bFail = true;
                }
            }
            else if (pEffects[i].m_type == ET_COVERPOINT)
            {
                CCoverPointAttr coverpoint;

                if (effectFileSize == sizeof(CCoverPointAttr))
                {
                    pStream->read8(&coverpoint, sizeof(CCoverPointAttr));

                    CCoverPointAttr* attrCoverPoint = &pEffects[i].attr.c;
                    attrCoverPoint->DirOfCoverX = coverpoint.DirOfCoverX;
                    attrCoverPoint->DirOfCoverY = coverpoint.DirOfCoverY;
                    attrCoverPoint->Usage = coverpoint.Usage;
                }
                else
                {
                    bFail = true;
                }
            }
            else if (pEffects[i].m_type == ET_SUNGLARE)
            {
            }
            else if (pEffects[i].m_type == ET_TRIGGERPOINT)
            {
                CTriggerPointAttr trigger;

                if (effectFileSize == sizeof(CTriggerPointAttr))
                {
                    pStream->read8(&trigger, sizeof(CTriggerPointAttr));

                    CTriggerPointAttr* attrTriggerPoint = &pEffects[i].attr.t;
                    attrTriggerPoint->Index = trigger.Index;
                }
                else
                {
                    bFail = true;
                }
            }
            else if (pEffects[i].m_type == ET_ESCALATOR)
            {
                CEscalatorAttr escalator;

                if (effectFileSize == sizeof(CEscalatorAttr))
                {
                    pStream->read8(&escalator, sizeof(CEscalatorAttr));

                    CEscalatorAttr* attrEscalator = &pEffects[i].attr.es;
                    attrEscalator->bGoingUp = escalator.bGoingUp;
                    attrEscalator->Coors1X = escalator.Coors1X;
                    attrEscalator->Coors1Y = escalator.Coors1Y;
                    attrEscalator->Coors1Z = escalator.Coors1Z;
                    attrEscalator->Coors2X = escalator.Coors2X;
                    attrEscalator->Coors2Y = escalator.Coors2Y;
                    attrEscalator->Coors2Z = escalator.Coors2Z;
                    attrEscalator->Coors3X = escalator.Coors3X;
                    attrEscalator->Coors3Y = escalator.Coors3Y;
                    attrEscalator->Coors3Z = escalator.Coors3Z;
                }
                else
                {
                    bFail = true;
                }
            }
            else if (pEffects[i].m_type == ET_PEDQUEUE)
            {
                PedQueueAttrFileStructure pedqueue;

                if (effectFileSize == sizeof(PedQueueAttrFileStructure))
                {
                    pStream->read8(&pedqueue, sizeof(PedQueueAttrFileStructure));

                    CPedQueueAttr* attrPedQueue = &pEffects[i].attr.q;
                    attrPedQueue->m_queueDir.x = pedqueue.dx;
                    attrPedQueue->m_queueDir.y = pedqueue.dy;
                    attrPedQueue->m_queueDir.z = pedqueue.dz;
                    attrPedQueue->m_useDir.x = pedqueue.dx2;
                    attrPedQueue->m_useDir.y = pedqueue.dy2;
                    attrPedQueue->m_useDir.z = pedqueue.dz2;
                    attrPedQueue->m_forwardDir.x = pedqueue.dx3;
                    attrPedQueue->m_forwardDir.y = pedqueue.dy3;
                    attrPedQueue->m_forwardDir.z = pedqueue.dz3;
                    attrPedQueue->m_type = pedqueue.type;
                    attrPedQueue->m_flags = pedqueue.flags;
                    strncpy(attrPedQueue->m_scriptName, pedqueue.cScriptName, PEDQUEUE_SCRIPT_NAME_LENGTH);
                }
                else
                {
                    bFail = true;
                }
            }

            // an effect of an unknown size is skipped and dropped from the count
            if (bFail)
            {
                pStream->seek(effectFileSize);
                i--;
                num--;
            }
        }

        *(uint32*)pBuffer = num;
        *PLUGINOFFSET(void*, pData, g2dEffectPluginOffset) = pBuffer;
    }

    return pStream;
}

static rw::Stream* RpGeometry2dEffectStreamWrite(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size)
{
    return pStream;
}

static int32 RpGeometry2dEffectStreamGetSize(void* pData, int32 offset, int32 size)
{
    return -1;
}

bool C2dEffect::PluginAttach()
{
    int plugInSize = sizeof(void*);

    g2dEffectPluginOffset = rw::Geometry::registerPlugin(plugInSize, rwID_2DEFFECTPLUGIN, RpGeometry2dEffectConstructor, RpGeometry2dEffectDestructor, RpGeometry2dEffectCopy);

    rw::Geometry::registerPluginStream(rwID_2DEFFECTPLUGIN, RpGeometry2dEffectStreamRead, RpGeometry2dEffectStreamWrite, RpGeometry2dEffectStreamGetSize);

    return g2dEffectPluginOffset != -1;
}

// The roadsign flags' 2-bit fields: lines 1-4 (0 means 4), letters per line 2, 4, 8 or 16 (0 means 16), and the
// palette
uint16 C2dEffect::Roadsign_GetNumLinesFromFlags(CRoadsignAttrFlags rsFlags)
{
    uint16 numLines;

    switch (rsFlags.nNumLines)
    {
        case 1:
            numLines = 1;
            break;
        case 2:
            numLines = 2;
            break;
        case 3:
            numLines = 3;
            break;
        case 0:
        default:
            numLines = 4;
            break;
    }

    return numLines;
}

uint16 C2dEffect::Roadsign_GetNumLettersFromFlags(CRoadsignAttrFlags rsFlags)
{
    uint16 numLetters;

    switch (rsFlags.nNumLetters)
    {
        case 1:
            numLetters = 2;
            break;
        case 2:
            numLetters = 4;
            break;
        case 3:
            numLetters = 8;
            break;
        case 0:
        default:
            numLetters = 16;
            break;
    }

    return numLetters;
}

uint16 C2dEffect::Roadsign_GetPaletteIDFromFlags(CRoadsignAttrFlags rsFlags)
{
    uint16 palID;

    switch (rsFlags.nPaletteID)
    {
        case 1:
            palID = 1;
            break;
        case 2:
            palID = 2;
            break;
        case 3:
            palID = 3;
            break;
        case 0:
        default:
            palID = 0;
            break;
    }

    return palID;
}

static rw::Atomic* Get2DEffectAtomicCallback(rw::Atomic* pAtomic, void* pData)
{
    if (RpGeometryGetNum2dEffects(pAtomic->geometry) > 0)
    {
        *(rw::Atomic**)pData = pAtomic;
        return NULL;
    }

    return pAtomic;
}

rw::Atomic* Get2DEffectAtomic(rw::Clump* pClump)
{
    rw::Atomic* pAtomic = NULL;

    FORLIST(lnk, pClump->atomics) if (!Get2DEffectAtomicCallback(rw::Atomic::fromClump(lnk), &pAtomic)) break;
    return pAtomic;
}
