#include "Garages.h"

#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Audio/Radio/AERadioTrackManager.h"
#include "../Collision/ColModel.h"
#include "../Core/FileMgr.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/HudColour.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Network/NetGame.h"
#include "../Peds/Input/Pad.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Tasks/TaskTypes.h"
#include "../Renderer/Font.h"
#include "../Renderer/ScreenScale.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../Vehicles/Boat.h"
#include "../Vehicles/HandlingMgr.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/MonsterTruck.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/QuadBike.h"
#include "../Vehicles/Trailer.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponInfo.h"
#include "Camera/Camera.h"
#include "Objects/DummyObject.h"
#include "Objects/Object.h"
#include "Pools.h"
#include "Scene/Effects/Fx.h"
#include "Scene/Effects/FxSystem.h"
#include "Scene/Effects/FxUtils.h"
#include "Streaming/Streaming.h"
#include "World.h"

#include <tracy/Tracy.hpp>

#include <string.h>

CGarage CGarages::aGarages[MAX_NUM_GARAGES];
uint32 CGarages::NumGarages;
uint32 CGarages::MessageStartTime;
uint32 CGarages::MessageEndTime;
char CGarages::MessageIDString[GARAGE_MESSAGE_ID_SIZE];
int32 CGarages::MessageNumberInString;
int32 CGarages::MessageNumberInString2;
bool CGarages::PlayerInGarage;
bool CGarages::RespraysAreFree;
bool CGarages::NoResprays;
bool CGarages::bCamShouldBeOutside;
uint32 CGarages::LastTimeHelpMessage;
int32 CGarages::LastGaragePlayerWasIn;
extern "C" CGarage* pOldToGarageWeAreIn;
CGarage* pOldToGarageWeAreIn;

void CGarages::Init()
{
    NumGarages = 0;
    MessageStartTime = MessageEndTime = 0;
    PlayerInGarage = false;
    LastTimeHelpMessage = 0;
    LastGaragePlayerWasIn = -1;
    NoResprays = false;
}

void CGarages::Shutdown()
{
    NumGarages = 0;

    for (int i = 0; i < MAX_NUM_GARAGES; i++)
    {
        aGarages[i].m_DoorAudioEntity.Reset();
    }
}

void CGarages::Init_AfterRestart()
{
    for (int32 Garage = 0; (uint32)Garage < NumGarages; Garage++)
    {
        aGarages[Garage].Type = aGarages[Garage].OriginalType;
        aGarages[Garage].InitDoorsAtStart();
        aGarages[Garage].m_DoorAudioEntity.Reset();
    }

    NoResprays = false;
}

void CGarages::Update()
{
    ZoneScopedN("CGarages::Update");
    int32 Index;
    static uint32 GarageToBeTidied = 0;

    bCamShouldBeOutside = false;
    pOldToGarageWeAreIn = TheCamera.pToGarageWeAreIn;
    TheCamera.pToGarageWeAreIn = NULL;
    TheCamera.pToGarageWeAreInForHackAvoidFirstPerson = NULL;
    for (Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        if (aGarages[Index].Type != CGarage::GARAGE_NONE)
        {
            aGarages[Index].Update(Index);
        }
    }

    // online the wrecks and the cars on their roof are the server's to take away, the vehicle pool still has them
    if (!pNetGame && (CTimer::m_FrameCounter & GARAGE_TIDY_FRAME_MASK) == GARAGE_TIDY_FRAME)
    {
        if (++GarageToBeTidied >= MAX_NUM_GARAGES)
            GarageToBeTidied = 0;
        if (aGarages[GarageToBeTidied].Type != CGarage::GARAGE_NONE)
        {
            if (ABS(TheCamera.GetPosition().x - aGarages[GarageToBeTidied].MinX) > GARAGE_TIDY_CLOSE_RANGE ||
                ABS(TheCamera.GetPosition().y - aGarages[GarageToBeTidied].MinY) > GARAGE_TIDY_CLOSE_RANGE)
            {
                aGarages[GarageToBeTidied].TidyUpGarage();
            }
            else
            {
                aGarages[GarageToBeTidied].TidyUpGarageClose();
            }
        }
    }
}

int16 CGarages::AddOne(float BaseX, float BaseY, float BaseZ, float Point1X, float Point1Y, float Point2X, float Point2Y, float CeilingZ, uint8 Type,
                       uint32 ModelIndexToBeCollected, char* pName, uint32 FlagsFromMax)
{
    if (NumGarages >= MAX_NUM_GARAGES)
    {
        CFileMgr::LogError("the map has more than %d garages, the rest is left out", MAX_NUM_GARAGES);
        return -1;
    }

    aGarages[NumGarages].MinX = MIN(MIN(MIN(BaseX, Point1X), Point2X), Point1X + Point2X - BaseX);
    aGarages[NumGarages].MaxX = MAX(MAX(MAX(BaseX, Point1X), Point2X), Point1X + Point2X - BaseX);
    aGarages[NumGarages].MinY = MIN(MIN(MIN(BaseY, Point1Y), Point2Y), Point1Y + Point2Y - BaseY);
    aGarages[NumGarages].MaxY = MAX(MAX(MAX(BaseY, Point1Y), Point2Y), Point1Y + Point2Y - BaseY);

    aGarages[NumGarages].BaseX = BaseX;
    aGarages[NumGarages].BaseY = BaseY;
    aGarages[NumGarages].BaseZ = BaseZ;

    aGarages[NumGarages].Delta1X = Point1X - BaseX;
    aGarages[NumGarages].Delta1Y = Point1Y - BaseY;
    aGarages[NumGarages].Delta2X = Point2X - BaseX;
    aGarages[NumGarages].Delta2Y = Point2Y - BaseY;
    aGarages[NumGarages].CeilingZ = CeilingZ;

    aGarages[NumGarages].Delta1Length = CMaths::Sqrt(aGarages[NumGarages].Delta1X * aGarages[NumGarages].Delta1X + aGarages[NumGarages].Delta1Y * aGarages[NumGarages].Delta1Y);
    aGarages[NumGarages].Delta1X /= aGarages[NumGarages].Delta1Length;
    aGarages[NumGarages].Delta1Y /= aGarages[NumGarages].Delta1Length;

    aGarages[NumGarages].Delta2Length = CMaths::Sqrt(aGarages[NumGarages].Delta2X * aGarages[NumGarages].Delta2X + aGarages[NumGarages].Delta2Y * aGarages[NumGarages].Delta2Y);
    aGarages[NumGarages].Delta2X /= aGarages[NumGarages].Delta2Length;
    aGarages[NumGarages].Delta2Y /= aGarages[NumGarages].Delta2Length;
    aGarages[NumGarages].Type = Type;
    aGarages[NumGarages].OriginalType = Type;

    strncpy(aGarages[NumGarages].Name, pName, GARAGE_NAME_MAX_LENGTH);

    if (FlagsFromMax & GARAGE_FLAG_ROTATING_DOOR)
        aGarages[NumGarages].Flags.bRotatyDoor = true;
    else
        aGarages[NumGarages].Flags.bRotatyDoor = false;
    if (FlagsFromMax & GARAGE_FLAG_INVERT_ROTATION)
        aGarages[NumGarages].Flags.bInvertRotation = true;
    else
        aGarages[NumGarages].Flags.bInvertRotation = false;
    if (FlagsFromMax & GARAGE_FLAG_LEAVE_CAMERA_ALONE)
        aGarages[NumGarages].Flags.bLeaveCameraAlone = true;
    else
        aGarages[NumGarages].Flags.bLeaveCameraAlone = false;

    return NumGarages++;
}

