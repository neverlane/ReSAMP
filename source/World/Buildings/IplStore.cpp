#include "IplStore.h"

#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Vector2D.h"
#include "../../Core/Templates/QuadTree.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Peds/Ped.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Scripts/Script.h"
#include "../../Vehicles/Heli.h"
#include "../../Vehicles/Vehicle.h"
#include "../Camera/Camera.h"
#include "../Entity/Entity.h"
#include "../Game.h"
#include "../Objects/Dummy.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Pools.h"
#include "../Streaming/FileLoader.h"
#include "../Streaming/Streaming.h"
#include "../World.h"
#include "Building.h"
#include "RemovedBuildings.h"

#include <new>
// the original defined dinput.h's GUIDs here; the input is sdl's, so they're gone
#include "../../FrontEnd/Frontend.h"

#include <tracy/Tracy.hpp>

#include <string.h>

// a binary IPL's header has 32-bit offsets where CIPLFileBinaryHeader has pointers, so it's read field by field
static void ReadBinaryIplHeader(CIPLFileBinaryHeader* pTo, const uint8* pFile)
{
    void** ppOffsets = &pTo->pMultiBuildings;
    uint32 Offset;
    int32 i;

    memcpy(pTo, pFile, 12 * sizeof(int16));
    pFile += 12 * sizeof(int16);
    memcpy(&Offset, pFile, sizeof(Offset));
    pTo->pObjectInstances = (CFileObjectInstance*)(uintptr_t)Offset;
    for (i = 0; i < 7; i++)
    {
        memcpy(&Offset, pFile + (1 + i) * sizeof(Offset), sizeof(Offset));
        ppOffsets[i] = (void*)(uintptr_t)Offset;
    }
    memcpy(&Offset, pFile + 8 * sizeof(Offset), sizeof(Offset));
    pTo->pCarGenerators = (void*)(uintptr_t)Offset;
    for (i = 0; i < 3; i++)
    {
        memcpy(&Offset, pFile + (9 + i) * sizeof(Offset), sizeof(Offset));
        (&pTo->pStuntJumps)[i] = (void*)(uintptr_t)Offset;
    }
}

CPool<IplDef, IplDef>* CIplStore::ms_pPool;
bool CIplStore::m_onlyBB = false;
CQuadTreeNode* CIplStore::ms_pQuadTree;

static CVector gIplPosn;
static bool gCheckIplPosn;
static CEntity** ppEntityIndexArray[40];
static int32 numEntityIndexArrays;
static CEntity** ppEntityArrayToUpdate;
static int32 entityAreaCode;

void CIplStore::Initialise()
{
    CRect worldBB(-WORLD_HALF_SIZE, -WORLD_HALF_SIZE, WORLD_HALF_SIZE, WORLD_HALF_SIZE);

    gCheckIplPosn = false;
    if (ms_pPool == NULL)
        ms_pPool = new CPool<IplDef, IplDef>(MAX_IPLDEFS, "IPL Files");

    AddIplSlot("generic");

    ms_pQuadTree = new CQuadTreeNode(worldBB, 3);

    numEntityIndexArrays = 0;
    ppEntityArrayToUpdate = NULL;
}

void CIplStore::Shutdown()
{
    RemoveAllIpls();

    for (int32 i = 0; i < GetSize(); i++)
    {
        if (ms_pPool->GetSlot(i))
            RemoveIplSlot(i);
    }

    delete ms_pPool;
    ms_pPool = NULL;

    for (int32 i = 0; i < numEntityIndexArrays; i++)
        delete[] ppEntityIndexArray[i];

    numEntityIndexArrays = 0;

    delete ms_pQuadTree;
    ms_pQuadTree = NULL;
}

