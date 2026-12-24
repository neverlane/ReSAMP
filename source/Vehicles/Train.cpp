#include "Train.h"

#include "../Audio/GameAudioEvents.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColTriangle.h"
#include "../Core/FileMgr.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Matrix.h"
#include "../Core/Templates/PtrList.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/HierarchyIds.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Events/EventGroup.h"
#include "../Peds/Events/Events.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Peds/Tasks/TaskCar.h"
#include "../Peds/Tasks/TaskCarUtils.h"
#include "../Peds/Tasks/TaskTypes.h"
#include "../Renderer/Pipes/CustomBuildingDNPipeline.h"
#include "../World/Camera/Camera.h"
#include "../World/Pools.h"
#include "../World/Streaming/Streaming.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"
#include "../World/ZoneCull.h"
#include "../World/Zones.h"
#include "Floater.h"
#include "HandlingMgr.h"
#include "Heli.h"
#include "Planes.h"

#include <new>
#include <stdio.h>
#include <string.h>

// gbModelViewer
#include "../FrontEnd/Frontend.h"
#include "../ModLoader/DataMerge.h"

CTrainNode* pTrackNodes[TTYPE_NUMBEROFTHEM];
int32 NumTrackNodes[TTYPE_NUMBEROFTHEM];

static float TotalLengthOfTrack[TTYPE_NUMBEROFTHEM];

void TrainHitStuff(CPtrList& list, CEntity* pException);

// Each configuration's model indices, engine first, zero-terminated: the random trains on the main track take
// configurations 0-7 in turn, San Fierro's tram tracks 8 or 9 (the tram); MODEL_STREAK is the passenger engine (with
// MODEL_STREAKC's carriages), MODEL_FREIGHT the freight one (MODEL_FREIFLAT's).
static int32 TrainConfigs[NUM_TRAIN_CONFIGS][MAX_TRAIN_CARRIAGES] = {
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_TRAM, MODEL_TRAM},
    {MODEL_TRAM},
    {MODEL_FREIGHT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIGHT},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_TRAM},
    {MODEL_STREAK},
};

