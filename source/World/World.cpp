#include "World.h"

#include "../Collision/ColBox.h"
#include "../Collision/ColLine.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColStore.h"
#include "../Collision/Collision.h"
#include "../Collision/CollisionCrowd.h"
#include "../Collision/CollisionGrid.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Matrix.h"
#include "../Core/Threading/JobManager.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Messages.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/ModelUtil.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Network/LocalPlayer.h"
#include "../Network/NetGame.h"
#include "../Network/RemotePlayer.h"
#include "../Peds/Events/EventGroup.h"
#include "../Peds/Events/Events.h"
#include "../Peds/IK/IKChain.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedTaskRecord.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Tasks/TaskAttack.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Peds/Tasks/TaskSecondary.h"
#include "../Peds/Tasks/TaskTypes.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Explosion.h"
#include "../Weapons/ProjectileInfo.h"
#include "../Weapons/Weapon.h"
#include "Buildings/IplStore.h"
#include "Camera/Camera.h"
#include "Entity/Entity.h"
#include "Entity/Physical.h"
#include "Fire.h"
#include "Garages.h"
#include "Glass.h"
#include "Objects/Dummy.h"
#include "Objects/DummyObject.h"
#include "Objects/Object.h"
#include "Objects/ObjectData.h"
#include "PathFind.h"
#include "Pickups.h"
#include "Pools.h"
#include "References.h"
#include "Scene/Effects/Fx.h"
#include "Scene/Shadows.h"
#include "Scene/VisibilityPlugins.h"
#include "Streaming/Streaming.h"
#include "WorldTick.h"

#include <tracy/Tracy.hpp>

CPlayerInfo CWorld::Players[WORLD_MAX_PLAYERS];
uint8 CWorld::PlayerInFocus;
bool CWorld::bDoingCarCollisions;
bool CWorld::bNoMoreCollisionTorque;
bool CWorld::bIncludeDeadPeds;
bool CWorld::bIncludeCarTyres;
bool CWorld::bIncludeBikers;
bool CWorld::bForceProcessControl;
bool CWorld::bSecondShift;
CEntity* CWorld::pIgnoreEntity;
float CWorld::fWeaponSpreadRate;
uint16 CWorld::ms_nCurrentScanCode;
CSector CWorld::ms_aSectors[NUM_SECTORS_X * NUM_SECTORS_Y];
CRepeatSector CWorld::ms_aRepeatSectors[NUM_REPEAT_SECTORS_X * NUM_REPEAT_SECTORS_Y];
CPtrListSingleLink CWorld::ms_aLodPtrLists[NUM_LOD_SECTORS_X * NUM_LOD_SECTORS_Y];
CPtrListDoubleLink CWorld::ms_listMovingEntityPtrs;
CPtrListDoubleLink CWorld::ms_listObjectsWithControlCode;

// a line test meets an entity in each of the sectors it lies in and tests it once. on the main thread its scan code tells,
// a job's test may write nothing of the entity's and has this: when it's full an entity is tested again, to the same result
struct SJobLineTest
{
    static const uint32 SIZE = 512, TRIES = 8;

    struct
    {
        const CEntity* pEntity;
        uint32 nTest;
    } aMet[SIZE];
    uint32 nTest;
    CMatrix mat;

    bool IsFirstMet(const CEntity* pEntity)
    {
        uint32 i = (uint32)((uintptr_t)pEntity >> 4) * 2654435769u >> 23;
        for (uint32 n = 0; n < TRIES; n++, i = (i + 1) % SIZE)
        {
            if (aMet[i].nTest != nTest)
            {
                aMet[i].pEntity = pEntity;
                aMet[i].nTest = nTest;
                return true;
            }
            if (aMet[i].pEntity == pEntity)
                return false;
        }
        return true;
    }
};
static thread_local SJobLineTest s_jobLineTest;
// null on the main thread outside the jobs
static thread_local SJobLineTest* s_pLineTest = nullptr;

void CWorld::BeginLineTest()
{
    s_pLineTest = CJobManager::IsInJob() ? &s_jobLineTest : nullptr;
    if (s_pLineTest)
        s_pLineTest->nTest++;
    else
        AdvanceCurrentScanCode();
}

bool CWorld::IsFirstMet(CEntity* pEntity)
{
    if (s_pLineTest)
        return s_pLineTest->IsFirstMet(pEntity);
    if (pEntity->GetScanCode() == GetCurrentScanCode())
        return false;
    pEntity->SetScanCode(GetCurrentScanCode());
    return true;
}

// one without a matrix gets it from a list all share, but not from a job. good till the next call
static const CMatrix& GetLineTestMatrix(CEntity* pEntity)
{
    if (!s_pLineTest || pEntity->HasFullTransform())
        return pEntity->GetMatrix();
    pEntity->m_transform.UpdateMatrix(&s_pLineTest->mat);
    return s_pLineTest->mat;
}
CColPoint CWorld::m_aTempColPts[MAX_COLLISION_POINTS];

static const float WORLD_PLAYER_SHIFT_DAMPING = 0.707f;

CVector CWorld::SnookerTableMax(2497.7925f, -1670.3999f, 13.19f);
CVector CWorld::SnookerTableMin(2495.8525f, -1671.4099f, 12.9f);

CColPoint gaTempSphereColPoints[MAX_COLLISION_POINTS];

void CWorld::ResetLineTestOptions()
{
    bIncludeDeadPeds = false;
    bIncludeCarTyres = false;
    bIncludeBikers = false;
    pIgnoreEntity = NULL;
    fWeaponSpreadRate = 0.0f;
}

void CWorld::Initialise()
{
    bDoingCarCollisions = false;
    bNoMoreCollisionTorque = false;
    bIncludeDeadPeds = false;
    bIncludeCarTyres = false;
    bIncludeBikers = false;
    bForceProcessControl = false;
    bSecondShift = false;
    pIgnoreEntity = NULL;
    fWeaponSpreadRate = 0.0f;
    CIplStore::Initialise();
}

void CWorld::ShutDown()
{
    CPtrNode* pNode;
    CPtrNode* pNextNode;

    CIplStore::Shutdown();

    for (int32 i = 0; i < NUM_LOD_SECTORS_X * NUM_LOD_SECTORS_Y; i++)
    {
        pNode = ms_aLodPtrLists[i].GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity*)pNode->GetPtr());
            delete (CEntity*)pNode->GetPtr();
            pNode = pNextNode;
        }
    }

    for (int32 i = 0; i < NUM_REPEAT_SECTORS_X * NUM_REPEAT_SECTORS_Y; i++)
    {
        CRepeatSector& sector = ms_aRepeatSectors[i];

        pNode = sector.GetOverlapVehiclePtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity*)pNode->GetPtr());
            delete (CEntity*)pNode->GetPtr();
            pNode = pNextNode;
        }

        pNode = sector.GetOverlapPedPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity*)pNode->GetPtr());
            delete (CEntity*)pNode->GetPtr();
            pNode = pNextNode;
        }

        pNode = sector.GetOverlapObjectPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity*)pNode->GetPtr());
            delete (CEntity*)pNode->GetPtr();
            pNode = pNextNode;
        }
    }

    for (int32 i = 0; i < NUM_SECTORS_X * NUM_SECTORS_Y; i++)
    {
        CSector& sector = ms_aSectors[i];

        pNode = sector.GetOverlapBuildingPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity*)pNode->GetPtr());
            delete (CEntity*)pNode->GetPtr();
            pNode = pNextNode;
        }

        pNode = sector.GetOverlapDummyPtrList().GetHeadPtr();
        while (pNode)
        {
            pNextNode = pNode->GetNextPtr();
            Remove((CEntity*)pNode->GetPtr());
            delete (CEntity*)pNode->GetPtr();
            pNode = pNextNode;
        }

        sector.GetOverlapBuildingPtrList().Flush();
        sector.GetOverlapDummyPtrList().Flush();
    }

    for (int32 i = 0; i < NUM_REPEAT_SECTORS_X * NUM_REPEAT_SECTORS_Y; i++)
    {
        CRepeatSector& sector = ms_aRepeatSectors[i];
        sector.GetOverlapVehiclePtrList().Flush();
        sector.GetOverlapPedPtrList().Flush();
        sector.GetOverlapObjectPtrList().Flush();
    }

    ms_listMovingEntityPtrs.Flush();
    ms_listObjectsWithControlCode.Flush();

    for (uint32 i = 0; i < 2; i++)
        Players[i].PlayerPedData.DeAllocateData();
}

void CWorld::Add(CEntity* pEntity)
{
    ASSERT_NOT_IN_JOB();
    pEntity->UpdateRwMatrix();
    pEntity->UpdateRwFrame();

    pEntity->Add();

    if (!pEntity->GetIsTypeBuilding() && !pEntity->GetIsTypeDummy() && !pEntity->GetIsStatic())
        ((CPhysical*)pEntity)->AddToMovingList();
}

void CWorld::Remove(CEntity* pEntity)
{
    ASSERT_NOT_IN_JOB();
    pEntity->Remove();

    if (pEntity->GetIsPhysical())
        ((CPhysical*)pEntity)->RemoveFromMovingList();
}

// optimisation: the lists are left alone while it stays in its sectors, their nodes aren't freed and made each frame
void CWorld::UpdateMoved(CPhysical* pPhysical)
{
    ASSERT_NOT_IN_JOB();
    pPhysical->UpdateRwMatrix();
    pPhysical->UpdateRwFrame();

    if (pPhysical->IsInSectorsOf(pPhysical->GetBoundRect()))
    {
        if (pPhysical->GetIsTypeObject())
            CCollisionGrid::ObjectMoved(pPhysical);
    }
    else
        pPhysical->RemoveAndAdd();

    if (!pPhysical->GetIsStatic() && !(pPhysical->GetIsTypeObject() && ((CObject*)pPhysical)->m_nObjectFlags.bOnlyCarried))
        pPhysical->AddToMovingList();
}

// a line to or from a place this far off (a bad coordinate's) would walk through millions of sectors with nothing in
// them. false for a nan too
static bool IsLineNearMap(const CVector& vecStart, const CVector& vecEnd)
{
    const float fLimit = 100000.0f;
    return CMaths::Abs(vecStart.x) < fLimit && CMaths::Abs(vecStart.y) < fLimit && CMaths::Abs(vecEnd.x) < fLimit && CMaths::Abs(vecEnd.y) < fLimit;
}

// walks the sectors under the line until one blocks it. a line within a row or a column of sectors is a plain loop;
// otherwise DiCo, the line's slope, gives the Y at which it leaves each column, and that column's run of Y tiles is
// tested. ProcessLineOfSight walks the same way
bool CWorld::GetIsLineOfSightClear(const CVector& vecStart, const CVector& vecEnd, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                   bool bCheckDummies, bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera)
{
    if (!IsLineNearMap(vecStart, vecEnd))
        return true;

    BeginLineTest();

    int32 nStartX = SECTOR_FROM_COORD(vecStart.x);
    int32 nStartY = SECTOR_FROM_COORD(vecStart.y);
    int32 nEndX = SECTOR_FROM_COORD(vecEnd.x);
    int32 nEndY = SECTOR_FROM_COORD(vecEnd.y);

    if (nStartX == nEndX && nStartY == nEndY)
    {
        bool ret = GetIsLineOfSightSectorClear(GetSector(nStartX, nStartY), GetRepeatSector(nStartX, nStartY), CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles,
                                               bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera);
        return ret;
    }
    else if (nStartX == nEndX)
    {
        if (nStartY < nEndY)
        {
            for (int32 y = nStartY; y <= nEndY; y++)
            {
                if (!GetIsLineOfSightSectorClear(GetSector(nStartX, y), GetRepeatSector(nStartX, y), CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles, bCheckPeds,
                                                 bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                    return false;
            }
        }
        else
        {
            for (int32 y = nStartY; y >= nEndY; y--)
            {
                if (!GetIsLineOfSightSectorClear(GetSector(nStartX, y), GetRepeatSector(nStartX, y), CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles, bCheckPeds,
                                                 bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                    return false;
            }
        }
    }
    else if (nStartY == nEndY)
    {
        if (nStartX < nEndX)
        {
            for (int32 x = nStartX; x <= nEndX; x++)
            {
                if (!GetIsLineOfSightSectorClear(GetSector(x, nStartY), GetRepeatSector(x, nStartY), CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles, bCheckPeds,
                                                 bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                    return false;
            }
        }
        else
        {
            for (int32 x = nStartX; x >= nEndX; x--)
            {
                if (!GetIsLineOfSightSectorClear(GetSector(x, nStartY), GetRepeatSector(x, nStartY), CColLine(vecStart, vecEnd), bCheckBuildings, bCheckVehicles, bCheckPeds,
                                                 bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                    return false;
            }
        }
    }
    else
    {
        if (vecEnd.x > vecStart.x)
        {
            float DiCo = ((vecEnd.y - vecStart.y)) / (vecEnd.x - vecStart.x);

            int32 StartTileX = SECTOR_FROM_COORD(vecStart.x);
            int32 EndTileX = SECTOR_FROM_COORD(vecEnd.x);
            int32 CurrentYTile = SECTOR_FROM_COORD(vecStart.y);
            int32 LastYTile = SECTOR_FROM_COORD(vecEnd.y);

            float YWithThisX = vecStart.y + ((StartTileX + 1 - 60) * 50.0f - vecStart.x) * DiCo;
            int32 NextYTile = SECTOR_FROM_COORD(YWithThisX);

            if (NextYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd), bCheckBuildings,
                                                     bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd), bCheckBuildings,
                                                     bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }

            CurrentYTile = NextYTile;

            for (int32 LoopXTile = StartTileX + 1; LoopXTile < EndTileX; LoopXTile++)
            {
                YWithThisX = vecStart.y + ((LoopXTile + 1 - 60) * 50.0f - vecStart.x) * DiCo;
                NextYTile = SECTOR_FROM_COORD(YWithThisX);

                if (NextYTile > CurrentYTile)
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                    {
                        if (!GetIsLineOfSightSectorClear(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile), CColLine(vecStart, vecEnd), bCheckBuildings,
                                                         bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                            return false;
                    }
                }
                else
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                    {
                        if (!GetIsLineOfSightSectorClear(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile), CColLine(vecStart, vecEnd), bCheckBuildings,
                                                         bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                            return false;
                    }
                }

                CurrentYTile = NextYTile;
            }

            if (CurrentYTile < LastYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= LastYTile; LoopYTile++)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd), bCheckBuildings,
                                                     bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= LastYTile; LoopYTile--)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd), bCheckBuildings,
                                                     bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
        }
        else
        {
            float DiCo = ((vecEnd.y - vecStart.y)) / (vecEnd.x - vecStart.x);

            int32 StartTileX = SECTOR_FROM_COORD(vecStart.x);
            int32 EndTileX = SECTOR_FROM_COORD(vecEnd.x);
            int32 CurrentYTile = SECTOR_FROM_COORD(vecStart.y);
            int32 LastYTile = SECTOR_FROM_COORD(vecEnd.y);

            float YWithThisX = vecStart.y + ((StartTileX - 60) * 50.0f - vecStart.x) * DiCo;
            int32 NextYTile = SECTOR_FROM_COORD(YWithThisX);

            if (NextYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd), bCheckBuildings,
                                                     bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd), bCheckBuildings,
                                                     bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }

            CurrentYTile = NextYTile;

            for (int32 LoopXTile = StartTileX - 1; LoopXTile > EndTileX; LoopXTile--)
            {
                YWithThisX = vecStart.y + ((LoopXTile - 60) * 50.0f - vecStart.x) * DiCo;
                NextYTile = SECTOR_FROM_COORD(YWithThisX);

                if (NextYTile > CurrentYTile)
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                    {
                        if (!GetIsLineOfSightSectorClear(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile), CColLine(vecStart, vecEnd), bCheckBuildings,
                                                         bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                            return false;
                    }
                }
                else
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                    {
                        if (!GetIsLineOfSightSectorClear(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile), CColLine(vecStart, vecEnd), bCheckBuildings,
                                                         bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                            return false;
                    }
                }

                CurrentYTile = NextYTile;
            }

            if (CurrentYTile < LastYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= LastYTile; LoopYTile++)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd), bCheckBuildings,
                                                     bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= LastYTile; LoopYTile--)
                {
                    if (!GetIsLineOfSightSectorClear(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd), bCheckBuildings,
                                                     bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
                        return false;
                }
            }
        }
    }

    return true;
}

