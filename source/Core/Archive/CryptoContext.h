//----------------------------------------------------------
//
//   SA:MP Multiplayer Modification For GTA:SA
//   Copyright 2004-2006 SA:MP team
//
//----------------------------------------------------------

#pragma once

#include "../_types.h"

// the original acquired a wincrypt provider (PROV_RSA_FULL, container "SAMP") for the hasher and the key.
// sha-1 is raknet's and the rsa verify is CSigner's own, so the context holds no provider, only the reference count
class CCryptoContext
{
public:
    CCryptoContext(void);

    ~CCryptoContext(void);
};
