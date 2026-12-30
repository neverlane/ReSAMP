#include "Radar.h"

#include "../App/Skeleton.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Network/NetGame.h"
#include "../Network/Pools/GangZonePool.h"
#include "../Network/Pools/PlayerPool.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Color.h"
#include "../Renderer/Font.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../Renderer/ScreenScale.h"
#include "../Renderer/Sprite2d.h"
#include "../Scripts/Script.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include "../World/Camera/Camera.h"
#include "../World/Entity/Entity.h"
#include "../World/EntryExits.h"
#include "../World/Game.h"
#include "../World/Objects/Object.h"
#include "../World/Pickups.h"
#include "../World/Pools.h"
#include "../World/Scene/Effects/SpecialFX.h"
#include "../World/Scene/FrameView.h"
#include "../World/Streaming/Streaming.h"
#include "../World/World.h"
#include "../World/Zones.h"
#include "Frontend.h"
#include "Hud.h"
#include "HudColour.h"
#include "Text.h"

#include <tracy/Tracy.hpp>

#include <stdio.h>
#include <vector>

uint16 CRadar::MapLegendCounter;
int32 gRadarTextures[RADAR_NUM_TILES * RADAR_NUM_TILES];

// optimisation: the untextured blip shapes are gathered into one triangle list per pass of DrawBlips instead of a draw
// per shape; a textured sprite flushes them first so the order stays. vertex alpha is on for the whole list (alpha 255
// blends to the same pixels) and the state the last shape would have left is put back after
#define RADAR_TRACE_BATCH_QUADS 256
static rw::RWDEVICE::Im2DVertex aRadarTraceVerts[RADAR_TRACE_BATCH_QUADS * 4];
static uint16 aRadarTraceIndices[RADAR_TRACE_BATCH_QUADS * 6];
static int32 nRadarTraceQuads;
static bool bRadarTraceVertexAlphaAfter;

static void FlushRadarTraces()
{
    if (nRadarTraceQuads == 0)
        return;
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::im2d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, aRadarTraceVerts, nRadarTraceQuads * 4, aRadarTraceIndices, nRadarTraceQuads * 6);
    rw::SetRenderState(rw::VERTEXALPHA, bRadarTraceVertexAlphaAfter);
    nRadarTraceQuads = 0;
}

// the corners as CSprite2d::Draw2DPolygon takes them, the vertices in the order its SetVertices puts them
static void AddRadarTraceQuad(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, const CRGBA& rgba, bool bVertexAlphaAfter)
{
    if (nRadarTraceQuads == RADAR_TRACE_BATCH_QUADS)
        FlushRadarTraces();

    float corners[4][2] = {{x3, y3}, {x4, y4}, {x2, y2}, {x1, y1}};
    rw::RWDEVICE::Im2DVertex* pVerts = &aRadarTraceVerts[nRadarTraceQuads * 4];
    for (int32 i = 0; i < 4; i++)
    {
        pVerts[i].setScreenX(corners[i][0]);
        pVerts[i].setScreenY(corners[i][1]);
        pVerts[i].setScreenZ(CSprite2d::NearScreenZ);
        pVerts[i].setRecipCameraZ(CSprite2d::RecipNearClip);
        pVerts[i].setU(0.0f, CSprite2d::RecipNearClip);
        pVerts[i].setV(0.0f, CSprite2d::RecipNearClip);
        pVerts[i].setColor(rgba.red, rgba.green, rgba.blue, rgba.alpha);
    }
    CSprite2d::AddTrilistIndices(&aRadarTraceIndices[nRadarTraceQuads * 6], nRadarTraceQuads * 4);
    nRadarTraceQuads++;
    bRadarTraceVertexAlphaAfter = bVertexAlphaAfter;
}

struct sAirStripStruct
{
    float pos_x;
    float pos_y;
    float direction;
    float length;
};

sAirStripStruct airstrip_table[RADAR_AIRSTRIP_MAX] = {
    {1750.0f, -2494.0f, 180.0f, 1000.0f},
    {-1373.0f, 120.0f, 315.0f, 1500.0f},
    {1478.0f, 1461.0f, 90.0f, 1200.0f},
    {175.0f, 2502.0f, 180.0f, 1000.0f},
};

sFilename RadarBlipSpriteFilenames[MAX_RADAR_SPRITE_BLIPS] = {
    {"", ""},
    {"", ""},
    {"radar_centre", ""},
    {"arrow", ""},
    {"radar_north", ""},
    {"radar_airYard", ""},
    {"radar_ammugun", ""},
    {"radar_barbers", ""},
    {"radar_BIGSMOKE", ""},
    {"radar_boatyard", ""},
    {"radar_burgerShot", ""},
    {"radar_bulldozer", ""},
    {"radar_CATALINAPINK", ""},
    {"radar_CESARVIAPANDO", ""},
    {"radar_chicken", ""},
    {"radar_CJ", ""},
    {"radar_CRASH1", ""},
    {"radar_diner", ""},
    {"radar_emmetGun", ""},
    {"radar_enemyAttack", ""},
    {"radar_fire", ""},
    {"radar_girlfriend", ""},
    {"radar_hostpitaL", ""},
    {"radar_LocoSyndicate", ""},
    {"radar_MADDOG", ""},
    {"radar_mafiaCasino", ""},
    {"radar_MCSTRAP", ""},
    {"radar_modGarage", ""},
    {"radar_OGLOC", ""},
    {"radar_pizza", ""},
    {"radar_police", ""},
    {"radar_propertyG", ""},
    {"radar_propertyR", ""},
    {"radar_race", ""},
    {"radar_RYDER", ""},
    {"radar_saveGame", ""},
    {"radar_school", ""},
    {"radar_qmark", ""},
    {"radar_SWEET", ""},
    {"radar_tattoo", ""},
    {"radar_THETRUTH", ""},
    {"radar_waypoint", ""},
    {"radar_TorenoRanch", ""},
    {"radar_triads", ""},
    {"radar_triadsCasino", ""},
    {"radar_tshirt", ""},
    {"radar_WOOZIE", ""},
    {"radar_ZERO", ""},
    {"radar_dateDisco", ""},
    {"radar_dateDrink", ""},
    {"radar_dateFood", ""},
    {"radar_truck", ""},
    {"radar_cash", ""},
    {"radar_flag", ""},
    {"radar_gym", ""},
    {"radar_impound", ""},
    {"radar_light", ""},
    {"radar_runway", ""},
    {"radar_gangB", ""},
    {"radar_gangP", ""},
    {"radar_gangY", ""},
    {"radar_gangN", ""},
    {"radar_gangG", ""},
    {"radar_spray", ""},
};

int16 CRadar::MapLegendList[NUM_RADAR_TRACES];
CRGBA CRadar::ArrowBlipColour[6];
sRadarTrace CRadar::ms_RadarTrace[NUM_RADAR_TRACES];
bool CRadar::ms_bPlayerIsOffTheMap;
CVector2D CRadar::vec2DRadarOrigin;
float CRadar::m_radarRange;
CRect CRadar::m_radarRect;
static float gTransformHeading;
static float gTransformSin;
static float gTransformCos;
int32 CRadar::airstrip_blip;
uint8 CRadar::airstrip_location;
CSprite2d CRadar::RadarBlipSprites[MAX_RADAR_SPRITE_BLIPS];

struct SDrawnBlip
{
    sRadarTrace trace;
    CVector vecPosition;            // outside
    float fHeading;
    float fSearchLightRadius;
    uint32 nColour;
};

// the game's part of what's drawn, copied by TakeDrawn
static struct
{
    std::vector<SDrawnBlip> aBlips;            // in ms_RadarTrace's order
    bool bOutside;
    bool bMap;            // the tiles, not only the blips
    bool bOffTheMap;
    int32 nRadarZoom;
    bool bShowBlipOnAllLevels;
    uint32 nRealTicks30;
    uint8 nAirstrip;

    CVector vecPlayer;
    struct
    {
        bool bShown;
        bool bHidden;
        CVector vecPosition;
        float fHeading;
    } aPlayers[2];
    bool bInVehicle;
    bool bInPlane;
    CVector vecVehicle;
    float fHorizon;            // the plane's pitch, degrees
} s_drawn;

// the radar's size and position are given for a 640 x 448 screen (Skeleton.h's SCREEN_SCALE_X and SCREEN_SCALE_Y)

void CRadar::DrawRadarMask()
{
    CVector2D radarCorners[4] = {CVector2D(-1.0f, 1.0f), CVector2D(1.0f, 1.0f), CVector2D(1.0f, -1.0f), CVector2D(-1.0f, -1.0f)};
    CVector2D screenPt[8];
    CVector2D radarPt;
    int32 i, j;

    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::ALPHATESTFUNC, rw::ALPHAALWAYS);

    for (i = 0; i < 4; i++)
        TransformRadarPointToScreenSpace(screenPt[i], radarCorners[i]);

    CSprite2d::SetMaskVertices(4, (float*)screenPt, rw::im2d::GetFarZ());
    rw::im2d::RenderPrimitive(rw::PRIMTYPETRIFAN, CSprite2d::maVertices, 4);

    for (i = 0; i < 4; i++)
    {
        radarPt = radarCorners[i];
        TransformRadarPointToScreenSpace(screenPt[0], radarPt);
        for (j = 0; j < 7; j++)
        {
            radarPt.x = CMaths::Cos(j * HALFPI / 6.0f) * radarCorners[i].x;
            radarPt.y = CMaths::Sin(j * HALFPI / 6.0f) * radarCorners[i].y;
            TransformRadarPointToScreenSpace(screenPt[j + 1], radarPt);
        }
        CSprite2d::SetMaskVertices(8, (float*)screenPt, CSprite2d::NearScreenZ);
        rw::im2d::RenderPrimitive(rw::PRIMTYPETRIFAN, CSprite2d::maVertices, 8);
    }

    rw::SetRenderState(rw::ALPHATESTFUNC, rw::ALPHAGREATER);
}

void CRadar::StreamRadarSections(const CVector& posn)
{
    int32 tileX = CMaths::Floor((posn.x + WORLD_HALF_SIZE) / RADAR_TILE_SIZE);
    int32 tileY = CMaths::Ceil((RADAR_NUM_TILES - 1) - (posn.y + WORLD_HALF_SIZE) / RADAR_TILE_SIZE);

    if (!CStreaming::IsStreamingDisabled())
        StreamRadarSections(tileX, tileY);
}

void CRadar::Shutdown()
{
    for (int32 Counter = 0; Counter < MAX_RADAR_SPRITE_BLIPS; Counter++)
    {
        RadarBlipSprites[Counter].Delete();
    }
    RemoveRadarSections();
}

void CRadar::InitFrontEndMap()
{
    CalculateCachedSinCos();

    vec2DRadarOrigin.x = vec2DRadarOrigin.y = 0.0f;
    m_radarRange = RADAR_FRONTEND_MAP_RANGE;

    for (uint16 i = 0; i < NUM_RADAR_TRACES; i++)
    {
        MapLegendList[i] = 0;
    }
    MapLegendCounter = 0;

    for (uint8 c = 0; c < NUM_LEGEND_ARROW_COLOURS; c++)
        ArrowBlipColour[c] = CRGBA(0, 0, 0, 0);
}

void CRadar::AddBlipToLegendList(bool ArrowBlip, int32 BlipIndex)
{
    if (FrontEndMenuManager.DisplayingMap)
    {
        int8 type_of_blip = BlipIndex;
        if (ArrowBlip)
        {
            switch (s_drawn.aBlips[BlipIndex].trace.BlipType)
            {
                case BLIPTYPE_CAR:
                case BLIPTYPE_CHAR:
                    type_of_blip = s_drawn.aBlips[BlipIndex].trace.bFriendly ? LEGEND_ARROW_FRIEND : LEGEND_ARROW_ENEMY;
                    break;
                case BLIPTYPE_COORDS:
                    type_of_blip = LEGEND_ARROW_COORDS;
                    break;
                case BLIPTYPE_OBJECT:
                    type_of_blip = LEGEND_ARROW_OBJECT;
                    break;
                default:
                    type_of_blip = LEGEND_ARROW_OTHER;
                    break;
            }
        }

        {
            bool IsFound = false;
            for (uint16 c = 0; c < NUM_RADAR_TRACES; c++)
            {
                if (type_of_blip == MapLegendList[c])
                    IsFound = true;
            }

            if (!IsFound)
            {
                MapLegendList[MapLegendCounter] = type_of_blip;
                MapLegendCounter++;

                if (ArrowBlip)
                {
                    const sRadarTrace& trace = s_drawn.aBlips[BlipIndex].trace;
                    uint32 BlipColour = GetRadarTraceColour(trace.nColour, trace.bBright, trace.bFriendly);
                    ArrowBlipColour[-type_of_blip] = CRGBA(BlipColour >> 24, (BlipColour >> 16) & 0xff, (BlipColour >> 8) & 0xff, 255);
                }
            }
        }
    }
}

