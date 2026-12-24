#include "CollisionGrid.h"

#include "../Core/Templates/PtrList.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"
#include "../World/EntryInfoNode.h"
#include "../World/Pools.h"

#include <tracy/Tracy.hpp>
#include <unordered_map>

#include <vector>

// cells of 4 metres, an entity is in every cell its bound sphere's square overlaps. Cells share buckets by a hash, a
// bucket only gives candidates and each is checked against the list it has to be in
static constexpr float CELL_SIZE = 4.0f;
static constexpr int32 NUM_BUCKETS = 4096;

bool CCollisionGrid::ms_bActive;
uint32 CCollisionGrid::ms_nBoundsStamp;

struct CGridEntry
{
    bool bInGrid;
    int32 nLeft, nBottom, nRight, nTop;
    uint32 nFoundStamp;
};

struct CGrid
{
    std::vector<int16> aBuckets[NUM_BUCKETS];
    std::vector<int16> aUsedBuckets;
    CGridEntry* pEntries;
    bool bVehicles;

    CPhysical* GetSlot(int32 index) const
    {
        if (bVehicles)
            return CPools::GetVehiclePool().GetSlot(index);
        return CPools::GetPedPool().GetSlot(index);
    }

    int32 GetIndex(CPhysical* pPhysical) const
    {
        if (bVehicles)
            return CPools::GetVehiclePool().GetJustIndex((CVehicle*)pPhysical);
        return CPools::GetPedPool().GetJustIndex((CPed*)pPhysical);
    }

    int32 GetSize() const
    {
        return bVehicles ? CPools::GetVehiclePool().GetSize() : CPools::GetPedPool().GetSize();
    }
};

static CGridEntry gaPedEntries[NUM_PEDS];
static CGridEntry gaVehicleEntries[NUM_VEHICLES];
static CGrid gPedGrid = {{}, {}, gaPedEntries, false};
static CGrid gVehicleGrid = {{}, {}, gaVehicleEntries, true};
static uint32 gnFoundStamp;

// the peds and vehicles with an m_pNOCollisionVehicle when the passes began: the passes only clear theirs
static std::vector<CPhysical*> gaNoCollisionPhysicals;

struct CSectorBound
{
    CVector centre;
    float radius;
    CEntity* pEntity;
};

struct CSectorBounds
{
    uint32 nStamp;
    std::vector<CSectorBound> aBounds;
};

static const size_t MAX_SECTORS_KEPT = 256;
static std::unordered_map<CPtrList*, CSectorBounds> gaSectorBounds;
// buildings don't change during the passes, theirs are good from here on
static uint32 gnBeginStamp;

static int32 CellFromCoord(float f)
{
    return (int32)CMaths::Floor(f / CELL_SIZE);
}

static std::vector<int16>& GetBucket(CGrid& grid, int32 x, int32 y)
{
    uint32 hash = ((uint32)x * 73856093u) ^ ((uint32)y * 19349663u);
    return grid.aBuckets[hash & (NUM_BUCKETS - 1)];
}

static void AddEntity(CGrid& grid, CPhysical* pPhysical, int32 index)
{
    CVector centre;
    pPhysical->GetBoundCentre(centre);
    float radius = pPhysical->GetBoundRadius();

    CGridEntry& entry = grid.pEntries[index];
    entry.bInGrid = true;
    entry.nLeft = CellFromCoord(centre.x - radius);
    entry.nRight = CellFromCoord(centre.x + radius);
    entry.nBottom = CellFromCoord(centre.y - radius);
    entry.nTop = CellFromCoord(centre.y + radius);

    for (int32 y = entry.nBottom; y <= entry.nTop; y++)
    {
        for (int32 x = entry.nLeft; x <= entry.nRight; x++)
        {
            std::vector<int16>& bucket = GetBucket(grid, x, y);
            if (bucket.empty())
                grid.aUsedBuckets.push_back((int16)(&bucket - grid.aBuckets));
            bucket.push_back((int16)index);
        }
    }
}

