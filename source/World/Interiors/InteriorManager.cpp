#include "InteriorManager.h"

#include "../../Animation/AnimManager.h"
#include "../../Collision/ColModel.h"
#include "../../Core/Maths/Matrix.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Peds/Ped.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Peds/Tasks/Task.h"
#include "../../Peds/Tasks/TaskTypes.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../2dEffect.h"
#include "../Camera/Camera.h"
#include "../Entity/Entity.h"
#include "../EntryExits.h"
#include "../Game.h"
#include "../Pools.h"
#include "../World.h"
#include "FurnitureManager.h"

#include <tracy/Tracy.hpp>

#include <stdio.h>
#include <string.h>

InteriorManager_c g_interiorMan;

void InteriorManager_c::Exit()
{
    InteriorGroup_c* pInteriorGroup = (InteriorGroup_c*)m_interiorGroupList.GetHead();

    while (pInteriorGroup)
    {
        pInteriorGroup->Exit();
        pInteriorGroup = (InteriorGroup_c*)m_interiorGroupList.GetNext(pInteriorGroup);
    }

    m_interiorGroupList.RemoveAll();
    m_interiorPool.RemoveAll();
    m_interiorGroupPool.RemoveAll();
    g_furnitureMan.Exit();
}

bool InteriorManager_c::GetBoundingBox(CEntity* pEntity, CVector* pCorners)
{
    FurnitureEntity_c* pFurnEntity;
    InteriorGroup_c* pInteriorGroup = (InteriorGroup_c*)m_interiorGroupList.GetHead();

    while (pInteriorGroup)
    {
        for (int32 i = 0; i < 8; i++)
        {
            if (pInteriorGroup->m_pInteriors[i])
            {
                if ((pFurnEntity = pInteriorGroup->m_pInteriors[i]->GetFurnitureEntity(pEntity)))
                    return pInteriorGroup->m_pInteriors[i]->GetBoundingBox(pFurnEntity, pCorners);
            }
        }

        pInteriorGroup = (InteriorGroup_c*)m_interiorGroupList.GetNext(pInteriorGroup);
    }

    return false;
}

void InteriorManager_c::SetEntryExitPtr(CEntryExit* pEntryExit)
{
    int32 areaCode;

    if (pEntryExit->pLink)
        areaCode = pEntryExit->pLink->areacode;
    else
        areaCode = pEntryExit->areacode;

    if (areaCode == 0)
        return;

    m_pEntryExit = pEntryExit;
}

void InteriorManager_c::AddSameGroupEffectInfos(InteriorEffectInfo_t* pInteriorEffectInfo, int32 maxSize)
{
    uint32 modelIndex = pInteriorEffectInfo->pEntity->GetModelIndex();
    CBaseModelInfo* pBaseModel = CModelInfo::GetModelInfo(modelIndex);

    for (int32 j = 0; j < pBaseModel->GetNum2dEffects(); j++)
    {
        if (j == pInteriorEffectInfo->effectIds[0])
            continue;

        C2dEffect* pEffect = pBaseModel->Get2dEffect(j);

        if (pEffect->m_type != ET_INTERIOR)
            continue;

        if (pInteriorEffectInfo->pEffects[0]->attr.i.m_group != pEffect->attr.i.m_group)
            continue;

        if (pInteriorEffectInfo->numEffects < 8)
        {
            pInteriorEffectInfo->pEffects[pInteriorEffectInfo->numEffects] = pEffect;
            pInteriorEffectInfo->effectIds[pInteriorEffectInfo->numEffects] = j;
            pInteriorEffectInfo->numEffects++;
        }
    }
}

Interior_c* InteriorManager_c::GetInteriorFromPool()
{
    return (Interior_c*)m_interiorPool.RemoveHead();
}

void InteriorManager_c::ReturnInteriorToPool(Interior_c* pInterior)
{
    m_interiorPool.AddItem(pInterior);
}

