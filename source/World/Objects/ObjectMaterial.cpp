#include "ObjectMaterial.h"

#include "../../Network/Pools/ObjectPool.h"
#include "../../Renderer/Font.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/RwStuff/Setup.h"
#include "../../Renderer/RwStuff/TxdStore.h"
#include "../../Renderer/Sprite2d.h"
#include "../Scene/GpuScene.h"
#include "../Streaming/Streaming.h"
#include "Object.h"
#include "ObjectMaterialText.h"

#include <SDL3/SDL_timer.h>
#include <unordered_map>

#include <string.h>
#include <vector>

// what a frame spends on new texts
static const uint64 FRAME_TEXTS_NS = 2000000;

// objects holding any material, looked up from their render
static std::unordered_map<CObject*, NetObject*> s_objects;

// what the thread's object is drawn with, the model's own stay as they are
static thread_local std::vector<rw::vk::MaterialSwap> s_swaps;
static thread_local std::vector<rw::Geometry*> s_modulated;
static thread_local NetObject* s_pRendering;

static bool HasMaterials(NetObject* pNet)
{
    for (int i = 0; i < MAX_OBJECT_MATERIALS; i++)
        if (pNet->Materials[i].byteType)
            return true;
    return false;
}

static void UpdateRegistration(NetObject* pNet)
{
    if (!pNet->pObject)
        return;
    CGpuScene::MaterialsChanged(pNet->pObject);
    if (HasMaterials(pNet))
        s_objects[pNet->pObject] = pNet;
    else
        s_objects.erase(pNet->pObject);
}

// the server sends a script's argb as abgr, red in the lowest byte
static CRGBA AbgrToRGBA(uint32 abgr)
{
    return CRGBA(abgr & 0xFF, (abgr >> 8) & 0xFF, (abgr >> 16) & 0xFF, (abgr >> 24) & 0xFF);
}

static void ReleaseTexture(NetObjectMaterial* pMat)
{
    // drops our ref on a txd texture, destroys a text texture with its raster
    if (pMat->pTexture)
    {
        pMat->pTexture->destroy();
        pMat->pTexture = nullptr;
    }
    if (pMat->iTxdSlot >= 0)
    {
        CTxdStore::RemoveRef(pMat->iTxdSlot);
        pMat->iTxdSlot = -1;
    }
}