void CGarage::InitDoorsAtStart()
{
    State = GSTATE_CLOSED;
    TimeOfNextEvent = 0;

    Flags.bDeActivated = false;
    Flags.bResprayHappened = false;
    Flags.bFreeResprays = false;
    Flags.bShouldDoorsHaveCollision = true;

    if (Type == GARAGE_RESPRAY || Type == GARAGE_BOMBSHOP1 || Type == GARAGE_BOMBSHOP2 || Type == GARAGE_BOMBSHOP3)
    {
        SetState(GSTATE_OPEN);
        Openness = 1.0f;
    }
    else
    {
        State = GSTATE_CLOSED;
        Openness = 0.0f;
    }
}

bool CGarage::SlideDoorOpen()
{
    if (Type == GARAGE_HIDEOUT_SEVENTEEN || Type == GARAGE_HIDEOUT_EIGHTEEN)
        Openness += GARAGE_DOOR_SLOW_OPEN_SPEED * CTimer::GetTimeStep();
    else
        Openness += GARAGE_DOOR_OPEN_SPEED * CTimer::GetTimeStep();

    if (Openness >= 1.0f)
    {
        Openness = 1.0f;

        CObject *pDoor1 = NULL, *pDoor2 = NULL;
        FindDoorsWithGarage(&pDoor1, &pDoor2);
        if (pDoor1)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENED, pDoor1->GetPosition(), 0.0f, 1.0f);
        return true;
    }

    CObject *pDoor1 = NULL, *pDoor2 = NULL;
    FindDoorsWithGarage(&pDoor1, &pDoor2);
    if (pDoor1)
        m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENING, pDoor1->GetPosition(), 0.0f, 1.0f);
    return false;
}

bool CGarage::SlideDoorClosed()
{
    if (Type == GARAGE_HIDEOUT_SEVENTEEN || Type == GARAGE_HIDEOUT_EIGHTEEN)
        Openness -= GARAGE_DOOR_SLOW_CLOSE_SPEED * CTimer::GetTimeStep();
    else
        Openness -= GARAGE_DOOR_CLOSE_SPEED * CTimer::GetTimeStep();

    if (Openness <= 0.0f)
    {
        Openness = 0.0f;

        CObject *pDoor1 = NULL, *pDoor2 = NULL;
        FindDoorsWithGarage(&pDoor1, &pDoor2);
        if (pDoor1)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_CLOSED, pDoor1->GetPosition(), 0.0f, 1.0f);
        return true;
    }

    CObject *pDoor1 = NULL, *pDoor2 = NULL;
    FindDoorsWithGarage(&pDoor1, &pDoor2);
    if (pDoor1)
        m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_CLOSING, pDoor1->GetPosition(), 0.0f, 1.0f);
    return false;
}

int16 CGarages::FindGarageIndex(char* pName)
{
    int16 C;

    for (C = 0; (uint32)C < NumGarages; C++)
    {
        if (!StrICmp(pName, aGarages[C].Name))
            return C;
    }
    return -1;
}

void CGarages::ChangeGarageType(int16 NumGarage, uint8 NewType, uint32 ModelIndexToBeCollected)
{
    CGarage* pGarage = &aGarages[NumGarage];

    pGarage->Type = NewType;

    if (NewType == CGarage::GARAGE_RESPRAY || NewType == CGarage::GARAGE_BOMBSHOP1 || NewType == CGarage::GARAGE_BOMBSHOP2 || NewType == CGarage::GARAGE_BOMBSHOP3)
    {
        if (pGarage->GetState() == CGarage::GSTATE_CLOSED)
        {
            pGarage->SetState(CGarage::GSTATE_OPEN);
            pGarage->Openness = 1.0f;
        }
    }
    else
    {
        pGarage->SetState(CGarage::GSTATE_CLOSED);
        pGarage->Openness = 0.0f;
    }
}

// the driver pays for the respray, a passenger's is free
static bool IsPlayerDrivingCar()
{
    CVehicle* pVehicle = FindPlayerVehicle();
    return pVehicle && pVehicle->pDriver == FindPlayerPed();
}

