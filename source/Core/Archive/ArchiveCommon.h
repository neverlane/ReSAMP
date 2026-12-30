//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#pragma once

#include "../_types.h"

// SAA_FILE_ID := {'S', 'A', 'M', 'P'} ignoring first 3 bits of each char
//	first 3 bits are 010 anyhow :)
#define SAA_FILE_ID 0x83433
#define SAA_FILE_VERSION 2
#define SAA_BLOCK_SIZE 2048

#define SAA_MAX_ENTRIES 256

#define SAA_MAX_FAKEDATA 120

#define SAA_SIGNATURE_SIZE 128            // the rsa signature at the file's end

// the bitfields are laid out lowest bit first, as msvc's and the itanium abi's both do on little endian
struct SAA_ENTRY
{
    uint32 dwFileNameHash;
    union
    {
        struct
        {
            uint32 dwPrevEntry : 8;            // index to previous entry (link to itself if the entry is fake)
            uint32 dwFileSize : 24;            // 24bits = max filesize of 16mb
        };
        uint32 dwDataBlock;
    };
};
VALIDATE_SIZE(SAA_ENTRY, 8);

struct SAA_FILE_HEADER
{
    // this is a fake header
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
};
VALIDATE_SIZE(SAA_FILE_HEADER, 256);
