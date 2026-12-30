//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#include "KeyPair.h"

// a PUBLICKEYBLOB: BLOBHEADER (type, version, reserved, algorithm), RSAPUBKEY (magic, bit length, public exponent),
// then the modulus little endian
#define KEYPAIR_PUBLICKEYBLOB 0x06
#define KEYPAIR_RSA1_MAGIC 0x31415352
#define KEYPAIR_BLOB_HEADER_SIZE 20

static uint32 KeyPairReadDword(const uint8* pbData, uint8 bytXORKey)
{
    uint32 dwValue = 0;
    for (int i = 0; i < 4; i++)
        dwValue |= (uint32)(uint8)(pbData[i] ^ bytXORKey) << (i * 8);
    return dwValue;
}

CKeyPair::CKeyPair()
{
    m_bLoaded = false;
    m_dwPubExp = 0;
    m_dwModulusSize = 0;
}

void CKeyPair::LoadFromMemory(uint32 dwPubKeySize, const uint8* pbPubKeyBlob, uint8 bytXORKey)
{
    m_bLoaded = false;

    if (dwPubKeySize < KEYPAIR_BLOB_HEADER_SIZE || (pbPubKeyBlob[0] ^ bytXORKey) != KEYPAIR_PUBLICKEYBLOB || KeyPairReadDword(pbPubKeyBlob + 8, bytXORKey) != KEYPAIR_RSA1_MAGIC)
        return;

    uint32 dwModulusSize = KeyPairReadDword(pbPubKeyBlob + 12, bytXORKey) / 8;
    if (dwModulusSize == 0 || dwModulusSize > KEYPAIR_MAX_MODULUS_SIZE || dwPubKeySize < KEYPAIR_BLOB_HEADER_SIZE + dwModulusSize)
        return;

    m_dwPubExp = KeyPairReadDword(pbPubKeyBlob + 16, bytXORKey);
    m_dwModulusSize = dwModulusSize;
    for (uint32 i = 0; i < dwModulusSize; i++)
        m_pbModulus[i] = pbPubKeyBlob[KEYPAIR_BLOB_HEADER_SIZE + i] ^ bytXORKey;
    m_bLoaded = true;
}
