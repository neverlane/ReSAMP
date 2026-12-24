// the game natives that aren't script commands: quaternions, the pools' entities, the map's waypoint, line of sight
#include "LuaNatives.h"
#include "LuaScript.h"

#include <unordered_map>

#include <algorithm>
#include <math.h>
#include <string.h>

static float CheckFloat(lua_State* L, int index)
{
    return (float)luaL_checknumber(L, index);
}

static bool OptBool(lua_State* L, int index, bool bDefault)
{
    return lua_isnoneornil(L, index) ? bDefault : lua_toboolean(L, index) != 0;
}

static void CheckVector(lua_State* L, int index, float* vec)
{
    for (int i = 0; i < 3; i++)
        vec[i] = CheckFloat(L, index + i);
}

// a missing z is 0
static void CheckPosition(lua_State* L, int index, float* pos)
{
    pos[0] = CheckFloat(L, index);
    pos[1] = CheckFloat(L, index + 1);
    pos[2] = (float)luaL_optnumber(L, index + 2, 0.0);
}

// ---- quaternions ----

// w, x, y, z of the rows right, front, up
static int convertMatrixToQuaternion(lua_State* L)
{
    float m[9];
    for (int i = 0; i < 9; i++)
        m[i] = CheckFloat(L, i + 1);
    lua_pushnumber(L, 0.5f * sqrtf(std::max(0.0f, 1.0f + m[0] + m[4] + m[8])));
    lua_pushnumber(L, copysignf(0.5f * sqrtf(std::max(0.0f, 1.0f + m[0] - m[4] - m[8])), m[7] - m[5]));
    lua_pushnumber(L, copysignf(0.5f * sqrtf(std::max(0.0f, 1.0f - m[0] + m[4] - m[8])), m[2] - m[6]));
    lua_pushnumber(L, copysignf(0.5f * sqrtf(std::max(0.0f, 1.0f - m[0] - m[4] + m[8])), m[3] - m[1]));
    return 4;
}

static int convertQuaternionToMatrix(lua_State* L)
{
    float w = CheckFloat(L, 1), x = CheckFloat(L, 2), y = CheckFloat(L, 3), z = CheckFloat(L, 4);
    float m[9] = {
        w * w + x * x - y * y - z * z, 2.0f * (x * y - w * z), 2.0f * (x * z + w * y), 2.0f * (x * y + w * z),        w * w - x * x + y * y - z * z,
        2.0f * (y * z - w * x),        2.0f * (x * z - w * y), 2.0f * (y * z + w * x), w * w - x * x - y * y + z * z,
    };
    for (float value : m)
        lua_pushnumber(L, value);
    return 9;
}

// x, y, z, w; zeros for a bad handle
template <eReSAMPEntity TYPE>
static int GetQuaternion(lua_State* L)
{
    float quat[4] = {};
    g_resamp->GetEntities()->GetQuaternion(TYPE, (int32)luaL_checkinteger(L, 1), quat);
    for (float value : quat)
        lua_pushnumber(L, value);
    return 4;
}

template <eReSAMPEntity TYPE>
static int SetQuaternion(lua_State* L)
{
    int32 handle = (int32)luaL_checkinteger(L, 1);
    // a bad handle's arguments aren't looked at
    if (!g_resamp->GetEntities()->GetFlags(TYPE, handle))
        return 0;
    float quat[4] = {CheckFloat(L, 2), CheckFloat(L, 3), CheckFloat(L, 4), CheckFloat(L, 5)};
    g_resamp->GetEntities()->SetQuaternion(TYPE, handle, quat);
    return 0;
}

// ---- the pools ----

template <eReSAMPEntity TYPE>
static int PushHandles(lua_State* L)
{
    IEntities* pEntities = g_resamp->GetEntities();
    lua_newtable(L);
    int n = 0;
    int32 numSlots = pEntities->GetNumSlots(TYPE);
    for (int32 i = 0; i < numSlots; i++)
    {
        int32 handle = pEntities->GetHandle(TYPE, i);
        // what's fading out is left out
        if (handle == -1 || (pEntities->GetFlags(TYPE, handle) & RESAMP_ENTITY_FADING_OUT))
            continue;
        lua_pushinteger(L, handle);
        lua_rawseti(L, -2, ++n);
    }
    return 1;
}

