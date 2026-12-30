#pragma once

#include "../Core/Maths/Quaternion.h"
#include "../Core/Maths/Vector.h"
#include "../Core/Templates/Pool.h"
#include "ClumpModelInfo.h"

#include <string.h>
#include <vector>

enum
{
    VEHICLE_MODINFO_FLAGS_STREAM_OUT_QUICKLY,            // streamed out again soon after a car of it is created
};

enum VehicleType
{
    VEHICLE_TYPE_NONE = -1,
    VEHICLE_TYPE_CAR,
    VEHICLE_TYPE_MONSTERTRUCK,
    VEHICLE_TYPE_QUADBIKE,
    VEHICLE_TYPE_HELI,
    VEHICLE_TYPE_PLANE,
    VEHICLE_TYPE_BOAT,
    VEHICLE_TYPE_TRAIN,
    VEHICLE_TYPE_NOT_USED,
    VEHICLE_TYPE_FAKE_PLANE,
    VEHICLE_TYPE_BIKE,
    VEHICLE_TYPE_BMX,
    VEHICLE_TYPE_TRAILER,
};

struct UpgradePosnDesc
{
    CVector posn;
    CQuaternion quat;
    int32 parentCompId;
};

enum VehicleAtomicType
{
    VEHICLE_ATOMIC_NONE,
    VEHICLE_ATOMIC_OK,
    VEHICLE_ATOMIC_DAMAGED,
    VEHICLE_ATOMIC_MASK,
    VEHICLE_ATOMIC_LEFT,
    VEHICLE_ATOMIC_RIGHT = 8,
    VEHICLE_ATOMIC_FRONT = 16,
    VEHICLE_ATOMIC_REAR = 32,
    VEHICLE_ATOMIC_ALPHA = 64,
    VEHICLE_ATOMIC_FLAT = 128,
    VEHICLE_ATOMIC_REARDOOR = 256,
    VEHICLE_ATOMIC_FRONTDOOR = 512,
    VEHICLE_ATOMIC_DONTCULL = 1024,
    VEHICLE_ATOMIC_UPGRADE = 2048,
    VEHICLE_ATOMIC_DONTRENDERALPHA = 4096,
    VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD = 8192,
    VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES = 16384,
    VEHICLE_ATOMIC_TOP = 32768,
};

enum VehicleUpgradePosn
{
    VEH_UPGRADE_BONNET,
    VEH_UPGRADE_BONNET_LEFT,
    VEH_UPGRADE_BONNET_RIGHT,
    VEH_UPGRADE_BONNET_DAMAGED,
    VEH_UPGRADE_BONNET_LEFT_DAMAGED,
    VEH_UPGRADE_BONNET_RIGHT_DAMAGED,
    VEH_UPGRADE_SPOILER,
    VEH_UPGRADE_SPOILER_DAMAGED,
    VEH_UPGRADE_WING_LEFT,
    VEH_UPGRADE_WING_RIGHT,
    VEH_UPGRADE_FRONTBULLBAR,
    VEH_UPGRADE_BACKBULLBAR,
    VEH_UPGRADE_FRONTLIGHTS,
    VEH_UPGRADE_FRONTLIGHTS_DAMAGED,
    VEH_UPGRADE_ROOF,
    VEH_UPGRADE_NITRO,
    VEH_UPGRADE_HYDRAULICS,
    VEH_UPGRADE_STEREO,
    VEH_UPGRADE_MAX,
};

struct VehicleDesc
{
    RwObjectNameIdAssocation* pAssocArray;
};

