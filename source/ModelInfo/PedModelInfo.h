#pragma once

#include "../Animation/AnimManagerData.h"
#include "../Collision/ColModel.h"
#include "ClumpModelInfo.h"

enum ePedType
{
    PEDTYPE_PLAYER1,
    PEDTYPE_PLAYER2,
    PEDTYPE_PLAYER_NETWORK,
    PEDTYPE_PLAYER_UNUSED,
    PEDTYPE_CIVMALE,
    PEDTYPE_CIVFEMALE,
    PEDTYPE_COP,
    PEDTYPE_GANG1,
    PEDTYPE_GANG2,
    PEDTYPE_GANG3,
    PEDTYPE_GANG4,
    PEDTYPE_GANG5,
    PEDTYPE_GANG6,
    PEDTYPE_GANG7,
    PEDTYPE_GANG8,
    PEDTYPE_GANG9,
    PEDTYPE_GANG10,
    PEDTYPE_DEALER,
    PEDTYPE_MEDIC,
    PEDTYPE_FIRE,
    PEDTYPE_CRIMINAL,
    PEDTYPE_BUM,
    PEDTYPE_PROSTITUTE,
    PEDTYPE_SPECIAL,
    PEDTYPE_MISSION1,
    PEDTYPE_MISSION2,
    PEDTYPE_MISSION3,
    PEDTYPE_MISSION4,
    PEDTYPE_MISSION5,
    PEDTYPE_MISSION6,
    PEDTYPE_MISSION7,
    PEDTYPE_MISSION8,
    PEDTYPE_LAST_PEDTYPE,
};

#define NUM_GANGS 10            // the gangs, PEDTYPE_GANG1 to PEDTYPE_GANG10

enum ePedStats
{
    PEDSTAT_PLAYER,
    PEDSTAT_COP,
    PEDSTAT_MEDIC,
    PEDSTAT_FIRE,
    PEDSTAT_GANG1,
    PEDSTAT_GANG2,
    PEDSTAT_GANG3,
    PEDSTAT_GANG4,
    PEDSTAT_GANG5,
    PEDSTAT_GANG6,
    PEDSTAT_GANG7,
    PEDSTAT_GANG8,
    PEDSTAT_GANG9,
    PEDSTAT_GANG10,
    PEDSTAT_STREET_GUY,
    PEDSTAT_SUIT_GUY,
    PEDSTAT_SENSIBLE_GUY,
    PEDSTAT_GEEK_GUY,
    PEDSTAT_OLD_GUY,
    PEDSTAT_TOUGH_GUY,
    PEDSTAT_STREET_GIRL,
    PEDSTAT_SUIT_GIRL,
    PEDSTAT_SENSIBLE_GIRL,
    PEDSTAT_GEEK_GIRL,
    PEDSTAT_OLD_GIRL,
    PEDSTAT_TOUGH_GIRL,
    PEDSTAT_TRAMP_MALE,
    PEDSTAT_TRAMP_FEMALE,
    PEDSTAT_TOURIST,
    PEDSTAT_PROSTITUTE,
    PEDSTAT_CRIMINAL,
    PEDSTAT_BUSKER,
    PEDSTAT_TAXIDRIVER,
    PEDSTAT_PSYCHO,
    PEDSTAT_STEWARD,
    PEDSTAT_SPORTSFAN,
    PEDSTAT_SHOPPER,
    PEDSTAT_OLDSHOPPER,
    PEDSTAT_BEACH_GUY,
    PEDSTAT_BEACH_GIRL,
    PEDSTAT_SKATER,
    PEDSTAT_STD_MISSION,
    PEDSTAT_COWARD,
    PEDSTAT_NUM,
};

class CPedStats
{
public:
    char m_sPedStatName[24];
    float m_fMaxHeadingChange;
    int8 m_nTemper;
    float m_fDefendMult;
    static CPedStats* ms_apPedStats;
    static void Initialise();
    static void Shutdown();
    static void LoadPedStats();
    static CPedStats* GetPedStatInfo(char* pString);
    static CPedStats* GetPedStatInfo(int32 nStatType)
    {
        return &ms_apPedStats[nStatType];
    }
    static ePedStats GetPedStatType(char* pString);
};

