#pragma once

#include "../../Core/_types.h"
#include "../Entity/Entity.h"

#include <stddef.h>

class CBuilding : public CEntity
{
public:
    CBuilding();
    // NULL when the pool is full, noexcept has new check it before the constructor runs
    static void* operator new(size_t nSize) noexcept;
    static void operator delete(void* pVoid);
    void ReplaceWithNewModel(int32 index);
};

class CAnimatedBuilding : public CBuilding
{
public:
    CAnimatedBuilding() {}
    virtual void ProcessControl() {}
    virtual void ProcessCollision()
    {
        SetIsInSafePosition(true);
    }
    virtual void PreRender();
};

bool IsBuildingPointerValid(CBuilding* pBuilding);
