#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/RpAnimBlend.h"
#include "../App/Skeleton.h"
#include "../Audio/AudioEngine.h"
#include "../Collision/ColModel.h"
#include "../Core/FileMgr.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Matrix.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Hud.h"
#include "../FrontEnd/Messages.h"
#include "../FrontEnd/OnscreenTimer.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/Text.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/CivilianPed.h"
#include "../Peds/Events/Events.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Tasks/TaskBasic.h"
#include "../Peds/Tasks/TaskCarAccessories.h"
#include "../Peds/Wanted.h"
#include "../Renderer/RwStuff/TxdStore.h"
#include "../Renderer/Sprite2d.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../Vehicles/Boat.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/MonsterTruck.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/QuadBike.h"
#include "../Vehicles/Trailer.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Explosion.h"
#include "../World/2dEffect.h"
#include "../World/Buildings/Building.h"
#include "../World/Camera/Camera.h"
#include "../World/Entity/Entity.h"
#include "../World/Fire.h"
#include "../World/Garages.h"
#include "../World/Objects/Object.h"
#include "../World/PathFind.h"
#include "../World/Pickups.h"
#include "../World/Pools.h"
#include "../World/Scene/Effects/SpecialFX.h"
#include "../World/Streaming/Streaming.h"
#include "../World/World.h"
#include "Commands.h"
#include "Script.h"

#include <string.h>

extern bool gPlayerPedVisible;

void CTheScripts::DrawScriptSpheres()
{
    uint32 loop;

    for (loop = 0; loop < NUM_SCRIPT_SPHERES; loop++)
    {
        if (ScriptSphereArray[loop].bUsed)
        {
            C3dMarkers::PlaceMarkerSet(ScriptSphereArray[loop].UniqueId, MARKER3D_CYLINDER2, ScriptSphereArray[loop].Centre, ScriptSphereArray[loop].Radius, COLMISSIONMARKER.red,
                                       COLMISSIONMARKER.green, COLMISSIONMARKER.blue, BLIP_MARKER_SET_ALPHA, BLIP_MARKER_SET_PERIOD, 0.1f, 0);
        }
    }
}

void CTheScripts::AddToBuildingSwapArray(CBuilding* pBildng, int32 OldModIndx, int32 NewModIndx)
{
    uint16 loop;
    bool Found;

    if (pBildng->GetIplIndex() != 0)
        return;

    loop = 0;
    Found = FALSE;
    while (loop < NUM_BUILDING_SWAPS && !Found)
    {
        if (BuildingSwapArray[loop].pBuilding == pBildng)
            Found = TRUE;
        else
            loop++;
    }

    if (Found)
    {
        if (NewModIndx == BuildingSwapArray[loop].OldModelIndex)
        {
            BuildingSwapArray[loop].pBuilding = NULL;
            BuildingSwapArray[loop].NewModelIndex = -1;
            BuildingSwapArray[loop].OldModelIndex = -1;
        }
        else
        {
            BuildingSwapArray[loop].NewModelIndex = NewModIndx;
        }
    }
    else
    {
        loop = 0;
        while (loop < NUM_BUILDING_SWAPS && !Found)
        {
            if (BuildingSwapArray[loop].pBuilding == NULL)
                Found = TRUE;
            else
                loop++;
        }

        if (Found)
        {
            BuildingSwapArray[loop].pBuilding = pBildng;
            BuildingSwapArray[loop].NewModelIndex = NewModIndx;
            BuildingSwapArray[loop].OldModelIndex = OldModIndx;
        }
    }
}

void CTheScripts::AddToInvisibilitySwapArray(CEntity* pEnt, bool bVisible)
{
    uint16 loop;
    bool Found;

    loop = 0;
    Found = FALSE;
    if (pEnt->GetIplIndex() != 0)
        return;

    while (loop < NUM_INVISIBILITY_SETTINGS && !Found)
    {
        if (InvisibilitySettingArray[loop].pEntity == pEnt)
            Found = TRUE;
        else
            loop++;
    }

    if (Found)
    {
        if (bVisible)
            InvisibilitySettingArray[loop].pEntity = NULL;
    }
    else
    {
        if (bVisible == false)
        {
            loop = 0;
            while (loop < NUM_INVISIBILITY_SETTINGS && !Found)
            {
                if (InvisibilitySettingArray[loop].pEntity == NULL)
                    Found = TRUE;
                else
                    loop++;
            }

            if (Found)
                InvisibilitySettingArray[loop].pEntity = pEnt;
        }
    }
}