void CRadar::LoadTextures()
{
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("hud"));
    for (int32 Counter = 0; Counter < MAX_RADAR_SPRITE_BLIPS; Counter++)
    {
        RadarBlipSprites[Counter].SetTexture(RadarBlipSpriteFilenames[Counter].pBitmapFileName);
    }
    CTxdStore::PopCurrentTxd();
}

int32 CRadar::GetNewUniqueBlipIndex(int32 ArrayIndex)
{
    int32 UniqueId;

    if (ms_RadarTrace[ArrayIndex].ReferenceIndex < BLIP_MAX_REFERENCE)
        ms_RadarTrace[ArrayIndex].ReferenceIndex++;
    else
        ms_RadarTrace[ArrayIndex].ReferenceIndex = 1;

    UniqueId = ArrayIndex | (ms_RadarTrace[ArrayIndex].ReferenceIndex << BLIP_REFERENCE_SHIFT);
    return UniqueId;
}

int32 CRadar::GetActualBlipArrayIndex(int32 Index)
{
    uint32 ReferenceIndexOfThisBlip;
    int32 ArrayIndex;

    if (Index == -1)
        return -1;
    ArrayIndex = (Index & BLIP_INDEX_MASK);
    ReferenceIndexOfThisBlip = (uint32)Index >> BLIP_REFERENCE_SHIFT;
    if (ReferenceIndexOfThisBlip == ms_RadarTrace[ArrayIndex].ReferenceIndex)
    {
        if (ms_RadarTrace[ArrayIndex].bTrackingBlip)
        {
            return ArrayIndex;
        }
        return -1;
    }
    return -1;
}

// prints the entry's name next to its icon, none for the sprites without a name (0 to 2, 4 and 56)
void CRadar::DrawLegend(int32 x_position, int32 y_position, int32 legend_list_num)
{
    char* pText;
    switch (legend_list_num)
    {
        case RADAR_SPRITE_MAP_HERE:
            pText = TheText.Get("LG_01");
            break;
        case RADAR_SPRITE_AIRYARD:
            pText = TheText.Get("LG_02");
            break;
        case RADAR_SPRITE_GUN:
            pText = TheText.Get("LG_03");
            break;
        case RADAR_SPRITE_BARBERS:
            pText = TheText.Get("LG_04");
            break;
        case RADAR_SPRITE_BIG_SMOKE:
            pText = TheText.Get("LG_05");
            break;
        case RADAR_SPRITE_BOATYARD:
            pText = TheText.Get("LG_06");
            break;
        case RADAR_SPRITE_BURGERSHOT:
            pText = TheText.Get("LG_07");
            break;
        case RADAR_SPRITE_CAT_PINK:
            pText = TheText.Get("LG_09");
            break;
        case RADAR_SPRITE_CESAR:
            pText = TheText.Get("LG_10");
            break;
        case RADAR_SPRITE_CHICKEN:
            pText = TheText.Get("LG_11");
            break;
        case RADAR_SPRITE_CJ:
            pText = TheText.Get("LG_12");
            break;
        case RADAR_SPRITE_CRASH1:
            pText = TheText.Get("LG_13");
            break;
        case RADAR_SPRITE_EMMETGUN:
            pText = TheText.Get("LG_15");
            break;
        case RADAR_SPRITE_ENEMYATTACK:
            pText = TheText.Get("LG_16");
            break;
        case RADAR_SPRITE_FIRE:
            pText = TheText.Get("LG_17");
            break;
        case RADAR_SPRITE_GIRLFRIEND:
            pText = TheText.Get("LG_18");
            break;
        case RADAR_SPRITE_HOSPITAL:
            pText = TheText.Get("LG_19");
            break;
        case RADAR_SPRITE_LOCO:
            pText = TheText.Get("LG_20");
            break;
        case RADAR_SPRITE_MADDOG:
            pText = TheText.Get("LG_21");
            break;
        case RADAR_SPRITE_MAFIA:
            pText = TheText.Get("LG_22");
            break;
        case RADAR_SPRITE_MCSTRAP:
            pText = TheText.Get("LG_23");
            break;
        case RADAR_SPRITE_MOD_GARAGE:
            pText = TheText.Get("LG_24");
            break;
        case RADAR_SPRITE_OGLOC:
            pText = TheText.Get("LG_25");
            break;
        case RADAR_SPRITE_PIZZA:
            pText = TheText.Get("LG_26");
            break;
        case RADAR_SPRITE_POLICE:
            pText = TheText.Get("LG_27");
            break;
        case RADAR_SPRITE_PROPERTY_GREEN:
            pText = TheText.Get("LG_28");
            break;
        case RADAR_SPRITE_PROPERTY_RED:
            pText = TheText.Get("LG_29");
            break;
        case RADAR_SPRITE_RACE:
            pText = TheText.Get("LG_30");
            break;
        case RADAR_SPRITE_RYDER:
            pText = TheText.Get("LG_31");
            break;
        case RADAR_SPRITE_SAVEHOUSE:
            pText = TheText.Get("LG_32");
            break;
        case RADAR_SPRITE_SCHOOL:
            pText = TheText.Get("LG_33");
            break;
        case RADAR_SPRITE_SPRAY:
            pText = TheText.Get("LG_34");
            break;
        case RADAR_SPRITE_SWEET:
            pText = TheText.Get("LG_35");
            break;
        case RADAR_SPRITE_TATTOO:
            pText = TheText.Get("LG_36");
            break;
        case RADAR_SPRITE_TRUTH:
            pText = TheText.Get("LG_37");
            break;
        case RADAR_SPRITE_TORENO_RANCH:
            pText = TheText.Get("LG_39");
            break;
        case RADAR_SPRITE_TRIADS:
            pText = TheText.Get("LG_40");
            break;
        case RADAR_SPRITE_TRIADS_CASINO:
            pText = TheText.Get("LG_41");
            break;
        case RADAR_SPRITE_TSHIRT:
            pText = TheText.Get("LG_42");
            break;
        case RADAR_SPRITE_WOOZIE:
            pText = TheText.Get("LG_43");
            break;
        case RADAR_SPRITE_ZERO:
            pText = TheText.Get("LG_44");
            break;
        case RADAR_SPRITE_DATE_DISCO:
            pText = TheText.Get("LG_45");
            break;
        case RADAR_SPRITE_DATE_DRINK:
            pText = TheText.Get("LG_46");
            break;
        case RADAR_SPRITE_DATE_FOOD:
            pText = TheText.Get("LG_47");
            break;
        case RADAR_SPRITE_TRUCK:
            pText = TheText.Get("LG_48");
            break;
        case RADAR_SPRITE_CASH:
            pText = TheText.Get("LG_51");
            break;
        case RADAR_SPRITE_FLAG:
            pText = TheText.Get("LG_52");
            break;
        case RADAR_SPRITE_GYM:
            pText = TheText.Get("LG_53");
            break;
        case RADAR_SPRITE_IMPOUND:
            pText = TheText.Get("LG_57");
            break;
        case RADAR_SPRITE_GANG_B:
            pText = TheText.Get("LG_58");
            break;
        case RADAR_SPRITE_GANG_P:
            pText = TheText.Get("LG_59");
            break;
        case RADAR_SPRITE_GANG_Y:
            pText = TheText.Get("LG_60");
            break;
        case RADAR_SPRITE_GANG_N:
            pText = TheText.Get("LG_61");
            break;
        case RADAR_SPRITE_GANG_G:
            pText = TheText.Get("LG_62");
            break;
        case RADAR_SPRITE_MYSTERY:
            pText = TheText.Get("LG_63");
            break;
        case RADAR_SPRITE_WAYPOINT:
            pText = TheText.Get("LG_64");
            break;
        case RADAR_SPRITE_BULLDOZER:
            pText = TheText.Get("LG_66");
            break;
        case RADAR_SPRITE_DINER:
            pText = TheText.Get("LG_67");
            break;
        case RADAR_SPRITE_RUNWAY:
            pText = TheText.Get("LG_65");
            break;
        case LEGEND_ARROW_COORDS:
            pText = TheText.Get("LG_49");
            break;
        case LEGEND_ARROW_OBJECT:
            pText = TheText.Get("LG_50");
            break;
        case LEGEND_ARROW_FRIEND:
            pText = TheText.Get("LG_54");
            break;
        case LEGEND_ARROW_ENEMY:
            pText = TheText.Get("LG_55");
            break;
        case LEGEND_ARROW_OTHER:
            pText = TheText.Get("LG_56");
            break;
        default:
            return;
    }

    CFont::PrintString(x_position + HUD_SCALE_X(1.0f) * 20.0f, y_position + HUD_SCALE_Y(1.0f) * 3.0f, pText);

    if (legend_list_num >= 0)
    {
        RadarBlipSprites[legend_list_num].Draw(CRect(x_position, y_position, x_position + HUD_SCALE_SQUARE(1.0f) * 16.0f, y_position + HUD_SCALE_SQUARE(1.0f) * 16.0f),
                                               CRGBA(255, 255, 255, 255));
    }
    else
    {
        static uint32 LastFlash = 0;
        static uint8 WhichToDisplay = 0;
        CRGBA thisBlipColour = ArrowBlipColour[-legend_list_num];

        if (GETTIMEINMILLISECONDS() - LastFlash > LEGEND_ARROW_SHAPE_TIME)
        {
            LastFlash = GETTIMEINMILLISECONDS();
            if (WhichToDisplay == BLIP_LEVEL_TO_PLAYER)
                WhichToDisplay = BLIP_HEIGHER_THAN_PLAYER;
            else
                WhichToDisplay++;
        }

        // An arrow blip's icon cycles through its three shapes every 0.6 seconds: above the player (a triangle up),
        // below (down) and level (a square)
        x_position = x_position + HUD_SCALE_SQUARE(1.0f) * 8.0f;
        y_position = y_position + HUD_SCALE_Y(1.0f) * 8.0f;

        switch (WhichToDisplay)
        {
            case BLIP_HEIGHER_THAN_PLAYER:
                CSprite2d::Draw2DPolygon(x_position + HUD_SCALE_SQUARE(1.0f) * 7.0f, y_position + HUD_SCALE_Y(1.0f) * 6.0f, x_position - HUD_SCALE_SQUARE(1.0f) * 7.0f,
                                         y_position + HUD_SCALE_Y(1.0f) * 6.0f, x_position, y_position - HUD_SCALE_Y(1.0f) * 7.0f, x_position,
                                         y_position - HUD_SCALE_Y(1.0f) * 7.0f, CRGBA(0, 0, 0, 255));
                CSprite2d::Draw2DPolygon(x_position + HUD_SCALE_SQUARE(1.0f) * 5.0f, y_position + HUD_SCALE_Y(1.0f) * 5.0f, x_position - HUD_SCALE_SQUARE(1.0f) * 5.0f,
                                         y_position + HUD_SCALE_Y(1.0f) * 5.0f, x_position, y_position - HUD_SCALE_Y(1.0f) * 5.0f, x_position,
                                         y_position - HUD_SCALE_Y(1.0f) * 5.0f, thisBlipColour);
                break;
            case BLIP_LOWER_THAN_PLAYER:
                CSprite2d::Draw2DPolygon(x_position, y_position + HUD_SCALE_Y(1.0f) * 7.0f, x_position, y_position + HUD_SCALE_Y(1.0f) * 7.0f,
                                         x_position + HUD_SCALE_SQUARE(1.0f) * 7.0f, y_position + HUD_SCALE_Y(1.0f) * -6.0f, x_position - HUD_SCALE_SQUARE(1.0f) * 7.0f,
                                         y_position + HUD_SCALE_Y(1.0f) * -6.0f, CRGBA(0, 0, 0, 255));
                CSprite2d::Draw2DPolygon(x_position, y_position + HUD_SCALE_Y(1.0f) * 5.0f, x_position, y_position + HUD_SCALE_Y(1.0f) * 5.0f,
                                         x_position + HUD_SCALE_SQUARE(1.0f) * 5.0f, y_position - HUD_SCALE_Y(1.0f) * 5.0f, x_position - HUD_SCALE_SQUARE(1.0f) * 5.0f,
                                         y_position - HUD_SCALE_Y(1.0f) * 5.0f, thisBlipColour);
                break;
            case BLIP_LEVEL_TO_PLAYER:
                CSprite2d::DrawRect(CRect(x_position - HUD_SCALE_SQUARE(1.0f) * 5.0f, y_position - HUD_SCALE_Y(1.0f) * 5.0f, x_position + HUD_SCALE_SQUARE(1.0f) * 5.0f,
                                          y_position + HUD_SCALE_Y(1.0f) * 5.0f),
                                    CRGBA(0, 0, 0, 255));
                CSprite2d::DrawRect(CRect(x_position - HUD_SCALE_SQUARE(1.0f) * 4.0f, y_position - HUD_SCALE_Y(1.0f) * 4.0f, x_position + HUD_SCALE_SQUARE(1.0f) * 4.0f,
                                          y_position + HUD_SCALE_Y(1.0f) * 4.0f),
                                    thisBlipColour);
                break;
        }
    }
}

