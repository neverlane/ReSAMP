#include "References.h"

#include "../Core/Threading/JobManager.h"
#include "../Peds/Ped.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Heli.h"
#include "Entity/Entity.h"
#include "Objects/Object.h"
#include "Pools.h"

#include <tracy/Tracy.hpp>

CReference* CReferences::pEmptyList;
CReference CReferences::aRefs[NUM_REFERENCES];

void CReferences::Init()
{
    int32 C;

    pEmptyList = &aRefs[0];

    for (C = 0; C < NUM_REFERENCES; C++)
    {
        aRefs[C].pNext = &aRefs[C] + 1;
        aRefs[C].ppReferenceAddress = NULL;
    }

    aRefs[NUM_REFERENCES - 1].pNext = NULL;
}

void CEntity::RegisterReference(CEntity** ppAddress)
{
    ASSERT_NOT_IN_JOB();
    if (GetIsTypeBuilding() && !m_nFlags.bIsTempBuilding && !m_iplIndex)
        return;

    CReference *pRef, *pNewRef;

    pRef = pReferences;
    while (pRef)
    {
        if (pRef->ppReferenceAddress == (void**)ppAddress)
            return;
        pRef = pRef->pNext;
    }

    CEntity* pEntity;

    if (CReferences::pEmptyList == NULL)
    {
        CPedPool& pedPool = CPools::GetPedPool();
        int32 i = pedPool.GetSize();
        while (i--)
        {
            pEntity = pedPool.GetSlot(i);
            if (pEntity)
            {
                pEntity->PruneReferences();
                if (CReferences::pEmptyList)
                    break;
            }
        }
    }

    if (CReferences::pEmptyList == NULL)
    {
        CVehiclePool& vehiclePool = CPools::GetVehiclePool();
        int32 i = vehiclePool.GetSize();
        while (i--)
        {
            pEntity = vehiclePool.GetSlot(i);
            if (pEntity)
            {
                pEntity->PruneReferences();
                if (CReferences::pEmptyList)
                    break;
            }
        }
    }

    if (CReferences::pEmptyList == NULL)
    {
        CObjectPool& objectPool = CPools::GetObjectPool();
        int32 i = objectPool.GetSize();
        while (i--)
        {
            pEntity = objectPool.GetSlot(i);
            if (pEntity)
            {
                pEntity->PruneReferences();
                if (CReferences::pEmptyList)
                    break;
            }
        }
    }

    pNewRef = CReferences::pEmptyList;
    if (pNewRef)
    {
        CReferences::pEmptyList = pNewRef->pNext;
        pNewRef->pNext = pReferences;
        pReferences = pNewRef;
        pNewRef->ppReferenceAddress = (void**)ppAddress;
    }
}

void CEntity::CleanUpOldReference(CEntity** ppAddress)
{
    ASSERT_NOT_IN_JOB();
    if (pReferences)
    {
        CReference *pRef, **ppOldRef;

        ppOldRef = &pReferences;
        pRef = pReferences;
        while (pRef)
        {
            if (pRef->ppReferenceAddress == (void**)ppAddress)
            {
                *ppOldRef = pRef->pNext;
                pRef->pNext = CReferences::pEmptyList;
                CReferences::pEmptyList = pRef;
                pRef->ppReferenceAddress = NULL;
                return;
            }
            ppOldRef = &pRef->pNext;
            pRef = pRef->pNext;
        }
    }
}

void CEntity::ResolveReferences()
{
    ASSERT_NOT_IN_JOB();
    CReference *pRef, *pLastRef;

    for (pRef = pReferences; pRef; pRef = pRef->pNext)
    {
        if (*pRef->ppReferenceAddress == this)
            *pRef->ppReferenceAddress = NULL;
    }

    pRef = pReferences;
    if (pRef)
    {
        pLastRef = pRef;
        pLastRef->ppReferenceAddress = NULL;
        while (pLastRef->pNext)
        {
            pLastRef = pLastRef->pNext;
            pLastRef->ppReferenceAddress = NULL;
        }
        pLastRef->pNext = CReferences::pEmptyList;
        CReferences::pEmptyList = pReferences;
        pReferences = NULL;
    }
}

void CEntity::PruneReferences()
{
    ASSERT_NOT_IN_JOB();
    CReference *pRef, **ppRef, *pNextRef;

    pRef = pReferences;
    ppRef = &pReferences;
    int count = 0;
    while (pRef)
    {
        if (*pRef->ppReferenceAddress != this)
        {
            pNextRef = pRef->pNext;
            *ppRef = pNextRef;
            pRef->pNext = CReferences::pEmptyList;
            CReferences::pEmptyList = pRef;
            pRef->ppReferenceAddress = NULL;
            pRef = pNextRef;
            count++;
        }
        else
        {
            ppRef = &pRef->pNext;
            pRef = pRef->pNext;
        }
    }
}

void CReferences::RemoveReferencesToPlayer()
{
    if (FindPlayerVehicle())
        FindPlayerVehicle()->ResolveReferences();

    if (FindPlayerPed())
    {
        FindPlayerPed()->ResolveReferences();
    }
}

void CReferences::PruneAllReferencesInWorld()
{
    ZoneScopedN("CReferences::PruneAllReferencesInWorld");
    CPedPool& PedPool = CPools::GetPedPool();
    CPed* pPed;
    int32 i = PedPool.GetSize();
    while (i--)
    {
        pPed = PedPool.GetSlot(i);
        if (pPed)
            pPed->PruneReferences();
    }

    CVehiclePool& VehiclePool = CPools::GetVehiclePool();
    CVehicle* pVeh;
    i = VehiclePool.GetSize();
    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh)
            pVeh->PruneReferences();
    }

    CObjectPool& ObjectPool = CPools::GetObjectPool();
    CObject* pObj;
    i = ObjectPool.GetSize();
    while (i--)
    {
        pObj = ObjectPool.GetSlot(i);
        if (pObj)
            pObj->PruneReferences();
    }
}
