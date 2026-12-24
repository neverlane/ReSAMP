#include "SurfaceTable.h"

#include "../Core/FileMgr.h"
#include "../ModLoader/DataMerge.h"
#include "../Renderer/World/Effects/Skidmarks.h"
#include "../World/Weather/Weather.h"
#include "ColPoint.h"

#include <stdio.h>
#include <string.h>

SurfaceInfos_c::SurfaceInfos_c() {}

SurfaceInfos_c::~SurfaceInfos_c() {}

SurfaceInfos_c g_surfaceInfos;

void SurfaceInfos_c::Init()
{
    LoadAdhesiveLimits();
    LoadSurfaceInfos();
    LoadSurfaceAudioInfos();
}

void SurfaceInfos_c::LoadAdhesiveLimits()
{
    char* pLine;
    FILE* fid;

    fid = CFileMgr::OpenFile(CModData::GetPath("data\\surface.dat"), "rb");

    int32 j = 0;
    while ((pLine = CFileMgr::LoadLine(fid)) != NULL)
    {
        if (*pLine == ';' || *pLine == '\0')
            continue;

        char surfacename[256];
        sscanf(pLine, "%255s", surfacename);

        while (*pLine != ' ' && *pLine != '\t')
            pLine++;

        for (int32 i = 0; i <= j; i++)
        {
            while (*pLine == ' ' || *pLine == '\t')
                pLine++;

            float fAdhesiveLimit = 0.0f;
            if (*pLine != '-')
                sscanf(pLine, "%f", &fAdhesiveLimit);

            while (*pLine != ' ' && *pLine != '\t' && *pLine != '\0')
                pLine++;

            m_adhesiveLimitTable[i + j * NUM_ADHESION_GROUPS] = fAdhesiveLimit;
            m_adhesiveLimitTable[j + i * NUM_ADHESION_GROUPS] = fAdhesiveLimit;
        }
        j++;
    }

    CFileMgr::CloseFile(fid);
}