bool InteriorManager_c::IsInteriorEffectVisible(C2dEffect* pEffect, CEntity* pEntity)
{
    CVector bbMinLcl = CModelInfo::GetBoundingBox(pEntity->GetModelIndex()).GetBoundBoxMin();
    CVector bbMaxLcl = CModelInfo::GetBoundingBox(pEntity->GetModelIndex()).GetBoundBoxMax();

    CVector corners[8];
    corners[0].x = corners[1].x = corners[4].x = corners[5].x = bbMinLcl.x;
    corners[2].x = corners[3].x = corners[6].x = corners[7].x = bbMaxLcl.x;
    corners[0].y = corners[3].y = corners[4].y = corners[7].y = bbMinLcl.y;
    corners[1].y = corners[2].y = corners[5].y = corners[6].y = bbMaxLcl.y;
    corners[0].z = corners[1].z = corners[2].z = corners[3].z = bbMinLcl.z;
    corners[4].z = corners[5].z = corners[6].z = corners[7].z = bbMaxLcl.z;

    CVector bbMinWld(999999.0f, 999999.0f, 999999.0f);
    CVector bbMaxWld(-999999.0f, -999999.0f, -999999.0f);
    for (int32 i = 0; i < 8; i++)
    {
        corners[i] = pEntity->GetMatrix() * corners[i];

        if (corners[i].x < bbMinWld.x)
            bbMinWld.x = corners[i].x;
        if (corners[i].y < bbMinWld.y)
            bbMinWld.y = corners[i].y;
        if (corners[i].z < bbMinWld.z)
            bbMinWld.z = corners[i].z;

        if (corners[i].x > bbMaxWld.x)
            bbMaxWld.x = corners[i].x;
        if (corners[i].y > bbMaxWld.y)
            bbMaxWld.y = corners[i].y;
        if (corners[i].z > bbMaxWld.z)
            bbMaxWld.z = corners[i].z;
    }

    CVector camPos = TheCamera.GetPosition();
    bool camCheck = camPos.x >= bbMinWld.x && camPos.x <= bbMaxWld.x && camPos.y >= bbMinWld.y && camPos.y <= bbMaxWld.y && camPos.z >= bbMinWld.z && camPos.z <= bbMaxWld.z;

    CVector pl1Pos = FindPlayerPed(0)->GetPosition();
    bool pl1Check = pl1Pos.x >= bbMinWld.x && pl1Pos.x <= bbMaxWld.x && pl1Pos.y >= bbMinWld.y && pl1Pos.y <= bbMaxWld.y && pl1Pos.z >= bbMinWld.z && pl1Pos.z <= bbMaxWld.z;

    return camCheck | pl1Check;
}

void InteriorManager_c::PruneVisibleEffects(InteriorEffectInfo_t* pInteriorEffectInfos, int32 numInfos, int32 reqdNumInfos, float maxDist)
{
    float maxDistSq = maxDist * maxDist;

    int32 numEffects = 0;
    for (int32 i = 0; i < numInfos; i++)
        numEffects += pInteriorEffectInfos[i].numEffects;

    if (numEffects > reqdNumInfos)
    {
        for (int32 i = 0; i < numInfos; i++)
        {
            pInteriorEffectInfos[i].distSq = 99999999.0f;

            for (int32 j = 0; j < pInteriorEffectInfos[i].numEffects; j++)
            {
                CVector interiorPos = pInteriorEffectInfos[i].pEntity->GetMatrix() * pInteriorEffectInfos[i].pEffects[j]->m_posn;
                CVector vec = TheCamera.GetPosition() - interiorPos;
                vec.z = 0.0f;
                float thisDistSq = vec.MagnitudeSqr();

                if (thisDistSq < pInteriorEffectInfos[i].distSq)
                    pInteriorEffectInfos[i].distSq = thisDistSq;
            }
        }

        for (int32 i = 0; i < numInfos - 1; i++)
        {
            for (int32 j = i + 1; j < numInfos; j++)
            {
                if (pInteriorEffectInfos[j].distSq < pInteriorEffectInfos[i].distSq)
                {
                    InteriorEffectInfo_t tempEffectInfo = pInteriorEffectInfos[i];
                    pInteriorEffectInfos[i] = pInteriorEffectInfos[j];
                    pInteriorEffectInfos[j] = tempEffectInfo;
                }
            }
        }

        int32 numEffects = 0;
        for (int32 i = 0; i < numInfos; i++)
        {
            if (numEffects + pInteriorEffectInfos[i].numEffects <= reqdNumInfos && pInteriorEffectInfos[i].distSq <= maxDistSq)
                numEffects += pInteriorEffectInfos[i].numEffects;
            else
                pInteriorEffectInfos[i].culled = true;
        }
    }
}

