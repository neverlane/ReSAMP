#pragma once

#include "../Entity/Entity.h"

#include <stddef.h>

class CDummy : public CEntity
{
public:
    CDummy();
    virtual ~CDummy();
    static void* operator new(size_t nSize);
    static void operator delete(void* pVoid);
};

bool IsDummyPointerValid(CDummy* pDummy);
bool IsDummyPointerValid_NotInWorld(CDummy* pDummy);
