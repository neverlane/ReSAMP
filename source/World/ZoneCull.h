#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

// the attribute zones' flags (cull.ipl's flags column); 0x20 has no known user
#define ATTRZONE_CAMCLOSEIN 0x1
#define ATTRZONE_STAIRS 0x2
#define ATTRZONE_1STPERSON 0x4
#define ATTRZONE_NORAIN 0x8
#define ATTRZONE_NOPOLICE 0x10
#define ATTRZONE_LOADCOLLISION 0x40
#define ATTRZONE_TUNNELTRANSITION 0x80 // the outside is drawn too
#define ATTRZONE_POLICEABANDONCARS 0x100
#define ATTRZONE_INROOMFORAUDIO 0x200
#define ATTRZONE_FEWERPEDS 0x400
#define ATTRZONE_TUNNEL 0x800
#define ATTRZONE_MILITARYZONE 0x1000 // the player gets five stars
#define ATTRZONE_INTUNNELNESS 0x2000 // CWeather::UpdateInTunnelness darkens the camera's view
#define ATTRZONE_EXTRAAIRRESISTANCE 0x4000
#define ATTRZONE_FEWERCARS 0x8000

// CCullZones' zone arrays
#define NUM_ATTRIBUTE_ZONES 1300
#define NUM_TUNNEL_ATTRIBUTE_ZONES 40
#define NUM_MIRROR_ATTRIBUTE_ZONES 72
// CMirrorAttributeZone::MirrorNormalX/Y/Z: the normal's components in hundredths, in an int8 each
#define MIRROR_NORMAL_SCALE 100.0f

class CZoneDef
{
public:
    int16 CornerX;
    int16 CornerY;
    int16 Vec1X;
    int16 Vec1Y;
    int16 Vec2X;
    int16 Vec2Y;
    int16 MinZ;
    int16 MaxZ;

    bool IsPointWithin(CVector TestCoors);
    CVector FindCenter();
    void FindBoundingBox(CVector* pMin, CVector* pMax);
};

class CAttributeZone
{
public:
    CZoneDef ZoneDef;
    int16 Flags;
};

// CMirrorAttributeZone::Flags' and CMirrors::MirrorFlags' bits
enum
{
    MIRROR_FLAGS_NONE,
    MIRROR_FLAGS_MIRROR,
    MIRROR_FLAGS_SCREENS_1,
    MIRROR_FLAGS_SCREENS_2 = 4,
    MIRROR_FLAGS_SCREENS_3 = 8,
    MIRROR_FLAGS_SCREENS_4 = 16,
    MIRROR_FLAGS_SCREENS_5 = 32,
    MIRROR_FLAGS_SCREENS_6 = 64,
};

class CMirrorAttributeZone
{
public:
    CZoneDef ZoneDef;
    float MirrorV;
    int8 MirrorNormalX;
    int8 MirrorNormalY;
    int8 MirrorNormalZ;
    int8 Flags;
};

class CCullZones
{
public:
    static int32 NumAttributeZones;
    static int32 NumMirrorAttributeZones;
    static int32 NumTunnelAttributeZones;
    static int32 CurrentFlags_Camera;
    static int32 CurrentFlags_Player;
    static bool bMilitaryZonesDisabled;
    static CAttributeZone aAttributeZones[NUM_ATTRIBUTE_ZONES];
    static CAttributeZone aTunnelAttributeZones[NUM_TUNNEL_ATTRIBUTE_ZONES];
    static CMirrorAttributeZone aMirrorAttributeZones[NUM_MIRROR_ATTRIBUTE_ZONES];

    static void Init();
    static void Update();
    static int32 FindAttributesForCoors(CVector TestCoors);
    static int32 FindTunnelAttributesForCoors(CVector TestCoors);
    static CMirrorAttributeZone* FindMirrorAttributesForCoors(CVector TestCoors);
    static CAttributeZone* FindZoneWithStairsAttributeForPlayer();
    static void AddCullZone(const CVector& posn, float ArgVec1X, float ArgVec1Y, float ArgMinZ, float ArgVec2X, float ArgVec2Y, float ArgMaxZ, uint16 ArgFlags,
                            int16 ArgWantedLevelDrop);
    static void AddMirrorAttributeZone(const CVector& posn, float ArgVec1X, float ArgVec1Y, float ArgMinZ, float ArgVec2X, float ArgVec2Y, float ArgMaxZ, uint16 ArgFlags,
                                       float ArgMirrorV, float ArgMirrorNormalX, float ArgMirrorNormalY, float ArgMirrorNormalZ);
    static void AddTunnelAttributeZone(const CVector& posn, float ArgVec1X, float ArgVec1Y, float ArgMinZ, float ArgVec2X, float ArgVec2Y, float ArgMaxZ, uint16 ArgFlags);
    static bool CamCloseInForPlayer();
    static bool CamStairsForPlayer();
    static bool Cam1stPersonForPlayer();
    static bool CamNoRain();
    static bool PlayerNoRain();
    static bool DoExtraAirResistanceForPlayer();
};