void SurfaceInfos_c::LoadSurfaceInfos()
{
    int32 numSurfacesProcessed = 0;

    FILE* fileId = CFileMgr::OpenFile(CModData::GetPath("data\\surfinfo.dat"), "r");

    char* pLine;
    while ((pLine = CFileMgr::LoadLine(fileId)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        char surfaceName[64];
        char adhesionGroup[32];
        char skidmarkType[32];
        char frictionEffect[32];
        char bulletFx[32];
        float typeGrip, wetMult;
        int32 isSoftLanding, isSeeThrough, isShootThrough;
        int32 isSand, isWater, isShallowWater, isBeach;
        int32 isSteepSlope, isGlass, isStairs, isSkateable, isPavement;
        int32 roughness, flammability;
        int32 createsSparks, cantSprintOn, leavesFootsteps, producesFootDust;
        int32 makesCarDirty, makesCarClean, createsWheelGrass, createsWheelGravel;
        int32 createsWheelMud, createsWheelDust, createsWheelSand, createsWheelSpray;
        int32 createsPlants, createsObjects, canClimb;

        sscanf(pLine, "%63s %31s %f %f %31s %31s %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %31s", surfaceName, adhesionGroup,
               &typeGrip, &wetMult, skidmarkType, frictionEffect, &isSoftLanding, &isSeeThrough, &isShootThrough, &isSand, &isWater, &isShallowWater, &isBeach, &isSteepSlope,
               &isGlass, &isStairs, &isSkateable, &isPavement, &roughness, &flammability, &createsSparks, &cantSprintOn, &leavesFootsteps, &producesFootDust, &makesCarDirty,
               &makesCarClean, &createsWheelGrass, &createsWheelGravel, &createsWheelMud, &createsWheelDust, &createsWheelSand, &createsWheelSpray, &createsPlants, &createsObjects,
               &canClimb, bulletFx);

        uint32 surfaceId = GetSurfaceIdFromName(surfaceName);

        if (strcmp(adhesionGroup, "RUBBER") == 0)
            m_surfaceInfos[surfaceId].adhesionGroup = ADHESION_GROUP_RUBBER;
        else if (strcmp(adhesionGroup, "HARD") == 0)
            m_surfaceInfos[surfaceId].adhesionGroup = ADHESION_GROUP_HARD;
        else if (strcmp(adhesionGroup, "ROAD") == 0)
            m_surfaceInfos[surfaceId].adhesionGroup = ADHESION_GROUP_ROAD;
        else if (strcmp(adhesionGroup, "LOOSE") == 0)
            m_surfaceInfos[surfaceId].adhesionGroup = ADHESION_GROUP_LOOSE;
        else if (strcmp(adhesionGroup, "SAND") == 0)
            m_surfaceInfos[surfaceId].adhesionGroup = ADHESION_GROUP_SAND;
        else if (strcmp(adhesionGroup, "WET") == 0)
            m_surfaceInfos[surfaceId].adhesionGroup = ADHESION_GROUP_WET;

        m_surfaceInfos[surfaceId].tyreGrip = typeGrip * 10.0f;
        m_surfaceInfos[surfaceId].wetMult = wetMult * 100.0f;

        if (strcmp(skidmarkType, "DEFAULT") == 0)
            m_surfaceInfos[surfaceId].skidmarkType = SKIDMARKTYPE_DEFAULT;
        else if (strcmp(skidmarkType, "SANDY") == 0)
            m_surfaceInfos[surfaceId].skidmarkType = SKIDMARKTYPE_SANDY;
        else if (strcmp(skidmarkType, "MUDDY") == 0)
            m_surfaceInfos[surfaceId].skidmarkType = SKIDMARKTYPE_MUDDY;

        if (strcmp(frictionEffect, "NONE") == 0)
            m_surfaceInfos[surfaceId].frictionEffect = FRICTION_FX_NONE;
        else if (strcmp(frictionEffect, "SPARKS") == 0)
            m_surfaceInfos[surfaceId].frictionEffect = FRICTION_FX_SPARKS;

        if (strcmp(bulletFx, "NONE") == 0)
            m_surfaceInfos[surfaceId].bulletFx = BULLETFX_NONE;
        else if (strcmp(bulletFx, "SPARKS") == 0)
            m_surfaceInfos[surfaceId].bulletFx = BULLETFX_SPARKS;
        else if (strcmp(bulletFx, "SAND") == 0)
            m_surfaceInfos[surfaceId].bulletFx = BULLETFX_SAND;
        else if (strcmp(bulletFx, "WOOD") == 0)
            m_surfaceInfos[surfaceId].bulletFx = BULLETFX_WOOD;
        else if (strcmp(bulletFx, "DUST") == 0)
            m_surfaceInfos[surfaceId].bulletFx = BULLETFX_DUST;

        m_surfaceInfos[surfaceId].isSoftLanding = isSoftLanding;
        m_surfaceInfos[surfaceId].isSeeThrough = isSeeThrough;
        m_surfaceInfos[surfaceId].isShootThrough = isShootThrough;
        m_surfaceInfos[surfaceId].isSand = isSand;
        m_surfaceInfos[surfaceId].isWater = isWater;
        m_surfaceInfos[surfaceId].isShallowWater = isShallowWater;
        m_surfaceInfos[surfaceId].isBeach = isBeach;
        m_surfaceInfos[surfaceId].isSteepSlope = isSteepSlope;
        m_surfaceInfos[surfaceId].isGlass = isGlass;
        m_surfaceInfos[surfaceId].isStairs = isStairs;
        m_surfaceInfos[surfaceId].isSkateable = isSkateable;
        m_surfaceInfos[surfaceId].isPavement = isPavement;
        m_surfaceInfos[surfaceId].roughness = roughness;
        m_surfaceInfos[surfaceId].flammability = flammability;
        m_surfaceInfos[surfaceId].createsSparks = createsSparks;
        m_surfaceInfos[surfaceId].cantSprintOn = cantSprintOn;
        m_surfaceInfos[surfaceId].leavesFootsteps = leavesFootsteps;
        m_surfaceInfos[surfaceId].producesFootDust = producesFootDust;
        m_surfaceInfos[surfaceId].makesCarDirty = makesCarDirty;
        m_surfaceInfos[surfaceId].makesCarClean = makesCarClean;
        m_surfaceInfos[surfaceId].createsWheelGrass = createsWheelGrass;
        m_surfaceInfos[surfaceId].createsWheelGravel = createsWheelGravel;
        m_surfaceInfos[surfaceId].createsWheelMud = createsWheelMud;
        m_surfaceInfos[surfaceId].createsWheelDust = createsWheelDust;
        m_surfaceInfos[surfaceId].createsWheelSand = createsWheelSand;
        m_surfaceInfos[surfaceId].createsWheelSpray = createsWheelSpray;
        m_surfaceInfos[surfaceId].createsPlants = createsPlants;
        m_surfaceInfos[surfaceId].createsObjects = createsObjects;
        m_surfaceInfos[surfaceId].canClimb = canClimb;

        numSurfacesProcessed++;
    }

    CFileMgr::CloseFile(fileId);
}

void SurfaceInfos_c::LoadSurfaceAudioInfos()
{
    int32 numSurfacesProcessed = 0;

    FILE* fileId = CFileMgr::OpenFile(CModData::GetPath("data\\surfaud.dat"), "r");

    char* pLine;
    while ((pLine = CFileMgr::LoadLine(fileId)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        char surfaceName[64];
        int32 isConcrete, isGrass, isSand, isGravel;
        int32 isWood, isWater, isMetal, isLongGrass, isTile;

        sscanf(pLine, "%63s %d %d %d %d %d %d %d %d %d", surfaceName, &isConcrete, &isGrass, &isSand, &isGravel, &isWood, &isWater, &isMetal, &isLongGrass, &isTile);

        uint32 surfaceId = GetSurfaceIdFromName(surfaceName);

        m_surfaceInfos[surfaceId].isAudioConcrete = isConcrete;
        m_surfaceInfos[surfaceId].isAudioGrass = isGrass;
        m_surfaceInfos[surfaceId].isAudioSand = isSand;
        m_surfaceInfos[surfaceId].isAudioGravel = isGravel;
        m_surfaceInfos[surfaceId].isAudioWood = isWood;
        m_surfaceInfos[surfaceId].isAudioWater = isWater;
        m_surfaceInfos[surfaceId].isAudioMetal = isMetal;
        m_surfaceInfos[surfaceId].isAudioLongGrass = isLongGrass;
        m_surfaceInfos[surfaceId].isAudioTile = isTile;

        numSurfacesProcessed++;
    }

    CFileMgr::CloseFile(fileId);
}

struct tSurfaceName
{
    const char* pName;
    uint32 surfaceId;
};

// surface.dat's name is the enum's one without SURFACE_TYPE_
#define SURFACE_NAME(name) {#name, SURFACE_TYPE_##name}
static const tSurfaceName aSurfaceNames[] = {
    SURFACE_NAME(DEFAULT),
    SURFACE_NAME(TARMAC),
    SURFACE_NAME(TARMAC_FUCKED),
    SURFACE_NAME(TARMAC_REALLYFUCKED),
    SURFACE_NAME(PAVEMENT),
    SURFACE_NAME(PAVEMENT_FUCKED),
    SURFACE_NAME(GRAVEL),
    SURFACE_NAME(FUCKED_CONCRETE),
    SURFACE_NAME(PAINTED_GROUND),
    SURFACE_NAME(GRASS_SHORT_LUSH),
    SURFACE_NAME(GRASS_MEDIUM_LUSH),
    SURFACE_NAME(GRASS_LONG_LUSH),
    SURFACE_NAME(GRASS_SHORT_DRY),
    SURFACE_NAME(GRASS_MEDIUM_DRY),
    SURFACE_NAME(GRASS_LONG_DRY),
    SURFACE_NAME(GOLFGRASS_ROUGH),
    SURFACE_NAME(GOLFGRASS_SMOOTH),
    SURFACE_NAME(STEEP_SLIDYGRASS),
    SURFACE_NAME(STEEP_CLIFF),
    SURFACE_NAME(FLOWERBED),
    SURFACE_NAME(MEADOW),
    SURFACE_NAME(WASTEGROUND),
    SURFACE_NAME(WOODLANDGROUND),
    SURFACE_NAME(VEGETATION),
    SURFACE_NAME(MUD_WET),
    SURFACE_NAME(MUD_DRY),
    SURFACE_NAME(DIRT),
    SURFACE_NAME(DIRTTRACK),
    SURFACE_NAME(SAND_DEEP),
    SURFACE_NAME(SAND_MEDIUM),
    SURFACE_NAME(SAND_COMPACT),
    SURFACE_NAME(SAND_ARID),
    SURFACE_NAME(SAND_MORE),
    SURFACE_NAME(SAND_BEACH),
    SURFACE_NAME(CONCRETE_BEACH),
    SURFACE_NAME(ROCK_DRY),
    SURFACE_NAME(ROCK_WET),
    SURFACE_NAME(ROCK_CLIFF),
    SURFACE_NAME(WATER_RIVERBED),
    SURFACE_NAME(WATER_SHALLOW),
    SURFACE_NAME(CORNFIELD),
    SURFACE_NAME(HEDGE),
    SURFACE_NAME(WOOD_CRATES),
    SURFACE_NAME(WOOD_SOLID),
    SURFACE_NAME(WOOD_THIN),
    SURFACE_NAME(GLASS),
    SURFACE_NAME(GLASS_WINDOWS_LARGE),
    SURFACE_NAME(GLASS_WINDOWS_SMALL),
    SURFACE_NAME(EMPTY1),
    SURFACE_NAME(EMPTY2),
    SURFACE_NAME(GARAGE_DOOR),
    SURFACE_NAME(THICK_METAL_PLATE),
    SURFACE_NAME(SCAFFOLD_POLE),
    SURFACE_NAME(LAMP_POST),
    SURFACE_NAME(METAL_GATE),
    SURFACE_NAME(METAL_CHAIN_FENCE),
    SURFACE_NAME(GIRDER),
    SURFACE_NAME(FIRE_HYDRANT),
    SURFACE_NAME(CONTAINER),
    SURFACE_NAME(NEWS_VENDOR),
    SURFACE_NAME(WHEELBASE),
    SURFACE_NAME(CARDBOARDBOX),
    SURFACE_NAME(PED),
    SURFACE_NAME(CAR),
    SURFACE_NAME(CAR_PANEL),
    SURFACE_NAME(CAR_MOVINGCOMPONENT),
    SURFACE_NAME(TRANSPARENT_CLOTH),
    SURFACE_NAME(RUBBER),
    SURFACE_NAME(PLASTIC),
    SURFACE_NAME(TRANSPARENT_STONE),
    SURFACE_NAME(WOOD_BENCH),
    SURFACE_NAME(CARPET),
    SURFACE_NAME(FLOORBOARD),
    SURFACE_NAME(STAIRSWOOD),
    SURFACE_NAME(P_SAND),
    SURFACE_NAME(P_SAND_DENSE),
    SURFACE_NAME(P_SAND_ARID),
    SURFACE_NAME(P_SAND_COMPACT),
    SURFACE_NAME(P_SAND_ROCKY),
    SURFACE_NAME(P_SANDBEACH),
    SURFACE_NAME(P_GRASS_SHORT),
    SURFACE_NAME(P_GRASS_MEADOW),
    SURFACE_NAME(P_GRASS_DRY),
    SURFACE_NAME(P_WOODLAND),
    SURFACE_NAME(P_WOODDENSE),
    SURFACE_NAME(P_ROADSIDE),
    SURFACE_NAME(P_ROADSIDEDES),
    SURFACE_NAME(P_FLOWERBED),
    SURFACE_NAME(P_WASTEGROUND),
    SURFACE_NAME(P_CONCRETE),
    SURFACE_NAME(P_OFFICEDESK),
    SURFACE_NAME(P_711SHELF1),
    SURFACE_NAME(P_711SHELF2),
    SURFACE_NAME(P_711SHELF3),
    SURFACE_NAME(P_RESTUARANTTABLE),
    SURFACE_NAME(P_BARTABLE),
    SURFACE_NAME(P_UNDERWATERLUSH),
    SURFACE_NAME(P_UNDERWATERBARREN),
    SURFACE_NAME(P_UNDERWATERCORAL),
    SURFACE_NAME(P_UNDERWATERDEEP),
    SURFACE_NAME(P_RIVERBED),
    SURFACE_NAME(P_RUBBLE),
    SURFACE_NAME(P_BEDROOMFLOOR),
    SURFACE_NAME(P_KIRCHENFLOOR),
    SURFACE_NAME(P_LIVINGRMFLOOR),
    SURFACE_NAME(P_CORRIDORFLOOR),
    SURFACE_NAME(P_711FLOOR),
    SURFACE_NAME(P_FASTFOODFLOOR),
    SURFACE_NAME(P_SKANKYFLOOR),
    SURFACE_NAME(P_MOUNTAIN),
    SURFACE_NAME(P_MARSH),
    SURFACE_NAME(P_BUSHY),
    SURFACE_NAME(P_BUSHYMIX),
    SURFACE_NAME(P_BUSHYDRY),
    SURFACE_NAME(P_BUSHYMID),
    SURFACE_NAME(P_GRASSWEEFLOWERS),
    SURFACE_NAME(P_GRASSDRYTALL),
    SURFACE_NAME(P_GRASSLUSHTALL),
    SURFACE_NAME(P_GRASSGRNMIX),
    SURFACE_NAME(P_GRASSBRNMIX),
    SURFACE_NAME(P_GRASSLOW),
    SURFACE_NAME(P_GRASSROCKY),
    SURFACE_NAME(P_GRASSSMALLTREES),
    SURFACE_NAME(P_DIRTROCKY),
    SURFACE_NAME(P_DIRTWEEDS),
    SURFACE_NAME(P_GRASSWEEDS),
    SURFACE_NAME(P_RIVEREDGE),
    SURFACE_NAME(P_POOLSIDE),
    SURFACE_NAME(P_FORESTSTUMPS),
    SURFACE_NAME(P_FORESTSTICKS),
    SURFACE_NAME(P_FORRESTLEAVES),
    SURFACE_NAME(P_DESERTROCKS),
    SURFACE_NAME(P_FORRESTDRY),
    SURFACE_NAME(P_SPARSEFLOWERS),
    SURFACE_NAME(P_BUILDINGSITE),
    SURFACE_NAME(P_DOCKLANDS),
    SURFACE_NAME(P_INDUSTRIAL),
    SURFACE_NAME(P_INDUSTJETTY),
    SURFACE_NAME(P_CONCRETELITTER),
    SURFACE_NAME(P_ALLEYRUBISH),
    SURFACE_NAME(P_JUNKYARDPILES),
    SURFACE_NAME(P_JUNKYARDGRND),
    SURFACE_NAME(P_DUMP),
    SURFACE_NAME(P_CACTUSDENSE),
    SURFACE_NAME(P_AIRPORTGRND),
    SURFACE_NAME(P_CORNFIELD),
    SURFACE_NAME(P_GRASSLIGHT),
    SURFACE_NAME(P_GRASSLIGHTER),
    SURFACE_NAME(P_GRASSLIGHTER2),
    SURFACE_NAME(P_GRASSMID1),
    SURFACE_NAME(P_GRASSMID2),
    SURFACE_NAME(P_GRASSDARK),
    SURFACE_NAME(P_GRASSDARK2),
    SURFACE_NAME(P_GRASSDIRTMIX),
    SURFACE_NAME(P_RIVERBEDSTONE),
    SURFACE_NAME(P_RIVERBEDSHALLOW),
    SURFACE_NAME(P_RIVERBEDWEEDS),
    SURFACE_NAME(P_SEAWEED),
    SURFACE_NAME(DOOR),
    SURFACE_NAME(PLASTICBARRIER),
    SURFACE_NAME(PARKGRASS),
    SURFACE_NAME(STAIRSSTONE),
    SURFACE_NAME(STAIRSMETAL),
    SURFACE_NAME(STAIRSCARPET),
    SURFACE_NAME(FLOORMETAL),
    SURFACE_NAME(FLOORCONCRETE),
    SURFACE_NAME(BIN_BAG),
    SURFACE_NAME(THIN_METAL_SHEET),
    SURFACE_NAME(METAL_BARREL),
    SURFACE_NAME(PLASTIC_CONE),
    SURFACE_NAME(PLASTIC_DUMPSTER),
    SURFACE_NAME(METAL_DUMPSTER),
    SURFACE_NAME(WOOD_PICKET_FENCE),
    SURFACE_NAME(WOOD_SLATTED_FENCE),
    SURFACE_NAME(WOOD_RANCH_FENCE),
    SURFACE_NAME(UNBREAKABLE_GLASS),
    SURFACE_NAME(HAY_BALE),
    SURFACE_NAME(GORE),
    SURFACE_NAME(RAILTRACK),
};
#undef SURFACE_NAME

static_assert(sizeof(aSurfaceNames) / sizeof(aSurfaceNames[0]) == NUM_SURFACE_TYPES, "a surface without a name");

uint32 SurfaceInfos_c::GetSurfaceIdFromName(const char* surfaceName)
{
    for (const tSurfaceName& surface : aSurfaceNames)
    {
        if (strcmp(surfaceName, surface.pName) == 0)
            return surface.surfaceId;
    }
    return SURFACE_TYPE_DEFAULT;
}

int32 SurfaceInfos_c::GetAdhesionGroup(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].adhesionGroup;
}

float SurfaceInfos_c::GetWetMultiplier(uint32 surfaceId)
{
    float wetMult = m_surfaceInfos[surfaceId].wetMult / 100.0f;
    return 1.0f + CWeather::WetRoads * wetMult;
}

uint32 SurfaceInfos_c::GetSkidmarkType(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].skidmarkType;
}