int32 InteriorManager_c::GetVisibleEffects(InteriorEffectInfo_t* pInteriorEffectInfos, int32 maxSize)
{
    int16 numNearEntities = -1;
    CEntity* pNearEntities[2048];
    int32 numInteriorEffects = 0;

    CWorld::FindObjectsInRange(TheCamera.GetPosition(), 100.0f, false, &numNearEntities, 2048, pNearEntities, true, false, false, false, false);

    for (int32 i = 0; i < numNearEntities; i++)
    {
        uint32 modelIndex = pNearEntities[i]->GetModelIndex();
        CBaseModelInfo* pBaseModel = CModelInfo::GetModelInfo(modelIndex);

        if (pNearEntities[i]->GetRwObject() == NULL)
            continue;

        if (!pNearEntities[i]->IsInCurrentArea())
            continue;

        for (int32 j = 0; j < pBaseModel->GetNum2dEffects(); j++)
        {
            C2dEffect* pEffect = pBaseModel->Get2dEffect(j);

            if (pEffect->m_type == ET_INTERIOR)
            {
                if (IsInteriorEffectVisible(pEffect, pNearEntities[i]))
                {
                    bool infoFound = false;
                    for (int32 k = 0; k < numInteriorEffects; k++)
                    {
                        if (pInteriorEffectInfos[k].pEntity == pNearEntities[i] && pInteriorEffectInfos[k].pEffects[0]->attr.i.m_group == pEffect->attr.i.m_group)
                            infoFound = true;
                    }

                    if (!infoFound && numInteriorEffects < maxSize)
                    {
                        pInteriorEffectInfos[numInteriorEffects].pEntity = pNearEntities[i];
                        pInteriorEffectInfos[numInteriorEffects].pEffects[0] = pEffect;
                        pInteriorEffectInfos[numInteriorEffects].effectIds[0] = j;
                        pInteriorEffectInfos[numInteriorEffects].numEffects = 1;
                        pInteriorEffectInfos[numInteriorEffects].culled = false;
                        numInteriorEffects++;
                    }
                }
            }
        }
    }

    for (int32 i = 0; i < numInteriorEffects; i++)
        AddSameGroupEffectInfos(&pInteriorEffectInfos[i], maxSize);

    return numInteriorEffects;
}

