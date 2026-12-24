//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#pragma once

#include "../_types.h"
#include "Stream.h"

// the client's reader only, the archive tool's writer side (ARCTOOL) isn't ported

// SAA_FILE_ID := {'S', 'A', 'M', 'P'} ignoring first 3 bits of each char
//	first 3 bits are 010 anyhow :)
#define SAA_FILE_ID 0x83433
#define SAA_FILE_VERSION 2
#define SAA_BLOCK_SIZE 2048

#define SAA_MAX_ENTRIES 256

#define SAA_MAX_FAKEDATA 120

// the bitfields are laid out lowest bit first, as msvc's and the itanium abi's both do on little endian
typedef struct _SAA_ENTRY
{
    uint32 dwFileNameHash;
    union
    {
        struct
        {
            uint32 dwPrevEntry : 8; // index to previous entry (link to fake entry if none)
            uint32 dwFileSize : 24; // 24bits = max filesize of 16mb
        };
        uint32 dwDataBlock;
    };
} SAA_ENTRY;
static_assert(sizeof(SAA_ENTRY) == 8, "SAA_ENTRY is the file's 8 bytes");

typedef struct _SAA_FILE_HEADER
{
    // This is a fake header
    struct VER1_HEADER
    {
        uint32 dwSAAV;
        uint32 dwFileCount;
        uint16 wFakeData[SAA_MAX_FAKEDATA];
    } headerV1; /* 248 bytes */

    struct VER2_HEADER
    {
        union
        {
            struct
            {
                uint32 dwSAMPID : 20;
                uint32 dwVersion : 3;
                uint32 dwSignSize : 8;
                uint32 dwPadding1 : 1;
            };
            uint32 dwCompleteID;
        };
        union
        {
            struct
            {
                uint32 dwPadding2 : 5;
                uint32 dwInvalidIndex : 8;
                uint32 dwPadding3 : 19;
            };
            uint32 dwXORKey;
        };
    } headerV2; /* 8 bytes */

    uint32 dwFakeDataSize;

    _SAA_FILE_HEADER()
    {
        dwFakeDataSize = SAA_MAX_FAKEDATA;
    }

    uint32 SizeOf()
    {
        return (sizeof(uint32) * 2 + sizeof(uint16) * dwFakeDataSize + sizeof(VER2_HEADER));
    }

    bool VerifyIdentifier()
    {
        return ((headerV2.dwSAMPID == SAA_FILE_ID) && (headerV2.dwVersion == SAA_FILE_VERSION));
    }

    void XorV2Identifier()
    {
        this->headerV2.dwCompleteID ^= this->headerV2.dwXORKey;
    }

    // false when the file is shorter than the header, the original read on regardless
    bool Read(CAbstractStream* pStream)
    {
        uint32 dwV1Size = sizeof(uint32) * 2 + sizeof(uint16) * dwFakeDataSize;
        if (pStream->Read(&headerV1, dwV1Size) != dwV1Size)
            return false;
        return pStream->Read(&headerV2, sizeof(VER2_HEADER)) == sizeof(VER2_HEADER);
    }

} SAA_FILE_HEADER;
static_assert(sizeof(SAA_FILE_HEADER::VER2_HEADER) == 8, "VER2_HEADER is the file's 8 bytes");