// each script's next slot of each search
enum
{
    SEARCH_CHARS,
    SEARCH_OBJECTS,
    SEARCH_VEHICLES,
    NUM_SEARCHES
};

struct SSphereSearch
{
    int32 next[NUM_SEARCHES] = {};
};

static std::unordered_map<int32_t, SSphereSearch> ms_searches;

// from the script's last find on (the pool's start unless findNext), the next entity in the sphere that has none of the
// flags in skip; none starts the next search over
static int FindInSphere(lua_State* L, eReSAMPEntity type, int search, uint32 skip)
{
    IEntities* pEntities = g_resamp->GetEntities();
    float centre[3];
    CheckVector(L, 1, centre);
    float radius = CheckFloat(L, 4);
    CLuaScript* pScript = CLuaScript::FromState(L);
    int32& next = ms_searches[pScript ? pScript->m_id : 0].next[search];
    if (!lua_toboolean(L, 5))
        next = 0;
    int32 player = type == RESAMP_ENTITY_PED ? pEntities->GetPlayerPed() : -1;
    int32 numSlots = pEntities->GetNumSlots(type);
    while (next < numSlots)
    {
        int32 handle = pEntities->GetHandle(type, next++);
        if (handle == -1 || handle == player)
            continue;
        uint32 flags = pEntities->GetFlags(type, handle);
        float pos[3];
        if (!(flags & RESAMP_ENTITY_IN_WORLD) || (flags & (skip | RESAMP_ENTITY_FADING_OUT)) || !pEntities->GetPosition(type, handle, pos))
            continue;
        float x = pos[0] - centre[0], y = pos[1] - centre[1], z = pos[2] - centre[2];
        if (sqrtf(x * x + y * y + z * z) > radius)
            continue;
        lua_pushboolean(L, true);
        lua_pushinteger(L, handle);
        return 2;
    }
    next = 0;
    lua_pushboolean(L, false);
    lua_pushinteger(L, -1);
    return 2;
}

static int findAllRandomCharsInSphere(lua_State* L)
{
    return FindInSphere(L, RESAMP_ENTITY_PED, SEARCH_CHARS, lua_toboolean(L, 6) ? RESAMP_ENTITY_DEAD : 0);
}

static int findAllRandomVehiclesInSphere(lua_State* L)
{
    return FindInSphere(L, RESAMP_ENTITY_VEHICLE, SEARCH_VEHICLES, lua_toboolean(L, 6) ? RESAMP_ENTITY_DEAD : 0);
}

static int findAllRandomObjectsInSphere(lua_State* L)
{
    return FindInSphere(L, RESAMP_ENTITY_OBJECT, SEARCH_OBJECTS, 0);
}

// the first vehicle and other ped the ped's scanners have
static int storeClosestEntities(lua_State* L)
{
    int32 ped = (int32)luaL_checkinteger(L, 1);
    lua_pushinteger(L, g_resamp->GetEntities()->GetClosest(ped, RESAMP_ENTITY_VEHICLE));
    lua_pushinteger(L, g_resamp->GetEntities()->GetClosest(ped, RESAMP_ENTITY_PED));
    return 2;
}

// ---- vehicles ----

static int getCarCurrentGear(lua_State* L)
{
    lua_pushinteger(L, g_resamp->GetEntities()->GetGear((int32)luaL_checkinteger(L, 1)));
    return 1;
}

static int getCarNumberOfGears(lua_State* L)
{
    lua_pushinteger(L, g_resamp->GetEntities()->GetNumGears((int32)luaL_checkinteger(L, 1)));
    return 1;
}

