#include "Building.h"

#include "../../Collision/CollisionGrid.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../Pools.h"
#include "../Streaming/Streaming.h"

CBuilding::CBuilding()
{
    SetTypeBuilding();
    SetUsesCollision(true);
}

void* CBuilding::operator new(size_t nSize) noexcept
{
    return CPools::GetBuildingPool().New();
}

void CBuilding::operator delete(void* pVoid)
{
    CPools::GetBuildingPool().Delete((CBuilding*)pVoid);
}

void CBuilding::ReplaceWithNewModel(int32 index)
{
    DeleteRwObject();

    if (CModelInfo::GetModelInfo(m_nModelIndex)->GetNumRefs() == 0)
        CStreaming::RemoveModel(m_nModelIndex);

    m_nModelIndex = index;
    // the new one has another collision
    CCollisionGrid::BuildingsChanged();
}

bool IsBuildingPointerValid(CBuilding* pBuilding)
{
    if (pBuilding == NULL)
        return false;
    if (CPools::GetBuildingPool().IsValidPtr(pBuilding))
        return true;
    return false;
}

void CAnimatedBuilding::PreRender()
{
    if (m_pRwObject)
    {
        CEntity::PreRender();

        UpdateRwFrame();
        UpdateRpHAnim();
    }
}
