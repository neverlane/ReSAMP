#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"
#include "Transmission.h"

static const uint8 MAX_KEYWORD_LENGTH = 14; // a handling.cfg vehicle name's size (VehicleNames' rows)

// handling.cfg's units
static const float HEADER_CONST_3_6 = 3.6f;
static const float HEADER_CONST_50 = 50.0f;
static const float HEADER_CONST_1_50 = 1.0f / HEADER_CONST_50;
static const float HEADER_CONST_100_3_6 = 100.0f / HEADER_CONST_3_6;
static const float GAME_ACCELERATION_CONST = 1.0f / (HEADER_CONST_50 * HEADER_CONST_50); // handling.cfg's accelerations to game units
static const float G_fGravity = GAME_ACCELERATION_CONST * 10.0f;
static const float GAME_VELOCITY_CONST = 0.277778f / HEADER_CONST_50;
static const float GAME_AIR_RESISTANCE_MASS = 1000.0f;
// handling.cfg's collision damage multipliers are for a car of this mass, and the game's scale with 1 / mass
#define HANDLING_COLLISION_DAMAGE_MASS 2000.0f

typedef enum
{
    VT_LANDSTAL,
    VT_BRAVURA,
    VT_BUFFALO,
    VT_LINERUN,
    VT_PEREN,
    VT_SENTINEL,
    VT_DUMPER,
    VT_FIRETRUK,
    VT_TRASH,
    VT_STRETCH,
    VT_MANANA,
    VT_INFERNUS,
    VT_VOODOO,
    VT_PONY,
    VT_MULE,
    VT_CHEETAH,
    VT_AMBULAN,
    VT_MOONBEAM,
    VT_ESPERANT,
    VT_TAXI,
    VT_WASHINGTON,
    VT_BOBCAT,
    VT_MRWHOOP,
    VT_BFINJECT,
    VT_PREMIER,
    VT_ENFORCER,
    VT_SECURICA,
    VT_BANSHEE,
    VT_BUS,
    VT_RHINO,
    VT_BARRACKS,
    VT_HOTKNIFE,
    VT_ARTICT1,
    VT_PREVION,
    VT_COACH,
    VT_CABBIE,
    VT_STALLION,
    VT_RUMPO,
    VT_RCBANDIT,
    VT_ROMERO,
    VT_PACKER,
    VT_MONSTER,
    VT_ADMIRAL,
    VT_TRAM,
    VT_AIRTRAIN,
    VT_ARTICT2,
    VT_TURISMO,
    VT_FLATBED,
    VT_YANKEE,
    VT_GOLFCART,
    VT_SOLAIR,
    VT_TOPFUN,
    VT_GLENDALE,
    VT_OCEANIC,
    VT_PATRIOT,
    VT_HERMES,
    VT_SABRE,
    VT_ZR350,
    VT_WALTON,
    VT_REGINA,
    VT_COMET,
    VT_BURRITO,
    VT_CAMPER,
    VT_BAGGAGE,
    VT_DOZER,
    VT_RANCHER,
    VT_FBIRANCHER,
    VT_VIRGO,
    VT_GREENWOOD,
    VT_HOTRING,
    VT_SANDKING,
    VT_BLISTAC,
    VT_BOXVILLE,
    VT_BENSON,
    VT_MESA,
    VT_BLOODRA,
    VT_BLOODRB,
    VT_SUPERGT,
    VT_ELEGANT,
    VT_JOURNEY,
    VT_PETROL,
    VT_RDTRAIN,
    VT_NEBULA,
    VT_MAJESTIC,
    VT_BUCCANEE,
    VT_CEMENT,
    VT_TOWTRUCK,
    VT_FORTUNE,
    VT_CADRONA,
    VT_FBITRUCK,
    VT_WILLARD,
    VT_FORKLIFT,
    VT_TRACTOR,
    VT_COMBINE,
    VT_FELTZER,
    VT_REMINGTON,
    VT_SLAMVAN,
    VT_BLADE,
    VT_FREIGHT,
    VT_STREAK,
    VT_VINCENT,
    VT_BULLET,
    VT_CLOVER,
    VT_SADLER,
    VT_RANGER,
    VT_HUSTLER,
    VT_INTRUDER,
    VT_PRIMO,
    VT_TAMPA,
    VT_SUNRISE,
    VT_MERIT,
    VT_UTILITY,
    VT_YOSEMITE,
    VT_WINDSOR,
    VT_MONSTER_A,
    VT_MONSTER_B,
    VT_URANUS,
    VT_JESTER,
    VT_SULTAN,
    VT_STRATUM,
    VT_ELEGY,
    VT_TIGER,
    VT_FLASH,
    VT_TAHOMA,
    VT_SAVANNA,
    VT_BANDITO,
    VT_FREIFLAT,
    VT_STREAKC,
    VT_KART,
    VT_MOWER,
    VT_DUNE,
    VT_SWEEPER,
    VT_BROADWAY,
    VT_TORNADO,
    VT_DFT30,
    VT_HUNTLEY,
    VT_STAFFORD,
    VT_NEWSVAN,
    VT_TUG,
    VT_PETROTR,
    VT_EMPEROR,
    VT_FLOAT,
    VT_EUROS,
    VT_HOTDOG,
    VT_CLUB,
    VT_ARTICT3,
    VT_RCCAM,
    VT_POLICE_SF,
    VT_POLICE_LS,
    VT_POLICE_VG,
    VT_POLRANGER,
    VT_PICADOR,
    VT_SWATVAN,
    VT_ALPHA,
    VT_PHEONIX,
    VT_BAGBOXA,
    VT_BAGBOXB,
    VT_TUGSTAIR,
    VT_BOXBURG,
    VT_FARMTR1,
    VT_UTILTR1,
    VT_ROLLER,
    VT_BIKE,
    VT_MOPED,
    VT_DIRTBIKE,
    VT_FCR900,
    VT_NRG500,
    VT_HPV1000,
    VT_BF400,
    VT_WAYFARER,
    VT_QUADBIKE,
    VT_BMX,
    VT_CHOPPERBIKE,
    VT_MTB,
    VT_FREEWAY,
    VT_PREDATOR,
    VT_SPEEDER,
    VT_REEFER,
    VT_RIO,
    VT_SQUALO,
    VT_TROPIC,
    VT_COASTGUARD,
    VT_DINGHY,
    VT_MARQUIS,
    VT_CUPBOAT,
    VT_LAUNCH,
    VT_SEAPLANE,
    VT_VORTEX,
    VT_RUSTLER,
    VT_BEAGLE,
    VT_CROPDUST,
    VT_STUNT,
    VT_SHAMAL,
    VT_HYDRA,
    VT_NEVADA,
    VT_AT400,
    VT_ANDROM,
    VT_DODO,
    VT_SPARROW,
    VT_SEASPARROW,
    VT_MAVERICK,
    VT_COASTMAV,
    VT_POLICEMAV,
    VT_HUNTER,
    VT_LEVIATHN,
    VT_CARGOBOB,
    VT_RAINDANC,
    VT_RCBARON,
    VT_RCGOBLIN,
    VT_RCRAIDER,
    VT_MAX,
} tVehicleType;

