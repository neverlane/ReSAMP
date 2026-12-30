#include "Zones.h"

#include "../Core/FileMgr.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Vector.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Peds/Player.h"
#include "Camera/Camera.h"
#include "Game.h"

#include <tracy/Tracy.hpp>

#include <string.h>

CZone CTheZones::NavigationZoneArray[MAX_NAVIGATION_ZONES];
uint16 CTheZones::TotalNumberOfNavigationZones;
CZoneInfo CTheZones::ZoneInfoArray[MAX_ZONE_INFOS];
uint16 CTheZones::TotalNumberOfZoneInfos;
CZone CTheZones::MapZoneArray[MAX_MAP_ZONES];
uint16 CTheZones::TotalNumberOfMapZones;
eLevelName CTheZones::m_CurrLevel;

GxtChar* CZone::GetTranslatedName()
{
    return (GxtChar*)TheText.Get((char*)&TextLabel);
}

void CTheZones::InitZonesPopulationSettings()
{
    for (int32 loop = 0; loop < MAX_ZONE_INFOS; loop++)
    {
        ZoneInfoArray[loop].DealerStrength = 0;
        for (int32 C = 0; C < NUM_GANGS; C++)
        {
            ZoneInfoArray[loop].aGangStrengths[C] = 0;
        }
        ZoneInfoArray[loop].RadarMode = RADARMODE_OFF;
        ZoneInfoArray[loop].bNoCops = false;
    }
}

void CTheZones::AssignZoneInfoForThisZone(uint16 NewZoneIndex)
{
    uint16 CurrZone = 0;
    bool bFound = false;

    while (CurrZone < TotalNumberOfNavigationZones && !bFound)
    {
        if (CurrZone != NewZoneIndex)
        {
            if (NavigationZoneArray[CurrZone].InfoLabel == NavigationZoneArray[NewZoneIndex].InfoLabel)
                bFound = true;
            else
                CurrZone++;
        }
    }

    if (bFound)
    {
        NavigationZoneArray[NewZoneIndex].ZoneInfoIndex = NavigationZoneArray[CurrZone].ZoneInfoIndex;
    }
    else
    {
        NavigationZoneArray[NewZoneIndex].ZoneInfoIndex = TotalNumberOfZoneInfos;
        TotalNumberOfZoneInfos++;
    }
}

bool CTheZones::PointLiesWithinZone(const CVector* pPoint, CZone* pZone)
{
    if (pPoint->x >= pZone->x1 && pPoint->x <= pZone->x2 && pPoint->y >= pZone->y1 && pPoint->y <= pZone->y2 && pPoint->z >= pZone->z1 && pPoint->z <= pZone->z2)
    {
        return true;
    }

    return false;
}

eLevelName CTheZones::GetLevelFromPosition(const CVector* pPoint)
{
    CZone* pCurrentSmallestZone = &MapZoneArray[0];
    uint16 loop;

    loop = 1;
    while (loop < TotalNumberOfMapZones)
    {
        if (PointLiesWithinZone(pPoint, &MapZoneArray[loop]))
        {
            pCurrentSmallestZone = &MapZoneArray[loop];
            break;
        }
        loop++;
    }

    return (eLevelName)pCurrentSmallestZone->Level;
}

CZone* CTheZones::FindSmallestZoneForPosition(const CVector* pPoint, bool bCheckForNavigationZonesOnly)
{
    CZone* pSmallestZone = &NavigationZoneArray[0];
    uint16 loop;
    uint32 SmallestZoneSize, SizeOfCurrentZone;

    SmallestZoneSize = (pSmallestZone->x2 - pSmallestZone->x1) + (pSmallestZone->y2 - pSmallestZone->y1);

    loop = 1;
    while (loop < TotalNumberOfNavigationZones)
    {
        if (!bCheckForNavigationZonesOnly || NavigationZoneArray[loop].ZoneType == ZONE_NAVIGATION)
        {
            if (PointLiesWithinZone(pPoint, &NavigationZoneArray[loop]))
            {
                SizeOfCurrentZone = (NavigationZoneArray[loop].x2 - NavigationZoneArray[loop].x1) + (NavigationZoneArray[loop].y2 - NavigationZoneArray[loop].y1);
                if (SizeOfCurrentZone < SmallestZoneSize)
                {
                    pSmallestZone = &NavigationZoneArray[loop];
                    SmallestZoneSize = SizeOfCurrentZone;
                }
            }
        }
        loop++;
    }

    return pSmallestZone;
}

CZone* CTheZones::GetNavigationZone(const uint16 Index)
{
    return &NavigationZoneArray[Index];
}

