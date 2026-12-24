//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#include "ArchiveFS.h"

#include "../Platform/platform.h"
#include "CryptoContext.h"
#include "Hasher.h"
#include "KeyPair.h"
#include "Obfuscator.h"
#include "Signer.h"
#include "TinyEncrypt.h"

#include <stdio.h>
#include <string.h>

uint32 CArchiveFS::ms_dwHashInit = OBFUSCATE_DATA(0x9E3779B9);

CArchiveFS::CArchiveFS(void)
{
    m_dwNumEntries = SAA_MAX_ENTRIES;
    m_bLoaded = false;
    m_bEntriesLoaded = false;
    // the stream and the mask start cleared
    m_pStream = NULL;
    m_dwObfsMask = 0;
}

// the stream is closed, the original's destructor left it open
CArchiveFS::~CArchiveFS(void)
{
    Unload();
}

uint32 CArchiveFS::HashString(const char* szString)
{
    // This is an implementation of the Jenkins hash

#define mix(a, b, c)                                                                                                                                                               \
    {                                                                                                                                                                              \
        a -= b;                                                                                                                                                                    \
        a -= c;                                                                                                                                                                    \
        a ^= (c >> 13);                                                                                                                                                            \
        b -= c;                                                                                                                                                                    \
        b -= a;                                                                                                                                                                    \
        b ^= (a << 8);                                                                                                                                                             \
        c -= a;                                                                                                                                                                    \
        c -= b;                                                                                                                                                                    \
        c ^= (b >> 13);                                                                                                                                                            \
        a -= b;                                                                                                                                                                    \
        a -= c;                                                                                                                                                                    \
        a ^= (c >> 12);                                                                                                                                                            \
        b -= c;                                                                                                                                                                    \
        b -= a;                                                                                                                                                                    \
        b ^= (a << 16);                                                                                                                                                            \
        c -= a;                                                                                                                                                                    \
        c -= b;                                                                                                                                                                    \
        c ^= (b >> 5);                                                                                                                                                             \
        a -= b;                                                                                                                                                                    \
        a -= c;                                                                                                                                                                    \
        a ^= (c >> 3);                                                                                                                                                             \
        b -= c;                                                                                                                                                                    \
        b -= a;                                                                                                                                                                    \
        b ^= (a << 10);                                                                                                                                                            \
        c -= a;                                                                                                                                                                    \
        c -= b;                                                                                                                                                                    \
        c ^= (b >> 15);                                                                                                                                                            \
    }

    const uint8* k = (const uint8*)szString;
    uint32 initval = 0x12345678;
    uint32 length;

    length = (uint32)strlen(szString);

    uint32 a, b, c, len;

    /* Set up the internal state */
    len = length;
    a = b = UNOBFUSCATE_DATA(ms_dwHashInit); /* the golden ratio; an arbitrary value */
    c = initval;                             /* the previous hash value */

    /*---------------------------------------- handle most of the key */
    while (len >= 12)
    {
        a += (k[0] + ((uint32)k[1] << 8) + ((uint32)k[2] << 16) + ((uint32)k[3] << 24));
        b += (k[4] + ((uint32)k[5] << 8) + ((uint32)k[6] << 16) + ((uint32)k[7] << 24));
        c += (k[8] + ((uint32)k[9] << 8) + ((uint32)k[10] << 16) + ((uint32)k[11] << 24));
        mix(a, b, c);
        k += 12;
        len -= 12;
    }

    /*------------------------------------- handle the last 11 bytes */
    c += length;
    switch (len) /* all the case statements fall through */
    {
        case 11:
            c += ((uint32)k[10] << 24);
            [[fallthrough]];
        case 10:
            c += ((uint32)k[9] << 16);
            [[fallthrough]];
        case 9:
            c += ((uint32)k[8] << 8);
            /* the first byte of c is reserved for the length */
            [[fallthrough]];
        case 8:
            b += ((uint32)k[7] << 24);
            [[fallthrough]];
        case 7:
            b += ((uint32)k[6] << 16);
            [[fallthrough]];
        case 6:
            b += ((uint32)k[5] << 8);
            [[fallthrough]];
        case 5:
            b += k[4];
            [[fallthrough]];
        case 4:
            a += ((uint32)k[3] << 24);
            [[fallthrough]];
        case 3:
            a += ((uint32)k[2] << 16);
            [[fallthrough]];
        case 2:
            a += ((uint32)k[1] << 8);
            [[fallthrough]];
        case 1:
            a += k[0];
            /* case 0: nothing left to add */
    }
    mix(a, b, c);
    /*-------------------------------------------- report the result */
    return c;

#undef mix
}