static void LoadTexture(NetObjectMaterial* pMat)
{
    pMat->iTxdSlot = -1;
    if (!pMat->szTxd[0] || !StrICmp(pMat->szTxd, "none") || !pMat->szTexture[0])
        return;
    int slot = CTxdStore::FindTxdSlot(pMat->szTxd);
    // model 0 is sa-mp's shared blanktex, loaded once from its own txd and kept
    if (slot < 0 && pMat->iModel == 0)
    {
        slot = CTxdStore::AddTxdSlot(pMat->szTxd);
        if (!CTxdStore::LoadTxd(slot, "SAMP\\blanktex.txd"))
        {
            CTxdStore::RemoveTxdSlot(slot);
            return;
        }
        CTxdStore::AddRef(slot);
    }
    if (slot < 0)
        return;
    if (!CTxdStore::GetTxd(slot))
    {
        CStreaming::RequestModel(slot + RESOURCE_ID_TXD, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
        CStreaming::LoadAllRequestedModels(false);
        if (!CTxdStore::GetTxd(slot))
            return;
    }
    // as sa-mp reads it, with the reference: the txd's parents are searched too
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(slot);
    rw::Texture* pTex = rw::Texture::read(pMat->szTexture, NULL);
    CTxdStore::PopCurrentTxd();
    if (!pTex)
        return;
    // the ref keeps the txd from being streamed out while the object uses it
    CTxdStore::AddRef(slot);
    pMat->iTxdSlot = slot;
    pMat->pTexture = pTex;
}

// sa-mp's SetMaterialText: a blank 2x2 texture is the material until the text is made, and stays when it isn't
static void CreateBlankTexture(NetObjectMaterial* pMat)
{
    rw::Raster* pRaster = rw::Raster::create(2, 2, 32, rw::Raster::TEXTURE | rw::Raster::C8888);
    if (!pRaster)
        return;
    if (uint8* pixels = pRaster->lock(0, rw::Raster::LOCKWRITE | rw::Raster::LOCKNOFETCH))
    {
        for (int y = 0; y < 2; y++)
            memset(pixels + y * pRaster->stride, 0, 2 * 4);
        pRaster->unlock(0);
    }
    pMat->pTexture = rw::Texture::create(pRaster);
    if (!pMat->pTexture)
    {
        pRaster->destroy();
        return;
    }
    pMat->pTexture->setFilter(rw::Texture::LINEAR);
}

// the text texture takes the blank one's place
static void CreateTextTexture(NetObjectMaterial* pMat)
{
    int w, h;
    if (!pMat->pTexture)
        return;
    rw::Texture* pText = NULL;
    if (CObjectMaterialText::GetMaterialSize(pMat->byteMaterialSize, &w, &h))
        pText = CObjectMaterialText::Create(pMat->szText ? pMat->szText : "", pMat->szFont, pMat->byteFontSize, w, h, pMat->dwFontColor, pMat->dwBackgroundColor, pMat->byteBold,
                                            pMat->byteAlignment);
    pMat->pTexture->destroy();
    pMat->pTexture = pText;
    // it may have been the text before this one
    if (!pText)
        CreateBlankTexture(pMat);
}

bool ObjectMaterialKeepsText(const NetObjectMaterial* pMat)
{
    return pMat->byteType == 2 && pMat->pTexture;
}

void ObjectMaterialApply(NetObject* pNet, NetObjectMaterial* pMat)
{
    pMat->iTxdSlot = -1;
    pMat->pTexture = nullptr;
    pMat->bTextDrawn = false;
    if (pMat->byteType == 1)
        LoadTexture(pMat);
    else if (pMat->byteType == 2)
        CreateBlankTexture(pMat);
    UpdateRegistration(pNet);
}

void ObjectMaterialRelease(NetObject* pNet, NetObjectMaterial* pMat)
{
    if (pMat->byteType)
        ReleaseTexture(pMat);
    pMat->byteType = 0;
    if (pNet->pObject)
    {
        bool bAny = false;
        for (int i = 0; i < MAX_OBJECT_MATERIALS; i++)
            if (&pNet->Materials[i] != pMat && pNet->Materials[i].byteType)
                bAny = true;
        if (!bAny)
            s_objects.erase(pNet->pObject);
    }
}

void ObjectMaterialsShutdown() {}

void ObjectMaterialsPreRender()
{
    CRenderZone zone("ObjectMaterialsPreRender");
    const uint64 nStart = SDL_GetTicksNS();
    for (auto& it : s_objects)
    {
        NetObject* pNet = it.second;
        // only streamed in objects get their text, as sa-mp's ConstructMaterialText. many come at once, the rest of them wait
        // blank for the next frames
        if (!pNet->pObject || !pNet->pObject->m_pRwObject)
            continue;
        for (int i = 0; i < MAX_OBJECT_MATERIALS; i++)
        {
            NetObjectMaterial* pMat = &pNet->Materials[i];
            if (pMat->byteType != 2 || pMat->bTextDrawn)
                continue;
            CreateTextTexture(pMat);
            CGpuScene::MaterialsChanged(pNet->pObject);
            // the attempt counts even when it made nothing
            pMat->bTextDrawn = true;
            if (SDL_GetTicksNS() - nStart > FRAME_TEXTS_NS)
                return;
        }
    }
}

static rw::Atomic* SwapAtomicMaterials(rw::Atomic* pAtomic, void* data)
{
    NetObject* pNet = (NetObject*)data;
    rw::Geometry* pGeometry = pAtomic->geometry;
    if (!pGeometry)
        return pAtomic;
    bool bColour = false;
    int count = pGeometry->matList.numMaterials;
    for (int i = 0; i < count && i < MAX_OBJECT_MATERIALS; i++)
    {
        NetObjectMaterial* pMat = &pNet->Materials[i];
        if (!pMat->byteType)
            continue;
        rw::Material* pMaterial = pGeometry->matList.materials[i];
        rw::vk::MaterialSwap swap = {pMaterial, pMat->pTexture ? pMat->pTexture : pMaterial->texture, pMaterial->color, pMaterial->surfaceProps};
        // an alpha-0 colour (servers send 00ffffff and the like) leaves the material as it is, sa-mp shows these
        if (pMat->byteType == 1 && (pMat->dwColor >> 24))
        {
            CRGBA col = AbgrToRGBA(pMat->dwColor);
            swap.color = {col.red, col.green, col.blue, col.alpha};
            bColour = true;
        }
        s_swaps.push_back(swap);
    }
    // prelit stays, the colour multiplies it
    if (bColour)
        s_modulated.push_back(pGeometry);
    return pAtomic;
}

#pragma todo(                                                                                                                                                                      \
    "server-retextured ground (snow maps) turns see-through at some camera angles since librw, fine in the original: not z-fighting (invariant position didn't help), not mip alpha")
bool ObjectMaterialRenderBegin(CObject* pObject)
{
    if (s_objects.empty() || s_pRendering)
        return false;
    auto it = s_objects.find(pObject);
    if (it == s_objects.end() || !pObject->m_pRwObject)
        return false;
    s_pRendering = it->second;
    if (pObject->m_pRwObject->type == rw::Clump::ID)
    {
        FORLIST(lnk, ((rw::Clump*)pObject->m_pRwObject)->atomics) if (!SwapAtomicMaterials(rw::Atomic::fromClump(lnk), s_pRendering)) break;
    }
    else
        SwapAtomicMaterials((rw::Atomic*)pObject->m_pRwObject, s_pRendering);
    rw::vk::drawSwaps.materials = s_swaps.data();
    rw::vk::drawSwaps.numMaterials = (int32)s_swaps.size();
    rw::vk::drawSwaps.modulated = s_modulated.data();
    rw::vk::drawSwaps.numModulated = (int32)s_modulated.size();
    return true;
}

bool ObjectHasMaterials(CObject* pObject)
{
    return !s_objects.empty() && s_objects.find(pObject) != s_objects.end();
}

void ObjectMaterialRenderEnd(CObject* pObject)
{
    rw::vk::drawSwaps.numMaterials = 0;
    rw::vk::drawSwaps.numModulated = 0;
    s_swaps.clear();
    s_modulated.clear();
    s_pRendering = nullptr;
}
