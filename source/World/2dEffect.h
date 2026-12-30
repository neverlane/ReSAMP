#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/MemoryMgr.h"
#include "../Core/_types.h"
#include "../Renderer/RwStuff/Handy.h"

// the names' sizes in the model files
#define EFFECT_TEXTURE_NAME_LENGTH 24
#define EFFECT_PARTICLE_NAME_LENGTH 24
#define PEDQUEUE_SCRIPT_NAME_LENGTH 8
#define ENTRYEXIT_TITLE_LENGTH 8            // control/EntryExits.h defines it too, identically
#define ROADSIGN_TEXT_SIZE 64
#define EFFECT_LIGHT_DEFAULT_DIR_Z 100                 // straight up in hundredths, the older light format has no direction
#define ENTRYEXIT_OPEN_ALL_DAY_SHUT_TIME 24            // open all day, with openTime 0 (EntryExits.h defines it too)

#define LIGHT_FLAG_CORONA_LOS_CHECK 0x1            // CLightAttr::m_flags
// bits 1-2 are a CPointLights::FOGEFF_ value
#define LIGHT_FLAG_FOG_ON 0x2
#define LIGHT_FLAG_FOG_ALWAYS 0x4
#define LIGHT_FLAG_FOG_SHIFT 1
#define LIGHT_FLAG_FOG_MASK 3
#define LIGHT_FLAG_CORONA_NEON_FADE 0x10            // RegisterCorona's bNeonFade
// lit by day (fading out as night comes) and at night (fading in)
#define LIGHT_FLAG_AT_DAY 0x20
#define LIGHT_FLAG_AT_NIGHT 0x40
#define LIGHT_FLAG_FLICKER 0x80            // a random dimming of up to 37% each frame
// the corona is only seen from below, and has a white core
#define LIGHT_FLAG_CORONA_ONLY_FROM_BELOW 0x100
#define LIGHT_FLAG_CORONA_WHITE_CORE 0x400
// off three frames out of four, or on one frame in 64 and at half on the next
#define LIGHT_FLAG_BLINK_FAST 0x200
#define LIGHT_FLAG_BLINK_SLOW 0x1000
#define LIGHT_FLAG_DIRECTIONAL 0x800            // seen only from the side m_lightDirX/Y/Z points to

enum ePedQueueType
{
    QT_ATM,
    QT_SEAT,
    QT_BUS_STOP,
    QT_PIZZA,
    QT_SHELTER,
    QT_TRIGGER_SCRIPT,
    QT_LOOK_AT,
    QT_SCRIPTED,
    QT_PARK,
    QT_STEP,
    MAX_NUM_QUEUE_TYPES,
};

// also the furniture group FurnitureManager_c reads (GetGroupId)
enum eInteriorType
{
    IT_SHOP,
    IT_OFFICE,
    IT_LOUNGE,
    IT_BEDROOM,
    IT_KITCHEN,
    IT_BATHROOM,
    IT_OFFLICENSE,
    IT_HOTELROOM,
    IT_MISC,
    MAX_NUM_INTERIOR_TYPES,
    IT_TESTROOM = 99,
};

enum e2dEffectType
{
    ET_LIGHT,
    ET_PARTICLE,
    ET_PEDQUEUE = 3,
    ET_SUNGLARE,
    ET_INTERIOR,
    ET_ENTRYEXIT,
    ET_ROADSIGN,
    ET_TRIGGERPOINT,
    ET_COVERPOINT,
    ET_ESCALATOR,
};

enum eFlashiness
{
    FL_CONSTANT,
    FL_RANDOM,
    FL_RANDOM_OVERRIDE_IF_WET,
    FL_ONCE_SECOND,
    FL_TWICE_SECOND,
    FL_FIVE_SECOND,
    FL_RANDOM_FLASHINESS,
    FL_OFF,
    FL_RED_LIGHTS_FOR_BRIDGE,
    FL_ALARM,
    FL_ON_WHEN_RAINING,
    FL_CYCLE_1,
    FL_CYCLE_2,
    FL_CYCLE_3,
};

struct CLightAttr
{
    rw::RGBA m_colour;
    float m_lodDistance;
    float m_size;
    float m_coronaSize;
    float m_shadowSize;
    uint16 m_flags;
    uint8 m_flashiness;
    uint8 m_reflectionType;
    uint8 m_lensFlareType;
    uint8 m_shadowAlpha;
    uint8 m_shadowDepth;
    int8 m_lightDirX;
    int8 m_lightDirY;
    int8 m_lightDirZ;
    rw::Texture* m_pCoronaTex;
    rw::Texture* m_pShadowTex;
};

struct CParticleAttr
{
    char m_name[EFFECT_PARTICLE_NAME_LENGTH];
};

struct CPedQueueAttr
{
    rw::V3d m_queueDir;
    rw::V3d m_useDir;
    rw::V3d m_forwardDir;
    uint8 m_type;
    uint8 m_flags;
    char m_scriptName[PEDQUEUE_SCRIPT_NAME_LENGTH];
};