int8 CRunningScript::ProcessCommands800To899(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CVehicle* pVehicle;
    CPed *pPed, *pSecondPed;
    CObject* pObj;
    float NewX, NewY, NewZ;
    float MinX, MinY, MinZ;
    float MaxX, MaxY, MaxZ;
    float temp_float;
    int16 NumberOfEnts;
    int32 PickupIndex;
    int16 GarageIndex;
    char GarageName[10];
    char* pString;
    char TextLabel[10];
    CVector TempCoors;
    CVector PlayerPos;
    int32 CarPoolIndex, RandomCarIndex;
    CRGBA tempRGBA;
    float fHeading;
    float TargetRotation, RotationStep;
    float RotationDifference1, RotationDifference2;
    float XDest, YDest, ZDest;
    float XDiff, YDiff, ZDiff;
    float XIncrement, YIncrement, ZIncrement;
    int32 ModelIndex, ArrayIndex;
    bool ObjectHasCollided;
    CVector BBoxVMin, BBoxVMax;
    CMatrix temp_mat;
    CVector Point1, Point2, Point3, Point4;
    int32 PlayerSlot;
    CPlayerInfo* pPlayer;

    switch (CurrCommand)
    {
        case COMMAND_EXPLODE_CHAR_HEAD:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            {
                CPedDamageResponseCalculator damageResponseCalculator(NULL, 1000.0f, WEAPONTYPE_SNIPERRIFLE, PED_SPHERE_HEAD, false);
                CEventDamage event(NULL, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_SNIPERRIFLE, PED_SPHERE_HEAD, 0, false, pPed->m_nPedFlags.bInVehicle);
                if (event.AffectsPed(pPed))
                    damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
                else
                    event.GetDamageResponseData().SetDamageCalculated();
                pPed->GetPedIntelligence()->AddEvent(event, false);
            }
            return 0;
        case COMMAND_ANCHOR_BOAT:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                ((CBoat*)pVehicle)->m_nBoatFlags.bLockedToXY = true;
            else
                ((CBoat*)pVehicle)->m_nBoatFlags.bLockedToXY = false;
            return 0;
        case COMMAND_START_CAR_FIRE:
            CollectParameters(1);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            TempCoors = pVehicle->GetPosition();
            ScriptParams[0] = gFireManager.StartScriptFire(TempCoors, pVehicle, FIRE_DEFAULT_SIZE, true, 0, 1);
            StoreParameters(1);
            return 0;
        case COMMAND_START_CHAR_FIRE:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            TempCoors = pPed->GetPosition();
            ScriptParams[0] = gFireManager.StartScriptFire(TempCoors, pPed, FIRE_DEFAULT_SIZE, true, 0, 1);
            StoreParameters(1);
            return 0;
        case COMMAND_GET_RANDOM_CAR_OF_TYPE_IN_AREA:
            CollectParameters(5);
            CarPoolIndex = CPools::GetVehiclePool().GetSize();
            RandomCarIndex = -1;
            while (CarPoolIndex-- && RandomCarIndex == -1)
            {
                pVehicle = CPools::GetVehiclePool().GetSlot(CarPoolIndex);
                if (pVehicle)
                {
                    if (pVehicle->GetVehicleAppearance() == APR_CAR || pVehicle->GetVehicleAppearance() == APR_BIKE)
                    {
                        if (!pVehicle->GetIsLawEnforcer())
                        {
                            if (((int32)pVehicle->GetModelIndex() == ScriptParams[4] || ScriptParams[4] < 0) && pVehicle->CanBeDeleted())
                            {
                                if (pVehicle->IsWithinArea(*(float*)&ScriptParams[0], *(float*)&ScriptParams[1], *(float*)&ScriptParams[2], *(float*)&ScriptParams[3]))
                                {
                                    RandomCarIndex = CPools::GetVehiclePool().GetIndex(pVehicle);
                                    pVehicle->SetVehicleCreatedBy(MISSION_VEHICLE);
                                    if (IsThisAMissionScript)
                                        CTheScripts::MissionCleanUp.AddEntityToList(RandomCarIndex, CLEANUP_CAR);
                                }
                            }
                        }
                    }
                }
            }
            ScriptParams[0] = RandomCarIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_HAS_RESPRAY_HAPPENED:
            return 0;
        case COMMAND_SET_CAMERA_ZOOM:
            CollectParameters(1);
            if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FOLLOWPED)
                TheCamera.SetZoomValueFollowPedScript(ScriptParams[0]);
            else if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING)
                TheCamera.SetZoomValueCamStringScript(ScriptParams[0]);
            return 0;
        case COMMAND_CREATE_PICKUP_WITH_AMMO:
            CollectParameters(6);
            ModelIndex = ScriptParams[0];
            if (ModelIndex < 0)
            {
                ArrayIndex = -ModelIndex;
                ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
            }
            NewX = *(float*)&ScriptParams[3];
            NewY = *(float*)&ScriptParams[4];
            NewZ = *(float*)&ScriptParams[5];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY) + 0.5f;
            PickupIndex = CPickups::GetActualPickupIndex(CollectNextParameterWithoutIncreasingPC());
            PickupIndex = CPickups::GenerateNewOne(CVector(NewX, NewY, NewZ), ModelIndex, ScriptParams[1], ScriptParams[2], 0, false, NULL);
            ScriptParams[0] = PickupIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_CAR_RAM_CAR:
            return 0;
        case COMMAND_SET_PLAYER_NEVER_GETS_TIRED:
            CollectParameters(2);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            if (ScriptParams[1])
                pPlayer->DoesNotGetTired = true;
            else
                pPlayer->DoesNotGetTired = false;
            return 0;
        case COMMAND_SET_PLAYER_FAST_RELOAD:
            CollectParameters(2);
            pPlayer = &CWorld::Players[ScriptParams[0]];
            if (ScriptParams[1])
                pPlayer->FastReload = true;
            else
                pPlayer->FastReload = false;
            return 0;
        case COMMAND_SET_CHAR_BLEEDING:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->m_nPedFlags.bPedIsBleeding = true;
            else
                pPed->m_nPedFlags.bPedIsBleeding = false;
            return 0;
        case COMMAND_SET_FREE_RESPRAYS:
            CollectParameters(1);
            if (ScriptParams[0])
                CGarages::RespraysAreFree = true;
            else
                CGarages::RespraysAreFree = false;
            return 0;
        case COMMAND_SET_CHAR_VISIBLE:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed == FindPlayerPed())
                gPlayerPedVisible = ScriptParams[1] != 0;
            if (ScriptParams[1])
                pPed->m_nFlags.bIsVisible = true;
            else
                pPed->m_nFlags.bIsVisible = false;
            return 0;
        case COMMAND_SET_CAR_VISIBLE:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pVehicle->m_nFlags.bIsVisible = true;
            else
                pVehicle->m_nFlags.bIsVisible = false;
            return 0;
        case COMMAND_IS_AREA_OCCUPIED:
            CollectParameters(11);
            MinX = *(float*)&ScriptParams[0];
            MinY = *(float*)&ScriptParams[1];
            MinZ = *(float*)&ScriptParams[2];
            MaxX = *(float*)&ScriptParams[3];
            MaxY = *(float*)&ScriptParams[4];
            MaxZ = *(float*)&ScriptParams[5];
            if (MinX > MaxX)
            {
                temp_float = MinX;
                MinX = MaxX;
                MaxX = temp_float;
            }
            if (MinY > MaxY)
            {
                temp_float = MinY;
                MinY = MaxY;
                MaxY = temp_float;
            }
            if (MinZ > MaxZ)
            {
                temp_float = MinZ;
                MinZ = MaxZ;
                MaxZ = temp_float;
            }
            LatestCmpFlagResult = FALSE;
            CWorld::FindObjectsIntersectingCube(CVector(MinX, MinY, MinZ), CVector(MaxX, MaxY, MaxZ), &NumberOfEnts, 2, NULL, ScriptParams[6], ScriptParams[7], ScriptParams[8],
                                                ScriptParams[9], ScriptParams[10]);
            if (NumberOfEnts > 0)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_DISPLAY_TEXT:
            CollectParameters(2);
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtX = *(float*)&ScriptParams[0];
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextAtY = *(float*)&ScriptParams[1];
            strncpy(CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextLabel, TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert1 = -1;
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].NumberToInsert2 = -1;
            if (CTheScripts::NumberOfIntroTextLinesThisFrame < NUM_INTRO_TEXT_LINES)
                CTheScripts::NumberOfIntroTextLinesThisFrame++;
            return 0;
        case COMMAND_SET_TEXT_SCALE:
            CollectParameters(2);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextXScale = *(float*)&ScriptParams[0];
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextYScale = *(float*)&ScriptParams[1];
            return 0;
        case COMMAND_SET_TEXT_COLOUR:
            CollectParameters(4);
            tempRGBA = CRGBA(ScriptParams[0], ScriptParams[1], ScriptParams[2], ScriptParams[3]);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextColor = tempRGBA;
            return 0;
        case COMMAND_SET_TEXT_JUSTIFY:
            CollectParameters(1);
            if (ScriptParams[0])
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextJustify = true;
            else
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextJustify = false;
            return 0;
        case COMMAND_SET_TEXT_CENTRE:
            CollectParameters(1);
            if (ScriptParams[0])
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextCentre = true;
            else
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextCentre = false;
            return 0;
        case COMMAND_SET_TEXT_WRAPX:
            CollectParameters(1);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextWrapX = *(float*)&ScriptParams[0];
            return 0;
        case COMMAND_SET_TEXT_CENTRE_SIZE:
            CollectParameters(1);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextCentreSize = *(float*)&ScriptParams[0];
            return 0;
        case COMMAND_SET_TEXT_BACKGROUND:
            CollectParameters(1);
            if (ScriptParams[0])
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextBackgrnd = true;
            else
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextBackgrnd = false;
            return 0;
        case COMMAND_SET_TEXT_PROPORTIONAL:
            CollectParameters(1);
            if (ScriptParams[0])
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextProportional = true;
            else
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextProportional = false;
            return 0;
        case COMMAND_SET_TEXT_FONT:
            CollectParameters(1);
            CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextFontStyle = ScriptParams[0];
            return 0;
        case COMMAND_ROTATE_OBJECT:
            CollectParameters(4);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            fHeading = RADTODEG(pObj->GetHeading());
            if (fHeading < 0.0f)
                fHeading += 360.0f;
            TargetRotation = *(float*)&ScriptParams[1];
            RotationStep = *(float*)&ScriptParams[2];
            RotationStep *= CTimer::GetTimeStep() * SCRIPT_ROTATE_PER_TIME_STEP;
            LatestCmpFlagResult = FALSE;
            if (fHeading == TargetRotation)
            {
                LatestCmpFlagResult = TRUE;
            }
            else
            {
                RotationDifference1 = TargetRotation - fHeading;
                RotationDifference2 = fHeading - TargetRotation;
                if (RotationDifference1 < 0.0f)
                    RotationDifference1 += 360.0f;
                if (RotationDifference2 < 0.0f)
                    RotationDifference2 += 360.0f;
                if (RotationDifference1 < RotationDifference2)
                {
                    if (RotationDifference1 < RotationStep)
                        fHeading = TargetRotation;
                    else
                        fHeading += RotationStep;
                }
                else
                {
                    if (RotationDifference2 < RotationStep)
                        fHeading = TargetRotation;
                    else
                        fHeading -= RotationStep;
                }
                ObjectHasCollided = FALSE;
                if (ScriptParams[3])
                {
                    TempCoors = pObj->GetPosition();
                    temp_mat.SetRotateZ(DEGTORAD(fHeading));
                    temp_mat.Translate(TempCoors);
                    BBoxVMin = CModelInfo::GetColModel(pObj->GetModelIndex()).GetBoundBox().m_vecMin;
                    BBoxVMax = CModelInfo::GetColModel(pObj->GetModelIndex()).GetBoundBox().m_vecMax;
                    Point1 = CVector(BBoxVMin.x, BBoxVMin.y, BBoxVMin.z);
                    Point2 = CVector(BBoxVMax.x, BBoxVMin.y, BBoxVMax.z);
                    Point3 = CVector(BBoxVMax.x, BBoxVMax.y, BBoxVMin.z);
                    Point4 = CVector(BBoxVMin.x, BBoxVMax.y, BBoxVMax.z);
                    Point1 = temp_mat * Point1;
                    Point2 = temp_mat * Point2;
                    Point3 = temp_mat * Point3;
                    Point4 = temp_mat * Point4;
                    MinX = MIN(Point4.x, MIN(Point3.x, MIN(Point2.x, Point1.x)));
                    MaxX = MAX(Point4.x, MAX(Point3.x, MAX(Point2.x, Point1.x)));
                    MinY = MIN(Point4.y, MIN(Point3.y, MIN(Point2.y, Point1.y)));
                    MaxY = MAX(Point4.y, MAX(Point3.y, MAX(Point2.y, Point1.y)));
                    CWorld::FindObjectsIntersectingAngledCollisionBox(CModelInfo::GetColModel(pObj->GetModelIndex()).GetBoundBox(), temp_mat, TempCoors, MinX, MinY, MaxX, MaxY,
                                                                      &NumberOfEnts, 2, NULL, false, true, true, false, false);
                    if (NumberOfEnts > 0)
                        ObjectHasCollided = TRUE;
                }
                if (ObjectHasCollided)
                {
                    LatestCmpFlagResult = TRUE;
                }
                else
                {
                    pObj->SetHeading(DEGTORAD(fHeading));
                    pObj->UpdateRwMatrix();
                    pObj->UpdateRwFrame();
                    if (fHeading == TargetRotation)
                        LatestCmpFlagResult = TRUE;
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SLIDE_OBJECT:
            CollectParameters(8);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            TempCoors = pObj->GetPosition();
            XDest = *(float*)&ScriptParams[1];
            YDest = *(float*)&ScriptParams[2];
            ZDest = *(float*)&ScriptParams[3];
            if (TempCoors.x == XDest && TempCoors.y == YDest && TempCoors.z == ZDest)
            {
                LatestCmpFlagResult = TRUE;
            }
            else
            {
                XDiff = TempCoors.x - XDest;
                YDiff = TempCoors.y - YDest;
                ZDiff = TempCoors.z - ZDest;
                XIncrement = *(float*)&ScriptParams[4];
                YIncrement = *(float*)&ScriptParams[5];
                ZIncrement = *(float*)&ScriptParams[6];
                XIncrement *= CTimer::GetTimeStep() * SCRIPT_SLIDE_PER_TIME_STEP;
                YIncrement *= CTimer::GetTimeStep() * SCRIPT_SLIDE_PER_TIME_STEP;
                ZIncrement *= CTimer::GetTimeStep() * SCRIPT_SLIDE_PER_TIME_STEP;
                if (XDiff >= 0.0f)
                {
                    if (XDiff > XIncrement)
                        TempCoors.x = TempCoors.x - XIncrement;
                    else
                        TempCoors.x = XDest;
                }
                else
                {
                    XDiff = -XDiff;
                    if (XDiff > XIncrement)
                        TempCoors.x = TempCoors.x + XIncrement;
                    else
                        TempCoors.x = XDest;
                }
                if (YDiff >= 0.0f)
                {
                    if (YDiff > YIncrement)
                        TempCoors.y = TempCoors.y - YIncrement;
                    else
                        TempCoors.y = YDest;
                }
                else
                {
                    YDiff = -YDiff;
                    if (YDiff > YIncrement)
                        TempCoors.y = TempCoors.y + YIncrement;
                    else
                        TempCoors.y = YDest;
                }
                if (ZDiff >= 0.0f)
                {
                    if (ZDiff > ZIncrement)
                        TempCoors.z = TempCoors.z - ZIncrement;
                    else
                        TempCoors.z = ZDest;
                }
                else
                {
                    ZDiff = -ZDiff;
                    if (ZDiff > ZIncrement)
                        TempCoors.z = TempCoors.z + ZIncrement;
                    else
                        TempCoors.z = ZDest;
                }
                ObjectHasCollided = FALSE;
                if (ScriptParams[7])
                {
                    temp_mat = pObj->GetMatrix();
                    temp_mat.tx = TempCoors.x;
                    temp_mat.ty = TempCoors.y;
                    temp_mat.tz = TempCoors.z;
                    BBoxVMin = CModelInfo::GetColModel(pObj->GetModelIndex()).GetBoundBox().m_vecMin;
                    BBoxVMax = CModelInfo::GetColModel(pObj->GetModelIndex()).GetBoundBox().m_vecMax;
                    Point1 = CVector(BBoxVMin.x, BBoxVMin.y, BBoxVMin.z);
                    Point2 = CVector(BBoxVMax.x, BBoxVMin.y, BBoxVMax.z);
                    Point3 = CVector(BBoxVMax.x, BBoxVMax.y, BBoxVMin.z);
                    Point4 = CVector(BBoxVMin.x, BBoxVMax.y, BBoxVMax.z);
                    Point1 = temp_mat * Point1;
                    Point2 = temp_mat * Point2;
                    Point3 = temp_mat * Point3;
                    Point4 = temp_mat * Point4;
                    MinX = MIN(Point4.x, MIN(Point3.x, MIN(Point2.x, Point1.x)));
                    MaxX = MAX(Point4.x, MAX(Point3.x, MAX(Point2.x, Point1.x)));
                    MinY = MIN(Point4.y, MIN(Point3.y, MIN(Point2.y, Point1.y)));
                    MaxY = MAX(Point4.y, MAX(Point3.y, MAX(Point2.y, Point1.y)));
                    CWorld::FindObjectsIntersectingAngledCollisionBox(CModelInfo::GetColModel(pObj->GetModelIndex()).GetBoundBox(), temp_mat, TempCoors, MinX, MinY, MaxX, MaxY,
                                                                      &NumberOfEnts, 2, NULL, false, true, true, false, false);
                    if (NumberOfEnts > 0)
                        ObjectHasCollided = TRUE;
                }
                if (ObjectHasCollided)
                {
                    LatestCmpFlagResult = TRUE;
                }
                else
                {
                    pObj->Teleport(TempCoors, false);
                    if (TempCoors.x == XDest && TempCoors.y == YDest && TempCoors.z == ZDest)
                        LatestCmpFlagResult = TRUE;
                    else
                        LatestCmpFlagResult = FALSE;
                }
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_REMOVE_CHAR_ELEGANTLY:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed && pPed->GetCharCreatedBy() == MISSION_CHAR)
            {
                if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                {
                    CWorld::RemoveThisPed(pPed);
                }
                else
                {
                    pPed->SetCharCreatedBy(RANDOM_CHAR);
                    pPed->m_nPedFlags.bFadeOut = true;
                    CWorld::RemoveReferencesToDeletedObject(pPed);
                }
            }
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.RemoveEntityFromList(ScriptParams[0], CLEANUP_CHAR);
            return 0;
        case COMMAND_SET_CHAR_STAY_IN_SAME_PLACE:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->SetStayInSamePlaceFlag(true);
            else
                pPed->SetStayInSamePlaceFlag(false);
            return 0;
        case COMMAND_IS_EXPLOSION_IN_AREA:
            CollectParameters(7);
            MinX = *(float*)&ScriptParams[1];
            MinY = *(float*)&ScriptParams[2];
            MinZ = *(float*)&ScriptParams[3];
            MaxX = *(float*)&ScriptParams[4];
            MaxY = *(float*)&ScriptParams[5];
            MaxZ = *(float*)&ScriptParams[6];
            if (MinX > MaxX)
            {
                temp_float = MinX;
                MinX = MaxX;
                MaxX = temp_float;
            }
            if (MinY > MaxY)
            {
                temp_float = MinY;
                MinY = MaxY;
                MaxY = temp_float;
            }
            if (MinZ > MaxZ)
            {
                temp_float = MinZ;
                MinZ = MaxZ;
                MaxZ = temp_float;
            }
            LatestCmpFlagResult = FALSE;
            if (CExplosion::TestForExplosionInArea(ScriptParams[0], MinX, MaxX, MinY, MaxY, MinZ, MaxZ))
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_PLACE_OBJECT_RELATIVE_TO_CAR:
            CollectParameters(5);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);
            CPhysical::PlacePhysicalRelativeToOtherPhysical(pVehicle, pObj, CVector(*(float*)&ScriptParams[2], *(float*)&ScriptParams[3], *(float*)&ScriptParams[4]));
            return 0;
        case COMMAND_MAKE_OBJECT_TARGETTABLE:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            {
                CPlayerPed* pPlayerPed = CWorld::Players[CWorld::PlayerInFocus].pPed;
                if (ScriptParams[1])
                {
                    pObj->SetObjectTargettable(TRUE);
                }
                else
                {
                    pObj->SetObjectTargettable(FALSE);
                    if (pObj == pPlayerPed->GetWeaponLockOnTarget())
                        pPlayerPed->SetWeaponLockOnTarget(NULL);
                }
            }
            return 0;
        case COMMAND_ADD_ARMOUR_TO_CHAR:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pPed->m_nArmour += ScriptParams[1];
            if (pPed->IsPlayer())
            {
                PlayerSlot = CWorld::FindPlayerSlotWithPedPointer(pPed);
                pPed->m_nArmour = MIN(pPed->m_nArmour, CWorld::Players[PlayerSlot].MaxArmour);
            }
            else
            {
                pPed->m_nArmour = MIN(pPed->m_nArmour, 100.0f);
            }
            pPed->m_nArmour = MAX(pPed->m_nArmour, 0.0f);
            return 0;
        case COMMAND_OPEN_GARAGE:
            ReadTextLabelFromScript(GarageName, SCRIPT_TEXT_LABEL_LENGTH);
            GarageIndex = CGarages::FindGarageIndex(GarageName);
            if (GarageIndex >= 0)
                CGarages::aGarages[GarageIndex].OpenThisGarage();
            return 0;
        case COMMAND_CLOSE_GARAGE:
            ReadTextLabelFromScript(GarageName, SCRIPT_TEXT_LABEL_LENGTH);
            GarageIndex = CGarages::FindGarageIndex(GarageName);
            if (GarageIndex >= 0)
                CGarages::aGarages[GarageIndex].CloseThisGarage();
            return 0;
        case COMMAND_WARP_CHAR_FROM_CAR_TO_COORD:
            CollectParameters(4);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            NewX = *(float*)&ScriptParams[1];
            NewY = *(float*)&ScriptParams[2];
            NewZ = *(float*)&ScriptParams[3];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            pPed->GetPedIntelligence()->FlushImmediately(true);
            NewZ += pPed->GetDistanceFromCentreOfMassToBaseOfModel();
            pPed->Teleport(CVector(NewX, NewY, NewZ), false);
            CWorld::ClearSpaceForMissionEntity(CVector(NewX, NewY, NewZ), pPed);
            return 0;
        case COMMAND_SET_VISIBILITY_OF_CLOSEST_OBJECT_OF_TYPE:
            CollectParameters(6);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            {
                int16 NumOfEntities;
                CEntity* pEntityArray[SCRIPT_MAX_ENTITIES_FOUND];
                CEntity* pClosestObj;
                float ClosestDist;
                CVector ObjPos, DiffVector;
                float Radius;
                uint16 loop;
                float ObjDistance;

                Radius = *(float*)&ScriptParams[3];
                ModelIndex = ScriptParams[4];
                ClosestDist = Radius * 2.0f;
                pClosestObj = NULL;
                if (ModelIndex < 0)
                {
                    ArrayIndex = -ModelIndex;
                    ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
                }
                CWorld::FindObjectsOfTypeInRange(ModelIndex, CVector(NewX, NewY, NewZ), Radius, true, &NumOfEntities, SCRIPT_MAX_ENTITIES_FOUND, pEntityArray, true, false, false,
                                                 true, true);
                if (NumOfEntities == 0)
                    CWorld::FindLodOfTypeInRange(ModelIndex, CVector(NewX, NewY, NewZ), Radius, true, &NumOfEntities, SCRIPT_MAX_ENTITIES_FOUND, pEntityArray);
                for (loop = 0; loop < NumOfEntities; loop++)
                {
                    ObjPos = pEntityArray[loop]->GetPosition();
                    DiffVector = ObjPos - CVector(NewX, NewY, NewZ);
                    ObjDistance = DiffVector.Magnitude();
                    if (ObjDistance < ClosestDist)
                    {
                        ClosestDist = ObjDistance;
                        pClosestObj = pEntityArray[loop];
                    }
                }
                if (pClosestObj)
                {
                    if (ScriptParams[5])
                    {
                        pClosestObj->m_nFlags.bUsesCollision = true;
                        pClosestObj->m_nFlags.bIsVisible = true;
                        CTheScripts::AddToInvisibilitySwapArray(pClosestObj, true);
                    }
                    else
                    {
                        pClosestObj->m_nFlags.bUsesCollision = false;
                        pClosestObj->m_nFlags.bIsVisible = false;
                        CTheScripts::AddToInvisibilitySwapArray(pClosestObj, false);
                    }
                }
            }
            return 0;
        case COMMAND_HAS_CHAR_SPOTTED_CHAR:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            pSecondPed = CPools::GetPedPool().GetAt(ScriptParams[1]);
            LatestCmpFlagResult = FALSE;
            if (pPed->OurPedCanSeeThisEntity(pSecondPed, true))
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_HAS_OBJECT_BEEN_DAMAGED:
            CollectParameters(1);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            LatestCmpFlagResult = FALSE;
            if (pObj->IsObjectDamaged())
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_WARP_CHAR_INTO_CAR:
            CollectParameters(2);
            {
                const int iPedID = ScriptParams[0];
                const int iVehicleID = ScriptParams[1];
                pPed = CPools::GetPedPool().GetAt(iPedID);
                pVehicle = CPools::GetVehiclePool().GetAt(iVehicleID);
                pPed->GetPedIntelligence()->FlushImmediately(false);
                CTaskSimpleCarSetPedInAsDriver task(pVehicle, NULL);
                task.SetIsWarpingPedIntoCar();
                task.ProcessPed(pPed);
            }
            return 0;
        case COMMAND_PRINT_WITH_2_NUMBERS_BIG:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CollectParameters(4);
            CMessages::AddBigMessageWithNumber(pString, ScriptParams[2], ScriptParams[3] - 1, ScriptParams[0], ScriptParams[1], -1, -1, -1, -1);
            return 0;
        case COMMAND_SET_CAMERA_BEHIND_PLAYER:
            TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
            return 0;
        case COMMAND_CREATE_RANDOM_CHAR:
        {
            CollectParameters(3);
            memset(ScriptParams, 0, sizeof(ScriptParams));
            StoreParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_IS_SNIPER_BULLET_IN_AREA:
            return 0;
        case COMMAND_SET_OBJECT_VELOCITY:
            CollectParameters(4);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            NewX = *(float*)&ScriptParams[1];
            NewY = *(float*)&ScriptParams[2];
            NewZ = *(float*)&ScriptParams[3];
            pObj->SetMoveSpeed(NewX / TIMER_STEPS_PER_SECOND, NewY / TIMER_STEPS_PER_SECOND, NewZ / TIMER_STEPS_PER_SECOND);
            return 0;
        case COMMAND_SET_OBJECT_COLLISION:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pObj->m_nFlags.bUsesCollision = true;
            else
                pObj->m_nFlags.bUsesCollision = false;
            return 0;
        case COMMAND_IS_ICECREAM_JINGLE_ON:
            return 0;
    }
    return -1;
}

