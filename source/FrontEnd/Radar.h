#pragma once

#include "../Core/Maths/Rect.h"
#include "../Core/Maths/Vector.h"
#include "../Core/Maths/Vector2D.h"
#include "../Core/_types.h"

#define NUM_RADAR_TRACES 175

// the radar map's tiles per side (gRadarTextures holds RADAR_NUM_TILES * RADAR_NUM_TILES)
#define RADAR_NUM_TILES 12
// a radar tile's side and the map's half width, in world units: the map runs from -3000 to 3000 each way
// (RADAR_NUM_TILES tiles of 500)
#define RADAR_TILE_SIZE 500
#define RADAR_MAP_HALF_WIDTH 3000.0f // same as WORLD_HALF_SIZE (World.h), for Frontend.cpp

// the radar's place on the 640 x 448 screen that SCREEN_SCALE_X and SCREEN_SCALE_Y scale from: its left edge, its top
// as a distance up from the screen's bottom, and its size
#define RADAR_LEFT 40.0f
#define RADAR_TOP_FROM_BOTTOM 104.0f
// round, as many pixels wide as high under HUD_SCALE_X, where the original was 94 wide
#define RADAR_HEIGHT 76.0f
#define RADAR_WIDTH (RADAR_HEIGHT / SCREEN_UNIT_ASPECT)

// CRadar::m_radarRange, in world units: on foot, zooming out with the vehicle's speed (or a plane's height / 200) from
// RADAR_ZOOM_OUT_START to RADAR_ZOOM_OUT_END, and the frontend map's
#define RADAR_MIN_RANGE 180.0f
#define RADAR_MAX_RANGE 350.0f
#define RADAR_PLANE_MIN_RANGE 340.0f
#define RADAR_FRONTEND_MAP_RANGE 2990.0f
#define RADAR_ZOOM_OUT_START 0.3f
#define RADAR_ZOOM_OUT_END 0.9f

// a blip's handle (GetNewUniqueBlipIndex): its ms_RadarTrace index in the low 16 bits and its slot's reference count
// (1 to BLIP_MAX_REFERENCE) above
#define BLIP_INDEX_MASK 0xffff
#define BLIP_REFERENCE_SHIFT 16
#define BLIP_MAX_REFERENCE 0xfffe

// the map legend's entries for arrow blips (MapLegendList, AddBlipToLegendList): negative, where a sprite blip's entry
// is its sprite, and ArrowBlipColour is indexed by their negation
#define LEGEND_ARROW_COORDS (-1)
#define LEGEND_ARROW_OBJECT (-2)
#define LEGEND_ARROW_FRIEND (-3) // a friendly car or char
#define LEGEND_ARROW_ENEMY (-4)  // any other car or char
#define LEGEND_ARROW_OTHER (-5)
#define NUM_LEGEND_ARROW_COLOURS 6 // ArrowBlipColour's size, indexed 1 to 5

// the frontend map's timings, in milliseconds: the legend's arrow icon steps through its three shapes, and the player's
// sprite flashes on and off
#define LEGEND_ARROW_SHAPE_TIME 600
#define MAP_PLAYER_FLASH_ON_TIME 500
#define MAP_PLAYER_FLASH_OFF_TIME 200
// how far from the map's centre (MAP_OFFSET_X and MAP_OFFSET_Y) LimitToMap keeps a point outside the options menu, on
// the 640 x 448 screen
#define MAP_LIMIT_HALF_SIZE 140

// sRadarTrace::nColour's indices (CRadar::GetRadarTraceColour; 5 and 6 repeat red and blue). Any other value is an
// RGBA colour
#define BLIP_COLOUR_RED 0
#define BLIP_COLOUR_GREEN 1
#define BLIP_COLOUR_BLUE 2
#define BLIP_COLOUR_WHITE 3
#define BLIP_COLOUR_YELLOW 4
#define BLIP_COLOUR_RED_ALT 5
#define BLIP_COLOUR_BLUE_ALT 6
#define BLIP_COLOUR_THREAT 7 // red, or blue for a friendly blip
#define BLIP_COLOUR_DESTINATION 8
// the scripts' blips and their 3d markers
#define BLIP_SCALE_SCRIPT 3
#define BLIP_MARKER_SET_ALPHA 228
#define BLIP_MARKER_SET_PERIOD 2048