float CRadar::LimitRadarPoint(CVector2D& radarPt)
{
    if (FrontEndMenuManager.DisplayingMap)
        return radarPt.Magnitude();
    else
    {
        float dist = radarPt.Magnitude();
        if (dist > 1.0f)
            radarPt /= dist;
        return dist;
    }
}

void CRadar::LimitToMap(float* pXPos, float* pYPos)
{
    int16 limit_amount;
    if (!FrontEndMenuManager.InOptionsMenu)
        limit_amount = MAP_LIMIT_HALF_SIZE;
    else
        limit_amount = FrontEndMenuManager.NEW_MAP_SCALE;

    if (*pXPos < (FrontEndMenuManager.MAP_OFFSET_X - limit_amount) * (RsGlobal.screenWidth * gfHudScaleX))
        *pXPos = (FrontEndMenuManager.MAP_OFFSET_X - limit_amount) * (RsGlobal.screenWidth * gfHudScaleX);
    if (*pXPos > (FrontEndMenuManager.MAP_OFFSET_X + limit_amount) * (RsGlobal.screenWidth * gfHudScaleX))
        *pXPos = (FrontEndMenuManager.MAP_OFFSET_X + limit_amount) * (RsGlobal.screenWidth * gfHudScaleX);
    if (*pYPos < (FrontEndMenuManager.MAP_OFFSET_Y - limit_amount) * (RsGlobal.screenHeight * gfHudScaleY))
        *pYPos = (FrontEndMenuManager.MAP_OFFSET_Y - limit_amount) * (RsGlobal.screenHeight * gfHudScaleY);
    if (*pYPos > (RsGlobal.screenHeight * gfHudScaleY) * (limit_amount + FrontEndMenuManager.MAP_OFFSET_Y))
        *pYPos = (RsGlobal.screenHeight * gfHudScaleY) * (limit_amount + FrontEndMenuManager.MAP_OFFSET_Y);
}

uint8 CRadar::CalculateBlipAlpha(float AlphaMultiplier)
{
    if (FrontEndMenuManager.DisplayingMap)
        return 255;
    uint32 FadeVal = 255.0f * (AlphaMultiplier / 6.0f);
    FadeVal = CMaths::Max(70.0f, 255 - FadeVal);
    return FadeVal;
}

void CRadar::TransformRadarPointToScreenSpace(CVector2D& screenPt, const CVector2D& radarPt)
{
    if (FrontEndMenuManager.DisplayingMap)
    {
        screenPt.x = FrontEndMenuManager.NEW_MAP_SCALE * radarPt.x + FrontEndMenuManager.MAP_OFFSET_X;
        screenPt.y = FrontEndMenuManager.MAP_OFFSET_Y - FrontEndMenuManager.NEW_MAP_SCALE * radarPt.y;
    }
    else
    {
        float centreX = (0.5f * HUD_SCALE_X(RADAR_WIDTH)) + HUD_SCALE_X(RADAR_LEFT);
        screenPt.x = centreX + HUD_SCALE_X(RADAR_WIDTH) * radarPt.x * 0.5f;
        float height = HUD_SCALE_Y(RADAR_HEIGHT);
        float centreY = (RsGlobal.screenHeight - HUD_SCALE_Y(RADAR_TOP_FROM_BOTTOM)) + height * 0.5f;
        screenPt.y = centreY - height * radarPt.y * 0.5f;
    }
}

void CRadar::TransformRealWorldPointToRadarSpace(CVector2D& radarPt, const CVector2D& worldPt)
{
    CVector2D temp;
    temp.x = worldPt.x - vec2DRadarOrigin.x;
    temp.y = worldPt.y - vec2DRadarOrigin.y;
    temp /= m_radarRange;

    radarPt.x = gTransformCos * temp.x + gTransformSin * temp.y;
    radarPt.y = -gTransformSin * temp.x + gTransformCos * temp.y;
}

void CRadar::TransformRadarPointToRealWorldSpace(CVector2D& worldPt, const CVector2D& radar)
{
    worldPt.x = gTransformCos * radar.x - gTransformSin * radar.y;
    worldPt.y = gTransformSin * radar.x + gTransformCos * radar.y;
    worldPt *= m_radarRange;
    worldPt.x += vec2DRadarOrigin.x;
    worldPt.y += vec2DRadarOrigin.y;
}

void CRadar::TransformRealWorldToTexCoordSpace(CVector2D& texCoord, const CVector2D& worldPt, int32 tileX, int32 tileY)
{
    texCoord.x = worldPt.x - (tileX * RADAR_TILE_SIZE - WORLD_HALF_SIZE);
    texCoord.y = worldPt.y - ((RADAR_NUM_TILES - tileY) * RADAR_TILE_SIZE - WORLD_HALF_SIZE);
    texCoord.y = -texCoord.y;
    texCoord /= RADAR_TILE_SIZE;
}

void CRadar::CalculateCachedSinCos()
{
    CVector OriginalFrontVect;
    float OriginalHeadingAngle = 0.0f;

    if (FrontEndMenuManager.DisplayingMap)
    {
        gTransformSin = 0.0f;
        gTransformCos = 1.0f;
    }
    else if (TheCamera.GetLookDirection() != LOOKING_FORWARD)
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON)
        {
            OriginalFrontVect = TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity->GetMatrix().GetForward();
            OriginalFrontVect.Normalise();
        }
        else
        {
            OriginalFrontVect = TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity->GetPosition() - TheCamera.Cams[TheCamera.ActiveCam].SourceBeforeLookBehind;
        }

        if (TheCamera.GetLookDirection() == LOOKING_BEHIND)
        {
            OriginalFrontVect = TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity->GetMatrix().GetForward();
            OriginalFrontVect.Normalise();
        }

        OriginalHeadingAngle = CMaths::ATan2(-OriginalFrontVect.x, OriginalFrontVect.y);
        gTransformSin = CMaths::Sin(OriginalHeadingAngle);
        gTransformCos = CMaths::Cos(OriginalHeadingAngle);
        gTransformHeading = OriginalHeadingAngle;
    }
    else
    {
        gTransformHeading = TheCamera.GetHeading();
        gTransformSin = CMaths::Sin(gTransformHeading);
        gTransformCos = CMaths::Cos(gTransformHeading);
    }
}

int32 CRadar::SetCoordBlip(eBlipType BlpType, CVector vecPosition, uint32 nColour, eBlipDisplay DispFlag, const char* pScriptName)
{
    uint32 Index = 0;

    // the limit first: read before it, the compiler takes the index as in range and leaves the limit out
    while (Index < NUM_RADAR_TRACES && ms_RadarTrace[Index].bTrackingBlip)
        Index++;

    if (Index < NUM_RADAR_TRACES)
    {
        ms_RadarTrace[Index].BlipType = BlpType;
        ms_RadarTrace[Index].nColour = BLIP_COLOUR_DESTINATION;
        ms_RadarTrace[Index].bBright = true;
        ms_RadarTrace[Index].bTrackingBlip = true;
        ms_RadarTrace[Index].bShortRange = false;
        ms_RadarTrace[Index].bFriendly = false;
        ms_RadarTrace[Index].fBlipMarkerScale = 1.0f;
        ms_RadarTrace[Index].position = vecPosition;
        ms_RadarTrace[Index].PoolIndex = 0;
        ms_RadarTrace[Index].bBlipRemain = false;
        ms_RadarTrace[Index].bBlipFade = false;
        ms_RadarTrace[Index].nBlipScale = 1;
        ms_RadarTrace[Index].nBlipDisplayFlag = DispFlag;
        ms_RadarTrace[Index].nBlipSprite = RADAR_SPRITE_NONE;
        ms_RadarTrace[Index].nCoordBlipAppearance = COORD_BLIP_APPEARANCE_NORMAL;
        ms_RadarTrace[Index].pEntryExit = NULL;
        return GetNewUniqueBlipIndex(Index);
    }
    return -1;
}

int32 CRadar::SetShortRangeCoordBlip(eBlipType BlpType, CVector vecPosition, uint32 nColour, eBlipDisplay DispFlag, char* pScriptName)
{
    int32 UniqueIndex, ActualIndex;

    UniqueIndex = SetCoordBlip(BlpType, vecPosition, nColour, DispFlag, pScriptName);
    if (UniqueIndex == -1)
        return -1;
    ActualIndex = GetActualBlipArrayIndex(UniqueIndex);
    ms_RadarTrace[ActualIndex].bShortRange = true;
    return UniqueIndex;
}

int32 CRadar::SetEntityBlip(eBlipType BlpType, int32 IndexInPool, uint32 nColour, eBlipDisplay DispFlag, const char* pScriptName)
{
    uint32 Index = 0;

    // the limit first: read before it, the compiler takes the index as in range and leaves the limit out
    while (Index < NUM_RADAR_TRACES && ms_RadarTrace[Index].bTrackingBlip)
        Index++;

    if (Index < NUM_RADAR_TRACES)
    {
        ms_RadarTrace[Index].BlipType = BlpType;
        if (BlpType == BLIPTYPE_CHAR || BlpType == BLIPTYPE_CAR)
            ms_RadarTrace[Index].nColour = BLIP_COLOUR_THREAT;
        else
            ms_RadarTrace[Index].nColour = BLIP_COLOUR_GREEN;
        ms_RadarTrace[Index].bBright = true;
        ms_RadarTrace[Index].bTrackingBlip = true;
        ms_RadarTrace[Index].bShortRange = false;
        ms_RadarTrace[Index].bFriendly = false;
        ms_RadarTrace[Index].bBlipRemain = false;
        ms_RadarTrace[Index].bBlipFade = false;
        ms_RadarTrace[Index].fBlipMarkerScale = 1.0f;
        ms_RadarTrace[Index].PoolIndex = IndexInPool;
        ms_RadarTrace[Index].nBlipScale = 1;
        ms_RadarTrace[Index].nBlipDisplayFlag = DispFlag;
        ms_RadarTrace[Index].nBlipSprite = RADAR_SPRITE_NONE;
        ms_RadarTrace[Index].nCoordBlipAppearance = COORD_BLIP_APPEARANCE_NORMAL;
        ms_RadarTrace[Index].pEntryExit = NULL;
        return GetNewUniqueBlipIndex(Index);
    }
    return -1;
}

void CRadar::ChangeBlipColour(int32 nIndex, uint32 nNewColour)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].nColour = nNewColour;
}

bool CRadar::DisplayThisBlip(int32 nIndex, int8 force)
{
    if (s_drawn.bOutside)
    {
        switch (nIndex)
        {
            case RADAR_SPRITE_NONE:
            case RADAR_SPRITE_BORDER:
            case RADAR_SPRITE_CENTRE:
            case RADAR_SPRITE_MAP_HERE:
            case RADAR_SPRITE_NORTH:
                return true;
            case RADAR_SPRITE_AIRYARD:
            case RADAR_SPRITE_GUN:
            case RADAR_SPRITE_BARBERS:
            case RADAR_SPRITE_BOATYARD:
            case RADAR_SPRITE_BURGERSHOT:
            case RADAR_SPRITE_BULLDOZER:
            case RADAR_SPRITE_CHICKEN:
            case RADAR_SPRITE_DINER:
            case RADAR_SPRITE_HOSPITAL:
            case RADAR_SPRITE_MOD_GARAGE:
            case RADAR_SPRITE_PIZZA:
            case RADAR_SPRITE_POLICE:
            case RADAR_SPRITE_RACE:
            case RADAR_SPRITE_SAVEHOUSE:
            case RADAR_SPRITE_SCHOOL:
            case RADAR_SPRITE_TATTOO:
            case RADAR_SPRITE_TSHIRT:
            case RADAR_SPRITE_DATE_DISCO:
            case RADAR_SPRITE_DATE_DRINK:
            case RADAR_SPRITE_DATE_FOOD:
            case RADAR_SPRITE_TRUCK:
            case RADAR_SPRITE_CASH:
            case RADAR_SPRITE_FLAG:
            case RADAR_SPRITE_GYM:
            case RADAR_SPRITE_IMPOUND:
            case RADAR_SPRITE_SPRAY:
                if ((FrontEndMenuManager.m_bShowLegendGroup[0] && force < 0) || force == 1)
                    return true;
                return false;
            case RADAR_SPRITE_BIG_SMOKE:
            case RADAR_SPRITE_CAT_PINK:
            case RADAR_SPRITE_CESAR:
            case RADAR_SPRITE_CJ:
            case RADAR_SPRITE_CRASH1:
            case RADAR_SPRITE_EMMETGUN:
            case RADAR_SPRITE_GIRLFRIEND:
            case RADAR_SPRITE_LOCO:
            case RADAR_SPRITE_MADDOG:
            case RADAR_SPRITE_MAFIA:
            case RADAR_SPRITE_MCSTRAP:
            case RADAR_SPRITE_OGLOC:
            case RADAR_SPRITE_RYDER:
            case RADAR_SPRITE_MYSTERY:
            case RADAR_SPRITE_SWEET:
            case RADAR_SPRITE_TRUTH:
            case RADAR_SPRITE_TORENO_RANCH:
            case RADAR_SPRITE_TRIADS:
            case RADAR_SPRITE_TRIADS_CASINO:
            case RADAR_SPRITE_WOOZIE:
            case RADAR_SPRITE_ZERO:
            case RADAR_SPRITE_GANG_B:
            case RADAR_SPRITE_GANG_P:
            case RADAR_SPRITE_GANG_Y:
            case RADAR_SPRITE_GANG_N:
            case RADAR_SPRITE_GANG_G:
                if ((FrontEndMenuManager.m_bShowLegendGroup[1] && force < 0) || force == 3)
                    return true;
                return false;
            default:
                if ((FrontEndMenuManager.m_bShowLegendGroup[3] && force < 0) || force == 2)
                    return true;
                return false;
        }
    }
    else
    {
        switch (nIndex)
        {
            case RADAR_SPRITE_NONE:
            case RADAR_SPRITE_BORDER:
            case RADAR_SPRITE_CENTRE:
            case RADAR_SPRITE_MAP_HERE:
            case RADAR_SPRITE_NORTH:
            case RADAR_SPRITE_MAFIA:
            case RADAR_SPRITE_SCHOOL:
            case RADAR_SPRITE_WAYPOINT:
            case RADAR_SPRITE_TRIADS_CASINO:
            case RADAR_SPRITE_CASH:
                return true;
            default:
                return false;
        }
    }
}

