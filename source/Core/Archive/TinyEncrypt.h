//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#pragma once

#include "../_types.h"

#define TEA_KEY_SIZE 16

class CTinyEncrypt
{
private:
    uint32 m_pdwKey[TEA_KEY_SIZE / sizeof(uint32)];

    void DecryptBlock(uint32& dwV0, uint32& dwV1);

public:
    void SetKey(const uint8* pbKey, uint8 bytXORKey);

    void DecryptData(uint32 dwLength, uint8* pbData);            // whole 8 byte blocks only. the key goes on changing from call to call
};
