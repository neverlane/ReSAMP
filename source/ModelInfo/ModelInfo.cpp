#include "ModelInfo.h"

#include "../Collision/TempColModels.h"
#include "../Core/FileMgr.h"
#include "../Core/KeyGen.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../World/2dEffect.h"
#include "BaseModelInfo.h"
#include "CustomModelSlots.h"
#include "PedModelInfo.h"
#include "TimeModelInfo.h"
#include "VehicleModelInfo.h"
#include "WeaponModelInfo.h"

static CStore<CAtomicModelInfo, NUM_ATOMIC_MODEL_INFOS> ms_atomicModelStore;
static CStore<CDamageAtomicModelInfo, NUM_DAMAGE_ATOMIC_MODEL_INFOS> ms_damageAtomicModelStore;
static CStore<CLodAtomicModelInfo, NUM_LOD_ATOMIC_MODEL_INFOS> ms_lodModelStore;
static CStore<CTimeModelInfo, NUM_TIME_MODEL_INFOS> ms_timeModelStore;
static CStore<CLodTimeModelInfo, NUM_LOD_TIME_MODEL_INFOS> ms_lodTimeModelStore;
static CStore<CWeaponModelInfo, NUM_WEAPON_MODEL_INFOS> ms_weaponModelStore;
static CStore<CClumpModelInfo, NUM_CLUMP_MODEL_INFOS> ms_clumpModelStore;
static CStore<CVehicleModelInfo, NUM_VEHICLE_MODEL_INFOS> ms_vehicleModelStore;
static CStore<CPedModelInfo, NUM_PED_MODEL_INFOS> ms_pedModelStore;

CStore<C2dEffect, NUM_2DEFFECTS> ms_2dEffectStore;

CBaseModelInfo* CModelInfo::ms_modelInfoPtrs[NUM_MODEL_INFOS];
int32 CModelInfo::ms_lastPositionSearched = 0;

void CModelInfo::Initialise()
{
    int32 i;

    for (i = 0; i < NUM_MODEL_INFOS; i++)
        ms_modelInfoPtrs[i] = NULL;

    ms_atomicModelStore.Init();
    ms_damageAtomicModelStore.Init();
    ms_lodModelStore.Init();
    ms_timeModelStore.Init();
    ms_lodTimeModelStore.Init();
    ms_weaponModelStore.Init();
    ms_clumpModelStore.Init();
    ms_vehicleModelStore.Init();
    ms_pedModelStore.Init();
    ms_2dEffectStore.Init();

    static const struct
    {
        int32 Model;
        CColModel* pColModel;
    } aCarParts[] = {
        {MODELID_CAR_DOOR, &CTempColModels::ms_colModelDoor1},       {MODELID_CAR_BUMPER, &CTempColModels::ms_colModelBumper1},
        {MODELID_CAR_PANEL, &CTempColModels::ms_colModelPanel1},     {MODELID_CAR_BONNET, &CTempColModels::ms_colModelBonnet1},
        {MODELID_CAR_BOOT, &CTempColModels::ms_colModelBoot1},       {MODELID_CAR_WHEEL, &CTempColModels::ms_colModelWheel1},
        {MODELID_BODYPART_1, &CTempColModels::ms_colModelBodyPart1}, {MODELID_BODYPART_2, &CTempColModels::ms_colModelBodyPart2},
    };
    for (const auto& Part : aCarParts)
    {
        CAtomicModelInfo* pModelInfo = AddAtomicModel(Part.Model);
        pModelInfo->SetColModel(Part.pColModel, false);
        pModelInfo->SetTexDictionary("generic");
        pModelInfo->SetLodDistance(CAR_PART_LOD_DISTANCE);
    }
}

void CModelInfo::ShutDown()
{
    CCustomModelSlots::Shutdown();
    ms_atomicModelStore.ForAllItemsUsed(&CAtomicModelInfo::Shutdown);
    ms_damageAtomicModelStore.ForAllItemsUsed(&CDamageAtomicModelInfo::Shutdown);
    ms_lodModelStore.ForAllItemsUsed(&CLodAtomicModelInfo::Shutdown);
    ms_timeModelStore.ForAllItemsUsed(&CTimeModelInfo::Shutdown);
    ms_lodTimeModelStore.ForAllItemsUsed(&CLodTimeModelInfo::Shutdown);
    ms_weaponModelStore.ForAllItemsUsed(&CWeaponModelInfo::Shutdown);
    ms_clumpModelStore.ForAllItemsUsed(&CClumpModelInfo::Shutdown);
    ms_vehicleModelStore.ForAllItemsUsed(&CVehicleModelInfo::Shutdown);
    ms_pedModelStore.ForAllItemsUsed(&CPedModelInfo::Shutdown);
    ms_2dEffectStore.ForAllItemsUsed(&C2dEffect::Shutdown);

    ms_atomicModelStore.SetItemsUsed(0);
    ms_damageAtomicModelStore.SetItemsUsed(0);
    ms_lodModelStore.SetItemsUsed(0);
    ms_timeModelStore.SetItemsUsed(0);
    ms_lodTimeModelStore.SetItemsUsed(0);
    ms_weaponModelStore.SetItemsUsed(0);
    ms_clumpModelStore.SetItemsUsed(0);
    ms_vehicleModelStore.SetItemsUsed(0);
    ms_pedModelStore.SetItemsUsed(0);
    ms_2dEffectStore.SetItemsUsed(0);
}