int32 CTheScripts::GetNewUniqueScriptThingIndex(int32 ArrayIndex, uint8 ArrayToUse)
{
    int32 UniqueId = -1;

    switch (ArrayToUse)
    {
        case SCRIPT_THING_SPHERE:
            if (ScriptSphereArray[ArrayIndex].ReferenceIndex < SCRIPT_THING_MAX_REFERENCE)
                ScriptSphereArray[ArrayIndex].ReferenceIndex++;
            else
                ScriptSphereArray[ArrayIndex].ReferenceIndex = 1;
            UniqueId = (ScriptSphereArray[ArrayIndex].ReferenceIndex << SCRIPT_THING_REFERENCE_SHIFT) | ArrayIndex;
            break;
        case SCRIPT_THING_EFFECT_SYSTEM:
            if (ScriptEffectSystemArray[ArrayIndex].ReferenceIndex < SCRIPT_THING_MAX_REFERENCE)
                ScriptEffectSystemArray[ArrayIndex].ReferenceIndex++;
            else
                ScriptEffectSystemArray[ArrayIndex].ReferenceIndex = 1;
            UniqueId = (ScriptEffectSystemArray[ArrayIndex].ReferenceIndex << SCRIPT_THING_REFERENCE_SHIFT) | ArrayIndex;
            break;
        case SCRIPT_THING_SEARCHLIGHT:
            if (ScriptSearchLightArray[ArrayIndex].ReferenceIndex < SCRIPT_THING_MAX_REFERENCE)
                ScriptSearchLightArray[ArrayIndex].ReferenceIndex++;
            else
                ScriptSearchLightArray[ArrayIndex].ReferenceIndex = 1;
            UniqueId = (ScriptSearchLightArray[ArrayIndex].ReferenceIndex << SCRIPT_THING_REFERENCE_SHIFT) | ArrayIndex;
            break;
        case SCRIPT_THING_CHECKPOINT:
            if (ScriptCheckpointArray[ArrayIndex].ReferenceIndex < SCRIPT_THING_MAX_REFERENCE)
                ScriptCheckpointArray[ArrayIndex].ReferenceIndex++;
            else
                ScriptCheckpointArray[ArrayIndex].ReferenceIndex = 1;
            UniqueId = (ScriptCheckpointArray[ArrayIndex].ReferenceIndex << SCRIPT_THING_REFERENCE_SHIFT) | ArrayIndex;
            break;
        case SCRIPT_THING_SEQUENCE_TASK:
            if (ScriptSequenceTaskArray[ArrayIndex].ReferenceIndex < SCRIPT_THING_MAX_REFERENCE)
                ScriptSequenceTaskArray[ArrayIndex].ReferenceIndex++;
            else
                ScriptSequenceTaskArray[ArrayIndex].ReferenceIndex = 1;
            ScriptSequenceTaskArray[ArrayIndex].bUsed = TRUE;
            UniqueId = (ScriptSequenceTaskArray[ArrayIndex].ReferenceIndex << SCRIPT_THING_REFERENCE_SHIFT) | ArrayIndex;
            break;
        case SCRIPT_THING_FIRE:
            if (gFireManager.m_Fires[ArrayIndex].ScriptReferenceIndex < SCRIPT_THING_MAX_REFERENCE)
                gFireManager.m_Fires[ArrayIndex].ScriptReferenceIndex++;
            else
                gFireManager.m_Fires[ArrayIndex].ScriptReferenceIndex = 1;
            UniqueId = (gFireManager.m_Fires[ArrayIndex].ScriptReferenceIndex << SCRIPT_THING_REFERENCE_SHIFT) | ArrayIndex;
            break;
    }
    return UniqueId;
}