// the nearest hit along the line: every sector is searched, as fRatio (the hit's position along the line) keeps the
// nearest one, and colPoint and refEntityPtr are that hit's
bool CWorld::ProcessLineOfSight(const CVector& vecStart, const CVector& vecEnd, CColPoint& colPoint, CEntity*& refEntityPtr, bool bCheckBuildings, bool bCheckVehicles,
                                bool bCheckPeds, bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera, bool bShootThroughStuff)
{
    ZoneScopedN("CWorld::ProcessLineOfSight");
    refEntityPtr = NULL;
    if (!IsLineNearMap(vecStart, vecEnd))
        return false;

    BeginLineTest();

    int32 nStartX = SECTOR_FROM_COORD(vecStart.x);
    int32 nStartY = SECTOR_FROM_COORD(vecStart.y);
    int32 nEndX = SECTOR_FROM_COORD(vecEnd.x);
    int32 nEndY = SECTOR_FROM_COORD(vecEnd.y);

    float fRatio = 1.0f;

    if (nStartX == nEndX && nStartY == nEndY)
    {
        bool ret =
            ProcessLineOfSightSector(GetSector(nStartX, nStartY), GetRepeatSector(nStartX, nStartY), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr, bCheckBuildings,
                                     bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
        return ret;
    }
    else if (nStartX == nEndX)
    {
        if (nStartY < nEndY)
        {
            for (int32 y = nStartY; y <= nEndY; y++)
            {
                ProcessLineOfSightSector(GetSector(nStartX, y), GetRepeatSector(nStartX, y), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr, bCheckBuildings,
                                         bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
            }
        }
        else
        {
            for (int32 y = nStartY; y >= nEndY; y--)
            {
                ProcessLineOfSightSector(GetSector(nStartX, y), GetRepeatSector(nStartX, y), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr, bCheckBuildings,
                                         bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
            }
        }
        return fRatio < 1.0f;
    }
    else if (nStartY == nEndY)
    {
        if (nStartX < nEndX)
        {
            for (int32 x = nStartX; x <= nEndX; x++)
            {
                ProcessLineOfSightSector(GetSector(x, nStartY), GetRepeatSector(x, nStartY), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr, bCheckBuildings,
                                         bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
            }
        }
        else
        {
            for (int32 x = nStartX; x >= nEndX; x--)
            {
                ProcessLineOfSightSector(GetSector(x, nStartY), GetRepeatSector(x, nStartY), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr, bCheckBuildings,
                                         bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff);
            }
        }
        return fRatio < 1.0f;
    }
    else
    {
        if (vecEnd.x > vecStart.x)
        {
            float DiCo = ((vecEnd.y - vecStart.y)) / (vecEnd.x - vecStart.x);

            int32 StartTileX = SECTOR_FROM_COORD(vecStart.x);
            int32 EndTileX = SECTOR_FROM_COORD(vecEnd.x);
            int32 CurrentYTile = SECTOR_FROM_COORD(vecStart.y);
            int32 LastYTile = SECTOR_FROM_COORD(vecEnd.y);

            float YWithThisX = vecStart.y + ((StartTileX + 1 - 60) * 50.0f - vecStart.x) * DiCo;
            int32 NextYTile = SECTOR_FROM_COORD(YWithThisX);

            if (NextYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                {
                    ProcessLineOfSightSector(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                             bShootThroughStuff);
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                {
                    ProcessLineOfSightSector(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                             bShootThroughStuff);
                }
            }

            CurrentYTile = NextYTile;

            for (int32 LoopXTile = StartTileX + 1; LoopXTile < EndTileX; LoopXTile++)
            {
                YWithThisX = vecStart.y + ((LoopXTile + 1 - 60) * 50.0f - vecStart.x) * DiCo;
                NextYTile = SECTOR_FROM_COORD(YWithThisX);

                if (NextYTile > CurrentYTile)
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                    {
                        ProcessLineOfSightSector(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                                 bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                                 bShootThroughStuff);
                    }
                }
                else
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                    {
                        ProcessLineOfSightSector(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                                 bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                                 bShootThroughStuff);
                    }
                }

                CurrentYTile = NextYTile;
            }

            if (LastYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= LastYTile; LoopYTile++)
                {
                    ProcessLineOfSightSector(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                             bShootThroughStuff);
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= LastYTile; LoopYTile--)
                {
                    ProcessLineOfSightSector(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                             bShootThroughStuff);
                }
            }
        }
        else
        {
            float DiCo = ((vecEnd.y - vecStart.y)) / (vecEnd.x - vecStart.x);

            int32 StartTileX = SECTOR_FROM_COORD(vecStart.x);
            int32 EndTileX = SECTOR_FROM_COORD(vecEnd.x);
            int32 CurrentYTile = SECTOR_FROM_COORD(vecStart.y);
            int32 LastYTile = SECTOR_FROM_COORD(vecEnd.y);

            float YWithThisX = vecStart.y + ((StartTileX - 60) * 50.0f - vecStart.x) * DiCo;
            int32 NextYTile = SECTOR_FROM_COORD(YWithThisX);

            if (NextYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                {
                    ProcessLineOfSightSector(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                             bShootThroughStuff);
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                {
                    ProcessLineOfSightSector(GetSector(StartTileX, LoopYTile), GetRepeatSector(StartTileX, LoopYTile), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                             bShootThroughStuff);
                }
            }

            CurrentYTile = NextYTile;

            for (int32 LoopXTile = StartTileX - 1; LoopXTile > EndTileX; LoopXTile--)
            {
                YWithThisX = vecStart.y + ((LoopXTile - 60) * 50.0f - vecStart.x) * DiCo;
                NextYTile = SECTOR_FROM_COORD(YWithThisX);

                if (NextYTile > CurrentYTile)
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile <= NextYTile; LoopYTile++)
                    {
                        ProcessLineOfSightSector(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                                 bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                                 bShootThroughStuff);
                    }
                }
                else
                {
                    for (int32 LoopYTile = CurrentYTile; LoopYTile >= NextYTile; LoopYTile--)
                    {
                        ProcessLineOfSightSector(GetSector(LoopXTile, LoopYTile), GetRepeatSector(LoopXTile, LoopYTile), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                                 bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                                 bShootThroughStuff);
                    }
                }

                CurrentYTile = NextYTile;
            }

            if (LastYTile > CurrentYTile)
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile <= LastYTile; LoopYTile++)
                {
                    ProcessLineOfSightSector(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                             bShootThroughStuff);
                }
            }
            else
            {
                for (int32 LoopYTile = CurrentYTile; LoopYTile >= LastYTile; LoopYTile--)
                {
                    ProcessLineOfSightSector(GetSector(EndTileX, LoopYTile), GetRepeatSector(EndTileX, LoopYTile), CColLine(vecStart, vecEnd), colPoint, fRatio, refEntityPtr,
                                             bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, bIgnoreSomeObjectsForCamera,
                                             bShootThroughStuff);
                }
            }
        }
    }

    return fRatio < 1.0f;
}

bool CWorld::ProcessLineOfSightSector(CSector& sector, CRepeatSector& rsector, const CColLine& line, CColPoint& colPoint, float& fCollisionRatio, CEntity*& refEntityPtr,
                                      bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff,
                                      bool bIgnoreSomeObjectsForCamera, bool bShootThroughStuff)
{
    float fRatio = fCollisionRatio;

    // the line test options only apply to some lists: the weapon spread to all but the buildings, dead peds and bikers to
    // the ped list
    const float fSpread = fWeaponSpreadRate;

    if (bCheckBuildings)
    {
        ProcessLineOfSightSectorList(sector.GetOverlapBuildingPtrList(), line, colPoint, fRatio, refEntityPtr, bSeeThroughStuff, false, bShootThroughStuff, 0.0f, false);
    }

    if (bCheckVehicles)
    {
        ProcessLineOfSightSectorList(rsector.GetOverlapVehiclePtrList(), line, colPoint, fRatio, refEntityPtr, bSeeThroughStuff, false, bShootThroughStuff, fSpread, false);
    }

    if (bCheckPeds)
    {
        ProcessLineOfSightSectorList(rsector.GetOverlapPedPtrList(), line, colPoint, fRatio, refEntityPtr, bSeeThroughStuff, false, bShootThroughStuff, fSpread, true);
    }

    if (bCheckObjects)
    {
        ProcessLineOfSightSectorList(rsector.GetOverlapObjectPtrList(), line, colPoint, fRatio, refEntityPtr, bSeeThroughStuff, bIgnoreSomeObjectsForCamera, bShootThroughStuff,
                                     fSpread, false);
    }

    if (bCheckDummies)
    {
        ProcessLineOfSightSectorList(sector.GetOverlapDummyPtrList(), line, colPoint, fRatio, refEntityPtr, bSeeThroughStuff, false, bShootThroughStuff, fSpread, false);
    }

    if (fRatio < fCollisionRatio)
    {
        fCollisionRatio = fRatio;
        return true;
    }
    return false;
}