int32 CIplStore::AddIplSlot(const char* pName)
{
    IplDef* pIplDef = ms_pPool->New();

    pIplDef->loaded = false;
    pIplDef->required = false;
    pIplDef->bb.Init();
    pIplDef->firstBuilding = 32767;
    pIplDef->lastBuilding = -32768;
    pIplDef->firstDummy = 32767;
    pIplDef->lastDummy = -32768;
    pIplDef->staticIplIndex = -1;
    pIplDef->interior = false;
    pIplDef->largeIpl = false;
    StrCopy(pIplDef->name, pName);
    pIplDef->ignoreWhenDeleted = false;
    pIplDef->ignore = true;

    return ms_pPool->GetJustIndex(pIplDef);
}

void CIplStore::RemoveIplSlot(int32 index)
{
    IplDef* pIplDef = ms_pPool->GetSlot(index);

    if (pIplDef->loaded)
        RemoveIpl(index);

    ms_pQuadTree->DeleteItem(ms_pPool->GetSlot(index));
    ms_pPool->Delete(ms_pPool->GetSlot(index));
}

int32 CIplStore::FindIplSlot(const char* pName)
{
    IplDef* pIplDef;
    for (int32 i = 0; i < ms_pPool->GetSize(); i++)
    {
        pIplDef = ms_pPool->GetSlot(i);
        if (pIplDef && !StrICmp(pName, pIplDef->name))
            return i;
    }

    return -1;
}

bool CIplStore::LoadIpl(int32 index, uint8* pData, int32 size)
{
    IplDef* pIplDef = ms_pPool->GetSlot(index);

    if (pIplDef->bb.IsInvalid())
    {
        bool rt = LoadIplBoundingBox(index, pData, size);

        if (rt)
        {
            if (pIplDef->largeIpl)
                pIplDef->bb.Grow(350.0f, 350.0f);
            else
                pIplDef->bb.Grow(200.0f, 200.0f);

            ms_pQuadTree->AddItem(pIplDef, pIplDef->bb);
        }

        pIplDef->loaded = true;

        return rt;
    }

    enum IPLLoadingStatus
    {
        LOADING_NOTHING,
        LOADING_INSTANCES,
    };

    char* pLine;
    IPLLoadingStatus status = LOADING_NOTHING;
    CEntity** pEntityArray = NULL;
    CEntity* pEntity;

    if (pIplDef->staticIplIndex != -1)
        pEntityArray = GetIplEntityIndexArray(pIplDef->staticIplIndex);

    if (strncmp((char*)pData, "bnry", 4) == 0)
    {
        CIPLFileBinaryHeader Header;
        ReadBinaryIplHeader(&Header, pData + 4);
        CIPLFileBinaryHeader* p_Header = &Header;

        if (p_Header->iNumObjectInstance > 0)
        {
            p_Header->pObjectInstances = (CFileObjectInstance*)(pData + (uintptr_t)p_Header->pObjectInstances);

            for (uint32 i = 0; i < (uint32)p_Header->iNumObjectInstance; i++)
            {
                pEntity = CFileLoader::LoadObjectInstance(&p_Header->pObjectInstances[i], NULL);
                if (!pEntity)
                    continue;
                pEntity->SetIplIndex(index);

                if (pEntity->GetLodIndex() != -1 && pEntityArray != NULL)
                {
                    CEntity* pLod = pEntityArray[pEntity->GetLodIndex()];
                    if (pLod)
                    {
                        pEntity->SetLod(pLod);
                        pLod->AddLodChild();
                    }
                    else
                        pEntity->SetLod(NULL);
                }
                else
                {
                    pEntity->SetLod(NULL);
                }

                // RemoveBuildingForPlayer keeps a covered entity out of the world
                if (CanAddIplEntity(pEntity))
                    pEntity->Add();
                IncludeEntity(index, pEntity);
            }
        }
    }
    else
    {
        while ((pLine = CFileMgr::LoadLine(&pData, size)) != NULL)
        {
            if (LINE_IS_EMPTY_OR_COMMENT(pLine))
                continue;

            if (status == LOADING_NOTHING)
            {
                if (pLine[0] == 'i' && pLine[1] == 'n' && pLine[2] == 's' && pLine[3] == 't')
                    status = LOADING_INSTANCES;
            }
            else
            {
                if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
                {
                    status = LOADING_NOTHING;
                }
                else
                {
                    switch (status)
                    {
                        case LOADING_INSTANCES:
                            pEntity = CFileLoader::LoadObjectInstance(pLine);
                            if (!pEntity)
                                break;
                            pEntity->SetIplIndex(index);

                            if (pEntity->GetLodIndex() != -1 && pEntityArray != NULL)
                            {
                                CEntity* pLod = pEntityArray[pEntity->GetLodIndex()];
                                if (pLod)
                                {
                                    pEntity->SetLod(pLod);
                                    pLod->AddLodChild();
                                }
                                else
                                    pEntity->SetLod(NULL);
                            }
                            else
                            {
                                pEntity->SetLod(NULL);
                            }

                            // RemoveBuildingForPlayer keeps a covered entity out of the world
                            if (CanAddIplEntity(pEntity))
                                pEntity->Add();
                            IncludeEntity(index, pEntity);
                            break;
                    }
                }
            }
        }
    }

    pIplDef->loaded = true;

    return true;
}