CTrain::CTrain(int nModelIndex, uint8 CreatedBy) : CVehicle(CreatedBy)
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(nModelIndex);

    m_vehicleType = VEHICLE_TYPE_TRAIN;
    m_baseVehicleType = VEHICLE_TYPE_TRAIN;

    int32 nHandlingIndex = pModelInfo->GetHandlingId();

    pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    hFlagsLocal = pHandling->hFlags;

    SetModelIndex(nModelIndex);

    if (GetModelIndex() == MODEL_STREAKC)
    {
        Door[FRONT_LEFT_DOOR].Init(1.25f, 0.25f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[FRONT_RIGHT_DOOR].Init(1.25f, 0.25f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }
    else
    {
        Door[FRONT_LEFT_DOOR].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[FRONT_RIGHT_DOOR].Init(PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }

    m_nTrainFlags.bDoorsReady = true;
    m_nTrainFlags.bMissionTrain = false;
    m_nTrainFlags.bDerailed = false;

    m_nMaxPassengers = 5;
    DoorState = DOORS_CLOSED;
    TrainType = TTYPE_MAIN;
    PositionOnTrack = 0.0f;
    LinearSpeed = 0.0f;
    SetUsesCollision(true);
    m_nPhysicalFlags.bDontProcessCollisionOurSelves = true;

    pModelInfo->ChooseVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4, 1);

    m_fMass = pHandling->fMass;
    m_fTurnMass = pHandling->fTurnMass;
    m_vecCOM = pHandling->CentreOfMass;
    m_fElasticity = 0.05f;
    m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

    if (pHandling->fDragCoeff > 0.01f)
        m_fAirResistance = pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f;
    else
        m_fAirResistance = pHandling->fDragCoeff;

    m_nPhysicalFlags.bInfiniteMass = true;
    m_nPhysicalFlags.bInfiniteMassFixed = false;

    m_nFlags.bTunnelTransition = true;

    pLinkedToForward = NULL;
    pLinkedToBackward = NULL;

    SetStatus(STATUS_TRAIN_MOVING);
    CruiseSpeed = 0.0f;

    m_VehicleAudioEntity.Initialise(this);
}

CTrain::~CTrain()
{
    m_VehicleAudioEntity.Terminate();
}

void CTrain::SetModelIndex(uint32 index)
{
    CVehicle::SetModelIndex(index);

    for (int32 i = 0; i < MAX_TRAIN_NODES; i++)
        m_aTrainNodes[i] = NULL;
    CClumpModelInfo::FillFrameArray((rw::Clump*)m_pRwObject, m_aTrainNodes);
}

void CTrain::PreRender()
{
    CVehicle::PreRender();

    if (m_nTrainFlags.bEngine)
    {
        if (GetModelIndex() == MODEL_TRAM)
            DoVehicleLights(GetMatrix(), 5);
        else
            DoVehicleLights(GetMatrix(), 37);
    }
    else if (m_nTrainFlags.bCaboose)
        DoVehicleLights(GetMatrix(), 21);
}

void CTrain::Render()
{
    CVehicle::Render();
}

void CTrain::ReadAndInterpretTrackFile(const char* pFileName, CTrainNode** ppTrackNodes, int32* pNumTrackNodes, float* pTotalLengthOfTrack, int32 TrackType)
{
    int32 nFileSize;
    int32 Node;
    float RunningLength, Length;
    int32 C;
    int32 fpos, pos;
    CVector TempVec, VectorToNext, VectorPerp, FirstVector;
    CColPoint TestColPoint;
    bool bFreshFile, bProcessed;
    uint8* pFileBuffer;

    bFreshFile = false;
    bProcessed = false;
    if (*ppTrackNodes == NULL)
    {
        bFreshFile = true;
        // Give LoadFile room for its terminating NUL. The original parser assumed every
        // line ended in '\n'; the intentionally empty optional track files contain just "0".
        pFileBuffer = new uint8[TRAIN_TRACK_FILE_BUFFER_SIZE + 1];
        nFileSize = CFileMgr::LoadFile(CModData::GetPath(pFileName), pFileBuffer, TRAIN_TRACK_FILE_BUFFER_SIZE, "rb");
        *pNumTrackNodes = 0;
        *pTotalLengthOfTrack = 0.0f;

        // Read a bounded line, accepting EOF as the end of the final unterminated line.
        char line[352];
        auto ReadLine = [&]() -> bool {
            pos = 0;
            while (fpos < nFileSize && pFileBuffer[fpos] != '\n')
            {
                if (pos >= (int32)sizeof(line) - 1)
                    return false;
                line[pos++] = pFileBuffer[fpos++];
            }
            if (fpos < nFileSize && pFileBuffer[fpos] == '\n')
                fpos++;
            if (pos > 0 && line[pos - 1] == '\r')
                pos--;
            line[pos] = 0;
            return true;
        };

        fpos = 0;
        if (nFileSize <= 0 || !ReadLine())
        {
            delete[] pFileBuffer;
            return;
        }

        if (!strcmp("processed", line))
        {
            if (!ReadLine())
            {
                delete[] pFileBuffer;
                return;
            }
        }

        char* pEnd = NULL;
        long numNodes = strtol(line, &pEnd, 10);
        if (pEnd == line || numNodes < 0 || numNodes > nFileSize)
        {
            delete[] pFileBuffer;
            return;
        }
        *pNumTrackNodes = (int32)numNodes;

        // A zero-node track is valid and is represented by a null node array.
        if (*pNumTrackNodes == 0)
        {
            delete[] pFileBuffer;
            return;
        }

        *ppTrackNodes = new CTrainNode[*pNumTrackNodes];
        for (Node = 0; Node < *pNumTrackNodes; Node++)
        {
            if (!ReadLine())
            {
                delete[] *ppTrackNodes;
                *ppTrackNodes = NULL;
                *pNumTrackNodes = 0;
                delete[] pFileBuffer;
                return;
            }

            float X, Y, Z;
            int32 Station;
            if (sscanf(line, "%f %f %f %d", &X, &Y, &Z, &Station) != 4)
            {
                delete[] *ppTrackNodes;
                *ppTrackNodes = NULL;
                *pNumTrackNodes = 0;
                delete[] pFileBuffer;
                return;
            }
            (*ppTrackNodes)[Node].SetCoorsX(X);
            (*ppTrackNodes)[Node].SetCoorsY(Y);
            (*ppTrackNodes)[Node].SetCoorsZ(Z);
        }
        delete[] pFileBuffer;
    }

    // Missing/empty optional track files have no array to compute a cyclic length from.
    if (*pNumTrackNodes <= 0 || *ppTrackNodes == NULL)
        return;

    RunningLength = 0.0f;
    for (C = 0; C < *pNumTrackNodes; C++)
    {
        (*ppTrackNodes)[C].SetLengthFromStart(RunningLength);
        Length = CMaths::Sqrt(((*ppTrackNodes)[C].GetCoorsX() - (*ppTrackNodes)[(C + 1) % *pNumTrackNodes].GetCoorsX()) *
                                  ((*ppTrackNodes)[C].GetCoorsX() - (*ppTrackNodes)[(C + 1) % *pNumTrackNodes].GetCoorsX()) +
                              ((*ppTrackNodes)[C].GetCoorsY() - (*ppTrackNodes)[(C + 1) % *pNumTrackNodes].GetCoorsY()) *
                                  ((*ppTrackNodes)[C].GetCoorsY() - (*ppTrackNodes)[(C + 1) % *pNumTrackNodes].GetCoorsY()));
        RunningLength += Length;
    }
    *pTotalLengthOfTrack = RunningLength;
}

void CTrain::Shutdown()
{
    for (int32 C = 0; C < TTYPE_NUMBEROFTHEM; C++)
    {
        if (pTrackNodes[C])
            delete[] pTrackNodes[C];
        pTrackNodes[C] = NULL;
    }
}

float CTrain::GetDooorAngleOpenRatio(uint32 iDoorIndex) const
{
    float f = 0.0f;

    switch (iDoorIndex)
    {
        case CAR_DOOR_LF:
            f = GetDooorAngleOpenRatio(FRONT_LEFT_DOOR);
            break;
        case CAR_DOOR_RF:
            f = GetDooorAngleOpenRatio(FRONT_RIGHT_DOOR);
            break;
        case CAR_DOOR_LR:
            f = GetDooorAngleOpenRatio(REAR_LEFT_DOOR);
            break;
        case CAR_DOOR_RR:
            f = GetDooorAngleOpenRatio(REAR_RIGHT_DOOR);
            break;
        case 18:
            f = 0.0f;
            break;
    }
    return f;
}

float CTrain::GetDooorAngleOpenRatio(const eDoors DoorId) const
{
    return Door[DoorId].GetAngleOpenRatio();
}

void CTrain::OpenDoor(CPed* pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample)
{
    if (DoorID != FRONT_LEFT_DOOR && DoorID != FRONT_RIGHT_DOOR)
        return;

    if (DoorID == FRONT_LEFT_DOOR)
        index = TRAIN_DOORLHS;
    else
        index = TRAIN_DOORRHS;

    if (m_aTrainNodes[index] == NULL)
        return;

    CMatrix matrix((&m_aTrainNodes[index]->matrix), false);
    CVector posn = matrix.GetTranslate();
    float orien[3] = {0.0f, 0.0f, 0.0f};
    bool bClosedAtStart = false;

    if (Door[DoorID].IsClosed())
    {
        FORLIST(lnk, m_aTrainNodes[index]->objectList)
        if (!CVehicleModelInfo::ClearAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_DONTCULL))
            break;
        bClosedAtStart = true;
    }

    Door[DoorID].Open(timeRatio);

    if (bClosedAtStart)
    {
        if (Door[DoorID].RetDoorAngle() != Door[DoorID].RetAngleWhenClosed())
        {
            FORLIST(lnk, m_aTrainNodes[index]->objectList)
            if (!CVehicleModelInfo::SetAtomicFlagCB((rw::Object*)rw::ObjectWithFrame::fromFrame(lnk), (void*)VEHICLE_ATOMIC_DONTCULL))
                break;
        }
    }

    if (GetModelIndex() != MODEL_STREAKC)
    {
        orien[Door[DoorID].m_nAxis] = Door[DoorID].RetDoorAngle();
        matrix.SetRotate(orien[0], orien[1], orien[2]);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }
    else
    {
        posn.y = Door[DoorID].RetAngleWhenClosed() + timeRatio * (Door[DoorID].RetAngleWhenOpen() - Door[DoorID].RetAngleWhenClosed());
        matrix.SetTranslate(posn);
        matrix.UpdateRW();
    }
}