int32 CTheScripts::GetActualScriptThingIndex(int32 Index, uint8 ArrayToUse)
{
    uint32 ReferenceIndexOfThisThing;
    int32 ArrayIndex;

    if (Index == -1)
        return -1;

    ArrayIndex = Index & SCRIPT_THING_INDEX_MASK;
    ReferenceIndexOfThisThing = (uint32)Index >> SCRIPT_THING_REFERENCE_SHIFT;

    switch (ArrayToUse)
    {
        case SCRIPT_THING_SPHERE:
            if (ReferenceIndexOfThisThing != ScriptSphereArray[ArrayIndex].ReferenceIndex)
                break;
            if (ScriptSphereArray[ArrayIndex].bUsed == FALSE)
                break;
            return ArrayIndex;
        case SCRIPT_THING_EFFECT_SYSTEM:
            if (ReferenceIndexOfThisThing != ScriptEffectSystemArray[ArrayIndex].ReferenceIndex)
                break;
            if (ScriptEffectSystemArray[ArrayIndex].bUsed == FALSE)
                break;
            return ArrayIndex;
        case SCRIPT_THING_SEARCHLIGHT:
            if (ReferenceIndexOfThisThing != ScriptSearchLightArray[ArrayIndex].ReferenceIndex)
                break;
            if (ScriptSearchLightArray[ArrayIndex].bUsed == FALSE)
                break;
            return ArrayIndex;
        case SCRIPT_THING_CHECKPOINT:
            if (ReferenceIndexOfThisThing != ScriptCheckpointArray[ArrayIndex].ReferenceIndex)
                break;
            if (ScriptCheckpointArray[ArrayIndex].bUsed == FALSE)
                break;
            return ArrayIndex;
        case SCRIPT_THING_SEQUENCE_TASK:
            if (ReferenceIndexOfThisThing != ScriptSequenceTaskArray[ArrayIndex].ReferenceIndex)
                break;
            if (ScriptSequenceTaskArray[ArrayIndex].bUsed == FALSE)
                break;
            return ArrayIndex;
        case SCRIPT_THING_FIRE:
            if (ReferenceIndexOfThisThing != gFireManager.m_Fires[ArrayIndex].ScriptReferenceIndex)
                break;
            if (gFireManager.m_Fires[ArrayIndex].m_bCreatedByScript == FALSE)
                break;
            return ArrayIndex;
    }
    return -1;
}