enum VehiclePartPosn
{
    VEHICLE_HEADLIGHTS_POSN,
    VEHICLE_TAILLIGHTS_POSN,
    VEHICLE_HEADLIGHTS2_POSN,
    VEHICLE_TAILLIGHTS2_POSN,
    VEHICLE_FRONTSEAT_POSN,
    VEHICLE_BACKSEAT_POSN,
    VEHICLE_EXHAUST_POSN,
    VEHICLE_ENGINE_POSN,
    VEHICLE_PETROLCAP_POSN,
    VEHICLE_HOOKUP_POSN,
    VEHICLE_PEDARM_POSN,
    VEHICLE_MISC_C_POSN,
    VEHICLE_MISC_D_POSN,
    VEHICLE_MISC_A_POSN,
    VEHICLE_MISC_B_POSN,
    VEHICLE_MAX_POSNS,
};
// the other vehicles' positions, which reuse the slots above
#define TRAIN_FRONT_POS 9
#define TRAIN_MID_POS 10
#define TRAIN_REAR_POS 11
#define PLANE_AILERON_POSN 9
#define PLANE_ELEVATOR_POSN 10
#define PLANE_RUDDER_POSN 11
// how far inside its wheel the inner one of double rear wheels (MF_DOUBLE_REAR_WHEELS) is, in the wheel's frame
#define DOUBLE_WHEEL_OFFSET (0.25f * 1.15f)
#define PLANE_WINGTIP_POSN 12
#define FAKE_PLANE_TAILLIGHT_POSN 0
#define FAKE_PLANE_LEFTLIGHT_POSN 1
#define FAKE_PLANE_RIGHTLIGHT_POSN 2
#define BOAT_FRONTSEAT_POSN 0
#define BIKE_BARGRIP_POSN 10
#define BIKE_MISC_A_POSN 11
#define BIKE_MISC_B_POSN 12

#define NUM_VEHICLE_STRUCTURES 212            // CVehicleStructure's pool size, one for each vehicle model (50 in the original, 127 in sa-mp, more at once crashed it)

// CVehicleModelInfo::m_compRules: two rules, one per 16 bits, each with up to three extras' numbers in its low nibbles (15: none) and its kind in the top nibble (0: no rule)
#define COMPRULE_ONE_OF 1                    // one of the listed extras
#define COMPRULE_ONE_OF_IF_RAIN 2            // the same, only while it rains (IsValidCompRule)
#define COMPRULE_ONE_OF_OR_NONE 3            // one of the listed extras or none
#define COMPRULE_ANY 4                       // any of the first five extras
#define COMPRULE_MAX_COMPS 3                 // the extras a rule lists
#define COMPRULE_COMP_BITS 4                 // one extra's number
#define COMPRULE_COMP_MASK 0xf
#define COMPRULE_NO_COMP 15                  // an empty slot in a rule
#define COMPRULE_COMPS_MASK 0xfff            // a rule's three extras
#define COMPRULE_KIND_SHIFT 12               // a rule's kind, above its extras
#define COMPRULE_SECOND_SHIFT 16             // the second rule
#define COMPRULE_ANY_NUM_EXTRAS 6            // COMPRULE_ANY's choice, silentpatch: 5 -> 6, extra6 was never picked

#define NUM_VEHICLE_EXTRAS 6                           // CVehicleStructure::m_pXtraAtomic, extra1 to extra6
#define NUM_VEHICLE_COLOURS 256                        // carcols.dat's colours (ms_vehicleColourTable), sa-mp: 128 -> 256
#define NUM_VEHICLE_COLOUR_SLOTS 4                     // a vehicle's primary to fourth colour
#define MAX_POSSIBLE_VEHICLE_COLOURS 8                 // carcols.dat's colour sets per vehicle
#define NUM_VEHICLE_REMAPS 4                           // m_remaps
#define NUM_WHEEL_UPGRADE_CLASSES 4                    // ms_numWheelUpgrades and ms_upgradeWheels' rows
#define MAX_WHEEL_UPGRADES 15                          // ms_upgradeWheels' columns
#define MAX_LINKED_UPGRADES 30                         // CLinkedUpgradeList's pairs
#define VEHICLE_GAME_NAME_LENGTH 8                     // m_gameName, the GXT key of the vehicle's name
#define CARPLATE_TEXT_LENGTH 8                         // tabCustomPlateText's characters plus a NUL (CustomCarPlateMgr.h's CARPLATE_NUM_CHARS)
#define VEHICLE_STEER_ANGLE_NOT_SET 999.99f            // Init's m_steerAngle, not set yet

