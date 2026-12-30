#include "../Collision/ColPoint.h"
#include "../Core/Maths/Quaternion.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Radar.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/ModelUtil.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Network/NetGame.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Scripts/ScriptMemory.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Explosion.h"
#include "../World/Game.h"
#include "../World/Objects/Object.h"
#include "../World/Pools.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Weather/Clock.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"
#include "PluginApi.h"

#include <algorithm>
#include <utility>
#include <vector>

extern bool gPlayerPedVisible;

static_assert(ENTITY_TYPE_NOTHING == (int)RESAMP_ENTITY_NONE && ENTITY_TYPE_BUILDING == (int)RESAMP_ENTITY_BUILDING && ENTITY_TYPE_VEHICLE == (int)RESAMP_ENTITY_VEHICLE &&
              ENTITY_TYPE_PED == (int)RESAMP_ENTITY_PED && ENTITY_TYPE_OBJECT == (int)RESAMP_ENTITY_OBJECT && ENTITY_TYPE_DUMMY == (int)RESAMP_ENTITY_DUMMY &&
              ENTITY_TYPE_NOTINPOOLS == (int)RESAMP_ENTITY_OTHER);
static_assert(EXP_TYPE_GRENADE == (int)RESAMP_EXPLOSION_GRENADE && EXP_TYPE_TINY == (int)RESAMP_EXPLOSION_TINY);

static std::vector<std::pair<eReSAMPEntity, int32>> s_owned;

bool PluginApiIsGameLoaded()
{
    return FindPlayerPed() != NULL;
}

void PluginApiOwnEntity(eReSAMPEntity type, int32_t handle)
{
    // the game's rid of some by itself
    s_owned.erase(std::remove_if(s_owned.begin(), s_owned.end(), [](const auto& owned) { return !PluginApiGetEntity(owned.first, owned.second); }), s_owned.end());
    s_owned.emplace_back(type, handle);
}

void PluginApiForgetEntities()
{
    s_owned.clear();
}

CEntity* PluginApiGetEntity(eReSAMPEntity type, int32_t handle)
{
    // no pools yet
    if (!CPools::ms_pObjectPool)
        return NULL;
    switch (type)
    {
        case RESAMP_ENTITY_PED:
            return CPools::GetPedPool().GetAt(handle);
        case RESAMP_ENTITY_VEHICLE:
            return CPools::GetVehiclePool().GetAt(handle);
        case RESAMP_ENTITY_OBJECT:
            return CPools::GetObjectPool().GetAt(handle);
        default:
            return NULL;
    }
}

static CVehicle* GetVehicle(int32 handle)
{
    return CPools::GetVehiclePool().GetAt(handle);
}

template <typename T, typename S>
static int32 GetSlotHandle(CPool<T, S>& pool, int32 slot)
{
    T* pEntity = slot >= 0 && slot < pool.GetSize() ? pool.GetSlot(slot) : NULL;
    return pEntity ? pool.GetIndex(pEntity) : -1;
}

class CPluginEntities final : public IEntities
{
public:
    int32_t GetPlayerPed() override
    {
        CPed* pPed = (CPed*)FindPlayerPed();
        return pPed ? CPools::GetPedRef(pPed) : -1;
    }

    int32_t GetNumSlots(eReSAMPEntity type) override
    {
        switch (type)
        {
            case RESAMP_ENTITY_PED:
                return CPools::GetPedPool().GetSize();
            case RESAMP_ENTITY_VEHICLE:
                return CPools::GetVehiclePool().GetSize();
            case RESAMP_ENTITY_OBJECT:
                return CPools::GetObjectPool().GetSize();
            default:
                return 0;
        }
    }

    int32_t GetHandle(eReSAMPEntity type, int32_t slot) override
    {
        switch (type)
        {
            case RESAMP_ENTITY_PED:
                return GetSlotHandle(CPools::GetPedPool(), slot);
            case RESAMP_ENTITY_VEHICLE:
                return GetSlotHandle(CPools::GetVehiclePool(), slot);
            case RESAMP_ENTITY_OBJECT:
                return GetSlotHandle(CPools::GetObjectPool(), slot);
            default:
                return -1;
        }
    }