// rect is unused
bool CIplStore::LoadIplBoundingBox(int32 index, uint8* pData, int32 size)
{
    IplDef* pIplDef = ms_pPool->GetSlot(index);
    CRect rect;
    CEntity* pEntity;

    enum IPLLoadingStatus
    {
        LOADING_NOTHING,
        LOADING_INSTANCES,
    };

    char* pLine;
    CEntity** pEntityArray = NULL;
    IPLLoadingStatus status = LOADING_NOTHING;
    CBaseModelInfo* pModelInfo;

    if (pIplDef->staticIplIndex != -1)
        pEntityArray = GetIplEntityIndexArray(pIplDef->staticIplIndex);

    if (strncmp((char*)pData, "bnry", 4) == 0)
    {
        CIPLFileBinaryHeader Header;
        ReadBinaryIplHeader(&Header, pData + 4);
        CIPLFileBinaryHeader* p_Header = &Header;

        if (p_Header->iNumObjectInstance > 0)
        {
            p_Header->pObjectInstances = (CFileObjectInstance*)(pData + (uintptr_t)p_Header->pObjectInstances);

            for (uint32 i = 0; i < (uint32)p_Header->iNumObjectInstance; i++)
            {
                pEntity = CFileLoader::LoadObjectInstance(&p_Header->pObjectInstances[i], NULL);
                if (!pEntity)
                    continue;
                pEntity->SetIplIndex(index);

                if (pEntity->GetLodIndex() != -1 && pEntityArray != NULL)
                {
                    CEntity* pLod = pEntityArray[pEntity->GetLodIndex()];
                    if (pLod)
                    {
                        pEntity->SetLod(pLod);
                        pLod->AddLodChild();
                    }
                    else
                        pEntity->SetLod(NULL);

                    if (pLod && ppEntityArrayToUpdate)
                    {
                        *ppEntityArrayToUpdate = pEntity;
                        ppEntityArrayToUpdate++;
                    }
                }
                else
                {
                    pEntity->SetLod(NULL);
                }

                pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                if (pModelInfo->GetLodDistanceUnscaled() > 150.0f)
                    pIplDef->largeIpl = true;

                // RemoveBuildingForPlayer keeps a covered entity out of the world
                if (CanAddIplEntity(pEntity))
                    pEntity->Add();
                IncludeEntity(index, pEntity);

                pIplDef->bb += pEntity->GetBoundRect();
            }
        }
    }
    else
    {
        while ((pLine = CFileMgr::LoadLine(&pData, size)) != NULL)
        {
            if (LINE_IS_EMPTY_OR_COMMENT(pLine))
                continue;

            if (status == LOADING_NOTHING)
            {
                if (pLine[0] == 'i' && pLine[1] == 'n' && pLine[2] == 's' && pLine[3] == 't')
                    status = LOADING_INSTANCES;
            }
            else
            {
                if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
                {
                    status = LOADING_NOTHING;
                }
                else
                {
                    switch (status)
                    {
                        case LOADING_INSTANCES:
                            pEntity = CFileLoader::LoadObjectInstance(pLine);
                            if (!pEntity)
                                break;
                            pEntity->SetIplIndex(index);

                            if (pEntity->GetLodIndex() != -1 && pEntityArray != NULL)
                            {
                                CEntity* pLod = pEntityArray[pEntity->GetLodIndex()];
                                if (pLod)
                                {
                                    pEntity->SetLod(pLod);
                                    pLod->AddLodChild();
                                }
                                else
                                    pEntity->SetLod(NULL);

                                if (pLod && ppEntityArrayToUpdate)
                                {
                                    *ppEntityArrayToUpdate = pEntity;
                                    ppEntityArrayToUpdate++;
                                }
                            }
                            else
                            {
                                pEntity->SetLod(NULL);
                            }

                            pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                            if (pModelInfo->GetLodDistanceUnscaled() > 150.0f)
                                pIplDef->largeIpl = true;

                            // RemoveBuildingForPlayer keeps a covered entity out of the world
                            if (CanAddIplEntity(pEntity))
                                pEntity->Add();
                            IncludeEntity(index, pEntity);

                            pIplDef->bb += pEntity->GetBoundRect();
                            break;
                    }
                }
            }
        }
    }

    return true;
}

