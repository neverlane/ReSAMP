#pragma once

#include "../Core/Templates/Store.h"
#include "../Core/_types.h"
#include "BaseModelInfo.h"            // GetColModel's and GetBoundingBox's bodies in the class need CBaseModelInfo

class C2dEffect;
class CAtomicModelInfo;
class CBaseModelInfo;
class CClumpModelInfo;
class CBoundingBox;
class CColModel;
class CDamageAtomicModelInfo;
class CLodAtomicModelInfo;
class CLodTimeModelInfo;
class CPedModelInfo;
class CTimeModelInfo;
class CVehicleModelInfo;
class CWeaponModelInfo;

// the models CModelInfo::Initialise adds itself
#define MODELID_CAR_DOOR 374
#define MODELID_CAR_BUMPER 375
#define MODELID_CAR_PANEL 376
#define MODELID_CAR_BONNET 377
#define MODELID_CAR_BOOT 378
#define MODELID_CAR_WHEEL 379
#define MODELID_BODYPART_1 380
#define MODELID_BODYPART_2 381

#define NUM_STOCK_MODEL_INFOS 20000             // the game's with sa-mp's limit, the ide files' ids end here
#define NUM_CUSTOM_MODEL_INFOS 10000            // 0.3.DL's custom models, past them
#define NUM_MODEL_INFOS (NUM_STOCK_MODEL_INFOS + NUM_CUSTOM_MODEL_INFOS)

#define NUM_ATOMIC_MODEL_INFOS NUM_STOCK_MODEL_INFOS            // SA-MP custom model capacity
#define NUM_DAMAGE_ATOMIC_MODEL_INFOS 70
#define NUM_LOD_ATOMIC_MODEL_INFOS 1
#define NUM_TIME_MODEL_INFOS 169
#define NUM_LOD_TIME_MODEL_INFOS 1
#define NUM_WEAPON_MODEL_INFOS 51
#define NUM_CLUMP_MODEL_INFOS 92
#define NUM_VEHICLE_MODEL_INFOS 212
#define NUM_PED_MODEL_INFOS NUM_STOCK_MODEL_INFOS            // SA-MP custom ped model capacity
#define NUM_2DEFFECTS 100                                    // the 2d effects the models' own effects come from (ms_2dEffectStore)

#define CAR_PART_LOD_DISTANCE 80.0f            // initialise's LOD distance for the car parts and body parts above

class CModelInfo
{
    static CBaseModelInfo* ms_modelInfoPtrs[NUM_MODEL_INFOS];
    static int32 ms_lastPositionSearched;

public:
    static void Initialise();
    static CBaseModelInfo* GetModelInfo(int32 nModelIndex);            // defined after the class
    static void ResetModelInfoSearch()
    {
        ms_lastPositionSearched = 0;
    }
    static CBaseModelInfo* GetModelInfo(const char* pName, int32* pIndex);
    static CBaseModelInfo* GetModelInfo(const char* pName, int32 start, int32 end);
    static CBaseModelInfo* GetModelInfoFromHashKey(uint32 key, int32* pIndex);
    static CStore<C2dEffect, NUM_2DEFFECTS>& Get2dEffectStore();
    // these log and give NULL when there's no room
    static CAtomicModelInfo* AddAtomicModel(int32 index);
    static CDamageAtomicModelInfo* AddDamageAtomicModel(int32 index);
    static CTimeModelInfo* AddTimeModel(int32 index);
    static CWeaponModelInfo* AddWeaponModel(int32 index);
    static CClumpModelInfo* AddClumpModel(int32 index);
    static CVehicleModelInfo* AddVehicleModel(int32 index);
    static CPedModelInfo* AddPedModel(int32 index);
    static void SetModelInfo(int32 index, CBaseModelInfo* pModelInfo)
    {
        ms_modelInfoPtrs[index] = pModelInfo;
    }
    static bool IsVehicleOfType(int32 index, int32 VehicleType);            // VehicleType is a VEHICLE_TYPE_
    static void ShutDown();
    static CColModel& GetColModel(int32 i)
    {
        return GetModelInfo(i)->GetColModel();
    }
    static CBoundingBox& GetBoundingBox(int32 i)
    {
        return GetModelInfo(i)->GetBoundingBox();
    }
};

inline CBaseModelInfo* CModelInfo::GetModelInfo(int32 nModelIndex)
{
    ASSERT(nModelIndex >= 0 && nModelIndex < NUM_MODEL_INFOS, "model %d", nModelIndex);
    return ms_modelInfoPtrs[nModelIndex];
}