void CTheZones::Init()
{
    uint16 loop;
    float MaxZCoord;

    for (loop = 0; loop < MAX_NAVIGATION_ZONES; loop++)
    {
        NavigationZoneArray[loop].InfoLabel = 0;
        NavigationZoneArray[loop].TextLabel = 0;
        NavigationZoneArray[loop].x1 = 0;
        NavigationZoneArray[loop].y1 = 0;
        NavigationZoneArray[loop].z1 = 0;
        NavigationZoneArray[loop].x2 = 0;
        NavigationZoneArray[loop].y2 = 0;
        NavigationZoneArray[loop].z2 = 0;
        NavigationZoneArray[loop].ZoneType = ZONE_NAVIGATION;
        NavigationZoneArray[loop].ZoneInfoIndex = 0;
    }

    InitZonesPopulationSettings();

    TotalNumberOfNavigationZones = 1;
    TotalNumberOfZoneInfos = 1;

    MaxZCoord = 2000.0f;

    StrCopy((char*)&NavigationZoneArray[0].InfoLabel, sizeof(NavigationZoneArray[0].InfoLabel), "SAN_AND");
    StrCopy((char*)&NavigationZoneArray[0].TextLabel, sizeof(NavigationZoneArray[0].TextLabel), "SAN_AND");
    NavigationZoneArray[0].x1 = -3000;
    NavigationZoneArray[0].y1 = -3000;
    NavigationZoneArray[0].z1 = -3000 + 1000;
    NavigationZoneArray[0].x2 = 3000;
    NavigationZoneArray[0].y2 = 3000;
    NavigationZoneArray[0].z2 = MaxZCoord;
    NavigationZoneArray[0].Level = LEVEL_GENERIC;
    NavigationZoneArray[0].ZoneType = ZONE_NAVIGATION;

    m_CurrLevel = LEVEL_GENERIC;

    for (loop = 0; loop < MAX_MAP_ZONES; loop++)
    {
        MapZoneArray[loop].InfoLabel = 0;
        MapZoneArray[loop].TextLabel = 0;
        MapZoneArray[loop].x1 = 0;
        MapZoneArray[loop].y1 = 0;
        MapZoneArray[loop].z1 = 0;
        MapZoneArray[loop].x2 = 0;
        MapZoneArray[loop].y2 = 0;
        MapZoneArray[loop].z2 = 0;
        MapZoneArray[loop].ZoneType = ZONE_MAP;
        MapZoneArray[loop].ZoneInfoIndex = 0;
    }

    TotalNumberOfMapZones = 1;

    StrCopy((char*)&MapZoneArray[0].InfoLabel, sizeof(MapZoneArray[0].InfoLabel), "THEMAP");
    StrCopy((char*)&MapZoneArray[0].TextLabel, sizeof(MapZoneArray[0].TextLabel), "THEMAP");
    MapZoneArray[0].x1 = -3000;
    MapZoneArray[0].y1 = -3000;
    MapZoneArray[0].z1 = -3000 + 1000;
    MapZoneArray[0].x2 = 3000;
    MapZoneArray[0].y2 = 3000;
    MapZoneArray[0].z2 = MaxZCoord;
    MapZoneArray[0].Level = LEVEL_GENERIC;
}

void CTheZones::UpdateCurrentLevel()
{
    CVector playerPosn = FindPlayerCoors();
    m_CurrLevel = GetLevelFromPosition(&playerPosn);
}

