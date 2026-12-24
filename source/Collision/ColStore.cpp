#include "ColStore.h"

#include "../Core/General.h"
#include "../Core/Maths/Vector2D.h"
#include "../Core/Templates/QuadTree.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Scripts/Script.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Camera/Camera.h"
#include "../World/Entity/Entity.h"
#include "../World/Game.h"
#include "../World/Pools.h"
#include "../World/Streaming/Streaming.h"
#include "../World/World.h"
#include "ColLoader.h"
#include "ColModel.h"

#include <tracy/Tracy.hpp>

#include <new>
#include <string.h>

bool CColStore::m_onlyBB;
int32 CColStore::ms_nNumSlots;
CPool<ColDef, ColDef>* CColStore::ms_pColPool;
CQuadTreeNode* CColStore::ms_pQuadTree;

static CVector gCollisionPosn;
static bool gCheckCollisionPosn;
static int32 entityAreaCode;

void CColStore::Initialise()
{
    CRect worldBB(-WORLD_HALF_SIZE, -WORLD_HALF_SIZE, WORLD_HALF_SIZE, WORLD_HALF_SIZE);

    gCheckCollisionPosn = false;
    if (ms_pColPool == NULL)
    {
        ms_pColPool = new CPool<ColDef, ColDef>(NUM_COL_SLOTS, "CollisionFiles");
        ms_nNumSlots = 0;
    }

    AddColSlot("generic");

    ms_pQuadTree = new CQuadTreeNode(worldBB, COLSTORE_QUADTREE_DEPTH);
}

void CColStore::Shutdown()
{
    for (int32 i = 0; i < GetSize(); i++)
    {
        if (IsValidSlot(i))
            RemoveColSlot(i);
    }

    delete ms_pColPool;
    ms_pColPool = NULL;

    delete ms_pQuadTree;
    ms_pQuadTree = NULL;
}

int32 CColStore::AddColSlot(const char* pName)
{
    ColDef* pColDef = ms_pColPool->New();

    pColDef->loaded = false;
    pColDef->required = false;
    pColDef->inMemoryAlways = false;
    pColDef->interior = false;
    pColDef->bb.Init();
    pColDef->firstModel = 32767;
    pColDef->lastModel = -32768;
    pColDef->refCount = 0;

    strncpy(pColDef->name, pName, sizeof(pColDef->name) - 1);
    pColDef->name[sizeof(pColDef->name) - 1] = '\0';

    if (!StrICmp(pName, "procobj") || !StrICmp(pName, "proc_int") || !StrICmp(pName, "proc_int2"))
        pColDef->inMemoryAlways = true;

    if (!StrNICmp(pName, "int_la", 6) || !StrNICmp(pName, "int_sf", 6) || !StrNICmp(pName, "int_veg", 7) || !StrNICmp(pName, "int_cont", 8) || !StrNICmp(pName, "gen_int1", 8) ||
        !StrNICmp(pName, "gen_int2", 8) || !StrNICmp(pName, "gen_int3", 8) || !StrNICmp(pName, "gen_int4", 8) || !StrNICmp(pName, "gen_int5", 8) ||
        !StrNICmp(pName, "gen_intb", 8) || !StrNICmp(pName, "savehous", 8) || !StrICmp(pName, "props") || !StrICmp(pName, "props2") || !StrNICmp(pName, "levelmap", 8) ||
        !StrNICmp(pName, "stadint", 7))
        pColDef->interior = true;

    int32 index = ms_pColPool->GetJustIndex(pColDef);
    ms_nNumSlots = MAX(ms_nNumSlots, index + 1);
    return index;
}

void CColStore::RemoveColSlot(int32 index)
{
    ColDef* pColDef = ms_pColPool->GetSlot(index);

    if (pColDef->loaded)
        RemoveCol(index);

    ms_pQuadTree->DeleteItem(ms_pColPool->GetSlot(index));
    ms_pColPool->Delete(ms_pColPool->GetSlot(index));
}

int32 CColStore::FindColSlot(const char* pName)
{
    for (int32 i = 0; i < GetSize(); i++)
    {
        ColDef* pColDef = ms_pColPool->GetSlot(i);
        if (pColDef && !StrICmp(pName, pColDef->name))
            return i;
    }

    return -1;
}

void CColStore::LoadCol(int32 index, const char* pFilename)
{
    ColDef* pColDef = ms_pColPool->GetSlot(index);

    CColLoader::LoadFile(pFilename, index);
    pColDef->loaded = true;
}

bool CColStore::LoadCol(int32 index, uint8* pBuffer, int32 size)
{
    ColDef* pColDef = ms_pColPool->GetSlot(index);

    if (pColDef->firstModel > pColDef->lastModel)
        CColLoader::LoadFileFirstTime(pBuffer, size, index);
    else
        CColLoader::LoadFile(pBuffer, size, index);

    CEntity::InvalidateAllBounds();
    pColDef->loaded = true;
    return true;
}

