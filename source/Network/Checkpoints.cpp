#include "Checkpoints.h"

#include "../FrontEnd/Radar.h"
#include "../Scripts/Script.h"
#include "../World/Scene/Effects/SpecialFX.h"
#include "../World/Scene/Shadows.h"
#include "../World/World.h"

#include <tracy/Tracy.hpp>

#include <math.h>

// ids handed to the engine, out of the script's unique id range
#define NETCP_AREA_ID 0x5A4D5001
#define NETCP_RACE_ID 0x5A4D5002

// sa-mp's checkpoint blip colour (radar trace colour index) and scale
#define NETCP_BLIP_COLOUR 1005
#define NETCP_BLIP_SCALE 3

struct NetCheckpoint
{
    bool bEnabled;
    bool bPlaced;            // engine state matches the fields below
    CVector vecPos;
    CVector vecNext;
    float fSize;
    unsigned char byteType;
    int iBlip;
};

static NetCheckpoint s_Normal;
static NetCheckpoint s_Race;

static int CreateBlip(const CVector& vecPos)
{
    int iBlip = CRadar::SetCoordBlip(BLIPTYPE_COORDS, vecPos, 0, BLIPDISPLAY_BLIPONLY, NULL);
    CRadar::ChangeBlipColour(iBlip, NETCP_BLIP_COLOUR);
    CRadar::ChangeBlipScale(iBlip, NETCP_BLIP_SCALE);
    return iBlip;
}

static void RemoveBlip(NetCheckpoint& cp)
{
    if (cp.iBlip)
    {
        CRadar::ClearBlip(cp.iBlip);
        cp.iBlip = 0;
    }
}

static void RemoveRaceMarker()
{
    if (s_Race.bPlaced)
    {
        CCheckpoints::DeleteCP(NETCP_RACE_ID, s_Race.byteType);
        s_Race.bPlaced = false;
    }
}

void CheckpointsSetNormal(const CVector& vecPos, float fSize)
{
    RemoveBlip(s_Normal);
    s_Normal.vecPos = vecPos;
    s_Normal.fSize = fSize;
    s_Normal.bEnabled = true;
}

void CheckpointsDisableNormal()
{
    s_Normal.bEnabled = false;
}

void CheckpointsSetRace(unsigned char byteType, const CVector& vecPos, const CVector& vecNext, float fSize)
{
    RemoveRaceMarker();
    RemoveBlip(s_Race);
    s_Race.byteType = byteType;
    s_Race.vecPos = vecPos;
    s_Race.vecNext = vecNext;
    s_Race.fSize = fSize;
    s_Race.bEnabled = true;
}

void CheckpointsDisableRace()
{
    s_Race.bEnabled = false;
}

void CheckpointsProcess()
{
    ZoneScopedN("CheckpointsProcess");
    if (s_Normal.bEnabled)
    {
        // what LOCATE_CHAR_ANY_MEANS_3D draws with its highlight flag
        CTheScripts::HighlightImportantArea(NETCP_AREA_ID, s_Normal.vecPos.x - s_Normal.fSize, s_Normal.vecPos.y - s_Normal.fSize, s_Normal.vecPos.x + s_Normal.fSize,
                                            s_Normal.vecPos.y + s_Normal.fSize, s_Normal.vecPos.z);
        if (!s_Normal.iBlip)
            s_Normal.iBlip = CreateBlip(s_Normal.vecPos);
    }
    else
        RemoveBlip(s_Normal);

    if (s_Race.bEnabled)
    {
        if (!s_Race.bPlaced)
        {
            // as AddScriptCheckpoint: types 0-2 tubes, 3-8 tori
            CVector vecPos = s_Race.vecPos;
            CVector vecNext = s_Race.vecNext;
            unsigned char a = s_Race.byteType <= 2 ? 32 : 96;
            CCheckpoints::PlaceMarker(NETCP_RACE_ID, s_Race.byteType, vecPos, vecNext, s_Race.fSize, 255, 0, 0, a, 1024, 0.075f, 0);
            s_Race.bPlaced = true;
        }
        if (!s_Race.iBlip)
            s_Race.iBlip = CreateBlip(s_Race.vecPos);
    }
    else
    {
        RemoveRaceMarker();
        RemoveBlip(s_Race);
    }
}

void CheckpointsReset()
{
    s_Normal.bEnabled = false;
    s_Race.bEnabled = false;
    RemoveBlip(s_Normal);
    RemoveBlip(s_Race);
    RemoveRaceMarker();
}
