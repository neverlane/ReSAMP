//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#pragma once

#include "Hasher.h"
#include "KeyPair.h"

class CSigner
{
private:
    uint8* m_pbSignature;
    uint32 m_dwLength;

public:
    CSigner(void);
    ~CSigner(void);

    void SetSignature(uint32 dwLength, uint8* pbSignature);
    bool VerifySignature(CHasher* pHasher, CKeyPair* pKeyPair);
};
