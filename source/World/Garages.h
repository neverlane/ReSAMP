// kept: the pay 'n' spray, the mod shops, the bomb shops, the hideouts' and impounds' doors and the script garages;
// gone: mission garages and the stored cars (sa-mp's cars are server vehicles)
#pragma once

#include "../Audio/Entities/AEDoorAudioEntity.h"
#include "../Core/_types.h"

class CAutomobile;
class CEntity;
class CGarage;
class CObject;
class CPed;
class CVector;
class CVehicle;

// the garages' array size, a garage's name (7 characters and the terminator) and the message's text key
#define MAX_NUM_GARAGES 50
#define GARAGE_NAME_SIZE 8
#define GARAGE_NAME_MAX_LENGTH 7
#define GARAGE_MESSAGE_ID_SIZE 8

// AddOne's FlagsFromMax bits
#define GARAGE_FLAG_ROTATING_DOOR 1      // flags.bRotatyDoor
#define GARAGE_FLAG_INVERT_ROTATION 2    // flags.bInvertRotation
#define GARAGE_FLAG_LEAVE_CAMERA_ALONE 4 // flags.bLeaveCameraAlone

// the doors: Openness per time step, the openness a rotating door loses its collision above and the one the controls
// come back at, how a door moves with Openness (a rotating door rises by this share of its height, the others rise by
// their height over 1.1), the height's margin, and how far outside a garage a door may be to belong to it
#define GARAGE_DOOR_OPEN_SPEED 0.011f
#define GARAGE_DOOR_CLOSE_SPEED 0.013f
#define GARAGE_DOOR_SLOW_OPEN_SPEED 0.0011f // the 17th and 18th hideouts'
#define GARAGE_DOOR_SLOW_CLOSE_SPEED 0.0013f
#define GARAGE_ROTATING_DOOR_NO_COLLISION_OPENNESS 0.4f
#define GARAGE_CONTROLS_BACK_OPENNESS 0.5f
#define GARAGE_ROTATING_DOOR_RISE 0.48f
#define GARAGE_DOOR_RISE_DIVISOR 1.1f
#define GARAGE_SLIDING_DOOR_DISTANCE 14.0f // the 18th hideout's door slides this far sideways
#define GARAGE_DOOR_HEIGHT_MARGIN 0.1f
#define GARAGE_DOOR_SEARCH_MARGIN 7.0f

// CGarages::Update tidies one garage every 16 frames, closely when the camera is near it; the camera's margins; the
// height above which the player is in an interior; the messages' time and the wait before a closed garage reopens (ms)
#define GARAGE_TIDY_FRAME_MASK 0xf
#define GARAGE_TIDY_FRAME 12
#define GARAGE_TIDY_CLOSE_RANGE 40.0f
#define GARAGE_CAMERA_INSIDE_MARGIN 0.25f
#define GARAGE_CAMERA_ZONE_MARGIN 0.5f
#define GARAGE_MESSAGE_TIME 4000
#define GARAGE_REOPEN_DELAY 2000

// CGarage::Update's distances (from the garage's centre or, as squares, its rectangle), the frames it tests on and
// the margins
#define GARAGE_CLOSE_DISTANCE 30.0f // a garage closes once the player is further away
#define GARAGE_CLOSE_CHECK_FRAME_MASK 31
#define GARAGE_OPEN_FOR_CAR_DIST_SQR 64.0f
#define HIDEOUT_CLOSE_DISTANCE 15.0f
#define HIDEOUT_CLOSE_DISTANCE_ON_FOOT 4.0f // on foot or on a bmx
#define HIDEOUT_FAR_CLOSE_DISTANCE 70.0f
#define HIDEOUT_PLAYER_OUTSIDE_MARGIN 0.25f
#define HIDEOUT_OPEN_DISTANCE_ON_FOOT 3.5f
#define HIDEOUT_OPEN_DISTANCE 10.0f // in a vehicle but a bmx
#define HIDEOUT_MAX_CARS 4          // a hideout's door closes once this many cars are in it
#define HIDEOUT_ONE_MAX_CARS 2
#define IMPOUND_CEILING_MARGIN 2.0f
#define IMPOUND_CLOSE_DISTANCE 65.0f
#define IMPOUND_OPEN_DISTANCE 60.0f

// the respray's price (and its stat), the health below which a respray is charged for, the
// respray's smoke (FxPrtMult_c's alpha, size and life, the particles, their spread and
// rise)
#define RESPRAY_COST 100
#define RESPRAY_CHARGE_HEALTH 970.0f
#define RESPRAY_SMOKE_ALPHA 0.6f
#define RESPRAY_SMOKE_SIZE 0.7f
#define RESPRAY_SMOKE_LIFE 0.4f
#define RESPRAY_SMOKE_NUM_PARTICLES 10
#define RESPRAY_SMOKE_SPREAD 3.0f
#define RESPRAY_SMOKE_MAX_RISE 0.05f
#define BOMB_COST 500

