//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#include "KeyPair.h"

#include <stdio.h>
#include <string.h>

// a PUBLICKEYBLOB: BLOBHEADER (type, version, reserved, algorithm), RSAPUBKEY (magic, bit length, public exponent),
// then the modulus little endian
#define KEYPAIR_PUBLICKEYBLOB 0x06
#define KEYPAIR_RSA1_MAGIC 0x31415352
#define KEYPAIR_BLOB_HEADER_SIZE 20

static uint32 KeyPairReadDword(const uint8* pbData)
{
    return pbData[0] | ((uint32)pbData[1] << 8) | ((uint32)pbData[2] << 16) | ((uint32)pbData[3] << 24);
}

CKeyPair::CKeyPair(CCryptoContext* pContext)
{
    m_bLoaded = false;
    m_dwPubExp = 0;
    m_dwModulusSize = 0;
}

CKeyPair::~CKeyPair(void)
{
    if (m_bLoaded)
        ReleaseKey();
}

void CKeyPair::ReleaseKey()
{
    m_bLoaded = false;
    m_dwPubExp = 0;
    m_dwModulusSize = 0;
}

void CKeyPair::LoadFromMemory(uint32 dwPubKeySize, uint8* pbPubKeyBlob, uint8 bytXORKey)
{
    uint8* pbKeyBlob;

    // Un-XOR keys from memory
    if (bytXORKey != 0)
    {
        pbKeyBlob = new uint8[dwPubKeySize];
        for (uint32 i = 0; i < dwPubKeySize; i++)
            pbKeyBlob[i] = pbPubKeyBlob[i] ^ bytXORKey;
    }
    else
    {
        pbKeyBlob = pbPubKeyBlob;
    }

    // the blob is read here in place of CryptImportKey, a blob that isn't an rsa public key loads nothing
    if (m_bLoaded)
        ReleaseKey();
    if (dwPubKeySize >= KEYPAIR_BLOB_HEADER_SIZE && pbKeyBlob[0] == KEYPAIR_PUBLICKEYBLOB && KeyPairReadDword(pbKeyBlob + 8) == KEYPAIR_RSA1_MAGIC)
    {
        uint32 dwModulusSize = KeyPairReadDword(pbKeyBlob + 12) / 8;
        if (dwModulusSize != 0 && dwModulusSize <= KEYPAIR_MAX_MODULUS_SIZE && dwPubKeySize >= KEYPAIR_BLOB_HEADER_SIZE + dwModulusSize)
        {
            m_dwPubExp = KeyPairReadDword(pbKeyBlob + 16);
            m_dwModulusSize = dwModulusSize;
            memcpy(m_pbModulus, pbKeyBlob + KEYPAIR_BLOB_HEADER_SIZE, dwModulusSize);
            m_bLoaded = true;
        }
    }

    if (bytXORKey != 0)
    {
        delete[] pbKeyBlob;
    }
}