void CGarage::Update(int32 MyIndex)
{
    uint8 NewCol1, NewCol2, NewCol3, NewCol4;
    bool bChangedColour, bChargeMoney, bInHeightRange;
    float DistanceSqr;

    {
        if (State <= GSTATE_MISSIONCOMPLETED)
        {
            if (FindPlayerPed())
            {
                if (!Flags.bLeaveCameraAlone)
                {
                    CVehicle* PlayerVehicle;
                    PlayerVehicle = FindPlayerVehicle();

                    CEntity* pEntityToTest = FindPlayerPed();

                    if (FindPlayerPed()->m_nPedFlags.bInVehicle && FindPlayerPed()->m_pMyVehicle)
                    {
                        if (FindPlayerPed()->m_pMyVehicle->GetModelIndex() == MODEL_KART)
                        {
                            pEntityToTest = FindPlayerPed()->m_pMyVehicle;
                        }
                    }

                    if (IsEntityEntirelyInside3D(pEntityToTest, GARAGE_CAMERA_INSIDE_MARGIN) == true)
                    {
                        CGarages::bCamShouldBeOutside = true;
                        TheCamera.pToGarageWeAreIn = this;
                    }

                    if (PlayerVehicle)
                    {
                        if (!IsEntityEntirelyOutside(PlayerVehicle, 0.0f))
                        {
                            TheCamera.pToGarageWeAreInForHackAvoidFirstPerson = this;
                        }

                        if (PlayerVehicle->GetModelIndex() == MODEL_MRWHOOP)
                        {
                            bool VehicleEnteredGarageCameraZone = false;
                            CVector PlayPos = PlayerVehicle->GetPosition();
                            if (PlayPos.x > MinX - GARAGE_CAMERA_ZONE_MARGIN && PlayPos.x < MaxX + GARAGE_CAMERA_ZONE_MARGIN && PlayPos.y > MinY - GARAGE_CAMERA_ZONE_MARGIN &&
                                PlayPos.y < MaxY + GARAGE_CAMERA_ZONE_MARGIN)
                            {
                                VehicleEnteredGarageCameraZone = true;
                            }

                            if (VehicleEnteredGarageCameraZone)
                            {
                                CGarages::bCamShouldBeOutside = true;
                                TheCamera.pToGarageWeAreIn = this;
                            }
                        }
                    }
                }
            }
        }
    }

    if (Flags.bDeActivated && State == GSTATE_CLOSED)
        return;

    if (Flags.bRotatyDoor)
    {
        if ((GetState() == GSTATE_OPENING && Openness > GARAGE_ROTATING_DOOR_NO_COLLISION_OPENNESS) || State == GSTATE_OPEN)
        {
            Flags.bShouldDoorsHaveCollision = false;
        }
        else
        {
            Flags.bShouldDoorsHaveCollision = true;
        }
    }

    switch (Type)
    {
        case GARAGE_RESPRAY:
            if (FindPlayerCoors().z < WORLD_INTERIOR_MIN_Z)
            {
                switch (GetState())
                {
                    case GSTATE_OPEN:
                        if (CGarages::NoResprays)
                            break;

                        if (IsStaticPlayerCarEntirelyInside())
                        {
                            if (CWorld::Players[CWorld::PlayerInFocus].Score >= RESPRAY_COST || CGarages::RespraysAreFree || !IsPlayerDrivingCar())
                            {
                                SetState(GSTATE_CLOSING);
                                CPad::GetPad(0)->DisableControlsGarages();
                                FindPlayerVehicle()->SetBodyDirtLevel(0.0f);
                            }
                            else
                            {
                                CGarages::TriggerMessage("GA_3", -1, GARAGE_MESSAGE_TIME, -1);
                                SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_NO_CASH, 0.0f, 1.0f);
                            }

                            CGarages::LastGaragePlayerWasIn = MyIndex;
                        }
                        else if (!IsPlayerOutsideGarage(0.0f))
                        {
                            CGarages::LastGaragePlayerWasIn = MyIndex;
                        }

                        break;

                    case GSTATE_CLOSING:
                        if (FindPlayerVehicle())
                            ThrowCarsNearDoorOutOfGarage(FindPlayerVehicle());
                        if (SlideDoorClosed())
                        {
                            SetState(GSTATE_CLOSED);
                            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_RESPRAY, 0.0f, 1.0f);
                            TimeOfNextEvent = CTimer::GetTimeInMilliseconds() + GARAGE_REOPEN_DELAY;
                        }

                        if (CVehicle* pVehicle = FindPlayerVehicle())
                        {
                            if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                                ((CAutomobile*)pVehicle)->m_BlowUpTimer = 0.0f;
                            else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                                ((CBike*)pVehicle)->m_BlowUpTimer = 0.0f;
                            pVehicle->m_nVehicleFlags.bDisableParticles = true;
                        }
                        break;

                    case GSTATE_CLOSED:
                        if (!CGarages::NoResprays)
                        {
                            if (CTimer::GetTimeInMilliseconds() > TimeOfNextEvent)
                            {
                                SetState(GSTATE_OPENING);
                                bChargeMoney = false;
                                bChangedColour = false;

                                if (FindPlayerVehicle() &&
                                    (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR || FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
                                {
                                    if (FindPlayerVehicle()->m_nHealth < RESPRAY_CHARGE_HEALTH)
                                        bChargeMoney = true;

                                    FindPlayerVehicle()->m_nHealth = CMaths::Max(VEHICLE_HEALTH_FULL, FindPlayerVehicle()->m_nHealth);

                                    if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                                    {
                                        ((CAutomobile*)FindPlayerVehicle())->m_BlowUpTimer = 0.0f;
                                        FindPlayerVehicle()->Fix();
                                    }
                                    else
                                    {
                                        ((CBike*)FindPlayerVehicle())->m_BlowUpTimer = 0.0f;
                                        FindPlayerVehicle()->Fix();
                                    }

                                    if (FindPlayerVehicle()->GetMatrix().zz < 0.0f)
                                    {
                                        FindPlayerVehicle()->GetMatrix().xz = -FindPlayerVehicle()->GetMatrix().xz;
                                        FindPlayerVehicle()->GetMatrix().yz = -FindPlayerVehicle()->GetMatrix().yz;
                                        FindPlayerVehicle()->GetMatrix().zz = -FindPlayerVehicle()->GetMatrix().zz;

                                        FindPlayerVehicle()->GetMatrix().xx = -FindPlayerVehicle()->GetMatrix().xx;
                                        FindPlayerVehicle()->GetMatrix().yx = -FindPlayerVehicle()->GetMatrix().yx;
                                        FindPlayerVehicle()->GetMatrix().zx = -FindPlayerVehicle()->GetMatrix().zx;
                                    }

                                    CVehicle* pPlayerVehicle = FindPlayerVehicle();
                                    bool bKeepColour =
                                        pPlayerVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile*)pPlayerVehicle)->m_nAutomobileFlags.bShouldNotChangeColour;
                                    if (!bKeepColour && pPlayerVehicle->GetRemapIndex() < 0)
                                    {
                                        CVehicleModelInfo* pVehicleModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(pPlayerVehicle->GetModelIndex());
                                        pVehicleModelInfo->ChooseVehicleColour(NewCol1, NewCol2, NewCol3, NewCol4, 1);

                                        if (pPlayerVehicle->m_colour1 != NewCol1 || pPlayerVehicle->m_colour2 != NewCol2 || pPlayerVehicle->m_colour3 != NewCol3 ||
                                            pPlayerVehicle->m_colour4 != NewCol4)
                                        {
                                            bChangedColour = true;
                                        }

                                        pPlayerVehicle->m_colour1 = NewCol1;
                                        pPlayerVehicle->m_colour2 = NewCol2;
                                        pPlayerVehicle->m_colour3 = NewCol3;
                                        pPlayerVehicle->m_colour4 = NewCol4;

                                        pPlayerVehicle->SetRemap(-1);

                                        if (bChangedColour)
                                        {
                                            FxPrtMult_c fxMults(1.0f, 0.0f, 0.0f, RESPRAY_SMOKE_ALPHA, RESPRAY_SMOKE_SIZE, 1.0f, RESPRAY_SMOKE_LIFE);

                                            rw::RGBA col = CVehicleModelInfo::GetVehicleColour(pPlayerVehicle->m_colour1);
                                            fxMults.m_red = col.red / 255.0f;
                                            fxMults.m_green = col.green / 255.0f;
                                            fxMults.m_blue = col.blue / 255.0f;

                                            CVector vel(0.0f, 0.0f, 0.0f);

                                            for (int32 i = 0; i < RESPRAY_SMOKE_NUM_PARTICLES; i++)
                                            {
                                                CVector pos = pPlayerVehicle->GetPosition();
                                                pos.x += CGeneral::GetRandomNumberInRange(-RESPRAY_SMOKE_SPREAD, RESPRAY_SMOKE_SPREAD);
                                                pos.y += CGeneral::GetRandomNumberInRange(-RESPRAY_SMOKE_SPREAD, RESPRAY_SMOKE_SPREAD);

                                                vel.z = CGeneral::GetRandomNumberInRange(0.0f, RESPRAY_SMOKE_MAX_RISE);
                                                g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
                                            }
                                        }
                                    }

                                    pPlayerVehicle->SetBodyDirtLevel(0.0f);

                                    pPlayerVehicle->m_nVehicleFlags.bDisableParticles = false;
                                }

                                if (Flags.bFreeResprays)
                                {
                                    CGarages::TriggerMessage("GA_22", -1, GARAGE_MESSAGE_TIME, -1);
                                }
                                else if (bChargeMoney && !CGarages::RespraysAreFree && IsPlayerDrivingCar())
                                {
                                    if (CWorld::Players[CWorld::PlayerInFocus].Score > 0)
                                    {
                                        CWorld::Players[CWorld::PlayerInFocus].Score = MAX(0, CWorld::Players[CWorld::PlayerInFocus].Score - RESPRAY_COST);
                                    }

                                    CGarages::TriggerMessage("GA_XX", -1, GARAGE_MESSAGE_TIME, -1);
                                }
                                else if (bChangedColour)
                                {
                                    if (CGeneral::GetRandomNumber() & 1)
                                    {
                                        CGarages::TriggerMessage("GA_15", -1, GARAGE_MESSAGE_TIME, -1);
                                    }
                                    else
                                    {
                                        CGarages::TriggerMessage("GA_16", -1, GARAGE_MESSAGE_TIME, -1);
                                    }
                                }

                                Flags.bResprayHappened = true;

                                if (FindPlayerVehicle())
                                {
                                    FindPlayerVehicle()->m_nVehicleFlags.bHasBeenResprayed = true;
                                }
                            }
                        }
                        break;

                    case GSTATE_OPENING:
                        if (SlideDoorOpen())
                        {
                            SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                        }
                        if (Openness > GARAGE_CONTROLS_BACK_OPENNESS)
                        {
                            CPad::GetPad(0)->EnableControlsGarages();
                        }
                        break;

                    case GSTATE_OPENEDWAITINGTOBEREACTIVATED:
                        if (IsPlayerOutsideGarage(0.0f))
                        {
                            SetState(GSTATE_OPEN);
                        }
                        break;
                }
            }
            break;

        case GARAGE_BOMBSHOP1:
        case GARAGE_BOMBSHOP2:
        case GARAGE_BOMBSHOP3:
            switch (State)
            {
                case GSTATE_OPEN:
                    if (IsStaticPlayerCarEntirelyInside() && FindPlayerVehicle() && FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_BIKE &&
                        FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_BMX)
                    {
                        if (!FindPlayerVehicle()->BombOnBoard)
                        {
                            if (CWorld::Players[CWorld::PlayerInFocus].Score >= BOMB_COST)
                            {
                                SetState(GSTATE_CLOSING);
                                CPad::GetPad(0)->DisableControlsGarages();
                            }
                            else
                            {
                                CGarages::TriggerMessage("GA_4", -1, GARAGE_MESSAGE_TIME, -1);
                                SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_NO_CASH, 0.0f, 1.0f);
                            }
                        }
                        else
                        {
                            CGarages::TriggerMessage("GA_5", -1, GARAGE_MESSAGE_TIME, -1);
                            SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_ALREADY_RIGGED, 0.0f, 1.0f);
                        }
                    }
                    break;

                case GSTATE_CLOSING:
                    if (FindPlayerVehicle())
                        ThrowCarsNearDoorOutOfGarage(FindPlayerVehicle());
                    if (SlideDoorClosed())
                    {
                        SetState(GSTATE_CLOSED);
                        TimeOfNextEvent = CTimer::GetTimeInMilliseconds() + GARAGE_REOPEN_DELAY;
                    }
                    if (Type == GARAGE_BOMBSHOP3)
                        CStreaming::RequestModel(MODEL_BOMB, STRFLAG_DONTDELETE);
                    break;

                case GSTATE_CLOSED:
                    if (CTimer::GetTimeInMilliseconds() > TimeOfNextEvent)
                    {
                        if (Type != GARAGE_BOMBSHOP3 || CStreaming::HasModelLoaded(MODEL_BOMB))
                        {
                            switch (Type)
                            {
                                case GARAGE_BOMBSHOP1:
                                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_FIT_BOMB_TIMED, 0.0f, 1.0f);
                                    break;
                                case GARAGE_BOMBSHOP2:
                                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_FIT_BOMB_BOOBY_TRAPPED, 0.0f, 1.0f);
                                    break;
                                case GARAGE_BOMBSHOP3:
                                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_FIT_BOMB_REMOTE_CONTROLLED, 0.0f, 1.0f);
                                    break;
                            }

                            SetState(GSTATE_OPENING);

                            if (CWorld::Players[CWorld::PlayerInFocus].Score > 0)
                                CWorld::Players[CWorld::PlayerInFocus].Score = MAX(0, CWorld::Players[CWorld::PlayerInFocus].Score - BOMB_COST);

                            if (FindPlayerVehicle() &&
                                (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR || FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
                            {
                                // bomb 1 is timed, 2 goes off on ignition, 3 is remote
                                FindPlayerVehicle()->BombOnBoard = Type - 1;
                                FindPlayerVehicle()->pBombOwner = FindPlayerPed();

                                if (Type == GARAGE_BOMBSHOP3)
                                    CGarages::GivePlayerDetonator();
                            }
                        }
                        else
                        {
                            CStreaming::RequestModel(MODEL_BOMB, STRFLAG_DONTDELETE);
                        }
                    }
                    break;

                case GSTATE_OPENING:
                    if (SlideDoorOpen())
                    {
                        SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                    }
                    if (Openness > GARAGE_CONTROLS_BACK_OPENNESS)
                    {
                        CPad::GetPad(0)->EnableControlsGarages();
                    }
                    break;

                case GSTATE_OPENEDWAITINGTOBEREACTIVATED:
                    if (IsPlayerOutsideGarage(0.0f))
                    {
                        SetState(GSTATE_OPEN);
                    }
                    break;
            }
            break;

        case GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE:
            switch (State)
            {
                case GSTATE_CLOSING:
                    if (SlideDoorClosed())
                        SetState(GSTATE_CLOSED);
                    break;
                case GSTATE_OPENING:
                    if (SlideDoorOpen())
                        SetState(GSTATE_OPEN);
                    break;
            }
            break;

        case GARAGE_HIDEOUT_ONE:
        case GARAGE_HIDEOUT_TWO:
        case GARAGE_HIDEOUT_THREE:
        case GARAGE_HIDEOUT_FOUR:
        case GARAGE_HIDEOUT_FIVE:
        case GARAGE_HIDEOUT_SIX:
        case GARAGE_HIDEOUT_SEVEN:
        case GARAGE_HIDEOUT_EIGHT:
        case GARAGE_HIDEOUT_NINE:
        case GARAGE_HIDEOUT_TEN:
        case GARAGE_HIDEOUT_ELEVEN:
        case GARAGE_HIDEOUT_TWELVE:
        case GARAGE_HIDEOUT_THIRTEEN:
        case GARAGE_HIDEOUT_FOURTEEN:
        case GARAGE_HIDEOUT_FIFTEEN:
        case GARAGE_HIDEOUT_SIXTEEN:
        case GARAGE_HIDEOUT_SEVENTEEN:
        case GARAGE_HIDEOUT_EIGHTEEN:
            // only the door: sa-mp's cars are server vehicles, none are stored, restored or removed
            switch (State)
            {
                case GSTATE_OPEN:
                    DistanceSqr = CalcDistToGarageRectangleSquared(FindPlayerCoors().x, FindPlayerCoors().y);

                    if (((DistanceSqr > HIDEOUT_CLOSE_DISTANCE * HIDEOUT_CLOSE_DISTANCE || (DistanceSqr > HIDEOUT_CLOSE_DISTANCE_ON_FOOT * HIDEOUT_CLOSE_DISTANCE_ON_FOOT &&
                                                                                            (!FindPlayerVehicle() || FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_BMX))) &&
                         !IsAnyCarBlockingDoor()) ||
                        (FindPlayerVehicle() && CountCarsWithCenterPointWithinGarage(FindPlayerVehicle()) >= FindMaxNumStoredCarsForGarage() &&
                         IsPlayerOutsideGarage(HIDEOUT_PLAYER_OUTSIDE_MARGIN)))
                    {
                        SetState(GSTATE_CLOSING);
                    }
                    else if (DistanceSqr > HIDEOUT_FAR_CLOSE_DISTANCE * HIDEOUT_FAR_CLOSE_DISTANCE)
                    {
                        SetState(GSTATE_CLOSING);
                    }
                    break;

                case GSTATE_CLOSING:
                    SlideDoorClosed();

                    if (!IsPlayerOutsideGarage(0.0f))
                    {
                        SetState(GSTATE_OPENING);
                    }
                    else if (Openness == 0.0f)
                    {
                        SetState(GSTATE_CLOSED);
                    }
                    break;

                case GSTATE_CLOSED:
                    if (FindPlayerCoors().z < WORLD_INTERIOR_MIN_Z)
                    {
                        DistanceSqr = CalcDistToGarageRectangleSquared(FindPlayerCoors().x, FindPlayerCoors().y);

                        if (DistanceSqr < HIDEOUT_OPEN_DISTANCE_ON_FOOT * HIDEOUT_OPEN_DISTANCE_ON_FOOT ||
                            (DistanceSqr < HIDEOUT_OPEN_DISTANCE * HIDEOUT_OPEN_DISTANCE && FindPlayerVehicle() && FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_BMX))
                        {
                            SetState(GSTATE_OPENING);
                        }
                    }
                    break;

                case GSTATE_OPENING:
                    if (SlideDoorOpen())
                    {
                        SetState(GSTATE_OPEN);
                    }
                    break;
            }
            break;

        case GARAGE_POLICE_IMPOUND_LA:
        case GARAGE_POLICE_IMPOUND_SF:
        case GARAGE_POLICE_IMPOUND_LV:
            switch (State)
            {
                case GSTATE_OPEN:
                case GSTATE_CLOSING:
                    DistanceSqr = CalcDistToGarageRectangleSquared(FindPlayerCoors().x, FindPlayerCoors().y);
                    bInHeightRange = FindPlayerCoors().z < CeilingZ - IMPOUND_CEILING_MARGIN && FindPlayerCoors().z > BaseZ;

                    if (DistanceSqr > IMPOUND_CLOSE_DISTANCE * IMPOUND_CLOSE_DISTANCE || !bInHeightRange || State == GSTATE_CLOSING)
                        SetState(GSTATE_CLOSED);
                    break;

                case GSTATE_CLOSED:
                    DistanceSqr = CalcDistToGarageRectangleSquared(FindPlayerCoors().x, FindPlayerCoors().y);
                    bInHeightRange = FindPlayerCoors().z < CeilingZ - IMPOUND_CEILING_MARGIN && FindPlayerCoors().z > BaseZ;

                    if (DistanceSqr < IMPOUND_OPEN_DISTANCE * IMPOUND_OPEN_DISTANCE && bInHeightRange)
                        SetState(GSTATE_OPEN);
                    break;
            }
            break;

        case GARAGE_OPEN_FOR_LOW_RIDERS:
        case GARAGE_OPEN_FOR_STREET_RACERS:
        case GARAGE_OPEN_FOR_NORMAL_CARS:
            switch (State)
            {
                case GSTATE_OPEN:
                    DistanceSqr = ((FindPlayerCoors().x - (MinX + MaxX) * 0.5f) * (FindPlayerCoors().x - (MinX + MaxX) * 0.5f)) +
                                  ((FindPlayerCoors().y - (MinY + MaxY) * 0.5f) * (FindPlayerCoors().y - (MinY + MaxY) * 0.5f));

                    if (DistanceSqr > GARAGE_CLOSE_DISTANCE * GARAGE_CLOSE_DISTANCE)
                    {
                        if ((CTimer::m_FrameCounter & GARAGE_CLOSE_CHECK_FRAME_MASK) == 0)
                        {
                            if (!RightModTypeForThisGarage(FindPlayerVehicle()) || !IsEntityTouching3D(FindPlayerVehicle()))
                            {
                                if (!IsAnyOtherCarTouchingGarage(NULL))
                                {
                                    SetState(GSTATE_CLOSING);
                                    Flags.bClosingEmpty = true;
                                }
                            }
                        }
                    }
                    break;

                case GSTATE_CLOSING:
                    if (FindPlayerVehicle())
                        ThrowCarsNearDoorOutOfGarage(FindPlayerVehicle());
                    if (SlideDoorClosed())
                        SetState(GSTATE_CLOSED);
                    break;

                case GSTATE_CLOSED:
                    if (RightModTypeForThisGarage(FindPlayerVehicle()) &&
                        CalcDistToGarageRectangleSquared(FindPlayerVehicle()->GetPosition().x, FindPlayerVehicle()->GetPosition().y) < GARAGE_OPEN_FOR_CAR_DIST_SQR)
                    {
                        SetState(GSTATE_OPENING);
                    }
                    break;

                case GSTATE_OPENING:
                    if (SlideDoorOpen())
                        SetState(GSTATE_OPEN);
                    break;
            }
            break;

        default:
            break;
    }
}