template <uint32 FLAG>
static int HasVehicleFlag(lua_State* L)
{
    lua_pushboolean(L, (g_resamp->GetEntities()->GetFlags(RESAMP_ENTITY_VEHICLE, (int32)luaL_checkinteger(L, 1)) & FLAG) != 0);
    return 1;
}

static int switchCarEngine(lua_State* L)
{
    g_resamp->GetEntities()->SetEngineOn((int32)luaL_checkinteger(L, 1), lua_toboolean(L, 2) != 0);
    return 0;
}

// ---- the map's waypoint and blips ----

// the ground under it, and whether it's anywhere
static int getTargetBlipCoordinates(lua_State* L)
{
    float pos[3] = {};
    if (g_resamp->GetWorld()->GetWaypoint(pos))
        pos[2] = g_resamp->GetWorld()->GetGroundZ(pos[0], pos[1]);
    lua_pushboolean(L, pos[0] != 0.0f || pos[1] != 0.0f || pos[2] != 0.0f);
    for (float value : pos)
        lua_pushnumber(L, value);
    return 4;
}

static int setTargetBlipCoordinates(lua_State* L)
{
    float pos[3];
    CheckPosition(L, 1, pos);
    lua_pushboolean(L, g_resamp->GetWorld()->MoveWaypoint(pos));
    return 1;
}

static int setBlipCoordinates(lua_State* L)
{
    int32 blip = (int32)luaL_checkinteger(L, 1);
    float pos[3];
    CheckPosition(L, 2, pos);
    lua_pushboolean(L, g_resamp->GetWorld()->MoveBlip(blip, pos));
    return 1;
}

static int removeWaypoint(lua_State* L)
{
    lua_pushboolean(L, g_resamp->GetWorld()->RemoveWaypoint());
    return 1;
}

static int placeWaypoint(lua_State* L)
{
    float pos[3];
    CheckPosition(L, 1, pos);
    lua_pushboolean(L, g_resamp->GetWorld()->SetWaypoint(pos));
    return 1;
}

// ---- line of sight ----

static void PushVector(lua_State* L, const float* vec)
{
    lua_createtable(L, 3, 0);
    for (int i = 0; i < 3; i++)
    {
        lua_pushnumber(L, vec[i]);
        lua_rawseti(L, -2, i + 1);
    }
}

static int processLineOfSight(lua_State* L)
{
    float start[3], end[3];
    CheckVector(L, 1, start);
    CheckVector(L, 4, end);
    // the arguments from the 7th on, buildings alone by default
    static const uint32 sights[] = {
        RESAMP_SIGHT_BUILDINGS,           RESAMP_SIGHT_VEHICLES,     RESAMP_SIGHT_PEDS, RESAMP_SIGHT_OBJECTS, RESAMP_SIGHT_DUMMIES, RESAMP_SIGHT_SEE_THROUGH,
        RESAMP_SIGHT_IGNORE_SOME_OBJECTS, RESAMP_SIGHT_SHOOT_THROUGH};
    uint32 flags = 0;
    for (int i = 0; i < 8; i++)
        if (OptBool(L, 7 + i, i == 0))
            flags |= sights[i];
    ReSAMPHit hit;
    if (!g_resamp->GetWorld()->FindHit(start, end, flags, &hit))
    {
        lua_pushboolean(L, false);
        lua_pushnil(L);
        return 2;
    }
    lua_pushboolean(L, true);
    lua_createtable(L, 0, 7);
    PushVector(L, hit.position);
    lua_setfield(L, -2, "pos");
    PushVector(L, hit.normal);
    lua_setfield(L, -2, "normal");
    lua_pushinteger(L, hit.surface);
    lua_setfield(L, -2, "surfaceType");
    lua_pushinteger(L, hit.piece);
    lua_setfield(L, -2, "pieceType");
    lua_pushnumber(L, hit.depth);
    lua_setfield(L, -2, "depth");
    // cleo's stand-in pointer, 0 for a building
    lua_pushnumber(L, hit.entityAddress);
    lua_setfield(L, -2, "entity");
    lua_pushinteger(L, hit.entityType);
    lua_setfield(L, -2, "entityType");
    return 2;
}