    uint32_t GetFlags(eReSAMPEntity type, int32_t handle) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        if (!pEntity)
            return 0;
        uint32 flags = RESAMP_ENTITY_IN_WORLD;
        if (type == RESAMP_ENTITY_PED)
        {
            CPed* pPed = (CPed*)pEntity;
            if (!pPed->IsPointerValid())
                flags &= ~RESAMP_ENTITY_IN_WORLD;
            if (pPed->m_nPedFlags.bFadeOut)
                flags |= RESAMP_ENTITY_FADING_OUT;
            if (!pPed->IsAlive())
                flags |= RESAMP_ENTITY_DEAD;
            if (pPed->IsPlayer())
                flags |= RESAMP_ENTITY_PLAYER;
            if (pPed->GetCharCreatedBy() != RANDOM_CHAR)
                flags |= RESAMP_ENTITY_MISSION;
        }
        else if (type == RESAMP_ENTITY_VEHICLE)
        {
            CVehicle* pVehicle = (CVehicle*)pEntity;
            if (pVehicle->m_nVehicleFlags.bFadeOut)
                flags |= RESAMP_ENTITY_FADING_OUT;
            if (pVehicle->GetStatus() == STATUS_WRECKED || pVehicle->m_nVehicleFlags.bIsDrowning)
                flags |= RESAMP_ENTITY_DEAD;
            if (pVehicle->GetStatus() == STATUS_WRECKED)
                flags |= RESAMP_ENTITY_WRECKED;
            if (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
                flags |= RESAMP_ENTITY_MISSION;
            if (pVehicle->m_nVehicleFlags.bEngineOn)
                flags |= RESAMP_ENTITY_ENGINE_ON;
            if (pVehicle->m_nVehicleFlags.bSirenOrAlarm)
                flags |= RESAMP_ENTITY_SIREN_ON;
        }
        else if (((CObject*)pEntity)->m_nObjectFlags.bFadeOut)
            flags |= RESAMP_ENTITY_FADING_OUT;
        return flags;
    }