// the car checks: a static car's speed, the push out of a closing garage and an upside-down car's up.z
#define GARAGE_STATIC_CAR_MAX_SPEED 0.01f
#define GARAGE_STATIC_CAR_MAX_SPEED_SQR 0.0001f
#define GARAGE_THROW_OUT_ACCEL 0.02f
#define GARAGE_TIDY_UPSIDE_DOWN_UP_Z 0.5f

#define GARAGE_MESSAGE_SCALE_X 0.5f
#define GARAGE_MESSAGE_SCALE_Y 1.4f
#define GARAGE_MESSAGE_SIDE_MARGIN 230.0f
#define GARAGE_MESSAGE_Y 155.0f
#define GARAGE_MESSAGE_REPEAT_AGE 500

struct CGarageFlags
{
    uint8 bClosingEmpty : 1;
    uint8 bDeActivated : 1;
    uint8 bResprayHappened : 1;
    uint8 bRotatyDoor : 1;
    uint8 bInvertRotation : 1;
    uint8 bLeaveCameraAlone : 1;
    uint8 bShouldDoorsHaveCollision : 1;
    uint8 bFreeResprays : 1;
};

class CGarage
{
public:
    enum
    {
        GARAGE_NONE,
        GARAGE_MISSION,
        GARAGE_BOMBSHOP1,
        GARAGE_BOMBSHOP2,
        GARAGE_BOMBSHOP3,
        GARAGE_RESPRAY,
        GARAGE_COLLECTORSITEMS,
        GARAGE_COLLECTSPECIFICCARS,
        GARAGE_COLLECTCARS_1,
        GARAGE_COLLECTCARS_2,
        GARAGE_COLLECTCARS_3,
        GARAGE_FORCARTOCOMEOUTOF,
        GARAGE_60SECONDS,
        GARAGE_CRUSHER,
        GARAGE_MISSION_KEEPCAR,
        GARAGE_FOR_SCRIPT_TO_OPEN,
        GARAGE_HIDEOUT_ONE,
        GARAGE_HIDEOUT_TWO,
        GARAGE_HIDEOUT_THREE,
        GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE,
        GARAGE_KEEPS_OPENING_FOR_SPECIFIC_CAR,
        GARAGE_MISSION_KEEPCAR_REMAINCLOSED,
        GARAGE_COLLECTCARS_4,
        GARAGE_FOR_SCRIPT_TO_OPEN_CLOSE_FOR_SPECIFIED_CAR,
        GARAGE_HIDEOUT_FOUR,
        GARAGE_HIDEOUT_FIVE,
        GARAGE_HIDEOUT_SIX,
        GARAGE_HIDEOUT_SEVEN,
        GARAGE_HIDEOUT_EIGHT,
        GARAGE_HIDEOUT_NINE,
        GARAGE_HIDEOUT_TEN,
        GARAGE_HIDEOUT_ELEVEN,
        GARAGE_HIDEOUT_TWELVE,
        GARAGE_POLICE_IMPOUND_LA,
        GARAGE_POLICE_IMPOUND_SF,
        GARAGE_POLICE_IMPOUND_LV,
        GARAGE_OPEN_FOR_LOW_RIDERS,
        GARAGE_OPEN_FOR_STREET_RACERS,
        GARAGE_OPEN_FOR_NORMAL_CARS,
        GARAGE_HIDEOUT_THIRTEEN,
        GARAGE_HIDEOUT_FOURTEEN,
        GARAGE_HIDEOUT_FIFTEEN,
        GARAGE_HIDEOUT_SIXTEEN,
        GARAGE_CLOSE_WHEN_EMPTY,
        GARAGE_HIDEOUT_SEVENTEEN,
        GARAGE_HIDEOUT_EIGHTEEN
    };

    enum
    {
        GSTATE_CLOSED,
        GSTATE_OPEN,
        GSTATE_CLOSING,
        GSTATE_OPENING,
        GSTATE_OPENEDWAITINGTOBEREACTIVATED,
        GSTATE_MISSIONCOMPLETED,
        GSTATE_CRUSHING
    };

    float BaseX, BaseY, BaseZ;
    float Delta1X, Delta1Y;
    float Delta2X, Delta2Y;
    float CeilingZ;

    float Delta1Length, Delta2Length;