// ProcessLineOfSightSector calls it for each list
bool CWorld::ProcessLineOfSightSectorList(CPtrList& list, const CColLine& line, CColPoint& colPoint, float& fCollisionRatio, CEntity*& refEntityPtr, bool bSeeThroughStuff,
                                          bool bIgnoreSomeObjectsForCamera, bool bShootThroughStuff, float fSpread, bool bPeds)
{
    float fRatio = fCollisionRatio;
    const bool bProcessDeadPeds = bPeds && bIncludeDeadPeds;
    const bool bProcessBikers = bPeds && bIncludeBikers;
    CPtrNode* pNode = list.GetHeadPtr();

    CColPoint TempColPoint;
    bool bDoingCarTyres = false;
    CColModel TempCol;
    CCollisionData TempColData;
    CColSphere TempColSpheres[6];

    // A list holds one kind of entity, so its head tells which. Tyres are a col model of their own, of six spheres that
    // SetUpWheelColModel fills in for each vehicle.
    if (bIncludeCarTyres && pNode && ((CEntity*)pNode->GetPtr())->GetIsTypeVehicle())
    {
        bDoingCarTyres = true;
        TempCol.m_pColData = &TempColData;
        TempColData.m_pSphereArray = TempColSpheres;
        TempColData.m_nNoOfSpheres = 6;
        TempColData.m_nNoOfLines = 0;
        TempColData.m_nNoOfBoxes = 0;
        TempColData.m_nNoOfTriangles = 0;
    }

    while (pNode)
    {
        CEntity* pEntity8 = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity8 != pIgnoreEntity && (pEntity8->GetUsesCollision() || bProcessDeadPeds || bProcessBikers) && IsFirstMet(pEntity8))
        {
            if (!(bIgnoreSomeObjectsForCamera && CameraToIgnoreThisObject(pEntity8)))
            {
                CColModel* pColModel = NULL;
                float fStoredRatio = fRatio;

                // Weapon spread makes the shot a cone: the model grows by the cone's radius at the entity's distance
                float fConeRadius = 0.0f;
                if (fSpread > 0.0f)
                    fConeRadius = fSpread * (pEntity8->GetPosition() - line.m_vecStart).Magnitude();

                // A ped is tested against its animated spheres; the options reach peds with their collision off
                if (pEntity8->GetIsTypePed())
                {
                    if (pEntity8->GetUsesCollision() || ((CPed*)pEntity8)->m_pAttachToEntity || (bProcessDeadPeds && !((CPed*)pEntity8)->IsAlive()) ||
                        (bProcessBikers && ((CPed*)pEntity8)->m_nPedFlags.bTestForShotInVehicle))
                        pColModel = ((CPedModelInfo*)CModelInfo::GetModelInfo(pEntity8->GetModelIndex()))
                                        ->AnimatePedColModelSkinned((rw::Clump*)pEntity8->m_pRwObject, pEntity8->GetMatrix(), line, fConeRadius);
                }
                else if (pEntity8->GetUsesCollision())
                    pColModel = &pEntity8->GetColModel();

                if (pColModel && CCollision::ProcessLineOfSight(line, GetLineTestMatrix(pEntity8), *pColModel, colPoint, fRatio, bSeeThroughStuff, bShootThroughStuff, fConeRadius))
                    refEntityPtr = pEntity8;

                if (bDoingCarTyres && ((CVehicle*)pEntity8)->SetUpWheelColModel(&TempCol))
                {
                    if (CCollision::ProcessLineOfSight(line, pEntity8->GetMatrix(), TempCol, TempColPoint, fStoredRatio, false, bShootThroughStuff))
                    {
                        if (fStoredRatio < fRatio)
                        {
                            fRatio = fStoredRatio;
                            colPoint = TempColPoint;
                            refEntityPtr = pEntity8;
                        }
                        else
                        {
                            // A tyre behind what the shot hit still counts if it's on the side the shot comes
                            // from, and the shot comes in at least 30 degrees off the car's length
                            float fDotProdShot = DotProduct(line.m_vecEnd - line.m_vecStart, pEntity8->GetMatrix().GetRight());
                            float fDotProdHit = DotProduct(TempColPoint.GetPosition() - pEntity8->GetPosition(), pEntity8->GetMatrix().GetRight());
                            if ((fDotProdShot < 0.0f && fDotProdHit > 0.0f) || (fDotProdShot > 0.0f && fDotProdHit < 0.0f))
                            {
                                if (CMaths::Abs(fDotProdShot) / (line.m_vecEnd - line.m_vecStart).Magnitude() > 0.5f)
                                {
                                    fRatio = fStoredRatio;
                                    colPoint = TempColPoint;
                                    refEntityPtr = pEntity8;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    TempCol.m_pColData = NULL;

    if (fRatio < fCollisionRatio)
    {
        fCollisionRatio = fRatio;
        return true;
    }

    return false;
}

bool CWorld::ProcessVerticalLine(const CVector& vecStart, float zEnd, CColPoint& colPoint, CEntity*& refEntityPtr, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                 bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff, CStoredCollPoly* pStoredPoly)
{
    // sa-mp: a ground test hits objects too
    if (bCheckBuildings && pNetGame)
        bCheckObjects = true;

    BeginLineTest();

    int32 nStartX = SECTOR_FROM_COORD(vecStart.x);
    int32 nStartY = SECTOR_FROM_COORD(vecStart.y);

    bool ret = ProcessVerticalLineSector(GetSector(nStartX, nStartY), GetRepeatSector(nStartX, nStartY), CColLine(vecStart, CVector(vecStart.x, vecStart.y, zEnd)), colPoint,
                                         refEntityPtr, bCheckBuildings, bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, bSeeThroughStuff, pStoredPoly);

    return ret;
}

bool CWorld::ProcessVerticalLineSector(CSector& sector, CRepeatSector& rsector, const CColLine& Line, CColPoint& colPoint, CEntity*& refEntityPtr, bool bCheckBuildings,
                                       bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff, CStoredCollPoly* pStoredPoly)
{
    float fRatio = 1.0f;

    if (bCheckBuildings)
    {
        ProcessVerticalLineSectorList(sector.GetOverlapBuildingPtrList(), Line, colPoint, fRatio, refEntityPtr, bSeeThroughStuff, pStoredPoly);
    }

    if (bCheckVehicles)
    {
        ProcessVerticalLineSectorList(rsector.GetOverlapVehiclePtrList(), Line, colPoint, fRatio, refEntityPtr, bSeeThroughStuff, pStoredPoly);
    }

    if (bCheckPeds)
    {
        ProcessVerticalLineSectorList(rsector.GetOverlapPedPtrList(), Line, colPoint, fRatio, refEntityPtr, bSeeThroughStuff, pStoredPoly);
    }

    if (bCheckObjects)
    {
        ProcessVerticalLineSectorList(rsector.GetOverlapObjectPtrList(), Line, colPoint, fRatio, refEntityPtr, bSeeThroughStuff, pStoredPoly);
    }

    if (bCheckDummies)
    {
        ProcessVerticalLineSectorList(sector.GetOverlapDummyPtrList(), Line, colPoint, fRatio, refEntityPtr, bSeeThroughStuff, pStoredPoly);
    }

    if (fRatio < 1.0f)
        return true;
    return false;
}

bool CWorld::ProcessVerticalLineSectorList(CPtrList& list, const CColLine& Line, CColPoint& colPoint, float& fCollisionRatio, CEntity*& refEntityPtr, bool bSeeThroughStuff,
                                           CStoredCollPoly* pStoredPoly)
{
    float fRatio = fCollisionRatio;

    CPtrNode* pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity* pEntity9 = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity9->GetUsesCollision() && pEntity9 != pIgnoreEntity && IsFirstMet(pEntity9))
        {
            if (CCollision::ProcessVerticalLine(Line, GetLineTestMatrix(pEntity9), pEntity9->GetColModel(), colPoint, fRatio, bSeeThroughStuff, false, pStoredPoly))
                refEntityPtr = pEntity9;
        }
    }

    if (fRatio < fCollisionRatio)
    {
        fCollisionRatio = fRatio;
        return true;
    }

    return false;
}

void CWorld::TriggerExplosion(const CVector& vecPosition, float fEffectRadius, float fImpulseMagnitude, CEntity* pExplodingEntity, CEntity* pExplosionOwner, bool BlowUpQuick,
                              float DamagePercentage)
{
    int32 nLeft = ClampSector(SECTOR_FROM_COORD(vecPosition.x - fEffectRadius), NUM_SECTORS_X);
    int32 nBottom = ClampSector(SECTOR_FROM_COORD(vecPosition.y - fEffectRadius), NUM_SECTORS_Y);
    int32 nRight = ClampSector(SECTOR_FROM_COORD(vecPosition.x + fEffectRadius), NUM_SECTORS_X);
    int32 nTop = ClampSector(SECTOR_FROM_COORD(vecPosition.y + fEffectRadius), NUM_SECTORS_Y);

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CRepeatSector& rsector = GetRepeatSector(x, y);

            TriggerExplosionSectorList(rsector.GetOverlapVehiclePtrList(), vecPosition, fEffectRadius, fImpulseMagnitude, pExplodingEntity, pExplosionOwner, BlowUpQuick,
                                       DamagePercentage);
            TriggerExplosionSectorList(rsector.GetOverlapPedPtrList(), vecPosition, fEffectRadius, fImpulseMagnitude, pExplodingEntity, pExplosionOwner, BlowUpQuick,
                                       DamagePercentage);
            TriggerExplosionSectorList(rsector.GetOverlapObjectPtrList(), vecPosition, fEffectRadius, fImpulseMagnitude, pExplodingEntity, pExplosionOwner, BlowUpQuick,
                                       DamagePercentage);
        }
    }
}

// LocalStrength is (r - d) / r * 2, the damage LocalStrength * DamagePercentage * 1100, the vehicle's push
// Min(1, mass / std) * LocalStrength * impulse, and a ped's fall time step * mass * 0.008
void CWorld::TriggerExplosionSectorList(CPtrList& list, const CVector& vecPosition, float fEffectRadius, float fImpulseMagnitude, CEntity* pExplodingEntity,
                                        CEntity* pExplosionOwner, bool BlowUpQuick, float DamagePercentage)
{
    CPtrNode* pNode = list.GetHeadPtr();
    while (pNode)
    {
        CPhysical* pPhysical = (CPhysical*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        CVector vecPhysicalPosition = pPhysical->GetPosition();
        CVector vecDistance = pPhysical->GetPosition() - vecPosition;
        float fDistance = vecDistance.Magnitude();

        if (fDistance < fEffectRadius)
        {
            float LocalStrength = MIN(2.0f * (fEffectRadius - fDistance) / fEffectRadius, 1.0f);

            if (pPhysical->GetIsTypeObject())
                ((CObject*)pPhysical)->TryToExplode();

            if (!pPhysical->GetIgnoresExplosions())
            {
                if (!pPhysical->GetIsTypePed() || !((CPed*)pPhysical)->m_nPedFlags.bInVehicle)
                {
                    if (pPhysical->GetIsStatic())
                    {
                        if (pPhysical->GetIsTypeObject())
                        {
                            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass &&
                                (fImpulseMagnitude > ((CObject*)pPhysical)->m_pObjectInfo->m_fUprootLimit || pPhysical->GetModelIndex() == MODEL_BAR_BARRIER10 ||
                                 pPhysical->GetModelIndex() == MODEL_BAR_BARRIER12))
                            {
                                if (CGlass::IsObjectGlass(pPhysical))
                                {
                                    CGlass::WindowRespondsToExplosion(pPhysical, vecPosition);
                                }
                                else
                                {
                                    pPhysical->SetIsStatic(false);
                                    pPhysical->AddToMovingList();

                                    if (pPhysical->GetModelIndex() == MODEL_FIRE_HYDRANT && !((CObject*)pPhysical)->m_nObjectFlags.bHasExploded)
                                    {
                                        g_fx.TriggerWaterHydrant(pPhysical->GetPosition());
                                        ((CObject*)pPhysical)->m_nObjectFlags.bHasExploded = true;
                                    }
                                    else if (pPhysical->GetIsTypeObject() && !((CObject*)pPhysical)->m_pObjectInfo->m_causesExplosion)
                                    {
                                        ((CObject*)pPhysical)->m_nObjectFlags.bHasExploded = true;
                                    }
                                }
                            }

                            if (pPhysical->GetModelIndex() == MODEL_KMB_ATM3 && pExplosionOwner == FindPlayerPed())
                            {
                                ((CObject*)pPhysical)->m_fHealth -= 2.0f * LocalStrength;
                            }

                            if (pPhysical->GetIsStatic())
                            {
                                ((CObject*)pPhysical)->ObjectDamage(LocalStrength * 300.0f, NULL, NULL, pExplosionOwner, WEAPONTYPE_EXPLOSION);
                            }
                        }
                        else if (pPhysical->GetUsesCollision())
                        {
                            pPhysical->SetIsStatic(false);
                            pPhysical->AddToMovingList();
                        }
                    }

                    if (!pPhysical->GetIsStatic() && pPhysical->m_nFlags.bUsesCollision)
                    {
                        float fForce = LocalStrength * fImpulseMagnitude * (pPhysical->m_fMass / 1400.0f);

                        CVector vecForce = vecDistance / CMaths::Max(0.01f, fDistance);
                        if (vecForce.z < 0.0f)
                            vecForce.z = 0.0f;

                        if (pPhysical->GetIsTypeVehicle())
                        {
                            CVehicle* pVehicle = (CVehicle*)pPhysical;

                            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX && pVehicle->pDriver)
                            {
                                CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, vecForce, 0.0f, 0.0f, WEAPONTYPE_EXPLOSION, 0, 0, NULL, true, false);
                                pVehicle->pDriver->GetPedIntelligence()->AddEvent(event, false);

                                int32 dir = pVehicle->pDriver->GetLocalDirection(CVector2D(vecForce));
                                CWeapon::GenerateDamageEvent(pVehicle->pDriver, pVehicle, WEAPONTYPE_EXPLOSION, (int32)(LocalStrength * DamagePercentage * 1100.0f),
                                                             PED_SPHERE_CHEST, dir);
                            }

                            pVehicle->InflictDamage(pExplosionOwner, WEAPONTYPE_EXPLOSION, LocalStrength * DamagePercentage * 1100.0f, CVector(0.0f, 0.0f, 0.0f));

                            if (BlowUpQuick && pVehicle->DelayedExplosion > 0)
                                pVehicle->DelayedExplosion = pVehicle->DelayedExplosion / 10 + 1;

                            // The force acts where a sphere around the explosion, reaching the car's origin, meets
                            // the car's box (both in the car's axes), not at the car's centre
                            CColSphere sphere;
                            sphere.Set(fDistance, Multiply3x3(-vecDistance, pVehicle->GetMatrix()), 0, 0, 255);
                            CColBox box;
                            box.Set(pVehicle->GetColModel().GetBoundBoxMin(), pVehicle->GetColModel().GetBoundBoxMax(), 0, 0, 255);
                            float fDistanceSqr = 100000.0f;
                            CColPoint colPoint;

                            CVector vecApplyPoint(0.0f, 0.0f, 0.0f);
                            if (CCollision::ProcessSphereBox(sphere, box, colPoint, fDistanceSqr))
                            {
                                vecApplyPoint = Multiply3x3(pVehicle->GetMatrix(), colPoint.GetPosition());
                                vecForce = Multiply3x3(pVehicle->GetMatrix(), -colPoint.GetNormal());

                                if (vecForce.z < -0.2f)
                                    vecForce.z = -0.2f;
                                else if (vecForce.z < 0.2f && vecForce.z > 0.0f)
                                    vecForce.z += 0.2f;

                                fDistance = (vecApplyPoint + pVehicle->GetPosition() - vecPosition).Magnitude();
                                LocalStrength = CMaths::Min((fEffectRadius - fDistance) * 2.0f / fEffectRadius, 1.0f);

                                static const float VEHICLE_EXPLOSION_THIS_EXPLODING_MULT = 0.2f;
                                if (pVehicle == pExplodingEntity)
                                    LocalStrength *= VEHICLE_EXPLOSION_THIS_EXPLODING_MULT;

                                static const float VEHICLE_EXPLOSION_STD_MASS = 3000.0f;
                                LocalStrength = CMaths::Min(1.0f, pVehicle->m_fMass / VEHICLE_EXPLOSION_STD_MASS) * LocalStrength * fImpulseMagnitude;

                                float fDrag = DotProduct(vecForce, pVehicle->GetSpeed(vecApplyPoint)) * pVehicle->m_fMass;
                                if (fDrag > LocalStrength * 3.0f)
                                    LocalStrength = CMaths::Max(0.0f, LocalStrength - fDrag);

                                vecForce *= LocalStrength;

                                if (!pVehicle->m_nPhysicalFlags.bInfiniteMass)
                                    pVehicle->ApplyForce(vecForce, vecApplyPoint, true);
                            }

                            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
                            {
                                vecApplyPoint += pVehicle->GetPosition();
                                CVector vecNormal = -colPoint.GetNormal();

                                pVehicle->VehicleDamage(1000.0f, 0, pExplosionOwner, &vecApplyPoint, &vecNormal, WEAPONTYPE_EXPLOSION);
                            }
                        }
                        else if (pPhysical->GetIsTypePed())
                        {
                            CPed* pPed = (CPed*)pPhysical;
                            int32 dir = pPed->GetLocalDirection(CVector2D(-vecForce.x, -vecForce.y));

                            if (pPed->m_pAttachToEntity && pPed->m_pAttachToEntity->GetIsTypeVehicle() && pPed->m_pAttachToEntity->GetStatus() == STATUS_WRECKED)
                            {
                                CPedDamageResponseCalculator damageResponseCalculator(pExplosionOwner, 1000.0f, WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST, false);
                                CEventDamage event(pExplosionOwner, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST, dir, false,
                                                   pPed->m_nPedFlags.bInVehicle);
                                if (event.AffectsPed(pPed))
                                    damageResponseCalculator.ComputeDamageResponse(pPed, event.m_pedDamageResponse, true);
                                else
                                    event.m_pedDamageResponse.SetDamageCalculated();
                                pPed->GetPedIntelligence()->AddEvent(event, false);
                            }
                            else
                            {
                                if (pPed->m_pAttachToEntity == NULL)
                                {
                                    if (fForce > pPed->m_fMass * 0.25f)
                                        fForce = pPed->m_fMass * 0.25f;

                                    float fDrag = DotProduct(vecForce, pPed->m_vecMoveSpeed) * pPed->m_fMass;
                                    if (fDrag > 2.0f * fForce)
                                        fForce = CMaths::Max(0.0f, fForce - fDrag);

                                    vecForce *= fForce;

                                    if (pPed->GetIsStanding() && pPed->GetUsesCollision())
                                    {
                                        vecForce.z += 4.0f;
                                        pPed->SetIsStanding(false);
                                    }
                                    else
                                    {
                                        vecForce.z += CTimer::GetTimeStep() * pPed->m_fMass * PHYSICAL_GRAVITY;
                                    }

                                    pPed->ApplyMoveForce(vecForce);
                                }

                                CPedDamageResponseCalculator damageResponseCalculator(pExplosionOwner, LocalStrength * 250.0f, WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST, false);
                                CEventDamage event(pExplosionOwner, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST, dir, false,
                                                   pPed->m_nPedFlags.bInVehicle);
                                if (event.AffectsPed(pPed))
                                    damageResponseCalculator.ComputeDamageResponse(pPed, event.m_pedDamageResponse, true);
                                else
                                    event.m_pedDamageResponse.SetDamageCalculated();
                                pPed->GetPedIntelligence()->AddEvent(event, false);
                            }
                        }
                        else if (pPhysical->GetIsTypeObject())
                        {
                            if (!pPhysical->m_nPhysicalFlags.bInfiniteMass && !pPhysical->m_nPhysicalFlags.bPoolBallPhysics)
                            {
                                if (vecForce.z < 0.1f)
                                    vecForce.z = 0.2f;

                                float fDrag = DotProduct(vecForce, pPhysical->m_vecMoveSpeed) * pPhysical->m_fMass;
                                if (fDrag > fForce * 4.0f)
                                    fForce = CMaths::Max(0.0f, fForce - fDrag);

                                vecForce *= fForce;
                                pPhysical->ApplyMoveForce(vecForce);

                                float fHeight = pPhysical->GetBoundRadius() * 0.5f;
                                CVector vecOffset(0.0f, 0.0f, fHeight);

                                vecForce *= CMaths::Min(1.0f, pPhysical->m_fTurnMass / pPhysical->m_fMass);
                                pPhysical->ApplyTurnForce(vecForce, vecOffset);
                            }

                            ((CObject*)pPhysical)->ObjectDamage(LocalStrength * 300.0f, NULL, NULL, pExplosionOwner, WEAPONTYPE_EXPLOSION);
                        }
                    }
                }
            }
        }
    }
}

void CWorld::CastShadowSectorList(CPtrList& list, float xmin, float ymin, float xmax, float ymax)
{
    // Nothing's cast here: the walk only stamps the entities
    CPtrNode* pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity* pEntity10 = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity10->GetScanCode() != GetCurrentScanCode() && pEntity10->GetUsesCollision())
        {
            pEntity10->SetScanCode(GetCurrentScanCode());
        }
    }
}

static const float NET_VEHICLE_PROCESS_RANGE = 200.0f;