void MarkSurroundingEntitiesForCollisionWithTrain(CVector CenterPoint, float Size, CEntity* pException, bool bOnlyVehicles)
{
    float MinX, MaxX, MinY, MaxY;
    int32 nTop, nRight, nBottom, nLeft;
    int32 LoopY, LoopX;

    MinX = CenterPoint.x - Size;
    MaxX = CenterPoint.x + Size;
    MinY = CenterPoint.y - Size;
    MaxY = CenterPoint.y + Size;

    nLeft = MAX((int32)CMaths::Floor(MinX / 50.0f + 60.0f), 0);
    nBottom = MAX((int32)CMaths::Floor(MinY / 50.0f + 60.0f), 0);
    nRight = MIN((int32)CMaths::Floor(MaxX / 50.0f + 60.0f), NUM_SECTORS_X - 1);
    nTop = MIN((int32)CMaths::Floor(MaxY / 50.0f + 60.0f), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CRepeatSector& sector = CWorld::GetRepeatSector(LoopX, LoopY);
            TrainHitStuff(sector.GetOverlapVehiclePtrList(), pException);
            if (!bOnlyVehicles)
            {
                TrainHitStuff(sector.GetOverlapPedPtrList(), pException);
                TrainHitStuff(sector.GetOverlapObjectPtrList(), pException);
            }
        }
    }
}

int32 CTrain::FindNumCarriagesPulled()
{
    int32 Number = 0;
    CTrain* pTrain = this;

    while (pTrain->pLinkedToBackward)
    {
        Number++;
        pTrain = pTrain->pLinkedToBackward;
    }
    return Number;
}

void TrainHitStuff(CPtrList& list, CEntity* pException)
{
    CPhysical* pPhysical;
    CPtrNode* pNode = list.GetHeadPtr();

    while (pNode)
    {
        pPhysical = (CPhysical*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();
        if (pPhysical != pException)
        {
            pPhysical->m_nPhysicalFlags.bTrainForceCol = true;
            if (pPhysical->GetIsTypeObject() && pPhysical->GetIsStatic() &&
                (pPhysical->GetModelIndex() == MODEL_KMB_CONTAINER_RED || pPhysical->GetModelIndex() == MODEL_KMB_CONTAINER_YEL ||
                 pPhysical->GetModelIndex() == MODEL_KMB_CONTAINER_BLUE))
            {
                pPhysical->SetIsStatic(false);
                pPhysical->AddToMovingList();
                pPhysical->m_nNoOfStaticFrames = 0;
            }
        }
    }
}

void CTrain::RemoveOneMissionTrain(CTrain* pEngine)
{
    CTrain *pThisCar, *pNextCar;

    if (pEngine == NULL)
        return;

    pThisCar = pEngine;
    while (pThisCar)
    {
        pNextCar = pThisCar->pLinkedToBackward;
        CWorld::Remove(pThisCar);
        delete pThisCar;
        pThisCar = pNextCar;
    }
}

bool CTrain::IsRoomForPedToLeaveCar(uint32 nDoor, CVector* pvecCarJackOffset)
{
    return true;
}

int32 CTrain::FindClosestTrackNode(CVector Coors, int32* pTrackType)
{
    int32 TestNode, ClosestNode = 0;
    float ClosestDist = 99999.9f, Dist;

    for (int32 TrackType = 0; TrackType < TTYPE_NUMBEROFTHEM; TrackType++)
    {
        for (TestNode = 0; TestNode < NumTrackNodes[TrackType]; TestNode++)
        {
            Dist = (Coors - CVector(pTrackNodes[TrackType][TestNode].GetCoorsX(), pTrackNodes[TrackType][TestNode].GetCoorsY(), pTrackNodes[TrackType][TestNode].GetCoorsZ()))
                       .Magnitude();
            if (Dist < ClosestDist)
            {
                ClosestNode = TestNode;
                *pTrackType = TrackType;
                ClosestDist = Dist;
            }
        }
    }
    return ClosestNode;
}

void CTrain::FindPositionOnTrackFromCoors()
{
    int32 TrackNode, OtherTrackNode;
    CVector Coors1, Coors2, TrainCoors, PointOnLine;
    float Length, DistAlongSegment;

    for (TrackNode = 0; TrackNode < NumTrackNodes[TrainType]; TrackNode++)
    {
        OtherTrackNode = (TrackNode + 1) % NumTrackNodes[TrainType];
        Coors1.x = pTrackNodes[TrainType][TrackNode].GetCoorsX();
        Coors1.y = pTrackNodes[TrainType][TrackNode].GetCoorsY();
        Coors1.z = 0.0f;
        Coors2.x = pTrackNodes[TrainType][OtherTrackNode].GetCoorsX();
        Coors2.y = pTrackNodes[TrainType][OtherTrackNode].GetCoorsY();
        Coors2.z = 0.0f;
        TrainCoors = GetPosition();
        TrainCoors.z = 0.0f;

        Length = (Coors1 - Coors2).Magnitude();
        DistAlongSegment = DotProduct(TrainCoors - Coors1, Coors2 - Coors1);
        DistAlongSegment /= Length * Length;
        if (DistAlongSegment > 0.001f && DistAlongSegment < 1.001f)
        {
            PointOnLine = Coors1 + (Coors2 - Coors1) * DistAlongSegment;
            if ((PointOnLine - TrainCoors).Magnitude() < 3.0f)
            {
                PositionOnTrack = pTrackNodes[TrainType][TrackNode].GetLengthFromStart() +
                                  (pTrackNodes[TrainType][OtherTrackNode].GetLengthFromStart() - pTrackNodes[TrainType][TrackNode].GetLengthFromStart()) * DistAlongSegment;
                float WagonLength = CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMax.y - CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.y;
                PositionOnTrack += WagonLength * -0.5f;
                if (PositionOnTrack < 0.0f)
                    PositionOnTrack += TotalLengthOfTrack[TrainType];

                LinearSpeed = m_vecMoveSpeed.Magnitude();
                bool bDir = (DotProduct(m_vecMoveSpeed, Coors2 - Coors1) > 0.0f);
                if (!(m_nTrainFlags.bDirection ^ bDir))
                    LinearSpeed = -LinearSpeed;
                return;
            }

            float light1 = CColTriangle::CalculateLighting(pTrackNodes[TrainType][TrackNode].GetLightingFromCollision(), 0.5f);
            float light2 = CColTriangle::CalculateLighting(pTrackNodes[TrainType][OtherTrackNode].GetLightingFromCollision(), 0.5f);
            m_lightingFromCollision = light1 + (light2 - light1) * DistAlongSegment;
        }
    }
}

CTrain* CTrain::FindNearestTrain(CVector Coors, bool bOnlyEngine)
{
    CVehiclePool& VehiclePool = CPools::GetVehiclePool();
    CVehicle *pResult = NULL, *pVeh;
    float NearestDist = 10000000.0f;
    int32 i = VehiclePool.GetSize();

    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            float Dist = (pVeh->GetPosition() - Coors).Magnitude2D();
            if (Dist < NearestDist && (!bOnlyEngine || ((CTrain*)pVeh)->m_nTrainFlags.bEngine))
            {
                NearestDist = Dist;
                pResult = pVeh;
            }
        }
    }
    return (CTrain*)pResult;
}

