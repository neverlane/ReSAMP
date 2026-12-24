#include "../ModelInfo/HierarchyIds.h"
#include "../ModelInfo/ModelUtil.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Renderer/CustomCarPlateMgr.h"
#include "../World/World.h"
#include "Automobile.h"
#include "Bike.h"
#include "Bmx.h"
#include "Boat.h"
#include "Heli.h"
#include "MonsterTruck.h"
#include "Planes.h"
#include "QuadBike.h"
#include "Trailer.h"
#include "Train.h"
#include "Vehicle.h"

#include <string.h>

#define VEHICLE_CREATE_LIFT 0.25f

// was CCarCtrl's: a new vehicle of the model's class
CVehicle* CVehicle::GetNewVehicleDependingOnCarModel(int32 CarModel, uint8 CreatedBy)
{
    CVehicle* pNewVehicle;

    switch (((CVehicleModelInfo*)CModelInfo::GetModelInfo(CarModel))->GetVehicleClass())
    {
        case VEHICLE_TYPE_BOAT:
            pNewVehicle = new CBoat(CarModel, CreatedBy);
            break;
        case VEHICLE_TYPE_TRAIN:
            pNewVehicle = new CTrain(CarModel, CreatedBy);
            break;
        case VEHICLE_TYPE_BIKE:
            pNewVehicle = new CBike(CarModel, CreatedBy);
            ((CBike*)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_BMX:
            pNewVehicle = new CBmx(CarModel, CreatedBy);
            ((CBike*)pNewVehicle)->m_nBikeFlags.bOnSideStand = true;
            break;
        case VEHICLE_TYPE_MONSTERTRUCK:
            pNewVehicle = new CMonsterTruck(CarModel, CreatedBy);
            break;
        case VEHICLE_TYPE_QUADBIKE:
            pNewVehicle = new CQuadBike(CarModel, CreatedBy);
            break;
        case VEHICLE_TYPE_HELI:
            pNewVehicle = new CHeli(CarModel, CreatedBy);
            break;
        case VEHICLE_TYPE_PLANE:
            pNewVehicle = new CPlane(CarModel, CreatedBy);
            break;
        case VEHICLE_TYPE_TRAILER:
            pNewVehicle = new CTrailer(CarModel, CreatedBy);
            break;
        default:
            pNewVehicle = new CAutomobile(CarModel, CreatedBy, true);
            break;
    }
    return pNewVehicle;
}

// was CCarCtrl's: every sa-mp vehicle is made here, locked and abandoned
CVehicle* CVehicle::CreateCarForScript(int32 ModelIndex, CVector vecPosition, bool bAddToMissionCleanup)
{
    CBoat* pNewBoat;
    CVehicle* pNewVehicle;

    if (CModelInfo::IsVehicleOfType(ModelIndex, VEHICLE_TYPE_BOAT))
    {
        pNewBoat = new CBoat(ModelIndex, MISSION_VEHICLE);

        if (vecPosition.z <= SCRIPT_FIND_GROUND_Z)
        {
            vecPosition.z = CWorld::FindGroundZForCoord(vecPosition.x, vecPosition.y);
        }

        vecPosition.z += pNewBoat->GetDistanceFromCentreOfMassToBaseOfModel();

        pNewBoat->SetPosition(vecPosition);

        CWorld::ClearSpaceForMissionEntity(vecPosition, pNewBoat);

        pNewBoat->SetStatus(STATUS_ABANDONED);
        pNewBoat->m_nVehicleFlags.bIsLocked = true;
        pNewBoat->m_nVehicleFlags.bEngineOn = false;

        if (bAddToMissionCleanup)
        {
            pNewBoat->m_nFlags.bIsStaticWaitingForCollision = true;
        }

        pNewBoat->DriverlessControl.bWaitForValidNodes = true;

        CWorld::Add(pNewBoat);

        return pNewBoat;
    }
    else
    {
        pNewVehicle = GetNewVehicleDependingOnCarModel(ModelIndex, MISSION_VEHICLE);

        if (vecPosition.z <= SCRIPT_FIND_GROUND_Z)
        {
            vecPosition.z = CWorld::FindGroundZForCoord(vecPosition.x, vecPosition.y);
        }

        vecPosition.z += pNewVehicle->GetDistanceFromCentreOfMassToBaseOfModel();

        pNewVehicle->SetPosition(vecPosition);

        if (!bAddToMissionCleanup)
        {
            switch (pNewVehicle->GetBaseVehicleType())
            {
                case VEHICLE_TYPE_CAR:
                    ((CAutomobile*)pNewVehicle)->PlaceOnRoadProperly();
                    break;
                case VEHICLE_TYPE_BIKE:
                    ((CBike*)pNewVehicle)->PlaceOnRoadProperly();
                    break;
                default:
                    break;
            }
        }

        if (pNewVehicle->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            ((CTrain*)pNewVehicle)->m_nTrainFlags.bDerailed = true;
        }

        CWorld::ClearSpaceForMissionEntity(vecPosition, pNewVehicle);

        pNewVehicle->SetStatus(STATUS_ABANDONED);
        pNewVehicle->m_nVehicleFlags.bIsLocked = true;

        pNewVehicle->m_nVehicleFlags.bEngineOn = false;
        pNewVehicle->m_nVehicleFlags.bHasBeenOwnedByPlayer = true;

        if (bAddToMissionCleanup)
        {
            pNewVehicle->m_nFlags.bIsStaticWaitingForCollision = true;
        }

        CWorld::Add(pNewVehicle);

        if (pNewVehicle->GetVehicleType() != VEHICLE_TYPE_HELI && pNewVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE && pNewVehicle->GetVehicleType() != VEHICLE_TYPE_TRAIN)
        {
            pNewVehicle->DriverlessControl.bWaitForValidNodes = true;
        }

        return pNewVehicle;
    }
}

// was CCarCtrl's
void CVehicle::SetCoordsOfScriptCar(float NewX, float NewY, float NewZ, bool bClearCarOrientation, bool bAddOffset)
{
    if (NewZ <= SCRIPT_FIND_GROUND_Z)
    {
        NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
    }

    if (bAddOffset)
    {
        NewZ += GetDistanceFromCentreOfMassToBaseOfModel();
    }

    SetIsStatic(false);

    if (GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
    {
        Teleport(CVector(NewX, NewY, NewZ), bClearCarOrientation);

        CWorld::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), this);
    }
    else
    {
        Teleport(CVector(NewX, NewY, NewZ), bClearCarOrientation);

        switch (GetBaseVehicleType())
        {
            case VEHICLE_TYPE_CAR:
                ((CAutomobile*)this)->PlaceOnRoadProperly();
                break;

            case VEHICLE_TYPE_BIKE:
                ((CBike*)this)->PlaceOnRoadProperly();
                break;

            case VEHICLE_TYPE_TRAILER:
                ((CAutomobile*)this)->PlaceOnRoadProperly();
                break;
        }

        CWorld::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), this);
    }
    DriverlessControl.TempAction = CDriverlessControl::TEMPACT_NONE;
}