bool CGarage::RightModTypeForThisGarage(CVehicle* pVeh)
{
    if (!pVeh)
        return false;

    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(pVeh->GetModelIndex());
    int32 nHandlingIndex = pModelInfo->GetHandlingId();
    tHandlingData* pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    switch (Type)
    {
        case GARAGE_OPEN_FOR_LOW_RIDERS:
            if (pHandling->hFlags & HF_LOW_RIDER)
                return true;
            break;
        case GARAGE_OPEN_FOR_STREET_RACERS:
            if (pHandling->hFlags & HF_STREET_RACER)
                return true;
            break;
        case GARAGE_OPEN_FOR_NORMAL_CARS:
            if (!(pHandling->hFlags & (HF_LOW_RIDER | HF_STREET_RACER)))
                return true;
            break;
    }
    return false;
}

bool CGarage::IsStaticPlayerCarEntirelyInside()
{
    float SpeedX, SpeedY, SpeedZ, SpeedSqr;
    CAutomobile* pCar;

    if (!FindPlayerVehicle())
        return false;
    if (FindPlayerVehicle()->GetBaseVehicleType() != VEHICLE_TYPE_CAR && FindPlayerVehicle()->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
        return false;

    if (FindPlayerPed()->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR))
        return false;

    pCar = (CAutomobile*)FindPlayerVehicle();

    if (pCar->GetPosition().x < MinX || pCar->GetPosition().x > MaxX || pCar->GetPosition().y < MinY || pCar->GetPosition().y > MaxY)
        return false;

    SpeedX = ABS(pCar->m_vecMoveSpeed.x);
    if (SpeedX > GARAGE_STATIC_CAR_MAX_SPEED)
        return false;
    SpeedY = ABS(pCar->m_vecMoveSpeed.y);
    if (SpeedY > GARAGE_STATIC_CAR_MAX_SPEED)
        return false;
    SpeedZ = ABS(pCar->m_vecMoveSpeed.z);
    if (SpeedZ > GARAGE_STATIC_CAR_MAX_SPEED)
        return false;

    SpeedSqr = SpeedX * SpeedX + SpeedY * SpeedY + SpeedZ * SpeedZ;

    if (SpeedSqr > GARAGE_STATIC_CAR_MAX_SPEED_SQR)
        return false;

    return IsEntityEntirelyInside3D(pCar, 0.0f);
}