void CIplStore::RemoveIpl(int32 index)
{
    IplDef* pIplDef = ms_pPool->GetSlot(index);
    CBuildingPool& buildingPool = CPools::GetBuildingPool();
    CDummyPool& dummyPool = CPools::GetDummyPool();
    CObjectPool& objectPool = CPools::GetObjectPool();
    CEntity* pEntity;
    int32 i;

    pIplDef->loaded = false;

    for (i = pIplDef->firstBuilding; i <= pIplDef->lastBuilding; i++)
    {
        pEntity = buildingPool.GetSlot(i);
        if (pEntity && pEntity->GetIplIndex() == index)
        {
            CWorld::Remove(pEntity);
            ForgetRemovedBuilding(pEntity);
            delete pEntity;
        }
    }

    for (i = 0; i < objectPool.GetSize(); i++)
    {
        pEntity = objectPool.GetSlot(i);
        if (pEntity && pEntity->GetIplIndex() == index)
        {
            CObject* pObject = (CObject*)pEntity;
            if (pObject->GetRelatedDummy() && !IsRemovedBuilding(pObject->GetRelatedDummy()))
                CWorld::Add(pObject->GetRelatedDummy());
            CWorld::Remove(pObject);
            delete pObject;
        }
    }

    for (i = pIplDef->firstDummy; i <= pIplDef->lastDummy; i++)
    {
        pEntity = dummyPool.GetSlot(i);
        if (pEntity && pEntity->GetIplIndex() == index)
        {
            CWorld::Remove(pEntity);
            ForgetRemovedBuilding(pEntity);
            delete pEntity;
        }
    }
}

CRect& CIplStore::GetBoundingBox(int32 index)
{
    IplDef* pIplDef = ms_pPool->GetSlot(index);
    return pIplDef->bb;
}

void CIplStore::IncludeEntity(int32 index, CEntity* pEntity)
{
    IplDef* pIplDef = ms_pPool->GetSlot(index);

    if (pEntity->GetIsTypeBuilding())
    {
        int32 index = CPools::GetBuildingPool().GetJustIndex((CBuilding*)pEntity);
        if (index < pIplDef->firstBuilding)
            pIplDef->firstBuilding = index;
        if (index > pIplDef->lastBuilding)
            pIplDef->lastBuilding = index;
    }
    else if (pEntity->GetIsTypeDummy())
    {
        int32 index = CPools::GetDummyPool().GetJustIndex((CDummy*)pEntity);
        if (index < pIplDef->firstDummy)
            pIplDef->firstDummy = index;
        if (index > pIplDef->lastDummy)
            pIplDef->lastDummy = index;
    }
}