// sa-mp's CVehicle ctor: COMMAND_CREATE_CAR and the script setup that follows it
CVehicle* CVehicle::CreateScriptVehicle(int iModel, const CVector& vecPos, float fRotation)
{
    CVector pos = vecPos;
    CVehicle* pVehicle = CreateCarForScript(iModel, pos, false);
    if (pVehicle)
    {
        // set_car_heading
        pVehicle->SetHeading(fRotation * 3.14159265f / 180.0f);
        pVehicle->UpdateRwMatrix();
        pVehicle->m_eDoorLockState = CARLOCK_UNLOCKED;
        pVehicle->nBodyDirtLevel = 0.0f;
        // set_petrol_tank_weakpoint 0, set_car_hydraulics 0, set_can_burst_car_tyres 0
        pVehicle->m_nVehicleFlags.bPetrolTankIsWeakPoint = false;
        pVehicle->hFlagsLocal &= ~HF_HYDRAULICS_INSTALLED;
        pVehicle->m_nVehicleFlags.bTyresDontBurst = true;
        // lifted a little, except bikes and boats
        if (pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE && pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT)
        {
            CVector vecPlace = vecPos;
            vecPlace.z += VEHICLE_CREATE_LIFT;
            pVehicle->SetPosition(vecPlace);
        }
    }
    return pVehicle;
}