    bool GetPosition(eReSAMPEntity type, int32_t handle, float* position) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        if (!pEntity)
            return false;
        const CVector& pos = pEntity->GetPosition();
        position[0] = pos.x;
        position[1] = pos.y;
        position[2] = pos.z;
        return true;
    }

    bool GetQuaternion(eReSAMPEntity type, int32_t handle, float* quaternion) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        if (!pEntity)
            return false;
        rw::Matrix mat;
        pEntity->GetMatrix().UpdateRwMatrix(&mat);
        CQuaternion quat(0.0f, 0.0f, 0.0f, 0.0f);
        quat.Set(mat);
        quaternion[0] = quat.x;
        quaternion[1] = quat.y;
        quaternion[2] = quat.z;
        quaternion[3] = quat.w;
        return true;
    }

    // through the angles, as moonloader's
    bool SetQuaternion(eReSAMPEntity type, int32_t handle, const float* quaternion) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        if (!pEntity)
            return false;
        CQuaternion quat(quaternion[0], quaternion[1], quaternion[2], quaternion[3]);
        float x, y, z;
        quat.Get(&x, &y, &z);
        pEntity->SetOrientation(x, y, z);
        pEntity->UpdateRwMatrix();
        pEntity->UpdateRwFrame();
        return true;
    }

    int32_t GetClosest(int32_t ped, eReSAMPEntity type) override
    {
        CPed* pPed = CPools::GetPedPool().GetAt(ped);
        CPedIntelligence* pIntelligence = pPed ? pPed->GetPedIntelligence() : NULL;
        if (!pIntelligence || (type != RESAMP_ENTITY_PED && type != RESAMP_ENTITY_VEHICLE))
            return -1;
        CEntity** apEntities = type == RESAMP_ENTITY_PED ? pIntelligence->GetNearbyPeds() : pIntelligence->GetNearbyVehicles();
        for (int32 i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
        {
            CEntity* pEntity = apEntities[i];
            if (!pEntity || pEntity == pPed || pEntity->GetType() != (int32)type)
                continue;
            if (type == RESAMP_ENTITY_PED && !((CPed*)pEntity)->m_nPedFlags.bFadeOut)
                return CPools::GetPedPool().GetIndex((CPed*)pEntity);
            if (type == RESAMP_ENTITY_VEHICLE && !((CVehicle*)pEntity)->m_nVehicleFlags.bFadeOut)
                return CPools::GetVehiclePool().GetIndex((CVehicle*)pEntity);
        }
        return -1;
    }

    int32_t GetGear(int32_t vehicle) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        return pVehicle ? pVehicle->GetCurrentGear() : 0;
    }

    int32_t GetNumGears(int32_t vehicle) override
    {
        CVehicle* pVehicle = GetVehicle(vehicle);
        return pVehicle ? pVehicle->pHandling->Transmission.m_nNumberOfGears : 0;
    }

    void SetEngineOn(int32_t vehicle, bool on) override
    {
        if (CVehicle* pVehicle = GetVehicle(vehicle))
            pVehicle->SetEngineOn(on);
    }

    int32_t GetNearby(int32_t ped, eReSAMPEntity type, int32_t slot) override
    {
        CPed* pPed = CPools::GetPedPool().GetAt(ped);
        CPedIntelligence* pIntelligence = pPed ? pPed->GetPedIntelligence() : NULL;
        if (!pIntelligence || slot < 0 || slot >= CEntityScanner::MAX_NUM_ENTITIES)
            return -1;
        if (type == RESAMP_ENTITY_PED)
        {
            CPed* pNearby = (CPed*)pIntelligence->GetNearbyPeds()[slot];
            return pNearby ? CPools::GetPedPool().GetIndex(pNearby) : -1;
        }
        if (type == RESAMP_ENTITY_VEHICLE)
        {
            CVehicle* pNearby = (CVehicle*)pIntelligence->GetNearbyVehicles()[slot];
            return pNearby ? CPools::GetVehiclePool().GetIndex(pNearby) : -1;
        }
        return -1;
    }

    int32_t GetTargetedPed(int32_t player) override
    {
        CPed* pPed = (uint32)player < WORLD_MAX_PLAYERS ? CWorld::Players[player].pPed : NULL;
        CEntity* pTarget = pPed ? pPed->GetWeaponLockOnTarget() : NULL;
        return pTarget && pTarget->GetIsTypePed() ? CPools::GetPedPool().GetIndex((CPed*)pTarget) : -1;
    }

    const char* GetVehicleName(int32_t model) override
    {
        CBaseModelInfo* pModelInfo = (uint32)model < NUM_STOCK_MODEL_INFOS ? CModelInfo::GetModelInfo(model) : NULL;
        return pModelInfo && pModelInfo->GetModelType() == MI_TYPE_VEHICLE ? ((CVehicleModelInfo*)pModelInfo)->GetGameName() : NULL;
    }

    uint32_t GetAddress(eReSAMPEntity type, int32_t handle) override
    {
        return ScriptMemoryEntityAddress(PluginApiGetEntity(type, handle));
    }

    int32_t GetHandleAt(eReSAMPEntity type, uint32_t address) override
    {
        return ScriptMemoryEntityHandle(type, address);
    }

    bool SetPosition(eReSAMPEntity type, int32_t handle, const float* position) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        if (!pEntity)
            return false;
        if (type == RESAMP_ENTITY_PED && ((CPed*)pEntity)->m_nPedFlags.bInVehicle && ((CPed*)pEntity)->m_pMyVehicle)
            pEntity = ((CPed*)pEntity)->m_pMyVehicle;
        CVector pos(position[0], position[1], position[2]);
        ((CPhysical*)pEntity)->Teleport(pos, false);
        CWorld::ClearSpaceForMissionEntity(pos, pEntity);
        return true;
    }

    float GetHeading(eReSAMPEntity type, int32_t handle) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        float heading = pEntity ? RADTODEG(pEntity->GetHeading()) : 0.0f;
        return heading < 0.0f ? heading + 360.0f : heading;
    }

    bool SetHeading(eReSAMPEntity type, int32_t handle, float heading) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        if (!pEntity)
            return false;
        if (type == RESAMP_ENTITY_PED)
        {
            ((CPed*)pEntity)->SetHeadingDeg(heading);
            return true;
        }
        CWorld::Remove(pEntity);
        pEntity->SetHeading(DEGTORAD(heading));
        pEntity->UpdateRwMatrix();
        pEntity->UpdateRwFrame();
        CWorld::Add(pEntity);
        return true;
    }

    bool GetVelocity(eReSAMPEntity type, int32_t handle, float* velocity) override
    {
        CPhysical* pEntity = (CPhysical*)PluginApiGetEntity(type, handle);
        if (!pEntity)
            return false;
        const CVector& speed = pEntity->GetMoveSpeed();
        velocity[0] = speed.x * TIMER_STEPS_PER_SECOND;
        velocity[1] = speed.y * TIMER_STEPS_PER_SECOND;
        velocity[2] = speed.z * TIMER_STEPS_PER_SECOND;
        return true;
    }

    bool SetVelocity(eReSAMPEntity type, int32_t handle, const float* velocity) override
    {
        CPhysical* pEntity = (CPhysical*)PluginApiGetEntity(type, handle);
        if (!pEntity)
            return false;
        pEntity->SetMoveSpeed(velocity[0] / TIMER_STEPS_PER_SECOND, velocity[1] / TIMER_STEPS_PER_SECOND, velocity[2] / TIMER_STEPS_PER_SECOND);
        return true;
    }

    int32_t GetModel(eReSAMPEntity type, int32_t handle) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        return pEntity ? pEntity->GetModelIndex() : -1;
    }

    bool IsVisible(eReSAMPEntity type, int32_t handle) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        return pEntity && pEntity->GetIsVisible();
    }

    bool SetVisible(eReSAMPEntity type, int32_t handle, bool visible) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        if (!pEntity)
            return false;
        // the camera sets the player's each frame
        if (pEntity == FindPlayerPed())
            gPlayerPedVisible = visible;
        pEntity->SetIsVisible(visible);
        return true;
    }

    bool IsOnScreen(eReSAMPEntity type, int32_t handle) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        return pEntity && pEntity->GetIsOnScreen();
    }

    bool HasCollision(eReSAMPEntity type, int32_t handle) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        return pEntity && pEntity->GetUsesCollision();
    }

    bool SetCollision(eReSAMPEntity type, int32_t handle, bool collision) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        if (pEntity)
            pEntity->SetUsesCollision(collision);
        return pEntity != NULL;
    }

    int32_t GetInterior(eReSAMPEntity type, int32_t handle) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        return pEntity ? pEntity->GetAreaCode() : -1;
    }

    bool SetInterior(eReSAMPEntity type, int32_t handle, int32_t interior) override
    {
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        if (pEntity)
            pEntity->SetAreaCode((uint8)interior);
        return pEntity != NULL;
    }

    int32_t CreateObject(int32_t model, const float* position, const float* rotation) override
    {
        if (!PluginApiIsGameLoaded() || IsValidPedModel(model) || IsValidVehicleModel(model) || !CPools::GetObjectPool().GetNoOfFreeSpaces() || !::LoadModel(model))
            return -1;
        CObject* pObject = CObject::CreateScriptObject(model, CVector(position[0], position[1], position[2]), CVector(rotation[0], rotation[1], rotation[2]), 0.0f);
        if (!pObject)
            return -1;
        pObject->SetAreaCode((uint8)CGame::currArea);
        int32 handle = CPools::GetObjectPool().GetIndex(pObject);
        PluginApiOwnEntity(RESAMP_ENTITY_OBJECT, handle);
        return handle;
    }

    bool Destroy(eReSAMPEntity type, int32_t handle) override
    {
        auto it = std::find(s_owned.begin(), s_owned.end(), std::make_pair(type, (int32)handle));
        if (it == s_owned.end())
            return false;
        s_owned.erase(it);
        CEntity* pEntity = PluginApiGetEntity(type, handle);
        if (!pEntity)
            return false;
        if (type == RESAMP_ENTITY_PED)
        {
            ((CPed*)pEntity)->RemoveFromVehicle();
            CPed::DestroyScriptActor((CPed*)pEntity);
        }
        else if (type == RESAMP_ENTITY_VEHICLE)
            CVehicle::DestroyScriptVehicle((CVehicle*)pEntity);
        else
            CObject::DestroyScriptObject((CObject*)pEntity);
        return true;
    }
};

