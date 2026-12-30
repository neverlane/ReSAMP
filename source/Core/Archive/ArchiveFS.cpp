//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#include "ArchiveFS.h"

#include "../Platform/platform.h"
#include "../SHA1.h"
#include "KeyPair.h"
#include "Obfuscator.h"
#include "Signer.h"
#include "TinyEncrypt.h"
#include "keys/pkey.h"
#include "keys/skey.h"

#include <algorithm>
#include <string.h>

static uint32 RoundToBlock(uint32 dwSize)
{
    return (dwSize + SAA_BLOCK_SIZE - 1) / SAA_BLOCK_SIZE * SAA_BLOCK_SIZE;
}

static void HashMix(uint32& a, uint32& b, uint32& c)
{
    a = (a - b - c) ^ (c >> 13);
    b = (b - c - a) ^ (a << 8);
    c = (c - a - b) ^ (b >> 13);
    a = (a - b - c) ^ (c >> 12);
    b = (b - c - a) ^ (a << 16);
    c = (c - a - b) ^ (b >> 5);
    a = (a - b - c) ^ (c >> 3);
    b = (b - c - a) ^ (a << 10);
    c = (c - a - b) ^ (b >> 15);
}

// the jenkins hash
static uint32 HashString(const char* szString)
{
    const uint8* k = (const uint8*)szString;
    uint32 length = (uint32)strlen(szString);
    uint32 len = length;

    uint32 a = 0x9E3779B9; /* the golden ratio; an arbitrary value */
    uint32 b = a;
    uint32 c = 0x12345678; /* the previous hash value */

    while (len >= 12)
    {
        a += (k[0] + ((uint32)k[1] << 8) + ((uint32)k[2] << 16) + ((uint32)k[3] << 24));
        b += (k[4] + ((uint32)k[5] << 8) + ((uint32)k[6] << 16) + ((uint32)k[7] << 24));
        c += (k[8] + ((uint32)k[9] << 8) + ((uint32)k[10] << 16) + ((uint32)k[11] << 24));
        HashMix(a, b, c);
        k += 12;
        len -= 12;
    }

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
    HashMix(a, b, c);
    return c;
}

CArchiveFS::CArchiveFS()
{
    m_pFile = NULL;
    m_dwObfsMask = 0;
    memset(&m_Header, 0, sizeof(m_Header));
    memset(m_aEntries, 0, sizeof(m_aEntries));
    memset(m_apFileData, 0, sizeof(m_apFileData));
}

CArchiveFS::~CArchiveFS()
{
    for (uint8* pbData : m_apFileData)
        delete[] pbData;
    if (m_pFile)
        fclose(m_pFile);
}

bool CArchiveFS::Load(const char* szFileName)
{
    m_pFile = GameFOpen(szFileName, "rb");
    if (!m_pFile || fread(&m_Header, sizeof(m_Header), 1, m_pFile) != 1)
        return false;

    m_Header.headerV2.dwCompleteID ^= m_Header.headerV2.dwXORKey;
    if (m_Header.headerV2.dwSAMPID != SAA_FILE_ID || m_Header.headerV2.dwVersion != SAA_FILE_VERSION)
        return false;

    fseek(m_pFile, 0, SEEK_END);
    uint32 dwFileSize = (uint32)ftell(m_pFile);
    if (dwFileSize < sizeof(m_Header) + sizeof(m_aEntries) + SAA_SIGNATURE_SIZE)
        return false;

    uint32 dwSignOffset = dwFileSize - SAA_SIGNATURE_SIZE;
    bool bVerified = VerifySignature(dwSignOffset);
    DebugOutput(bVerified ? "ArchiveFS: RSA ok\n" : "ArchiveFS: RSA INVALID\n");
    m_dwObfsMask = bVerified ? 0xffffffff : 0;

    fseek(m_pFile, dwSignOffset - sizeof(m_aEntries), SEEK_SET);
    if (fread(m_aEntries, sizeof(m_aEntries), 1, m_pFile) != 1)
        return false;

    CTinyEncrypt tinyEnc;
    tinyEnc.SetKey(TEA_KEY, TEA_XOR_KEY);
    tinyEnc.DecryptData(sizeof(m_aEntries), reinterpret_cast<uint8*>(m_aEntries));
    return true;
}