void CIplStore::AddIplsNeededAtPosn(const CVector& posn)
{
    gCheckIplPosn = true;
    gIplPosn = posn;
}

void CIplStore::EnableDynamicStreaming(int32 index, bool bEnable)
{
    IplDef* pIplDef = ms_pPool->GetSlot(index);
    pIplDef->ignore = !bEnable;
}

int32 CIplStore::SetupRelatedIpls(const char* pFilename, int32 index, CEntity** ppLoadedBuildingsArray)
{
    bool bInterior = false;
    const char* pName = strrchr(pFilename, '\\');
    char name[32];

    if (pName == NULL)
        return 0;

    const char* pDot = strchr(pName, '.');
    if (pDot == NULL)
        return 0;

    pName++;
    int32 i = 0;
    // room left for "_stream"
    while (pName != pDot && i < (int32)sizeof(name) - 8)
        name[i++] = *pName++;
    name[i] = '\0';

    if (!StrICmp(name, "gen_int1") || !StrICmp(name, "gen_int2") || !StrICmp(name, "gen_int3") || !StrICmp(name, "gen_int4") || !StrICmp(name, "gen_int5") ||
        !StrICmp(name, "gen_intb") || !StrICmp(name, "savehous") || !StrICmp(name, "stadint") || !StrICmp(name, "int_la") || !StrICmp(name, "int_sf") ||
        !StrICmp(name, "int_veg") || !StrICmp(name, "int_cont") || !StrICmp(name, "levelmap"))
        bInterior = true;

    StrCopy(&name[i], sizeof(name) - i, "_stream");

    ppEntityArrayToUpdate = ppLoadedBuildingsArray;

    for (int32 i = 0; i < ms_pPool->GetSize(); i++)
    {
        IplDef* pIplDef = ms_pPool->GetSlot(i);
        if (pIplDef)
        {
            if (!StrNICmp(name, pIplDef->name, strlen(name)))
            {
                pIplDef->staticIplIndex = index;
                pIplDef->interior = bInterior;
                EnableDynamicStreaming(i, true);
                CStreaming::RequestIpl(i, STRFLAG_FORCE_LOAD);
            }
        }
    }

    CStreaming::LoadAllRequestedModels(false);

    int32 num = (int32)(ppEntityArrayToUpdate - ppLoadedBuildingsArray);
    ppEntityArrayToUpdate = NULL;

    return num;
}

void CIplStore::RemoveRelatedIpls(int32 index)
{
    for (int32 i = 0; i < ms_pPool->GetSize(); i++)
    {
        IplDef* pIplDef = ms_pPool->GetSlot(i);
        if (pIplDef && pIplDef->staticIplIndex == index)
            CStreaming::RemoveIpl(i);
    }
}

void SetIfIplIsRequired(const CVector2D& posn, void* data)
{
    IplDef* pIplDef = (IplDef*)data;

    if (pIplDef->interior)
    {
        if (entityAreaCode != AREA_MAIN_MAP && pIplDef->bb.DoesIntersect(posn, -140.0f))
            pIplDef->required = true;
    }
    else
    {
        if (pIplDef->bb.IsInside(posn))
            pIplDef->required = true;
    }
}

void SetIfInteriorIplIsRequired(const CVector2D& posn, void* data)
{
    IplDef* pIplDef = (IplDef*)data;

    if (pIplDef->interior && pIplDef->bb.DoesIntersect(posn, -140.0f))
        pIplDef->required = true;
}

void SetIfIplIsRequiredReducedBB(const CVector2D& posn, void* data)
{
    IplDef* pIplDef = (IplDef*)data;

    if (pIplDef->bb.DoesIntersect(posn, -160.0f) && ((entityAreaCode != AREA_MAIN_MAP && pIplDef->interior) || (entityAreaCode == AREA_MAIN_MAP && !pIplDef->interior)))
        pIplDef->required = true;
}

