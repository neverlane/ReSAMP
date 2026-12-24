#include "TxdStore.h"

#include "../../Core/KeyGen.h"
#include "../../Core/Log.h"

#include <stdio.h>

#define rwID_TXDPARENTPLUGIN 0x0253F2F5

#include "TexDb.h"
#include "TxdLoad.h"

static int32 ms_txdPluginOffset;
int32 CTxdStore::ms_lastSlotFound;
rw::TexDictionary* CTxdStore::ms_pStoredTxd;
CPool<TxdDef, TxdDef>* CTxdStore::ms_pTxdPool;
static int16 gSpecialSlots[4];
static void (*s_pUnusedCB)(int32 index);

void* TxdParentConstructor(void* pTxd, int32 offset, int32 size)
{
    *(rw::TexDictionary**)((uint8*)pTxd + ms_txdPluginOffset) = NULL;
    return pTxd;
}

void* TxdParentDestructor(void* pTxd, int32 offset, int32 size)
{
    return pTxd;
}

void* TxdParentCopyConstructor(void* pDestTxd, void* pSrcTxd, int32 offset, int32 size)
{
    *(rw::TexDictionary**)((uint8*)pDestTxd + ms_txdPluginOffset) = *(rw::TexDictionary* const*)((const uint8*)pSrcTxd + ms_txdPluginOffset);
    return pDestTxd;
}

rw::Texture* TxdStoreLoadCB(const char* pTexname, const char* pMaskName);

void CTxdStore::Initialise(void (*pUnusedCB)(int32 index))
{
    s_pUnusedCB = pUnusedCB;
    if (ms_pTxdPool == NULL)
        ms_pTxdPool = new CPool<TxdDef, TxdDef>(TXDSTORE_SIZE, "TexDictionary");

    for (int32 i = 0; i < 4; i++)
        gSpecialSlots[i] = AddTxdSlot("*");

    rw::Texture::findCB = TxdStoreFindCB;
    rw::Texture::readCB = TxdStoreLoadCB;
}

bool CTxdStore::PluginAttach()
{
    int plugInSize = sizeof(rw::TexDictionary*);
    ms_txdPluginOffset = rw::TexDictionary::registerPlugin(plugInSize, rwID_TXDPARENTPLUGIN, TxdParentConstructor, TxdParentDestructor, TxdParentCopyConstructor);

    return ms_txdPluginOffset != -1;
}

void CTxdStore::Shutdown()
{
    delete ms_pTxdPool;
}

void CTxdStore::GameShutdown()
{
    for (int32 i = 0; i < TXDSTORE_SIZE; i++)
    {
        if (IsValidSlot(i) && GetNumRefs(i) == 0)
            RemoveTxdSlot(i);
    }
}

int32 CTxdStore::AddTxdSlot(const char* pName)
{
    TxdDef* pTxdDef = ms_pTxdPool->New();

    pTxdDef->pTxd = NULL;
    pTxdDef->refCount = 0;
    pTxdDef->parentId = -1;

    pTxdDef->m_hashKey = CKeyGen::GetUppercaseKey(pName);
    StrCopy(pTxdDef->name, pName);

    return ms_pTxdPool->GetJustIndex(pTxdDef);
}

void CTxdStore::RemoveTxdSlot(int32 index)
{
    TxdDef* pTxdDef = ms_pTxdPool->GetSlot(index);

    if (pTxdDef->pTxd)
        pTxdDef->pTxd->destroy();

    ms_pTxdPool->Delete(ms_pTxdPool->GetSlot(index));
}

