//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#include "Signer.h"

#include <string.h>

// CryptVerifySignatureA(CRYPT_NOHASHOID) done here: the signature, little endian as wincrypt keeps it, is
// raised to the public exponent modulo the key's modulus, and the block has to be pkcs #1 v1.5's type 1 padding
// around the bare sha-1 digest (no DigestInfo, that's what CRYPT_NOHASHOID leaves out): 00 01 ff .. ff 00 digest

// a number of KEYPAIR_MAX_MODULUS_SIZE bytes in 32 bit words, lowest first, and a word for the carry
#define SIGNER_MAX_WORDS (KEYPAIR_MAX_MODULUS_SIZE / 4 + 1)

// pkcs #1 v1.5 wants at least 8 bytes of padding
#define SIGNER_MIN_PADDING 8

static void SignerFromBytes(uint32* pdwOut, int nWords, const uint8* pbBytes, uint32 dwLength)
{
    memset(pdwOut, 0, nWords * sizeof(uint32));
    for (uint32 i = 0; i < dwLength; i++)
        pdwOut[i / 4] |= (uint32)pbBytes[i] << ((i % 4) * 8);
}

static int SignerCompare(const uint32* pdwA, const uint32* pdwB, int nWords)
{
    for (int i = nWords - 1; i >= 0; i--)
    {
        if (pdwA[i] != pdwB[i])
            return pdwA[i] < pdwB[i] ? -1 : 1;
    }
    return 0;
}

static void SignerSubtract(uint32* pdwA, const uint32* pdwB, int nWords)
{
    uint32 dwBorrow = 0;
    for (int i = 0; i < nWords; i++)
    {
        unsigned long long qwDiff = (unsigned long long)pdwA[i] - pdwB[i] - dwBorrow;
        pdwA[i] = (uint32)qwDiff;
        dwBorrow = (uint32)(qwDiff >> 63);
    }
}

static void SignerAdd(uint32* pdwA, const uint32* pdwB, int nWords)
{
    uint32 dwCarry = 0;
    for (int i = 0; i < nWords; i++)
    {
        unsigned long long qwSum = (unsigned long long)pdwA[i] + pdwB[i] + dwCarry;
        pdwA[i] = (uint32)qwSum;
        dwCarry = (uint32)(qwSum >> 32);
    }
}

// pdwOut = pdwA * pdwB mod pdwMod, all below pdwMod: shift and add from a's top bit, reduced each step
static void SignerMulMod(uint32* pdwOut, const uint32* pdwA, const uint32* pdwB, const uint32* pdwMod, int nWords)
{
    uint32 pdwResult[SIGNER_MAX_WORDS];
    memset(pdwResult, 0, sizeof(pdwResult));

    for (int nBit = (nWords - 1) * 32 - 1; nBit >= 0; nBit--)
    {
        // the result stays below the modulus, so doubling it fits in the carry word
        for (int i = nWords - 1; i > 0; i--)
            pdwResult[i] = (pdwResult[i] << 1) | (pdwResult[i - 1] >> 31);
        pdwResult[0] <<= 1;
        if (SignerCompare(pdwResult, pdwMod, nWords) >= 0)
            SignerSubtract(pdwResult, pdwMod, nWords);

        if ((pdwA[nBit / 32] >> (nBit % 32)) & 1)
        {
            SignerAdd(pdwResult, pdwB, nWords);
            if (SignerCompare(pdwResult, pdwMod, nWords) >= 0)
                SignerSubtract(pdwResult, pdwMod, nWords);
        }
    }

    memcpy(pdwOut, pdwResult, nWords * sizeof(uint32));
}

CSigner::CSigner(void)
{
    m_dwLength = 0;
    m_pbSignature = NULL;
}

CSigner::~CSigner(void)
{
    if (m_pbSignature != NULL)
        delete[] m_pbSignature;
}

void CSigner::SetSignature(uint32 dwLength, uint8* pbSignature)
{
    if (m_pbSignature != NULL)
        delete[] m_pbSignature;

    m_dwLength = dwLength;
    m_pbSignature = new uint8[dwLength];
    memcpy(m_pbSignature, pbSignature, m_dwLength);
}

bool CSigner::VerifySignature(CHasher* pHasher, CKeyPair* pKeyPair)
{
    if (m_pbSignature == NULL || !pKeyPair->IsLoaded())
        return false;

    // wincrypt takes a signature of the modulus' length only
    uint32 dwModulusSize = pKeyPair->GetModulusSize();
    if (m_dwLength != dwModulusSize || dwModulusSize < 3 + SIGNER_MIN_PADDING + HASHER_HASH_SIZE)
        return false;

    int nWords = (int)((dwModulusSize + 3) / 4) + 1;

    uint32 pdwModulus[SIGNER_MAX_WORDS];
    uint32 pdwSignature[SIGNER_MAX_WORDS];
    SignerFromBytes(pdwModulus, nWords, pKeyPair->GetModulus(), dwModulusSize);
    SignerFromBytes(pdwSignature, nWords, m_pbSignature, m_dwLength);

    if (SignerCompare(pdwSignature, pdwModulus, nWords) >= 0)
        return false;

    // left to right square and multiply over the exponent's bits
    uint32 pdwResult[SIGNER_MAX_WORDS];
    memset(pdwResult, 0, sizeof(pdwResult));
    pdwResult[0] = 1;

    uint32 dwExp = pKeyPair->GetPublicExponent();
    for (int nBit = 31; nBit >= 0; nBit--)
    {
        SignerMulMod(pdwResult, pdwResult, pdwResult, pdwModulus, nWords);
        if ((dwExp >> nBit) & 1)
            SignerMulMod(pdwResult, pdwResult, pdwSignature, pdwModulus, nWords);
    }

    // the block big endian, as pkcs #1 lays it out
    uint8 pbBlock[KEYPAIR_MAX_MODULUS_SIZE];
    for (uint32 i = 0; i < dwModulusSize; i++)
    {
        uint32 dwByte = dwModulusSize - 1 - i;
        pbBlock[i] = (uint8)(pdwResult[dwByte / 4] >> ((dwByte % 4) * 8));
    }

    uint8 pbHash[HASHER_HASH_SIZE];
    pHasher->GetHash(pbHash);

    uint32 dwPadEnd = dwModulusSize - HASHER_HASH_SIZE - 1;
    if (pbBlock[0] != 0x00 || pbBlock[1] != 0x01 || pbBlock[dwPadEnd] != 0x00)
        return false;
    for (uint32 i = 2; i < dwPadEnd; i++)
    {
        if (pbBlock[i] != 0xff)
            return false;
    }

    return memcmp(pbBlock + dwPadEnd + 1, pbHash, HASHER_HASH_SIZE) == 0;
}
