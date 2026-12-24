//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#include "CryptoContext.h"

CCryptoContext::CCryptoContext(void)
{
    // no provider to open (CryptAcquireContextA), nothing can fail
}

CCryptoContext::~CCryptoContext(void)
{
    // no provider to release or key set to delete
}
