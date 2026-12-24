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
    static uint32 ms_dwRounds;
    static uint32 ms_dwInitDelta;
    static uint32 ms_dwInitSum;
    static bool ms_bInitDone;

    uint32 m_pdwKey[TEA_KEY_SIZE / sizeof(uint32)];

    void DecryptBlock(uint32& dwV0, uint32& dwV1);

public:
    CTinyEncrypt(void);
    ~CTinyEncrypt(void);

    void SetKey(uint8* pbKey, uint8 bytXORKey);

    void DecryptData(uint32 dwLength, uint8* pbData);
};