int32 SurfaceInfos_c::GetFrictionEffect(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].frictionEffect;
}

int32 SurfaceInfos_c::GetBulletFx(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].bulletFx;
}

bool SurfaceInfos_c::IsSoftLanding(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isSoftLanding;
}

bool SurfaceInfos_c::IsSeeThrough(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isSeeThrough;
}

bool SurfaceInfos_c::IsShootThrough(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isShootThrough;
}

bool SurfaceInfos_c::IsSand(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isSand;
}

bool SurfaceInfos_c::IsWater(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isWater;
}

bool SurfaceInfos_c::IsShallowWater(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isShallowWater;
}

bool SurfaceInfos_c::IsSteepSlope(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isSteepSlope;
}

bool SurfaceInfos_c::IsGlass(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isGlass;
}

bool SurfaceInfos_c::IsStairs(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].isStairs;
}

int32 SurfaceInfos_c::GetRoughness(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].roughness;
}

bool SurfaceInfos_c::CantSprintOn(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].cantSprintOn;
}

bool SurfaceInfos_c::LeavesFootsteps(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].leavesFootsteps;
}

bool SurfaceInfos_c::ProducesFootDust(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].producesFootDust;
}

bool SurfaceInfos_c::MakesCarDirty(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].makesCarDirty;
}