// sa-mp's CVehicle ctor for trains: an engine with its carriages, or the next carriage of the last engine
CVehicle* CVehicle::CreateScriptTrain(int iModel, const CVector& vecPos, float fRotation, CVehicle* pLastTrain)
{
    CVehicle* pVehicle = nullptr;
    if (iModel == 569 || iModel == 570)
    {
        // carriages come out of the last engine's chain
        if (pLastTrain)
            pVehicle = ((CTrain*)pLastTrain)->pLinkedToBackward;
    }
    else
    {
        for (int iTrainModel : {538, 570, 537, 569, 449})
        {
            if (!LoadModel(iTrainModel))
                return nullptr;
        }
        uint32 config = iModel == 538 ? 5 : (iModel == 537 ? 3 : 9);
        CTrain* pEngine = nullptr;
        CTrain::CreateMissionTrain(vecPos, fRotation > 180.0f, config, &pEngine, nullptr, -1, -1, true);
        pVehicle = pEngine;
    }
    if (pVehicle)
    {
        if (pVehicle->pDriver)
        {
            CPed* pDriver = pVehicle->pDriver;
            pVehicle->RemoveDriver(false);
            CWorld::RemovePed(pDriver);
        }
    }
    return pVehicle;
}

// sa-mp's CVehicle dtor: occupants out, tow link broken, then deleted (trains through the mission train list)
void CVehicle::DestroyScriptVehicle(CVehicle* pVehicle)
{
    // sa-mp's RemovePassengers: each occupant warped out 2 above the car
    CVector vecOut = pVehicle->GetPosition();
    vecOut.z += 2.0f;
    if (pVehicle->pDriver)
        pVehicle->pDriver->WarpFromVehicle(vecOut);
    for (int i = 0; i < pVehicle->m_nMaxPassengers; i++)
        if (pVehicle->pPassengers[i])
            pVehicle->pPassengers[i]->WarpFromVehicle(vecOut);
    // anything the set out left behind
    for (int i = 0; i < pVehicle->m_nMaxPassengers; i++)
        if (pVehicle->pPassengers[i])
            pVehicle->RemovePassenger(pVehicle->pPassengers[i]);
    if (pVehicle->pDriver)
        pVehicle->RemoveDriver(false);
    if (pVehicle->m_pVehicleBeingTowed || pVehicle->m_pTowingVehicle)
        pVehicle->BreakTowLink();

    int iModel = pVehicle->GetModelIndex();
    if (iModel == 537 || iModel == 538)
    {
        CTrain::RemoveOneMissionTrain((CTrain*)pVehicle);
    }
    else if (iModel != 569 && iModel != 570)
    {
        // delete_car
        CWorld::Remove(pVehicle);
        CWorld::RemoveReferencesToDeletedObject(pVehicle);
        delete pVehicle;
    }
    // carriages go with their engine
}

void CVehicle::ApplyDamageStatus(uint32 dwPanels, uint32 dwDoors, uint8 byteLights, uint8 byteTires)
{
    int type = GetVehicleType();
    if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CAutomobile* pCar = (CAutomobile*)this;
        // as sa-mp (HasDamageModel), only an exact automobile: a plane's Fix marks the doors of MF_NO_DOORS models
        // missing, the hydra's canopy among them, so the zero damage of every create killed the canopy
        if (type == VEHICLE_TYPE_CAR)
        {
            if (dwPanels || dwDoors || byteLights)
            {
                pCar->Damage.m_Panels = dwPanels;
                pCar->Damage.m_Door[0] = (uint8)(dwDoors);
                pCar->Damage.m_Door[1] = (uint8)(dwDoors >> 8);
                pCar->Damage.m_Door[2] = (uint8)(dwDoors >> 16);
                pCar->Damage.m_Door[3] = (uint8)(dwDoors >> 24);
                pCar->Damage.m_Lights = byteLights;
                pCar->SetupDamageAfterLoad();
            }
            else if (pCar->Damage.m_Panels || pCar->Damage.m_Lights || pCar->Damage.m_Door[0] || pCar->Damage.m_Door[1] || pCar->Damage.m_Door[2] || pCar->Damage.m_Door[3])
            {
                pCar->Fix();
            }
        }
    }
    ApplyTireStatus(byteTires);
}