bool CGarage::IsEntityEntirelyInside3D(CEntity* pEntity, float Margin)
{
    if (pEntity->GetPosition().x < MinX - Margin || pEntity->GetPosition().x > MaxX + Margin || pEntity->GetPosition().y < MinY - Margin ||
        pEntity->GetPosition().y > MaxY + Margin || pEntity->GetPosition().z < BaseZ - Margin || pEntity->GetPosition().z > CeilingZ + Margin)
        return false;

    int16 ColSphere;
    CColModel* pColModel = &pEntity->GetColModel();
    CCollisionData* pColData = pColModel->GetCollisionData();
    CVector Center;

    if (pColData)
    {
        for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
        {
            Center = pEntity->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

            if (!IsPointInsideGarage(Center, Margin - pColData->GetSphere(ColSphere).m_fRadius))
                return false;
        }
    }
    return true;
}

bool CGarage::IsEntityEntirelyOutside(CEntity* pEntity, float Margin)
{
    if (pEntity->GetPosition().x > MinX - Margin && pEntity->GetPosition().x < MaxX + Margin && pEntity->GetPosition().y > MinY - Margin &&
        pEntity->GetPosition().y < MaxY + Margin)
        return false;

    int16 ColSphere;
    CColModel* pColModel = &pEntity->GetColModel();
    CCollisionData* pColData = pColModel->GetCollisionData();
    CVector Center;

    if (pColData)
    {
        for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
        {
            Center = pEntity->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

            if (IsPointInsideGarage(Center, Margin + pColData->GetSphere(ColSphere).m_fRadius))
                return false;
        }
    }
    return true;
}

bool CGarage::IsPlayerOutsideGarage(float Margin)
{
    if (FindPlayerVehicle())
    {
        return IsEntityEntirelyOutside(FindPlayerVehicle(), Margin);
    }
    else
    {
        return IsEntityEntirelyOutside(FindPlayerPed(), Margin);
    }
}