void CArchiveFS::LoadEntries()
{
    // Verify the Archive Signature, and decode the Entry block
    CCryptoContext context;
    CKeyPair keyPair(&context);
    CHasher hasher(&context);
    CSigner signer;
    CTinyEncrypt tinyEnc;
    uint32 i;

    // 1. Load the signature from the file
    uint32 dwSignSize = 128;
    uint8* pbSignature;
    uint32 dwSignDataEnd;

    pbSignature = new uint8[dwSignSize];
    m_pStream->Seek(-(int32)dwSignSize, CAbstractStream::SeekEnd);
    dwSignDataEnd = m_pStream->Tell();
    m_pStream->Read(pbSignature, dwSignSize);

    // 2. Hash the stuff (excluding the header and signature!)
    uint8* pbReadData;
    uint32 dwReadSize;
    const uint32 dwReadBlockSize = 10 * 1024;

    m_pStream->Seek(m_Header.SizeOf()); // start from the actual data section
    pbReadData = new uint8[dwReadBlockSize];
    for (i = m_Header.SizeOf(); i < dwSignDataEnd;)
    {
        dwReadSize = m_pStream->Read(pbReadData, dwReadBlockSize);
        // stops at the file's end, the original looped forever on a short read
        if (dwReadSize == 0)
            break;
        if (i + dwReadSize > dwSignDataEnd)
            hasher.AddData(dwSignDataEnd - i, pbReadData);
        else
            hasher.AddData(dwReadSize, pbReadData);
        i += dwReadSize;
    }
    delete[] pbReadData;

    // 3. Load the key and verify the signature
    bool bVerified;

    keyPair.LoadFromMemory(RSA_PUB_KEY_SIZE, (uint8*)RSA_PUB_KEY, RSA_XOR_KEY);
    signer.SetSignature(dwSignSize, pbSignature);
    bVerified = signer.VerifySignature(&hasher, &keyPair);

    delete[] pbSignature;

    DebugOutput(bVerified ? "ArchiveFS: RSA ok\n" : "ArchiveFS: RSA INVALID\n");

    // Set the obfuscation decoding mask based on the bVerified value
    m_dwObfsMask = (uint32)(-(int32)bVerified); // if its 1 (true), then 0xffffffff, else 0.

    // 4. Decode the TEA encrypted archive entry

    m_pStream->Seek((dwSignDataEnd - m_dwNumEntries * sizeof(SAA_ENTRY)));
    // a short read leaves zeroed entries, not the last archive's
    memset(m_pEntries, 0, sizeof(m_pEntries));
    m_pStream->Read(m_pEntries, sizeof(SAA_ENTRY), m_dwNumEntries);

    tinyEnc.SetKey((uint8*)TEA_KEY, TEA_XOR_KEY);
    tinyEnc.DecryptData(sizeof(SAA_ENTRY) * m_dwNumEntries, reinterpret_cast<uint8*>(m_pEntries));

    // 5. Build a binary tree of the entries.. it makes searching for files faster (since we have a
    //    huge index with fake entries)
    for (i = 0; i < m_dwNumEntries; i++)
    {
        m_EntryBTreeRoot.AddEntry(&m_pEntries[i]);
    }

    m_bEntriesLoaded = true;
}

