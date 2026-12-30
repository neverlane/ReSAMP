#include "RemovedBuildings.h"

#include "../Objects/Dummy.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Pools.h"
#include "../Scene/StencilShadows.h"
#include "../World.h"
#include "Building.h"

#include <math.h>

// out of the world until the next gmx or disconnect, sa-mp 0.3.7 allows 1000 removals per player, some servers send more
#define MAX_REMOVED_BUILDINGS 5000
#define MAX_REMOVED_ENTITIES 8192

struct RemovedBuilding
{
    int iModel;            // -1 is every model
    CVector vecPos;
    float fRadius;
};

static RemovedBuilding s_RemovedBuildings[MAX_REMOVED_BUILDINGS];
static int s_iNumRemovedBuildings = 0;
static CEntity* s_pRemovedEntities[MAX_REMOVED_ENTITIES];
static int s_iNumRemovedEntities = 0;

static bool RemovalMatches(const RemovedBuilding& r, CEntity* pEntity)
{
    if (r.iModel != -1 && pEntity->m_nModelIndex != r.iModel)
        return false;
    // sa-mp's GameDistanceBetweenPoints (z, y, x order), so a negative radius matches nothing
    CVector d = pEntity->GetPosition() - r.vecPos;
    return sqrtf(d.z * d.z + d.y * d.y + d.x * d.x) <= r.fRadius;
}

static bool AnyRemovalMatches(CEntity* pEntity)
{
    for (int i = 0; i < s_iNumRemovedBuildings; i++)
        if (RemovalMatches(s_RemovedBuildings[i], pEntity))
            return true;
    return false;
}

static bool IsEntityRemoved(CEntity* pEntity)
{
    for (int i = 0; i < s_iNumRemovedEntities; i++)
        if (s_pRemovedEntities[i] == pEntity)
            return true;
    return false;
}

// bInWorld is false when the entity is already out of the world (an ipl entity not added yet, a dummy whose object
// was just deleted)
static void TakeOutOfWorld(CEntity* pEntity, bool bInWorld)
{
    if (IsEntityRemoved(pEntity) || s_iNumRemovedEntities >= MAX_REMOVED_ENTITIES)
        return;
    if (bInWorld)
        CWorld::Remove(pEntity);
    RemoveStencilShadow(pEntity);
    s_pRemovedEntities[s_iNumRemovedEntities++] = pEntity;
    // the lod stays, as sa-mp's: servers remove the lod model with its own call
}

static void ApplyRemoval(const RemovedBuilding& r)
{
    CBuildingPool& buildings = CPools::GetBuildingPool();
    for (int32 i = 0; i < buildings.GetSize(); i++)
    {
        CBuilding* pBuilding = buildings.GetSlot(i);
        if (pBuilding && RemovalMatches(r, pBuilding))
            TakeOutOfWorld(pBuilding, true);
    }
    // a dummy that became a real object is out of the world: the object is deleted and its dummy kept out
    CObjectPool& objects = CPools::GetObjectPool();
    for (int32 i = 0; i < objects.GetSize(); i++)
    {
        CObject* pObject = objects.GetSlot(i);
        if (!pObject || pObject->ObjectCreatedBy != RANDOM_OBJECT || !RemovalMatches(r, pObject))
            continue;
        CDummyObject* pDummy = pObject->GetRelatedDummy();
        if (!pDummy)
            continue;
        pDummy->m_nFlags.bIsVisible = true;
        pDummy->UpdateFromObject(pObject);
        CWorld::Remove(pObject);
        delete pObject;
        TakeOutOfWorld(pDummy, false);
    }
    CDummyPool& dummies = CPools::GetDummyPool();
    for (int32 i = 0; i < dummies.GetSize(); i++)
    {
        CDummy* pDummy = dummies.GetSlot(i);
        if (pDummy && RemovalMatches(r, pDummy))
            TakeOutOfWorld(pDummy, true);
    }
}

void RemoveBuilding(int iModel, const CVector& vecPos, float fRadius)
{
    // a removal sent again is kept once
    for (int i = 0; i < s_iNumRemovedBuildings; i++)
        if (s_RemovedBuildings[i].iModel == iModel && s_RemovedBuildings[i].fRadius == fRadius && s_RemovedBuildings[i].vecPos == vecPos)
            return;
    if (s_iNumRemovedBuildings >= MAX_REMOVED_BUILDINGS)
        return;
    RemovedBuilding& r = s_RemovedBuildings[s_iNumRemovedBuildings++];
    r.iModel = iModel;
    r.vecPos = vecPos;
    r.fRadius = fRadius;
    ApplyRemoval(r);
}

bool CanAddIplEntity(CEntity* pEntity)
{
    if (!s_iNumRemovedBuildings || !AnyRemovalMatches(pEntity))
        return true;
    TakeOutOfWorld(pEntity, false);
    return false;
}

bool IsRemovedBuilding(CEntity* pEntity)
{
    return s_iNumRemovedEntities && IsEntityRemoved(pEntity);
}

void ForgetRemovedBuilding(CEntity* pEntity)
{
    for (int i = 0; i < s_iNumRemovedEntities; i++)
    {
        if (s_pRemovedEntities[i] == pEntity)
        {
            s_pRemovedEntities[i] = s_pRemovedEntities[--s_iNumRemovedEntities];
            return;
        }
    }
}

static bool IsLiveWorldEntity(CEntity* pEntity)
{
    if (pEntity->GetIsTypeBuilding())
        return CPools::GetBuildingPool().IsValidPtr((CBuilding*)pEntity);
    if (pEntity->GetIsTypeDummy())
        return CPools::GetDummyPool().IsValidPtr((CDummy*)pEntity);
    return false;
}

void RestoreRemovedBuildings()
{
    int iCount = s_iNumRemovedEntities;
    s_iNumRemovedEntities = 0;
    s_iNumRemovedBuildings = 0;
    for (int i = 0; i < iCount; i++)
    {
        CEntity* pEntity = s_pRemovedEntities[i];
        if (IsLiveWorldEntity(pEntity))
            CWorld::Add(pEntity);
    }
}
