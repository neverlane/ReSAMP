//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#pragma once

#include "../_types.h"

#define KEYPAIR_MAX_MODULUS_SIZE 512            // the largest modulus a key can hold, in bytes

class CKeyPair
{
private:
    // the modulus is little endian, as a PUBLICKEYBLOB has it
    bool m_bLoaded;
    uint32 m_dwPubExp;
    uint32 m_dwModulusSize;
    uint8 m_pbModulus[KEYPAIR_MAX_MODULUS_SIZE];

public:
    CKeyPair();

    // reads a xored PUBLICKEYBLOB, one that isn't an rsa public key loads nothing
    void LoadFromMemory(uint32 dwPubKeySize, const uint8* pbPubKeyBlob, uint8 bytXORKey);

    bool IsLoaded() const
    {
        return m_bLoaded;
    }
    uint32 GetPublicExponent() const
    {
        return m_dwPubExp;
    }
    uint32 GetModulusSize() const
    {
        return m_dwModulusSize;
    }
    const uint8* GetModulus() const
    {
        return m_pbModulus;
    }
};