void CTrain::SetNewTrainPosition(CTrain* pEngine, CVector NewCoors)
{
    pEngine->SetPosition(NewCoors);
    pEngine->FindPositionOnTrackFromCoors();
}

void CTrain::Teleport(CVector NewCoors, bool bClearOrientation)
{
    CWorld::Remove(this);

    SetPosition(NewCoors);
    if (bClearOrientation)
        SetOrientation(0.0f, 0.0f, 0.0f);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    CWorld::Add(this);
}

uint8 CTrainNode::GetLightingFromCollision()
{
    if (bLightingHasBeenCalculated)
        return lighting;

    CVector TestCoors;
    CColPoint TestColPoint;
    CEntity* TestEntity;
    bool ReturnValue = false;

    TestCoors.x = CoorX / 8.0f;
    TestCoors.y = CoorY / 8.0f;
    TestCoors.z = (CoorZ / 8.0f) + 1.0f;
    ReturnValue = CWorld::ProcessVerticalLine(TestCoors, -1000.0f, TestColPoint, TestEntity, true, false, false, false, false, false, NULL);
    if (ReturnValue)
    {
        lighting = TestColPoint.GetLightingB();
        bLightingHasBeenCalculated = true;
        return lighting;
    }
    return 72;
}

void CTrain::InitTrains()
{
    if (pTrackNodes[TTYPE_MAIN] == NULL)
        ReadAndInterpretTrackFile("data\\paths\\tracks.dat", &pTrackNodes[TTYPE_MAIN], &NumTrackNodes[TTYPE_MAIN], &TotalLengthOfTrack[TTYPE_MAIN], TTYPE_MAIN);
    if (pTrackNodes[TTYPE_SF] == NULL)
        ReadAndInterpretTrackFile("data\\paths\\tracks3.dat", &pTrackNodes[TTYPE_SF], &NumTrackNodes[TTYPE_SF], &TotalLengthOfTrack[TTYPE_SF], TTYPE_SF);
    if (pTrackNodes[TTYPE_DOCKS] == NULL)
        ReadAndInterpretTrackFile("data\\paths\\tracks2.dat", &pTrackNodes[TTYPE_DOCKS], &NumTrackNodes[TTYPE_DOCKS], &TotalLengthOfTrack[TTYPE_DOCKS], TTYPE_DOCKS);
    if (pTrackNodes[TTYPE_PARRALLEL_STRETCH] == NULL)
        ReadAndInterpretTrackFile("data\\paths\\tracks4.dat", &pTrackNodes[TTYPE_PARRALLEL_STRETCH], &NumTrackNodes[TTYPE_PARRALLEL_STRETCH],
                                  &TotalLengthOfTrack[TTYPE_PARRALLEL_STRETCH], TTYPE_PARRALLEL_STRETCH);
}