// the radar's blip sprites (RadarBlipSprites's indices)
enum
{
    RADAR_SPRITE_NONE,
    RADAR_SPRITE_BORDER,
    RADAR_SPRITE_CENTRE,
    RADAR_SPRITE_MAP_HERE,
    RADAR_SPRITE_NORTH,
    RADAR_SPRITE_AIRYARD,
    RADAR_SPRITE_GUN,
    RADAR_SPRITE_BARBERS,
    RADAR_SPRITE_BIG_SMOKE,
    RADAR_SPRITE_BOATYARD,
    RADAR_SPRITE_BURGERSHOT,
    RADAR_SPRITE_BULLDOZER,
    RADAR_SPRITE_CAT_PINK,
    RADAR_SPRITE_CESAR,
    RADAR_SPRITE_CHICKEN,
    RADAR_SPRITE_CJ,
    RADAR_SPRITE_CRASH1,
    RADAR_SPRITE_DINER,
    RADAR_SPRITE_EMMETGUN,
    RADAR_SPRITE_ENEMYATTACK,
    RADAR_SPRITE_FIRE,
    RADAR_SPRITE_GIRLFRIEND,
    RADAR_SPRITE_HOSPITAL,
    RADAR_SPRITE_LOCO,
    RADAR_SPRITE_MADDOG,
    RADAR_SPRITE_MAFIA,
    RADAR_SPRITE_MCSTRAP,
    RADAR_SPRITE_MOD_GARAGE,
    RADAR_SPRITE_OGLOC,
    RADAR_SPRITE_PIZZA,
    RADAR_SPRITE_POLICE,
    RADAR_SPRITE_PROPERTY_GREEN,
    RADAR_SPRITE_PROPERTY_RED,
    RADAR_SPRITE_RACE,
    RADAR_SPRITE_RYDER,
    RADAR_SPRITE_SAVEHOUSE,
    RADAR_SPRITE_SCHOOL,
    RADAR_SPRITE_MYSTERY,
    RADAR_SPRITE_SWEET,
    RADAR_SPRITE_TATTOO,
    RADAR_SPRITE_TRUTH,
    RADAR_SPRITE_WAYPOINT,
    RADAR_SPRITE_TORENO_RANCH,
    RADAR_SPRITE_TRIADS,
    RADAR_SPRITE_TRIADS_CASINO,
    RADAR_SPRITE_TSHIRT,
    RADAR_SPRITE_WOOZIE,
    RADAR_SPRITE_ZERO,
    RADAR_SPRITE_DATE_DISCO,
    RADAR_SPRITE_DATE_DRINK,
    RADAR_SPRITE_DATE_FOOD,
    RADAR_SPRITE_TRUCK,
    RADAR_SPRITE_CASH,
    RADAR_SPRITE_FLAG,
    RADAR_SPRITE_GYM,
    RADAR_SPRITE_IMPOUND,
    RADAR_SPRITE_RUNWAY_LIGHT,
    RADAR_SPRITE_RUNWAY,
    RADAR_SPRITE_GANG_B,
    RADAR_SPRITE_GANG_P,
    RADAR_SPRITE_GANG_Y,
    RADAR_SPRITE_GANG_N,
    RADAR_SPRITE_GANG_G,
    RADAR_SPRITE_SPRAY,
    MAX_RADAR_SPRITE_BLIPS,
};

class CEntryExit;
class CRGBA;
class CSprite2d;

// ShowRadarTraceWithHeight's blip shapes, where the blip is against the player
enum
{
    BLIP_HEIGHER_THAN_PLAYER,
    BLIP_LOWER_THAN_PLAYER,
    BLIP_LEVEL_TO_PLAYER,
};

enum eBlipType
{
    BLIPTYPE_UNUSED,
    BLIPTYPE_CAR,
    BLIPTYPE_CHAR,
    BLIPTYPE_OBJECT,
    BLIPTYPE_COORDS,
    BLIPTYPE_CONTACT,
    BLIPTYPE_SEARCHLIGHT,
    BLIPTYPE_PICKUP,
    BLIPTYPE_AIRSTRIP,
};

enum eBlipDisplay
{
    BLIPDISPLAY_NEITHER,
    BLIPDISPLAY_MARKERONLY,
    BLIPDISPLAY_BLIPONLY,
    BLIPDISPLAY_BOTH,
};

enum eCoordBlipAppearance
{
    COORD_BLIP_APPEARANCE_NORMAL,
    COORD_BLIP_APPEARANCE_FRIEND,
    COORD_BLIP_APPEARANCE_ENEMY,
};

// the airstrips planes get a runway blip for (airstrip_table's indices)
enum
{
    RADAR_AIRSTRIP_LA,
    RADAR_AIRSTRIP_SF,
    RADAR_AIRSTRIP_VEGAS,
    RADAR_AIRSTRIP_DESERT,
    RADAR_AIRSTRIP_MAX,
};

typedef struct
{
    uint32 nColour;
    int32 PoolIndex;
    CVector position;
    uint16 ReferenceIndex;
    float fBlipMarkerScale;
    int16 nBlipScale;
    CEntryExit* pEntryExit;
    int8 nBlipSprite;
    uint8 bBright : 1;
    uint8 bTrackingBlip : 1;
    uint8 bShortRange : 1;
    uint8 bFriendly : 1;
    uint8 bBlipRemain : 1;
    uint8 bBlipFade : 1;
    uint8 nCoordBlipAppearance : 2;
    uint8 nBlipDisplayFlag : 2;
    uint8 BlipType : 4;
} sRadarTrace;

