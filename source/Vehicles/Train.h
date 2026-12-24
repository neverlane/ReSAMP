#pragma once

#include "../Core/_types.h"
#include "Door.h"
#include "Vehicle.h"

class CPed;
class CPtrList;
class CTrain;
class CTrainNode;
class CVector;

class CTrainNode
{
    int16 CoorX;
    int16 CoorY;
    int16 CoorZ;
    uint16 LengthFromStart;          // 0x6
    uint8 lighting;                  // 0x8
    bool bLightingHasBeenCalculated; // 0x9

public:
    CTrainNode()
    {
        bLightingHasBeenCalculated = false;
    }
    void SetCoorsX(float Coor)
    {
        CoorX = Coor * 8.0f;
    }
    void SetCoorsY(float Coor)
    {
        CoorY = Coor * 8.0f;
    }
    void SetCoorsZ(float Coor)
    {
        CoorZ = Coor * 8.0f;
    }
    float GetCoorsX()
    {
        return (CoorX / 8.0f);
    }
    float GetCoorsY()
    {
        return (CoorY / 8.0f);
    }
    float GetCoorsZ()
    {
        return (CoorZ / 8.0f);
    }
    CVector GetCoors()
    {
        return CVector(GetCoorsX(), GetCoorsY(), GetCoorsZ());
    }
    void SetLengthFromStart(float Length)
    {
        LengthFromStart = Length * 3.0f;
    }
    float GetLengthFromStart()
    {
        return (LengthFromStart / 3.0f);
    }
    uint8 GetLightingFromCollision();
};

// the track files InitTrains reads, one per track
enum
{
    TTYPE_MAIN,
    TTYPE_SF,
    TTYPE_DOCKS,
    TTYPE_PARRALLEL_STRETCH,
    TTYPE_NUMBEROFTHEM,
};

// the train configurations (TrainConfigs) and the carriages one can have, and the buffer a track file is read into
#define NUM_TRAIN_CONFIGS 16
#define MAX_TRAIN_CARRIAGES 16
#define TRAIN_TRACK_FILE_BUFFER_SIZE 46384

// 0x6ac bytes
class CTrain : public CVehicle
{
public:
    static CTrain* FindCarriage(CTrain* pEngine, uint8 CarriageNumber);
    static CTrain* FindCaboose(CTrain* pEngine);
    static void ReleaseOneMissionTrain(CTrain* pEngine);
    static void RemoveMissionTrains();
    static void RemoveAllTrains();
    static void SetTrainSpeed(CTrain* pTrain, float NewSpeed);
    static void SetTrainCruiseSpeed(CTrain* pTrain, float NewSpeed);
    // DoorState
    enum
    {
        DOORS_CLOSED,
        DOORS_OPENING,
        DOORS_OPEN,
        DOORS_CLOSING,
    };
    uint16 CurrentNode;     // 0x5a0
    float LinearSpeed;      // 0x5a4
    float CruiseSpeed;      // what it keeps to without a player, SET_TRAIN_CRUISE_SPEED
    float PositionOnTrack;  // 0x5a8
    float OffsetFromLeader; // 0x5ac
    float Gas;              // 0x5b0
    float Brake;            // 0x5b4
    struct CTrainFlags
    {
        uint8 bDoorsReady : 1;
        uint8 bEngine : 1;
        uint8 bCaboose : 1;
        uint8 bMissionTrain : 1;
        uint8 bDirection : 1;
        uint8 bDerailed : 1;
    };
    CTrainFlags m_nTrainFlags;    // 0x5b8
    uint8 TrainType;              // 0x5c0
    int16 DoorState;              // 0x5c4
    CTrain* pLinkedToForward;     // 0x5cc
    CTrain* pLinkedToBackward;    // 0x5d0
    CDoor Door[MAX_DOORS];        // 0x5d4
    rw::Frame* m_aTrainNodes[17]; // 0x664

    CTrain(int, uint8);
    // the virtuals are in the original's vtable order (MSVC puts each overload pair the other way round)
    virtual ~CTrain();
    virtual void SetModelIndex(uint32 index);
    virtual void ProcessControl();
    virtual void Teleport(CVector NewCoors, bool bClearOrientation);
    virtual void PreRender();
    virtual void Render();
    virtual void OpenDoor(CPed* pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample);
    virtual float GetDooorAngleOpenRatio(const eDoors DoorId) const;
    virtual float GetDooorAngleOpenRatio(uint32 iDoorIndex) const;
    virtual bool IsRoomForPedToLeaveCar(uint32 nDoor, CVector* pvecCarJackOffset);
    static void ReadAndInterpretTrackFile(const char* pFileName, CTrainNode** ppTrackNodes, int32* pNumTrackNodes, float* pTotalLengthOfTrack, int32 TrackType);
    static void InitTrains();
    static void Shutdown();
    static void CreateMissionTrain(CVector StartCoors, bool bDirection, uint32 TrainConfig, CTrain** ppEngine, CTrain** ppLastCarriage, int32 Node, int32 TrackType,
                                   bool bIsMissionTrain);
    static void ReleaseMissionTrains();
    static void RemoveOneMissionTrain(CTrain* pEngine);
    static int32 FindClosestTrackNode(CVector Coors, int32* pTrackType);
    static CTrain* FindNearestTrain(CVector Coors, bool bOnlyEngine);
    static void SetNewTrainPosition(CTrain* pEngine, CVector NewCoors);
    int32 FindNumCarriagesPulled();
    void FindPositionOnTrackFromCoors();
};

void MarkSurroundingEntitiesForCollisionWithTrain(CVector CenterPoint, float Size, CEntity* pException, bool bOnlyVehicles);