void CRadar::ChangeBlipScale(int32 nIndex, int32 NewScale)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (FrontEndMenuManager.DisplayingMap)
        NewScale = 1;
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].nBlipScale = NewScale;
}

void CRadar::ChangeBlipDisplay(int32 nIndex, eBlipDisplay DispFlag)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].nBlipDisplayFlag = DispFlag;
}

void CRadar::SetBlipAlwaysDisplayInZoom(int32 nIndex, bool bAlwaysDisplay)
{
    int32 ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].bBlipRemain = bAlwaysDisplay;
}

void CRadar::SetBlipSprite(int32 nIndex, int32 BlipSprite)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].nBlipSprite = BlipSprite;
}

void CRadar::SetCoordBlipAppearance(int32 nIndex, uint8 Appearance)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
    {
        if (ms_RadarTrace[ActualIndex].BlipType == BLIPTYPE_COORDS && Appearance <= COORD_BLIP_APPEARANCE_ENEMY)
        {
            ms_RadarTrace[ActualIndex].nCoordBlipAppearance = Appearance;
        }
    }
}

void CRadar::SetBlipFriendly(int32 nIndex, bool bBlipIsFriendly)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].bFriendly = bBlipIsFriendly;
}

void CRadar::SetBlipEntryExit(int32 nIndex, CEntryExit* pEntryExit)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ms_RadarTrace[ActualIndex].pEntryExit = pEntryExit;
}

void CRadar::ShowRadarTraceWithHeight(float fXPos, float fYPos, uint32 Size, uint8 R, uint8 G, uint8 B, uint8 A, uint8 h)
{
    if (FrontEndMenuManager.DisplayingMap)
    {
        fXPos = (RsGlobal.screenWidth * gfHudScaleX) * fXPos;
        fYPos = (RsGlobal.screenHeight * gfHudScaleY) * fYPos;
        LimitToMap(&fXPos, &fYPos);
    }

    // optimisation: queued for FlushRadarTraces, the polygons leave vertex alpha as their alpha does, the rects off
    switch (h)
    {
        case BLIP_HEIGHER_THAN_PLAYER:
            AddRadarTraceQuad(fXPos + HUD_SCALE_SQUARE(Size + 3), fYPos + HUD_SCALE_Y(Size + 2), fXPos - HUD_SCALE_SQUARE(Size + 3), fYPos + HUD_SCALE_Y(Size + 2), fXPos,
                              fYPos - HUD_SCALE_Y(Size + 3), fXPos, fYPos - HUD_SCALE_Y(Size + 3), CRGBA(0, 0, 0, A), A != 255);
            AddRadarTraceQuad(fXPos + HUD_SCALE_SQUARE(Size + 1), fYPos + HUD_SCALE_Y(Size + 1), fXPos - HUD_SCALE_SQUARE(Size + 1), fYPos + HUD_SCALE_Y(Size + 1), fXPos,
                              fYPos - HUD_SCALE_Y(Size + 1), fXPos, fYPos - HUD_SCALE_Y(Size + 1), CRGBA(R, G, B, A), A != 255);
            break;
        case BLIP_LOWER_THAN_PLAYER:
            AddRadarTraceQuad(fXPos, fYPos + HUD_SCALE_Y(Size + 3), fXPos, fYPos + HUD_SCALE_Y(Size + 3), fXPos + HUD_SCALE_SQUARE(Size + 3), fYPos - HUD_SCALE_Y(Size + 2),
                              fXPos - HUD_SCALE_SQUARE(Size + 3), fYPos - HUD_SCALE_Y(Size + 2), CRGBA(0, 0, 0, A), A != 255);
            AddRadarTraceQuad(fXPos, fYPos + HUD_SCALE_Y(Size + 1), fXPos, fYPos + HUD_SCALE_Y(Size + 1), fXPos + HUD_SCALE_SQUARE(Size + 1), fYPos - HUD_SCALE_Y(Size + 1),
                              fXPos - HUD_SCALE_SQUARE(Size + 1), fYPos - HUD_SCALE_Y(Size + 1), CRGBA(R, G, B, A), A != 255);
            break;
        case BLIP_LEVEL_TO_PLAYER:
        {
            CRect outer(fXPos - HUD_SCALE_SQUARE(Size + 1), fYPos - HUD_SCALE_Y(Size + 1), fXPos + HUD_SCALE_SQUARE(Size + 1), fYPos + HUD_SCALE_Y(Size + 1));
            CRect inner(fXPos - HUD_SCALE_SQUARE(Size), fYPos - HUD_SCALE_Y(Size), fXPos + HUD_SCALE_SQUARE(Size), fYPos + HUD_SCALE_Y(Size));
            AddRadarTraceQuad(outer.left, outer.top, outer.right, outer.top, outer.left, outer.bottom, outer.right, outer.bottom, CRGBA(0, 0, 0, A), false);
            AddRadarTraceQuad(inner.left, inner.top, inner.right, inner.top, inner.left, inner.bottom, inner.right, inner.bottom, CRGBA(R, G, B, A), false);
            break;
        }
    }
}

uint32 CRadar::GetRadarTraceColour(uint32 nColourIndex, bool bBrightness, bool bFriend)
{
    if (pNetGame)            // sa-mp: player colour table
        return NetGetPlayerColor(nColourIndex);
    switch (nColourIndex)
    {
        case BLIP_COLOUR_RED:
        case 5:
            if (bBrightness)
                return HudColour.GetIntColour(HUD_COLOUR_RED);
            return HudColour.GetIntColour(HUD_COLOUR_DARKRED);
        case BLIP_COLOUR_GREEN:
            if (bBrightness)
                return HudColour.GetIntColour(HUD_COLOUR_GREEN);
            return HudColour.GetIntColour(HUD_COLOUR_DARKGREEN);
        case BLIP_COLOUR_BLUE:
        case 6:
            if (bBrightness)
                return HudColour.GetIntColour(HUD_COLOUR_LIGHTBLUE);
            return HudColour.GetIntColour(HUD_COLOUR_DARKBLUE_RADAR);
        case BLIP_COLOUR_WHITE:
            if (bBrightness)
                return HudColour.GetIntColour(HUD_COLOUR_WHITE);
            return HudColour.GetIntColour(HUD_COLOUR_GREY);
        case BLIP_COLOUR_YELLOW:
            if (!bBrightness)
                return HudColour.GetIntColour(HUD_COLOUR_YELLOW);
            return HudColour.GetIntColour(HUD_COLOUR_LIGHTYELLOW);
        case BLIP_COLOUR_THREAT:
            if (bFriend)
                return HudColour.GetIntColour(HUD_COLOUR_DARKBLUE_RADAR);
            return HudColour.GetIntColour(HUD_COLOUR_RED);
        case BLIP_COLOUR_DESTINATION:
            return HudColour.GetIntColour(HUD_COLOUR_LIGHTYELLOW);
        default:
            return nColourIndex;
    }
}

void CRadar::DrawRotatingRadarSprite(CSprite2d* pSprite, float fXPos, float fYPos, float angle, uint32 Width, uint32 Height, CRGBA colour)
{
    FlushRadarTraces();
    if (FrontEndMenuManager.DisplayingMap)
    {
        fXPos = (RsGlobal.screenWidth * gfHudScaleX) * fXPos;
        fYPos = (RsGlobal.screenHeight * gfHudScaleY) * fYPos;
        LimitToMap(&fXPos, &fYPos);
    }

    CVector2D verts[4];
    CVector2D temp(0.0f, 1.0f);

    angle -= PI / 4.0f;
    for (int32 i = 0; i < 4; i++)
    {
        verts[i].x = fXPos + (CMaths::Cos(angle + i * HALFPI) * temp.x + CMaths::Sin(angle + i * HALFPI) * temp.y) * Width;
        verts[i].y = fYPos + (CMaths::Cos(angle + i * HALFPI) * temp.y - CMaths::Sin(angle + i * HALFPI) * temp.x) * Height;
    }

    pSprite->Draw(verts[3].x, verts[3].y, verts[2].x, verts[2].y, verts[0].x, verts[0].y, verts[1].x, verts[1].y, colour);
}

void CRadar::DrawYouAreHereSprite(float fXPos, float fYPos)
{
    static uint32 LastFlash;
    static bool ToDisplayPlayer = true;

    if (ToDisplayPlayer)
    {
        if (GETTIMEINMILLISECONDS() - LastFlash > MAP_PLAYER_FLASH_ON_TIME)
        {
            LastFlash = GETTIMEINMILLISECONDS();
            ToDisplayPlayer = !ToDisplayPlayer;
        }
    }
    else
    {
        if (GETTIMEINMILLISECONDS() - LastFlash > MAP_PLAYER_FLASH_OFF_TIME)
        {
            LastFlash = GETTIMEINMILLISECONDS();
            ToDisplayPlayer = true;
        }
    }

    if (ToDisplayPlayer)
    {
        float new_dir2 = s_drawn.aPlayers[0].fHeading + PI;
        float xa = fXPos + CMaths::Cos(new_dir2 + HALFPI) * 17.0f;
        float ya = fYPos - CMaths::Sin(new_dir2 + HALFPI) * 17.0f;
        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_MAP_HERE], xa, ya, new_dir2, HUD_SCALE_SQUARE(25.0f), HUD_SCALE_Y(25.0f), CRGBA(255, 255, 255, 255));
    }

    MapLegendList[MapLegendCounter] = RADAR_SPRITE_MAP_HERE;
    MapLegendCounter++;
}

void CRadar::SetupRadarRect(int32 x, int32 y)
{
    int32 tx, ty;

    tx = x - RADAR_NUM_TILES / 2;
    ty = (RADAR_NUM_TILES / 2 - 1) - y;

    m_radarRect.left = (tx - 1) * RADAR_TILE_SIZE;
    m_radarRect.right = (tx + 2) * RADAR_TILE_SIZE;
    m_radarRect.bottom = (ty - 1) * RADAR_TILE_SIZE;
    m_radarRect.top = (ty + 2) * RADAR_TILE_SIZE;
}

bool ClipRadarTileCoords(int32& x, int32& y)
{
    bool bOffMap = false;

    if (x < 0)
    {
        x = 0;
        bOffMap = true;
    }
    else if (x > RADAR_NUM_TILES - 1)
    {
        x = RADAR_NUM_TILES - 1;
        bOffMap = true;
    }

    if (y < 0)
    {
        y = 0;
        bOffMap = true;
    }
    else if (y > RADAR_NUM_TILES - 1)
    {
        y = RADAR_NUM_TILES - 1;
        bOffMap = true;
    }

    return bOffMap;
}

void CRadar::RequestMapSection(int32 x, int32 y)
{
    if (!ClipRadarTileCoords(x, y))
    {
        int32 tex = x + y * RADAR_NUM_TILES;
        if (gRadarTextures[tex] != -1)
            CStreaming::RequestModel(gRadarTextures[tex] + RESOURCE_ID_TXD, 10);
    }
}

void CRadar::RemoveMapSection(int32 x, int32 y)
{
    if (x < 0 || x > 11 || y < 0 || y > 11)
        return;

    int32 tex = x + y * RADAR_NUM_TILES;
    if (gRadarTextures[tex] != -1)
        CStreaming::RemoveTxd(gRadarTextures[tex]);
}

