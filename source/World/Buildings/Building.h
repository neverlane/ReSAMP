#pragma once

#include "../../Core/_types.h"
#include "../Entity/Entity.h"

#include <stddef.h>

// no members of its own
class CBuilding : public CEntity
{
public:
    CBuilding();
    static void* operator new(size_t nSize);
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

// building.cpp's
bool IsBuildingPointerValid(CBuilding* pBuilding);