bool CArchiveFS::Load(const char* szFileName)
{
    if (m_bLoaded)
        Unload();

    CFileStream* pFileStream = new CFileStream(szFileName, CFileStream::TypeBinary, CFileStream::ModeRead);
    m_pStream = pFileStream;

    m_bLoaded = true;

    // a file that isn't there or is too short fails the load, the original read from a null file
    if (!pFileStream->IsOpen() || !m_Header.Read(m_pStream))
    {
        Unload();
        return false;
    }

    m_Header.XorV2Identifier();

    if (!m_Header.VerifyIdentifier())
    {
        Unload();
        return false;
    }

    // too short for the entries and the signature fails the load, the original read before the file
    m_pStream->Seek(0, CAbstractStream::SeekEnd);
    if (m_pStream->Tell() < m_Header.SizeOf() + m_dwNumEntries * sizeof(SAA_ENTRY) + 128)
    {
        Unload();
        return false;
    }

    return true;
}

void CArchiveFS::Unload()
{
    if (!m_bLoaded)
        return;

    delete m_pStream;
    m_pStream = NULL;

    // the tree and its files' data go too, a later load builds them again
    m_EntryBTreeRoot.Clear();

    m_bLoaded = false;
    m_bEntriesLoaded = false;
}

uint32 CArchiveFS::GetNumFiles()
{
    if (!m_bLoaded)
        return 0;

    if (!m_bEntriesLoaded)
        LoadEntries();

    // the index is always full, its fake entries link to themselves
    uint32 dwNumFiles = 0;
    for (uint32 i = 0; i < m_dwNumEntries; i++)
    {
        SAA_ENTRY entry = m_pEntries[i];
        entry.dwDataBlock = UNOBFUSCATE_DATA(entry.dwDataBlock) ^ (entry.dwFileNameHash & m_dwObfsMask);
        if (entry.dwPrevEntry != i)
            dwNumFiles++;
    }
    return dwNumFiles;
}

bool CArchiveFS::IsVerified()
{
    if (!m_bLoaded)
        return false;

    if (!m_bEntriesLoaded)
        LoadEntries();

    return m_dwObfsMask != 0;
}

AFS_FILE_INDEX CArchiveFS::GetFileIndex(uint32 dwFileHash)
{
    // nothing is found before a load, the original read through the null stream
    if (!m_bLoaded)
        return FS_INVALID_FILE;

    if (!m_bEntriesLoaded)
        LoadEntries();

    AFS_ENTRYBT_NODE* node = m_EntryBTreeRoot.FindEntry(dwFileHash);

    if (node == NULL)
    {
        return FS_INVALID_FILE;
    }

    SAA_ENTRY saaEntry = *(node->pEntry); // Always make a copy of saaEntry before decrypting it
                                          // Otherwise, the data decryption will get messed up

    saaEntry.dwDataBlock = UNOBFUSCATE_DATA(saaEntry.dwDataBlock) ^ (saaEntry.dwFileNameHash & this->m_dwObfsMask);
    if (node->pEntry == &(m_pEntries[saaEntry.dwPrevEntry]))
        return FS_INVALID_FILE;

    // the node is the index
    return reinterpret_cast<AFS_FILE_INDEX>(node);
}

AFS_FILE_INDEX CArchiveFS::GetFileIndex(const char* szFileName)
{
    // PRE: szFileName must be the filename only (no paths!)

    if (!m_bLoaded)
        return FS_INVALID_FILE;

    if (!m_bEntriesLoaded)
        LoadEntries();

    // lowered here, ascii only as _strlwr_s in the c locale
    char szFileNameLC[GAME_MAX_PATH];
    snprintf(szFileNameLC, sizeof(szFileNameLC), "%s", szFileName);
    StrLower(szFileNameLC);

    uint32 dwHash = this->HashString(szFileNameLC);

    AFS_FILE_INDEX dwIndex = GetFileIndex(dwHash);

#ifdef _DEBUG
    if (dwIndex != FS_INVALID_FILE)
    {
        char szDebugMsg[1024];
        snprintf(szDebugMsg, sizeof(szDebugMsg), "ArchiveFS: Requested file: %s...\n", szFileNameLC);
        DebugOutput(szDebugMsg);
    }
#endif

    return dwIndex;
}