bool SurfaceInfos_c::MakesCarClean(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].makesCarClean;
}

bool SurfaceInfos_c::CreatesWheelGrass(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsWheelGrass;
}

bool SurfaceInfos_c::CreatesWheelGravel(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsWheelGravel;
}

bool SurfaceInfos_c::CreatesWheelMud(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsWheelMud;
}

bool SurfaceInfos_c::CreatesWheelDust(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsWheelDust;
}

bool SurfaceInfos_c::CreatesWheelSand(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsWheelSand;
}

bool SurfaceInfos_c::CreatesWheelSpray(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsWheelSpray;
}

bool SurfaceInfos_c::CreatesPlants(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].createsPlants;
}

bool SurfaceInfos_c::CanClimb(uint32 surfaceId)
{
    return m_surfaceInfos[surfaceId].canClimb;
}

// the audio-only surfaces (bmx, pool ball...) are past the table
bool SurfaceInfos_c::IsAudioConcrete(uint32 surfaceId)
{
    return surfaceId < NUM_SURFACE_TYPES && m_surfaceInfos[surfaceId].isAudioConcrete;
}

bool SurfaceInfos_c::IsAudioGrass(uint32 surfaceId)
{
    return surfaceId < NUM_SURFACE_TYPES && m_surfaceInfos[surfaceId].isAudioGrass;
}

