//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#pragma once

#include "ArchiveCommon.h"

#include <stdio.h>

#define FS_INVALID_FILE (-1)

class CArchiveFS
{
private:
    FILE* m_pFile;
    SAA_FILE_HEADER m_Header;
    SAA_ENTRY m_aEntries[SAA_MAX_ENTRIES];            // as the file has them, tea decrypted but still obfuscated: the files' keys are taken from these bytes
    uint8* m_apFileData[SAA_MAX_ENTRIES];
    uint32 m_dwObfsMask;            // all bits set if the signature checked out, else 0

    bool VerifySignature(uint32 dwSignOffset);
    SAA_ENTRY GetEntry(uint32 dwIndex) const;

public:
    CArchiveFS();
    ~CArchiveFS();

    CArchiveFS(const CArchiveFS&) = delete;
    CArchiveFS& operator=(const CArchiveFS&) = delete;

    bool Load(const char* szFileName);            // once per object, false if the file isn't there or isn't an archive

    static uint32 HashFileName(const char* szFileName);

    int32 GetFileIndex(uint32 dwFileHash) const;
    uint32 GetFileSize(int32 nFileIndex) const;
    const uint8* GetFileData(int32 nFileIndex);            // stays until the archive is deleted

    uint32 GetNumFiles() const;
    bool IsVerified() const;            // whether the rsa signature checked out, an unsigned archive loads too
};