void CRadar::RemoveRadarSections()
{
    for (int32 i = 0; i < RADAR_NUM_TILES; i++)
        for (int32 j = 0; j < RADAR_NUM_TILES; j++)
            RemoveMapSection(i, j);
}

void CRadar::StreamRadarSections(int32 x, int32 y)
{
    for (int32 i = 0; i < RADAR_NUM_TILES; i++)
    {
        for (int32 j = 0; j < RADAR_NUM_TILES; j++)
        {
            if (i < x - 1 || i > x + 1 || j < y - 1 || j > y + 1)
                RemoveMapSection(i, j);
            else
                RequestMapSection(i, j);
        }
    }
}

bool IsPointInsideRadar(const CVector2D& pt)
{
    if (pt.x < -1 || pt.x > 1)
        return false;
    if (pt.y < -1 || pt.y > 1)
        return false;
    return true;
}

void GetTextureCorners(int32 x, int32 y, CVector2D* pVerts)
{
    int32 tx, ty;

    tx = x - RADAR_NUM_TILES / 2;
    ty = (RADAR_NUM_TILES / 2 - 1) - y;

    pVerts[0].x = tx * RADAR_TILE_SIZE;
    pVerts[0].y = ty * RADAR_TILE_SIZE;
    pVerts[1].x = (tx + 1) * RADAR_TILE_SIZE;
    pVerts[1].y = ty * RADAR_TILE_SIZE;
    pVerts[2].x = (tx + 1) * RADAR_TILE_SIZE;
    pVerts[2].y = (ty + 1) * RADAR_TILE_SIZE;
    pVerts[3].x = tx * RADAR_TILE_SIZE;
    pVerts[3].y = (ty + 1) * RADAR_TILE_SIZE;
}

// the radar box's edge a line leaves it by (LineRadarBoxCollision)
enum
{
    NO_CLIP = -1,
    CLIP_DOWN,
    CLIP_RIGHT,
    CLIP_UP,
    CLIP_LEFT,
};

int32 LineRadarBoxCollision(CVector2D& result, const CVector2D& start, const CVector2D& end)
{
    CVector vecFinalPosition;
    CVector vecFinalNormal;
    float y, x;
    float fFinalRatio = 1.0f;
    int32 rt = -1;

    float fDistance1 = -1.0f - start.x;
    float fDistance2 = -1.0f - end.x;
    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        y = (end.y - start.y) * fRatio + start.y;
        if ((y >= -1.0f) && (y <= 1.0f) && (fRatio <= fFinalRatio))
        {
            fFinalRatio = fRatio;
            result.x = -1.0f;
            result.y = y;
            rt = CLIP_LEFT;
        }
    }
    fDistance1 = start.x + -1.0f;
    fDistance2 = end.x + -1.0f;
    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        y = (end.y - start.y) * fRatio + start.y;
        if ((y >= -1.0f) && (y <= 1.0f) && (fRatio <= fFinalRatio))
        {
            fFinalRatio = fRatio;
            result.x = 1.0f;
            result.y = y;
            rt = CLIP_RIGHT;
        }
    }
    fDistance1 = -1.0f - start.y;
    fDistance2 = -1.0f - end.y;
    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        x = (end.x - start.x) * fRatio + start.x;
        if ((x >= -1.0f) && (x <= 1.0f) && (fRatio <= fFinalRatio))
        {
            fFinalRatio = fRatio;
            result.x = x;
            result.y = -1.0f;
            rt = CLIP_DOWN;
        }
    }
    fDistance1 = start.y + -1.0f;
    fDistance2 = end.y + -1.0f;
    if (fDistance1 * fDistance2 < 0.0f)
    {
        float fRatio = fDistance1 / (fDistance1 - fDistance2);
        x = (end.x - start.x) * fRatio + start.x;
        if ((x >= -1.0f) && (x <= 1.0f) && (fRatio <= fFinalRatio))
        {
            fFinalRatio = fRatio;
            result.x = x;
            result.y = 1.0f;
            rt = CLIP_UP;
        }
    }

    return rt;
}

int32 CRadar::ClipRadarPoly(CVector2D* pClipVerts, const CVector2D* pVerts)
{
    int32 i, j;
    int32 before, after;
    int32 num = 0;
    bool bInsideRadar[4];
    int32 prevClip = -1, beforeClip, afterClip;
    CVector2D radarCorners[4] = {CVector2D(1.0f, -1.0f), CVector2D(1.0f, 1.0f), CVector2D(-1.0f, 1.0f), CVector2D(-1.0f, -1.0f)};

    for (i = 0; i < 4; i++)
        bInsideRadar[i] = IsPointInsideRadar(pVerts[i]);

    for (i = 0; i < 4; i++)
    {
        if (bInsideRadar[i])
        {
            pClipVerts[num++] = pVerts[i];
        }
        else
        {
            before = (i + 3) & 3;
            after = (i + 1) & 3;
            beforeClip = LineRadarBoxCollision(pClipVerts[num], pVerts[i], pVerts[before]);
            if (beforeClip != -1)
            {
                prevClip = beforeClip;
                num++;
            }
            afterClip = LineRadarBoxCollision(pClipVerts[num], pVerts[i], pVerts[after]);
            if (afterClip != -1)
            {
                if (beforeClip == -1)
                {
                    CVector2D temp;
                    if (prevClip == -1)
                    {
                        for (j = 3; j >= i; j--)
                        {
                            if (j == 0)
                                beforeClip = LineRadarBoxCollision(temp, pVerts[j], pVerts[3]);
                            else
                                beforeClip = LineRadarBoxCollision(temp, pVerts[j], pVerts[j - 1]);
                            if (beforeClip != -1)
                            {
                                prevClip = beforeClip;
                                break;
                            }
                        }
                    }
                    temp = pClipVerts[num];
                    for (j = prevClip; j != afterClip; j = (j + 1) & 3)
                        pClipVerts[num++] = radarCorners[j];
                    pClipVerts[num] = temp;
                }
                num++;
            }
        }
    }

    if (num == 0)
    {
        float a1 = (pVerts[0].y - pVerts[1].y) / (pVerts[0].x - pVerts[1].x);
        float a2 = (pVerts[0].y - pVerts[3].y) / (pVerts[0].x - pVerts[3].x);
        if ((pVerts[0].x * a1 - pVerts[0].y) * (a1 * pVerts[3].x - pVerts[3].y) < 0.0f && (pVerts[0].x * a2 - pVerts[0].y) * (pVerts[1].x * a2 - pVerts[1].y) < 0.0f)
        {
            for (i = 0; i < 4; i++)
                pClipVerts[num++] = radarCorners[i];
        }
    }

    return num;
}

void CRadar::DrawAreaOnRadar(const CRect& rect, const CRGBA& rgba, bool bFullMap)
{
    CVector2D pt[8];
    CVector2D tc[8];
    CVector2D sc[8];
    CVector2D cliprd[8];
    CVector2D rd[4];
    int32 i, num;

    if (!bFullMap && !rect.DoesIntersect(m_radarRect))
        return;

    pt[0].x = rect.left;
    pt[0].y = rect.bottom;
    pt[1].x = rect.right;
    pt[1].y = rect.bottom;
    pt[2].x = rect.right;
    pt[2].y = rect.top;
    pt[3].x = rect.left;
    pt[3].y = rect.top;

    for (i = 0; i < 4; i++)
        TransformRealWorldPointToRadarSpace(rd[i], pt[i]);

    num = ClipRadarPoly(cliprd, rd);
    if (num == 0)
        return;

    for (i = 0; i < num; i++)
    {
        TransformRadarPointToRealWorldSpace(pt[i], cliprd[i]);
        TransformRadarPointToScreenSpace(sc[i], cliprd[i]);
        if (FrontEndMenuManager.DisplayingMap)
        {
            sc[i].x *= (RsGlobal.screenWidth * gfHudScaleX);
            tc[i].x *= (RsGlobal.screenWidth * gfHudScaleX);
            sc[i].y *= (RsGlobal.screenHeight * gfHudScaleY);
            tc[i].y *= (RsGlobal.screenHeight * gfHudScaleY);
        }
    }

    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    CSprite2d::SetVertices(num, (float*)sc, (float*)tc, rgba);
    if (num > 2)
        rw::im2d::RenderPrimitive(rw::PRIMTYPETRIFAN, CSprite2d::maVertices, num);
}

void CRadar::SetMapCentreToPlayerCoords()
{
    if (!FindPlayerPed())
        return;

    float x, y;

    FrontEndMenuManager.DisplayingMap = true;
    InitFrontEndMap();

    CVector2D screenPt;
    CVector2D radarPt;

    CVector playerPosn = FindPlayerCentreOfWorldForMap(0);

    if (CTheScripts::HideAllFrontEndMapBlips || ms_bPlayerIsOffTheMap)
    {
        playerPosn.x = playerPosn.y = 0.0f;
    }

    TransformRealWorldPointToRadarSpace(radarPt, CVector2D(playerPosn));
    LimitRadarPoint(radarPt);

    x = 320.0f - radarPt.x * FrontEndMenuManager.NEW_MAP_SCALE;
    y = radarPt.y * FrontEndMenuManager.NEW_MAP_SCALE + 224.0f;

    FrontEndMenuManager.MAP_AREA_X = playerPosn.x;
    FrontEndMenuManager.MAP_AREA_Y = playerPosn.y;
    FrontEndMenuManager.MAP_OFFSET_X = x;
    FrontEndMenuManager.MAP_OFFSET_Y = y;
    FrontEndMenuManager.DisplayingMap = false;
}