    float MinX, MaxX, MinY, MaxY;

    float Openness;

    uint32 TimeOfNextEvent;

    CAutomobile* pCarToCollect;

    char Name[GARAGE_NAME_SIZE];

    uint8 Type;
    uint8 State;
    CGarageFlags Flags;

    uint8 OriginalType;

    CAEDoorAudioEntity m_DoorAudioEntity;

    void Update(int32 MyIndex);
    bool RightModTypeForThisGarage(CVehicle* pVeh);
    void InitDoorsAtStart();
    bool SlideDoorOpen();
    bool SlideDoorClosed();
    bool IsStaticPlayerCarEntirelyInside();
    bool IsEntityEntirelyInside3D(CEntity* pEntity, float Margin);
    bool IsEntityEntirelyOutside(CEntity* pEntity, float Margin);
    bool IsPlayerOutsideGarage(float Margin);
    bool IsEntityTouching3D(CEntity* pEntity);
    bool IsAnyOtherCarTouchingGarage(CVehicle* pException);
    bool IsAnyCarBlockingDoor();
    int32 CountCarsWithCenterPointWithinGarage(CEntity* pException);
    int32 FindMaxNumStoredCarsForGarage();
    void ThrowCarsNearDoorOutOfGarage(CVehicle* pException);
    static void BuildRotatedDoorMatrix(CEntity* pDoor, float RotationAmount);
    void OpenThisGarage();
    void CloseThisGarage();
    float CalcDistToGarageRectangleSquared(float X, float Y);
    void TidyUpGarage();
    void TidyUpGarageClose();
    void PlayerArrestedOrDied();
    bool IsPointInsideGarage(CVector Point);
    bool IsPointInsideGarage(CVector Point, float Margin);
    void FindDoorsWithGarage(CObject** ppDoor1, CObject** ppDoor2);

    void SetState(uint8 NewState)
    {
        State = NewState;
    }

    uint8 GetState()
    {
        return State;
    }
};

// what a save keeps of a CGarage
class CSaveGarage
{
public:
    uint8 Type;
    uint8 State;
    CGarageFlags Flags;
    float BaseX;
    float BaseY;
    float BaseZ;
    float Delta1X;
    float Delta1Y;
    float Delta2X;
    float Delta2Y;
    float CeilingZ;
    float Delta1Length;
    float Delta2Length;
    float MinX;
    float MaxX;
    float MinY;
    float MaxY;
    float Openness;
    uint32 TimeOfNextEvent;
    char Name[GARAGE_NAME_SIZE];
    uint8 OriginalType;
};

class CGarages
{
public:
    static CGarage aGarages[MAX_NUM_GARAGES];
    static uint32 NumGarages;
    static uint32 MessageStartTime;
    static uint32 MessageEndTime;
    static char MessageIDString[GARAGE_MESSAGE_ID_SIZE];
    static int32 MessageNumberInString;
    static int32 MessageNumberInString2;
    static bool PlayerInGarage;
    static bool RespraysAreFree;
    static bool NoResprays;
    static bool bCamShouldBeOutside;
    static uint32 LastTimeHelpMessage;
    static int32 LastGaragePlayerWasIn;

    static void Init();
    static void Shutdown();
    static void Init_AfterRestart();
    static void Update();
    static int16 AddOne(float BaseX, float BaseY, float BaseZ, float Point1X, float Point1Y, float Point2X, float Point2Y, float CeilingZ, uint8 Type,
                        uint32 ModelIndexToBeCollected, char* pName, uint32 FlagsFromMax);
    static int16 FindGarageIndex(char* pName);
    static void ChangeGarageType(int16 NumGarage, uint8 NewType, uint32 ModelIndexToBeCollected);
    static void PrintMessages();
    static void ActivateGarage(int16 NumGarage);
    static void TriggerMessage(const char* pMessageID, int16 NumberInString, uint16 Duration, int16 NumberInString2);
    static void DeActivateGarage(int16 NumGarage);
    static bool IsGarageOpen(int16 NumGarage);
    static bool IsGarageClosed(int16 NumGarage);
    static bool IsPointInAGarageCameraZone(CVector Coors);
    static bool CameraShouldBeOutside();
    static void GivePlayerDetonator();
    static float FindDoorHeightForMI(uint32 MI);
    static void PlayerArrestedOrDied();
    static bool IsModelIndexADoor(int32 MI);
    static void CloseHideOutGaragesBeforeSave();
    static bool IsPointWithinAnyGarage(CVector& Point);
    static int32 FindGarageForObject(CObject* pObject);
    static void AllRespraysCloseOrOpen(bool bOpen);
};
