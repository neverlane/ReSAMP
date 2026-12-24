//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#pragma once

#include "CryptoContext.h"

// the largest modulus a key can hold, in bytes
#define KEYPAIR_MAX_MODULUS_SIZE 512

class CKeyPair
{
private:
    // the public key's parts in place of the wincrypt key (HCRYPTKEY): the modulus little endian, as a
    // PUBLICKEYBLOB has it
    bool m_bLoaded;
    uint32 m_dwPubExp;
    uint32 m_dwModulusSize;
    uint8 m_pbModulus[KEYPAIR_MAX_MODULUS_SIZE];

public:
    CKeyPair(CCryptoContext* pContext);

    ~CKeyPair(void);

    void LoadFromMemory(uint32 dwPubKeySize, uint8* pbPubKeyBlob, uint8 bytXORKey);

    void ReleaseKey();

    // the key's parts, the original handed the wincrypt key to CryptVerifySignature (GetContainer)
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