bool CGarage::IsEntityTouching3D(CEntity* pEntity)
{
    float Radius = pEntity->GetBoundRadius();

    if (pEntity->GetPosition().x < MinX - Radius || pEntity->GetPosition().x > MaxX + Radius || pEntity->GetPosition().y < MinY - Radius ||
        pEntity->GetPosition().y > MaxY + Radius || pEntity->GetPosition().z < BaseZ - Radius || pEntity->GetPosition().z > CeilingZ + Radius)
        return false;

    int32 ColSphere;
    CColModel* pColModel = &pEntity->GetColModel();
    CCollisionData* pColData = pColModel->GetCollisionData();
    CVector Center;

    for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
    {
        Center = pEntity->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

        if (IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
            return true;
    }
    return false;
}

bool CGarage::IsAnyOtherCarTouchingGarage(CVehicle* pException)
{
    CVehiclePool& pool = CPools::GetVehiclePool();
    CVehicle* pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && pVehicle != pException && pVehicle->GetStatus() != STATUS_WRECKED)
        {
            if (IsEntityTouching3D(pVehicle))
            {
                int32 ColSphere;
                CColModel* pColModel = &pVehicle->GetColModel();
                CCollisionData* pColData = pColModel->GetCollisionData();
                CVector Center;

                for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                {
                    Center = pVehicle->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                    if (IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
                        return true;
                }
            }
        }
    }
    return false;
}

void CGarage::ThrowCarsNearDoorOutOfGarage(CVehicle* pException)
{
    CVehiclePool& pool = CPools::GetVehiclePool();
    CVehicle* pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && pVehicle != pException)
        {
            if (IsEntityTouching3D(pVehicle))
            {
                int32 ColSphere;
                CColModel* pColModel = &pVehicle->GetColModel();
                CCollisionData* pColData = pColModel->GetCollisionData();
                CVector Center;

                for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                {
                    Center = pVehicle->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                    if (!IsPointInsideGarage(Center, 0.0f))
                    {
                        CVector Diff;

                        Diff.x = pVehicle->GetPosition().x - (MinX + MaxX) * 0.5f;
                        Diff.y = pVehicle->GetPosition().y - (MinY + MaxY) * 0.5f;
                        Diff.z = 0.0f;
                        Diff.Normalise();
                        pVehicle->SetMoveSpeed(pVehicle->GetMoveSpeed() + Diff * GARAGE_THROW_OUT_ACCEL * CTimer::GetTimeStep());
                        ColSphere = pColData->GetNoOfSpheres();
                    }
                }
            }
        }
    }
}

bool CGarage::IsAnyCarBlockingDoor()
{
    CVehiclePool& pool = CPools::GetVehiclePool();
    CVehicle* pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && IsEntityTouching3D(pVehicle))
        {
            CColModel* pColModel = &pVehicle->GetColModel();
            CCollisionData* pColData = pColModel->GetCollisionData();

            for (int32 ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
            {
                CVector Center = pVehicle->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                if (!IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
                    return true;
            }
        }
    }
    return false;
}

int32 CGarage::CountCarsWithCenterPointWithinGarage(CEntity* pException)
{
    CVehiclePool& pool = CPools::GetVehiclePool();
    CVehicle* pVehicle;
    int32 i = pool.GetSize();
    int32 Result = 0;
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && pVehicle != pException && IsPointInsideGarage(pVehicle->GetPosition()))
            Result++;
    }
    return Result;
}

int32 CGarage::FindMaxNumStoredCarsForGarage()
{
    if (Type == GARAGE_HIDEOUT_ONE)
        return HIDEOUT_ONE_MAX_CARS;
    return HIDEOUT_MAX_CARS;
}

void CGarages::PrintMessages()
{
    if (CTimer::GetTimeInMilliseconds() >= MessageStartTime && CTimer::GetTimeInMilliseconds() < MessageEndTime)
    {
        char* pString;

        CFont::SetScale(ScreenSizeX(GARAGE_MESSAGE_SCALE_X), ScreenSizeY(GARAGE_MESSAGE_SCALE_Y));
        CFont::SetProportional(true);
        CFont::SetBackground(false, false);
        CFont::SetCentreSize(ScreenSizeX(DEFAULT_SCREEN_WIDTH - GARAGE_MESSAGE_SIDE_MARGIN));
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));

        if (MessageNumberInString2 >= 0)
        {
            pString = TheText.Get(MessageIDString);
            CMessages::InsertNumberInString(pString, MessageNumberInString, MessageNumberInString2, -1, -1, -1, -1, gGxtString);
            CFont::PrintString(RsGlobal.screenWidth / 2, ScreenTop(GARAGE_MESSAGE_Y), gGxtString);
        }
        else if (MessageNumberInString >= 0)
        {
            pString = TheText.Get(MessageIDString);
            CMessages::InsertNumberInString(pString, MessageNumberInString, -1, -1, -1, -1, -1, gGxtString);
            CFont::PrintString(RsGlobal.screenWidth / 2, ScreenTop(GARAGE_MESSAGE_Y), gGxtString);
        }
        else
        {
            pString = TheText.Get(MessageIDString);
            CFont::PrintString(RsGlobal.screenWidth / 2, ScreenTop(GARAGE_MESSAGE_Y), pString);
        }
    }
    else
    {
        MessageIDString[0] = '\0';
    }
}

void CGarage::BuildRotatedDoorMatrix(CEntity* pDoor, float RotationAmount)
{
    float Rotation = RotationAmount * -HALFPI;
    float SinRot = CMaths::Sin(Rotation);
    float CosRot = CMaths::Cos(Rotation);

    CVector UpVector(-SinRot * pDoor->GetMatrix().yy, SinRot * pDoor->GetMatrix().xy, CosRot);
    CVector SideVector = CrossProduct(pDoor->GetMatrix().GetForward(), UpVector);

    pDoor->GetMatrix().xx = SideVector.x;
    pDoor->GetMatrix().yx = SideVector.y;
    pDoor->GetMatrix().zx = SideVector.z;
    pDoor->GetMatrix().xz = UpVector.x;
    pDoor->GetMatrix().yz = UpVector.y;
    pDoor->GetMatrix().zz = UpVector.z;
}

void CGarages::TriggerMessage(const char* pMessageID, int16 NumberInString, uint16 Duration, int16 NumberInString2)
{
    if (strcmp(pMessageID, MessageIDString) == 0 && CTimer::GetTimeInMilliseconds() >= MessageStartTime && CTimer::GetTimeInMilliseconds() <= MessageEndTime)
    {
        if (CTimer::GetTimeInMilliseconds() - MessageStartTime > GARAGE_MESSAGE_REPEAT_AGE)
        {
            MessageStartTime = CTimer::GetTimeInMilliseconds() - GARAGE_MESSAGE_REPEAT_AGE;
            MessageEndTime = MessageStartTime + Duration;
            MessageNumberInString = NumberInString;
            MessageNumberInString2 = NumberInString2;
        }
    }
    else
    {
        StrCopy(MessageIDString, pMessageID);
        MessageStartTime = CTimer::GetTimeInMilliseconds();
        MessageEndTime = CTimer::GetTimeInMilliseconds() + Duration;
        MessageNumberInString = NumberInString;
        MessageNumberInString2 = NumberInString2;
    }
}

void CGarages::DeActivateGarage(int16 NumGarage)
{
    aGarages[NumGarage].Flags.bDeActivated = true;
}

void CGarages::ActivateGarage(int16 NumGarage)
{
    CGarage* pGarage = &aGarages[NumGarage];

    pGarage->Flags.bDeActivated = false;
}

bool CGarages::IsGarageOpen(int16 NumGarage)
{
    CGarage* pGarage = &aGarages[NumGarage];

    if (pGarage->GetState() == CGarage::GSTATE_OPEN || pGarage->GetState() == CGarage::GSTATE_OPENEDWAITINGTOBEREACTIVATED)
    {
        return true;
    }
    return false;
}

bool CGarages::IsGarageClosed(int16 NumGarage)
{
    CGarage* pGarage = &aGarages[NumGarage];

    if (pGarage->GetState() == CGarage::GSTATE_CLOSED)
    {
        return true;
    }
    return false;
}

