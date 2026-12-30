//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#pragma once

#include "KeyPair.h"

#define SIGNER_HASH_SIZE 20

bool SignerVerify(const uint8* pbSignature, uint32 dwLength, const uint8* pbHash, const CKeyPair& keyPair);