static void RemoveEntity(CGrid& grid, int32 index)
{
    CGridEntry& entry = grid.pEntries[index];
    if (!entry.bInGrid)
        return;
    entry.bInGrid = false;

    for (int32 y = entry.nBottom; y <= entry.nTop; y++)
    {
        for (int32 x = entry.nLeft; x <= entry.nRight; x++)
        {
            // an entity overlapping two cells of one bucket is in it twice, each cell takes one out
            std::vector<int16>& bucket = GetBucket(grid, x, y);
            for (size_t i = 0; i < bucket.size(); i++)
            {
                if (bucket[i] == index)
                {
                    bucket[i] = bucket.back();
                    bucket.pop_back();
                    break;
                }
            }
        }
    }
}

static void BeginGrid(CGrid& grid)
{
    int32 nSize = grid.GetSize();
    for (int32 i = 0; i < nSize; i++)
    {
        CPhysical* pPhysical = grid.GetSlot(i);
        grid.pEntries[i].bInGrid = false;
        if (!pPhysical)
            continue;
        if (pPhysical->m_listEntryInfo.GetHeadPtr())
            AddEntity(grid, pPhysical, i);
        if (pPhysical->m_pNOCollisionVehicle)
            gaNoCollisionPhysicals.push_back(pPhysical);
    }
}

static void EndGrid(CGrid& grid)
{
    for (size_t i = 0; i < grid.aUsedBuckets.size(); i++)
        grid.aBuckets[grid.aUsedBuckets[i]].clear();
    grid.aUsedBuckets.clear();
}

void CCollisionGrid::Begin()
{
    ZoneScopedN("CCollisionGrid::Begin");
    BeginGrid(gPedGrid);
    BeginGrid(gVehicleGrid);
    if (gaSectorBounds.size() > MAX_SECTORS_KEPT)
        gaSectorBounds.clear();
    gnBeginStamp = ++ms_nBoundsStamp;
    ms_bActive = true;
}

void CCollisionGrid::End()
{
    ZoneScopedN("CCollisionGrid::End");
    EndGrid(gPedGrid);
    EndGrid(gVehicleGrid);
    gaNoCollisionPhysicals.clear();
    ms_bActive = false;
}

void CCollisionGrid::Update(CEntity* pEntity)
{
    if (!ms_bActive || !(pEntity->GetIsTypePed() || pEntity->GetIsTypeVehicle()))
        return;

    CGrid& grid = pEntity->GetIsTypeVehicle() ? gVehicleGrid : gPedGrid;
    CPhysical* pPhysical = (CPhysical*)pEntity;
    int32 index = grid.GetIndex(pPhysical);
    RemoveEntity(grid, index);
    if (pPhysical->m_listEntryInfo.GetHeadPtr())
        AddEntity(grid, pPhysical, index);
}

static bool IsInList(CPhysical* pPhysical, CPtrListDoubleLink* pList)
{
    for (CEntryInfoNode* pNode = pPhysical->m_listEntryInfo.GetHeadPtr(); pNode; pNode = pNode->GetNextPtr())
    {
        if (pNode->GetListPtr() == pList)
            return true;
    }
    return false;
}

static void AddFound(CGrid& grid, CPhysical* pThis, CPhysical* pPhysical, int32 index, CPtrListDoubleLink* pList, CEntity** apFound, int32& nFound, int32 nMaxFound)
{
    CGridEntry& entry = grid.pEntries[index];
    if (entry.nFoundStamp == gnFoundStamp)
        return;
    entry.nFoundStamp = gnFoundStamp;

    if (pPhysical == pThis || nFound == nMaxFound || !IsInList(pPhysical, pList))
        return;

    // latest added first, as the list has them
    int32 j = nFound++;
    while (j > 0 && ((CPhysical*)apFound[j - 1])->m_nSectorListStamp < pPhysical->m_nSectorListStamp)
    {
        apFound[j] = apFound[j - 1];
        j--;
    }
    apFound[j] = pPhysical;
}