class CRadar
{
public:
    static sRadarTrace ms_RadarTrace[NUM_RADAR_TRACES];
    // set while a shop puts the player off the map: no blips and the map centred on nothing
    static bool ms_bPlayerIsOffTheMap;
    static float m_radarRange;
    static CRect m_radarRect;
    static CVector2D vec2DRadarOrigin;
    static int16 MapLegendList[NUM_RADAR_TRACES];
    static uint16 MapLegendCounter;
    static CRGBA ArrowBlipColour[NUM_LEGEND_ARROW_COLOURS];

private:
    static int32 airstrip_blip;
    static uint8 airstrip_location;

public:
    static CSprite2d RadarBlipSprites[MAX_RADAR_SPRITE_BLIPS];

private:
    static void ClearActualBlip(int32 ActualIndex);

public:
    static void Initialise();
    static void LoadTextures();
    static void RequestMapSection(int32 x, int32 y);
    static void RemoveMapSection(int32 x, int32 y);
    static void Shutdown();
    static int32 GetNewUniqueBlipIndex(int32 ArrayIndex);
    static int32 GetActualBlipArrayIndex(int32 Index);
    static bool DisplayThisBlip(int32 nIndex, int8 force);
    static float LimitRadarPoint(CVector2D& radarPt);
    static void LimitToMap(float* pXPos, float* pYPos);
    static uint8 CalculateBlipAlpha(float AlphaMultiplier);
    static void TransformRadarPointToScreenSpace(CVector2D& screenPt, const CVector2D& radarPt);
    static void TransformRealWorldPointToRadarSpace(CVector2D& radarPt, const CVector2D& worldPt);
    static void TransformRadarPointToRealWorldSpace(CVector2D& worldPt, const CVector2D& radar);
    static void TransformRealWorldToTexCoordSpace(CVector2D& texCoord, const CVector2D& worldPt, int32 tileX, int32 tileY);
    static uint32 GetRadarTraceColour(uint32 nColourIndex, bool bBrightness, bool bFriend);
    static int32 SetCoordBlip(eBlipType BlpType, CVector vecPosition, uint32 nColour, eBlipDisplay DispFlag, const char* pScriptName);
    static int32 SetShortRangeCoordBlip(eBlipType BlpType, CVector vecPosition, uint32 nColour, eBlipDisplay DispFlag, char* pScriptName);
    static int32 SetEntityBlip(eBlipType BlpType, int32 IndexInPool, uint32 nColour, eBlipDisplay DispFlag, const char* pScriptName);
    static void ClearBlipForEntity(eBlipType BlpType, int32 IndexInPool);
    static void ClearBlip(int32 nIndex);
    static void ChangeBlipColour(int32 nIndex, uint32 nNewColour);
    static void ChangeBlipScale(int32 nIndex, int32 NewScale);
    static void ChangeBlipDisplay(int32 nIndex, eBlipDisplay DispFlag);
    static void SetBlipSprite(int32 nIndex, int32 BlipSprite);
    static void SetBlipAlwaysDisplayInZoom(int32 nIndex, bool bAlwaysDisplay);
    static void SetCoordBlipAppearance(int32 nIndex, uint8 Appearance);
    static void SetBlipFriendly(int32 nIndex, bool bBlipIsFriendly);
    static void SetBlipEntryExit(int32 nIndex, CEntryExit* pEntryExit);
    static void SetupRadarRect(int32 x, int32 y);
    static void StreamRadarSections(int32 x, int32 y);
    static void StreamRadarSections(const CVector& posn);
    static void RemoveRadarSections();
    static void Draw3dMarkers();
    static void InitFrontEndMap();
    static void CalculateCachedSinCos();
    static void DrawRotatingRadarSprite(CSprite2d* pSprite, float fXPos, float fYPos, float angle, uint32 Width, uint32 Height, CRGBA colour);
    static void DrawYouAreHereSprite(float fXPos, float fYPos);
    static void AddBlipToLegendList(bool ArrowBlip, int32 BlipIndex);
    static void SetRadarMarkerState(int32 ActualIndex, bool NewState);
    static void DrawRadarMask();
    static void SetMapCentreToPlayerCoords();
    static void DrawCoordBlip(int32 BlipIndex, bool bDrawSpriteBlip);
    static void DrawEntityBlip(int32 BlipIndex, bool bDrawSpriteBlip);
    static void ShowRadarTraceWithHeight(float fXPos, float fYPos, uint32 Size, uint8 R, uint8 G, uint8 B, uint8 A, uint8 h);
    static void DrawMap();
    static void DrawBlips();
    static void DrawRadarSection(int32 x, int32 y);
    static void DrawRadarMap();
    static void DrawRadarSectionMap(int32 x, int32 y, CRect Pos);
    static void DrawLegend(int32 x_position, int32 y_position, int32 legend_list_num);
    static void DrawAreaOnRadar(const CRect& rect, const CRGBA& rgba, bool bFullMap);
    static void SetupAirstripBlips();
    static void DrawRadarSprite(uint16 SpriteID, float fXPos, float fYPos, uint8 Alpha);
    static int32 ClipRadarPoly(CVector2D* pClipVerts, const CVector2D* pVerts);
};