int32 CTheScripts::AddScriptSphere(uint32 SphereId, CVector CentreCoords, float Radius)
{
    uint32 Index = 0;

    while (Index < NUM_SCRIPT_SPHERES && ScriptSphereArray[Index].bUsed)
        Index++;

    if (Index >= NUM_SCRIPT_SPHERES)
    {
        CFileMgr::LogError("scripts have more than %d spheres, the new one isn't made", NUM_SCRIPT_SPHERES);
        return -1;
    }

    ScriptSphereArray[Index].bUsed = TRUE;
    ScriptSphereArray[Index].UniqueId = SphereId + Index;
    ScriptSphereArray[Index].Centre = CentreCoords;
    ScriptSphereArray[Index].Radius = Radius;
    return GetNewUniqueScriptThingIndex(Index, SCRIPT_THING_SPHERE);
}

void CTheScripts::RemoveScriptSphere(int32 ScriptSphereIndex)
{
    int32 ActualIndex;
    ActualIndex = GetActualScriptThingIndex(ScriptSphereIndex, SCRIPT_THING_SPHERE);
    if (ActualIndex != -1)
    {
        ScriptSphereArray[ActualIndex].bUsed = FALSE;
        ScriptSphereArray[ActualIndex].UniqueId = 0;
    }
}