void CRadar::Draw3dMarkers()
{
    ZoneScopedN("CRadar::Draw3dMarkers");
    CEntity* pEntity;
    int32 ActualPickupIndex;

    for (int32 nTrace = 0; nTrace < NUM_RADAR_TRACES; nTrace++)
    {
        if (ms_RadarTrace[nTrace].bTrackingBlip)
        {
            uint32 BlipColour = GetRadarTraceColour(ms_RadarTrace[nTrace].nColour, ms_RadarTrace[nTrace].bBright, ms_RadarTrace[nTrace].bFriendly);
            switch (ms_RadarTrace[nTrace].BlipType)
            {
                case BLIPTYPE_CONTACT:
                    if (ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_BOTH || ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
                    {
                        if (FindPlayerPed() && ((ms_RadarTrace[nTrace].pEntryExit && FindPlayerPed()->GetAreaCode() != AREA_MAIN_MAP) ||
                                                (!ms_RadarTrace[nTrace].pEntryExit && FindPlayerPed()->GetAreaCode() == AREA_MAIN_MAP)))
                        {
                            C3dMarkers::PlaceMarkerSet(nTrace | (ms_RadarTrace[nTrace].ReferenceIndex << BLIP_REFERENCE_SHIFT), MARKER3D_CYLINDER2, ms_RadarTrace[nTrace].position,
                                                       2.0f, COLMISSIONMARKER.red, COLMISSIONMARKER.green, COLMISSIONMARKER.blue, 228, 2048, 0.2f, 0);
                        }
                    }
                    break;
                case BLIPTYPE_UNUSED:
                case BLIPTYPE_COORDS:
                case BLIPTYPE_SEARCHLIGHT:
                case BLIPTYPE_AIRSTRIP:
                    break;
                case BLIPTYPE_CAR:
                {
                    CVehicle* pVehicle = CPools::GetVehiclePool().GetAt(ms_RadarTrace[nTrace].PoolIndex);
                    if (ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_BOTH || ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
                    {
                        float fArrowSize = 2.0f;
                        float fVehicleTop = pVehicle->GetColModel().GetBoundBoxMax().z;
                        CVector vecPos = pVehicle->GetPosition();
                        if (pVehicle->GetModelIndex() == MODEL_NEVADA)
                            vecPos.z += fVehicleTop * 0.6f + fArrowSize;
                        else
                            vecPos.z += fVehicleTop * 1.2f + fArrowSize;
                        C3dMarkers::PlaceMarkerCone(nTrace | (ms_RadarTrace[nTrace].ReferenceIndex << BLIP_REFERENCE_SHIFT), vecPos, fArrowSize, BlipColour >> 24, BlipColour >> 16,
                                                    BlipColour >> 8, 255, 1024, 0.2f, 5, true);
                    }
                    break;
                }
                case BLIPTYPE_CHAR:
                {
                    CPed* pPed = CPools::GetPedPool().GetAt(ms_RadarTrace[nTrace].PoolIndex);
                    if (pPed)
                    {
                        if (pPed->m_nPedFlags.bInVehicle)
                            pEntity = pPed->m_pMyVehicle;
                        else
                            pEntity = pPed;
                    }
                    else
                        pEntity = NULL;
                    if (ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_BOTH || ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
                    {
                        float fArrowSize = 1.2f;
                        CVector vecPos = pEntity->GetPosition();
                        vecPos.z += 2.7f;
                        C3dMarkers::PlaceMarkerCone(nTrace | (ms_RadarTrace[nTrace].ReferenceIndex << BLIP_REFERENCE_SHIFT), vecPos, fArrowSize, BlipColour >> 24, BlipColour >> 16,
                                                    BlipColour >> 8, 255, 1024, 0.2f, 5, true);
                    }
                    break;
                }
                case BLIPTYPE_OBJECT:
                case BLIPTYPE_PICKUP:
                    if (ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_BOTH || ms_RadarTrace[nTrace].nBlipDisplayFlag == BLIPDISPLAY_MARKERONLY)
                    {
                        float fArrowSize = 0.8f;
                        float fVehicleTop;
                        CVector vecPos(0.0f, 0.0f, 0.0f);

                        if (ms_RadarTrace[nTrace].BlipType == BLIPTYPE_OBJECT)
                        {
                            pEntity = CPools::GetObjectPool().GetAt(ms_RadarTrace[nTrace].PoolIndex);
                            fVehicleTop = CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z;
                            vecPos = pEntity->GetPosition();
                        }
                        else
                        {
                            fVehicleTop = 2.0f;
                            ActualPickupIndex = CPickups::GetActualPickupIndex(ms_RadarTrace[nTrace].PoolIndex);
                            if (ActualPickupIndex >= 0)
                                vecPos = CPickups::aPickUps[ActualPickupIndex].GetCoors();
                        }

                        if (CGame::currArea == AREA_MAIN_MAP && FindPlayerPed()->GetAreaCode() == AREA_MAIN_MAP)
                            vecPos.z += fVehicleTop + 1.0f + fArrowSize;
                        else
                            vecPos.z += fVehicleTop + 0.8f + fArrowSize;
                        C3dMarkers::PlaceMarkerCone(nTrace | (ms_RadarTrace[nTrace].ReferenceIndex << BLIP_REFERENCE_SHIFT), vecPos, fArrowSize, BlipColour >> 24, BlipColour >> 16,
                                                    BlipColour >> 8, 255, 1024, 0.2f, 5, true);
                    }
                    break;
            }
        }
    }
}

void CRadar::SetRadarMarkerState(int32 ActualIndex, bool NewState)
{
    CVehicle* pVehicle;
    CPed* pPed;
    CObject* pObj;

    switch (ms_RadarTrace[ActualIndex].BlipType)
    {
        case BLIPTYPE_CAR:
            pVehicle = CPools::GetVehiclePool().GetAt(ms_RadarTrace[ActualIndex].PoolIndex);
            break;
        case BLIPTYPE_CHAR:
            pPed = CPools::GetPedPool().GetAt(ms_RadarTrace[ActualIndex].PoolIndex);
            break;
        case BLIPTYPE_OBJECT:
            pObj = CPools::GetObjectPool().GetAt(ms_RadarTrace[ActualIndex].PoolIndex);
            break;
    }
}

void CRadar::DrawRadarSprite(uint16 SpriteID, float fXPos, float fYPos, uint8 Alpha)
{
    FlushRadarTraces();
    if (FrontEndMenuManager.DisplayingMap)
    {
        fXPos = (RsGlobal.screenWidth * gfHudScaleX) * fXPos;
        fYPos = (RsGlobal.screenHeight * gfHudScaleY) * fYPos;
        LimitToMap(&fXPos, &fYPos);
    }

    uint32 SizeX = HUD_SCALE_SQUARE(8.0f);
    uint32 SizeY = HUD_SCALE_Y(8.0f);

    if (DisplayThisBlip(SpriteID, -99))
    {
        RadarBlipSprites[SpriteID].Draw(CRect(fXPos - SizeX, fYPos - SizeY, fXPos + SizeX, fYPos + SizeY), CRGBA(255, 255, 255, Alpha));
        AddBlipToLegendList(false, SpriteID);
    }
}

void CRadar::DrawRadarSection(int32 x, int32 y)
{
    rw::Texture* pTexture = NULL;
    CVector2D pt[8];
    GetTextureCorners(x, y, pt);

    int32 xTemp = x;
    int32 yTemp = y;
    bool bOffMap = ClipRadarTileCoords(xTemp, yTemp);

    if (!bOffMap && !s_drawn.bOffTheMap)
    {
        int32 tex = x + y * RADAR_NUM_TILES;
        if (gRadarTextures[tex] == -1)
            return;
        rw::TexDictionary* pTxd = CTxdStore::GetTxd(gRadarTextures[tex]);
        if (pTxd == NULL)
            return;
        pTexture = GetFirstTexture(pTxd);
        if (pTexture == NULL)
            return;
    }

    CVector2D rd[4];
    for (int32 i = 0; i < 4; i++)
        TransformRealWorldPointToRadarSpace(rd[i], pt[i]);

    CVector2D cliprd[8];
    int32 num = ClipRadarPoly(cliprd, rd);
    if (num == 0)
        return;

    CVector2D tc[8];
    CVector2D sc[8];
    for (int32 i = 0; i < num; i++)
    {
        TransformRadarPointToRealWorldSpace(pt[i], cliprd[i]);
        TransformRealWorldToTexCoordSpace(tc[i], pt[i], x, y);
        TransformRadarPointToScreenSpace(sc[i], cliprd[i]);
    }

    if (bOffMap)
    {
        rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
        CSprite2d::SetVertices(num, (float*)sc, (float*)tc, CRGBA(111, 137, 170, 255));
    }
    else if (s_drawn.bOffTheMap)
    {
        rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
        CSprite2d::SetVertices(num, (float*)sc, (float*)tc, CRGBA(204, 204, 204, 255));
    }
    else
    {
        rw::SetRenderStatePtr(rw::TEXTURERASTER, pTexture->raster);
        CSprite2d::SetVertices(num, (float*)sc, (float*)tc, CRGBA(255, 255, 255, 255));
    }

    if (num > 2)
        rw::im2d::RenderPrimitive(rw::PRIMTYPETRIFAN, CSprite2d::maVertices, num);
}

void CRadar::DrawRadarSectionMap(int32 x, int32 y, CRect Pos)
{
    int32 tex;
    rw::TexDictionary* pTxd;
    rw::Texture* pTexture;

    int32 xTemp = x;
    int32 yTemp = y;
    if (!ClipRadarTileCoords(xTemp, yTemp))
    {
        tex = x + y * RADAR_NUM_TILES;
        if (gRadarTextures[tex] != -1)
        {
            pTxd = CTxdStore::GetTxd(gRadarTextures[tex]);
            if (pTxd)
            {
                pTexture = GetFirstTexture(pTxd);
                if (pTexture)
                {
                    rw::SetRenderStatePtr(rw::TEXTURERASTER, pTexture->raster);
                    CSprite2d::SetVertices(Pos, CRGBA(255, 255, 255, 255), CRGBA(255, 255, 255, 255), CRGBA(255, 255, 255, 255), CRGBA(255, 255, 255, 255));
                    rw::im2d::RenderPrimitive(rw::PRIMTYPETRIFAN, CSprite2d::maVertices, 4);
                }
            }
        }
    }
}

static void GetRadarTile(int32& tileX, int32& tileY)
{
    CVector2D posn;
    posn.x = CRadar::vec2DRadarOrigin.x + 3000.0f;
    posn.y = CRadar::vec2DRadarOrigin.y + 3000.0f;

    tileX = CMaths::Floor(posn.x / RADAR_TILE_SIZE);
    tileY = CMaths::Ceil((RADAR_NUM_TILES - 1) - posn.y / RADAR_TILE_SIZE);
}

static bool IsPlane(CVehicle* pVehicle)
{
    return pVehicle && pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE && pVehicle->GetModelIndex() != MODEL_VORTEX;
}

static bool IsRadarMapDrawn()
{
    return CGame::currArea == AREA_MAIN_MAP && FindPlayerPed()->GetAreaCode() == AREA_MAIN_MAP && FrontEndMenuManager.m_PrefsRadarMode != 1;
}

void CRadar::DrawRadarMap()
{
    {
        ZoneScopedN("radar mask");
        DrawRadarMask();
    }

    int32 tileX, tileY;
    GetRadarTile(tileX, tileY);
    SetupRadarRect(tileX, tileY);

    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);

    {
        ZoneScopedN("radar tiles");
        DrawRadarSection(tileX - 1, tileY - 1);
        DrawRadarSection(tileX, tileY - 1);
        DrawRadarSection(tileX + 1, tileY - 1);
        DrawRadarSection(tileX - 1, tileY);
        DrawRadarSection(tileX, tileY);
        DrawRadarSection(tileX + 1, tileY);
        DrawRadarSection(tileX - 1, tileY + 1);
        DrawRadarSection(tileX, tileY + 1);
        DrawRadarSection(tileX + 1, tileY + 1);
    }

    if (s_drawn.bInPlane)
    {
        const CVector& vecPlayer = s_drawn.vecPlayer;

        float tempSin = gTransformSin;
        float tempCos = gTransformCos;
        gTransformSin = CMaths::Sin(PI);
        gTransformCos = CMaths::Cos(PI);

        DrawAreaOnRadar(CRect(vecPlayer.x - 1000.0f, vecPlayer.y - s_drawn.fHorizon * 2.0f, vecPlayer.x + 1000.0f, vecPlayer.y + 2000.0f), CRGBA(20, 175, 20, 200), false);

        gTransformSin = tempSin;
        gTransformCos = tempCos;
    }

    {
        ZoneScopedN("radar gang zones");
        NetDrawGangZones(false);            // sa-mp: gang zones under the blips
    }

    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
}

void CRadar::UpdateMap()
{
    SetupAirstripBlips();
    CalculateCachedSinCos();

    if (FindPlayerVehicle())
    {
        float speed;

        if (IsPlane(FindPlayerVehicle()))
        {
            speed = FindPlayerVehicle()->GetPosition().z / 200.0f;
            if (speed < RADAR_ZOOM_OUT_START)
                m_radarRange = RADAR_PLANE_MIN_RANGE;
            else if (speed < RADAR_ZOOM_OUT_END)
                m_radarRange = (speed - RADAR_ZOOM_OUT_START) * (RADAR_MAX_RANGE - RADAR_PLANE_MIN_RANGE) / (RADAR_ZOOM_OUT_END - RADAR_ZOOM_OUT_START) + RADAR_PLANE_MIN_RANGE;
            else
                m_radarRange = RADAR_MAX_RANGE;
        }
        else
        {
            speed = FindPlayerSpeed().Magnitude();
            // sa-mp: a passenger's radar doesn't zoom out with speed
            CPlayerPed* pRadarPed = FindPlayerPed();
            if (pNetGame && pRadarPed && pRadarPed->IsInVehicle() && pRadarPed->IsPassenger())
                speed = 0.0f;
            if (speed < RADAR_ZOOM_OUT_START)
                m_radarRange = RADAR_MIN_RANGE;
            else if (speed < RADAR_ZOOM_OUT_END)
                m_radarRange = (speed - RADAR_ZOOM_OUT_START) * (RADAR_MAX_RANGE - RADAR_MIN_RANGE) / (RADAR_ZOOM_OUT_END - RADAR_ZOOM_OUT_START) + RADAR_MIN_RANGE;
            else
                m_radarRange = RADAR_MAX_RANGE;
        }
    }
    else if (CTheScripts::RadarZoomValue != 0)
    {
        m_radarRange = RADAR_MIN_RANGE - CTheScripts::RadarZoomValue;
    }
    else
    {
        m_radarRange = RADAR_MIN_RANGE;
    }

    vec2DRadarOrigin = CVector2D::ConvertTo2D(FindPlayerCentreOfWorldForMap(0));

    if (IsRadarMapDrawn())
    {
        int32 tileX, tileY;
        GetRadarTile(tileX, tileY);
        StreamRadarSections(tileX, tileY);
    }
}

void CRadar::TakeDrawn()
{
    CPlayerPed* pPlayerPed = FindPlayerPed();
    CVehicle* pPlayerVehicle = FindPlayerVehicle();

    s_drawn.bOutside = CGame::currArea == AREA_MAIN_MAP && pPlayerPed->GetAreaCode() == AREA_MAIN_MAP;
    s_drawn.bMap = IsRadarMapDrawn();
    s_drawn.bOffTheMap = ms_bPlayerIsOffTheMap;
    s_drawn.nRadarZoom = CTheScripts::RadarZoomValue;
    s_drawn.bShowBlipOnAllLevels = CTheScripts::RadarShowBlipOnAllLevels;
    s_drawn.nRealTicks30 = CTimer::ms_nRealTicks30;
    s_drawn.nAirstrip = airstrip_location;

    s_drawn.vecPlayer = FindPlayerCentreOfWorldForMap(0);
    s_drawn.bInVehicle = pPlayerVehicle != NULL;
    s_drawn.bInPlane = IsPlane(pPlayerVehicle);
    if (pPlayerVehicle)
    {
        s_drawn.vecVehicle = pPlayerVehicle->GetPosition();
        s_drawn.fHorizon = CMaths::ATan2(-pPlayerVehicle->GetMatrix().GetForward().z, pPlayerVehicle->GetMatrix().GetUp().z) * (180.0f / PI);
    }
    for (int32 Player = 0; Player < 2; Player++)
    {
        auto& player = s_drawn.aPlayers[Player];
        CPlayerPed* pPed = FindPlayerPed(Player);
        // a plane has the ring round the radar instead
        player.bShown = pPed && !IsPlane(FindPlayerVehicle(Player));
        if (pPed)
        {
            player.bHidden = pPed->IsHidden();
            player.vecPosition = FindPlayerCentreOfWorldForMap(Player);
            player.fHeading = FindPlayerHeading(Player);
        }
    }

    s_drawn.aBlips.clear();
    for (const sRadarTrace& trace : ms_RadarTrace)
    {
        if (!trace.bTrackingBlip || (trace.nBlipDisplayFlag != BLIPDISPLAY_BOTH && trace.nBlipDisplayFlag != BLIPDISPLAY_BLIPONLY))
            continue;

        CEntity* pEntity = NULL;
        CVector vecPosition = trace.position;
        float fSearchLightRadius = 0.0f;
        switch (trace.BlipType)
        {
            case BLIPTYPE_CAR:
                pEntity = CPools::GetVehiclePool().GetAt(trace.PoolIndex);
                if (!pEntity)
                    continue;
                break;
            case BLIPTYPE_CHAR:
            {
                CPed* pPed = CPools::GetPedPool().GetAt(trace.PoolIndex);
                if (pPed)
                    pEntity = pPed->m_nPedFlags.bInVehicle ? (CEntity*)pPed->m_pMyVehicle : pPed;
                if (!pEntity)
                    continue;
                break;
            }
            case BLIPTYPE_OBJECT:
                pEntity = CPools::GetObjectPool().GetAt(trace.PoolIndex);
                if (!pEntity)
                    continue;
                break;
            case BLIPTYPE_PICKUP:
            {
                int32 ActualPickupIndex = CPickups::GetActualPickupIndex(trace.PoolIndex);
                if (ActualPickupIndex < 0)
                    continue;
                vecPosition = CPickups::aPickUps[ActualPickupIndex].GetCoors();
                break;
            }
            case BLIPTYPE_SEARCHLIGHT:
            {
                int32 ActualSearchlightIndex = CTheScripts::GetActualScriptThingIndex(trace.PoolIndex, SCRIPT_THING_SEARCHLIGHT);
                if (ActualSearchlightIndex < 0)
                    continue;
                const script_searchlight_struct& searchLight = CTheScripts::ScriptSearchLightArray[ActualSearchlightIndex];
                vecPosition = searchLight.SearchLightPointAt;
                fSearchLightRadius = searchLight.Radius;
                break;
            }
        }

        SDrawnBlip& blip = s_drawn.aBlips.emplace_back();
        blip.trace = trace;
        blip.trace.pEntryExit = NULL;
        blip.fHeading = 0.0f;
        blip.fSearchLightRadius = fSearchLightRadius;
        blip.nColour = GetRadarTraceColour(trace.nColour, trace.bBright, trace.bFriendly);
        if (pEntity)
        {
            vecPosition = pEntity->GetPosition();
            blip.fHeading = pEntity->GetHeading();
            if (pEntity->GetIsTypePed())
            {
                CEntryExit* pEE = ((CPed*)pEntity)->m_pLastEntryExit;
                if (pEE)
                    pEE->GetPositionRelativeToOutsideWorld(vecPosition);
            }
        }
        else if (trace.BlipType == BLIPTYPE_COORDS || trace.BlipType == BLIPTYPE_CONTACT)
        {
            if (trace.nCoordBlipAppearance == COORD_BLIP_APPEARANCE_NORMAL)
                blip.nColour = GetRadarTraceColour(trace.nColour, trace.bBright, false);
            else if (trace.nCoordBlipAppearance == COORD_BLIP_APPEARANCE_FRIEND)
                blip.nColour = HudColour.GetIntColour(HUD_COLOUR_DARKBLUE_RADAR);
            else
                blip.nColour = HudColour.GetIntColour(HUD_COLOUR_RED);
        }
        if (trace.pEntryExit)
            trace.pEntryExit->GetPositionRelativeToOutsideWorld(vecPosition);
        blip.vecPosition = vecPosition;
    }
}

void CRadar::BeforeRender()
{
    ZoneScopedN("CRadar::BeforeRender");
    if (CHud::IsRadarDrawn())
    {
        UpdateMap();
        TakeDrawn();
        NetGangZonesBeforeRender();
    }

    // after C3dMarkers' own part, they're drawn the next frame
    if (CHud::m_Wants_To_Draw_3dMarkers && !CWeapon::ms_bTakePhoto && !FrontEndMenuManager.m_bWantsToOpenMenu && !TheCamera.m_WideScreenOn)
        Draw3dMarkers();
}

void CRadar::DrawMap()
{
    if (s_drawn.bMap)
        DrawRadarMap();
}

void CRadar::DrawCoordBlip(int32 BlipIndex, bool bDrawSpriteBlip)
{
    const SDrawnBlip& blip = s_drawn.aBlips[BlipIndex];
    const sRadarTrace* p_RadarTrace = &blip.trace;
    const uint32 BlipColour = blip.nColour;

    if (bDrawSpriteBlip == (p_RadarTrace->nBlipSprite == RADAR_SPRITE_NONE))
        return;

    CVector2D radarPt;
    TransformRealWorldPointToRadarSpace(radarPt, CVector2D(blip.vecPosition));
    float AlphaMult = LimitRadarPoint(radarPt);
    uint8 BlipAlpha = CalculateBlipAlpha(AlphaMult);
    if (s_drawn.nRadarZoom)
        AlphaMult = 255.0f;
    if (!p_RadarTrace->bBlipFade)
        BlipAlpha = BlipColour;

    CVector2D screenPt;
    TransformRadarPointToScreenSpace(screenPt, radarPt);

    if (bDrawSpriteBlip)
    {
        if (p_RadarTrace->nBlipSprite)
        {
            if (!p_RadarTrace->bShortRange || AlphaMult <= 1.0f || FrontEndMenuManager.DisplayingMap)
            {
                DrawRadarSprite(p_RadarTrace->nBlipSprite, screenPt.x, screenPt.y, 255);
            }
        }
    }
    else if (p_RadarTrace->nBlipSprite == RADAR_SPRITE_NONE)
    {
        uint8 newBlipHeight;
        float bh = blip.vecPosition.z;
        float ph = s_drawn.vecPlayer.z;

        if (ph < bh - 2.0f)
            newBlipHeight = BLIP_HEIGHER_THAN_PLAYER;
        else if (ph > bh + 4.0f)
            newBlipHeight = BLIP_LOWER_THAN_PLAYER;
        else
            newBlipHeight = BLIP_LEVEL_TO_PLAYER;

        if (!FrontEndMenuManager.DisplayingMap || FrontEndMenuManager.m_bShowLegendGroup[2])
        {
            ShowRadarTraceWithHeight(screenPt.x, screenPt.y, p_RadarTrace->nBlipScale, BlipColour >> 24, BlipColour >> 16, BlipColour >> 8, BlipAlpha, newBlipHeight);

            AddBlipToLegendList(true, BlipIndex);
        }
    }
}

// the legend's group m_bShowLegendGroup[2] hides the arrows on the map, the sprites' sizes are HUD-scaled
void CRadar::DrawEntityBlip(int32 BlipIndex, bool bDrawSpriteBlip)
{
    const SDrawnBlip& blip = s_drawn.aBlips[BlipIndex];
    const sRadarTrace& trace = blip.trace;
    const bool bAirStrip = trace.BlipType == BLIPTYPE_AIRSTRIP;
    const bool bSearchLight = trace.BlipType == BLIPTYPE_SEARCHLIGHT;
    CVector WorldPosition = blip.vecPosition;
    CVector2D radarPt;
    CVector2D screenPt;
    float AlphaMult;

    // a zoomed in script radar draws every entity blip as an arrow in the shape pass
    bool bZoomedBlip = s_drawn.nRadarZoom && !s_drawn.bInVehicle && trace.BlipType != BLIPTYPE_OBJECT && trace.BlipType != BLIPTYPE_PICKUP;

    // optimisation: a blip draws in only one of DrawBlips' two passes (a sprite or a shape), so the other pass skips
    // it; the airstrip runs in both, its light steps in the sprite pass
    if (!bZoomedBlip && !bAirStrip && bDrawSpriteBlip == (trace.nBlipSprite == RADAR_SPRITE_NONE))
        return;

    static bool dont_display = false;
    const sAirStripStruct& airstrip = airstrip_table[s_drawn.nAirstrip];
    float Distance = 0.0f;
    if (bAirStrip)
    {
        Distance = CMaths::Sqrt((airstrip.pos_x - s_drawn.vecVehicle.x) * (airstrip.pos_x - s_drawn.vecVehicle.x) +
                                (airstrip.pos_y - s_drawn.vecVehicle.y) * (airstrip.pos_y - s_drawn.vecVehicle.y));
        if (Distance < 500.0f)
        {
            static int16 offset_pos = -airstrip.length;
            static int16 old_offset_pos = -airstrip.length;

            WorldPosition.x += CMaths::Cos(DEGTORAD(airstrip.direction)) * offset_pos;
            WorldPosition.y -= CMaths::Sin(DEGTORAD(airstrip.direction)) * offset_pos;
            TransformRealWorldPointToRadarSpace(radarPt, CVector2D(WorldPosition));

            // the light steps once per 30 Hz tick of real time, where the original stepped on frames
            // over 3 ms apart, so it sweeps at any frame rate as at 30 fps
            for (uint32 tick = 0; tick < s_drawn.nRealTicks30; tick++)
            {
                offset_pos += 100;
                if (offset_pos > airstrip.length)
                    offset_pos = -airstrip.length;

                if (old_offset_pos == offset_pos)
                    dont_display = false;

                if (radarPt.Magnitude() < 0.9f)
                {
                    old_offset_pos = offset_pos;
                    dont_display = true;
                }
            }
        }
        else
            dont_display = false;
    }

    TransformRealWorldPointToRadarSpace(radarPt, CVector2D(WorldPosition));
    AlphaMult = LimitRadarPoint(radarPt);
    TransformRadarPointToScreenSpace(screenPt, radarPt);

    if (trace.bShortRange && AlphaMult > 1.0f && !FrontEndMenuManager.DisplayingMap)
        return;

    if (bZoomedBlip)
    {
        if (bDrawSpriteBlip)
            return;

        if ((trace.bBlipRemain || radarPt.Magnitude() <= 1.0f) && (!FrontEndMenuManager.DisplayingMap || FrontEndMenuManager.m_bShowLegendGroup[2]))
        {
            float entity_dir = blip.fHeading;
            float bh = WorldPosition.z;
            float ph = s_drawn.vecPlayer.z;

            if (ph < bh - 2.0f)
            {
                if (s_drawn.bShowBlipOnAllLevels)
                    ShowRadarTraceWithHeight(screenPt.x, screenPt.y, trace.nBlipScale, blip.nColour >> 24, blip.nColour >> 16, blip.nColour >> 8, blip.nColour,
                                             BLIP_HEIGHER_THAN_PLAYER);
            }
            else if (ph > bh + 4.0f)
            {
                if (s_drawn.bShowBlipOnAllLevels)
                    ShowRadarTraceWithHeight(screenPt.x, screenPt.y, trace.nBlipScale, blip.nColour >> 24, blip.nColour >> 16, blip.nColour >> 8, blip.nColour,
                                             BLIP_LOWER_THAN_PLAYER);
            }
            else
            {
                float angle = g_view.camMode == CCam::MODE_TOPDOWN ? entity_dir + PI : entity_dir - (gTransformHeading + PI);
                DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_CENTRE], screenPt.x, screenPt.y, angle, HUD_SCALE_SQUARE(8.0f), HUD_SCALE_Y(8.0f),
                                        CRGBA(blip.nColour >> 24, blip.nColour >> 16, blip.nColour >> 8, 255));
            }
        }
        return;
    }

    if (!bDrawSpriteBlip)
    {
        if (!trace.nBlipSprite)
        {
            if (!FrontEndMenuManager.DisplayingMap || FrontEndMenuManager.m_bShowLegendGroup[2])
            {
                if (bSearchLight)
                {
                    if (radarPt.Magnitude() <= 0.9f && !FrontEndMenuManager.DisplayingMap)
                    {
                        // the light's radius on the radar, a dark ring and a light one a pixel inside
                        float radius = HUD_SCALE_X(RADAR_WIDTH) / m_radarRange * blip.fSearchLightRadius * 0.6f;
                        CSprite2d::DrawCircleAtNearClip(CVector2D(screenPt.x, screenPt.y), radius, CRGBA(0, 0, 0, 150), 15);
                        CSprite2d::DrawCircleAtNearClip(CVector2D(screenPt.x, screenPt.y), radius - HUD_SCALE_X(1.0f), CRGBA(220, 220, 220, 200), 15);
                    }
                }
                else if (bAirStrip)
                {
                    if (!FrontEndMenuManager.DisplayingMap && radarPt.Magnitude() < 0.9f && Distance < 500.0f)
                        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_RUNWAY_LIGHT], screenPt.x, screenPt.y, 0.0f, HUD_SCALE_SQUARE(8.0f), HUD_SCALE_Y(8.0f),
                                                CRGBA(255, 255, 255, 255));

                    TransformRealWorldPointToRadarSpace(radarPt, CVector2D(blip.vecPosition));
                    LimitRadarPoint(radarPt);
                    TransformRadarPointToScreenSpace(screenPt, radarPt);

                    if (FrontEndMenuManager.DisplayingMap)
                    {
                        // San Fierro's runway isn't turned
                        float dir = airstrip.direction;
                        if (s_drawn.nAirstrip != RADAR_AIRSTRIP_SF)
                            dir -= 90.0f;
                        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_RUNWAY], screenPt.x, screenPt.y, DEGTORAD(dir), HUD_SCALE_SQUARE(16.0f), HUD_SCALE_Y(16.0f),
                                                CRGBA(255, 255, 255, 255));
                        AddBlipToLegendList(false, RADAR_SPRITE_RUNWAY);
                    }
                    else if (!dont_display)
                    {
                        DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_RUNWAY], screenPt.x, screenPt.y, -gTransformHeading - DEGTORAD(airstrip.direction - 90.0f),
                                                HUD_SCALE_SQUARE(16.0f), HUD_SCALE_Y(16.0f), CRGBA(255, 255, 255, 255));
                    }
                }
                else
                {
                    uint8 newBlipHeight;
                    float bh = WorldPosition.z;
                    float ph = s_drawn.vecPlayer.z;

                    if (ph < bh - 2.0f)
                        newBlipHeight = BLIP_HEIGHER_THAN_PLAYER;
                    else if (ph > bh + 4.0f)
                        newBlipHeight = BLIP_LOWER_THAN_PLAYER;
                    else
                        newBlipHeight = BLIP_LEVEL_TO_PLAYER;

                    ShowRadarTraceWithHeight(screenPt.x, screenPt.y, trace.nBlipScale, blip.nColour >> 24, blip.nColour >> 16, blip.nColour >> 8, blip.nColour, newBlipHeight);
                }

                if (FrontEndMenuManager.DisplayingMap && !bSearchLight && !bAirStrip)
                    AddBlipToLegendList(true, BlipIndex);
            }
        }
    }
    else if (trace.nBlipSprite)
    {
        DrawRadarSprite(trace.nBlipSprite, screenPt.x, screenPt.y, 255);
    }
}

