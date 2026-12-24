#pragma once

#include "../../Core/Templates/Pool.h"
#include "../../Core/_types.h"

typedef struct
{
    rw::TexDictionary* pTxd;
    int16 refCount;
    int16 parentId;
    uint32 m_hashKey;
    char name[24]; // for the log, cut to an image entry's length
} TxdDef;

// the texture dictionary slots (RESOURCE_ID_COL - RESOURCE_ID_TXD)
#define TXDSTORE_SIZE 5000

class CTxdStore
{
private:
    static CPool<TxdDef, TxdDef>* ms_pTxdPool;

public:
    static rw::TexDictionary* ms_pStoredTxd;

private:
    static int32 ms_lastSlotFound;

public:
    // pUnusedCB: a txd's last reference is gone
    static void Initialise(void (*pUnusedCB)(int32 index));
    static void Shutdown();
    static void GameShutdown();
    static bool PluginAttach();
    static int32 AddTxdSlot(const char* pName);
    static void RemoveTxdSlot(int32 index);
    static bool IsValidSlot(int32 index)
    {
        return ms_pTxdPool->GetSlot(index) != NULL;
    }
    static rw::TexDictionary* GetTxd(int32 index)
    {
        return ms_pTxdPool->GetSlot(index)->pTxd;
    }
    static void SetParentTxdSlot(int32 index, int32 parent)
    {
        ms_pTxdPool->GetSlot(index)->parentId = parent;
    }
    static int32 GetParentTxdSlot(int32 index)
    {
        return ms_pTxdPool->GetSlot(index)->parentId;
    }
    static int32 FindTxdSlot(const char* pName);
    // the name key of the slot the dictionary is loaded in
    static bool GetTxdKey(rw::TexDictionary* pTxd, uint32* pKey);
    static const char* GetTxdName(int32 index)
    {
        return ms_pTxdPool->GetSlot(index)->name;
    }
    static void Create(int32 index);
    // in place of a file that isn't there: no textures of its own, its parent's are found
    static void CreateEmpty(int32 index);
    static bool LoadTxd(int32 index, const char* pFilename);
    static bool LoadTxd(int32 index, rw::Stream* pStream);
    static bool StartLoadTxd(int32 index, rw::Stream* pStream);
    static bool FinishLoadTxd(int32 index, rw::Stream* pStream);
    static void RemoveTxd(int32 index);
    static void SetCurrentTxd(int32 index);
    static void PushCurrentTxd();
    static void PopCurrentTxd();
    static void AddRef(int32 index);
    static void RemoveRef(int32 index);
    static void RemoveRefWithoutDelete(int32 index);
    static int32 GetNumRefs(int32 index);
    // the dictionaries in memory, for the debug overlay
    static int32 GetNumLoaded();
    static int32 GetSpecialTxdSlot(int32 index);
    static rw::Texture* TxdStoreFindCB(const char* pTexname);

private:
    static void SetTxdParent(rw::TexDictionary* pTxd, rw::TexDictionary* pParent);
    static rw::TexDictionary* GetTxdParent(rw::TexDictionary* pTxd);
    static void SetupTxdParent(int32 index);
};