// the material colours that mark a vehicle's paint and its lights in its model
#define VEHICLE_MATCOL_MASK 0xffffff            // the colour's RGB
#define VEHICLE_MATCOL_PRIMARY 0x00ff3c
#define VEHICLE_MATCOL_SECONDARY 0xaf00ff
#define VEHICLE_MATCOL_TERTIARY 0xffff00
#define VEHICLE_MATCOL_QUATERNARY 0xff00ff
#define VEHICLE_MATCOL_LIGHT_FRONT_LEFT 0x00afff
#define VEHICLE_MATCOL_LIGHT_FRONT_RIGHT 0xc8ff00
#define VEHICLE_MATCOL_LIGHT_REAR_LEFT 0x00ffb9
#define VEHICLE_MATCOL_LIGHT_REAR_RIGHT 0x003cff

// the environment map's coefficient passes to the materials as an integer, in thousandths, and ENVMAP_DISABLED turns the map off (DisableEnvMap)
#define ENVMAP_COEFF_SCALE 1000.0f
#define ENVMAP_DISABLED 0xffff

#define VEHICLE_REMAP_SEARCH_LAST_MODEL 630            // AddVehicleRemapTxd's model search: the vehicles' ids, from the first (MODEL_LANDSTAL) to past the last

class CVehicle;

void AddVehicleRemapTxd(const char* pName, int32 txdIndex);            // a txd named after a vehicle with digits is one of its remaps
extern rw::TexDictionary* vehicleTxd;

#define CARPLATE_DESIGN_DEFAULT 255            // nCarplateDesign: the current map region's

class CVehicleModelInfo : public CClumpModelInfo
{
private:
    rw::Material* pCustomPlateMaterial;
    char tabCustomPlateText[CARPLATE_TEXT_LENGTH + 1];
    uint8 nCarplateDesign;
    char m_gameName[VEHICLE_GAME_NAME_LENGTH];
    int32 m_vehicleType;

public:
    static void SetComponentsToUse(int8 comp1, int8 comp2)
    {
        ms_compsToUse[0] = comp1;
        ms_compsToUse[1] = comp2;
    }
    float m_wheelScale;
    float m_wheelScaleRear;

private:
    int16 m_wheelId;

public:
    int16 m_handlingId;

private:
    int8 m_numDoors;
    int8 m_flags;
    int8 m_wheelUpgradeClass;
    uint32 m_compRules;
    float m_steerAngle;

public:
    class CVehicleStructure
    {
    public:
        CVector m_positions[15];
        UpgradePosnDesc m_upgrades[18];
        rw::Atomic* m_pXtraAtomic[NUM_VEHICLE_EXTRAS];
        int8 m_numXtraAtomics;
        uint32 m_nFlagDamageModelsAvailable;
        static CPool<CVehicleModelInfo::CVehicleStructure, CVehicleModelInfo::CVehicleStructure>* m_pInfoPool;
        CVehicleStructure();
        ~CVehicleStructure();
        static void* operator new(size_t nSize)
        {
            return m_pInfoPool->New();
        }
        static void operator delete(void* pVoid)
        {
            m_pInfoPool->Delete((CVehicleModelInfo::CVehicleStructure*)pVoid);
        }
    };

private:
    CVehicleStructure* m_pStructure;
    std::vector<rw::Material*> m_dirtMaterials;            // the vehiclegrunge256 materials, drawn with the dirt level's texture
    // the carplate and carpback materials, drawn with each vehicle's plate and its design
    std::vector<rw::Material*> m_plateMaterials;
    std::vector<rw::Material*> m_platebackMaterials;
    uint8 m_possibleColours[NUM_VEHICLE_COLOUR_SLOTS][MAX_POSSIBLE_VEHICLE_COLOURS];
    uint8 m_numPossibleColours;
    uint8 m_lastColUsed;
    int16 m_upgradeModels[VEH_UPGRADE_MAX];
    int16 m_remaps[NUM_VEHICLE_REMAPS];            // texture dictionary slots
    char* m_animFileIndex;                         // the name of the animation file, until ConvertAnimFileIndex swaps it for the animation block's index, as in CClumpModelInfo