int32 CCollisionGrid::FindInList(CPhysical* pThis, const CVector& centre, float radius, CPtrListDoubleLink* pList, bool bVehicles, CEntity** apFound, int32 nMaxFound)
{
    CGrid& grid = bVehicles ? gVehicleGrid : gPedGrid;
    int32 nFound = 0;

    if (++gnFoundStamp == 0)
    {
        for (int32 i = 0; i < NUM_PEDS; i++)
            gaPedEntries[i].nFoundStamp = 0;
        for (int32 i = 0; i < NUM_VEHICLES; i++)
            gaVehicleEntries[i].nFoundStamp = 0;
        gnFoundStamp = 1;
    }

    int32 nLeft = CellFromCoord(centre.x - radius);
    int32 nRight = CellFromCoord(centre.x + radius);
    int32 nBottom = CellFromCoord(centre.y - radius);
    int32 nTop = CellFromCoord(centre.y + radius);

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            std::vector<int16>& bucket = GetBucket(grid, x, y);
            for (size_t i = 0; i < bucket.size(); i++)
            {
                int32 index = bucket[i];
                CGridEntry& entry = grid.pEntries[index];

                // a bucket holds other cells too
                if (x < entry.nLeft || x > entry.nRight || y < entry.nBottom || y > entry.nTop)
                    continue;

                AddFound(grid, pThis, grid.GetSlot(index), index, pList, apFound, nFound, nMaxFound);
            }
        }
    }

    CEntity* pNoCollision = pThis->m_pNOCollisionVehicle;
    if (pNoCollision && pNoCollision->GetIsTypeVehicle() == bVehicles && (pNoCollision->GetIsTypePed() || pNoCollision->GetIsTypeVehicle()))
        AddFound(grid, pThis, (CPhysical*)pNoCollision, grid.GetIndex((CPhysical*)pNoCollision), pList, apFound, nFound, nMaxFound);

    for (size_t i = 0; i < gaNoCollisionPhysicals.size(); i++)
    {
        CPhysical* pPhysical = gaNoCollisionPhysicals[i];
        if (pPhysical->m_pNOCollisionVehicle == pThis && pPhysical->GetIsTypeVehicle() == bVehicles)
            AddFound(grid, pThis, pPhysical, grid.GetIndex(pPhysical), pList, apFound, nFound, nMaxFound);
    }

    return nFound;
}

static void CollectBounds(CPtrList* pList, std::vector<CSectorBound>& aBounds)
{
    aBounds.clear();
    for (CPtrNode* pNode = pList->GetHeadPtr(); pNode; pNode = pNode->GetNextPtr())
    {
        CSectorBound bound;
        bound.pEntity = (CEntity*)pNode->GetPtr();
        bound.pEntity->GetBoundSphere(bound.centre, bound.radius);
        // found from anywhere, the walk lets the tie go when the two don't touch
        if (bound.pEntity->GetIsPhysical() && ((CPhysical*)bound.pEntity)->m_pNOCollisionVehicle)
            bound.radius = 1.0e9f;
        aBounds.push_back(bound);
    }
}

int32 CCollisionGrid::FindNearInSector(CPhysical* pThis, const CVector& centre, float radius, CPtrList* pList, bool bObjects, CEntity** apFound, int32 nMaxFound)
{
    // GetIsTouching has the last word, this only has to never leave out one it takes
    static const float SLACK = 0.05f;

    if (!pList->GetHeadPtr())
        return 0;

    CSectorBounds& sector = gaSectorBounds[pList];
    if (bObjects ? sector.nStamp != ms_nBoundsStamp : sector.nStamp < gnBeginStamp)
    {
        CollectBounds(pList, sector.aBounds);
        sector.nStamp = ms_nBoundsStamp;
    }

    int32 nFound = 0;
    for (const CSectorBound& bound : sector.aBounds)
    {
        float reach = bound.radius + radius + SLACK;
        if ((bound.centre - centre).MagnitudeSqr() > reach * reach && bound.pEntity != pThis->m_pNOCollisionVehicle)
            continue;
        if (nFound == nMaxFound)
            return -1;
        apFound[nFound++] = bound.pEntity;
    }
    return nFound;
}