void CVehicle::ApplyTireStatus(uint8 byteTires)
{
    if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CAutomobile* pCar = (CAutomobile*)this;
        // sa-mp tyre bits are rear right first
        pCar->Damage.m_Wheel[3] = byteTires & 1;
        pCar->Damage.m_Wheel[2] = (byteTires >> 1) & 1;
        pCar->Damage.m_Wheel[1] = (byteTires >> 2) & 1;
        pCar->Damage.m_Wheel[0] = (byteTires >> 3) & 1;
    }
    else if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        CBike* pBike = (CBike*)this;
        pBike->m_nWheelStatus[1] = byteTires & 1;
        pBike->m_nWheelStatus[0] = (byteTires >> 1) & 1;
    }
}

void CVehicle::SetDoorsLocked(bool bLocked)
{
    m_eDoorLockState = bLocked ? CARLOCK_LOCKED : CARLOCK_UNLOCKED;
}

// SetVehicleNumberPlate: the plate text on the vehicle's own plate texture
void CVehicle::SetNumberPlateText(const char* szPlate)
{
    CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(GetModelIndex());
    if (!pModelInfo || !pModelInfo->CustomCarPlatingAvailable())
        return;

    // the charset plate holds 8 characters, centred like the game's own
    char szText[CARPLATE_NUM_CHARS + 1];
    memset(szText, ' ', CARPLATE_NUM_CHARS);
    szText[CARPLATE_NUM_CHARS] = 0;
    size_t len = strlen(szPlate);
    if (len > CARPLATE_NUM_CHARS)
        len = CARPLATE_NUM_CHARS;
    memcpy(szText + (CARPLATE_NUM_CHARS - len) / 2, szPlate, len);

    // as CVehicle::CustomCarPlate_TextureCreate, the vehicle's own plate texture swapped in at render
    rw::Texture* pTex = CCustomCarPlateMgr::CreatePlateTexture(szText, m_nPlateDesign);
    if (!pTex)
        return;
    CustomCarPlate_TextureDestroy();
    pCustomPlateTexture = pTex;
}

// SetVehicleParamsEx alarm and siren, 0 / 1 set, anything else leaves it
void CVehicle::SetAlarmParams(uint8 alarm, uint8 siren)
{
    if (alarm <= 1)
    {
        m_nVehicleFlags.bSirenOrAlarm = alarm != 0;
        CarAlarmState = alarm ? 20000 : 0;
    }
    if (siren <= 1)
        m_nVehicleFlags.bSirenOrAlarm = siren != 0;
}

// SetVehicleParamsEx bonnet, boot, doors (8-11) and windows (12-15), 0 / 1 set, anything else leaves it
void CVehicle::SetDoorParams(const uint8 params[16])
{
    // door ratios only do anything on automobiles (CVehicle::OpenDoor is empty)
    if (params[4] <= 1)
        OpenDoor(nullptr, CAR_BONNET, BONNET, params[4] ? 1.0f : 0.0f, false);
    if (params[5] <= 1)
        OpenDoor(nullptr, CAR_BOOT, BOOT, params[5] ? 1.0f : 0.0f, false);
    // driver, passenger, rear left, rear right
    static const int32 doorNodes[4] = {CAR_DOOR_LF, CAR_DOOR_RF, CAR_DOOR_LR, CAR_DOOR_RR};
    for (int i = 0; i < 4; i++)
    {
        if (params[8 + i] <= 1)
            OpenDoor(nullptr, doorNodes[i], (eDoors)(FRONT_LEFT_DOOR + i), params[8 + i] ? 1.0f : 0.0f, false);
        // windows are inverted: 0 is open
        if (params[12 + i] == 0)
            SetWindowOpenFlag((uint8)doorNodes[i]);
        else if (params[12 + i] == 1)
            ClearWindowOpenFlag((uint8)doorNodes[i]);
    }
}

bool CVehicle::IsOccupied()
{
    bool bOccupied = pDriver != nullptr;
    for (int p = 0; p < m_nMaxPassengers; p++)
        bOccupied = bOccupied || pPassengers[p];
    return bOccupied;
}