    static rw::RGBA ms_vehicleColourTable[NUM_VEHICLE_COLOURS];
    static VehicleDesc ms_vehicleDescs[];
    static rw::Texture* ms_pLightsTexture;
    static rw::Texture* ms_pLightsOnTexture;
    static int16 ms_numWheelUpgrades[NUM_WHEEL_UPGRADE_CLASSES];
    static int16 ms_upgradeWheels[NUM_WHEEL_UPGRADE_CLASSES][MAX_WHEEL_UPGRADES];
    // what the thread's vehicle is drawn with (SwapMaterialCB), a worker draws some
    static thread_local uint8 ms_currentCol[NUM_VEHICLE_COLOUR_SLOTS];
    static thread_local rw::Texture* ms_pRemapTexture;
    static thread_local rw::Texture* ms_pDirtTexture;
    static thread_local rw::Texture* ms_pPlateTexture;
    static thread_local rw::Texture* ms_pPlatebackTexture;
    static thread_local const CVehicleModelInfo* ms_pDrawnModel;
    static int8 ms_compsUsed[2];
    static int8 ms_compsToUse[2];

public:
    // ms_lightsOn's indices
    enum
    {
        FRONT_LEFT_LIGHT,
        FRONT_RIGHT_LIGHT,
        REAR_LEFT_LIGHT,
        REAR_RIGHT_LIGHT,
    };

private:
    static thread_local bool ms_lightsOn[4];

public:
    class CLinkedUpgradeList
    {
    public:
        int16 m_model1[MAX_LINKED_UPGRADES];
        int16 m_model2[MAX_LINKED_UPGRADES];
        int32 m_number;
        CLinkedUpgradeList()
        {
            m_number = 0;
        }
        void AddUpgradeLink(int16 m1, int16 m2);
        int16 FindOtherUpgrade(int16 modelId) const;
    };

    // ms_linkedUpgrades stays public: CRunningScript reads it too
    friend class CVehicle;
    static CLinkedUpgradeList ms_linkedUpgrades;

    CVehicleModelInfo();
    static void SetupCommonData();
    static void ShutdownLightTexture();
    virtual void Init()
    {
        CClumpModelInfo::Init();
        m_vehicleType = -1;
        m_wheelId = -1;
        m_steerAngle = VEHICLE_STEER_ANGLE_NOT_SET;
    }
    virtual uint8 GetModelType()
    {
        return MI_TYPE_VEHICLE;
    }
    virtual void SetClump(rw::Clump* pClump);
    virtual void DeleteRwObject();
    virtual rw::Object* CreateInstance();
    static void LoadVehicleColours();
    static void LoadVehicleUpgrades();
    static void ClearVehicleUpgrades();            // mod loader: every vehicle's upgrades and the links between them go, so carmods.dat can be read again
    using CClumpModelInfo::CreateInstance;
    virtual void SetAnimFile(const char* pName);
    virtual void ConvertAnimFileIndex();
    virtual int32 GetAnimFileIndex()
    {
        // an index in a pointer's slot (ConvertAnimFileIndex)
        return (int32)(intptr_t)m_animFileIndex;
    }
    int32 GetVehicleClass() const
    {
        return m_vehicleType;
    }
    void GetWheelPosn(int32 num, CVector& posn, bool bSkipTransforms);
    float GetWheelScale(bool bFrontWheel)
    {
        return bFrontWheel ? m_wheelScale : m_wheelScaleRear;
    }
    int32 GetWheelModelId()
    {
        return m_wheelId;
    }
    bool GetOriginalCompPosition(CVector& posn, int32 nId);
    int32 GetNumberOfDoors()
    {
        return m_numDoors;
    }
    void SetNumberOfDoors(const int32 numDoors)
    {
        m_numDoors = numDoors;
    }
    const CVector& GetPosnOnVehicle(VehiclePartPosn posn)
    {
        return m_pStructure->m_positions[posn];
    }
    // a boat's front seat is in its first position slot
    const CVector& GetFrontSeatPosn()
    {
        if (m_vehicleType == VEHICLE_TYPE_BOAT)
            return m_pStructure->m_positions[BOAT_FRONTSEAT_POSN];
        return m_pStructure->m_positions[VEHICLE_FRONTSEAT_POSN];
    }
    const CVector& GetBackSeatPosn()
    {
        return m_pStructure->m_positions[VEHICLE_BACKSEAT_POSN];
    }