bool SurfaceInfos_c::IsAudioSand(uint32 surfaceId)
{
    return surfaceId < NUM_SURFACE_TYPES && m_surfaceInfos[surfaceId].isAudioSand;
}

bool SurfaceInfos_c::IsAudioGravel(uint32 surfaceId)
{
    return surfaceId < NUM_SURFACE_TYPES && m_surfaceInfos[surfaceId].isAudioGravel;
}

bool SurfaceInfos_c::IsAudioWood(uint32 surfaceId)
{
    return surfaceId < NUM_SURFACE_TYPES && m_surfaceInfos[surfaceId].isAudioWood;
}

bool SurfaceInfos_c::IsAudioWater(uint32 surfaceId)
{
    return surfaceId < NUM_SURFACE_TYPES && m_surfaceInfos[surfaceId].isAudioWater;
}

bool SurfaceInfos_c::IsAudioMetal(uint32 surfaceId)
{
    return surfaceId < NUM_SURFACE_TYPES && m_surfaceInfos[surfaceId].isAudioMetal;
}

bool SurfaceInfos_c::IsAudioLongGrass(uint32 surfaceId)
{
    return surfaceId < NUM_SURFACE_TYPES && m_surfaceInfos[surfaceId].isAudioLongGrass;
}

bool SurfaceInfos_c::IsAudioTile(uint32 surfaceId)
{
    return surfaceId < NUM_SURFACE_TYPES && m_surfaceInfos[surfaceId].isAudioTile;
}

float SurfaceInfos_c::GetAdhesiveLimit(CColPoint& colPoint)
{
    int32 groupTypeA = GetAdhesionGroup(colPoint.GetSurfaceTypeA());
    int32 groupTypeB = GetAdhesionGroup(colPoint.GetSurfaceTypeB());
    return m_adhesiveLimitTable[groupTypeB * NUM_ADHESION_GROUPS + groupTypeA];
}