void CRadar::ClearBlipForEntity(eBlipType BlpType, int32 IndexInPool)
{
    uint32 ActualIndex;

    for (ActualIndex = 0; ActualIndex < NUM_RADAR_TRACES; ActualIndex++)
    {
        if (ms_RadarTrace[ActualIndex].BlipType == BlpType && ms_RadarTrace[ActualIndex].PoolIndex == IndexInPool)
            ClearActualBlip(ActualIndex);
    }
}

void CRadar::ClearBlip(int32 nIndex)
{
    int32 ActualIndex;
    ActualIndex = GetActualBlipArrayIndex(nIndex);
    if (ActualIndex != -1)
        ClearActualBlip(ActualIndex);
}

void CRadar::SetupAirstripBlips()
{
    if (IsPlane(FindPlayerVehicle()))
    {
        if (CTimer::m_FrameCounter30 & 4)
        {
            float Distance[RADAR_AIRSTRIP_MAX];
            for (uint8 c = 0; c < RADAR_AIRSTRIP_MAX; c++)
            {
                Distance[c] = CMaths::Sqrt((airstrip_table[c].pos_x - FindPlayerVehicle()->GetPosition().x) * (airstrip_table[c].pos_x - FindPlayerVehicle()->GetPosition().x) +
                                           (airstrip_table[c].pos_y - FindPlayerVehicle()->GetPosition().y) * (airstrip_table[c].pos_y - FindPlayerVehicle()->GetPosition().y));
            }

            uint8 Nearest;
            if (Distance[0] < Distance[1] && Distance[0] < Distance[2] && Distance[0] < Distance[3])
                Nearest = 0;
            else if (Distance[1] < Distance[0] && Distance[1] < Distance[2] && Distance[1] < Distance[3])
                Nearest = 1;
            else if (Distance[2] < Distance[0] && Distance[2] < Distance[1] && Distance[2] < Distance[3])
                Nearest = 2;
            else
                Nearest = 3;

            if (airstrip_location != Nearest && airstrip_blip)
            {
                ClearBlip(airstrip_blip);
                airstrip_blip = 0;
                airstrip_location = Nearest;
            }
        }

        if (airstrip_blip == 0)
        {
            airstrip_blip = SetCoordBlip(BLIPTYPE_AIRSTRIP, CVector(airstrip_table[airstrip_location].pos_x, airstrip_table[airstrip_location].pos_y, 0.0f), 0,
                                         BLIPDISPLAY_BLIPONLY, "CODEAIR");
        }
    }
    else if (airstrip_blip)
    {
        ClearBlip(airstrip_blip);
        airstrip_blip = 0;
    }
}