void CTrain::CreateMissionTrain(CVector StartCoors, bool bDirection, uint32 TrainConfig, CTrain** ppEngine, CTrain** ppLastCarriage, int32 Node, int32 TrackType,
                                bool bIsMissionTrain)
{
    int32 CarriageIndex = 0, *pTrainConfig;
    CTrain* pTrainsToBeAdded[MAX_TRAIN_CARRIAGES];
    uint32 NumTrainsToBeAdded = 0;

    if (Node < 0)
        Node = FindClosestTrackNode(StartCoors, &TrackType);
    float TrackDist = pTrackNodes[TrackType][Node].GetLengthFromStart();

    CTrain *pNewTrain, *pPreviousTrain = NULL;
    pTrainConfig = TrainConfigs[TrainConfig];
    while (pTrainConfig[CarriageIndex])
    {
        pNewTrain = new CTrain(pTrainConfig[CarriageIndex], PERMANENT_VEHICLE);
        pNewTrain->GetMatrix().SetTranslate(0.0f, 0.0f, 0.0f);

        pNewTrain->SetStatus(STATUS_ABANDONED);
        pNewTrain->m_nVehicleFlags.bIsLocked = true;
        pNewTrain->CurrentNode = Node;
        pNewTrain->PositionOnTrack = TrackDist;
        pNewTrain->m_nTrainFlags.bMissionTrain = bIsMissionTrain;
        pNewTrain->m_nTrainFlags.bDirection = bDirection;
        pNewTrain->TrainType = TrackType;

        if (bIsMissionTrain && !pPreviousTrain)
        {
            pNewTrain->SetPosition(StartCoors);
            pNewTrain->FindPositionOnTrackFromCoors();
        }

        if (!pPreviousTrain)
            pNewTrain->OffsetFromLeader = 0.0f;
        else
        {
            if (bDirection)
            {
                float Offset = CModelInfo::GetColModel(pNewTrain->GetModelIndex()).GetBoundBoxMax().y - CModelInfo::GetColModel(pNewTrain->GetModelIndex()).GetBoundBoxMin().y;
                pNewTrain->OffsetFromLeader = -Offset;
                TrackDist -= Offset;
            }
            else
            {
                float Offset =
                    CModelInfo::GetColModel(pPreviousTrain->GetModelIndex()).GetBoundBoxMax().y - CModelInfo::GetColModel(pPreviousTrain->GetModelIndex()).GetBoundBoxMin().y;
                pNewTrain->OffsetFromLeader = Offset;
                TrackDist += Offset;
            }
        }

        pTrainsToBeAdded[NumTrainsToBeAdded++] = pNewTrain;

        if (pPreviousTrain == NULL)
        {
            pNewTrain->m_nTrainFlags.bEngine = true;
            if (ppEngine)
                *ppEngine = pNewTrain;
        }
        else
        {
            pNewTrain->m_nTrainFlags.bEngine = false;
            pNewTrain->m_nVehicleFlags.bHasBeenOwnedByPlayer = true;
            pPreviousTrain->m_nTrainFlags.bCaboose = false;
        }
        pNewTrain->m_nTrainFlags.bCaboose = true;
        if (ppLastCarriage)
            *ppLastCarriage = pNewTrain;

        pNewTrain->pLinkedToForward = pPreviousTrain;
        if (pPreviousTrain)
            pPreviousTrain->RegisterReference((CEntity**)&pNewTrain->pLinkedToForward);
        pNewTrain->pLinkedToBackward = NULL;

        if (pPreviousTrain)
        {
            pPreviousTrain->pLinkedToBackward = pNewTrain;
            REGISTER_REFERENCE(pNewTrain, (CEntity**)&pPreviousTrain->pLinkedToBackward);
        }

        pNewTrain->ProcessControl();
        pPreviousTrain = pNewTrain;
        CarriageIndex++;
    }

    for (int32 C = NumTrainsToBeAdded - 1; C >= 0; C--)
    {
        CWorld::Remove(pTrainsToBeAdded[C]);
        CWorld::Add(pTrainsToBeAdded[C]);
    }
}