static sRadarTrace* GetTrace(int32 blip)
{
    uint16 index = (uint16)blip;
    if (index >= NUM_RADAR_TRACES || !CRadar::ms_RadarTrace[index].nBlipDisplayFlag)
        return NULL;
    return &CRadar::ms_RadarTrace[index];
}

// the menu's map keeps its blip
static sRadarTrace* GetWaypointTrace()
{
    return FrontEndMenuManager.waypoint_blip ? GetTrace(FrontEndMenuManager.waypoint_blip) : NULL;
}

static bool MoveTrace(sRadarTrace* pTrace, const float* position)
{
    if (pTrace)
        pTrace->position = CVector(position[0], position[1], position[2]);
    return pTrace != NULL;
}

class CPluginWorld final : public IWorld
{
public:
    bool FindHit(const float* start, const float* end, uint32_t flags, ReSAMPHit* hit) override
    {
        CColPoint colPoint;
        CEntity* pEntity = NULL;
        if (!CWorld::ProcessLineOfSight(CVector(start[0], start[1], start[2]), CVector(end[0], end[1], end[2]), colPoint, pEntity, (flags & RESAMP_SIGHT_BUILDINGS) != 0,
                                        (flags & RESAMP_SIGHT_VEHICLES) != 0, (flags & RESAMP_SIGHT_PEDS) != 0, (flags & RESAMP_SIGHT_OBJECTS) != 0,
                                        (flags & RESAMP_SIGHT_DUMMIES) != 0, (flags & RESAMP_SIGHT_SEE_THROUGH) != 0, (flags & RESAMP_SIGHT_IGNORE_SOME_OBJECTS) != 0,
                                        (flags & RESAMP_SIGHT_SHOOT_THROUGH) != 0))
            return false;
        CVector pos = colPoint.GetPosition();
        CVector normal = colPoint.GetNormal();
        hit->position[0] = pos.x;
        hit->position[1] = pos.y;
        hit->position[2] = pos.z;
        hit->normal[0] = normal.x;
        hit->normal[1] = normal.y;
        hit->normal[2] = normal.z;
        hit->depth = colPoint.GetDepth();
        hit->surface = colPoint.GetSurfaceTypeB();
        hit->piece = colPoint.GetPieceTypeB();
        hit->light = colPoint.GetLightingB();
        hit->lineSurface = colPoint.GetSurfaceTypeA();
        hit->linePiece = colPoint.GetPieceTypeA();
        hit->lineLight = colPoint.GetDataA().m_lighting;
        hit->entityType = pEntity ? (eReSAMPEntity)pEntity->GetType() : RESAMP_ENTITY_NONE;
        hit->entityAddress = ScriptMemoryEntityAddress(pEntity);
        return true;
    }