void CGarage::OpenThisGarage()
{
    if (State == GSTATE_CLOSED || State == GSTATE_CLOSING || State == GSTATE_MISSIONCOMPLETED)
    {
        SetState(GSTATE_OPENING);
    }
}

void CGarage::CloseThisGarage()
{
    if (State == GSTATE_OPEN || State == GSTATE_OPENING)
    {
        SetState(GSTATE_CLOSING);
    }
}

float CGarage::CalcDistToGarageRectangleSquared(float X, float Y)
{
    float DistX, DistY;

    if (X < MinX)
        DistX = X - MinX;
    else if (X > MaxX)
        DistX = X - MaxX;
    else
        DistX = 0.0f;

    if (Y < MinY)
        DistY = Y - MinY;
    else if (Y > MaxY)
        DistY = Y - MaxY;
    else
        DistY = 0.0f;

    return DistX * DistX + DistY * DistY;
}

bool CGarages::IsPointInAGarageCameraZone(CVector Coors)
{
    int32 Index;

    for (Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        if (aGarages[Index].Type != CGarage::GARAGE_NONE && aGarages[Index].IsPointInsideGarage(Coors, GARAGE_CAMERA_ZONE_MARGIN))
            return true;
    }
    return false;
}

bool CGarages::CameraShouldBeOutside()
{
    return bCamShouldBeOutside;
}

void CGarages::GivePlayerDetonator()
{
    CPlayerPed* pPlayerPed = FindPlayerPed();
    int32 slot = CWeaponInfo::GetWeaponInfo(WEAPONTYPE_DETONATOR, WEAPONSKILL_STD)->m_nWeaponSlot;

    pPlayerPed->GiveWeapon(WEAPONTYPE_DETONATOR, 1, true);
    pPlayerPed->m_WeaponSlots[slot].m_eState = WEAPONSTATE_READY;
    pPlayerPed->GetPlayerData()->m_nChosenWeapon = slot;

    if (pPlayerPed->m_eStoredWeapon != WEAPONTYPE_UNIDENTIFIED)
        pPlayerPed->m_eStoredWeapon = WEAPONTYPE_DETONATOR;
}

float CGarages::FindDoorHeightForMI(uint32 MI)
{
    return CModelInfo::GetColModel(MI).GetBoundBox().m_vecMax.z - CModelInfo::GetModelInfo(MI)->GetColModel().GetBoundBox().m_vecMin.z - GARAGE_DOOR_HEIGHT_MARGIN;
}