void CTrain::ProcessControl()
{
    float CurrentDist, NextDist, SegmentLength;
    uint16 NextNode, TempCurrentNode;
    float Inter, PositionOnTrackFront, RearZ, RearY, RearX, FrontX, FrontY, FrontZ;
    CVector TempUp, TempFront, TempRight, OldPosition;
    float fOldHeading;
    float TotalLengthOfTrack_T;
    CTrainNode* pTrackNodes_T;
    int16 NumTrackNodes_T;

    m_VehicleAudioEntity.Service();

    if (gbModelViewer)
        return;

    OldPosition = GetPosition();
    fOldHeading = GetHeading();
    TotalLengthOfTrack_T = TotalLengthOfTrack[TrainType];
    pTrackNodes_T = pTrackNodes[TrainType];
    NumTrackNodes_T = NumTrackNodes[TrainType];

    if (!m_nTrainFlags.bDerailed)
    {
        if (m_nTrainFlags.bEngine)
        {
            CPad* pPad = CPad::GetPad(0);
            if (pDriver && pDriver->IsPlayer())
                pPad = ((CPlayerPed*)pDriver)->GetPadFromPlayer();

            int32 NumWagons = FindNumCarriagesPulled();

            if (!m_nTrainFlags.bDirection)
                LinearSpeed = -LinearSpeed;

            if (GetStatus() == STATUS_PLAYER)
            {
                // it stops once the player gets off
                CruiseSpeed = 0.0f;
                if (ABS(LinearSpeed) < 0.001f)
                {
                    Brake = 0.0f;
                    Gas = pPad->GetAccelerate() - pPad->GetBrake();
                }
                else if (LinearSpeed > 0.0f)
                {
                    Brake = pPad->GetBrake();
                    Gas = pPad->GetAccelerate();
                }
                else
                {
                    Gas = -pPad->GetBrake();
                    Brake = pPad->GetAccelerate();
                }
            }
            else
            {
                float DesiredSpeed = CruiseSpeed;
                // no station stops, the timer that held unmanned engines for the first 22 s of game
                // time is gone with them
                float SpeedDiff = (DesiredSpeed / 50.0f) - LinearSpeed;
                if (SpeedDiff > 0.0f)
                {
                    Gas = MIN(SpeedDiff * 30.0f, 1.0f);
                    Gas *= 255.0f;
                    Brake = 0.0f;
                }
                else
                {
                    Gas = 0.0f;
                    Brake = MIN(SpeedDiff * -30.0f, 1.0f);
                    Brake *= 255.0f;
                }
            }

            // Gas and Brake run 0-255, scaled by 1/256
            LinearSpeed += ((Gas * 0.00390625f) * CTimer::GetTimeStep()) * 0.002f / (NumWagons + 3);
            if (Brake != 0.0f)
            {
                float AbsSpeed = ABS(LinearSpeed);
                float BrakingThisFrame = ((Brake * 0.00390625f) * CTimer::GetTimeStep()) * 0.006f / (NumWagons + 3);
                if (AbsSpeed < BrakingThisFrame)
                    LinearSpeed = 0.0f;
                else if (LinearSpeed < 0.0f)
                    LinearSpeed += BrakingThisFrame;
                else
                    LinearSpeed -= BrakingThisFrame;
            }
            LinearSpeed *= CMaths::Pow(0.99975f, CTimer::GetTimeStep());

            if (!m_nTrainFlags.bDirection)
                LinearSpeed = -LinearSpeed;

            PositionOnTrack += LinearSpeed * CTimer::GetTimeStep();

            if (GetStatus() == STATUS_PLAYER)
            {
                static const float DerailSpeed = 1.0f;
                if (ABS(LinearSpeed) > DerailSpeed * 0.95f)
                {
                    CPad::GetPad(0)->StartShake(300, 70, 0);
                    TheCamera.CamShake(0.1f, GetPosition().x, GetPosition().y, GetPosition().z);
                }
                // sa-mp: no derailing, the speed is clamped to the derail speed's sign
                if (ABS(LinearSpeed) > DerailSpeed)
                    LinearSpeed = LinearSpeed < 0.0f ? -1.0f : 1.0f;
            }
        }
        else
        {
            if (pLinkedToForward)
            {
                LinearSpeed = pLinkedToForward->LinearSpeed;
                PositionOnTrack = pLinkedToForward->PositionOnTrack + OffsetFromLeader;
            }
            else
            {
                LinearSpeed *= CMaths::Pow(0.99f, CTimer::GetTimeStep());
                PositionOnTrack += LinearSpeed * CTimer::GetTimeStep();
            }
        }

        while (PositionOnTrack < 0.0f)
            PositionOnTrack += TotalLengthOfTrack_T;
        while (PositionOnTrack >= TotalLengthOfTrack_T)
            PositionOnTrack -= TotalLengthOfTrack_T;

        CurrentDist = pTrackNodes_T[CurrentNode].GetLengthFromStart();
        NextNode = CurrentNode + 1;
        if (NextNode >= NumTrackNodes_T)
        {
            NextNode = 0;
            NextDist = TotalLengthOfTrack_T;
        }
        else
            NextDist = pTrackNodes_T[NextNode].GetLengthFromStart();
        while (PositionOnTrack < CurrentDist || PositionOnTrack > NextDist)
        {
            if (PositionOnTrack < CurrentDist)
            {
                CurrentNode = (CurrentNode - 1) % NumTrackNodes_T;
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TRAIN_CLACK, 0.0f);
            }
            else
            {
                CurrentNode = (CurrentNode + 1) % NumTrackNodes_T;
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TRAIN_CLACK, 0.0f);
            }
            CurrentDist = pTrackNodes_T[CurrentNode].GetLengthFromStart();
            NextNode = CurrentNode + 1;
            if (NextNode >= NumTrackNodes_T)
            {
                NextNode = 0;
                NextDist = TotalLengthOfTrack_T;
            }
            else
                NextDist = pTrackNodes_T[NextNode].GetLengthFromStart();
        }

        SegmentLength = pTrackNodes_T[NextNode].GetLengthFromStart() - pTrackNodes_T[CurrentNode].GetLengthFromStart();
        if (SegmentLength < 0.0f)
            SegmentLength += TotalLengthOfTrack_T;
        Inter = (PositionOnTrack - pTrackNodes_T[CurrentNode].GetLengthFromStart()) / SegmentLength;
        RearX = pTrackNodes_T[NextNode].GetCoorsX() * Inter + pTrackNodes_T[CurrentNode].GetCoorsX() * (1.0f - Inter);
        RearY = pTrackNodes_T[NextNode].GetCoorsY() * Inter + pTrackNodes_T[CurrentNode].GetCoorsY() * (1.0f - Inter);
        RearZ = pTrackNodes_T[NextNode].GetCoorsZ() * Inter + pTrackNodes_T[CurrentNode].GetCoorsZ() * (1.0f - Inter);

        float WagonLength = CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMax.y - CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.y;
        PositionOnTrackFront = PositionOnTrack + WagonLength;
        if (PositionOnTrackFront > TotalLengthOfTrack_T)
            PositionOnTrackFront -= TotalLengthOfTrack_T;

        TempCurrentNode = CurrentNode;
        CurrentDist = pTrackNodes_T[TempCurrentNode].GetLengthFromStart();
        NextNode = TempCurrentNode + 1;
        if (NextNode >= NumTrackNodes_T)
        {
            NextNode = 0;
            NextDist = TotalLengthOfTrack_T;
        }
        else
            NextDist = pTrackNodes_T[NextNode].GetLengthFromStart();
        while (PositionOnTrackFront < CurrentDist || PositionOnTrackFront > NextDist)
        {
            TempCurrentNode = (TempCurrentNode + 1) % NumTrackNodes_T;
            CurrentDist = pTrackNodes_T[TempCurrentNode].GetLengthFromStart();
            NextNode = TempCurrentNode + 1;
            if (NextNode >= NumTrackNodes_T)
            {
                NextNode = 0;
                NextDist = TotalLengthOfTrack_T;
            }
            else
                NextDist = pTrackNodes_T[NextNode].GetLengthFromStart();
        }

        SegmentLength = pTrackNodes_T[NextNode].GetLengthFromStart() - pTrackNodes_T[TempCurrentNode].GetLengthFromStart();
        if (SegmentLength < 0.0f)
            SegmentLength += TotalLengthOfTrack_T;
        Inter = (PositionOnTrackFront - pTrackNodes_T[TempCurrentNode].GetLengthFromStart()) / SegmentLength;
        FrontX = pTrackNodes_T[NextNode].GetCoorsX() * Inter + pTrackNodes_T[TempCurrentNode].GetCoorsX() * (1.0f - Inter);
        FrontY = pTrackNodes_T[NextNode].GetCoorsY() * Inter + pTrackNodes_T[TempCurrentNode].GetCoorsY() * (1.0f - Inter);
        FrontZ = pTrackNodes_T[NextNode].GetCoorsZ() * Inter + pTrackNodes_T[TempCurrentNode].GetCoorsZ() * (1.0f - Inter);

        GetMatrix().tx = (RearX + FrontX) * 0.5f;
        GetMatrix().ty = (RearY + FrontY) * 0.5f;
        GetMatrix().tz = (RearZ + FrontZ) * 0.5f;

        float WheelHeight = -CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.z;
        WheelHeight += pHandling->fSuspensionLowerLimit;
        GetMatrix().tz += WheelHeight;

        TempFront = CVector(FrontX - RearX, FrontY - RearY, FrontZ - RearZ);
        TempFront.Normalise();
        if (!m_nTrainFlags.bDirection)
            TempFront = -TempFront;
        TempUp = CVector(0.0f, 0.0f, 1.0f);
        TempRight = CrossProduct(TempFront, TempUp);
        TempRight.Normalise();
        TempUp = CrossProduct(TempRight, TempFront);

        GetMatrix().xx = TempRight.x;
        GetMatrix().yx = TempRight.y;
        GetMatrix().zx = TempRight.z;
        GetMatrix().xz = TempUp.x;
        GetMatrix().yz = TempUp.y;
        GetMatrix().zz = TempUp.z;
        GetMatrix().xy = TempFront.x;
        GetMatrix().yy = TempFront.y;
        GetMatrix().zy = TempFront.z;

        float light1 = CColTriangle::CalculateLighting(pTrackNodes_T[TempCurrentNode].GetLightingFromCollision(), 0.5f);
        float light2 = CColTriangle::CalculateLighting(pTrackNodes_T[NextNode].GetLightingFromCollision(), 0.5f);
        m_lightingFromCollision = light1 + (light2 - light1) * Inter;

        SetMoveSpeed((GetPosition() - OldPosition) / CTimer::GetTimeStep());
        float fHeadingDiff = GetHeading() - fOldHeading;
        if (fHeadingDiff > PI)
            fHeadingDiff -= TWOPI;
        else if (fHeadingDiff < -PI)
            fHeadingDiff += TWOPI;
        SetTurnSpeed(0.0f, 0.0f, fHeadingDiff / CTimer::GetTimeStep());

        if (m_nTrainFlags.bDerailed)
        {
            SetMoveSpeed(-1.0f * m_vecMoveSpeed);
            SetTurnSpeed(-1.0f * m_vecTurnSpeed);
            this->ApplyMoveSpeed();
            SetMoveSpeed(-1.0f * m_vecMoveSpeed);
            SetTurnSpeed(-1.0f * m_vecTurnSpeed);
            CPhysical::ProcessControl();
        }
        else
        {
            m_vecMoveSpeed.x = CMaths::Max(m_vecMoveSpeed.x, -2.0f);
            m_vecMoveSpeed.x = CMaths::Min(m_vecMoveSpeed.x, 2.0f);
            m_vecMoveSpeed.y = CMaths::Max(m_vecMoveSpeed.y, -2.0f);
            m_vecMoveSpeed.y = CMaths::Min(m_vecMoveSpeed.y, 2.0f);
            m_vecMoveSpeed.z = CMaths::Max(m_vecMoveSpeed.z, -2.0f);
            m_vecMoveSpeed.z = CMaths::Min(m_vecMoveSpeed.z, 2.0f);
            m_vecTurnSpeed.x = CMaths::Max(m_vecTurnSpeed.x, -0.1f);
            m_vecTurnSpeed.x = CMaths::Min(m_vecTurnSpeed.x, 0.1f);
            m_vecTurnSpeed.y = CMaths::Max(m_vecTurnSpeed.y, -0.1f);
            m_vecTurnSpeed.y = CMaths::Min(m_vecTurnSpeed.y, 0.1f);
            m_vecTurnSpeed.z = CMaths::Max(m_vecTurnSpeed.z, -0.1f);
            m_vecTurnSpeed.z = CMaths::Min(m_vecTurnSpeed.z, 0.1f);
        }
    }
    else
    {
        bool bSkipPhysics = false;
        if (!GetIsStuck())
        {
            float fMoveSpeedLimit, fTurnSpeedLimit, fDistanceLimit;
            if (GetStatus() != STATUS_PLAYER)
            {
                fMoveSpeedLimit = 0.006f;
                fTurnSpeedLimit = 0.0015f;
                fDistanceLimit = 0.015f;
            }
            else
            {
                fMoveSpeedLimit = 0.003f;
                fTurnSpeedLimit = 0.003f * 0.3f;
                fDistanceLimit = 0.005f;
            }

            // the averages are per frame, the speed limits have the frame's step in them and the distance is
            // the frame's: averaged, limited and counted (30 fps frames still) as at 30 fps
            float fAverageShare = 1.0f - CMaths::Pow(0.5f, CTimer::GetTimeStepRatio30());
            m_vecAverageMoveSpeed += (m_vecMoveSpeed - m_vecAverageMoveSpeed) * fAverageShare;
            m_vecAverageTurnSpeed += (m_vecTurnSpeed - m_vecAverageTurnSpeed) * fAverageShare;
            if ((m_vecAverageMoveSpeed.MagnitudeSqr()) <= CMaths::Sqr(fMoveSpeedLimit * TIMER_STEP_AT_30FPS) &&
                (m_vecAverageTurnSpeed.MagnitudeSqr()) <= CMaths::Sqr(fTurnSpeedLimit * TIMER_STEP_AT_30FPS) &&
                GetDistanceTravelled() < fDistanceLimit * CTimer::GetTimeStepRatio30() &&
                !(GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() && GetDamageEntity()->GetIsTypePed()))
            {
                m_nNoOfStaticFrames += (uint8)MIN(CTimer::GetTicks30(), 10u);
                if (m_nNoOfStaticFrames > 10)
                {
                    if (m_nNoOfStaticFrames > 10)
                        m_nNoOfStaticFrames = 10 + 1; // capped one past the limit, the counter grows by 30fps ticks and a frame with none has to stay static
                    m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
                    bSkipPhysics = true;
                }
            }
            else
                m_nNoOfStaticFrames = 0;
        }

        if (bSkipPhysics)
            CPhysical::SkipPhysics();
        else
        {
            CPhysical::ProcessControl();

            CVector CentreOfBuoyancy;
            CVector BuoyancyForce;
            if (mod_Buoyancy.ProcessBuoyancy(this, m_fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce))
            {
                m_nPhysicalFlags.bForceFullWaterCheck = true;
                float fBuoyancyFraction = BuoyancyForce.z / (MAX(0.01f, CTimer::GetTimeStep()) * m_fMass * PHYSICAL_GRAVITY);
                float fPow = CMaths::Pow(1.0f - fBuoyancyFraction * 0.05f, CTimer::GetTimeStep());
                m_vecMoveSpeed *= fPow;
                m_vecTurnSpeed *= fPow;

                ApplyMoveForce(BuoyancyForce);
                ApplyTurnForce(BuoyancyForce, CentreOfBuoyancy);
            }
        }
        return;
    }

    UpdateRwMatrix();
    UpdateRwFrame();
    RemoveAndAdd();
    SetIsStuck(false);
    SetIsInSafePosition(true);
    SetWasPostponed(false);
    m_fTrueDistanceTravelled = (OldPosition - GetPosition()).Magnitude();

    if (m_nTrainFlags.bEngine || m_nTrainFlags.bCaboose)
    {
        CVector vecFrontPos = GetPosition() + GetMatrix().GetForward() * CModelInfo::GetModelInfo(m_nModelIndex)->GetColModel().GetBoundBox().m_vecMax.y;
        vecFrontPos += m_vecMoveSpeed * CTimer::GetTimeStep();
        MarkSurroundingEntitiesForCollisionWithTrain(vecFrontPos, 3.0f, this, false);
    }
}

