#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

#define NUM_AUDIO_SPHERES 3
#define NUM_AUDIO_BOXES 158

class CAudioZoneData
{
public:
    char m_Name[8];
    int16 m_Sound;
    int16 m_bActive : 1;
};

class CAudioSphere : public CAudioZoneData
{
public:
    CVector m_Coors;
    float m_Range;
};

class CAudioBox : public CAudioZoneData
{
public:
    int16 m_iMinX;
    int16 m_iMinY;
    int16 m_iMinZ;
    int16 m_iMaxX;
    int16 m_iMaxY;
    int16 m_iMaxZ;
    float GetMinX()
    {
        return m_iMinX / 8.0f;
    }
    float GetMinY()
    {
        return m_iMinY / 8.0f;
    }
    float GetMinZ()
    {
        return m_iMinZ / 8.0f;
    }
    float GetMaxX()
    {
        return m_iMaxX / 8.0f;
    }
    float GetMaxY()
    {
        return m_iMaxY / 8.0f;
    }
    float GetMaxZ()
    {
        return m_iMaxZ / 8.0f;
    }
    void SetMinCoors(CVector Val)
    {
        m_iMinX = Val.x * 8.0f;
        m_iMinY = Val.y * 8.0f;
        m_iMinZ = Val.z * 8.0f;
    }
    void SetMaxCoors(CVector Val)
    {
        m_iMaxX = Val.x * 8.0f;
        m_iMaxY = Val.y * 8.0f;
        m_iMaxZ = Val.z * 8.0f;
    }
};

class CAudioZones
{
public:
    static CAudioSphere m_aSpheres[NUM_AUDIO_SPHERES];
    static CAudioBox m_aBoxes[NUM_AUDIO_BOXES];
    static int32 m_NumSpheres;
    static int32 m_NumBoxes;
    static int32 m_NumActiveSpheres;
    static int32 m_NumActiveBoxes;
    static int32 m_aActiveSpheres[10];
    static int32 m_aActiveBoxes[10];
    static void Init();
    static void Update(bool bForceUpdate, CVector TestCoors);
    static void RegisterAudioSphere(char* pName, int32 Sound, bool bActive, float CoorsX, float CoorsY, float CoorsZ, float Range);
    static void RegisterAudioBox(char* pName, int32 Sound, bool bActive, float MinCoorsX, float MinCoorsY, float MinCoorsZ, float MaxCoorsX, float MaxCoorsY, float MaxCoorsZ);
    static void SwitchAudioZone(char* pName, bool bNewActive);
};

enum
{
    AZ_DESERT,
    AZ_GRASSLAND,
    AZ_FORREST,
    AZ_CITY,
    AZ_BISTRO,
    AZ_BEACHPARTY,
    AZ_HOUSEPARTY,
    AZ_SFHUB,
    AZ_REFINERY,
    AZ_AIRPORT,
    AZ_AWARDCEREMONY,
    AZ_MUSAK,
    AZ_SHIPDECK,
    AZ_LOUD,
    AZ_ROOM,
    AZ_RADIOROOM,
    AZ_CRACKLAB,
    AZ_CASINO,
    AZ_HOSPITAL,
    AZ_AREA69,
    AZ_ABATTOIR,
    AZ_SEVEN11,
    AZ_AIRPORTINTERIOR,
    AZ_DAMGENERATORSINTERIOR,
    AZ_OFFTRACKBETTING,
    AZ_OFFICE,
    AZ_HOUSE,
    AZ_GYM,
    AZ_BAR,
    AZ_CLUB,
    AZ_RADIO,
    AZ_HIFI,
    AZ_MOTEL,
    AZ_CELLBLOCK,
    AZ_PLEASUREDOMES,
    AZ_STORE,
    AZ_JETINT,
    AZ_COUNTRYBAR,
    AZ_TRAILERINT,
    AZ_POICESTATION,
    AZ_BONDAGE,
    AZ_STADIUM,
    AZ_HIPHOPSTORE,
    AZ_COOLSTORE,
    AZ_FASTFOOD,
    AZ_DINER,
    AZ_RADIOSTORE,
    AZ_SEXSHOP,
    AZ_AMMUNATION,
    AZ_GARAGE,
    AZ_WAREHOUSE,
    AZ_CARGOJETINT,
    AZ_RADIO_CLASSIC_HIP_HOP,
    AZ_RADIO_COUNTRY,
    AZ_RADIO_CLASSIC_ROCK,
    AZ_RADIO_DISCO_FUNK_SOUL,
    AZ_RADIO_HOUSE_CLASSICS,
    AZ_RADIO_MODERN_HIP_HOP,
    AZ_RADIO_MODERN_ROCK,
    AZ_RADIO_NEW_JACK_SWING,
    AZ_RADIO_REGGAE,
    AZ_RADIO_RARE_GROOVE,
    AZ_RADIO_TALK,
    AZ_RADIO_POLICE,
    AZ_ELECTRICAL_STORE,
    AZ_VIDEOGAME,
    AZ_STRIP_CLUB,
    AZ_STRIP_CLUB2,
};