void CColStore::RemoveCol(int32 index)
{
    ColDef* pColDef = ms_pColPool->GetSlot(index);

    pColDef->loaded = false;
    CEntity::InvalidateAllBounds();

    for (int32 i = pColDef->firstModel; i <= pColDef->lastModel; i++)
    {
        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(i);
        if (pModelInfo)
        {
            if (pModelInfo->HasColModel() && pModelInfo->DoesItOwnTheColModel())
            {
                CColModel& pColModel = pModelInfo->GetColModel();
                if (pColModel.GetLevel() == index)
                    pColModel.RemoveCollisionVolumes();
            }
        }
    }
}

void CColStore::AddRef(int32 index)
{
    ColDef* pColDef = ms_pColPool->GetSlot(index);

    pColDef->refCount++;
}

void CColStore::RemoveRef(int32 index)
{
    ColDef* pColDef = ms_pColPool->GetSlot(index);

    pColDef->refCount--;
}

CRect& CColStore::GetBoundingBox(int32 index)
{
    ColDef* pColDef = ms_pColPool->GetSlot(index);
    return pColDef->bb;
}

void CColStore::IncludeModelIndex(int32 index, int32 modelIndex)
{
    ColDef* pColDef = ms_pColPool->GetSlot(index);

    if (modelIndex < pColDef->firstModel)
        pColDef->firstModel = modelIndex;
    if (modelIndex > pColDef->lastModel)
        pColDef->lastModel = modelIndex;
}

void CColStore::AddCollisionNeededAtPosn(const CVector& posn)
{
    gCheckCollisionPosn = true;
    gCollisionPosn = posn;
}

void SetIfCollisionIsRequired(const CVector2D& posn, void* data)
{
    ColDef* pColDef = (ColDef*)data;

    if ((entityAreaCode != 0 || !pColDef->interior) && pColDef->bb.IsInside(posn))
        pColDef->required = true;
}

void SetIfCollisionIsRequiredReducedBB(const CVector2D& posn, void* data)
{
    ColDef* pColDef = (ColDef*)data;

    if (pColDef->bb.DoesIntersect(posn, COLDEF_OTHER_AREA_INSET) &&
        ((entityAreaCode != AREA_MAIN_MAP && pColDef->interior) || (entityAreaCode == AREA_MAIN_MAP && !pColDef->interior)))
        pColDef->required = true;
}

void CColStore::SetCollisionRequired(const CVector& posn, int32 areaCode)
{
    if (areaCode == -1)
    {
        CPlayerPed* pPlayer = FindPlayerPed();
        if (pPlayer)
            entityAreaCode = pPlayer->GetAreaCode();
        else
            entityAreaCode = CGame::currArea;
    }
    else
        entityAreaCode = areaCode;

    if (entityAreaCode == CGame::currArea)
        ms_pQuadTree->ForAllMatching(CVector2D(posn), SetIfCollisionIsRequired);
    else
        ms_pQuadTree->ForAllMatching(CVector2D(posn), SetIfCollisionIsRequiredReducedBB);
}