enum ePedPieceTypes
{
    PED_COL_SPHERE_LEG,
    PED_COL_SPHERE_MID,
    PED_COL_SPHERE_HEAD,
    PED_SPHERE_CHEST,
    PED_SPHERE_MIDSECTION,
    PED_SPHERE_UPPERARM_L,
    PED_SPHERE_UPPERARM_R,
    PED_SPHERE_LEG_L,
    PED_SPHERE_LEG_R,
    PED_SPHERE_HEAD,
};

enum ePedModelInfoFlags
{
    PED_MINFO_FLAG_BUYSDRUGS,
};

typedef struct
{
    char* pName;
    uint32 boneId;
    int32 nPieceType;
    float xOffset;
    float yOffset;
    float zOffset;
    float fRadius;
} colModelNodeInfo;

#define NUM_PED_COL_SPHERES 12
// the hit col model's bounds: CreateHitColModelSkinned's box at the ped's centre, and AnimatePedColModelSkinned's (and
// its world version's) cube round the spine
#define PED_HIT_COL_BOUND_RADIUS 1.5f
#define PED_HIT_COL_HALF_WIDTH 0.5f
#define PED_HIT_COL_HALF_HEIGHT 1.2f
#define PED_ANIM_HIT_COL_HALF_SIZE 1.2f

class CPedModelInfo : public CClumpModelInfo
{
protected:
    static RwObjectNameIdAssocation m_pPedIds[];
    static colModelNodeInfo m_pColNodeInfos[];
    AssocGroupId m_motionAnimGroup;
    ePedType m_defaultPedType;
    ePedStats m_defaultPedStats;
    uint16 m_drivesWhichCars;
    uint16 m_flags;
    CColModel* m_pHitColModel;
    int8 m_radio1;
    int8 m_radio2;
    int16 m_AudioPedType;

public:
    CPedModelInfo()
    {
        m_pHitColModel = NULL;
    }
    virtual ~CPedModelInfo()
    {
        delete m_pHitColModel;
    }
    virtual uint8 GetModelType()
    {
        return MI_TYPE_PED;
    }
    virtual void InitCopy(const char* pName)
    {
        CClumpModelInfo::InitCopy(pName);
        m_pHitColModel = NULL;
    }
    virtual void SetClump(rw::Clump* pClump);
    virtual void DeleteRwObject();
    void SetMotionAnimGroup(AssocGroupId grp)
    {
        m_motionAnimGroup = grp;
    }
    AssocGroupId GetMotionAnimGroup()
    {
        return m_motionAnimGroup;
    }
    void SetDefaultPedType(ePedType type)
    {
        m_defaultPedType = type;
    }
    ePedType GetDefaultPedType()
    {
        return m_defaultPedType;
    }
    void SetDefaultPedStats(ePedStats nType)
    {
        m_defaultPedStats = nType;
    }
    ePedStats GetDefaultPedStats()
    {
        return m_defaultPedStats;
    }
    void SetCanDriveCars(uint32 drives)
    {
        m_drivesWhichCars = drives;
    }
    void SetFlags(uint32 flags)
    {
        m_flags = flags;
    }
    bool GetFlag(uint32 type)
    {
        return m_flags & (1 << type);
    }
    static ePedType FindPedType(char* pString);            // was CPedType's: peds.ide's ped type names
    static bool IsFemaleType(const int32 PedTypeIndex)
    {
        return PedTypeIndex == PEDTYPE_PROSTITUTE || PedTypeIndex == PEDTYPE_CIVFEMALE;
    }
    CColModel* GetHitColModel()
    {
        return m_pHitColModel;
    }
    void SetRadioStations(int32 radio1, int32 radio2)
    {
        m_radio1 = radio1;
        m_radio2 = radio2;
    }
    int32 GetFirstRadioStation()
    {
        return m_radio1;
    }
    int32 GetSecondRadioStation()
    {
        return m_radio2;
    }
    void CreateHitColModelSkinned(rw::Clump* pClump);
    CColModel* AnimatePedColModelSkinned(rw::Clump* pClump);
    // for a line test: NULL when the line misses the model's box, grown by fGrowth. mat is the ped's
    CColModel* AnimatePedColModelSkinned(rw::Clump* pClump, const CMatrix& mat, const CColLine& line, float fGrowth);
    CColModel* AnimatePedColModelSkinnedWorld(rw::Clump* pClump);
    void SetAudioPedType(int16 apt)
    {
        m_AudioPedType = apt;
    }
    int16 GetAudioPedType()
    {
        return m_AudioPedType;
    }
};
