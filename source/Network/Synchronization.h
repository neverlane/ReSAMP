#pragma once

#include "../Core/Maths/GameQuaternion.h"
#include "../Core/Maths/Vector.h"

#include <cmath>

// wire layouts must stay byte-identical to sa-mp 0.3.7

// CVector is three packed floats inside every sync record
static_assert(sizeof(CVector) == 12, "CVector wire size");

// a nan or inf from the network is never valid, whatever packet or rpc it came in
inline bool IsFinite(float f)
{
    return std::isfinite(f);
}

inline bool IsFinite(const CVector& v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

inline bool IsFinite(const CGameQuaternion& q)
{
    return std::isfinite(q.w) && std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z);
}

template <typename T, typename... Rest>
inline bool IsFinite(const T& first, const Rest&... rest)
{
    return IsFinite(first) && IsFinite(rest...);
}

#pragma pack(push, 1)

// packet ids (raknet user packets)
enum
{
    ID_NET_AUTH_KEY = 12,
    ID_NET_TIMESTAMP = 40,
    ID_NET_VEHICLE_SYNC = 200,
    ID_NET_RCON_COMMAND = 201,
    ID_NET_RCON_RESPONCE = 202,
    ID_NET_AIM_SYNC = 203,
    ID_NET_WEAPONS_UPDATE = 204,
    ID_NET_STATS_UPDATE = 205,
    ID_NET_BULLET_SYNC = 206,
    ID_NET_PLAYER_SYNC = 207,
    ID_NET_MARKERS_SYNC = 208,
    ID_NET_UNOCCUPIED_SYNC = 209,
    ID_NET_TRAILER_SYNC = 210,
    ID_NET_PASSENGER_SYNC = 211,
    ID_NET_SPECTATOR_SYNC = 212,
};

// player states
enum
{
    PLAYER_STATE_NONE = 0,
    PLAYER_STATE_ONFOOT = 1,
    PLAYER_STATE_DRIVER = 2,
    PLAYER_STATE_PASSENGER = 3,
    PLAYER_STATE_EXIT_VEHICLE = 4,
    PLAYER_STATE_ENTER_VEHICLE_DRIVER = 5,
    PLAYER_STATE_ENTER_VEHICLE_PASSENGER = 6,
    PLAYER_STATE_WASTED = 7,
    PLAYER_STATE_SPAWNED = 8,
    PLAYER_STATE_SPECTATING = 9,
};

// special actions
enum
{
    SPECIAL_ACTION_NONE = 0,
    SPECIAL_ACTION_DUCK = 1,
    SPECIAL_ACTION_USEJETPACK = 2,
    SPECIAL_ACTION_ENTER_VEHICLE = 3,
    SPECIAL_ACTION_EXIT_VEHICLE = 4,
    SPECIAL_ACTION_DANCE1 = 5,
    SPECIAL_ACTION_DANCE2 = 6,
    SPECIAL_ACTION_DANCE3 = 7,
    SPECIAL_ACTION_DANCE4 = 8,
    SPECIAL_ACTION_HANDSUP = 10,
    SPECIAL_ACTION_USECELLPHONE = 11,
    SPECIAL_ACTION_SITTING = 12,
    SPECIAL_ACTION_STOPUSECELLPHONE = 13,
    SPECIAL_ACTION_DRINK_BEER = 20,
    SPECIAL_ACTION_SMOKE_CIGGY = 21,
    SPECIAL_ACTION_DRINK_WINE = 22,
    SPECIAL_ACTION_DRINK_SPRUNK = 23,
    SPECIAL_ACTION_CUFFED = 24,
    SPECIAL_ACTION_CARRY = 25,
    SPECIAL_ACTION_URINATE = 68,
};

struct ONFOOT_SYNC_DATA
{
    uint16_t lrAnalog, udAnalog, wKeys;
    CVector vecPos;
    CGameQuaternion quat;
    uint8_t byteHealth, byteArmour;
    uint8_t byteCurrentWeapon; // low 6 bits weapon, high 2 bits key bits
    uint8_t byteSpecialAction;
    CVector vecMoveSpeed, vecSurfOffsets;
    uint16_t wSurfInfo;
    uint32_t iCurrentAnimationID; // low word anim id, high word flags
};

struct INCAR_SYNC_DATA
{
    uint16_t VehicleID, lrAnalog, udAnalog, wKeys;
    CGameQuaternion quat;
    CVector vecPos, vecMoveSpeed;
    float fCarHealth;
    uint8_t bytePlayerHealth, bytePlayerArmour;
    uint8_t byteCurrentWeapon;
    uint8_t byteSirenOn, byteLandingGearState;
    uint16_t TrailerID;
    uint32_t fTrainSpeed; // float bits for trains, bike lean / hydra thrust otherwise
};

// sa-mp packs zoom and weapon state by hand (zoom & 0x3f, weapon << 6), no bitfields on the wire
#define AIM_ZOOM_MASK 0x3F
#define AIM_WEAPONSTATE_SHIFT 6