// defined in HandlingMgr.cpp: handling.cfg's vehicle names
extern char VehicleNames[VT_MAX][MAX_KEYWORD_LENGTH];

// cHandlingDataMgr::m_aResistanceTable's indices
enum
{
    RT_AIR,
    RT_WATER,
    RT_ROLLING,
    RT_MAX,
};

typedef enum
{
    WS_ROLLING,
    WS_SPINNING,
    WS_SKIDDING,
    WS_LOCKED,
} tWheelState;

enum VehHandlingFlags
{
    HF_1GEAR_BOOST = 1,
    HF_2GEAR_BOOST,
    HF_NPC_ANTI_ROLL = 4,
    HF_NPC_NEUTRAL_HANDLING = 8,
    HF_NO_HANDBRAKE = 16,
    HF_STEER_REARWHEELS = 32,
    HF_HANDBRAKE_REARWHEELSTEER = 64,
    HF_ALT_STEERING_OPTION = 128,
    HF_WHEEL_F_NARROW_X2 = 256,
    HF_WHEEL_F_NARROW = 512,
    HF_WHEEL_F_WIDE = 1024,
    HF_WHEEL_F_WIDE_X2 = 2048,
    HF_WHEEL_R_NARROW_X2 = 4096,
    HF_WHEEL_R_NARROW = 8192,
    HF_WHEEL_R_WIDE = 16384,
    HF_WHEEL_R_WIDE_X2 = 32768,
    HF_HYDRAULICS_GEOMETRY = 65536,
    HF_HYDRAULICS_INSTALLED = 131072,
    HF_HYDRAULICS_NOT_AVAILABLE = 262144,
    HF_NOS_INSTALLED = 524288,
    HF_OFFROAD_ABILITIES = 1048576,
    HF_OFFROAD_ABILITIES_X2 = 2097152,
    HF_HALOGEN_LIGHTS = 4194304,
    HF_PROCESS_REARWHEEL_1ST = 8388608,
    HF_USE_TOPSPEED_LIMIT = 16777216,
    HF_LOW_RIDER = 33554432,
    HF_STREET_RACER = 67108864,
    HF_SWINGING_CHASSIS = 268435456,
    HF_LAST_AVAILABLE_FLAG = INT32_MIN,
};

