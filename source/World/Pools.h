#pragma once

#include "../Core/Templates/Pool.h"
#include "../Core/_types.h"

class CBuilding;
class CColModel;
class CPlayerPed;
class CDummy;
class CEntryInfoNode;
class CEvent;
class CHeli;
class CPlane;
class CObject;
class CObjectPoolSlot;
class CPed;
class CPedIntelligence;
class CPointRoute;
class CTask;
class CVehicle;

// CPools::Initialise's pool sizes
#define NUM_PTRNODE_SINGLES 300000
#define NUM_PTRNODE_DOUBLES 210000
#define NUM_ENTRYINFONODES 50000
#define NUM_PEDS 240
#define NUM_VEHICLES 710
#define NUM_BUILDINGS 20000
#define NUM_OBJECTS 3100
#define NUM_DUMMIES 16000
#define NUM_COLMODELS 0x7EFF
#define NUM_TASKS 1524
#define NUM_EVENTS 456
#define NUM_POINTROUTES 64
#define NUM_PEDINTELLIGENCES NUM_PEDS

// the slots sized by hand, in bytes: each is its pool's largest class's size at least (Pools.cpp checks them)
#if defined(ARCH_32BIT)
#define TASK_POOL_SLOT_SIZE 128
#define EVENT_POOL_SLOT_SIZE 68
#define VEHICLE_POOL_SLOT_SIZE 2432 // CHeli
#else
#define TASK_POOL_SLOT_SIZE 168
#define EVENT_POOL_SLOT_SIZE 88
#define VEHICLE_POOL_SLOT_SIZE 3144 // CPlane
#endif

typedef class CPool<CEntryInfoNode, CEntryInfoNode> CEntryInfoNodePool;

// sa-mp: players and actors (civilians) are the only peds, so the slot is a player's, not a cop's
typedef class CPool<CPed, CPlayerPed> CPedPool;

// each pool's second argument is its largest class, which 64-bit pointers change. The vehicle slot is sized by
// hand: CPlane or CHeli as the argument would need its header in every unit that reads the pool
typedef class CPool<CVehicle, char[VEHICLE_POOL_SLOT_SIZE]> CVehiclePool;

typedef class CPool<CBuilding, CBuilding> CBuildingPool;

typedef class CPool<CObject, CObjectPoolSlot> CObjectPool;

typedef class CPool<CDummy, CDummy> CDummyPool;

typedef class CPool<CColModel, CColModel> CColModelPool;

typedef class CPool<CTask, char[TASK_POOL_SLOT_SIZE]> CTaskPool;

typedef class CPool<CEvent, char[EVENT_POOL_SLOT_SIZE]> CEventPool;

typedef class CPool<CPointRoute, CPointRoute> CPointRoutePool;

typedef class CPool<CPedIntelligence, CPedIntelligence> CPedIntelligencePool;

class CPools
{
public:
    static CEntryInfoNodePool* ms_pEntryInfoNodePool;
    static CPedPool* ms_pPedPool;
    static CVehiclePool* ms_pVehiclePool;
    static CBuildingPool* ms_pBuildingPool;
    static CObjectPool* ms_pObjectPool;
    static CDummyPool* ms_pDummyPool;
    static CColModelPool* ms_pColModelPool;
    static CTaskPool* ms_pTaskPool;
    static CEventPool* ms_pEventPool;
    static CPointRoutePool* ms_pPointRoutePool;
    static CPedIntelligencePool* ms_pPedIntelligencePool;
    static void MakeSureSlotInObjectPoolIsEmpty(int32 Slot);
    static void Initialise();
    static void ShutDown();
    static CEntryInfoNodePool& GetEntryInfoNodePool()
    {
        return *ms_pEntryInfoNodePool;
    }
    static CPedPool& GetPedPool()
    {
        return *ms_pPedPool;
    }
    static CVehiclePool& GetVehiclePool()
    {
        return *ms_pVehiclePool;
    }
    static CBuildingPool& GetBuildingPool()
    {
        return *ms_pBuildingPool;
    }
    static CObjectPool& GetObjectPool()
    {
        return *ms_pObjectPool;
    }
    static CDummyPool& GetDummyPool()
    {
        return *ms_pDummyPool;
    }
    static CColModelPool& GetColModelPool()
    {
        return *ms_pColModelPool;
    }
    static CTaskPool& GetTaskPool()
    {
        return *ms_pTaskPool;
    }
    static CEventPool& GetEventPool()
    {
        return *ms_pEventPool;
    }
    static CPointRoutePool& GetPointRoutePool()
    {
        return *ms_pPointRoutePool;
    }
    static CPedIntelligencePool& GetPedIntelligencePool()
    {
        return *ms_pPedIntelligencePool;
    }
    static int32 GetPedRef(CPed* pPed);
    static CPed* GetPed(int32 nRef);
    static CVehicle* GetVehicle(int32 nRef);
};