    int32 GetHandlingId() const
    {
        return m_handlingId;
    }
    int32 ChooseComponent();
    int32 ChooseSecondComponent();
    static int32 GetMaximumNumberOfPassengersFromNumberOfDoors(int32 model_index);
    static rw::RGBA& GetVehicleColour(int32 col)
    {
        return ms_vehicleColourTable[col];
    }
    void FindEditableMaterialList();
    void SetVehicleColour(uint8 col1, uint8 col2, uint8 col3, uint8 col4);
    uint8 GetNumPossibleColours()
    {
        return m_numPossibleColours;
    }
    void ChooseVehicleColour(uint8& col1, uint8& col2, uint8& col3, uint8& col4, int32 inc);
    void SetEnvMapCoeff(float coeff);
    int32 GetNumRemaps();
    void AddRemap(int16 txdIndex);
    int32 GetRemapTxdIndex(int16 index)
    {
        return m_remaps[index];
    }
    static void SetRemapTexture(rw::Texture* pRemap)
    {
        ms_pRemapTexture = pRemap;
    }
    static void SetDirtTexture(rw::Texture* pDirt)
    {
        ms_pDirtTexture = pDirt;
    }
    static void SetPlateTextures(rw::Texture* pPlate, rw::Texture* pPlateback)
    {
        ms_pPlateTexture = pPlate;
        ms_pPlatebackTexture = pPlateback;
    }
    static void LoadEnvironmentMaps();
    void SetRenderPipelines();
    void SetCarCustomPlate();
    static void ShutdownEnvironmentMaps();
    static rw::Atomic* SetRenderPipelinesCB(rw::Atomic* pAtomic, void* pData);
    static void GetComponentsUsed(int8& comp1, int8& comp2)
    {
        comp1 = ms_compsUsed[0];
        comp2 = ms_compsUsed[1];
    }
    UpgradePosnDesc& GetUpgradeDescriptor(VehicleUpgradePosn upgrade)
    {
        return m_pStructure->m_upgrades[upgrade];
    }
    int32 GetVehicleUpgrade(int32 index)
    {
        return m_upgradeModels[index];
    }
    static void AddWheelUpgrade(int32 wheelClass, int32 model);
    static int32 GetNumWheelUpgrades(int32 wheelClass);
    static int32 GetWheelUpgrade(int32 wheelClass, int32 index);
    int32 GetWheelUpgradeClass()
    {
        return m_wheelUpgradeClass;
    }
    static rw::Object* SetAtomicFlagCB(rw::Object* pObj, void* pData);
    static rw::Object* ClearAtomicFlagCB(rw::Object* pObj, void* pData);
    static rw::Atomic* HideAllComponentsAtomicCB(rw::Atomic* pAtomic, void* pData);
    static void UseCommonVehicleTexDicationary();
    static void StopUsingCommonVehicleTexDicationary();
    static void SetupLightFlags(CVehicle* pVehicle);
    static void ClearLightFlags()
    {
        for (bool& bOn : ms_lightsOn)
            bOn = false;
    }
    void SetCustomCarPlateText(char* pText);
    char* GetCustomCarPlateText();
    bool CustomCarPlatingAvailable()
    {
        return pCustomPlateMaterial != NULL;
    }
    void SetCustomCarPlateDesign(uint8 carplateDesign)
    {
        nCarplateDesign = carplateDesign;
    }
    static uint8 GetMapRegionPlateDesign();
    uint8 GetUsedCarPlateDesign() const
    {
        return nCarplateDesign == CARPLATE_DESIGN_DEFAULT ? GetMapRegionPlateDesign() : nCarplateDesign;
    }
    uint8 GetCustomCarPlateDesign()
    {
        return nCarplateDesign;
    }
    static rw::Material* HasAlphaMaterialCB(rw::Material* pMaterial, void* pData);
    // the thread's atomics are drawn with the colours, lights, remap, dirt and plate set instead of the model's own,
    // until ResetEditableMaterials. the materials themselves stay as they are, another thread may be drawing them
    void SetEditableMaterials();
    static void ResetEditableMaterials();
    void SetAtomicRenderCallbacks();
    void SetVehicleComponentFlags(rw::Frame* pFrame, uint32 flags);
    // declared but never defined
private:
    void SetVehicleComponentFlags();

public:
    void SetGameName(const char* pName)
    {
        strncpy(m_gameName, pName, VEHICLE_GAME_NAME_LENGTH);
    }
    const char* GetGameName()
    {
        return m_gameName;
    }
    void SetVehicleClass(int32 type)
    {
        m_vehicleType = type;
    }
    void SetWheels(int32 id, float scale, float scaleRear)
    {
        m_wheelId = id;
        m_wheelScale = scale;
        m_wheelScaleRear = scaleRear;
    }
    void SetBikeVars(int32 nAngle, float scale, float scaleRear)
    {
        m_steerAngle = nAngle;
        m_wheelScale = scale;
        m_wheelScaleRear = scaleRear;
    }
    float GetSteerAngle()
    {
        return m_steerAngle;
    }
    void SetHandlingId(int32 id)
    {
        m_handlingId = id;
    }
    void SetFlags(int32 flags)
    {
        m_flags = flags;
    }
    bool GetFlag(int32 flag)
    {
        return (m_flags & (1 << flag)) ? true : false;
    }
    void SetComponentRulesMask(uint32 rules)
    {
        m_compRules = rules;
    }
    bool IsCompDamageModelAvailable(uint32 nCompIndex)
    {
        return m_pStructure->m_nFlagDamageModelsAvailable & (1 << nCompIndex);
    }
    void SetVehicleUpgrade(int32 index, int32 modelId)
    {
        if (index < VEH_UPGRADE_MAX)
            m_upgradeModels[index] = modelId;
    }
    static const CLinkedUpgradeList& GetLinkedUpgradeList()
    {
        return ms_linkedUpgrades;
    }
    void SetWheelUpgradeClass(int8 wheelClass)
    {
        m_wheelUpgradeClass = wheelClass;
    }
    rw::Material* GetCustomPlateMaterial()
    {
        return pCustomPlateMaterial;
    }
    void PreprocessHierarchy();
    static rw::Frame* CollapseFramesCB(rw::Frame* pFrame, void* pData);
    static rw::Object* MoveObjectsCB(rw::Object* pObj, void* pData);
    static rw::Atomic* SetAtomicRendererCB(rw::Atomic* pAtomic, void* pData);
    static rw::Atomic* SetAtomicRendererCB_RealHeli(rw::Atomic* pAtomic, void* pData);
    static rw::Atomic* SetAtomicRendererCB_Boat(rw::Atomic* pAtomic, void* pData);
    static rw::Atomic* SetAtomicRendererCB_Train(rw::Atomic* pAtomic, void* pData);
    static rw::Atomic* SetAtomicRendererCB_BigVehicle(rw::Atomic* pAtomic, void* pData);
    static rw::Atomic* HideDamagedAtomicCB(rw::Atomic* pAtomic, void* pData);
    static void SwapMaterialCB(rw::Atomic* pAtomic, rw::vk::MaterialSwap* pSwap);
    static rw::Material* SetEnvironmentMapCB(rw::Material* pMaterial, void* pData);
    static rw::Atomic* SetEnvironmentMapAtomicCB(rw::Atomic* pAtomic, void* pData);
    static rw::Atomic* SetEnvMapCoeffAtomicCB(rw::Atomic* pAtomic, void* pData);
    static rw::Material* SetEnvMapCoeffCB(rw::Material* pMaterial, void* pData);
    static rw::Texture* FindTextureCB(const char* pTexname);
};