void CColStore::LoadCollision(CVector posn, bool bLoadScene)
{
    ZoneScopedN("CColStore::LoadCollision");
    if (CStreaming::IsStreamingDisabled())
        return;

    CEntity* pPlayer = FindPlayerPed();
    if (pPlayer && !bLoadScene)
    {
        CVehicle* pVehicle = FindPlayerVehicle();
        if (pVehicle)
        {
            CVector vel = pVehicle->GetMoveSpeed();
            posn.x += vel.x * COLSTORE_VEHICLE_LOOKAHEAD;
            posn.y += vel.y * COLSTORE_VEHICLE_LOOKAHEAD;
        }
    }

    SetCollisionRequired(posn, -1);

    if (gCheckCollisionPosn)
        SetCollisionRequired(gCollisionPosn, CGame::currArea);

    // the script's cars and peds keep their surroundings loaded
    cleanup_entity_struct* pMissionEntities = CTheScripts::MissionCleanUp.GetMissionEntities();
    for (int32 j = 0; j < NUM_MISSION_CLEANUP_ENTITIES; j++)
    {
        cleanup_entity_struct* pMissionEntity = &pMissionEntities[j];
        CPhysical* pEntity = NULL;
        if (pMissionEntity->Type == CLEANUP_CAR)
        {
            pEntity = CPools::GetVehiclePool().GetAt(pMissionEntity->Id);
            if (pEntity && (pEntity->GetStatus() == STATUS_WRECKED))
                continue;
        }
        else if (pMissionEntity->Type == CLEANUP_CHAR)
        {
            CPed* pPed = CPools::GetPedPool().GetAt(pMissionEntity->Id);
            if (pPed && (pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DEAD))
                continue;
            pEntity = pPed;
        }
        else
            continue;

        if (pEntity && !pEntity->m_nPhysicalFlags.bCoorsFrozenByScript && !pEntity->m_nPhysicalFlags.bDontLoadCollision)
        {
            entityAreaCode = pEntity->GetAreaCode();
            ms_pQuadTree->ForAllMatching(CVector2D(pEntity->GetPosition()), SetIfCollisionIsRequiredReducedBB);
        }
    }

    for (int32 i = 1; i < ms_nNumSlots; i++)
    {
        if (IsValidSlot(i))
        {
            ColDef* pColDef = ms_pColPool->GetSlot(i);
            if (pColDef->required || pColDef->inMemoryAlways || pColDef->refCount > 0)
            {
                if (!pColDef->loaded)
                    CStreaming::RequestCollisionModels(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                pColDef->required = false;
            }
            else if (pColDef->loaded)
            {
                CStreaming::RemoveCollisionModels(i);
            }
        }
    }

    if (!bLoadScene)
        gCheckCollisionPosn = false;
}

void CColStore::EnsureCollisionIsInMemory(const CVector& posn)
{
    ZoneScopedN("CColStore::EnsureCollisionIsInMemory");
    if (CStreaming::IsStreamingDisabled())
        return;

    int32 entityAreaCode;
    CEntity* pPlayer = FindPlayerPed();
    if (pPlayer)
        entityAreaCode = FindPlayerPed()->GetAreaCode();
    else
        entityAreaCode = CGame::currArea;
    if (entityAreaCode != CGame::currArea)
        return;

    SetCollisionRequired(posn, -1);

    for (int32 i = 1; i < ms_nNumSlots; i++)
    {
        ColDef* pColDef = ms_pColPool->GetSlot(i);

        if (pColDef && pColDef->required)
        {
            if (pColDef->bb.DoesIntersect(CVector2D(posn), COLDEF_LOAD_INSET) && !CStreaming::HasModelLoaded(i + RESOURCE_ID_COL))
            {
                CStreaming::RequestCollisionModels(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                if (TheCamera.GetScreenFadeStatus() == 0)
                    FrontEndMenuManager.MessageScreen((char*)"LOADCOL", false, false);
                CTimer::Suspend();
                CStreaming::LoadAllRequestedModels(true);
                CTimer::Resume();
            }
            pColDef->required = false;
        }
    }
}

void CColStore::RequestCollision(const CVector& posn, int32 areaCode)
{
    SetCollisionRequired(posn, areaCode);

    for (int32 i = 1; i < ms_nNumSlots; i++)
    {
        ColDef* pColDef = ms_pColPool->GetSlot(i);

        if (pColDef && pColDef->required)
        {
            if (pColDef->bb.DoesIntersect(CVector2D(posn), COLDEF_LOAD_INSET))
                CStreaming::RequestCollisionModels(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
            pColDef->required = false;
        }
    }
}

bool CColStore::HasCollisionLoaded(const CVector& posn, int32 areaCode)
{
    SetCollisionRequired(posn, areaCode);

    for (int32 i = 1; i < ms_nNumSlots; i++)
    {
        ColDef* pColDef = ms_pColPool->GetSlot(i);

        if (pColDef && pColDef->required)
        {
            pColDef->required = false;
            if (pColDef->bb.DoesIntersect(CVector2D(posn), COLDEF_LOAD_INSET) && !pColDef->loaded)
            {
                while (i < ms_nNumSlots)
                {
                    pColDef = ms_pColPool->GetSlot(i++);
                    if (pColDef)
                        pColDef->required = false;
                }
                return false;
            }
        }
    }

    return true;
}

void CColStore::RemoveAllCollision()
{
    for (int32 i = 1; i < ms_nNumSlots; i++)
    {
        if (IsValidSlot(i))
        {
            if (!(CStreaming::GetCollisionFlags(i) & (STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED)))
                CStreaming::RemoveCollisionModels(i);
        }
    }
}

void CColStore::LoadAllBoundingBoxes()
{
    LoadAllCollision();
}

void CColStore::LoadAllCollision()
{
    for (int32 i = 1; i < ms_nNumSlots; i++)
    {
        if (IsValidSlot(i))
        {
            CStreaming::RequestCollisionModels(i, 0);
            CStreaming::LoadAllRequestedModels(false);
            CStreaming::RemoveCollisionModels(i);
        }
    }
}

void CColStore::BoundingBoxesPostProcess()
{
    for (int32 i = 1; i < ms_nNumSlots; i++)
    {
        if (IsValidSlot(i))
        {
            ColDef* pColDef = ms_pColPool->GetSlot(i);
            pColDef->bb.Grow(COLDEF_BOX_GROWTH, COLDEF_BOX_GROWTH);
            ms_pQuadTree->AddItem(pColDef, pColDef->bb);
        }
    }
}

void CColStore::GetNumLoaded(int32* pNumSlots, int32* pNumLoaded)
{
    *pNumSlots = 0;
    *pNumLoaded = 0;
    for (int32 i = 0; i < ms_nNumSlots; i++)
    {
        ColDef* pDef = ms_pColPool->GetSlot(i);
        if (!pDef)
            continue;
        (*pNumSlots)++;
        if (pDef->loaded)
            (*pNumLoaded)++;
    }
}
