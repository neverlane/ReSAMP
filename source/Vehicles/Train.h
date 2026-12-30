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
    uint16 LengthFromStart;
    uint8 lighting;
    bool bLightingHasBeenCalculated;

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

enum
{
    TTYPE_MAIN,
    TTYPE_SF,
    TTYPE_DOCKS,
    TTYPE_PARRALLEL_STRETCH,
    TTYPE_NUMBEROFTHEM,
};

#define NUM_TRAIN_CONFIGS 16
#define MAX_TRAIN_CARRIAGES 16
#define TRAIN_TRACK_FILE_BUFFER_SIZE 46384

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
    enum
    {
        DOORS_CLOSED,
        DOORS_OPENING,
        DOORS_OPEN,
        DOORS_CLOSING,
    };
    uint16 CurrentNode;
    float LinearSpeed;
    float CruiseSpeed;            // what it keeps to without a player, SET_TRAIN_CRUISE_SPEED
    float PositionOnTrack;
    float OffsetFromLeader;
    float Gas;
    float Brake;
    struct CTrainFlags
    {
        uint8 bDoorsReady : 1;
        uint8 bEngine : 1;
        uint8 bCaboose : 1;
        uint8 bMissionTrain : 1;
        uint8 bDirection : 1;
        uint8 bDerailed : 1;
    };
    CTrainFlags m_nTrainFlags;
    uint8 TrainType;
    int16 DoorState;
    CTrain* pLinkedToForward;
    CTrain* pLinkedToBackward;
    CDoor Door[MAX_DOORS];
    rw::Frame* m_aTrainNodes[17];

    CTrain(int, uint8);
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