CBaseModelInfo* CModelInfo::GetModelInfo(const char* pName, int32* pIndex)
{
    uint32 hashKey = CKeyGen::GetUppercaseKey(pName);

    CBaseModelInfo* pModel;

    for (int32 i = ms_lastPositionSearched; i < NUM_MODEL_INFOS; i++)
    {
        pModel = ms_modelInfoPtrs[i];

        if (pModel && pModel->GetHashKey() == hashKey)
        {
            if (pIndex)
                *pIndex = i;

            ms_lastPositionSearched = i;
            return pModel;
        }
    }

    for (int32 i = ms_lastPositionSearched; i >= 0; i--)
    {
        pModel = ms_modelInfoPtrs[i];

        if (pModel && pModel->GetHashKey() == hashKey)
        {
            if (pIndex)
                *pIndex = i;

            ms_lastPositionSearched = i;
            return pModel;
        }
    }

    return NULL;
}

CBaseModelInfo* CModelInfo::GetModelInfoFromHashKey(uint32 key, int32* pIndex)
{
    CBaseModelInfo* pModel;

    for (int32 i = 0; i < NUM_MODEL_INFOS; i++)
    {
        pModel = ms_modelInfoPtrs[i];

        if (pModel && pModel->GetHashKey() == key)
        {
            if (pIndex)
                *pIndex = i;

            return pModel;
        }
    }

    return NULL;
}

CBaseModelInfo* CModelInfo::GetModelInfo(const char* pName, int32 start, int32 end)
{
    uint32 hashKey = CKeyGen::GetUppercaseKey(pName);
    CBaseModelInfo* pModel;

    for (int32 i = start; i <= end; i++)
    {
        pModel = ms_modelInfoPtrs[i];

        if (pModel && pModel->GetHashKey() == hashKey)
            return pModel;
    }

    return NULL;
}

CStore<C2dEffect, NUM_2DEFFECTS>& CModelInfo::Get2dEffectStore()
{
    return ms_2dEffectStore;
}

bool CModelInfo::IsVehicleOfType(int32 index, int32 VehicleType)
{
    if (index < 0 || index >= NUM_STOCK_MODEL_INFOS)
        return false;
    CBaseModelInfo* pModelInfo = GetModelInfo(index);
    return pModelInfo && pModelInfo->GetModelType() == MI_TYPE_VEHICLE && ((CVehicleModelInfo*)pModelInfo)->GetVehicleClass() == VehicleType;
}

// a new model from its store, NULL if the store is full or the id is no model's: ide files can come from mods
template <typename T, int SIZE>
static T* AddModel(CStore<T, SIZE>& store, int32 index, const char* pType)
{
    if (index < 0 || index >= NUM_STOCK_MODEL_INFOS)
    {
        CFileMgr::LogError("%s model %d isn't added: ids go from 0 to %d", pType, index, NUM_STOCK_MODEL_INFOS - 1);
        return NULL;
    }

    T* pModel = store.GetNextItem();
    if (!pModel)
    {
        CFileMgr::LogError("%s model %d isn't added: there's room for %d of them", pType, index, SIZE);
        return NULL;
    }

    pModel->Init();
    CModelInfo::SetModelInfo(index, pModel);
    return pModel;
}

CAtomicModelInfo* CModelInfo::AddAtomicModel(int32 index)
{
    return AddModel(ms_atomicModelStore, index, "object");
}

CDamageAtomicModelInfo* CModelInfo::AddDamageAtomicModel(int32 index)
{
    return AddModel(ms_damageAtomicModelStore, index, "breakable object");
}

CTimeModelInfo* CModelInfo::AddTimeModel(int32 index)
{
    return AddModel(ms_timeModelStore, index, "timed object");
}

CWeaponModelInfo* CModelInfo::AddWeaponModel(int32 index)
{
    return AddModel(ms_weaponModelStore, index, "weapon");
}

CClumpModelInfo* CModelInfo::AddClumpModel(int32 index)
{
    return AddModel(ms_clumpModelStore, index, "clump");
}

CVehicleModelInfo* CModelInfo::AddVehicleModel(int32 index)
{
    return AddModel(ms_vehicleModelStore, index, "vehicle");
}

CPedModelInfo* CModelInfo::AddPedModel(int32 index)
{
    return AddModel(ms_pedModelStore, index, "ped");
}
