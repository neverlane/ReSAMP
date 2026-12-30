#include "ZoneCull.h"

#include "../Core/FileMgr.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/HandlingMgr.h"
#include "Camera/Camera.h"

#include <tracy/Tracy.hpp>

bool CCullZones::bMilitaryZonesDisabled;
int32 CCullZones::NumAttributeZones;
int32 CCullZones::NumMirrorAttributeZones;
int32 CCullZones::NumTunnelAttributeZones;
int32 CCullZones::CurrentFlags_Camera;
int32 CCullZones::CurrentFlags_Player;
CAttributeZone CCullZones::aAttributeZones[NUM_ATTRIBUTE_ZONES];
CAttributeZone CCullZones::aTunnelAttributeZones[NUM_TUNNEL_ATTRIBUTE_ZONES];
CMirrorAttributeZone CCullZones::aMirrorAttributeZones[NUM_MIRROR_ATTRIBUTE_ZONES];

void CCullZones::Init()
{
    NumAttributeZones = 0;

    CurrentFlags_Camera = CurrentFlags_Player = 0;
}

CVector CZoneDef::FindCenter()
{
    return CVector(CornerX + Vec1X * 0.5f + Vec2X * 0.5f, CornerY + Vec1Y * 0.5f + Vec2Y * 0.5f, (MinZ + MaxZ) * 0.5f);
}

void CZoneDef::FindBoundingBox(CVector* pMin, CVector* pMax)
{
    pMin->x = CornerX + MIN(Vec1X, 0) + MIN(Vec2X, 0);
    pMax->x = CornerX + MAX(Vec1X, 0) + MAX(Vec2X, 0);
    pMin->y = CornerY + MIN(Vec1Y, 0) + MIN(Vec2Y, 0);
    pMax->y = CornerY + MAX(Vec1Y, 0) + MAX(Vec2Y, 0);
    pMin->z = MinZ;
    pMax->z = MaxZ;
}

bool CZoneDef::IsPointWithin(CVector TestCoors)
{
    if (TestCoors.z > MinZ && TestCoors.z < MaxZ)
    {
        float TestX = TestCoors.x - CornerX;
        float TestY = TestCoors.y - CornerY;
        float DotPr1 = TestX * Vec1X + TestY * Vec1Y;

        if (DotPr1 >= 0.0f && DotPr1 <= Vec1X * Vec1X + Vec1Y * Vec1Y)
        {
            float DotPr2 = TestX * Vec2X + TestY * Vec2Y;

            if (DotPr2 >= 0.0f && DotPr2 <= Vec2X * Vec2X + Vec2Y * Vec2Y)
            {
                return true;
            }
        }
    }

    return false;
}

int32 CCullZones::FindAttributesForCoors(CVector TestCoors)
{
    int32 Zone;
    int32 Flags = 0;

    for (Zone = 0; Zone < NumAttributeZones; Zone++)
    {
        if (aAttributeZones[Zone].ZoneDef.IsPointWithin(TestCoors))
        {
            Flags |= aAttributeZones[Zone].Flags;
        }
    }

    return Flags;
}

int32 CCullZones::FindTunnelAttributesForCoors(CVector TestCoors)
{
    ZoneScopedN("CCullZones::FindTunnelAttributesForCoors");
    int32 Zone;
    int32 Flags = 0;

    for (Zone = 0; Zone < NumTunnelAttributeZones; Zone++)
    {
        if (aTunnelAttributeZones[Zone].ZoneDef.IsPointWithin(TestCoors))
        {
            Flags |= aTunnelAttributeZones[Zone].Flags;
        }
    }

    return Flags;
}

CMirrorAttributeZone* CCullZones::FindMirrorAttributesForCoors(CVector TestCoors)
{
    for (int32 Zone = 0; Zone < NumMirrorAttributeZones; Zone++)
    {
        if (aMirrorAttributeZones[Zone].ZoneDef.IsPointWithin(TestCoors))
        {
            return &aMirrorAttributeZones[Zone];
        }
    }

    return NULL;
}

CAttributeZone* CCullZones::FindZoneWithStairsAttributeForPlayer()
{
    int32 Zone;
    CVector TestCoors = FindPlayerCoors();

    for (Zone = 0; Zone < NumAttributeZones; Zone++)
    {
        if ((aAttributeZones[Zone].Flags & ATTRZONE_STAIRS) && aAttributeZones[Zone].ZoneDef.IsPointWithin(TestCoors))
        {
            return &aAttributeZones[Zone];
        }
    }

    return NULL;
}

void CCullZones::AddTunnelAttributeZone(const CVector& posn, float ArgVec1X, float ArgVec1Y, float ArgMinZ, float ArgVec2X, float ArgVec2Y, float ArgMaxZ, uint16 ArgFlags)
{
    if (NumTunnelAttributeZones >= NUM_TUNNEL_ATTRIBUTE_ZONES)
    {
        CFileMgr::LogError("the map has more than %d tunnel zones, the rest is left out", NUM_TUNNEL_ATTRIBUTE_ZONES);
        return;
    }

    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.CornerX = posn.x - ArgVec1X - ArgVec2X;
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.CornerY = posn.y - ArgVec1Y - ArgVec2Y;
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.Vec1X = 2.0f * ArgVec1X;
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.Vec1Y = 2.0f * ArgVec1Y;
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.MinZ = ArgMinZ;
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.Vec2X = 2.0f * ArgVec2X;
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.Vec2Y = 2.0f * ArgVec2Y;
    aTunnelAttributeZones[NumTunnelAttributeZones].ZoneDef.MaxZ = ArgMaxZ;
    aTunnelAttributeZones[NumTunnelAttributeZones].Flags = ArgFlags;

    NumTunnelAttributeZones++;
}