// ---- gxt ----

static uint32 ms_nextGxtKey;

// 7 base 32 digits, a counter's
static void MakeFreeGxtKey(char* key)
{
    memset(key, '0', 7);
    key[7] = '\0';
    uint32 n = ms_nextGxtKey++;
    for (int i = 6; i >= 0; i--)
    {
        uint32 digit = n & 31;
        key[i] = (char)(digit < 10 ? '0' + digit : 'A' + digit - 10);
        if (n < 32)
            break;
        n >>= 5;
    }
}

static int getFreeGxtKey(lua_State* L)
{
    char key[8];
    MakeFreeGxtKey(key);
    lua_pushstring(L, key);
    return 1;
}

static int setFreeGxtEntry(lua_State* L)
{
    char key[8];
    MakeFreeGxtKey(key);
    g_resamp->GetText()->SetGameText(key, luaL_checkstring(L, 1));
    lua_pushstring(L, key);
    return 1;
}

static int getGxtText(lua_State* L)
{
    lua_pushstring(L, g_resamp->GetText()->GetGameText(luaL_checkstring(L, 1)));
    return 1;
}

void ReleaseGameNatives(CLuaScript* pScript)
{
    ms_searches.erase(pScript->m_id);
}

void RegisterGameNatives(lua_State* L)
{
    static const luaL_Reg natives[] = {
        {"convertMatrixToQuaternion", convertMatrixToQuaternion},
        {"convertQuaternionToMatrix", convertQuaternionToMatrix},
        {"getCharQuaternion", GetQuaternion<RESAMP_ENTITY_PED>},
        {"getVehicleQuaternion", GetQuaternion<RESAMP_ENTITY_VEHICLE>},
        {"getObjectQuaternion", GetQuaternion<RESAMP_ENTITY_OBJECT>},
        {"setCharQuaternion", SetQuaternion<RESAMP_ENTITY_PED>},
        {"setVehicleQuaternion", SetQuaternion<RESAMP_ENTITY_VEHICLE>},
        {"setObjectQuaternion", SetQuaternion<RESAMP_ENTITY_OBJECT>},
        {"getAllChars", PushHandles<RESAMP_ENTITY_PED>},
        {"getAllVehicles", PushHandles<RESAMP_ENTITY_VEHICLE>},
        {"getAllObjects", PushHandles<RESAMP_ENTITY_OBJECT>},
        {"findAllRandomCharsInSphere", findAllRandomCharsInSphere},
        {"findAllRandomVehiclesInSphere", findAllRandomVehiclesInSphere},
        {"findAllRandomObjectsInSphere", findAllRandomObjectsInSphere},
        {"storeClosestEntities", storeClosestEntities},
        {"getCarCurrentGear", getCarCurrentGear},
        {"getCarNumberOfGears", getCarNumberOfGears},
        {"isCarEngineOn", HasVehicleFlag<RESAMP_ENTITY_ENGINE_ON>},
        {"isCarSirenOn", HasVehicleFlag<RESAMP_ENTITY_SIREN_ON>},
        {"switchCarEngine", switchCarEngine},
        {"getTargetBlipCoordinates", getTargetBlipCoordinates},
        {"setTargetBlipCoordinates", setTargetBlipCoordinates},
        {"setBlipCoordinates", setBlipCoordinates},
        {"placeWaypoint", placeWaypoint},
        {"removeWaypoint", removeWaypoint},
        {"processLineOfSight", processLineOfSight},
        {"getFreeGxtKey", getFreeGxtKey},
        {"setFreeGxtEntry", setFreeGxtEntry},
        {"getGxtText", getGxtText},
    };
    for (const luaL_Reg& reg : natives)
    {
        lua_pushcfunction(L, reg.func);
        lua_setglobal(L, reg.name);
    }
}
