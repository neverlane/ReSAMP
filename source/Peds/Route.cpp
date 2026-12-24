#include "Route.h"

#include "../Vehicles/HandlingMgr.h"
#include "../World/Camera/Camera.h"
#include "../World/Pools.h"

void* CPointRoute::operator new(size_t nSize)
{
    return CPools::GetPointRoutePool().New();
}

void CPointRoute::operator delete(void* pVoid)
{
    CPools::GetPointRoutePool().Delete((CPointRoute*)pVoid);
}