void CRadar::Initialise()
{
    int32 i;

    airstrip_blip = 0;
    airstrip_location = 0;

    for (i = 0; i < NUM_RADAR_TRACES; i++)
    {
        ClearActualBlip(i);
        ms_RadarTrace[i].ReferenceIndex = 1;
    }

    m_radarRange = RADAR_MAX_RANGE;

    for (i = 0; i < RADAR_NUM_TILES * RADAR_NUM_TILES; i++)
    {
        char name[16];
        StrPrintf(name, "radar%02d", i);
        gRadarTextures[i] = CTxdStore::FindTxdSlot(name);
    }
}

void CRadar::ClearActualBlip(int32 ActualIndex)
{
    if (ActualIndex >= 0 && ActualIndex < NUM_RADAR_TRACES)
    {
        SetRadarMarkerState(ActualIndex, false);
        ms_RadarTrace[ActualIndex].fBlipMarkerScale = 1.0f;
        ms_RadarTrace[ActualIndex].nBlipScale = 1;
        ms_RadarTrace[ActualIndex].pEntryExit = NULL;
        ms_RadarTrace[ActualIndex].nBlipSprite = RADAR_SPRITE_NONE;
        ms_RadarTrace[ActualIndex].bBright = true;
        ms_RadarTrace[ActualIndex].bTrackingBlip = false;
        ms_RadarTrace[ActualIndex].bShortRange = false;
        ms_RadarTrace[ActualIndex].bFriendly = false;
        ms_RadarTrace[ActualIndex].bBlipRemain = false;
        ms_RadarTrace[ActualIndex].bBlipFade = false;
        ms_RadarTrace[ActualIndex].nCoordBlipAppearance = COORD_BLIP_APPEARANCE_NORMAL;
        ms_RadarTrace[ActualIndex].nBlipDisplayFlag = BLIPDISPLAY_NEITHER;
        ms_RadarTrace[ActualIndex].BlipType = BLIPTYPE_UNUSED;
    }
}

void CRadar::DrawBlips()
{
    ZoneScopedN("CRadar::DrawBlips");
    CVector2D radarPt;
    CVector2D screenPt;

    // the full-screen map keeps its stretched layout
    int32 top = SCREEN_SCALE_Y(60.0f);
    int32 bottom = RsGlobal.screenHeight - SCREEN_SCALE_Y(60.0f);
    int32 left = SCREEN_SCALE_X(60.0f);
    int32 right = RsGlobal.screenWidth - SCREEN_SCALE_X(60.0f);

    // the radar's are taken by BeforeRender, others read the blips while it's drawn
    if (FrontEndMenuManager.DisplayingMap)
    {
        SetupAirstripBlips();
        TakeDrawn();
    }
    const int32 numBlips = (int32)s_drawn.aBlips.size();

    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::FOGENABLE, FALSE);

    TransformRadarPointToScreenSpace(screenPt, CVector2D(0.0f, 0.0f));

    if (!FrontEndMenuManager.DisplayingMap)
    {
        TransformRealWorldPointToRadarSpace(radarPt, vec2DRadarOrigin + CVector2D(0.0f, m_radarRange * 1.4142135f));
        LimitRadarPoint(radarPt);
        TransformRadarPointToScreenSpace(screenPt, radarPt);
        DrawRadarSprite(RADAR_SPRITE_NORTH, screenPt.x, screenPt.y, 255);
    }
    else if (FrontEndMenuManager.InOptionsMenu)
    {
        if ((!CPad::GetPad(0)->GetLeftMouseButtonOn() && FrontEndMenuManager.MousePosY > top && FrontEndMenuManager.MousePosY < bottom && FrontEndMenuManager.MousePosX > left &&
             FrontEndMenuManager.MousePosX < right) ||
            !FrontEndMenuManager.DisplayTheMouse)
        {
            TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(FrontEndMenuManager.MAP_AREA_X, FrontEndMenuManager.MAP_AREA_Y, 0.0f)));
            LimitRadarPoint(radarPt);
            TransformRadarPointToScreenSpace(screenPt, radarPt);
            LimitToMap(&screenPt.x, &screenPt.y);
            CSprite2d::DrawRect(CRect(SCREEN_SCALE_X(screenPt.x) - 1.0f, 0.0f, SCREEN_SCALE_X(screenPt.x) + 1.0f, RsGlobal.screenHeight), HudColour.GetRGBA(HUD_COLOUR_YELLOW));
            CSprite2d::DrawRect(CRect(0.0f, SCREEN_SCALE_Y(screenPt.y) - 1.0f, RsGlobal.screenWidth, SCREEN_SCALE_Y(screenPt.y) + 1.0f), HudColour.GetRGBA(HUD_COLOUR_YELLOW));
        }
    }

    bool Order = true;
    do
    {
        for (uint8 c = 1; c <= 3; c++)
        {
            for (int32 nBlip = 0; nBlip < numBlips; nBlip++)
            {
                const sRadarTrace& trace = s_drawn.aBlips[nBlip].trace;
                switch (trace.BlipType)
                {
                    case BLIPTYPE_COORDS:
                    case BLIPTYPE_CONTACT:
                        if (trace.nBlipSprite != RADAR_SPRITE_WAYPOINT)
                        {
                            if (DisplayThisBlip(trace.nBlipSprite, c))
                                DrawCoordBlip(nBlip, Order);
                        }
                        break;
                    case BLIPTYPE_CAR:
                    case BLIPTYPE_CHAR:
                    case BLIPTYPE_OBJECT:
                    case BLIPTYPE_PICKUP:
                        if (DisplayThisBlip(trace.nBlipSprite, c))
                            DrawEntityBlip(nBlip, Order);
                        break;
                    case BLIPTYPE_SEARCHLIGHT:
                    case BLIPTYPE_AIRSTRIP:
                        if (c == 3)
                        {
                            if (!s_drawn.bOffTheMap || !FrontEndMenuManager.DisplayingMap)
                                DrawEntityBlip(nBlip, Order);
                        }
                        break;
                }
            }
        }

        for (int32 nBlip = 0; nBlip < numBlips; nBlip++)
        {
            const sRadarTrace& trace = s_drawn.aBlips[nBlip].trace;
            if ((trace.BlipType == BLIPTYPE_COORDS || trace.BlipType == BLIPTYPE_CONTACT) && trace.nBlipSprite == RADAR_SPRITE_WAYPOINT && DisplayThisBlip(trace.nBlipSprite, 2))
                DrawCoordBlip(nBlip, Order);
        }

        FlushRadarTraces();
        Order = !Order;
    }
    while (!Order);

    if (FrontEndMenuManager.DisplayingMap)
    {
        TransformRealWorldPointToRadarSpace(radarPt, CVector2D(s_drawn.vecPlayer));
        LimitRadarPoint(radarPt);
        TransformRadarPointToScreenSpace(screenPt, radarPt);
        DrawYouAreHereSprite(screenPt.x, screenPt.y);
    }

    if (!FrontEndMenuManager.DisplayingMap)
    {
        for (const auto& player : s_drawn.aPlayers)
        {
            if (!player.bShown)
                continue;

            TransformRealWorldPointToRadarSpace(radarPt, CVector2D(player.vecPosition));
            LimitRadarPoint(radarPt);
            TransformRadarPointToScreenSpace(screenPt, radarPt);

            CRGBA PlayerBlipColour = player.bHidden ? CRGBA(50, 50, 80, 255) : CRGBA(255, 255, 255, 255);
            float angle = g_view.camMode == CCam::MODE_TOPDOWN ? player.fHeading + PI : player.fHeading - (gTransformHeading + PI);
            DrawRotatingRadarSprite(&RadarBlipSprites[RADAR_SPRITE_CENTRE], screenPt.x, screenPt.y, angle, HUD_SCALE_SQUARE(8.0f), HUD_SCALE_SQUARE(8.0f), PlayerBlipColour);
        }
    }
}
