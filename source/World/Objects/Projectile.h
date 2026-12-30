#pragma once

#include "../../Core/_types.h"
#include "Object.h"

class CProjectile : public CObject
{
public:
    CProjectile(int32 nModelIndex);
    virtual ~CProjectile();
};
