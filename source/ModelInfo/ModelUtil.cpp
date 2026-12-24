#include "ModelUtil.h"

#include "../World/Streaming/Streaming.h"
#include "ModelIds.h"
#include "ModelInfo.h"

bool LoadModel(int iModel)
{
    if (iModel < 0 || iModel >= NUM_MODEL_INFOS || !CModelInfo::GetModelInfo(iModel))
        return false;
    if (!CStreaming::HasModelLoaded(iModel))
    {
        // COMMAND_REQUEST_MODEL + COMMAND_LOAD_ALL_MODELS_NOW, as sa-mp's CGame::RequestModel
        CStreaming::RequestModel(iModel, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
        CStreaming::LoadAllRequestedModels(false);
    }
    return CStreaming::HasModelLoaded(iModel);
}

// as sa-mp's AddComponent: 06E9 REQUEST_VEHICLE_MOD + LOAD_ALL_MODELS_NOW, then 06EA (the mod and its linked pair)
bool LoadVehicleUpgrade(int iModel)
{
    if (iModel < 0 || iModel >= NUM_MODEL_INFOS || !CModelInfo::GetModelInfo(iModel))
        return false;
    if (!CStreaming::HasVehicleUpgradeLoaded(iModel))
    {
        CStreaming::RequestVehicleUpgrade(iModel, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
        CStreaming::LoadAllRequestedModels(false);
    }
    return CStreaming::HasVehicleUpgradeLoaded(iModel);
}

static bool IsModelOfType(int iModel, int iType)
{
    if (iModel < 0 || iModel >= NUM_MODEL_INFOS)
        return false;
    CBaseModelInfo* pInfo = CModelInfo::GetModelInfo(iModel);
    return pInfo && pInfo->GetModelType() == iType;
}

bool IsValidPedModel(int iModel)
{
    return IsModelOfType(iModel, MI_TYPE_PED);
}

bool IsValidVehicleModel(int iModel)
{
    return IsModelOfType(iModel, MI_TYPE_VEHICLE);
}

// sa-mp's GameGetWeaponModel: -1 for 0, 19-21 and anything past 46
int GetWeaponModel(int iWeapon)
{
    static const short s_Models[47] = {
        -1,
        MODEL_BRASSKNUCKLE,
        MODEL_GOLFCLUB,
        MODEL_NITESTICK,
        MODEL_KNIFECUR,
        MODEL_BAT,
        MODEL_SHOVEL,
        MODEL_POOLCUE,
        MODEL_KATANA,
        MODEL_CHNSAW,
        MODEL_GUN_DILDO1,
        MODEL_GUN_DILDO2,
        MODEL_GUN_VIBE1,
        MODEL_GUN_VIBE2,
        MODEL_FLOWERA,
        MODEL_GUN_CANE,
        MODEL_GRENADE,
        MODEL_TEARGAS,
        MODEL_MOLOTOV,
        -1,
        -1,
        -1,
        MODEL_COLT45,
        MODEL_SILENCED,
        MODEL_DESERT_EAGLE,
        MODEL_CHROMEGUN,
        MODEL_SAWNOFF,
        MODEL_SHOTGSPA,
        MODEL_MICRO_UZI,
        MODEL_MP5LNG,
        MODEL_AK47,
        MODEL_M4,
        MODEL_TEC9,
        MODEL_CUNTGUN,
        MODEL_SNIPER,
        MODEL_ROCKETLA,
        MODEL_HEATSEEK,
        MODEL_FLAME,
        MODEL_MINIGUN,
        MODEL_SATCHEL,
        MODEL_BOMB,
        MODEL_SPRAYCAN,
        MODEL_FIRE_EX,
        MODEL_CAMERA,
        MODEL_NVGOGGLES,
        MODEL_IRGOGGLES,
        MODEL_GUN_PARA,
    };
    if (iWeapon < 0 || iWeapon > 46)
        return -1;
    return s_Models[iWeapon];
}

// upgrade models REMOVE_VEHICLE_MOD can take
bool IsValidUpgradeModel(int iModel)
{
    return iModel >= 1000 && iModel <= 1193 && IsModelOfType(iModel, MI_TYPE_ATOMIC);
}

bool IsTrainVehicleModel(int iModel)
{
    return iModel == MODEL_FREIGHT || iModel == MODEL_STREAK || iModel == MODEL_TRAM;
}

bool IsTrailerVehicleModel(int iModel)
{
    return iModel == MODEL_ARTICT1 || iModel == MODEL_ARTICT2 || iModel == MODEL_PETROTR || iModel == MODEL_ARTICT3 || iModel == MODEL_BAGBOXA || iModel == MODEL_BAGBOXB ||
           iModel == MODEL_TUGSTAIR || iModel == MODEL_FARMTR1 || iModel == MODEL_UTILTR1;
}

// sa-mp's CVehicle::IsTrainPart, engines and carriages
bool IsTrainPartModel(int iModel)
{
    return IsTrainVehicleModel(iModel) || iModel == MODEL_FREIFLAT || iModel == MODEL_STREAKC;
}

bool IsRCVehicleModel(int iModel)
{
    return iModel == MODEL_RCBANDIT || iModel == MODEL_RCBARON || iModel == MODEL_RCRAIDER || iModel == MODEL_RCGOBLIN || iModel == MODEL_RCTIGER || iModel == MODEL_RCCAM;
}

// sa-mp's CVehicle::HasTurret
bool HasTurretModel(int iModel)
{
    return iModel == MODEL_RHINO || iModel == MODEL_RCTIGER || iModel == MODEL_FIRETRUK || iModel == MODEL_SWATVAN;
}
