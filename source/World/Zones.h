#pragma once

#include "../Core/_types.h"
#include "Game.h"

class CVector;
class CZone;
class CZoneInfo;

enum eZoneType
{
    ZONE_NAVIGATION,
    ZONE_LOCAL_NAVIGATION,
    ZONE_INFORMATION,
    ZONE_MAP,
};

// CZoneInfo's RadarMode
enum
{
    RADARMODE_OFF,
    RADARMODE_ON,
    RADARMODE_FLASHING,
};

// CZoneInfo's gang and dealer strengths and radar colour
class CZoneInfo
{
public:
    uint8 aGangStrengths[10];
    uint8 DealerStrength;
    uint8 RadarRed;
    uint8 RadarGreen;
    uint8 RadarBlue;
    uint8 RadarAlpha;
    uint8 RadarMode : 2;
    uint8 bNoCops : 1;
};

// 0x20 bytes: CGangWars::AddKillToProvocation reads ZoneInfoIndex from NavigationZoneArray at that stride
class CZone
{
public:
    uint64 InfoLabel;
    uint64 TextLabel;
    int16 x1;
    int16 y1;
    int16 z1;
    int16 x2;
    int16 y2;
    int16 z2;
    uint16 ZoneInfoIndex;
    uint8 ZoneType;
    uint8 Level;
    GxtChar* GetTranslatedName();
};

// CTheZones' navigation, zone-info, and map-zone tables (info.zon's).
#define MAX_NAVIGATION_ZONES 380
#define MAX_ZONE_INFOS 380
#define MAX_MAP_ZONES 39

class CTheZones
{
private:
    static eLevelName m_CurrLevel;

public:
    static CZone NavigationZoneArray[MAX_NAVIGATION_ZONES];
    static CZoneInfo ZoneInfoArray[MAX_ZONE_INFOS];
    static uint16 TotalNumberOfNavigationZones;
    static uint16 TotalNumberOfZoneInfos;
    static CZone MapZoneArray[MAX_MAP_ZONES];
    static uint16 TotalNumberOfMapZones;
    static eLevelName GetLevelPlayerIsIn()
    {
        return m_CurrLevel;
    }
    static void Init();
    static void InitZonesPopulationSettings();
    static void Update();
    static void UpdateCurrentLevel();
    static void CreateZone(char* pNewInfoLabel, eZoneType NewZoneType, float NewX1, float NewY1, float NewZ1, float NewX2, float NewY2, float NewZ2, eLevelName level,
                           char* pTextLabel);
    static void AssignZoneInfoForThisZone(uint16 NewZoneIndex);
    static bool PointLiesWithinZone(const CVector* pPoint, CZone* pZone);
    static bool DoesPointLieWithinZoneWithGivenName(const CVector* pPoint, uint64 FindZoneInt, eZoneType ZType);
    static int16 FindZoneByLabelAndReturnIndex(char* FindLabel, eZoneType ZType);
    static eLevelName GetLevelFromPosition(const CVector* pPoint);
    static CZone* FindSmallestZoneForPosition(const CVector* pPoint, bool bCheckForNavigationZonesOnly);
    static CZone* GetNavigationZone(const uint16 Index);
};