enum VehModelFlags
{
    MF_IS_VAN = 1,
    MF_IS_BUS,
    MF_IS_LOW = 4,
    MF_IS_BIG = 8,
    MF_REVERSE_BONNET = 16,
    MF_HANGING_BOOT = 32,
    MF_TAILGATE_BOOT = 64,
    MF_NOSWING_BOOT = 128,
    MF_NO_DOORS = 256,
    MF_TANDEM_SEATING = 512,
    MF_SIT_IN_BOAT = 1024,
    MF_CONVERTIBLE = 2048,
    MF_NO_EXHAUST = 4096,
    MF_DOUBLE_EXHAUST = 8192,
    MF_NO_1STPERSON_LOOKBEHIND = 16384,
    MF_FORCE_DOORS_CHECK = 32768,
    MF_AXLE_F_NOTILT = 65536,
    MF_AXLE_F_SOLID = 131072,
    MF_AXLE_F_MCPHERSON = 262144,
    MF_AXLE_F_REVERSETILT = 524288,
    MF_AXLE_R_NOTILT = 1048576,
    MF_AXLE_R_SOLID = 2097152,
    MF_AXLE_R_MCPHERSON = 4194304,
    MF_AXLE_R_REVERSETILT = 8388608,
    MF_IS_BIKE = 16777216,
    MF_IS_HELI = 33554432,
    MF_IS_PLANE = 67108864,
    MF_IS_BOAT = 134217728,
    MF_NO_PANEL_BOUNCING = 268435456,
    MF_DOUBLE_REAR_WHEELS = 536870912,
    MF_FORCE_GRND_CLEARANCE = 1073741824,
    MF_IS_HATCHBACK = INT32_MIN,
};

// 0xe0 bytes, the transmission at 0x2c, fCollisionDamageMultiplier at 0xc8
struct tHandlingData
{
    tVehicleType nVehicleID;
    float fMass;
    float fTurnMass;
    float fDragCoeff;
    CVector CentreOfMass;
    uint8 nPercentSubmerged;
    float fBuoyancyConstant;
    float fTractionMultiplier;
    cTransmission Transmission;
    float fBrakeDeceleration;
    float fBrakeBias;
    bool bABS;
    float fSteeringLock;
    float fTractionLoss;
    float fTractionBias;
    float fSuspensionForce;
    float fSuspensionDamping;
    float fSuspensionHighSpdComDamp;
    float fSuspensionUpperLimit;
    float fSuspensionLowerLimit;
    float fSuspensionBias;
    float fSuspensionAntiDive;
    float fCollisionDamageMultiplier;
    uint32 nMonetaryValue;
    // a bit is tested through a bool here (CCarEnterExit::ComputeTargetDoorToExit's shr); these go by VehModelFlags
    union
    {
        uint32 mFlags;
        struct
        {
            uint32 bIsVan : 1;
            uint32 bIsBus : 1;
            uint32 : 1;
            uint32 bIsBig : 1;
            uint32 : 1;
            uint32 : 1;
            uint32 : 1;
            uint32 bNoswingBoot : 1;
            uint32 bNoDoors : 1;
            uint32 bTandemSeating : 1;
        };
    };
    uint32 hFlags;
    float fSeatOffsetDist;
    uint8 HeadLightType;
    uint8 RearLightType;
    uint8 AnimGroup;
};