struct CInteriorAttr
{
    uint8 m_type;
    int8 m_group;
    uint8 m_width;
    uint8 m_depth;
    uint8 m_height;
    int8 m_door;
    int8 m_lDoorStart;
    int8 m_lDoorEnd;
    int8 m_rDoorStart;
    int8 m_rDoorEnd;
    int8 m_tDoorStart;
    int8 m_tDoorEnd;
    int8 m_lWindowStart;
    int8 m_lWindowEnd;
    int8 m_rWindowStart;
    int8 m_rWindowEnd;
    int8 m_tWindowStart;
    int8 m_tWindowEnd;
    int8 m_noGoLeft[3];
    int8 m_noGoBottom[3];
    int8 m_noGoWidth[3];
    int8 m_noGoDepth[3];
    uint8 m_seed;
    uint8 m_status;
    float m_rot;
};

// the stream reader takes this size, or 4 less for the older format
struct CEntryExitAttr
{
    float prot;
    float wx;
    float wy;
    float spawnx;
    float spawny;
    float spawnz;
    float spawnrot;
    int16 areacode;
    uint8 flags;
    uint8 extracol;
    char cTitle[ENTRYEXIT_TITLE_LENGTH];
    uint8 openTime;
    uint8 shutTime;
    uint8 extraFlags;
};

struct CRoadsignAttrFlags
{
    uint16 nNumLines : 2;
    uint16 nNumLetters : 2;
    uint16 nPaletteID : 2;
    uint16 : 10;
};

struct CRoadsignAttr
{
    float width;
    float height;
    float rotX;
    float rotY;
    float rotZ;
    union
    {
        uint16 flags;
        CRoadsignAttrFlags rsFlags;
    };
    char* textTabPtr;
    rw::Atomic* m_rsAtomic;
};

struct CTriggerPointAttr
{
    int32 Index;
};

struct CCoverPointAttr
{
    float DirOfCoverX;
    float DirOfCoverY;
    int8 Usage;
};

struct CEscalatorAttr
{
    float Coors1X;
    float Coors1Y;
    float Coors1Z;
    float Coors2X;
    float Coors2Y;
    float Coors2Z;
    float Coors3X;
    float Coors3Y;
    float Coors3Z;
    bool bGoingUp;
};

class C2dEffect
{
public:
    CVector m_posn;
    uint8 m_type;
    union
    {
        CLightAttr l;
        CParticleAttr p;
        CPedQueueAttr q;
        CInteriorAttr i;
        CEntryExitAttr e;
        CRoadsignAttr rs;
        CTriggerPointAttr t;
        CCoverPointAttr c;
        CEscalatorAttr es;
    } attr;
    void Shutdown();
    static bool PluginAttach();
    static void FindParticleTxd();            // the game does before another thread reads a model, the slots are its own
    static uint16 Roadsign_GetNumLinesFromFlags(CRoadsignAttrFlags rsFlags);
    static uint16 Roadsign_GetNumLettersFromFlags(CRoadsignAttrFlags rsFlags);
    static uint16 Roadsign_GetPaletteIDFromFlags(CRoadsignAttrFlags rsFlags);
};

inline void C2dEffect::Shutdown()
{
    if (m_type == ET_LIGHT)
    {
        if (attr.l.m_pCoronaTex)
        {
            attr.l.m_pCoronaTex->destroy();
            attr.l.m_pCoronaTex = NULL;
        }

        if (attr.l.m_pShadowTex)
        {
            attr.l.m_pShadowTex->destroy();
            attr.l.m_pShadowTex = NULL;
        }
    }
    else if (m_type == ET_ROADSIGN)
    {
        if (attr.rs.textTabPtr)
        {
            CMemoryMgr::Free(attr.rs.textTabPtr);
            attr.rs.textTabPtr = NULL;
        }

        if (attr.rs.m_rsAtomic)
        {
            DESTROYATOMIC(attr.rs.m_rsAtomic);
            attr.rs.m_rsAtomic = NULL;
        }
    }
}

extern int32 g2dEffectPluginOffset;

rw::Atomic* Get2DEffectAtomic(rw::Clump* pClump);            // the clump's first atomic with 2d effects

inline uint32 RpGeometryGetNum2dEffects(rw::Geometry* pGeom)
{
    if (*PLUGINOFFSET(uint32*, pGeom, g2dEffectPluginOffset))
        return **PLUGINOFFSET(uint32*, pGeom, g2dEffectPluginOffset);
    return 0;
}

inline C2dEffect* RpGeometryGet2dEffect(rw::Geometry* pGeom, uint32 index)
{
    C2dEffect* pEffects = (C2dEffect*)(*PLUGINOFFSET(uint8*, pGeom, g2dEffectPluginOffset) + 4);
    return &pEffects[index];
}