// sa-mp: near the local player, with the ground under it loaded
static bool IsVehicleInProcessRange(CVehicle* pVehicle)
{
    CPed* pLocalPed = CWorld::Players[0].pPed;
    if (!pLocalPed)
        return false;
    CVector2D vecDist(pLocalPed->GetPosition() - pVehicle->GetPosition());
    return vecDist.MagnitudeSqr() <= CMaths::Sqr(NET_VEHICLE_PROCESS_RANGE) && CColStore::HasCollisionLoaded(pVehicle->GetPosition(), 0);
}

static void ReleasePedals(CControllerState& state)
{
    state.ButtonCross = 0;
    state.ButtonSquare = 0;
}

// sa-mp: no gas or brake with the engine off, a heli isn't flown at all
static void ApplyEngineState(CVehicle* pVehicle, CPad* pPad)
{
    if (pVehicle->m_nVehicleFlags.bEngineOn)
    {
        if (pVehicle->GetStatus() == STATUS_ABANDONED)
            pVehicle->SetStatus(STATUS_PLAYER);
        return;
    }
    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI && pVehicle->GetStatus() == STATUS_PLAYER)
        pVehicle->SetStatus(STATUS_ABANDONED);
    ReleasePedals(pPad->NewState);
    ReleasePedals(pPad->OldState);
}

// sa-mp: a remote-driven vehicle processes with its driver's synced pad, its height and lean stay as synced
static void ProcessRemoteVehicleControl(CVehicle* pVehicle)
{
    int32 nType = pVehicle->GetVehicleType();
    bool bBike = nType == VEHICLE_TYPE_BIKE || nType == VEHICLE_TYPE_BMX;
    float fLean = 0.0f, fDesiredLean = 0.0f;
    if (bBike)
    {
        fLean = ((CBike*)pVehicle)->RideAnimData.m_fLeanAngle;
        fDesiredLean = ((CBike*)pVehicle)->RideAnimData.m_fDesiredLeanAngle;
    }
    float fPosZ = pVehicle->GetPosition().z;
    float fSpeedZ = pVehicle->m_vecMoveSpeed.z;

    pVehicle->ProcessControl();

    bool bKeepHeight = nType == VEHICLE_TYPE_BOAT || nType == VEHICLE_TYPE_PLANE || nType == VEHICLE_TYPE_HELI;
    if (bKeepHeight || (!IsTrainPartModel(pVehicle->GetModelIndex()) && !IsVehicleInProcessRange(pVehicle)))
    {
        pVehicle->GetMatrix().GetTranslate().z = fPosZ;
        pVehicle->m_vecMoveSpeed.z = fSpeedZ;
    }
    if (bBike)
    {
        // half the way a frame at sa-mp's 100 fps
        float fShare = pVehicle->GetWasPostponed() ? 0.0f : 1.0f - CMaths::Pow(0.5f, CTimer::GetTimeStep() / 0.5f);
        ((CBike*)pVehicle)->RideAnimData.m_fLeanAngle = fLean + (fDesiredLean - fLean) * fShare;
        ((CBike*)pVehicle)->RideAnimData.m_fDesiredLeanAngle = fDesiredLean;
    }
}

// what's under our player is still being read and so is what's under this one: it stays where it is, it would fall
// through. other vehicles wait in ProcessEntityControl whenever there's nothing under them
static bool WaitsForGround(CEntity* pEntity)
{
    if (!CStreaming::IsPlayerWaiting() || !pEntity->GetIsPhysical())
        return false;
    if (pEntity->GetIsTypeVehicle())
    {
        const CPed* pPlayer = CWorld::Players[0].pPed;
        const CVehicle* pOurs = pPlayer && pPlayer->m_nPedFlags.bInVehicle ? pPlayer->m_pMyVehicle : nullptr;
        if (!pOurs || (pEntity != pOurs && ((CVehicle*)pEntity)->m_pTowingVehicle != pOurs))
            return false;
    }
    else if (pEntity->GetIsTypePed() && ((CPed*)pEntity)->m_nPedFlags.bInVehicle)
        return false;
    return !CColStore::HasCollisionLoaded(pEntity->GetPosition(), pEntity->GetAreaCode()) || !CIplStore::HaveIplsLoaded(pEntity->GetPosition(), pEntity->GetAreaCode());
}

static void ProcessEntityControl(CEntity* pEntity)
{
    if (!pNetGame || !pEntity->GetIsTypeVehicle())
    {
        pEntity->ProcessControl();
        return;
    }

    CVehicle* pVehicle = (CVehicle*)pEntity;
    CPed* pDriver = pVehicle->pDriver;
    CRemotePlayer* pRemote = CRemotePlayer::FindFromPed(pDriver);
    if (pRemote || (pDriver && pDriver == CWorld::Players[0].pPed))
    {
        if (pRemote)
            pRemote->UpdatePedControl();
        CPad* pPad = ((CPlayerPed*)pDriver)->GetPadFromPlayer();
        CControllerState savedNew = pPad->NewState;
        CControllerState savedOld = pPad->OldState;
        bool bReleased = !pVehicle->m_nVehicleFlags.bEngineOn;
        ApplyEngineState(pVehicle, pPad);
        if (pRemote)
            ProcessRemoteVehicleControl(pVehicle);
        else
            pVehicle->ProcessControl();
        if (bReleased)
        {
            pPad->NewState = savedNew;
            pPad->OldState = savedOld;
        }
    }
    else
    {
        // sa-mp: one without a driver waits where it is until its ground is loaded, it would fall through
        CVehicle* pTowing = pVehicle->m_pTowingVehicle;
        bool bTowed = pTowing && pTowing->pDriver && pTowing->pDriver->m_nPedFlags.bInVehicle;
        if (bTowed || IsTrainPartModel(pVehicle->GetModelIndex()) || IsVehicleInProcessRange(pVehicle))
            pVehicle->ProcessControl();
    }
}

// a remote player's ped pressed only by others like it
static bool IsPressedByCrowd(CEntity* pEntity)
{
    return pEntity->GetIsTypePed() && ((CPed*)pEntity)->IsRemotePlayer() && !pEntity->GetHasHitWall() && !((CPhysical*)pEntity)->m_bHitOtherThanCrowd;
}

// nobody's in it or tows it, and neither our player nor the camera is near
static bool IsParkedAway(CEntity* pEntity)
{
    const float NEAR_PLAYER = 20.0f;
    if (!pEntity->GetIsTypeVehicle() || (pEntity->GetStatus() != STATUS_ABANDONED && pEntity->GetStatus() != STATUS_WRECKED))
        return false;
    CVehicle* pVehicle = (CVehicle*)pEntity;
    CPed* pPlayer = FindPlayerPed();
    if (pVehicle->pDriver || pVehicle->m_pTowingVehicle || pVehicle->m_pAttachToEntity || !pPlayer)
        return false;
    const float fNear = NEAR_PLAYER + pVehicle->GetBoundRadius();
    const CVector& pos = pVehicle->GetPosition();
    return (pos - FindPlayerCoors()).MagnitudeSqr() > fNear * fNear && (pos - TheCamera.GetPosition()).MagnitudeSqr() > fNear * fNear;
}

// by its sync, its player stands and the ped isn't left behind. the ped's own speed doesn't tell, those it runs into take
// it away. the height doesn't count, the ground holds the ped and an npc's is often off
static bool IsStandingBySync(CPed* pPed)
{
    const float STANDING_SPEED = 0.01f;            // half a metre a second
    const float LEFT_BEHIND = 0.5f;
    CRemotePlayer* pRemote = CRemotePlayer::FindFromPed(pPed);
    if (!pRemote)
        return false;
    const ONFOOT_SYNC_DATA& sync = pRemote->m_ofSync;
    return !sync.lrAnalog && !sync.udAnalog && sync.vecMoveSpeed.MagnitudeSqr() < STANDING_SPEED * STANDING_SPEED &&
           (sync.vecPos - pPed->GetPosition()).Magnitude2D() < LEFT_BEHIND;
}

// optimisation: in a tight crowd the passes after the first free next to nobody, and they were most of the frame. a ped
// they didn't free last frame only does the first one, which lets it go as soon as there's room, and all of them every
// few frames. not one that's on its way somewhere, the passes do free those, and not next to a vehicle, a moving
// object, a wall or our own ped.
// a parked vehicle a server's object was made around, or one that stands in a wall or another vehicle, is the same: each
// pass ends in the same hit and it's put back where it was, and it never sleeps
static bool SkipsCollisionPasses(CEntity* pEntity)
{
    const uint32 ALL_PASSES_PERIOD = 8;
    if (!pEntity->GetIsPhysical() || !((CPhysical*)pEntity)->m_bWedged)
        return false;
    int32 index;
    if (pEntity->GetIsTypeVehicle())
    {
        if (!IsParkedAway(pEntity))
            return false;
        index = CPools::GetVehiclePool().GetJustIndex((CVehicle*)pEntity);
    }
    else
    {
        if (!IsPressedByCrowd(pEntity) || !IsStandingBySync((CPed*)pEntity))
            return false;
        index = CPools::GetPedPool().GetJustIndex((CPed*)pEntity);
    }
    // by turns, not all of them in one frame
    return (((CPhysical*)pEntity)->GetTickFrame() + index) % ALL_PASSES_PERIOD != 0;
}

// it's in its sectors and its frame has its matrix
static bool IsWhereItWasPut(CPhysical* pPhysical)
{
    if (!pPhysical->GetRwObject() || !pPhysical->m_pMat)
        return false;
    const CMatrix& mat = *pPhysical->m_pMat;
    const rw::Matrix& frame = ((rw::Frame*)pPhysical->GetRwObject()->parent)->matrix;
    return mat.tx == frame.pos.x && mat.ty == frame.pos.y && mat.tz == frame.pos.z && mat.xx == frame.right.x && mat.yx == frame.right.y && mat.zx == frame.right.z &&
           mat.xy == frame.up.x && mat.yy == frame.up.y && mat.zy == frame.up.z && mat.xz == frame.at.x && mat.yz == frame.at.y && mat.zz == frame.at.z &&
           pPhysical->IsInSectorsOf(pPhysical->GetBoundRect());
}

// optimisation: a vehicle asleep on its wheels isn't moved by its collision and tests nothing in it. what wakes it (a hit,
// the server, its ground) changes one of these
static bool IsStillInPlace(CEntity* pEntity)
{
    if (!pEntity->GetIsTypeVehicle() || (pEntity->GetStatus() != STATUS_ABANDONED && pEntity->GetStatus() != STATUS_WRECKED))
        return false;
    CVehicle* pVehicle = (CVehicle*)pEntity;
    const CVector &vecMove = pVehicle->m_vecMoveSpeed, &vecTurn = pVehicle->m_vecTurnSpeed;
    if (vecMove.x != 0.0f || vecMove.y != 0.0f || vecMove.z != 0.0f || vecTurn.x != 0.0f || vecTurn.y != 0.0f || vecTurn.z != 0.0f || pVehicle->GetIsStuck() ||
        pVehicle->m_nPhysicalFlags.bTrainForceCol || pVehicle->GetGroundMotion() != CVehicle::GROUND_STILL)
        return false;
    return IsWhereItWasPut(pVehicle);
}

void CWorld::Process()
{
    ZoneScopedN("CWorld::Process");
    CPtrNode* pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    CEntity* pEntity;
    CObject* pObj;

    // every 64 frames at 30 fps
    if (CTimer::IsTick30Period(64))
        CReferences::PruneAllReferencesInWorld();

    CWorldTick::BeginFrame();

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->m_nFlags.bRemoveFromWorld)
            continue;
        CWorldTick::Begin(pEntity);
        if (!CWorldTick::Waits(pEntity))
        {
            CWorldTickTime tickTime(pEntity);
            pEntity->UpdateAnim();
        }
    }

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->m_nFlags.bRemoveFromWorld)
        {
            RemoveEntityInsteadOfProcessingIt(pEntity);
        }
        else if (!CWorldTick::Waits(pEntity))
        {
            if (WaitsForGround(pEntity))
            {
                // nothing to do in the collision passes either
                pEntity->SetIsInSafePosition(true);
                continue;
            }
            {
                CWorldTickTime tickTime(pEntity);
                ProcessEntityControl(pEntity);
            }

            if (pEntity->GetIsStatic())
                ((CPhysical*)pEntity)->RemoveFromMovingList();
        }
    }

    // Again for the entities ProcessControl postponed, which it can't do this time
    bForceProcessControl = true;

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetWasPostponed() && !CWorldTick::Waits(pEntity))
        {
            if (pEntity->m_nFlags.bRemoveFromWorld)
            {
                RemoveEntityInsteadOfProcessingIt(pEntity);
            }
            else
            {
                {
                    CWorldTickTime tickTime(pEntity);
                    ProcessEntityControl(pEntity);
                }

                if (pEntity->GetIsStatic())
                    ((CPhysical*)pEntity)->RemoveFromMovingList();
            }
        }
    }

    bForceProcessControl = false;

    CWorldTick::Lead();

    pNode = ms_listObjectsWithControlCode.GetHeadPtr();
    while (pNode)
    {
        pObj = (CObject*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        pObj->ProcessControlLogic();
    }

    // Collision: a pass with torque, up to four more without for what isn't in a safe position yet, and a last
    // one that marks those as stuck
    bNoMoreCollisionTorque = false;
    CCollisionGrid::Begin();
    CCollisionCrowd::Begin();

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (!pEntity->GetIsInSafePosition() && IsStillInPlace(pEntity))
        {
            ((CPhysical*)pEntity)->m_fTrueDistanceTravelled = 0.0f;
            pEntity->SetIsInSafePosition(true);
            // its doors and wheels may turn
            pEntity->UpdateRwFrame();
        }
        else if (!pEntity->GetIsInSafePosition())
        {
            CWorldTickTime tickTime(pEntity);
            pEntity->ProcessCollision();
            pEntity->UpdateRwMatrix();
            pEntity->UpdateRwFrame();
            CCollisionGrid::Update(pEntity);
        }
    }

    bNoMoreCollisionTorque = true;

    for (int32 i = 0; i < WORLD_NUM_COLLISION_PASSES; i++)
    {
        pNode = ms_listMovingEntityPtrs.GetHeadPtr();
        while (pNode)
        {
            pEntity = (CEntity*)pNode->GetPtr();
            pNode = pNode->GetNextPtr();

            if (!pEntity->GetIsInSafePosition() && !SkipsCollisionPasses(pEntity))
            {
                CWorldTickTime tickTime(pEntity);
                pEntity->ProcessCollision();
                pEntity->UpdateRwMatrix();
                pEntity->UpdateRwFrame();
                CCollisionGrid::Update(pEntity);
            }
        }
    }

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (!pEntity->GetIsInSafePosition() && !SkipsCollisionPasses(pEntity))
        {
            CWorldTickTime tickTime(pEntity);
            pEntity->SetIsStuck(true);
            pEntity->ProcessCollision();
            pEntity->UpdateRwMatrix();
            pEntity->UpdateRwFrame();
            CCollisionGrid::Update(pEntity);

            if (!pEntity->GetIsInSafePosition())
                pEntity->SetIsStuck(true);
        }
    }

    // Then two passes pushing out what's still colliding. What the second can't free is stuck, and a player
    // stuck there also slows down
    bSecondShift = false;

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (!pEntity->GetIsInSafePosition() && !SkipsCollisionPasses(pEntity))
        {
            CWorldTickTime tickTime(pEntity);
            pEntity->ProcessShift();
            pEntity->UpdateRwMatrix();
            pEntity->UpdateRwFrame();
            CCollisionGrid::Update(pEntity);

            if (!pEntity->GetIsInSafePosition())
                pEntity->SetIsStuck(true);
        }
    }

    bSecondShift = true;

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetIsInSafePosition())
        {
            // one that waits is only marked so
            if (pEntity->GetIsPhysical() && !CWorldTick::Waits(pEntity))
                ((CPhysical*)pEntity)->m_bWedged = false;
        }
        else
        {
            CWorldTickTime tickTime(pEntity);
            if (!SkipsCollisionPasses(pEntity))
            {
                pEntity->ProcessShift();
                pEntity->UpdateRwMatrix();
                pEntity->UpdateRwFrame();
                CCollisionGrid::Update(pEntity);
            }
            else if (pEntity->GetIsTypeVehicle() && pEntity->GetHasHitWall())
                ((CPhysical*)pEntity)->DampShiftSpeed();
            ((CPhysical*)pEntity)->m_bWedged = !pEntity->GetIsInSafePosition() && (IsPressedByCrowd(pEntity) || IsParkedAway(pEntity));

            if (!pEntity->GetIsInSafePosition())
            {
                pEntity->SetIsStuck(true);

                if (pEntity->TreatAsPlayerForCollisions())
                {
                    CPhysical* pPhysicalTemp = (CPhysical*)pEntity;
                    pPhysicalTemp->m_vecMoveSpeed *= CMaths::Pow(WORLD_PLAYER_SHIFT_DAMPING, CTimer::GetTimeStep());
                    pPhysicalTemp->ApplyMoveSpeed();
                    pPhysicalTemp->ApplyTurnSpeed();
                    CCollisionGrid::Update(pPhysicalTemp);
                }
            }
        }
    }

    CCollisionCrowd::End();
    CCollisionGrid::End();
    CWorldTick::End();

    g_ikChainMan.Update(CTimer::GetTimeStepInSeconds());

    ProcessAttachedEntities();
    // sa-mp: the local player's surfing physics, after the attached entities
    if (CLocalPlayer* pLocal = NetLocalPlayer())
        pLocal->ApplySurfingPhysics();

    pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetType() == ENTITY_TYPE_PED)
        {
            CPed* pPed = (CPed*)pEntity;
            pPed->GetPedIntelligence()->ProcessAfterProcCol();

            if (pPed->m_pAttachToEntity)
            {
                pPed->m_pNOCollisionVehicle = pPed->m_pAttachToEntity;
                pPed->PositionAttachedPed();
                pPed->UpdateRwMatrix();
                pPed->UpdateRwFrame();
            }
        }
        else if (pEntity->GetIsTypeVehicle() && ((CVehicle*)pEntity)->GetVehicleType() == VEHICLE_TYPE_HELI)
        {
            ((CHeli*)pEntity)->RegisterWind();
        }
    }

    CMessages::Process();

    for (int32 ndx = 0; ndx < 2; ndx++)
    {
        if (Players[ndx].pPed)
            Players[ndx].Process(ndx);
    }

    CPedScriptedTaskRecord::Process();

    // each every 8 frames at 30 fps, on ticks of their own
    if (CTimer::IsTick30Period(8, 1))
        RemoveFallenPeds();
    if (CTimer::IsTick30Period(8, 5))
        RemoveFallenCars();
}

