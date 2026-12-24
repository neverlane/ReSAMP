//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#pragma once

#include "ArchiveCommon.h"
#include "Obfuscator.h"
#include "Stream.h"
#include "keys/pkey.h"
#include "keys/skey.h"

#include <stddef.h>

// a file index is the entry's tree node, pointer wide (the original's DWORD truncates it on x64)
typedef uintptr_t AFS_FILE_INDEX;
#define FS_INVALID_FILE ((AFS_FILE_INDEX) - 1)

typedef struct _AFS_ENTRYBT_NODE
{
    SAA_ENTRY* pEntry;
    _AFS_ENTRYBT_NODE* pLNode;
    _AFS_ENTRYBT_NODE* pRNode;
    uint8* pbData;

    _AFS_ENTRYBT_NODE()
    {
        this->pEntry = NULL;
        this->pLNode = NULL;
        this->pRNode = NULL;
        this->pbData = NULL;
    }

    _AFS_ENTRYBT_NODE(SAA_ENTRY* pSAAEntry)
    {
        this->pEntry = pSAAEntry;
        this->pLNode = NULL;
        this->pRNode = NULL;
        this->pbData = NULL;
    }

    void AddEntry(SAA_ENTRY* pSAAEntry)
    {
        if (this->pEntry == NULL)
        {
            this->pEntry = pSAAEntry;
        }
        else
        {
            if (pSAAEntry->dwFileNameHash < this->pEntry->dwFileNameHash)
            {
                if (this->pLNode == NULL)
                    this->pLNode = new _AFS_ENTRYBT_NODE(pSAAEntry);
                else
                    this->pLNode->AddEntry(pSAAEntry);
            }
            else
            {
                if (this->pRNode == NULL)
                    this->pRNode = new _AFS_ENTRYBT_NODE(pSAAEntry);
                else
                    this->pRNode->AddEntry(pSAAEntry);
            }
        }
    }

    _AFS_ENTRYBT_NODE* FindEntry(uint32 dwHash)
    {
        // an empty tree finds nothing, the original read through the null entry
        if (this->pEntry == NULL)
            return NULL;

        if (this->pEntry->dwFileNameHash == dwHash)
        {
            return this;
        }
        else
        {
            if (dwHash < this->pEntry->dwFileNameHash)
            {
                if (this->pLNode == NULL)
                    return NULL;
                else
                    return this->pLNode->FindEntry(dwHash);
            }
            else
            {
                if (this->pRNode == NULL)
                    return NULL;
                else
                    return this->pRNode->FindEntry(dwHash);
            }
        }
    }

    // empties the tree, for an archive loaded again (the original's Unload left the old nodes in)
    void Clear()
    {
        if (this->pLNode != NULL)
            delete this->pLNode;
        if (this->pRNode != NULL)
            delete this->pRNode;
        if (this->pbData != NULL)
            delete[] this->pbData;
        this->pEntry = NULL;
        this->pLNode = NULL;
        this->pRNode = NULL;
        this->pbData = NULL;
    }

    ~_AFS_ENTRYBT_NODE()
    {
        if (this->pLNode != NULL)
            delete this->pLNode;
        if (this->pRNode != NULL)
            delete this->pRNode;
        if (this->pbData != NULL)
            delete[] this->pbData;
    }

} AFS_ENTRYBT_NODE;

#pragma pack(push, 1)
class CArchiveFS
{
private:
    bool m_bLoaded;
    CAbstractStream* m_pStream;
    bool m_bEntriesLoaded;
    SAA_FILE_HEADER m_Header;
    SAA_ENTRY m_pEntries[SAA_MAX_ENTRIES];
    AFS_ENTRYBT_NODE m_EntryBTreeRoot;
    uint32 m_dwObfsMask;
    uint32 m_dwNumEntries;

    void LoadEntries();

    static uint32 ms_dwHashInit;

    uint32 HashString(const char* szString);

public:
    CArchiveFS(void);

    virtual ~CArchiveFS(void);

    virtual bool Load(const char* szFileName);
    virtual void Unload();

    virtual AFS_FILE_INDEX GetFileIndex(uint32 dwFileHash);
    virtual AFS_FILE_INDEX GetFileIndex(const char* szFileName);
    virtual uint32 GetFileSize(AFS_FILE_INDEX dwFileIndex);
    virtual uint8* GetFileData(AFS_FILE_INDEX dwFileIndex);

    uint32 GetNumFiles();
    // whether the rsa signature checked out, an unsigned archive loads too
    bool IsVerified();
};
#pragma pack(pop)

extern CArchiveFS* g_pArchive;