void CTrain::ReleaseMissionTrains()
{
    CVehiclePool& VehiclePool = CPools::GetVehiclePool();
    CVehicle* pVeh;
    CTrain* pTrain;
    int32 i = VehiclePool.GetSize();

    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            pTrain = (CTrain*)pVeh;
            if (pTrain != FindPlayerVehicle())
                pTrain->m_nTrainFlags.bMissionTrain = false;
        }
    }
}

CTrain* CTrain::FindCarriage(CTrain* pEngine, uint8 CarriageNumber)
{
    uint8 CurrentCarriageNumber = 0;
    CTrain* pTrain = pEngine;

    while (CurrentCarriageNumber < CarriageNumber)
    {
        pTrain = pTrain->pLinkedToBackward;
        if (pTrain == NULL)
            return NULL;
        CurrentCarriageNumber++;
    }
    return pTrain;
}

CTrain* CTrain::FindCaboose(CTrain* pEngine)
{
    CTrain* pTrain = pEngine;

    while (pTrain->pLinkedToBackward)
        pTrain = pTrain->pLinkedToBackward;
    return pTrain;
}

void CTrain::ReleaseOneMissionTrain(CTrain* pEngine)
{
    while (pEngine)
    {
        pEngine->m_nTrainFlags.bMissionTrain = false;
        pEngine = pEngine->pLinkedToBackward;
    }
}