    float GetGroundZ(float x, float y) override
    {
        return CWorld::FindGroundZForCoord(x, y);
    }

    bool GetWaypoint(float* position) override
    {
        sRadarTrace* pTrace = GetWaypointTrace();
        if (!pTrace)
            return false;
        position[0] = pTrace->position.x;
        position[1] = pTrace->position.y;
        position[2] = pTrace->position.z;
        return true;
    }

    bool MoveWaypoint(const float* position) override
    {
        return MoveTrace(GetWaypointTrace(), position);
    }

    bool SetWaypoint(const float* position) override
    {
        RemoveWaypoint();
        FrontEndMenuManager.waypoint_blip = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(position[0], position[1], position[2]), 0, BLIPDISPLAY_BLIPONLY, NULL);
        if (FrontEndMenuManager.waypoint_blip)
            CRadar::SetBlipSprite(FrontEndMenuManager.waypoint_blip, RADAR_SPRITE_WAYPOINT);
        return FrontEndMenuManager.waypoint_blip != 0;
    }

    bool RemoveWaypoint() override
    {
        bool bHad = FrontEndMenuManager.waypoint_blip != 0;
        if (bHad)
            CRadar::ClearBlip(FrontEndMenuManager.waypoint_blip);
        FrontEndMenuManager.waypoint_blip = 0;
        return bHad;
    }

    bool MoveBlip(int32_t blip, const float* position) override
    {
        return MoveTrace(GetTrace(blip), position);
    }

    void GetTime(int32_t* hour, int32_t* minute) override
    {
        *hour = CClock::GetGameClockHours();
        *minute = CClock::GetGameClockMinutes();
    }

    void SetTime(int32_t hour, int32_t minute) override
    {
        if (hour < 0 || hour > 23 || minute < 0 || minute > 59)
            return;
        CClock::SetGameClock((uint8)hour, (uint8)minute, 0);
        // a stopped clock is held there each frame
        if (pNetGame)
        {
            pNetGame->GetSettings()->byteWorldTime_Hour = (uint8)hour;
            pNetGame->GetSettings()->byteWorldTime_Minute = (uint8)minute;
        }
    }

    int32_t GetWeather() override
    {
        return CWeather::NewWeatherType;
    }

    void SetWeather(int32_t weather, bool atOnce) override
    {
        if (weather < 0 || weather > 255)
            return;
        if (atOnce)
            CWeather::ForceWeatherNow((int16)weather);
        else
            CWeather::ForceWeather((int16)weather);
    }

    float GetGravity() override
    {
        return PHYSICAL_GRAVITY;
    }

    void SetGravity(float gravity) override
    {
        PHYSICAL_GRAVITY = gravity;
    }

    float GetTimeScale() override
    {
        return CTimer::GetTimeScale();
    }

    void SetTimeScale(float scale) override
    {
        CTimer::SetTimeScale(MAX(scale, 0.0f));
    }

    int32_t GetInterior() override
    {
        return CGame::currArea;
    }

    void SetInterior(int32_t interior) override
    {
        if (interior < 0 || interior > 255 || !PluginApiIsGameLoaded())
            return;
        CGame::currArea = interior;
        CStreaming::RemoveBuildingsNotInArea(interior);
        FindPlayerPed()->SetAreaCode((uint8)interior);
    }

    bool AddExplosion(eReSAMPExplosion type, const float* position, bool sound, bool damage, float shake) override
    {
        if (type < 0 || type >= (int32)EXP_LAST_EXPLOSIONTYPE || !PluginApiIsGameLoaded())
            return false;
        return CExplosion::AddExplosion(NULL, NULL, (eExplosionType)type, CVector(position[0], position[1], position[2]), 0, sound, shake < 0.0f ? -1.0f : shake, !damage);
    }

    bool LoadModel(int32_t model) override
    {
        return ::LoadModel(model);
    }

    bool IsModelLoaded(int32_t model) override
    {
        return model >= 0 && model < NUM_STOCK_MODEL_INFOS && CStreaming::HasModelLoaded(model);
    }

    void ReleaseModel(int32_t model) override
    {
        if (model >= 0 && model < NUM_STOCK_MODEL_INFOS && CModelInfo::GetModelInfo(model))
            CStreaming::SetMissionDoesntRequireModel(model);
    }
};

IEntities* PluginApiGetEntities()
{
    static CPluginEntities s_entities;
    return &s_entities;
}

IWorld* PluginApiGetWorld()
{
    static CPluginWorld s_world;
    return &s_world;
}