void CCullZones::AddMirrorAttributeZone(const CVector& posn, float ArgVec1X, float ArgVec1Y, float ArgMinZ, float ArgVec2X, float ArgVec2Y, float ArgMaxZ, uint16 ArgFlags,
                                        float ArgMirrorV, float ArgMirrorNormalX, float ArgMirrorNormalY, float ArgMirrorNormalZ)
{
    if (NumMirrorAttributeZones >= NUM_MIRROR_ATTRIBUTE_ZONES)
    {
        CFileMgr::LogError("the map has more than %d mirror zones, the rest is left out", NUM_MIRROR_ATTRIBUTE_ZONES);
        return;
    }

    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.CornerX = posn.x - ArgVec1X - ArgVec2X;
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.CornerY = posn.y - ArgVec1Y - ArgVec2Y;
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.Vec1X = 2.0f * ArgVec1X;
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.Vec1Y = 2.0f * ArgVec1Y;
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.MinZ = ArgMinZ;
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.Vec2X = 2.0f * ArgVec2X;
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.Vec2Y = 2.0f * ArgVec2Y;
    aMirrorAttributeZones[NumMirrorAttributeZones].ZoneDef.MaxZ = ArgMaxZ;
    aMirrorAttributeZones[NumMirrorAttributeZones].Flags = ArgFlags;
    aMirrorAttributeZones[NumMirrorAttributeZones].MirrorV = ArgMirrorV;
    aMirrorAttributeZones[NumMirrorAttributeZones].MirrorNormalX = ArgMirrorNormalX * MIRROR_NORMAL_SCALE;
    aMirrorAttributeZones[NumMirrorAttributeZones].MirrorNormalY = ArgMirrorNormalY * MIRROR_NORMAL_SCALE;
    aMirrorAttributeZones[NumMirrorAttributeZones].MirrorNormalZ = ArgMirrorNormalZ * MIRROR_NORMAL_SCALE;

    NumMirrorAttributeZones++;
}

bool CCullZones::CamCloseInForPlayer()
{
    if (CurrentFlags_Player & ATTRZONE_CAMCLOSEIN)
        return true;
    return false;
}

bool CCullZones::CamStairsForPlayer()
{
    if (CurrentFlags_Player & ATTRZONE_STAIRS)
        return true;
    return false;
}

bool CCullZones::Cam1stPersonForPlayer()
{
    if (CurrentFlags_Player & ATTRZONE_1STPERSON)
        return true;
    return false;
}

bool CCullZones::CamNoRain()
{
    if (CurrentFlags_Camera & ATTRZONE_NORAIN)
        return true;
    return false;
}

bool CCullZones::PlayerNoRain()
{
    if (CurrentFlags_Player & ATTRZONE_NORAIN)
        return true;
    return false;
}

bool CCullZones::DoExtraAirResistanceForPlayer()
{
    if (CurrentFlags_Player & ATTRZONE_EXTRAAIRRESISTANCE)
        return true;
    return false;
}

void CCullZones::Update()
{
    ZoneScopedN("CCullZones::Update");
    CVector TestCoors;

    switch (CTimer::m_FrameCounter & 7)
    {
        case 2:
            TestCoors = *TheCamera.GetGameCamPosition();

            CurrentFlags_Camera = FindAttributesForCoors(TestCoors);
            break;

        case 6:
            TestCoors = FindPlayerCoors();

            CurrentFlags_Player = FindAttributesForCoors(TestCoors);

            break;
    }
}

void CCullZones::AddCullZone(const CVector& posn, float ArgVec1X, float ArgVec1Y, float ArgMinZ, float ArgVec2X, float ArgVec2Y, float ArgMaxZ, uint16 ArgFlags,
                             int16 ArgWantedLevelDrop)
{
    if ((ArgFlags & ATTRZONE_TUNNELTRANSITION) || (ArgFlags & ATTRZONE_TUNNEL))
    {
        AddTunnelAttributeZone(posn, ArgVec1X, ArgVec1Y, ArgMinZ, ArgVec2X, ArgVec2Y, ArgMaxZ, ArgFlags);

        ArgFlags &= ~(ATTRZONE_TUNNEL | ATTRZONE_TUNNELTRANSITION);
    }

    if (ArgFlags)
    {
        if (NumAttributeZones >= NUM_ATTRIBUTE_ZONES)
        {
            CFileMgr::LogError("the map has more than %d cull zones, the rest is left out", NUM_ATTRIBUTE_ZONES);
            return;
        }

        aAttributeZones[NumAttributeZones].ZoneDef.CornerX = posn.x - ArgVec1X - ArgVec2X;
        aAttributeZones[NumAttributeZones].ZoneDef.CornerY = posn.y - ArgVec1Y - ArgVec2Y;
        aAttributeZones[NumAttributeZones].ZoneDef.Vec1X = 2.0f * ArgVec1X;
        aAttributeZones[NumAttributeZones].ZoneDef.Vec1Y = 2.0f * ArgVec1Y;
        aAttributeZones[NumAttributeZones].ZoneDef.MinZ = ArgMinZ;
        aAttributeZones[NumAttributeZones].ZoneDef.Vec2X = 2.0f * ArgVec2X;
        aAttributeZones[NumAttributeZones].ZoneDef.Vec2Y = 2.0f * ArgVec2Y;
        aAttributeZones[NumAttributeZones].ZoneDef.MaxZ = ArgMaxZ;
        aAttributeZones[NumAttributeZones].Flags = ArgFlags;

        NumAttributeZones++;
    }
}