void CIplStore::SetIplsRequired(const CVector& posn, int32 areaCode)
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

    if (entityAreaCode != AREA_MAIN_MAP && posn.z >= 900.0f)
        ms_pQuadTree->ForAllMatching(CVector2D(posn), SetIfInteriorIplIsRequired);
    else if (entityAreaCode == CGame::currArea)
        ms_pQuadTree->ForAllMatching(CVector2D(posn), SetIfIplIsRequired);
    else
        ms_pQuadTree->ForAllMatching(CVector2D(posn), SetIfIplIsRequiredReducedBB);
}

void CIplStore::LoadIpls(CVector posn, bool bLoadScene)
{
    ZoneScopedN("CIplStore::LoadIpls");
    if (CStreaming::IsStreamingDisabled())
        return;

    CEntity* pPlayer = FindPlayerPed();
    if (pPlayer && !bLoadScene)
    {
        CVehicle* pVehicle = FindPlayerVehicle();
        if (pVehicle)
        {
            CVector vel = pVehicle->GetMoveSpeed();
            posn.x += CMaths::Min(40.0f, vel.x * 80.0f);
            posn.y += CMaths::Min(40.0f, vel.y * 80.0f);
        }
    }

    SetIplsRequired(posn, -1);

    if (gCheckIplPosn)
        SetIplsRequired(gIplPosn, CGame::currArea);

    // the script's cars and peds keep their surroundings loaded
    cleanup_entity_struct* pMissionEntities = CTheScripts::MissionCleanUp.GetMissionEntities();
    for (int32 j = 0; j < NUM_MISSION_CLEANUP_ENTITIES; j++)
    {
        cleanup_entity_struct* pMissionEntity = &pMissionEntities[j];
        CPhysical* pEntity = NULL;
        if (pMissionEntity->Type == CLEANUP_CAR)
        {
            pEntity = CPools::GetVehiclePool().GetAt(pMissionEntity->Id);
            if (pEntity &&
                (pEntity->m_pAttachToEntity || (pEntity->GetStatus() != STATUS_PHYSICS && pEntity->GetStatus() != STATUS_SIMPLE && pEntity->GetStatus() != STATUS_ABANDONED)))
                continue;
        }
        else if (pMissionEntity->Type == CLEANUP_CHAR)
        {
            CPed* pPed = CPools::GetPedPool().GetAt(pMissionEntity->Id);
            if (pPed && (pPed->m_pAttachToEntity || pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DEAD))
                continue;
            pEntity = pPed;
        }
        else
            continue;

        if (pEntity && !pEntity->m_nPhysicalFlags.bCoorsFrozenByScript && !pEntity->m_nPhysicalFlags.bDontLoadCollision)
        {
            entityAreaCode = pEntity->GetAreaCode();
            ms_pQuadTree->ForAllMatching(CVector2D(pEntity->GetPosition()), SetIfIplIsRequiredReducedBB);
        }
    }

    for (int32 i = 1; i < MAX_IPLDEFS; i++)
    {
        if (IsValidSlot(i))
        {
            IplDef* pIplDef = ms_pPool->GetSlot(i);
            if (!pIplDef->ignore)
            {
                if (pIplDef->required)
                {
                    if (!pIplDef->loaded)
                        CStreaming::RequestIpl(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                    pIplDef->required = false;
                }
                else if (pIplDef->loaded)
                {
                    CStreaming::RemoveIpl(i);
                    if (pIplDef->ignoreWhenDeleted)
                        pIplDef->ignore = true;
                }
            }
        }
    }

    if (!bLoadScene)
        gCheckIplPosn = false;
}

void CIplStore::EnsureIplsAreInMemory(const CVector& posn)
{
    ZoneScopedN("CIplStore::EnsureIplsAreInMemory");
    if (CStreaming::IsStreamingDisabled())
        return;

    int32 areaCode;
    CEntity* pPlayer = FindPlayerPed();
    if (pPlayer)
        areaCode = FindPlayerPed()->GetAreaCode();
    else
        areaCode = CGame::currArea;

    if (areaCode != CGame::currArea)
        return;

    SetIplsRequired(posn, -1);

    for (int32 i = 1; i < MAX_IPLDEFS; i++)
    {
        IplDef* pIplDef = ms_pPool->GetSlot(i);

        if (pIplDef == NULL || pIplDef->ignore)
            continue;

        if (pIplDef->required)
        {
            if (pIplDef->bb.DoesIntersect(CVector2D(posn), -190.0f) && !CStreaming::HasModelLoaded(i + RESOURCE_ID_IPL))
            {
                CStreaming::RequestIpl(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
                if (TheCamera.GetScreenFadeStatus() == CLEAR_SCREEN)
                    FrontEndMenuManager.MessageScreen("LOADCOL", false, false);
                CTimer::Suspend();
                CStreaming::LoadAllRequestedModels(true);
                CTimer::Resume();
            }
            pIplDef->required = false;
        }
    }
}

bool CIplStore::HaveIplsLoaded(const CVector& posn, int32 areaCode)
{
    SetIplsRequired(posn, areaCode);

    for (int32 i = 1; i < MAX_IPLDEFS; i++)
    {
        IplDef* pIplDef = ms_pPool->GetSlot(i);

        if (pIplDef && pIplDef->required)
        {
            if (pIplDef->bb.DoesIntersect(CVector2D(posn), -190.0f) && !pIplDef->loaded && !pIplDef->ignore)
            {
                while (i < MAX_IPLDEFS)
                {
                    pIplDef = ms_pPool->GetSlot(i++);
                    if (pIplDef)
                        pIplDef->required = false;
                }
                return false;
            }
            pIplDef->required = false;
        }
    }

    return true;
}

void CIplStore::RemoveAllIpls()
{
    for (int32 i = 1; i < MAX_IPLDEFS; i++)
    {
        if (IsValidSlot(i))
        {
            if (!(CStreaming::GetIplFlags(i) & (STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED)))
                CStreaming::RemoveIpl(i);
        }
    }
}

void CIplStore::LoadAllRemainingIpls()
{
    for (int32 i = 1; i < MAX_IPLDEFS; i++)
    {
        IplDef* pIplDef = ms_pPool->GetSlot(i);

        if (pIplDef && pIplDef->bb.IsInvalid())
        {
            CStreaming::RequestIpl(i, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
            CStreaming::LoadAllRequestedModels(true);
            CStreaming::RemoveIpl(i);
        }
    }
}

void CIplStore::RequestIplAndIgnore(int32 index)
{
    IplDef* pIplDef = ms_pPool->GetSlot(index);
    CStreaming::RequestIpl(index, STRFLAG_FORCE_LOAD);
    pIplDef->ignore = true;
    pIplDef->ignoreWhenDeleted = false;
}

int32 CIplStore::GetNewIplEntityIndexArray(int32 size)
{
    ppEntityIndexArray[numEntityIndexArrays] = new CEntity*[size];
    numEntityIndexArrays++;
    return numEntityIndexArrays - 1;
}

CEntity** CIplStore::GetIplEntityIndexArray(int32 ipl)
{
    return ppEntityIndexArray[ipl];
}

void CIplStore::RemoveIplAndIgnore(int32 index)
{
    IplDef* pIplDef = ms_pPool->GetSlot(index);
    CStreaming::RemoveIpl(index);
    pIplDef->ignore = true;
    pIplDef->ignoreWhenDeleted = false;
}

void CIplStore::RemoveIplWhenFarAway(int32 index)
{
    IplDef* pIplDef = ms_pPool->GetSlot(index);
    pIplDef->ignore = false;
    pIplDef->ignoreWhenDeleted = true;
}
