#pragma once

#include "../Core/_types.h"

enum eLevelName
{
    LEVEL_GENERIC,
    LEVEL_LOSANGELES,
    LEVEL_SANFRANCISCO,
    LEVEL_LASVEGAS,
    MAX_LEVELS,
};

enum eVisibleArea
{
    AREA_MAIN_MAP,
    AREA_HOTEL,
    AREA_MANSION,
    AREA_BANK,
    AREA_MALL,
    AREA_STRIP_CLUB,
    AREA_LAWYERS,
    AREA_COFFEE_SHOP,
    AREA_CONCERT_HALL,
    AREA_STUDIO,
    AREA_RIFLE_RANGE,
    AREA_BIKER_BAR,
    AREA_POLICE_STATION,
    AREA_EVERYWHERE,
    AREA_DIRT,
    AREA_BLOOD,
    AREA_OVALRING,
    AREA_MALIBU_CLUB,
    AREA_PRINT_WORKS,
    MAX_VISIBLE_AREAS,
};

// the CD stream's channels; the stencil shadows' light direction, from the time cycle's shadow direction
#define GAME_NUM_CD_STREAM_CHANNELS 5
#define GAME_STENCIL_SHADOW_DIR_SCALE 2.0f
#define GAME_STENCIL_SHADOW_DIR_Z (-1.5f)

class CGame
{
public:
    static int32 currArea;
    static rw::Matrix* m_pWorkingMatrix1;
    static rw::Matrix* m_pWorkingMatrix2;
    static bool InitialiseOnceBeforeRW();
    static bool InitialiseRenderWare();
    static bool InitialiseEssentialsAfterRW();
    static bool InitialiseCoreDataAfterRW();
    static void ShutdownRenderWare();
    static void FinalShutdown();
    static bool Init1();
    static bool Init2();
    static bool Init3();
    static bool Initialise(const char* pDatFile);
    static void Process();
    static bool CanSeeOutSideFromCurrArea();
    static bool CanSeeWaterFromCurrArea();
    static bool Shutdown();
};

// the txd slot of the game's own textures
extern "C" int32 gameTxdSlot;
