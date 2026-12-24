#include "ObjectMaterial.h"

#include "../../Network/Pools/ObjectPool.h"
#include "../../Renderer/Font.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/RwStuff/Setup.h"
#include "../../Renderer/RwStuff/TxdStore.h"
#include "../../Renderer/Sprite2d.h"
#include "../Streaming/Streaming.h"
#include "Object.h"
#include "ObjectMaterialText.h"

#include <unordered_map>

#include <string.h>
#include <vector>

// objects holding any material, looked up from their render
static std::unordered_map<CObject*, NetObject*> s_objects;

// state the render swap saves, restored after
struct SavedMaterial
{
    rw::Material* pMaterial;
    rw::Texture* pTexture;
    rw::RGBA color;
};
struct SavedGeometry
{
    rw::Geometry* pGeometry;
    uint32 flags;
};
static std::vector<SavedMaterial> s_savedMaterials;
static std::vector<SavedGeometry> s_savedGeometries;
static NetObject* s_pRendering;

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
    if (HasMaterials(pNet))
        s_objects[pNet->pObject] = pNet;
    else
        s_objects.erase(pNet->pObject);
}

static CRGBA ArgbToRGBA(uint32 argb)
{
    return CRGBA((argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF, (argb >> 24) & 0xFF);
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
    rw::Texture* pTex = CTxdStore::GetTxd(slot)->find(pMat->szTexture);
    if (!pTex)
        return;
    // the ref keeps the txd from being streamed out while the object uses it
    CTxdStore::AddRef(slot);
    pMat->iTxdSlot = slot;
    pTex->addRef();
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

// sa-mp's ConstructMaterialText, the text texture takes the blank one's place
static void CreateTextTexture(NetObjectMaterial* pMat)
{
    int w, h;
    if (!pMat->pTexture || !CObjectMaterialText::GetMaterialSize(pMat->byteMaterialSize, &w, &h))
        return;
    rw::Texture* pText = CObjectMaterialText::Create(pMat->szText ? pMat->szText : "", pMat->szFont, pMat->byteFontSize, w, h, pMat->dwFontColor, pMat->dwBackgroundColor,
                                                     pMat->byteBold, pMat->byteAlignment);
    if (!pText)
        return;
    pMat->pTexture->destroy();
    pMat->pTexture = pText;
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
    for (auto& it : s_objects)
    {
        NetObject* pNet = it.second;
        // only streamed in objects get their text, as sa-mp's ConstructMaterialText
        if (!pNet->pObject || !pNet->pObject->m_pRwObject)
            continue;
        for (int i = 0; i < MAX_OBJECT_MATERIALS; i++)
        {
            NetObjectMaterial* pMat = &pNet->Materials[i];
            if (pMat->byteType != 2 || pMat->bTextDrawn)
                continue;
            CreateTextTexture(pMat);
            // the attempt counts even when it made nothing
            pMat->bTextDrawn = true;
        }
    }
}

// swaps one atomic's materials for the object's overrides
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
        SavedMaterial saved = {pMaterial, pMaterial->texture, *(&pMaterial->color)};
        // as the car plate swap, the extra ref keeps the original alive while it is out of the material
        if (saved.pTexture)
            saved.pTexture->addRef();
        s_savedMaterials.push_back(saved);
        if (pMat->pTexture)
            pMaterial->setTexture(pMat->pTexture);
        // an alpha-0 colour (servers send 00ffffff and the like) leaves the material as it is, sa-mp shows these
        if (pMat->byteType == 1 && (pMat->dwColor >> 24))
        {
            CRGBA col = ArgbToRGBA(pMat->dwColor);
            rw::RGBA rgba = {col.red, col.green, col.blue, col.alpha};
            pMaterial->color = rgba;
            bColour = true;
        }
    }
    if (bColour)
    {
        SavedGeometry saved = {pGeometry, pGeometry->flags};
        s_savedGeometries.push_back(saved);
        // prelit stays, librw picks the vertex layout when it first instances the shared geometry, so
        // a cleared flag there drops prelight for every user of the model and leaves it unlit, the colour multiplies it
        pGeometry->flags = saved.flags | rw::Geometry::MODULATE;
    }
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
    return true;
}

bool ObjectHasMaterials(CObject* pObject)
{
    return !s_objects.empty() && s_objects.find(pObject) != s_objects.end();
}

void ObjectMaterialRenderEnd(CObject* pObject)
{
    for (size_t i = s_savedMaterials.size(); i-- > 0;)
    {
        SavedMaterial& saved = s_savedMaterials[i];
        saved.pMaterial->setTexture(saved.pTexture);
        if (saved.pTexture)
            saved.pTexture->destroy();
        saved.pMaterial->color = saved.color;
    }
    for (size_t i = s_savedGeometries.size(); i-- > 0;)
        s_savedGeometries[i].pGeometry->flags = s_savedGeometries[i].flags;
    s_savedMaterials.clear();
    s_savedGeometries.clear();
    s_pRendering = nullptr;
}
