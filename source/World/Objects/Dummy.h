#pragma once

#include "../Entity/Entity.h"

#include <stddef.h>

class CDummy : public CEntity
{
public:
    CDummy();
    virtual ~CDummy();
    // NULL when the pool is full, noexcept has new check it before the constructor runs
    static void* operator new(size_t nSize) noexcept;
    static void operator delete(void* pVoid);
};

bool IsDummyPointerValid(CDummy* pDummy);
bool IsDummyPointerValid_NotInWorld(CDummy* pDummy);
