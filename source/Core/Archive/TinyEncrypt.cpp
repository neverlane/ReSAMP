//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

//
// This is a modified XTEA algorithm with a streaming
// mode of operation -- specifically CBC
//

#include "TinyEncrypt.h"

#include <string.h>

#define TEA_ROUNDS 32
#define TEA_DELTA 0x9E3779B9

void CTinyEncrypt::SetKey(const uint8* pbKey, uint8 bytXORKey)
{
    memcpy(m_pdwKey, pbKey, TEA_KEY_SIZE);

    if (bytXORKey != 0)
    {
        uint8* pbKeyRef = reinterpret_cast<uint8*>(m_pdwKey);
        for (uint32 i = 0; i < TEA_KEY_SIZE; i++)
            pbKeyRef[i] ^= bytXORKey;
    }
}

void CTinyEncrypt::DecryptData(uint32 dwLength, uint8* pbData)
{
    uint32 dwBlocks = dwLength / 8;
    for (uint32 i = 0; i < dwBlocks; i++)
    {
        // the words copied out, the data needn't be aligned for them
        uint32 dwV0, dwV1;
        memcpy(&dwV0, pbData + i * 8, sizeof(uint32));
        memcpy(&dwV1, pbData + i * 8 + 4, sizeof(uint32));
        DecryptBlock(dwV0, dwV1);
        memcpy(pbData + i * 8, &dwV0, sizeof(uint32));
        memcpy(pbData + i * 8 + 4, &dwV1, sizeof(uint32));
    }
}

void CTinyEncrypt::DecryptBlock(uint32& dwV0, uint32& dwV1)
{
    uint32 dwSum = (uint32)TEA_DELTA * TEA_ROUNDS;

    uint32 dwV0old = dwV0;
    uint32 dwV1old = dwV1;

    for (uint32 i = 0; i < TEA_ROUNDS; i++)
    {
        dwV1 -= ((dwV0 << 4 ^ dwV0 >> 5) + dwV0) ^ (dwSum + m_pdwKey[dwSum >> 11 & 3]);
        dwSum -= TEA_DELTA;
        dwV0 -= ((dwV1 << 4 ^ dwV1 >> 5) + dwV1) ^ (dwSum + m_pdwKey[dwSum & 3]);
    }

    m_pdwKey[0] ^= dwV0old;
    m_pdwKey[1] ^= dwV1old;
    m_pdwKey[2] ^= dwV0old;
    m_pdwKey[3] ^= dwV1old;
}