void CWorld::ProcessAttachedEntities()
{
    ZoneScopedN("CWorld::ProcessAttachedEntities");
    CVehiclePool& VehPool = CPools::GetVehiclePool();
    CVehicle* pVehicle;
    int32 i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);

        if (pVehicle && pVehicle->m_pAttachToEntity)
        {
            pVehicle->m_pNOCollisionVehicle = pVehicle->m_pAttachToEntity;
            pVehicle->PositionAttachedEntity();
            pVehicle->UpdateRwMatrix();
            pVehicle->UpdateRwFrame();
        }
    }

    CObjectPool& ObjPool = CPools::GetObjectPool();
    CObject* pObject;
    i = ObjPool.GetSize();
    while (i--)
    {
        pObject = ObjPool.GetSlot(i);
        if (!pObject)
            continue;

        if (pObject->m_pAttachToEntity)
        {
            pObject->PositionAttachedEntity();
            pObject->m_nObjectFlags.bOnlyCarried = pObject->IsOnlyCarried();
            if (pObject->m_nObjectFlags.bOnlyCarried)
                pObject->RemoveFromMovingList();
            // on something that stands still
            if (!pObject->m_nObjectFlags.bOnlyCarried || !IsWhereItWasPut(pObject))
                UpdateMoved(pObject);
        }
        else if (pObject->m_nObjectFlags.bOnlyCarried)
        {
            pObject->m_nObjectFlags.bOnlyCarried = false;
            if (!pObject->GetIsStatic() && pObject->m_listEntryInfo.GetHeadPtr())
                pObject->AddToMovingList();
        }
    }
}

void CWorld::ProcessPedsAfterPreRender()
{
    ZoneScopedN("CWorld::ProcessPedsAfterPreRender");
    if (CTimer::bSkipProcessThisFrame)
        return;

    CPtrNode* pNode = ms_listMovingEntityPtrs.GetHeadPtr();
    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetType() == ENTITY_TYPE_PED)
        {
            CPed* pPed = (CPed*)pEntity;
            pPed->GetPedIntelligence()->ProcessAfterPreRender();
        }
    }
}

bool CWorld::GetIsLineOfSightSectorClear(CSector& sector, CRepeatSector& rsector, const CColLine& line, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                         bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera)
{
    if (bCheckBuildings)
    {
        if (!GetIsLineOfSightSectorListClear(sector.GetOverlapBuildingPtrList(), line, bSeeThroughStuff, false))
            return false;
    }

    if (bCheckVehicles)
    {
        if (!GetIsLineOfSightSectorListClear(rsector.GetOverlapVehiclePtrList(), line, bSeeThroughStuff, false))
            return false;
    }

    if (bCheckPeds)
    {
        if (!GetIsLineOfSightSectorListClear(rsector.GetOverlapPedPtrList(), line, bSeeThroughStuff, false))
            return false;
    }

    if (bCheckObjects)
    {
        if (!GetIsLineOfSightSectorListClear(rsector.GetOverlapObjectPtrList(), line, bSeeThroughStuff, bIgnoreSomeObjectsForCamera))
            return false;
    }

    if (bCheckDummies)
    {
        if (!GetIsLineOfSightSectorListClear(sector.GetOverlapDummyPtrList(), line, bSeeThroughStuff, false))
            return false;
    }

    return true;
}

bool CWorld::GetIsLineOfSightSectorListClear(CPtrList& list, const CColLine& line, bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera)
{
    CPtrNode* pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity* pEntity7 = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity7->GetUsesCollision() && IsFirstMet(pEntity7))
        {
            if (pEntity7 != pIgnoreEntity)
            {
                if (!(bIgnoreSomeObjectsForCamera && CameraToIgnoreThisObject(pEntity7)))
                {
                    // optimisation: a line missing the cached world box of a static entity can't hit its col model
                    if (!pEntity7->GetIsPhysical() && (!s_pLineTest || pEntity7->IsBoundCached()) && !CCollision::TestLineBox(line, pEntity7->GetWorldBoundBox()))
                        continue;
                    if (CCollision::TestLineOfSight(line, GetLineTestMatrix(pEntity7), pEntity7->GetColModel(), bSeeThroughStuff, false))
                        return false;
                }
            }
        }
    }

    return true;
}

void CWorld::FindObjectsInRange(const CVector& Coors, float Range, bool Dist2D, int16* pNum, int16 MaxNum, CEntity** ppResults, bool bCheckBuildings, bool bCheckVehicles,
                                bool bCheckPeds, bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft = ClampSector(SECTOR_FROM_COORD(Coors.x - Range), NUM_SECTORS_X);
    int32 nBottom = ClampSector(SECTOR_FROM_COORD(Coors.y - Range), NUM_SECTORS_Y);
    int32 nRight = ClampSector(SECTOR_FROM_COORD(Coors.x + Range), NUM_SECTORS_X);
    int32 nTop = ClampSector(SECTOR_FROM_COORD(Coors.y + Range), NUM_SECTORS_Y);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector& sector = GetSector(x, y);
            CRepeatSector& rsector = GetRepeatSector(x, y);

            if (bCheckBuildings)
            {
                FindObjectsInRangeSectorList(sector.GetOverlapBuildingPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            }
            if (bCheckVehicles)
            {
                FindObjectsInRangeSectorList(rsector.GetOverlapVehiclePtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            }
            if (bCheckPeds)
            {
                FindObjectsInRangeSectorList(rsector.GetOverlapPedPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            }
            if (bCheckObjects)
            {
                FindObjectsInRangeSectorList(rsector.GetOverlapObjectPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            }
            if (bCheckDummies)
            {
                FindObjectsInRangeSectorList(sector.GetOverlapDummyPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            }
        }
    }
}

void CWorld::FindObjectsInRangeSectorList(CPtrList& list, const CVector& Coors, float Range, bool Dist2D, int16* pNum, int16 MaxNum, CEntity** ppResults)
{
    float Distance;
    CVector Diff;

    Range = Range * Range;

    CPtrNode* pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity* pEntity11 = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity11->GetScanCode() != GetCurrentScanCode())
        {
            pEntity11->SetScanCode(GetCurrentScanCode());

            Diff = Coors - pEntity11->GetPosition();

            if (Dist2D)
                Distance = Diff.x * Diff.x + Diff.y * Diff.y;
            else
                Distance = Diff.MagnitudeSqr();

            if (Distance < Range)
            {
                if (*pNum < MaxNum)
                {
                    if (ppResults)
                        ppResults[*pNum] = pEntity11;

                    (*pNum)++;
                }
            }
        }
    }
}

void CWorld::FindObjectsOfTypeInRange(uint32 ModelIndx, const CVector& Coors, float Range, bool Dist2D, int16* pNum, int16 MaxNum, CEntity** ppResults, bool bCheckBuildings,
                                      bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft = ClampSector(SECTOR_FROM_COORD(Coors.x - Range), NUM_SECTORS_X);
    int32 nBottom = ClampSector(SECTOR_FROM_COORD(Coors.y - Range), NUM_SECTORS_Y);
    int32 nRight = ClampSector(SECTOR_FROM_COORD(Coors.x + Range), NUM_SECTORS_X);
    int32 nTop = ClampSector(SECTOR_FROM_COORD(Coors.y + Range), NUM_SECTORS_Y);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector& sector = GetSector(x, y);
            CRepeatSector& rsector = GetRepeatSector(x, y);

            if (bCheckBuildings)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, sector.GetOverlapBuildingPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            }
            if (bCheckVehicles)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, rsector.GetOverlapVehiclePtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            }
            if (bCheckPeds)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, rsector.GetOverlapPedPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            }
            if (bCheckObjects)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, rsector.GetOverlapObjectPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            }
            if (bCheckDummies)
            {
                FindObjectsOfTypeInRangeSectorList(ModelIndx, sector.GetOverlapDummyPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            }
        }
    }
}

void CWorld::FindLodOfTypeInRange(uint32 ModelIndx, const CVector& Coors, float Range, bool Dist2D, int16* pNum, int16 MaxNum, CEntity** ppResults)
{
    int32 nLeft = ClampSector(WORLD_TO_LOD_SECTOR(Coors.x - Range), NUM_LOD_SECTORS_X);
    int32 nBottom = ClampSector(WORLD_TO_LOD_SECTOR(Coors.y - Range), NUM_LOD_SECTORS_Y);
    int32 nRight = ClampSector(WORLD_TO_LOD_SECTOR(Coors.x + Range), NUM_LOD_SECTORS_X);
    int32 nTop = ClampSector(WORLD_TO_LOD_SECTOR(Coors.y + Range), NUM_LOD_SECTORS_Y);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            FindObjectsOfTypeInRangeSectorList(ModelIndx, GetLodPtrList(x, y), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
        }
    }
}

void CWorld::FindObjectsOfTypeInRangeSectorList(uint32 ModelIndx, CPtrList& list, const CVector& Coors, float Range, bool Dist2D, int16* pNum, int16 MaxNum, CEntity** ppResults)
{
    float Distance;
    CVector Diff;

    Range = Range * Range;

    CPtrNode* pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity* pEntity11 = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity11->GetScanCode() != GetCurrentScanCode())
        {
            pEntity11->SetScanCode(GetCurrentScanCode());

            if (pEntity11->GetModelIndex() == ModelIndx)
            {
                Diff = Coors - pEntity11->GetPosition();

                if (Dist2D)
                    Distance = Diff.x * Diff.x + Diff.y * Diff.y;
                else
                    Distance = Diff.MagnitudeSqr();

                if (Distance < Range)
                {
                    if (*pNum < MaxNum)
                    {
                        if (ppResults)
                            ppResults[*pNum] = pEntity11;

                        (*pNum)++;
                    }
                }
            }
        }
    }
}

void CWorld::FindObjectsKindaColliding(const CVector& Coors, float Range, bool Dist2D, int16* pNum, int16 MaxNum, CEntity** ppResults, bool bCheckBuildings, bool bCheckVehicles,
                                       bool bCheckPeds, bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft = ClampSector(SECTOR_FROM_COORD(Coors.x - Range), NUM_SECTORS_X);
    int32 nBottom = ClampSector(SECTOR_FROM_COORD(Coors.y - Range), NUM_SECTORS_Y);
    int32 nRight = ClampSector(SECTOR_FROM_COORD(Coors.x + Range), NUM_SECTORS_X);
    int32 nTop = ClampSector(SECTOR_FROM_COORD(Coors.y + Range), NUM_SECTORS_Y);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector& sector = GetSector(x, y);
            CRepeatSector& rsector = GetRepeatSector(x, y);

            if (bCheckBuildings)
                FindObjectsKindaCollidingSectorList(sector.GetOverlapBuildingPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            if (bCheckVehicles)
                FindObjectsKindaCollidingSectorList(rsector.GetOverlapVehiclePtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            if (bCheckPeds)
                FindObjectsKindaCollidingSectorList(rsector.GetOverlapPedPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            if (bCheckObjects)
                FindObjectsKindaCollidingSectorList(rsector.GetOverlapObjectPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
            if (bCheckDummies)
                FindObjectsKindaCollidingSectorList(sector.GetOverlapDummyPtrList(), Coors, Range, Dist2D, pNum, MaxNum, ppResults);
        }
    }
}

void CWorld::FindObjectsKindaCollidingSectorList(CPtrList& list, const CVector& Coors, float Range, bool Dist2D, int16* pNum, int16 MaxNum, CEntity** ppResults)
{
    float Distance;
    CVector Diff;

    CPtrNode* pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity* pEntity11 = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity11->GetScanCode() != GetCurrentScanCode())
        {
            pEntity11->SetScanCode(GetCurrentScanCode());

            Diff = Coors - pEntity11->GetBoundCentre();

            if (Dist2D)
                Distance = Diff.Magnitude2D();
            else
                Distance = Diff.Magnitude();

            if (Distance < Range + pEntity11->GetBoundRadius())
            {
                if (*pNum < MaxNum)
                {
                    if (ppResults)
                        ppResults[*pNum] = pEntity11;

                    (*pNum)++;
                }
            }
        }
    }
}

void CWorld::FindNearestObjectOfTypeSectorList(int32 ModelIndex, CPtrList& list, const CVector& Coors, float Range, bool Dist2D, CEntity** ppResult, float* pNearestDist)
{
    float Distance;

    CPtrNode* pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            if ((int32)pEntity->GetModelIndex() == ModelIndex || ModelIndex < 0)
            {
                CVector Diff = Coors - pEntity->GetPosition();

                if (Dist2D)
                    Distance = Diff.Magnitude2D();
                else
                    Distance = Diff.Magnitude();

                if (Distance < *pNearestDist)
                {
                    *pNearestDist = Distance;
                    *ppResult = pEntity;
                }
            }
        }
    }
}