struct AIM_SYNC_DATA
{
    uint8_t byteCamMode;
    CVector vecAimf1;
    CVector vecAimPos;
    float fAimZ;
    uint8_t byteZoomWeaponState; // bits 0-5 camera extended zoom, bits 6-7 weapon state
    uint8_t aspect_ratio;

    uint8_t GetCamExtZoom() const
    {
        return (uint8_t)(byteZoomWeaponState & AIM_ZOOM_MASK);
    }
    uint8_t GetWeaponState() const
    {
        return (uint8_t)(byteZoomWeaponState >> AIM_WEAPONSTATE_SHIFT);
    }
    void SetCamExtZoom(uint8_t zoom)
    {
        byteZoomWeaponState = (uint8_t)((byteZoomWeaponState & ~AIM_ZOOM_MASK) | (zoom & AIM_ZOOM_MASK));
    }
    void SetWeaponState(uint8_t state)
    {
        byteZoomWeaponState = (uint8_t)((byteZoomWeaponState & AIM_ZOOM_MASK) | ((state & 3) << AIM_WEAPONSTATE_SHIFT));
    }
};

struct TRAILER_SYNC_DATA
{
    uint16_t trailerID;
    CVector vecPos;
    CGameQuaternion quat;
    CVector vecMoveSpeed, vecTurnSpeed;
};

// sa-mp: seat & 0x3f, drive-by 0x40, cuffed 0x80
#define PASSENGER_SEAT_MASK 0x3F
#define PASSENGER_DRIVEBY_BIT 0x40
#define PASSENGER_CUFFED_BIT 0x80

struct PASSENGER_SYNC_DATA
{
    uint16_t VehicleID;
    uint8_t byteSeatFlags; // bits 0-5 seat, bit 6 drive-by, bit 7 cuffed
    uint8_t byteCurrentWeapon, bytePlayerHealth, bytePlayerArmour;
    uint16_t lrAnalog, udAnalog, wKeys;
    CVector vecPos;

    uint8_t GetSeatID() const
    {
        return (uint8_t)(byteSeatFlags & PASSENGER_SEAT_MASK);
    }
    bool GetDriveBy() const
    {
        return (byteSeatFlags & PASSENGER_DRIVEBY_BIT) != 0;
    }
    bool GetCuffed() const
    {
        return (byteSeatFlags & PASSENGER_CUFFED_BIT) != 0;
    }
    void SetSeatFlags(uint8_t seat, bool driveBy, bool cuffed)
    {
        byteSeatFlags = (uint8_t)((seat & PASSENGER_SEAT_MASK) | (driveBy ? PASSENGER_DRIVEBY_BIT : 0) | (cuffed ? PASSENGER_CUFFED_BIT : 0));
    }
};

struct UNOCCUPIED_SYNC_DATA
{
    uint16_t VehicleID;
    uint8_t byteSeatID;
    CVector vecRoll, vecDirection, vecPos, vecMoveSpeed, vecTurnSpeed;
    float fHealth;
};

struct BULLET_SYNC_DATA
{
    uint8_t byteHitType;
    uint16_t wHitID;
    CVector vecOrigin, vecHitPos, vecOffsets;
    uint8_t byteWeaponID;
};

struct SPECTATOR_SYNC_DATA
{
    uint16_t lrAnalog, udAnalog, wKeys;
    CVector vecPos;
};

// bullet hit types
enum
{
    BULLET_HIT_TYPE_NONE = 0,
    BULLET_HIT_TYPE_PLAYER = 1,
    BULLET_HIT_TYPE_VEHICLE = 2,
    BULLET_HIT_TYPE_OBJECT = 3,
    BULLET_HIT_TYPE_PLAYER_OBJECT = 4,
};

#pragma pack(pop)

static_assert(sizeof(CGameQuaternion) == 16, "CGameQuaternion wire size");

static_assert(sizeof(ONFOOT_SYNC_DATA) == 68, "ONFOOT_SYNC_DATA wire size");

static_assert(sizeof(INCAR_SYNC_DATA) == 63, "INCAR_SYNC_DATA wire size");

static_assert(sizeof(AIM_SYNC_DATA) == 31, "AIM_SYNC_DATA wire size");

static_assert(sizeof(TRAILER_SYNC_DATA) == 54, "TRAILER_SYNC_DATA wire size");

static_assert(sizeof(PASSENGER_SYNC_DATA) == 24, "PASSENGER_SYNC_DATA wire size");

static_assert(sizeof(UNOCCUPIED_SYNC_DATA) == 67, "UNOCCUPIED_SYNC_DATA wire size");

static_assert(sizeof(BULLET_SYNC_DATA) == 40, "BULLET_SYNC_DATA wire size");

static_assert(sizeof(SPECTATOR_SYNC_DATA) == 18, "SPECTATOR_SYNC_DATA wire size");