// 0x40 bytes
struct tBikeHandlingData
{
    tVehicleType nVehicleID;
    float fLeanFwdCOMMult;
    float fLeanFwdForceMult;
    float fLeanBakCOMMult;
    float fLeanBakForceMult;
    float fMaxBankAngle;
    float fFullAnimAngle;
    float fDesLeanReturnFrac;
    float fSpeedSteerFrac;
    float fSlippySpeedSteerMult;
    float fNoRiderCOMz;
    float fWheelieBalancePoint;
    float fStoppieBalancePoint;
    float fWheelieSteerMult;
    float fRearBalanceMult;
    float fFrontBalanceMult;
};

// 0x58 bytes
struct tFlyingHandlingData
{
    tVehicleType nVehicleID;
    float fThrust;
    float fThrustFallOff;
    float fYawMult;
    float fYawStabilise;
    float fSideSlipMult;
    float fRollMult;
    float fRollStabilise;
    float fPitchMult;
    float fPitchStabilise;
    float fFormLiftMult;
    float fAttackLiftMult;
    float fGearUpResMult;
    float fGearDownLiftMult;
    float fWindMult;
    float fMoveRes;
    CVector vecTurnRes;
    CVector vecSpeedRes;
};

// 0x3c bytes
struct tBoatHandlingData
{
    tVehicleType nVehicleID;
    float fThrustOffsetY;
    float fThrustOffsetZ;
    float fThrustAppOffsetZ;
    float fAquaplaneForce;
    float fAquaplaneLimit;
    float fAquaplaneOffsetY;
    float fWaveAudioMult;
    float Look_L_R_CamHeight;
    CVector vecMoveResistance;
    CVector vecTurnResistance;
};

#define FIRST_BIKE_HANDLING 162 // the bikes' handling ids follow the cars'
// cHandlingDataMgr's bike, flying and boat data: one entry for each handling id from VT_BIKE to VT_FREEWAY, from
// VT_SEAPLANE to VT_RCRAIDER and from VT_PREDATOR to VT_SEAPLANE (the seaplane is in both)
#define NUM_BIKE_HANDLING_DATA 13
#define NUM_FLYING_HANDLING_DATA 24
#define NUM_BOAT_HANDLING_DATA 12

// 0xc624 bytes: the handling data at 0x14, the bikes' at 0xb7d4, the planes' at 0xbb14 and the boats' at 0xc354
class cHandlingDataMgr
{
public:
    float m_fWheelFriction;
    float m_aResistanceTable[RT_MAX];
    tHandlingData m_aHandlingData[VT_MAX];
    tBikeHandlingData m_aBikeHandlingData[NUM_BIKE_HANDLING_DATA];
    tFlyingHandlingData m_aFlyingHandlingData[NUM_FLYING_HANDLING_DATA];
    tBoatHandlingData m_aBoatHandlingData[NUM_BOAT_HANDLING_DATA];

private:
    int FindExactWord(char* szLine, char* szArray, int nWidth, int nMaxCount);
    void LoadHandlingData();
    void ConvertDataToGameUnits(tHandlingData* pHand);

public:
    cHandlingDataMgr();
    void Initialise();
    tHandlingData* GetPointer(uint8 vehicle)
    {
        return &m_aHandlingData[vehicle];
    }
    tBikeHandlingData* GetBikePointer(uint8 bike)
    {
        return &m_aBikeHandlingData[bike - FIRST_BIKE_HANDLING];
    }
    void ConvertBikeDataToGameUnits(tBikeHandlingData* pBikeHand);
    tFlyingHandlingData* GetFlyingPointer(uint8 plane);
    tBoatHandlingData* GetBoatPointer(uint8 boat);
    bool IsFrontWheelDrive(uint8 vehicle)
    {
        return GetPointer(vehicle)->Transmission.m_nDriveType != 'R';
    }
    bool IsRearWheelDrive(uint8 vehicle)
    {
        return GetPointer(vehicle)->Transmission.m_nDriveType != 'F';
    }
    int32 GetHandlingId(const char* pName);
};

extern "C" cHandlingDataMgr mod_HandlingManager;