void CWorld::FindObjectsIntersectingCubeSectorList(CPtrList& list, const CVector& CoorsMin, const CVector& CoorsMax, int16* pNum, int16 MaxNum, CEntity** ppResults)
{
    CVector Diff;
    CEntity* pEntity;

    CPtrNode* pNode = list.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            if (pEntity->GetPosition().x + pEntity->GetBoundRadius() >= CoorsMin.x && pEntity->GetPosition().x - pEntity->GetBoundRadius() <= CoorsMax.x &&
                pEntity->GetPosition().y + pEntity->GetBoundRadius() >= CoorsMin.y && pEntity->GetPosition().y - pEntity->GetBoundRadius() <= CoorsMax.y &&
                pEntity->GetPosition().z + pEntity->GetBoundRadius() >= CoorsMin.z && pEntity->GetPosition().z - pEntity->GetBoundRadius() <= CoorsMax.z)
            {
                if (*pNum < MaxNum)
                {
                    if (ppResults)
                        ppResults[*pNum] = pEntity;

                    (*pNum)++;
                }
            }
        }
    }
}

void CWorld::FindObjectsIntersectingAngledCollisionBoxSectorList(CPtrList& list, const CBox& Box, const CMatrix& RotationOfBoxMatrix, const CVector& BoxCentre, int16* pNum,
                                                                 int16 MaxNum, CEntity** ppResults)
{
    CEntity* pEntity;
    CColSphere Sphere;

    CPtrNode* pNode = list.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            Sphere.m_vecCentre = pEntity->GetPosition();
            Sphere.m_fRadius = pEntity->GetBoundRadius();
            Sphere.m_vecCentre -= BoxCentre;

            Sphere.m_vecCentre = Multiply3x3(Sphere.m_vecCentre, RotationOfBoxMatrix);

            if (CCollision::TestSphereBox(Sphere, Box))
            {
                if (*pNum < MaxNum)
                {
                    if (ppResults)
                        ppResults[*pNum] = pEntity;

                    (*pNum)++;
                }
            }
        }
    }
}

void CWorld::FindMissionEntitiesIntersectingCubeSectorList(CPtrList& list, const CVector& CoorsMin, const CVector& CoorsMax, int16* pNum, int16 MaxNum, CEntity** ppResults,
                                                           bool EntitiesAreVehicles, bool EntitiesArePeds, bool EntitiesAreObjects)
{
    CVector Diff;
    CEntity* pEntity;
    bool IsAMissionEntity;

    CPtrNode* pNode = list.GetHeadPtr();
    while (pNode)
    {
        pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            IsAMissionEntity = FALSE;
            if (EntitiesAreVehicles)
            {
                if (((CVehicle*)pEntity)->GetVehicleCreatedBy() == MISSION_VEHICLE)
                    IsAMissionEntity = TRUE;
            }
            else if (EntitiesArePeds)
            {
                IsAMissionEntity = TRUE;            // sa-mp: every ped is a mission char
            }
            else
            {
                if (((CObject*)pEntity)->ObjectCreatedBy == MISSION_OBJECT || ((CObject*)pEntity)->ObjectCreatedBy == MISSION_BRAIN_OBJECT)
                    IsAMissionEntity = TRUE;
            }

            if (IsAMissionEntity)
            {
                if (pEntity->GetPosition().x + pEntity->GetBoundRadius() >= CoorsMin.x && pEntity->GetPosition().x - pEntity->GetBoundRadius() <= CoorsMax.x &&
                    pEntity->GetPosition().y + pEntity->GetBoundRadius() >= CoorsMin.y && pEntity->GetPosition().y - pEntity->GetBoundRadius() <= CoorsMax.y &&
                    pEntity->GetPosition().z + pEntity->GetBoundRadius() >= CoorsMin.z && pEntity->GetPosition().z - pEntity->GetBoundRadius() <= CoorsMax.z)
                {
                    if (*pNum < MaxNum)
                    {
                        if (ppResults)
                            ppResults[*pNum] = pEntity;

                        (*pNum)++;
                    }
                }
            }
        }
    }
}

float CWorld::FindGroundZForCoord(float x, float y)
{
    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity* TestEntity;
    bool ReturnValue = false;

    TestCoors.x = x;
    TestCoors.y = y;
    TestCoors.z = WORLD_LINE_TEST_TOP_Z;

    ReturnValue = ProcessVerticalLine(TestCoors, WORLD_LINE_TEST_BOTTOM_Z, TestColPoint, TestEntity, true, false, false, false, true, false, NULL);

    if (ReturnValue == false)
        return WORLD_DEFAULT_GROUND_Z;

    return TestColPoint.GetPosition().z;
}

float CWorld::FindGroundZFor3DCoord(float x, float y, float z, bool* pBool, CEntity** ppEnt)
{
    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity* TestEntity;
    bool ReturnValue = false;

    TestCoors.x = x;
    TestCoors.y = y;
    TestCoors.z = z;

    ReturnValue = ProcessVerticalLine(TestCoors, WORLD_LINE_TEST_BOTTOM_Z, TestColPoint, TestEntity, true, false, false, false, false, false, NULL);

    if (ReturnValue == false)
    {
        if (pBool)
            *pBool = false;
        if (ppEnt)
            *ppEnt = NULL;
        return 0.0f;
    }
    else
    {
        if (pBool)
            *pBool = true;
        if (ppEnt)
            *ppEnt = TestEntity;
        return TestColPoint.GetPosition().z;
    }
}

// Up from the point: the first surface above it. Prints when there's nowhere to put the answer
float CWorld::FindRoofZFor3DCoord(float x, float y, float z, bool* pBool)
{
    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity* TestEntity;
    bool ReturnValue = false;

    TestCoors.x = x;
    TestCoors.y = y;
    TestCoors.z = z;

    ReturnValue = ProcessVerticalLine(TestCoors, WORLD_LINE_TEST_TOP_Z, TestColPoint, TestEntity, true, false, false, false, true, false, NULL);

    if (ReturnValue == false)
    {
        if (pBool)
            *pBool = false;
        return WORLD_DEFAULT_GROUND_Z;
    }
    else
    {
        if (pBool)
            *pBool = true;
        return TestColPoint.GetPosition().z;
    }
}

void CWorld::RemoveReferencesToDeletedObject(CEntity* pToBeDeletedEntity)
{
    CPedPool& PedPool = CPools::GetPedPool();
    CPed* pPed;
    int32 i = PedPool.GetSize();
    while (i--)
    {
        pPed = PedPool.GetSlot(i);

        if (pPed && pPed != pToBeDeletedEntity)
        {
            pPed->RemoveRefsToEntity(pToBeDeletedEntity);

            if (pPed->m_pGroundPhysical == pToBeDeletedEntity)
                pPed->m_pGroundPhysical = NULL;
        }
    }

    // what sleeps on it falls
    CVehicle::WakeOnObject(pToBeDeletedEntity);

    CVehiclePool& VehPool = CPools::GetVehiclePool();
    CVehicle* pVehicle;
    i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);

        if (pVehicle && pVehicle != pToBeDeletedEntity)
        {
            pVehicle->RemoveRefsToEntity(pToBeDeletedEntity);
            pVehicle->RemoveRefsToVehicle(pToBeDeletedEntity);
        }
    }

    CObjectPool& ObjPool = CPools::GetObjectPool();
    CObject* pObject;
    i = ObjPool.GetSize();
    while (i--)
    {
        pObject = ObjPool.GetSlot(i);

        if (pObject && pObject != pToBeDeletedEntity)
        {
            pObject->RemoveRefsToEntity(pToBeDeletedEntity);
        }
    }
}

void CWorld::SetPedsOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity* pCulprit)
{
    CPedPool& pool = CPools::GetPedPool();
    CPed* pPed;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);

        if (pPed && pPed->GetPedState() != PED_DEAD && !pPed->m_nPedFlags.bInVehicle && !pPed->m_pFire && !pPed->m_nPhysicalFlags.bNotDamagedByFlames)
        {
            if (ABS(pPed->GetPosition().z - CenterZ) < 5.0f)
            {
                float RadiusMultiplier = 1.0f;
                if (pPed == pCulprit)
                    RadiusMultiplier = 0.5f;

                if (ABS(pPed->GetPosition().x - CenterX) < Radius * RadiusMultiplier && ABS(pPed->GetPosition().y - CenterY) < Radius * RadiusMultiplier)
                {
                    if (!pPed->m_nPhysicalFlags.bOnlyDamagedByPlayer || !pCulprit || (pCulprit->GetIsTypePed() && ((CPed*)pCulprit)->IsPlayer()))
                    {
                        gFireManager.StartFire(pPed, pCulprit, FIRE_DEFAULT_SIZE, true, FIRE_ENTITY_BURN_TIME, 2);
                    }
                }
            }
        }
    }
}

void CWorld::SetCarsOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity* pCulprit)
{
    CVehiclePool& pool = CPools::GetVehiclePool();
    CVehicle* pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);

        if (pVehicle && pVehicle->GetStatus() != STATUS_WRECKED && !pVehicle->m_pFire && !pVehicle->m_nPhysicalFlags.bNotDamagedByFlames)
        {
            if (ABS(pVehicle->GetPosition().z - CenterZ) < 5.0f && ABS(pVehicle->GetPosition().x - CenterX) < Radius && ABS(pVehicle->GetPosition().y - CenterY) < Radius)
            {
                gFireManager.StartFire(pVehicle, pCulprit, FIRE_DEFAULT_SIZE, true, FIRE_ENTITY_BURN_TIME, FIRE_DEFAULT_GENERATIONS);
            }
        }
    }
}

void CWorld::SetWorldOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity* pCulprit)
{
    CVector pos(CenterX, CenterY, CenterZ);

    CEntity* colEntity = TestSphereAgainstWorld(pos, Radius, NULL, true, false, false, true, false, false);

    if (colEntity)
    {
        if (gFireManager.GetNumFiresInRange(&pos, 2.0f) == 0)
        {
            gFireManager.StartFire(pos, FIRE_DEFAULT_SIZE, true, NULL, 7000, FIRE_DEFAULT_GENERATIONS, true);
        }
    }
}

void CWorld::RemoveFallenPeds()
{
    CPedPool& pool = CPools::GetPedPool();
    CPed* pPed;
    int32 i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);

        if (pPed)
        {
            // Fell through the world: put back on the nearest node
            if (pPed->GetPosition().z < WORLD_FALLEN_Z)
            {
                CNodeAddress NearestNode = ThePaths.FindNodeClosestToCoors(pPed->GetPosition(), 1, PF_HUGE_DIST, false, false, false, false, false);
                if (NearestNode.IsEmpty())
                {
                    pPed->GetMatrix().tz = WORLD_FALLEN_PED_RESET_Z;
                    pPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);
                }
                else
                {
                    pPed->Teleport(CVector(ThePaths.FindNodePointer(NearestNode)->GetCoors().x, ThePaths.FindNodePointer(NearestNode)->GetCoors().y,
                                           ThePaths.FindNodePointer(NearestNode)->GetCoors().z + 2.0f),
                                   false);
                    pPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);
                }
            }
        }
    }
}

void CWorld::RemoveFallenCars()
{
    CVehiclePool& pool = CPools::GetVehiclePool();
    CVehicle* pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);

        if (pVehicle)
        {
            // Fell through the world: the cars that matter are put back, random and parked ones go
            if (pVehicle->GetPosition().z < WORLD_FALLEN_Z)
            {
                if ((pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE && !pVehicle->m_nPhysicalFlags.bRenderScorched) || pVehicle == FindPlayerVehicle() ||
                    (pVehicle->pDriver && pVehicle->pDriver->IsPlayer()))
                {
                    CNodeAddress NearestNode = ThePaths.FindNodeClosestToCoors(pVehicle->GetPosition(), 0, PF_HUGE_DIST, false, false, false, false, false);
                    if (NearestNode.IsEmpty())
                    {
                        pVehicle->Teleport(CVector(pVehicle->GetPosition().x, pVehicle->GetPosition().y, 0.0f), true);
                    }
                    else
                    {
                        pVehicle->Teleport(CVector(ThePaths.FindNodePointer(NearestNode)->GetCoors().x, ThePaths.FindNodePointer(NearestNode)->GetCoors().y,
                                                   ThePaths.FindNodePointer(NearestNode)->GetCoors().z + 3.0f),
                                           true);
                    }
                    pVehicle->SetMoveSpeed(0.0f, 0.0f, 0.0f);
                }
            }
        }
    }
}

void CWorld::UseDetonator(CEntity* pUser)
{
    CVehiclePool& VehiclePool = CPools::GetVehiclePool();
    CVehicle* pVeh;
    int32 i = VehiclePool.GetSize();
    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->BombOnBoard == CARBOMB_REMOTE && pVeh->pBombOwner == pUser)
        {
            pVeh->BombOnBoard = CARBOMB_NONE;
            pVeh->DelayedExplosion = 500;
            pVeh->pDelayedExplosionInflictor = pVeh->pBombOwner;
            if (pVeh->pDelayedExplosionInflictor)
                REGISTER_REFERENCE(pVeh->pDelayedExplosionInflictor, &pVeh->pDelayedExplosionInflictor);
        }
    }

    CProjectileInfo::RemoveDetonatorProjectiles(pUser);
}

CEntity* CWorld::TestSphereAgainstWorld(CVector Coors, float Radius, CEntity* pException, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                        bool bCheckDummies, bool bCamIgnoreCertainObjects)
{
    ASSERT_NOT_IN_JOB();
    CEntity* pColEnt = NULL;
    int32 nLeft = ClampSector(SECTOR_FROM_COORD(Coors.x - Radius), NUM_SECTORS_X);
    int32 nBottom = ClampSector(SECTOR_FROM_COORD(Coors.y - Radius), NUM_SECTORS_Y);
    int32 nRight = ClampSector(SECTOR_FROM_COORD(Coors.x + Radius), NUM_SECTORS_X);
    int32 nTop = ClampSector(SECTOR_FROM_COORD(Coors.y + Radius), NUM_SECTORS_Y);

    AdvanceCurrentScanCode();

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector& sector = GetSector(x, y);
            CRepeatSector& rsector = GetRepeatSector(x, y);

            if (bCheckBuildings)
            {
                pColEnt = TestSphereAgainstSectorList(sector.GetOverlapBuildingPtrList(), Coors, Radius, pException, false);
                if (pColEnt)
                    return pColEnt;
            }
            if (bCheckVehicles)
            {
                pColEnt = TestSphereAgainstSectorList(rsector.GetOverlapVehiclePtrList(), Coors, Radius, pException, false);
                if (pColEnt)
                    return pColEnt;
            }
            if (bCheckPeds)
            {
                pColEnt = TestSphereAgainstSectorList(rsector.GetOverlapPedPtrList(), Coors, Radius, pException, false);
                if (pColEnt)
                    return pColEnt;
            }
            if (bCheckObjects)
            {
                pColEnt = TestSphereAgainstSectorList(rsector.GetOverlapObjectPtrList(), Coors, Radius, pException, bCamIgnoreCertainObjects);
                if (pColEnt)
                    return pColEnt;
            }
            if (bCheckDummies)
            {
                pColEnt = TestSphereAgainstSectorList(sector.GetOverlapDummyPtrList(), Coors, Radius, pException, false);
                if (pColEnt)
                    return pColEnt;
            }
        }
    }

    return pColEnt;
}

