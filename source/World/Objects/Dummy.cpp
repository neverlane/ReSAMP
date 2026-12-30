#include "Dummy.h"

#include "../../Vehicles/HandlingMgr.h"
#include "../Camera/Camera.h"
#include "../Pools.h"

CDummy::CDummy()
{
    SetTypeDummy();
}

CDummy::~CDummy() {}

void* CDummy::operator new(size_t nSize) noexcept
{
    return CPools::GetDummyPool().New();
}

void CDummy::operator delete(void* pVoid)
{
    CPools::GetDummyPool().Delete((CDummy*)pVoid);
}

bool IsDummyPointerValid(CDummy* pDummy)
{
    if (!IsDummyPointerValid_NotInWorld(pDummy))
        return false;
    return true;
}

bool IsDummyPointerValid_NotInWorld(CDummy* pDummy)
{
    int32 Index;

    if (!pDummy)
        return false;

    Index = CPools::GetDummyPool().GetJustIndex(pDummy);
    return Index >= 0 && Index < CPools::GetDummyPool().GetSize();
}