void CTrain::RemoveMissionTrains()
{
    CVehiclePool& VehiclePool = CPools::GetVehiclePool();
    int32 i = VehiclePool.GetSize();

    while (i--)
    {
        CVehicle* pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN && pVeh != FindPlayerVehicle())
        {
            if (((CTrain*)pVeh)->m_nTrainFlags.bMissionTrain)
            {
                CWorld::Remove(pVeh);
                delete pVeh;
            }
        }
    }
}

void CTrain::RemoveAllTrains()
{
    CVehiclePool& VehiclePool = CPools::GetVehiclePool();
    int32 i = VehiclePool.GetSize();

    while (i--)
    {
        CVehicle* pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            bool bPartOfPlayerTrain = false;
            CTrain* pTrain;
            for (pTrain = (CTrain*)pVeh; pTrain; pTrain = pTrain->pLinkedToForward)
            {
                if (pTrain == FindPlayerVehicle())
                    bPartOfPlayerTrain = true;
            }
            for (pTrain = (CTrain*)pVeh; pTrain; pTrain = pTrain->pLinkedToBackward)
            {
                if (pTrain == FindPlayerVehicle())
                    bPartOfPlayerTrain = true;
            }
            if (!bPartOfPlayerTrain)
            {
                CWorld::Remove(pVeh);
                delete pVeh;
            }
        }
    }
}

void CTrain::SetTrainSpeed(CTrain* pTrain, float NewSpeed)
{
    pTrain->LinearSpeed = NewSpeed / 50.0f;
    if (!pTrain->m_nTrainFlags.bDirection)
        pTrain->LinearSpeed = -pTrain->LinearSpeed;
}

void CTrain::SetTrainCruiseSpeed(CTrain* pTrain, float NewSpeed)
{
    pTrain->CruiseSpeed = MAX(NewSpeed, 0.0f);
}