CEntity* CWorld::TestSphereAgainstSectorList(CPtrList& list, CVector Coors, float Radius, CEntity* pException, bool bCamIgnoreCertainObjects)
{
    float Distance;
    CVector Diff;
    int32 NumCols;
    CMatrix OurMat;
    CColModel OurColModel;
    CCollisionData OurColData;
    CColSphere OurColSphere;

    OurColModel.GetBoundSphere().m_vecCentre = CVector(0.0f, 0.0f, 0.0f);
    OurColModel.GetBoundSphere().m_fRadius = Radius;

    OurColModel.m_pColData = &OurColData;

    OurColModel.GetBoundBox().m_vecMin.x = -Radius;
    OurColModel.GetBoundBox().m_vecMin.y = -Radius;
    OurColModel.GetBoundBox().m_vecMin.z = -Radius;
    OurColModel.GetBoundBox().m_vecMax.x = Radius;
    OurColModel.GetBoundBox().m_vecMax.y = Radius;
    OurColModel.GetBoundBox().m_vecMax.z = Radius;

    OurColSphere.m_vecCentre = CVector(0.0f, 0.0f, 0.0f);
    OurColSphere.m_fRadius = Radius;

    OurColData.m_nNoOfSpheres = 1;
    OurColData.m_pSphereArray = &OurColSphere;

    OurMat.SetTranslate(Coors);

    CPtrNode* pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != GetCurrentScanCode())
        {
            pEntity->SetScanCode(GetCurrentScanCode());

            if (pEntity != pException && pEntity->GetUsesCollision() && !(bCamIgnoreCertainObjects && CameraToIgnoreThisObject(pEntity)))
            {
                Diff = Coors - pEntity->GetBoundCentre();
                Distance = Diff.Magnitude();

                if (Distance < pEntity->GetBoundRadius() + Radius)
                {
                    NumCols = CCollision::ProcessColModels(OurMat, OurColModel, pEntity->GetMatrix(), pEntity->GetColModel(), gaTempSphereColPoints, NULL, NULL, false);
                    // the second test is never true, as one member can't be both
                    if (NumCols || (pEntity->GetIsTypeVehicle() && ((CVehicle*)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
                                    ((CVehicle*)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_PLANE && Radius + pEntity->GetColModel().GetBoundBox().m_vecMax.x > Distance))
                    {
                        OurColModel.m_pColData = NULL;
                        return pEntity;
                    }
                }
            }
        }
    }

    OurColModel.m_pColData = NULL;
    return NULL;
}

void CWorld::RemoveEntityInsteadOfProcessingIt(CEntity* pEntityToRemove)
{
    switch (pEntityToRemove->GetType())
    {
        case ENTITY_TYPE_PED:
            if (FindPlayerPed() == pEntityToRemove)
                Remove(pEntityToRemove);
            else
                RemovePed((CPed*)pEntityToRemove);
            break;
        default:
            Remove(pEntityToRemove);
            delete pEntityToRemove;
            break;
    }
}

void CWorld::ClearExcitingStuffFromArea(const CVector& Centre, float Radius, bool bRemoveProjectiles)
{
    int32 nPoolSize;
    int32 loop;
    float DistSqr;
    CVector vecPos;
    CPed* pPed;
    CPedPool& pPedPool = CPools::GetPedPool();
    CVehicle* pVehicle;
    CVehiclePool& pVehPool = CPools::GetVehiclePool();

    nPoolSize = pPedPool.GetSize();
    for (loop = 0; loop < nPoolSize; loop++)
    {
        pPed = pPedPool.GetSlot(loop);

        if (pPed)
        {
            if (!pPed->IsPlayer() && pPed->CanBeDeleted())
            {
                vecPos = pPed->GetPosition();
                DistSqr = (vecPos.x - Centre.x) * (vecPos.x - Centre.x) + (vecPos.y - Centre.y) * (vecPos.y - Centre.y);

                if (DistSqr < Radius * Radius)
                {
                    RemovePed(pPed);
                }
            }
        }
    }

    nPoolSize = pVehPool.GetSize();
    for (loop = 0; loop < nPoolSize; loop++)
    {
        pVehicle = pVehPool.GetSlot(loop);

        if (pVehicle)
        {
            if (pVehicle != FindPlayerPed()->m_pEntityStandingOn || pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT)
            {
                vecPos = pVehicle->GetPosition();
                DistSqr = (vecPos.x - Centre.x) * (vecPos.x - Centre.x) + (vecPos.y - Centre.y) * (vecPos.y - Centre.y);

                if (DistSqr < Radius * Radius)
                {
                    if (!pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted())
                    {
                        if (pVehicle->pDriver)
                        {
                            RemovePed(pVehicle->pDriver);
                            CLEAR_REFERENCE(pVehicle->pDriver);
                            pVehicle->pDriver = NULL;
                        }

                        for (int i = 0; i < pVehicle->m_nMaxPassengers; i++)
                        {
                            if (pVehicle->pPassengers[i])
                            {
                                CPed* pTempPed = pVehicle->pPassengers[i];
                                pVehicle->RemovePassenger(pTempPed);
                                RemovePed(pTempPed);
                            }
                        }

                        Remove(pVehicle);
                        delete pVehicle;
                    }
                }
            }
        }
    }

    CObject::DeleteAllTempObjectsInArea(Centre, Radius);

    gFireManager.ExtinguishPoint(Centre, Radius);

    ExtinguishAllCarFiresInArea(Centre, Radius);

    CExplosion::RemoveAllExplosionsInArea(Centre, Radius);

    if (bRemoveProjectiles)
    {
        CProjectileInfo::RemoveAllProjectiles();
        CShadows::TidyUpShadows();
    }

    CPickups::RemoveUnnecessaryPickups(Centre, Radius);
}

void CWorld::ClearCarsFromArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ)
{
    int32 nPoolSize;
    int32 loop;
    CVector vecPos;
    CVehicle* pVehicle;
    CVehiclePool& pVehPool = CPools::GetVehiclePool();

    nPoolSize = pVehPool.GetSize();

    for (loop = 0; loop < nPoolSize; loop++)
    {
        pVehicle = pVehPool.GetSlot(loop);

        if (pVehicle)
        {
            // A boat the player's standing on stays
            if (pVehicle != FindPlayerPed()->m_pEntityStandingOn || pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT)
            {
                vecPos = pVehicle->GetPosition();

                if (vecPos.x >= MinX && vecPos.x <= MaxX && vecPos.y >= MinY && vecPos.y <= MaxY && vecPos.z >= MinZ && vecPos.z <= MaxZ)
                {
                    if (!pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted())
                    {
                        if (pVehicle->pDriver)
                        {
                            CPed* pDriver = pVehicle->pDriver;
                            CLEAR_REFERENCE(pVehicle->pDriver);
                            pVehicle->pDriver = NULL;
                            Remove(pDriver);
                            delete pDriver;
                        }

                        for (int i = 0; i < pVehicle->m_nMaxPassengers; i++)
                        {
                            if (pVehicle->pPassengers[i])
                            {
                                CPed* pTempPed = pVehicle->pPassengers[i];
                                pVehicle->RemovePassenger(pTempPed);
                                Remove(pTempPed);
                                delete pTempPed;
                            }
                        }

                        Remove(pVehicle);
                        delete pVehicle;
                    }
                }
            }
        }
    }
}

void CWorld::ClearPedsFromArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ)
{
    int32 nPoolSize;
    int32 loop;
    CVector vecPos;
    CPed* pPed;
    CPedPool& pPedPool = CPools::GetPedPool();

    nPoolSize = pPedPool.GetSize();

    for (loop = 0; loop < nPoolSize; loop++)
    {
        pPed = pPedPool.GetSlot(loop);

        if (pPed)
        {
            if (!pPed->IsPlayer() && pPed->CanBeDeleted())
            {
                vecPos = pPed->GetPosition();

                if (vecPos.x >= MinX && vecPos.x <= MaxX && vecPos.y >= MinY && vecPos.y <= MaxY && vecPos.z >= MinZ && vecPos.z <= MaxZ)
                {
                    Remove(pPed);
                    delete pPed;
                }
            }
        }
    }
}

void CWorld::SetAllCarsCanBeDamaged(bool DmgeFlag)
{
    int32 nPoolSize;
    int32 loop;
    CVehicle* pVehicle;
    CVehiclePool& pVehPool = CPools::GetVehiclePool();

    nPoolSize = pVehPool.GetSize();

    for (loop = 0; loop < nPoolSize; loop++)
    {
        pVehicle = pVehPool.GetSlot(loop);

        if (pVehicle)
            pVehicle->SetCanBeDamaged(DmgeFlag);
    }
}

void CWorld::ExtinguishAllCarFiresInArea(CVector Centre, float Radius)
{
    int32 nPoolSize;
    int32 loop;
    CVehicle* pVehicle;
    CVehiclePool& pVehPool = CPools::GetVehiclePool();
    float DistSqr;

    nPoolSize = pVehPool.GetSize();

    for (loop = 0; loop < nPoolSize; loop++)
    {
        pVehicle = pVehPool.GetSlot(loop);

        if (pVehicle)
        {
            DistSqr = (Centre.x - pVehicle->GetPosition().x) * (Centre.x - pVehicle->GetPosition().x) +
                      (Centre.y - pVehicle->GetPosition().y) * (Centre.y - pVehicle->GetPosition().y) +
                      (Centre.z - pVehicle->GetPosition().z) * (Centre.z - pVehicle->GetPosition().z);

            if (DistSqr < Radius * Radius)
            {
                pVehicle->ExtinguishCarFire();
            }
        }
    }
}

bool CWorld::CameraToIgnoreThisObject(CEntity* pObject)
{
    if (CGarages::IsModelIndexADoor(pObject->GetModelIndex()))
    {
        return false;
    }
    else
    {
        uint8 flagCollide = ((CObject*)pObject)->m_pObjectInfo->m_CamAvoidThis;

        bool bPedMode = gCurCamColVars < CAM_COL_VARS_FOLLOW_CAR_NEAR_RANGE;

        switch (flagCollide)
        {
            case CAMERA_DISALLOW_COLLISION:
                return true;
            case CAMERA_ALLOW_COLLISION_PED_ONLY:
                return !bPedMode;
            case CAMERA_ALLOW_COLLISION:
                return false;
            case CAMERA_ALLOW_COLLISION_VEHICLE_ONLY:
                return bPedMode;
        }
    }
    return true;
}

int32 CWorld::FindPlayerSlotWithPedPointer(void* pPlayersPed)
{
    int32 C;

    for (C = 0; C < 2; C++)
    {
        if (Players[C].pPed == pPlayersPed)
            return C;
    }
    return -1;
}

#define CLEAR_SPACE_MAX_ENTITIES_FOUND 16

void CWorld::ClearSpaceForMissionEntity(const CVector& Coors, CEntity* pEnt)
{
    static CColPoint aTempColPoints[MAX_COLLISION_POINTS];

    float Range;
    int16 NumberOfCollisions;
    int32 NumOfCollisionsForCurrentEnt;
    CEntity* pCollidingEnts[CLEAR_SPACE_MAX_ENTITIES_FOUND];
    CEntity* pCurrentEnt;

    CPed* pPed;
    CVehicle* pVehicle;
    uint16 loop;

    Range = pEnt->GetBoundRadius();

    NumberOfCollisions = 0;

    FindObjectsKindaColliding(Coors, Range, false, &NumberOfCollisions, CLEAR_SPACE_MAX_ENTITIES_FOUND, pCollidingEnts, false, true, true, false, false);

    if (NumberOfCollisions > 0)
    {
        for (loop = 0; loop < NumberOfCollisions; loop++)
        {
            pCurrentEnt = pCollidingEnts[loop];

            if (pCurrentEnt != pEnt)
            {
                // the entity types as numbers, ENTITY_TYPE_PED as 3
                switch (pCurrentEnt->GetType())
                {
                    case ENTITY_TYPE_PED:
                        pPed = (CPed*)pCurrentEnt;

                        if (pPed->m_nPedFlags.bInVehicle)
                            pCollidingEnts[loop] = NULL;
                        break;
                }
            }
        }

        for (loop = 0; loop < NumberOfCollisions; loop++)
        {
            pCurrentEnt = pCollidingEnts[loop];

            if (pCurrentEnt != pEnt && pCurrentEnt != NULL)
            {
                CColModel& colModel = pEnt->GetColModel();
                CCollisionData* pColData = colModel.GetCollisionData();

                if (pColData)
                {
                    float nStoreLines = pColData->m_nNoOfLines;
                    if (pColData->m_nNoOfLines > 0)
                        pColData->m_nNoOfLines = 0;

                    NumOfCollisionsForCurrentEnt =
                        CCollision::ProcessColModels(pEnt->GetMatrix(), colModel, pCurrentEnt->GetMatrix(), pCurrentEnt->GetColModel(), aTempColPoints, NULL, NULL, false);

                    if (nStoreLines > 0)
                        pColData->m_nNoOfLines = nStoreLines;

                    if (NumOfCollisionsForCurrentEnt > 0)
                    {
                        switch (pCurrentEnt->GetType())
                        {
                            case 2:            // ENTITY_TYPE_VEHICLE
                                pVehicle = (CVehicle*)pCurrentEnt;

                                if (!pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted())
                                {
                                    if (pVehicle->pDriver)
                                    {
                                        RemovePed(pVehicle->pDriver);
                                        CLEAR_REFERENCE(pVehicle->pDriver);
                                        pVehicle->pDriver = NULL;
                                    }

                                    for (int i = 0; i < pVehicle->m_nMaxPassengers; i++)
                                    {
                                        if (pVehicle->pPassengers[i])
                                        {
                                            CPed* pTempPed = pVehicle->pPassengers[i];

                                            pVehicle->RemovePassenger(pTempPed);
                                            RemovePed(pTempPed);
                                        }
                                    }

                                    Remove(pVehicle);
                                    delete pVehicle;
                                }
                                break;

                            case ENTITY_TYPE_PED:
                                pPed = (CPed*)pCurrentEnt;

                                if (!pPed->IsPlayer() && pPed->CanBeDeleted())
                                    RemovePed(pPed);
                                break;
                        }
                    }
                }
            }
        }
    }
}

// the objects near the player are real, the ones further off dummies
static float FindDummyDistForModel(int32 ModelIndex)
{
    if (ModelIndex == MODEL_MIL_SAMSITE || ModelIndex == MODEL_SAMSITE_SFXRF)
        return 750.0f;
    return 80.0f;
}

static bool TestRoomForDummyObject(CObject* pObject)
{
    CVector Center;
    float Radius;
    int16 Num;

    Center = pObject->GetRelatedDummy()->GetBoundCentre();
    Radius = CModelInfo::GetColModel(pObject->GetModelIndex()).GetBoundRadius();

    CWorld::FindObjectsKindaColliding(Center, Radius, false, &Num, 2, NULL, false, true, true, false, false);

    if (Num)
        return false;

    return true;
}

static bool TestSafeForRealObject(CDummyObject* pDummy)
{
    CColModel& cCol = CModelInfo::GetColModel(pDummy->GetModelIndex());
    int32 nLeft = MAX((int32)CMaths::Floor((pDummy->GetPosition().x - cCol.GetBoundRadius()) / 50.0f + 60.0f), 0);
    int32 nBottom = MAX((int32)CMaths::Floor((pDummy->GetPosition().y - cCol.GetBoundRadius()) / 50.0f + 60.0f), 0);
    int32 nRight = MIN((int32)CMaths::Floor((pDummy->GetPosition().x + cCol.GetBoundRadius()) / 50.0f + 60.0f), NUM_SECTORS_X);
    int32 nTop = MIN((int32)CMaths::Floor((pDummy->GetPosition().y + cCol.GetBoundRadius()) / 50.0f + 60.0f), NUM_SECTORS_Y);

    CVector centre;
    float radius = pDummy->GetBoundRadius();
    pDummy->GetBoundCentre(centre);

    int32 nNoOfCollisions = 0;
    static CColPoint aTempColPoints[MAX_COLLISION_POINTS];

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CRepeatSector& rsector = CWorld::GetRepeatSector(x, y);
            CPtrNode* pNode = rsector.GetOverlapVehiclePtrList().GetHeadPtr();
            while (pNode)
            {
                CEntity* pEntity3 = (CEntity*)pNode->GetPtr();
                pNode = pNode->GetNextPtr();

                if (pEntity3->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity3->GetIsTouching(centre, radius))
                {
                    pEntity3->SetScanCode(CWorld::GetCurrentScanCode());
                    nNoOfCollisions = CCollision::ProcessColModels(pDummy->GetMatrix(), cCol, pEntity3->GetMatrix(), pEntity3->GetColModel(), aTempColPoints, NULL, NULL, false);
                    if (nNoOfCollisions > 0)
                        return false;
                }
            }
        }
    }

    return true;
}