int8 CRunningScript::ProcessCommands900To999(int32 CurrCommand)
{
    bool LatestCmpFlagResult;
    CObject* pObj;
    CPed* pPed;
    CVehicle* pVehicle;
    CVector TempCoors, Diff;
    CAnimBlendAssociation* pAnim;
    char AnimName[24];
    char *pString, *pString2;
    char TextLabel[10];
    char FileName[50];
    uint8 CharLoop;
    float NewX, NewY, NewZ;
    float Radius;
    float NewHeading;
    int16 GarageIndex;
    char GarageName[10];
    CNodeAddress ResultNode;
    CVector CurrentObjectSpeed;
    float CentreX, CentreY, CentreZ;
    float Width, Height, Depth;
    float MinX, MinY, MinZ;
    float MaxX, MaxY, MaxZ;
    float temp_float;
    int16 NumberOfEnts;
    float XComponent, YComponent, ZComponent;
    int32 ModelIndex, ArrayIndex;
    int32 NewModelIndex, NewArrayIndex;
    int32 SphereIndex, ActualIndex;
    int32 BlipIndex;
    int32 txdIndex;

    switch (CurrCommand)
    {
        case COMMAND_PRINT_STRING_IN_STRING_NOW:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString2 = TheText.Get(TextLabel);
            CollectParameters(2);
            CMessages::AddMessageJumpQWithString(pString, ScriptParams[0], ScriptParams[1], pString2);
            CTheScripts::bAddNextMessageToPreviousBriefs = TRUE;
            return 0;
        case COMMAND_IS_POINT_OBSCURED_BY_A_MISSION_ENTITY:
            CollectParameters(6);
            CentreX = *(float*)&ScriptParams[0];
            CentreY = *(float*)&ScriptParams[1];
            CentreZ = *(float*)&ScriptParams[2];
            Width = *(float*)&ScriptParams[3];
            Height = *(float*)&ScriptParams[4];
            Depth = *(float*)&ScriptParams[5];
            MinX = CentreX - Width;
            MaxX = CentreX + Width;
            MinY = CentreY - Height;
            MaxY = CentreY + Height;
            MinZ = CentreZ - Depth;
            MaxZ = CentreZ + Depth;
            if (MinX > MaxX)
            {
                temp_float = MinX;
                MinX = MaxX;
                MaxX = temp_float;
            }
            if (MinY > MaxY)
            {
                temp_float = MinY;
                MinY = MaxY;
                MaxY = temp_float;
            }
            if (MinZ > MaxZ)
            {
                temp_float = MinZ;
                MinZ = MaxZ;
                MaxZ = temp_float;
            }
            LatestCmpFlagResult = FALSE;
            CWorld::FindMissionEntitiesIntersectingCube(CVector(MinX, MinY, MinZ), CVector(MaxX, MaxY, MaxZ), &NumberOfEnts, 2, NULL, true, true, true);
            if (NumberOfEnts > 0)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_LOAD_ALL_MODELS_NOW:
            CTimer::Suspend();
            CStreaming::LoadAllRequestedModels(false);
            CTimer::Resume();
            return 0;
        case COMMAND_ADD_TO_OBJECT_VELOCITY:
            CollectParameters(4);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            CurrentObjectSpeed = pObj->GetMoveSpeed();
            XComponent = *(float*)&ScriptParams[1];
            YComponent = *(float*)&ScriptParams[2];
            ZComponent = *(float*)&ScriptParams[3];
            CurrentObjectSpeed.x += (XComponent / TIMER_STEPS_PER_SECOND);
            CurrentObjectSpeed.y += (YComponent / TIMER_STEPS_PER_SECOND);
            CurrentObjectSpeed.z += (ZComponent / TIMER_STEPS_PER_SECOND);
            pObj->SetMoveSpeed(CurrentObjectSpeed);
            return 0;
        case COMMAND_DRAW_SPRITE:
            CollectParameters(9);
            CentreX = *(float*)&ScriptParams[1];
            CentreY = *(float*)&ScriptParams[2];
            Width = *(float*)&ScriptParams[3] * 0.5f;
            Height = *(float*)&ScriptParams[4] * 0.5f;
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].eWindowType = WINDOW_SPRITE_NO_ROTATION;
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptSpriteIndex = ScriptParams[0] - 1;
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMinX = ((CentreX - Width) * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)));
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMinY = (CentreY - Height) * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMaxX = ((CentreX + Width) * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)));
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMaxY = (CentreY + Height) * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectRotation = 0.0f;
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectColour =
                CRGBA(ScriptParams[5], ScriptParams[6], ScriptParams[7], ScriptParams[8]);
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].pTitle[0] = '\0';
            if (CTheScripts::NumberOfIntroRectanglesThisFrame < NUM_INTRO_RECTANGLES)
                CTheScripts::NumberOfIntroRectanglesThisFrame++;
            return 0;
        case COMMAND_DRAW_RECT:
            CollectParameters(8);
            CentreX = *(float*)&ScriptParams[0];
            CentreY = *(float*)&ScriptParams[1];
            Width = *(float*)&ScriptParams[2] * 0.5f;
            Height = *(float*)&ScriptParams[3] * 0.5f;
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].eWindowType = WINDOW_SOLID_COLOUR;
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptSpriteIndex = -1;
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMinX = ((CentreX - Width) * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)));
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMinY = (CentreY - Height) * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMaxX = ((CentreX + Width) * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)));
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectMaxY = (CentreY + Height) * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectRotation = 0.0f;
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectColour =
                CRGBA(ScriptParams[4], ScriptParams[5], ScriptParams[6], ScriptParams[7]);
            CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].pTitle[0] = '\0';
            if (CTheScripts::NumberOfIntroRectanglesThisFrame < NUM_INTRO_RECTANGLES)
                CTheScripts::NumberOfIntroRectanglesThisFrame++;
            return 0;
        case COMMAND_LOAD_SPRITE:
            CollectParameters(1);
            ReadTextLabelFromScript(FileName, 15);
            for (CharLoop = 0; CharLoop < 15; CharLoop++)
            {
                if (FileName[CharLoop] >= 'A' && FileName[CharLoop] <= 'Z')
                    FileName[CharLoop] += 'a' - 'A';
            }
            txdIndex = CTxdStore::FindTxdSlot("script");
            CTxdStore::PushCurrentTxd();
            CTxdStore::SetCurrentTxd(txdIndex);
            CTheScripts::ScriptSprites[ScriptParams[0] - 1].SetTexture(FileName);
            CTxdStore::PopCurrentTxd();
            return 0;
        case COMMAND_LOAD_TEXTURE_DICTIONARY:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            strcpy(FileName, "models\\txd\\");
            strncpy(&FileName[11], TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            strcat(FileName, ".txd");
            txdIndex = CTxdStore::FindTxdSlot("script");
            if (txdIndex == -1)
                txdIndex = CTxdStore::AddTxdSlot("script");
            CTxdStore::LoadTxd(txdIndex, FileName);
            CTxdStore::AddRef(txdIndex);
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.AddEntityToList(1, CLEANUP_TEXTURE_DICTIONARY);
            return 0;
        case COMMAND_REMOVE_TEXTURE_DICTIONARY:
            CTheScripts::RemoveScriptTextureDictionary();
            if (IsThisAMissionScript)
                CTheScripts::MissionCleanUp.RemoveEntityFromList(1, CLEANUP_TEXTURE_DICTIONARY);
            return 0;
        case COMMAND_SET_OBJECT_DYNAMIC:
            CollectParameters(2);
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
            {
                if (pObj->m_nFlags.bIsStatic)
                {
                    pObj->SetIsStatic(false);
                    pObj->AddToMovingList();
                }
            }
            else
            {
                if (!pObj->m_nFlags.bIsStatic)
                {
                    pObj->SetIsStatic(true);
                    pObj->RemoveFromMovingList();
                }
            }
            return 0;
        case COMMAND_SET_CHAR_ANIM_SPEED:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            ReadTextLabelFromScript(AnimName, sizeof(AnimName));
            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)pPed->m_pRwObject, AnimName);
            CollectParameters(1);
            if (pAnim)
                pAnim->SetSpeed(*(float*)&ScriptParams[0]);
            return 0;
        case COMMAND_PLAY_MISSION_PASSED_TUNE:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CLEAR_AREA:
            CollectParameters(5);
            CentreX = *(float*)&ScriptParams[0];
            CentreY = *(float*)&ScriptParams[1];
            CentreZ = *(float*)&ScriptParams[2];
            if (CentreZ <= SCRIPT_FIND_GROUND_Z)
                CentreZ = CWorld::FindGroundZForCoord(CentreX, CentreY);
            CWorld::ClearExcitingStuffFromArea(CVector(CentreX, CentreY, CentreZ), *(float*)&ScriptParams[3], ScriptParams[4]);
            return 0;
        case COMMAND_FREEZE_ONSCREEN_TIMER:
            CollectParameters(1);
            OnscreenTimer.FreezeTimers = ScriptParams[0] != 0;
            return 0;
        case COMMAND_SWITCH_CAR_SIREN:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pVehicle->m_nVehicleFlags.bSirenOrAlarm = true;
            else
                pVehicle->m_nVehicleFlags.bSirenOrAlarm = false;
            return 0;
        case COMMAND_SET_CAR_WATERTIGHT:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            {
                if (ScriptParams[1])
                    ((CAutomobile*)pVehicle)->m_nAutomobileFlags.bWaterTight = true;
                else
                    ((CAutomobile*)pVehicle)->m_nAutomobileFlags.bWaterTight = false;
            }
            else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            {
                if (ScriptParams[1])
                    ((CBike*)pVehicle)->m_nBikeFlags.bWaterTight = true;
                else
                    ((CBike*)pVehicle)->m_nBikeFlags.bWaterTight = false;
            }
            return 0;
        case COMMAND_SET_CHAR_CANT_BE_DRAGGED_OUT:
            CollectParameters(2);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pPed->m_nPedFlags.bDontDragMeOutCar = true;
            else
                pPed->m_nPedFlags.bDontDragMeOutCar = false;
            return 0;
        case COMMAND_TURN_CAR_TO_FACE_COORD:
            CollectParameters(3);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            TempCoors = pVehicle->GetPosition();
            Diff = TempCoors - CVector(*(float*)&ScriptParams[1], *(float*)&ScriptParams[2], 0.0f);
            NewHeading = CMaths::GetATanOfXY(Diff.x, Diff.y);
            NewHeading += HALFPI;
            if (NewHeading > TWOPI)
                NewHeading -= TWOPI;
            pVehicle->SetHeading(NewHeading);
            return 0;
        case COMMAND_DRAW_SPHERE:
            CollectParameters(4);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            TempCoors = CVector(NewX, NewY, NewZ);
            C3dMarkers::PlaceMarkerSet((uintptr_t)this + (uintptr_t)PCPointer, MARKER3D_CYLINDER2, TempCoors, *(float*)&ScriptParams[3], COLMISSIONMARKER.red,
                                       COLMISSIONMARKER.green, COLMISSIONMARKER.blue, BLIP_MARKER_SET_ALPHA, BLIP_MARKER_SET_PERIOD, 0.1f, 0);
            return 0;
        case COMMAND_SET_CAR_STATUS:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            pVehicle->SetStatus(ScriptParams[1]);
            return 0;
        case COMMAND_IS_CHAR_MALE:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (CPedModelInfo::IsFemaleType(pPed->GetPedType()))
                LatestCmpFlagResult = FALSE;
            else
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SCRIPT_NAME:
            ReadTextLabelFromScript(FileName, SCRIPT_TEXT_LABEL_LENGTH);
            for (CharLoop = 0; CharLoop < SCRIPT_TEXT_LABEL_LENGTH; CharLoop++)
            {
                if (FileName[CharLoop] >= 'A' && FileName[CharLoop] <= 'Z')
                    FileName[CharLoop] += 'a' - 'A';
            }
            strncpy(ScriptName, FileName, SCRIPT_TEXT_LABEL_LENGTH);
            return 0;
        case COMMAND_SAVE_INT_TO_DEBUG_FILE:
        case COMMAND_SAVE_FLOAT_TO_DEBUG_FILE:
            CollectParameters(1);
            return 0;
        case COMMAND_SAVE_NEWLINE_TO_DEBUG_FILE:
            return 0;
        case COMMAND_POLICE_RADIO_MESSAGE:
            CollectParameters(3);
            return 0;
        case COMMAND_SET_CAR_STRONG:
            CollectParameters(2);
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (ScriptParams[1])
                pVehicle->m_nVehicleFlags.bTakeLessDamage = true;
            else
                pVehicle->m_nVehicleFlags.bTakeLessDamage = false;
            return 0;
        case COMMAND_SWITCH_RUBBISH:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SWITCH_STREAMING:
            CollectParameters(1);
            if (ScriptParams[0])
                CStreaming::EnableStreaming();
            else
                CStreaming::DisableStreaming();
            return 0;
        case COMMAND_IS_GARAGE_OPEN:
            ReadTextLabelFromScript(GarageName, SCRIPT_TEXT_LABEL_LENGTH);
            GarageIndex = CGarages::FindGarageIndex(GarageName);
            LatestCmpFlagResult = FALSE;
            if (GarageIndex >= 0)
            {
                if (CGarages::IsGarageOpen(GarageIndex))
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_IS_GARAGE_CLOSED:
            ReadTextLabelFromScript(GarageName, SCRIPT_TEXT_LABEL_LENGTH);
            GarageIndex = CGarages::FindGarageIndex(GarageName);
            LatestCmpFlagResult = FALSE;
            if (GarageIndex >= 0)
            {
                if (CGarages::IsGarageClosed(GarageIndex))
                    LatestCmpFlagResult = TRUE;
            }
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_SWAP_NEAREST_BUILDING_MODEL:
            CollectParameters(6);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            {
                int16 NumOfEntities;
                CEntity* pEntityArray[SCRIPT_MAX_ENTITIES_FOUND];
                CEntity* pClosestObj;
                float ClosestDist;
                CVector ObjPos, DiffVector;
                uint16 loop;
                float ObjDistance;

                Radius = *(float*)&ScriptParams[3];
                ModelIndex = ScriptParams[4];
                ClosestDist = Radius * 2.0f;
                pClosestObj = NULL;
                if (ModelIndex < 0)
                {
                    ArrayIndex = -ModelIndex;
                    ModelIndex = CTheScripts::UsedObjectArray[ArrayIndex].Index;
                }
                NewModelIndex = ScriptParams[5];
                if (NewModelIndex < 0)
                {
                    NewArrayIndex = -NewModelIndex;
                    NewModelIndex = CTheScripts::UsedObjectArray[NewArrayIndex].Index;
                }
                CWorld::FindObjectsOfTypeInRange(ModelIndex, CVector(NewX, NewY, NewZ), Radius, true, &NumOfEntities, SCRIPT_MAX_ENTITIES_FOUND, pEntityArray, true, false, false,
                                                 false, false);
                for (loop = 0; loop < NumOfEntities; loop++)
                {
                    ObjPos = pEntityArray[loop]->GetPosition();
                    DiffVector = ObjPos - CVector(NewX, NewY, NewZ);
                    ObjDistance = DiffVector.Magnitude();
                    if (ObjDistance < ClosestDist)
                    {
                        ClosestDist = ObjDistance;
                        pClosestObj = pEntityArray[loop];
                    }
                }
                if (pClosestObj)
                {
                    ((CBuilding*)pClosestObj)->ReplaceWithNewModel(NewModelIndex);
                    CTheScripts::AddToBuildingSwapArray((CBuilding*)pClosestObj, ModelIndex, NewModelIndex);
                }
            }
            return 0;
        case COMMAND_SWITCH_WORLD_PROCESSING:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_CLEAR_AREA_OF_CARS:
            CollectParameters(6);
            MinX = *(float*)&ScriptParams[0];
            MinY = *(float*)&ScriptParams[1];
            MinZ = *(float*)&ScriptParams[2];
            MaxX = *(float*)&ScriptParams[3];
            MaxY = *(float*)&ScriptParams[4];
            MaxZ = *(float*)&ScriptParams[5];
            if (MinX > MaxX)
            {
                temp_float = MinX;
                MinX = MaxX;
                MaxX = temp_float;
            }
            if (MinY > MaxY)
            {
                temp_float = MinY;
                MinY = MaxY;
                MaxY = temp_float;
            }
            if (MinZ > MaxZ)
            {
                temp_float = MinZ;
                MinZ = MaxZ;
                MaxZ = temp_float;
            }
            CWorld::ClearCarsFromArea(MinX, MinY, MinZ, MaxX, MaxY, MaxZ);
            return 0;
        case COMMAND_ADD_SPHERE:
            CollectParameters(4);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            TempCoors = CVector(NewX, NewY, NewZ);
            Radius = *(float*)&ScriptParams[3];
            SphereIndex = CollectNextParameterWithoutIncreasingPC();
            SphereIndex = CTheScripts::GetActualScriptThingIndex(SphereIndex, SCRIPT_THING_SPHERE);
            ScriptParams[0] = CTheScripts::AddScriptSphere((uintptr_t)this + (uintptr_t)PCPointer, TempCoors, Radius);
            StoreParameters(1);
            return 0;
        case COMMAND_REMOVE_SPHERE:
            CollectParameters(1);
            CTheScripts::RemoveScriptSphere(ScriptParams[0]);
            return 0;
        case COMMAND_SET_EVERYONE_IGNORE_PLAYER:
        {
            CollectParameters(2);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_STORE_CAR_CHAR_IS_IN_NO_SAVE:
            CollectParameters(1);
            pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);
            if (pPed->m_nPedFlags.bInVehicle)
                pVehicle = pPed->m_pMyVehicle;
            else
                pVehicle = NULL;
            ScriptParams[0] = CPools::GetVehiclePool().GetIndex(pVehicle);
            StoreParameters(1);
            return 0;
        case COMMAND_DISPLAY_ONSCREEN_TIMER_WITH_STRING:
        {
            uint16 VarIndex = GetIndexOfGlobalVariable();
            CollectParameters(1);
            char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
            ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            OnscreenTimer.AddClock(VarIndex, Label, ScriptParams[0] != 0);
            return 0;
        }
        case COMMAND_DISPLAY_ONSCREEN_COUNTER_WITH_STRING:
        {
            uint16 VarIndex = GetIndexOfGlobalVariable();
            CollectParameters(1);
            char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
            ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            OnscreenTimer.AddCounter(VarIndex, ScriptParams[0], Label, 0);
            return 0;
        }
        case COMMAND_CREATE_RANDOM_CAR_FOR_CAR_PARK:
        {
            CollectParameters(4);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_WANTED_MULTIPLIER:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_SET_CAMERA_IN_FRONT_OF_PLAYER:
            TheCamera.SetCameraDirectlyInFrontForFollowPed_CamOnAString();
            return 0;
        case COMMAND_IS_CAR_VISIBLY_DAMAGED:
            CollectParameters(1);
            LatestCmpFlagResult = FALSE;
            pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);
            if (pVehicle->m_nVehicleFlags.bIsDamaged)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_DOES_OBJECT_EXIST:
            CollectParameters(1);
            LatestCmpFlagResult = FALSE;
            pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);
            if (pObj)
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_LOAD_SCENE:
            CollectParameters(3);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            CTimer::Stop();
            CStreaming::LoadScene(CVector(NewX, NewY, NewZ));
            CTimer::Update();
            return 0;
        case COMMAND_ADD_STUCK_CAR_CHECK:
            CollectParameters(3);
            CTheScripts::StuckCars.AddCarToCheck(ScriptParams[0], *(float*)&ScriptParams[1], ScriptParams[2], 0, 0, 0, 0, 0);
            return 0;
        case COMMAND_REMOVE_STUCK_CAR_CHECK:
            CollectParameters(1);
            CTheScripts::StuckCars.RemoveCarFromCheck(ScriptParams[0]);
            return 0;
        case COMMAND_IS_CAR_STUCK:
            CollectParameters(1);
            LatestCmpFlagResult = FALSE;
            if (CTheScripts::StuckCars.HasCarBeenStuckForAWhile(ScriptParams[0]))
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_LOAD_MISSION_AUDIO:
            CollectParameters(2);
            AudioEngine.PreloadMissionAudio(ScriptParams[0] - 1, ScriptParams[1]);
            return 0;
        case COMMAND_HAS_MISSION_AUDIO_LOADED:
            CollectParameters(1);
            if (AudioEngine.GetMissionAudioLoadingStatus(ScriptParams[0] - 1) == 1)
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_PLAY_MISSION_AUDIO:
            CollectParameters(1);
            AudioEngine.PlayLoadedMissionAudio(ScriptParams[0] - 1);
            return 0;
        case COMMAND_HAS_MISSION_AUDIO_FINISHED:
            CollectParameters(1);
            if (AudioEngine.IsMissionAudioSampleFinished(ScriptParams[0] - 1))
                LatestCmpFlagResult = TRUE;
            else
                LatestCmpFlagResult = FALSE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_GET_CLOSEST_CAR_NODE_WITH_HEADING:
            CollectParameters(3);
            NewX = *(float*)&ScriptParams[0];
            NewY = *(float*)&ScriptParams[1];
            NewZ = *(float*)&ScriptParams[2];
            if (NewZ <= SCRIPT_FIND_GROUND_Z)
                NewZ = CWorld::FindGroundZForCoord(NewX, NewY);
            ResultNode = ThePaths.FindNodeClosestToCoors(CVector(NewX, NewY, NewZ), 0, PF_HUGE_DIST, false, true, false, false, false);
            {
                bool bSuccess;
                CVector Temp = ThePaths.FindNodeCoorsForScript(ResultNode, &bSuccess);

                if (bSuccess)
                {
                    ScriptParams[0] = *(int32*)&Temp.x;
                    ScriptParams[1] = *(int32*)&Temp.y;
                    ScriptParams[2] = *(int32*)&Temp.z;
                    *(float*)&ScriptParams[3] = ThePaths.FindNodeOrientationForCarPlacement(ResultNode);
                    LatestCmpFlagResult = TRUE;
                }
                else
                {
                    temp_float = 0.0f;
                    ScriptParams[0] = *(int32*)&temp_float;
                    ScriptParams[1] = *(int32*)&temp_float;
                    ScriptParams[2] = *(int32*)&temp_float;
                    ScriptParams[3] = *(int32*)&temp_float;
                    LatestCmpFlagResult = FALSE;
                }
                StoreParameters(4);
                UpdateCompareFlag(LatestCmpFlagResult);
            }
            return 0;
        case COMMAND_HAS_IMPORT_GARAGE_SLOT_BEEN_FILLED:
            return 0;
        case COMMAND_CLEAR_THIS_PRINT:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CMessages::ClearThisPrint(pString);
            return 0;
        case COMMAND_CLEAR_THIS_BIG_PRINT:
            ReadTextLabelFromScript(TextLabel, SCRIPT_TEXT_LABEL_LENGTH);
            pString = TheText.Get(TextLabel);
            CMessages::ClearThisBigPrint(pString);
            return 0;
        case COMMAND_SET_MISSION_AUDIO_POSITION:
            CollectParameters(4);
            {
                CVector vPosition;
                vPosition.x = *(float*)&ScriptParams[1];
                vPosition.y = *(float*)&ScriptParams[2];
                vPosition.z = *(float*)&ScriptParams[3];

                AudioEngine.SetMissionAudioPosition(ScriptParams[0] - 1, vPosition);
            }
            return 0;
        case COMMAND_ACTIVATE_SAVE_MENU:
            if (FindPlayerPed() && !FindPlayerPed()->m_nPedFlags.bInVehicle)
            {
                FrontEndMenuManager.m_bActivateSaveMenu = true;
                FindPlayerPed()->SetMoveSpeed(0.0f, 0.0f, 0.0f);
                FindPlayerPed()->SetTurnSpeed(0.0f, 0.0f, 0.0f);
            }
            return 0;
        case COMMAND_HAS_SAVE_GAME_FINISHED:
            if (FrontEndMenuManager.m_bMenuActive || FrontEndMenuManager.m_bActivateSaveMenu)
                LatestCmpFlagResult = FALSE;
            else
                LatestCmpFlagResult = TRUE;
            UpdateCompareFlag(LatestCmpFlagResult);
            return 0;
        case COMMAND_NO_SPECIAL_CAMERA_FOR_THIS_GARAGE:
            return 0;
        case COMMAND_ADD_BLIP_FOR_PICKUP:
            CollectParameters(1);
            ActualIndex = CPickups::GetActualPickupIndex(ScriptParams[0]);
            BlipIndex = CRadar::GetActualBlipArrayIndex(CollectNextParameterWithoutIncreasingPC());
            BlipIndex = CRadar::SetEntityBlip(BLIPTYPE_PICKUP, ScriptParams[0], BLIP_COLOUR_BLUE_ALT, BLIPDISPLAY_BOTH, ScriptName);
            CRadar::ChangeBlipScale(BlipIndex, BLIP_SCALE_SCRIPT);
            ScriptParams[0] = BlipIndex;
            StoreParameters(1);
            return 0;
        case COMMAND_SET_PED_DENSITY_MULTIPLIER:
        {
            CollectParameters(1);
            CommandNotSupported(CurrCommand);
            return 0;
        }
        case COMMAND_FORCE_RANDOM_PED_TYPE:
            return 0;
        case COMMAND_SET_TEXT_DRAW_BEFORE_FADE:
            CollectParameters(1);
            if (ScriptParams[0])
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextBeforeFade = true;
            else
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextBeforeFade = false;
            return 0;
        case COMMAND_GET_COLLECTABLE1S_COLLECTED:
            return 0;
        case COMMAND_SET_SPRITES_DRAW_BEFORE_FADE:
            CollectParameters(1);
            if (ScriptParams[0])
                CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectBeforeFade = true;
            else
                CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectBeforeFade = false;
            return 0;
        case COMMAND_SET_TEXT_RIGHT_JUSTIFY:
            CollectParameters(1);
            if (ScriptParams[0])
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextRightJustify = true;
            else
                CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextRightJustify = false;
            return 0;
        case COMMAND_PRINT_HELP:
        {
            char Label[SCRIPT_TEXT_LABEL_LENGTH + 1];
            ReadTextLabelFromScript(Label, SCRIPT_TEXT_LABEL_LENGTH);
            if (CTheScripts::bDisplayNonMiniGameHelpMessages || bIsThisAMiniGameScript || !CTheScripts::bMiniGameInProgress)
                CHud::SetHelpMessage(TheText.Get(Label), false, false);
            CTheScripts::bAddNextMessageToPreviousBriefs = true;
            return 0;
        }
        case COMMAND_CLEAR_HELP:
            CHud::SetHelpMessage(NULL, true, false);
            return 0;
        case COMMAND_FLASH_HUD_OBJECT:
            CollectParameters(1);
            CHud::m_ItemToFlash = ScriptParams[0];
            return 0;
    }
    return -1;
}