int32 CTxdStore::FindTxdSlot(const char* pName)
{
    TxdDef* pTxdDef;
    uint32 key = CKeyGen::GetUppercaseKey(pName);

    for (int32 i = ms_lastSlotFound; i >= 0; i--)
    {
        pTxdDef = ms_pTxdPool->GetSlot(i);

        if (pTxdDef && pTxdDef->m_hashKey == key)
        {
            ms_lastSlotFound = i;
            return i;
        }
    }

    for (int32 i = ms_lastSlotFound + 1; i < ms_pTxdPool->GetSize(); i++)
    {
        pTxdDef = ms_pTxdPool->GetSlot(i);

        if (pTxdDef && pTxdDef->m_hashKey == key)
        {
            ms_lastSlotFound = i;
            return i;
        }
    }

    return -1;
}

bool CTxdStore::LoadTxd(int32 index, const char* pFilename)
{
    char path[260];
    rw::Stream* pStream;

    StrPrintf(path, "%s", pFilename);

    // the original tried a missing file again forever
    pStream = StreamOpenFileRead(path);

    bool bResult = false;
    if (pStream)
    {
        bResult = LoadTxd(index, pStream);
        if (!bResult)
            CFileMgr::LogError("txd couldn't be read: %s", path);
        StreamClose(pStream);
    }

    // an empty one, the callers make it current and look for textures in it
    if (!bResult)
        ms_pTxdPool->GetSlot(index)->pTxd = rw::TexDictionary::create();

    return bResult;
}

void CTxdStore::SetupTxdParent(int32 index)
{
    TxdDef* pTxdDef = ms_pTxdPool->GetSlot(index);

    if (pTxdDef->parentId != -1)
    {
        TxdDef* pParentTxdDef = ms_pTxdPool->GetSlot(pTxdDef->parentId);

        SetTxdParent(pTxdDef->pTxd, pParentTxdDef->pTxd);
        AddRef(pTxdDef->parentId);
    }
}

bool CTxdStore::LoadTxd(int32 index, rw::Stream* pStream)
{
    TxdDef* pTxdDef = ms_pTxdPool->GetSlot(index);

    if (rw::findChunk(pStream, rw::ID_TEXDICTIONARY, NULL, NULL))
    {
        pTxdDef->pTxd = RwTexDictionaryGtaStreamRead(pStream);

        if (pTxdDef->pTxd)
            SetupTxdParent(index);

        return pTxdDef->pTxd != NULL;
    }

    return false;
}

bool CTxdStore::StartLoadTxd(int32 index, rw::Stream* pStream)
{
    TxdDef* pTxdDef = ms_pTxdPool->GetSlot(index);

    if (rw::findChunk(pStream, rw::ID_TEXDICTIONARY, NULL, NULL))
    {
        pTxdDef->pTxd = RwTexDictionaryGtaStreamRead1(pStream);

        return pTxdDef->pTxd != NULL;
    }

    return false;
}

bool CTxdStore::FinishLoadTxd(int32 index, rw::Stream* pStream)
{
    TxdDef* pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->pTxd = RwTexDictionaryGtaStreamRead2(pStream, pTxdDef->pTxd);

    if (pTxdDef->pTxd)
        SetupTxdParent(index);

    return pTxdDef->pTxd != NULL;
}

void CTxdStore::Create(int32 index)
{
    TxdDef* pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->pTxd = rw::TexDictionary::create();
}

void CTxdStore::CreateEmpty(int32 index)
{
    Create(index);
    SetupTxdParent(index);
}

rw::Texture* RemoveIfRefCountIsGreaterThanOne(rw::Texture* pTexture, void* pData)
{
    if (pTexture->refCount > 1)
    {
        pTexture->destroy();
        pTexture->dict->remove(pTexture);
    }

    return pTexture;
}

void CTxdStore::RemoveTxd(int32 index)
{
    TxdDef* pTxdDef = ms_pTxdPool->GetSlot(index);

    if (pTxdDef->pTxd)
    {
        FORLIST(lnk, pTxdDef->pTxd->textures) if (!RemoveIfRefCountIsGreaterThanOne(rw::Texture::fromDict(lnk), NULL)) break;
        pTxdDef->pTxd->destroy();
    }

    if (pTxdDef->parentId != -1)
        RemoveRef(pTxdDef->parentId);

    pTxdDef->pTxd = NULL;
}