static void ConvertToRealObject(CDummyObject* pDummyObject)
{
    CObject* pObject;

    if (TestSafeForRealObject(pDummyObject))
    {
        pObject = pDummyObject->CreateObject();
        if (pObject)
        {
            CWorld::Remove(pDummyObject);
            pDummyObject->m_nFlags.bIsVisible = false;

            pDummyObject->ResolveReferences();

            pObject->SetRelatedDummy(pDummyObject);

            CWorld::Add(pObject);

            if (CGlass::IsObjectGlass(pObject) && !CGlass::GlassObjectKeepsOwnModel(pObject))
            {
                pObject->m_nFlags.bIsVisible = false;
            }
            else if (pObject->GetModelIndex() == MODEL_BOUY || pObject->GetNeverGoStatic())
            {
                pObject->SetIsStatic(false);
                pObject->SetMoveSpeed(0.0f, 0.0f, -0.001f);
                pObject->m_nPhysicalFlags.bForceFullWaterCheck = true;
                pObject->AddToMovingList();
            }
        }
    }
}

static void ConvertToDummyObject(CObject* pObject)
{
    CDummyObject* pDummyObject = pObject->GetRelatedDummy();

    if (pDummyObject)
    {
        if (!TestRoomForDummyObject(pObject))
            return;

        pDummyObject->m_nFlags.bIsVisible = true;
        pDummyObject->UpdateFromObject(pObject);
    }

    // a bug in the original: this runs without a related dummy too, and writes through the null pointer for glass
    if (CGlass::IsObjectGlass(pObject) && !CGlass::GlassObjectKeepsOwnModel(pObject))
    {
        pDummyObject->m_nFlags.bIsVisible = false;
    }

    CWorld::Remove(pObject);
    delete pObject;

    if (pDummyObject)
    {
        CWorld::Add(pDummyObject);
    }
}

static void ManageObject(CObject* pObj, const CVector& vecCentre)
{
    if (pObj->CanBeDeleted())
    {
        CVector vecTargetObject = pObj->GetPosition() - vecCentre;
        float fDistance = vecTargetObject.Magnitude();

        if (pObj->ObjectCreatedBy == TEMP_OBJECT)
        {
            if (pObj->GetModelIndex() == MODEL_DYN_ROADBARRIER_6 || pObj->GetModelIndex() == MODEL_LA_FUCKCAR1 || pObj->GetModelIndex() == MODEL_LA_FUCKCAR2 ||
                pObj->GetModelIndex() == MODEL_BEACHBALL)
            {
                if (fDistance > 120.0f)
                {
                    CWorld::Remove(pObj);
                    delete pObj;
                }
            }
            else if (pObj->GetModelIndex() >= MODEL_BEACHTOWEL04 && pObj->GetModelIndex() <= MODEL_BEACHTOWEL01)
            {
                if (fDistance > 64.5f || (fDistance > 35.0f && !pObj->GetIsOnScreen()))
                {
                    CWorld::Remove(pObj);
                    delete pObj;
                }
            }
            else
            {
                if (fDistance > 54.5f || (fDistance > 25.0f && !pObj->GetIsOnScreen()) || CTimer::GetTimeInMilliseconds() > pObj->m_nEndOfLifeTime)
                {
                    CWorld::Remove(pObj);
                    delete pObj;
                }
                else if (pObj->GetRwObject())
                {
                    if (pObj->GetRwObject()->type == rw::Clump::ID)
                    {
                        if (pObj->m_nObjectFlags.bFadeOut)
                        {
                            if (CVisibilityPlugins::GetClumpAlpha((rw::Clump*)pObj->GetRwObject()) == 0 || !pObj->IsVisible())
                            {
                                CWorld::Remove(pObj);
                                delete pObj;
                            }
                        }
                    }
                }
            }
        }
        else
        {
            float fResetDist;
            if (pObj->GetRelatedDummy())
            {
                CVector vecResetDist = pObj->GetRelatedDummy()->GetPosition() - vecCentre;
                fResetDist = vecResetDist.Magnitude();
            }
            else
            {
                fResetDist = 100000.0f;
            }

            if (fDistance > FindDummyDistForModel(pObj->GetModelIndex()) && fResetDist > FindDummyDistForModel(pObj->GetModelIndex()))
            {
                ConvertToDummyObject(pObj);
            }
        }
    }
}

static void ManageDummy(CDummy* pDummy, const CVector& vecCentre)
{
    if (pDummy->IsInCurrentArea() && pDummy->m_nFlags.bIsVisible)
    {
        float fDistance = (pDummy->GetPosition() - vecCentre).Magnitude();

        if (fDistance < FindDummyDistForModel(pDummy->GetModelIndex()))
        {
            ConvertToRealObject((CDummyObject*)pDummy);
        }
    }
}

void CWorld::ManageAllObjectsAndDummies()
{
    CVector vecCentre = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

    CObject* pObjHeld = NULL;
    CTask* pTask = FindPlayerPed(0)->GetPedIntelligence()->GetTaskHold(false);
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_HOLD_ENTITY)
    {
        if (((CTaskSimpleHoldEntity*)pTask)->GetEntityBeingHeld()->GetIsTypeObject())
            pObjHeld = (CObject*)((CTaskSimpleHoldEntity*)pTask)->GetEntityBeingHeld();
    }

    CObjectPool& objectPool = CPools::GetObjectPool();
    int32 i = objectPool.GetSize();
    while (i--)
    {
        CObject* pObject = objectPool.GetSlot(i);
        if (pObject && pObject != pObjHeld)
            ManageObject(pObject, vecCentre);
    }

    CDummyPool& dummyPool = CPools::GetDummyPool();
    i = dummyPool.GetSize();
    while (i--)
    {
        CDummy* pDummy = dummyPool.GetSlot(i);
        if (pDummy)
            ManageDummy(pDummy, vecCentre);
    }
}

void CWorld::ManageObjectsAndDummies()
{
    ZoneScopedN("CWorld::ManageObjectsAndDummies");
    CVector vecCentre;
    CDummyPool& pDummyPool = CPools::GetDummyPool();
    CObjectPool& pObjPool = CPools::GetObjectPool();
    CDummy* pDummy;
    CObject* pObj;
    int32 CurrSlot;
    int16 Batch;
    int32 PoolSize;

    Batch = CTimer::m_FrameCounter & (WORLD_NUM_MANAGE_BATCHES - 1);

    vecCentre = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

    PoolSize = pObjPool.GetSize();
    for (CurrSlot = PoolSize * Batch / WORLD_NUM_MANAGE_BATCHES; CurrSlot < PoolSize * (Batch + 1) / WORLD_NUM_MANAGE_BATCHES; CurrSlot++)
    {
        pObj = pObjPool.GetSlot(CurrSlot);
        if (pObj)
            ManageObject(pObj, vecCentre);
    }

    PoolSize = pDummyPool.GetSize();
    for (CurrSlot = PoolSize * Batch / WORLD_NUM_MANAGE_BATCHES; CurrSlot < PoolSize * (Batch + 1) / WORLD_NUM_MANAGE_BATCHES; CurrSlot++)
    {
        pDummy = pDummyPool.GetSlot(CurrSlot);
        if (pDummy)
            ManageDummy(pDummy, vecCentre);
    }
}

void CWorld::RemovePed(CPed* pPed)
{
    CWorld::Remove(pPed);
    delete pPed;
}

void CWorld::RemoveThisPed(CPed* pPed)
{
    if (pPed)
    {
        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle)
            {
                if (pPed->m_pMyVehicle->pDriver == pPed)
                {
                    pPed->m_pMyVehicle->RemoveDriver(false);
                    pPed->m_pMyVehicle->SetStatus(STATUS_ABANDONED);
                    if (pPed->m_pMyVehicle->m_eDoorLockState == CARLOCK_LOCKED_INITIALLY)
                        pPed->m_pMyVehicle->m_eDoorLockState = CARLOCK_UNLOCKED;
                    if (pPed->GetPedType() == PEDTYPE_COP && pPed->m_pMyVehicle->IsLawEnforcementVehicle())
                        pPed->m_pMyVehicle->ChangeLawEnforcerState(FALSE);
                }
                else
                {
                    pPed->m_pMyVehicle->RemovePassenger(pPed);
                }
            }
        }

        CWorld::RemoveReferencesToDeletedObject(pPed);

        delete pPed;
    }
}

void CWorld::FindObjectsIntersectingCube(const CVector& CoorsMin, const CVector& CoorsMax, int16* pNum, int16 MaxNum, CEntity** ppResults, bool bCheckBuildings,
                                         bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft = SECTOR_FROM_COORD(CoorsMin.x);
    int32 nBottom = SECTOR_FROM_COORD(CoorsMin.y);
    int32 nRight = SECTOR_FROM_COORD(CoorsMax.x);
    int32 nTop = SECTOR_FROM_COORD(CoorsMax.y);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector& sector = GetSector(x, y);
            CRepeatSector& rsector = GetRepeatSector(x, y);

            if (bCheckBuildings)
                FindObjectsIntersectingCubeSectorList(sector.GetOverlapBuildingPtrList(), CoorsMin, CoorsMax, pNum, MaxNum, ppResults);
            if (bCheckVehicles)
                FindObjectsIntersectingCubeSectorList(rsector.GetOverlapVehiclePtrList(), CoorsMin, CoorsMax, pNum, MaxNum, ppResults);
            if (bCheckPeds)
                FindObjectsIntersectingCubeSectorList(rsector.GetOverlapPedPtrList(), CoorsMin, CoorsMax, pNum, MaxNum, ppResults);
            if (bCheckObjects)
                FindObjectsIntersectingCubeSectorList(rsector.GetOverlapObjectPtrList(), CoorsMin, CoorsMax, pNum, MaxNum, ppResults);
            if (bCheckDummies)
                FindObjectsIntersectingCubeSectorList(sector.GetOverlapDummyPtrList(), CoorsMin, CoorsMax, pNum, MaxNum, ppResults);
        }
    }
}

void CWorld::FindObjectsIntersectingAngledCollisionBox(const CBox& Box, const CMatrix& RotationOfBoxMatrix, const CVector& BoxCentre, float MinX, float MinY, float MaxX,
                                                       float MaxY, int16* pNum, int16 MaxNum, CEntity** ppResults, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                                       bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft, nBottom, nRight, nTop;
    int32 x, y;

    nLeft = SECTOR_FROM_COORD(MinX);
    nBottom = SECTOR_FROM_COORD(MinY);
    nRight = SECTOR_FROM_COORD(MaxX);
    nTop = SECTOR_FROM_COORD(MaxY);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (y = nBottom; y <= nTop; y++)
    {
        for (x = nLeft; x <= nRight; x++)
        {
            CSector& sector = GetSector(x, y);
            CRepeatSector& rsector = GetRepeatSector(x, y);

            if (bCheckBuildings)
                FindObjectsIntersectingAngledCollisionBoxSectorList(sector.GetOverlapBuildingPtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
            if (bCheckVehicles)
                FindObjectsIntersectingAngledCollisionBoxSectorList(rsector.GetOverlapVehiclePtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
            if (bCheckPeds)
                FindObjectsIntersectingAngledCollisionBoxSectorList(rsector.GetOverlapPedPtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
            if (bCheckObjects)
                FindObjectsIntersectingAngledCollisionBoxSectorList(rsector.GetOverlapObjectPtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
            if (bCheckDummies)
                FindObjectsIntersectingAngledCollisionBoxSectorList(sector.GetOverlapDummyPtrList(), Box, RotationOfBoxMatrix, BoxCentre, pNum, MaxNum, ppResults);
        }
    }
}

void CWorld::FindMissionEntitiesIntersectingCube(const CVector& CoorsMin, const CVector& CoorsMax, int16* pNum, int16 MaxNum, CEntity** ppResults, bool bCheckVehicles,
                                                 bool bCheckPeds, bool bCheckObjects)
{
    int32 nLeft = SECTOR_FROM_COORD(CoorsMin.x);
    int32 nBottom = SECTOR_FROM_COORD(CoorsMin.y);
    int32 nRight = SECTOR_FROM_COORD(CoorsMax.x);
    int32 nTop = SECTOR_FROM_COORD(CoorsMax.y);

    AdvanceCurrentScanCode();

    *pNum = 0;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CRepeatSector& rsector = GetRepeatSector(x, y);

            if (bCheckVehicles)
            {
                FindMissionEntitiesIntersectingCubeSectorList(rsector.GetOverlapVehiclePtrList(), CoorsMin, CoorsMax, pNum, MaxNum, ppResults, true, false, false);
            }
            if (bCheckPeds)
            {
                FindMissionEntitiesIntersectingCubeSectorList(rsector.GetOverlapPedPtrList(), CoorsMin, CoorsMax, pNum, MaxNum, ppResults, false, true, false);
            }
            if (bCheckObjects)
            {
                FindMissionEntitiesIntersectingCubeSectorList(rsector.GetOverlapObjectPtrList(), CoorsMin, CoorsMax, pNum, MaxNum, ppResults, false, false, true);
            }
        }
    }
}

CEntity* CWorld::FindNearestObjectOfType(int32 ModelIndex, const CVector& Coors, float Range, bool Dist2D, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                         bool bCheckObjects, bool bCheckDummies)
{
    int32 nLeft = SECTOR_FROM_COORD(Coors.x - Range);
    int32 nBottom = SECTOR_FROM_COORD(Coors.y - Range);
    int32 nRight = SECTOR_FROM_COORD(Coors.x + Range);
    int32 nTop = SECTOR_FROM_COORD(Coors.y + Range);

    AdvanceCurrentScanCode();

    CEntity* pResult = NULL;
    float NearestDist = Range;

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector& sector = GetSector(x, y);
            CRepeatSector& rsector = GetRepeatSector(x, y);

            if (bCheckBuildings)
            {
                FindNearestObjectOfTypeSectorList(ModelIndex, sector.GetOverlapBuildingPtrList(), Coors, NearestDist, Dist2D, &pResult, &NearestDist);
            }
            if (bCheckVehicles)
            {
                FindNearestObjectOfTypeSectorList(ModelIndex, rsector.GetOverlapVehiclePtrList(), Coors, Range, Dist2D, &pResult, &NearestDist);
            }
            if (bCheckPeds)
            {
                FindNearestObjectOfTypeSectorList(ModelIndex, rsector.GetOverlapPedPtrList(), Coors, Range, Dist2D, &pResult, &NearestDist);
            }
            if (bCheckObjects)
            {
                FindNearestObjectOfTypeSectorList(ModelIndex, rsector.GetOverlapObjectPtrList(), Coors, Range, Dist2D, &pResult, &NearestDist);
            }
            if (bCheckDummies)
            {
                FindNearestObjectOfTypeSectorList(ModelIndex, sector.GetOverlapDummyPtrList(), Coors, Range, Dist2D, &pResult, &NearestDist);
            }
        }
    }

    return pResult;
}