uint32 CArchiveFS::GetFileSize(AFS_FILE_INDEX dwFileIndex)
{
    AFS_ENTRYBT_NODE* node = reinterpret_cast<AFS_ENTRYBT_NODE*>(dwFileIndex);

    SAA_ENTRY saaEntry = *(node->pEntry); // Make a copy!
    saaEntry.dwDataBlock = UNOBFUSCATE_DATA(saaEntry.dwDataBlock) ^ (saaEntry.dwFileNameHash & this->m_dwObfsMask);
    return saaEntry.dwFileSize;
}

uint8* CArchiveFS::GetFileData(AFS_FILE_INDEX dwFileIndex)
{
    CTinyEncrypt tinyEnc;

    AFS_ENTRYBT_NODE* node = reinterpret_cast<AFS_ENTRYBT_NODE*>(dwFileIndex);

    SAA_ENTRY saaEntry = *(node->pEntry); // Make a copy!
    saaEntry.dwDataBlock = UNOBFUSCATE_DATA(saaEntry.dwDataBlock) ^ (saaEntry.dwFileNameHash & this->m_dwObfsMask);

    uint32 dwFileSize;

    if (node->pbData != NULL)
    {
        return node->pbData;
    }
    else
    {
        // Alloc memory (in blocks!)
        dwFileSize = saaEntry.dwFileSize;
        if (dwFileSize % SAA_BLOCK_SIZE != 0)
            dwFileSize += (SAA_BLOCK_SIZE - (dwFileSize % SAA_BLOCK_SIZE));

        node->pbData = new uint8[dwFileSize];

        // Determine offset to data
        SAA_ENTRY prevEntry;
        uint32 dwDataOffset = m_Header.SizeOf();

        if (saaEntry.dwPrevEntry != m_Header.headerV2.dwInvalidIndex)
        {
            prevEntry = saaEntry;
            // at most one step per entry, a chain that loops (a damaged archive) doesn't hang
            uint32 dwSteps = 0;
            do
            {
                prevEntry = m_pEntries[prevEntry.dwPrevEntry];
                prevEntry.dwDataBlock = UNOBFUSCATE_DATA(prevEntry.dwDataBlock) ^ (prevEntry.dwFileNameHash & this->m_dwObfsMask);

                dwFileSize = prevEntry.dwFileSize;
                if (dwFileSize % SAA_BLOCK_SIZE != 0)
                    dwFileSize += (SAA_BLOCK_SIZE - (dwFileSize % SAA_BLOCK_SIZE));
                dwDataOffset += dwFileSize;
            }
            while (prevEntry.dwPrevEntry != m_Header.headerV2.dwInvalidIndex && ++dwSteps < m_dwNumEntries);
        }

        m_pStream->Seek(dwDataOffset);

        // Load the data in blocks and decrypt it
        uint8* pbTEAKey = reinterpret_cast<uint8*>(this->m_pEntries) + (saaEntry.dwFileNameHash % (sizeof(SAA_ENTRY) * m_dwNumEntries - TEA_KEY_SIZE));

        tinyEnc.SetKey(pbTEAKey, 0);

        for (uint32 i = 0; i < saaEntry.dwFileSize; i += SAA_BLOCK_SIZE)
        {
            // a block cut short by the file's end is zero filled, not left uninitialised
            uint32 dwRead = m_pStream->Read(node->pbData + i, SAA_BLOCK_SIZE);
            if (dwRead < SAA_BLOCK_SIZE)
                memset(node->pbData + i + dwRead, 0, SAA_BLOCK_SIZE - dwRead);
            tinyEnc.DecryptData(SAA_BLOCK_SIZE, node->pbData + i);
        }

        return node->pbData;
    }
}