bool CTxdStore::GetTxdKey(rw::TexDictionary* pTxd, uint32* pKey)
{
    if (pTxd == NULL)
        return false;

    for (int32 i = 0; i < ms_pTxdPool->GetSize(); i++)
    {
        TxdDef* pTxdDef = ms_pTxdPool->GetSlot(i);

        if (pTxdDef && pTxdDef->pTxd == pTxd)
        {
            *pKey = pTxdDef->m_hashKey;
            return true;
        }
    }
    return false;
}

void CTxdStore::SetCurrentTxd(int32 index)
{
    TxdDef* pTxdDef = ms_pTxdPool->GetSlot(index);

    rw::TexDictionary::setCurrent(pTxdDef->pTxd);
}

void CTxdStore::PushCurrentTxd()
{
    ms_pStoredTxd = rw::TexDictionary::getCurrent();
}

void CTxdStore::PopCurrentTxd()
{
    rw::TexDictionary::setCurrent(ms_pStoredTxd);
    ms_pStoredTxd = NULL;
}

void CTxdStore::AddRef(int32 index)
{
    TxdDef* pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->refCount++;
}

void CTxdStore::RemoveRef(int32 index)
{
    TxdDef* pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->refCount--;

    if (pTxdDef->refCount <= 0)
        s_pUnusedCB(index);
}

void CTxdStore::RemoveRefWithoutDelete(int32 index)
{
    TxdDef* pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->refCount--;
}

int32 CTxdStore::GetNumRefs(int32 index)
{
    TxdDef* pTxdDef = ms_pTxdPool->GetSlot(index);

    return pTxdDef->refCount;
}

int32 CTxdStore::GetSpecialTxdSlot(int32 index)
{
    return gSpecialSlots[index];
}

void CTxdStore::SetTxdParent(rw::TexDictionary* pTxd, rw::TexDictionary* pParent)
{
    *(rw::TexDictionary**)((uint8*)pTxd + ms_txdPluginOffset) = pParent;
}

rw::TexDictionary* CTxdStore::GetTxdParent(rw::TexDictionary* pTxd)
{
    return *(rw::TexDictionary**)((uint8*)pTxd + ms_txdPluginOffset);
}

rw::Texture* TxdStoreLoadCB(const char* pTexname, const char* pMaskName)
{
    rw::TexDictionary* pCurrent = rw::TexDictionary::getCurrent();
    for (int32 i = 0; CLog::IsDebug() && pCurrent && *pTexname && i < TXDSTORE_SIZE; i++)
    {
        // an empty one stands for a missing file, that's logged already
        if (CTxdStore::IsValidSlot(i) && CTxdStore::GetTxd(i) == pCurrent)
        {
            if (!pCurrent->textures.isEmpty())
                CFileMgr::LogError("no texture \"%s\" in txd \"%s\"", pTexname, CTxdStore::GetTxdName(i));
            break;
        }
    }
    return NULL;
}

rw::Texture* CTxdStore::TxdStoreFindCB(const char* pTexname)
{
    rw::TexDictionary* pCurrent = rw::TexDictionary::getCurrent();

    while (pCurrent)
    {
        rw::Texture* pTexture = pCurrent->find(pTexname);

        if (pTexture)
        {
            TexDbTextureFound(pTexture, pTexname);
            return pTexture;
        }

        pCurrent = GetTxdParent(pCurrent);
    }

    return NULL;
}

int32 CTxdStore::GetNumLoaded()
{
    int32 numLoaded = 0;
    for (int32 i = 0; i < ms_pTxdPool->GetSize(); i++)
    {
        TxdDef* pDef = ms_pTxdPool->GetSlot(i);
        if (pDef && pDef->pTxd)
            numLoaded++;
    }
    return numLoaded;
}
