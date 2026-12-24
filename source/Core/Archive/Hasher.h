//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#pragma once

#include "CryptoContext.h"

#include <SHA1.h>

// sha-1, as the original's CALG_SHA1
#define HASHER_HASH_SIZE SHA1_LENGTH

class CHasher
{
private:
    // raknet's sha-1 in place of the wincrypt hash object (CryptCreateHash)
    CSHA1 m_Hash;
    bool m_bFinal;

public:
    CHasher(CCryptoContext* pContext);
    ~CHasher(void);

    void AddData(uint32 dwDataLength, uint8* pbData);

    // the digest itself, the original handed the wincrypt hash to CryptVerifySignature (GetContainer)
    void GetHash(uint8* pbHash);
};