void CTheZones::CreateZone(char* pNewInfoLabel, eZoneType NewZoneType, float NewX1, float NewY1, float NewZ1, float NewX2, float NewY2, float NewZ2, eLevelName level,
                           char* pTextLabel)
{
    float temp_float;
    uint16 NameLength;
    uint16 loop;
    char InfoLabel[8], TextLabel[8];

    if (NewX1 > NewX2)
    {
        temp_float = NewX1;
        NewX1 = NewX2;
        NewX2 = temp_float;
    }

    if (NewY1 > NewY2)
    {
        temp_float = NewY1;
        NewY1 = NewY2;
        NewY2 = temp_float;
    }

    if (NewZ1 > NewZ2)
    {
        temp_float = NewZ1;
        NewZ1 = NewZ2;
        NewZ2 = temp_float;
    }

    NameLength = (uint32)(strlen(pNewInfoLabel));

    for (loop = 0; loop < NameLength; loop++)
    {
        if (pNewInfoLabel[loop] >= 'a' && pNewInfoLabel[loop] <= 'z')
            pNewInfoLabel[loop] -= 32;
    }

    strncpy(InfoLabel, pNewInfoLabel, 7);
    InfoLabel[7] = 0;

    NameLength = (uint32)(strlen(pTextLabel));

    for (loop = 0; loop < NameLength; loop++)
    {
        if (pTextLabel[loop] >= 'a' && pTextLabel[loop] <= 'z')
            pTextLabel[loop] -= 32;
    }

    strncpy(TextLabel, pTextLabel, 7);
    TextLabel[7] = 0;

    switch (NewZoneType)
    {
        case ZONE_NAVIGATION:
        case ZONE_LOCAL_NAVIGATION:
            if (TotalNumberOfNavigationZones >= MAX_NAVIGATION_ZONES)
            {
                CFileMgr::LogError("the map has more than %d zones, the rest is left out", MAX_NAVIGATION_ZONES);
                break;
            }

            StrCopy((char*)&NavigationZoneArray[TotalNumberOfNavigationZones].InfoLabel, sizeof(NavigationZoneArray[TotalNumberOfNavigationZones].InfoLabel), InfoLabel);
            StrCopy((char*)&NavigationZoneArray[TotalNumberOfNavigationZones].TextLabel, sizeof(NavigationZoneArray[TotalNumberOfNavigationZones].TextLabel), TextLabel);

            NavigationZoneArray[TotalNumberOfNavigationZones].ZoneType = NewZoneType;

            NavigationZoneArray[TotalNumberOfNavigationZones].x1 = NewX1;
            NavigationZoneArray[TotalNumberOfNavigationZones].y1 = NewY1;
            NavigationZoneArray[TotalNumberOfNavigationZones].z1 = NewZ1;

            NavigationZoneArray[TotalNumberOfNavigationZones].x2 = NewX2;
            NavigationZoneArray[TotalNumberOfNavigationZones].y2 = NewY2;
            NavigationZoneArray[TotalNumberOfNavigationZones].z2 = NewZ2;

            NavigationZoneArray[TotalNumberOfNavigationZones].Level = level;

            AssignZoneInfoForThisZone(TotalNumberOfNavigationZones);

            TotalNumberOfNavigationZones++;
            break;
        case ZONE_MAP:
            if (TotalNumberOfMapZones >= MAX_MAP_ZONES)
            {
                CFileMgr::LogError("the map has more than %d map zones, the rest is left out", MAX_MAP_ZONES);
                break;
            }

            StrCopy((char*)&MapZoneArray[TotalNumberOfMapZones].InfoLabel, sizeof(MapZoneArray[TotalNumberOfMapZones].InfoLabel), InfoLabel);
            StrCopy((char*)&MapZoneArray[TotalNumberOfMapZones].TextLabel, sizeof(MapZoneArray[TotalNumberOfMapZones].TextLabel), TextLabel);

            MapZoneArray[TotalNumberOfMapZones].ZoneType = ZONE_MAP;

            MapZoneArray[TotalNumberOfMapZones].x1 = NewX1;
            MapZoneArray[TotalNumberOfMapZones].y1 = NewY1;
            MapZoneArray[TotalNumberOfMapZones].z1 = NewZ1;

            MapZoneArray[TotalNumberOfMapZones].x2 = NewX2;
            MapZoneArray[TotalNumberOfMapZones].y2 = NewY2;
            MapZoneArray[TotalNumberOfMapZones].z2 = NewZ2;

            MapZoneArray[TotalNumberOfMapZones].Level = level;

            TotalNumberOfMapZones++;
            break;
    }
}

bool CTheZones::DoesPointLieWithinZoneWithGivenName(const CVector* pPoint, uint64 FindZoneInt, eZoneType ZType)
{
    CZone* CurrZone;
    uint16 FindIndex;

    switch (ZType)
    {
        case ZONE_NAVIGATION:
            for (FindIndex = 0; FindIndex < TotalNumberOfNavigationZones; FindIndex++)
            {
                CurrZone = GetNavigationZone(FindIndex);
                if (CurrZone->TextLabel == FindZoneInt)
                {
                    if (PointLiesWithinZone(pPoint, CurrZone))
                        return true;
                }
            }
            break;
        case ZONE_INFORMATION:
            for (FindIndex = 0; FindIndex < TotalNumberOfNavigationZones; FindIndex++)
            {
                CurrZone = GetNavigationZone(FindIndex);
                if (CurrZone->InfoLabel == FindZoneInt)
                {
                    if (PointLiesWithinZone(pPoint, CurrZone))
                        return true;
                }
            }
            break;
    }

    return false;
}

int16 CTheZones::FindZoneByLabelAndReturnIndex(char* FindLabel, eZoneType ZType)
{
    CZone* CurrZone;
    uint64 FindInt = 0;
    uint16 FindIndex;

    strcpy((char*)&FindInt, FindLabel);

    switch (ZType)
    {
        case ZONE_INFORMATION:
            for (FindIndex = 0; FindIndex < TotalNumberOfNavigationZones; FindIndex++)
            {
                CurrZone = GetNavigationZone(FindIndex);
                if (CurrZone->InfoLabel == FindInt)
                    return FindIndex;
            }
            break;
    }

    return -1;
}

void CTheZones::Update()
{
    ZoneScopedN("CTheZones::Update");
    static uint32 CountSeconds = CTimer::GetTimeInMilliseconds() - 5000;

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        if (CTimer::GetTimeInMilliseconds() - CountSeconds > 5000)
        {
            UpdateCurrentLevel();
            CountSeconds = CTimer::GetTimeInMilliseconds();
        }
    }
    else
    {
        CountSeconds = CTimer::GetTimeInMilliseconds();
    }
}