void CGarage::TidyUpGarage()
{
    CVehiclePool& pool = CPools::GetVehiclePool();
    CVehicle* pVeh;
    int32 i = pool.GetSize();

    while (--i)
    {
        pVeh = pool.GetSlot(i);
        if (pVeh && (pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR || pVeh->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
        {
            if (IsPointInsideGarage(pVeh->GetPosition()))
            {
                if (pVeh->GetStatus() == STATUS_WRECKED || pVeh->GetMatrix().GetUp().z < GARAGE_TIDY_UPSIDE_DOWN_UP_Z)
                {
                    CWorld::Remove(pVeh);
                    delete pVeh;
                }
            }
        }
    }
}

void CGarage::TidyUpGarageClose()
{
    CVehiclePool& pool = CPools::GetVehiclePool();
    CVehicle* pVeh;
    int32 i = pool.GetSize();
    int32 ColSphere;
    CVector Center;
    bool bRemove;

    while (--i)
    {
        pVeh = pool.GetSlot(i);
        if (pVeh && (pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR || pVeh->GetBaseVehicleType() == VEHICLE_TYPE_BIKE) && pVeh->GetStatus() == STATUS_WRECKED)
        {
            if (IsEntityTouching3D(pVeh))
            {
                bRemove = false;

                if (State != GSTATE_CLOSED)
                {
                    CColModel* pColModel = &pVeh->GetColModel();
                    CCollisionData* pColData = pColModel->GetCollisionData();

                    for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                    {
                        Center = pVeh->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                        if (!IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
                            bRemove = true;
                    }
                }
                else
                {
                    bRemove = true;
                }

                if (bRemove)
                {
                    CWorld::Remove(pVeh);
                    delete pVeh;
                    continue;
                }
            }
        }
    }
}

void CGarages::PlayerArrestedOrDied()
{
    int32 Index;
    // unused
    static uint32 GarageToBeTidied;

    for (Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        if (aGarages[Index].Type != CGarage::GARAGE_NONE)
            aGarages[Index].PlayerArrestedOrDied();
    }

    MessageStartTime = MessageEndTime = 0;
}

void CGarage::PlayerArrestedOrDied()
{
    switch (Type)
    {
        case GARAGE_BOMBSHOP1:
        case GARAGE_BOMBSHOP2:
        case GARAGE_BOMBSHOP3:
        case GARAGE_RESPRAY:
            switch (State)
            {
                case GSTATE_CLOSED:
                case GSTATE_CLOSING:
                case GSTATE_OPENING:
                    SetState(GSTATE_OPENING);
                    break;
            }
            break;
        case GARAGE_HIDEOUT_ONE:
        case GARAGE_HIDEOUT_TWO:
        case GARAGE_HIDEOUT_THREE:
        case GARAGE_HIDEOUT_FOUR:
        case GARAGE_HIDEOUT_FIVE:
        case GARAGE_HIDEOUT_SIX:
        case GARAGE_HIDEOUT_SEVEN:
        case GARAGE_HIDEOUT_EIGHT:
        case GARAGE_HIDEOUT_NINE:
        case GARAGE_HIDEOUT_TEN:
        case GARAGE_HIDEOUT_ELEVEN:
        case GARAGE_HIDEOUT_TWELVE:
        case GARAGE_HIDEOUT_THIRTEEN:
        case GARAGE_HIDEOUT_FOURTEEN:
        case GARAGE_HIDEOUT_FIFTEEN:
        case GARAGE_HIDEOUT_SIXTEEN:
        case GARAGE_HIDEOUT_SEVENTEEN:
        case GARAGE_HIDEOUT_EIGHTEEN:
        case GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE:
        case GARAGE_POLICE_IMPOUND_LA:
        case GARAGE_POLICE_IMPOUND_SF:
        case GARAGE_POLICE_IMPOUND_LV:
        case GARAGE_OPEN_FOR_LOW_RIDERS:
        case GARAGE_OPEN_FOR_STREET_RACERS:
        case GARAGE_OPEN_FOR_NORMAL_CARS:
            switch (GetState())
            {
                case GSTATE_OPEN:
                case GSTATE_CLOSING:
                case GSTATE_OPENING:
                    SetState(GSTATE_CLOSING);
                    break;
            }
            break;
    }
}

// only snaps the doors shut, no cars are stored or removed
void CGarages::CloseHideOutGaragesBeforeSave()
{
    for (int32 Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        switch (aGarages[Index].Type)
        {
            case CGarage::GARAGE_HIDEOUT_ONE:
            case CGarage::GARAGE_HIDEOUT_TWO:
            case CGarage::GARAGE_HIDEOUT_THREE:
            case CGarage::GARAGE_HIDEOUT_FOUR:
            case CGarage::GARAGE_HIDEOUT_FIVE:
            case CGarage::GARAGE_HIDEOUT_SIX:
            case CGarage::GARAGE_HIDEOUT_SEVEN:
            case CGarage::GARAGE_HIDEOUT_EIGHT:
            case CGarage::GARAGE_HIDEOUT_NINE:
            case CGarage::GARAGE_HIDEOUT_TEN:
            case CGarage::GARAGE_HIDEOUT_ELEVEN:
            case CGarage::GARAGE_HIDEOUT_TWELVE:
            case CGarage::GARAGE_HIDEOUT_THIRTEEN:
            case CGarage::GARAGE_HIDEOUT_FOURTEEN:
            case CGarage::GARAGE_HIDEOUT_FIFTEEN:
            case CGarage::GARAGE_HIDEOUT_SIXTEEN:
            case CGarage::GARAGE_HIDEOUT_EIGHTEEN:
                if (aGarages[Index].GetState() != CGarage::GSTATE_CLOSED)
                {
                    aGarages[Index].SetState(CGarage::GSTATE_CLOSED);
                    aGarages[Index].Openness = 0.0f;
                }
                break;
        }
    }
}

void CGarage::FindDoorsWithGarage(CObject** ppDoor1, CObject** ppDoor2)
{
    *ppDoor1 = *ppDoor2 = NULL;

    int8 OurIndex = this - CGarages::aGarages;

    float Dist1 = 99999.9f;
    float Dist2 = 99999.9f;
    CVector TestCoors = CVector(BaseX, BaseY, BaseZ);
    TestCoors += CVector(Delta1X, Delta1Y, 0.0f) * (0.5f * Delta1Length);
    TestCoors += CVector(Delta2X, Delta2Y, 0.0f) * (0.5f * Delta2Length);

    CObjectPool& ObjectPool = CPools::GetObjectPool();
    CObject* pObj;
    int32 i = ObjectPool.GetSize();

    while (i--)
    {
        pObj = ObjectPool.GetSlot(i);

        if (pObj && pObj->m_Garage == OurIndex)
        {
            float Dist = (TestCoors - pObj->GetPosition()).Magnitude2D();

            if (*ppDoor1)
            {
                if (Dist < Dist1)
                {
                    *ppDoor2 = *ppDoor1;
                    Dist2 = Dist1;
                    *ppDoor1 = pObj;
                    Dist1 = Dist;
                }
                else if (*ppDoor2 == NULL || Dist < Dist2)
                {
                    *ppDoor2 = pObj;
                    Dist2 = Dist;
                }
            }
            else
            {
                *ppDoor1 = pObj;
                Dist1 = Dist;
            }
        }
    }
}

bool CGarage::IsPointInsideGarage(CVector Point)
{
    float DotProd;

    if (Point.z < BaseZ)
        return false;
    if (Point.z > CeilingZ)
        return false;

    DotProd = (Point.x - BaseX) * Delta1X + (Point.y - BaseY) * Delta1Y;
    if (DotProd < 0.0f)
        return false;
    if (DotProd > Delta1Length)
        return false;

    DotProd = (Point.x - BaseX) * Delta2X + (Point.y - BaseY) * Delta2Y;
    if (DotProd < 0.0f)
        return false;
    if (DotProd > Delta2Length)
        return false;

    return true;
}

bool CGarage::IsPointInsideGarage(CVector Point, float Margin)
{
    float DotProd;

    if (Point.z < BaseZ - Margin)
        return false;
    if (Point.z > CeilingZ + Margin)
        return false;

    DotProd = (Point.x - BaseX) * Delta1X + (Point.y - BaseY) * Delta1Y;
    if (DotProd < -Margin)
        return false;
    if (DotProd > Delta1Length + Margin)
        return false;

    DotProd = (Point.x - BaseX) * Delta2X + (Point.y - BaseY) * Delta2Y;
    if (DotProd < -Margin)
        return false;
    if (DotProd > Delta2Length + Margin)
        return false;

    return true;
}

bool CGarages::IsPointWithinAnyGarage(CVector& Point)
{
    int32 Garage;

    for (Garage = 0; Garage < MAX_NUM_GARAGES; Garage++)
    {
        switch (aGarages[Garage].Type)
        {
            case CGarage::GARAGE_NONE:
                break;
            default:
                if (aGarages[Garage].IsPointInsideGarage(Point))
                    return true;
                break;
        }
    }
    return false;
}

int32 CGarages::FindGarageForObject(CObject* pObject)
{
    float ClosestDist = 99999.9f;
    int32 ClosestGarage = -1;

    for (int32 G = 0; (uint32)G < NumGarages; G++)
    {
        if (aGarages[G].IsPointInsideGarage(pObject->GetPosition(), GARAGE_DOOR_SEARCH_MARGIN))
        {
            CVector GarageCenter = CVector(aGarages[G].BaseX, aGarages[G].BaseY, aGarages[G].BaseZ);
            GarageCenter += CVector(aGarages[G].Delta1X, aGarages[G].Delta1Y, 0.0f) * (aGarages[G].Delta1Length * 0.5f);
            GarageCenter += CVector(aGarages[G].Delta2X, aGarages[G].Delta2Y, 0.0f) * (aGarages[G].Delta2Length * 0.5f);

            float Dist = (pObject->GetPosition() - GarageCenter).Magnitude();

            if (Dist < ClosestDist)
            {
                ClosestDist = Dist;
                ClosestGarage = G;
            }
        }
    }
    return ClosestGarage;
}

void CObject::ProcessGarageDoorBehaviour()
{
    // a server's object with a garage door's model has no dummy, and isn't a garage's door
    if (m_pRelatedDummy == NULL)
        return;

    if (m_Garage < 0)
    {
        m_Garage = CGarages::FindGarageForObject(this);
    }

    if (m_Garage >= 0)
    {
        CVector BaseCoors = m_pRelatedDummy->GetPosition();
        float DoorHeight = CGarages::FindDoorHeightForMI(GetModelIndex());

        if (CGarages::aGarages[m_Garage].Flags.bRotatyDoor)
        {
            GetMatrix().tz = DoorHeight * CGarages::aGarages[m_Garage].Openness * GARAGE_ROTATING_DOOR_RISE + BaseCoors.z;

            float Angle = CGarages::aGarages[m_Garage].Openness;
            if (CGarages::aGarages[m_Garage].Flags.bInvertRotation)
                Angle = -Angle;
            CGarage::BuildRotatedDoorMatrix(this, Angle);
        }
        else if (CGarages::aGarages[m_Garage].Type == CGarage::GARAGE_HIDEOUT_SEVENTEEN)
        {
            GetMatrix().tz = BaseCoors.z - CGarages::aGarages[m_Garage].Openness * DoorHeight;
        }
        else if (CGarages::aGarages[m_Garage].Type == CGarage::GARAGE_HIDEOUT_EIGHTEEN)
        {
            GetMatrix().tx = BaseCoors.x + CGarages::aGarages[m_Garage].Openness * GetMatrix().xx * -GARAGE_SLIDING_DOOR_DISTANCE;
        }
        else
        {
            GetMatrix().tz = DoorHeight * CGarages::aGarages[m_Garage].Openness / GARAGE_DOOR_RISE_DIVISOR + BaseCoors.z;
        }

        m_nFlags.bUsesCollision = CGarages::aGarages[m_Garage].Flags.bShouldDoorsHaveCollision;

        UpdateRwMatrix();
        UpdateRwFrame();
    }
}

bool CGarages::IsModelIndexADoor(int32 MI)
{
    if (MI >= 0)
    {
        CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(MI);
        if (pModelInfo)
        {
            if (pModelInfo->AsAtomicModelInfoPtr() && pModelInfo->AsAtomicModelInfoPtr()->GetIsGarageDoor())
                return true;
        }
    }
    return false;
}

void CGarages::AllRespraysCloseOrOpen(bool bOpen)
{
    for (int32 Garage = 0; (uint32)Garage < NumGarages; Garage++)
    {
        if (aGarages[Garage].Type == CGarage::GARAGE_RESPRAY)
        {
            if (bOpen)
                aGarages[Garage].State = CGarage::GSTATE_OPEN;
            else
                aGarages[Garage].State = CGarage::GSTATE_CLOSED;
        }
    }
}
