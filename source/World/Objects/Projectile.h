#pragma once

#include "../../Core/_types.h"
#include "Object.h"

// CProjectile adds no members
class CProjectile : public CObject
{
public:
    CProjectile(int32 nModelIndex);
    virtual ~CProjectile();
};