bool CArchiveFS::VerifySignature(uint32 dwSignOffset)
{
    CSHA1 sha1;
    sha1.Reset();

    uint8 pbBuffer[10 * 1024];
    fseek(m_pFile, sizeof(m_Header), SEEK_SET);
    for (uint32 dwLeft = dwSignOffset - sizeof(m_Header); dwLeft != 0;)
    {
        uint32 dwRead = (uint32)fread(pbBuffer, 1, std::min<uint32>(dwLeft, sizeof(pbBuffer)), m_pFile);
        if (dwRead == 0)
            return false;
        sha1.Update(pbBuffer, dwRead);
        dwLeft -= dwRead;
    }
    sha1.Final();

    uint8 pbHash[SIGNER_HASH_SIZE];
    sha1.GetHash(pbHash);

    uint8 pbSignature[SAA_SIGNATURE_SIZE];
    if (fread(pbSignature, sizeof(pbSignature), 1, m_pFile) != 1)
        return false;

    CKeyPair keyPair;
    keyPair.LoadFromMemory(RSA_PUB_KEY_SIZE, RSA_PUB_KEY, RSA_XOR_KEY);
    return SignerVerify(pbSignature, sizeof(pbSignature), pbHash, keyPair);
}

SAA_ENTRY CArchiveFS::GetEntry(uint32 dwIndex) const
{
    SAA_ENTRY entry = m_aEntries[dwIndex];
    entry.dwDataBlock = UNOBFUSCATE_DATA(entry.dwDataBlock) ^ (entry.dwFileNameHash & m_dwObfsMask);
    return entry;
}

uint32 CArchiveFS::GetNumFiles() const
{
    // the index is always full, its fake entries link to themselves
    uint32 dwNumFiles = 0;
    for (uint32 i = 0; i < SAA_MAX_ENTRIES; i++)
    {
        if (GetEntry(i).dwPrevEntry != i)
            dwNumFiles++;
    }
    return dwNumFiles;
}

bool CArchiveFS::IsVerified() const
{
    return m_dwObfsMask != 0;
}

uint32 CArchiveFS::HashFileName(const char* szFileName)
{
    char szFileNameLC[GAME_MAX_PATH];
    snprintf(szFileNameLC, sizeof(szFileNameLC), "%s", szFileName);
    StrLower(szFileNameLC);
    return HashString(szFileNameLC);
}

int32 CArchiveFS::GetFileIndex(uint32 dwFileHash) const
{
    for (uint32 i = 0; i < SAA_MAX_ENTRIES; i++)
    {
        if (m_aEntries[i].dwFileNameHash == dwFileHash)
            return GetEntry(i).dwPrevEntry != i ? (int32)i : FS_INVALID_FILE;
    }
    return FS_INVALID_FILE;
}

uint32 CArchiveFS::GetFileSize(int32 nFileIndex) const
{
    return GetEntry(nFileIndex).dwFileSize;
}

const uint8* CArchiveFS::GetFileData(int32 nFileIndex)
{
    if (m_apFileData[nFileIndex])
        return m_apFileData[nFileIndex];

    SAA_ENTRY entry = GetEntry(nFileIndex);

    // the file is after all the ones its chain of entries goes through. at most one step per entry, so
    // a damaged archive's looping chain doesn't hang
    uint32 dwOffset = sizeof(m_Header);
    uint32 dwPrev = entry.dwPrevEntry;
    for (uint32 dwSteps = 0; dwPrev != m_Header.headerV2.dwInvalidIndex && dwSteps < SAA_MAX_ENTRIES; dwSteps++)
    {
        SAA_ENTRY prevEntry = GetEntry(dwPrev);
        dwOffset += RoundToBlock(prevEntry.dwFileSize);
        dwPrev = prevEntry.dwPrevEntry;
    }

    // what's past the file's end is zero filled
    uint32 dwSize = RoundToBlock(entry.dwFileSize);
    uint8* pbData = new uint8[dwSize];
    fseek(m_pFile, dwOffset, SEEK_SET);
    uint32 dwRead = (uint32)fread(pbData, 1, dwSize, m_pFile);
    memset(pbData + dwRead, 0, dwSize - dwRead);

    // the key is a piece of the entries picked by the name's hash
    CTinyEncrypt tinyEnc;
    tinyEnc.SetKey(reinterpret_cast<const uint8*>(m_aEntries) + entry.dwFileNameHash % (sizeof(m_aEntries) - TEA_KEY_SIZE), 0);
    tinyEnc.DecryptData(dwSize, pbData);

    m_apFileData[nFileIndex] = pbData;
    return pbData;
}