bool InteriorManager_c::Update()
{
    ZoneScopedN("InteriorManager_c::Update");
    if (m_freeze)
        return false;

    int32 numVisible2dEffects = 0;
    InteriorEffectInfo_t visibleEffects[MAX_VISIBLE_INTERIOR_EFFECTS];
    bool bCreatedInterior = false;
    CPlayerPed* pPlayer = FindPlayerPed();

    if (pPlayer->GetAreaCode() != 0 && m_active && pPlayer->GetPedIntelligence()->GetTaskActive() &&
        pPlayer->GetPedIntelligence()->GetTaskActive()->GetTaskType() != CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
    {
        numVisible2dEffects = GetVisibleEffects(visibleEffects, MAX_VISIBLE_INTERIOR_EFFECTS);
    }

    PruneVisibleEffects(visibleEffects, numVisible2dEffects, 8, 20.0f);

    InteriorGroup_c* pInteriorGroup = (InteriorGroup_c*)m_interiorGroupList.GetHead();

    while (pInteriorGroup)
    {
        InteriorGroup_c* pNextItem = (InteriorGroup_c*)m_interiorGroupList.GetNext(pInteriorGroup);

        bool found = false;
        for (int32 i = 0; i < numVisible2dEffects; i++)
        {
            if (pInteriorGroup->m_pEntity == visibleEffects[i].pEntity && pInteriorGroup->m_groupId == visibleEffects[i].pEffects[0]->attr.i.m_group &&
                visibleEffects[i].culled == false)
            {
                found = true;
                break;
            }
        }

        if (!found)
        {
            pInteriorGroup->Exit();
            m_interiorGroupList.RemoveItem(pInteriorGroup);
            m_interiorGroupPool.AddItem(pInteriorGroup);
        }

        pInteriorGroup = pNextItem;
    }

    for (int32 i = 0; i < numVisible2dEffects; i++)
    {
        if (visibleEffects[i].culled)
            continue;

        InteriorGroup_c* pInteriorGroup = (InteriorGroup_c*)m_interiorGroupList.GetHead();
        bool found = false;

        while (pInteriorGroup)
        {
            if (pInteriorGroup->m_pEntity == visibleEffects[i].pEntity && pInteriorGroup->m_groupId == visibleEffects[i].pEffects[0]->attr.i.m_group)
                found = true;
            pInteriorGroup = (InteriorGroup_c*)m_interiorGroupList.GetNext(pInteriorGroup);
        }

        if (found)
            continue;

        pInteriorGroup = (InteriorGroup_c*)m_interiorGroupPool.RemoveHead();
        pInteriorGroup->Init(visibleEffects[i].pEntity, visibleEffects[i].pEffects[0]->attr.i.m_group);
        pInteriorGroup->m_pEntryExit = m_pEntryExit;
        m_interiorGroupList.AddItem(pInteriorGroup);

        for (int32 j = 0; j < visibleEffects[i].numEffects; j++)
        {
            Interior_c* pInterior = GetInteriorFromPool();

            if (pInterior)
            {
                pInterior->m_id = (int32)(visibleEffects[i].pEntity->GetPosition().x * visibleEffects[i].pEntity->GetPosition().y * visibleEffects[i].pEntity->GetPosition().z) +
                                  visibleEffects[i].effectIds[j];
                pInterior->m_box = &visibleEffects[i].pEffects[j]->attr.i;
                pInterior->m_areaCode = visibleEffects[i].pEntity->GetAreaCode();
                pInterior->m_pInteriorGroup = pInteriorGroup;
                pInterior->Init((rw::V3d*)&visibleEffects[i].pEffects[j]->m_posn);
                pInteriorGroup->AddInterior(pInterior);
                bCreatedInterior = true;
            }
        }

        pInteriorGroup->Setup();

        m_timeLastPickupsGenerated = CTimer::GetTimeInMilliseconds();
    }

    pInteriorGroup = (InteriorGroup_c*)m_interiorGroupList.GetHead();
    while (pInteriorGroup)
    {
        pInteriorGroup->Update();
        pInteriorGroup = (InteriorGroup_c*)m_interiorGroupList.GetNext(pInteriorGroup);
    }

    return bCreatedInterior;
}

bool InteriorManager_c::Init()
{
    m_freeze = false;
    m_active = true;

    for (int32 i = 0; i < 8; i++)
    {
        g_interiorMan.ReturnInteriorToPool(&m_interiors[i]);
    }

    for (int32 i = 0; i < 8; i++)
    {
        m_interiorGroupPool.AddItem(&m_interiorGroups[i]);
    }

    g_furnitureMan.Init();

    m_pEntryExit = NULL;

    m_timeLastPickupsGenerated = -180000;

    return true;
}

bool InteriorManager_c::IsGroupActive(int32 groupId)
{
    InteriorGroup_c* pInteriorGroup = (InteriorGroup_c*)m_interiorGroupList.GetHead();

    while (pInteriorGroup)
    {
        if (pInteriorGroup->m_groupType == groupId)
            return true;

        pInteriorGroup = (InteriorGroup_c*)m_interiorGroupList.GetNext(pInteriorGroup);
    }

    return false;
}
