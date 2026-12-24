#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"
#include "../Peds/Player.h"
#include "Game.h"
#include "Sector.h"

// a world coordinate in sectors and in LOD sectors
#define WORLD_TO_SECTOR(x) (((x) / 50.0f) + 60.0f)
#define WORLD_TO_LOD_SECTOR(x) (((x) / 200.0f) + 15.0f)
// the sector a world coordinate is in, before clamping
#define SECTOR_FROM_COORD(x) CMaths::Floor((x) / 50.0f + 60.0f)
// the sector grids' sizes: 120 x 120 sectors of 50 units, 30 x 30 LOD sectors of 200, and the 16 x 16 repeating ones
#define NUM_SECTORS_X 120
#define NUM_SECTORS_Y 120
#define NUM_LOD_SECTORS_X 30
#define NUM_LOD_SECTORS_Y 30
#define NUM_REPEAT_SECTORS_X 16
#define NUM_REPEAT_SECTORS_Y 16
// the map's half width: the sector grid covers -3000 to 3000 on both axes (CEntity::Add and Remove clip to it), and so
// do the collision and entry-exit quad trees, the water blocks, the radar's tiles and a bullet's
// flight
#define WORLD_HALF_SIZE 3000.0f
// the height above which a place is an interior's (the interiors are built high above the map): the player, a car
// generator, a water quad or the camera up there is inside one
#define WORLD_INTERIOR_MIN_Z 950.0f
// the size of CWorld::Players
#define WORLD_MAX_PLAYERS 210 // sa-mp: remote players use slots 2..209
// CWorld::Process: the extra collision passes for the moving entities not yet in a safe position, before the ones
// still stuck are marked so
#define WORLD_NUM_COLLISION_PASSES 2 // 4 in the original, the last two settle almost nothing in crowds
// ManageObjectsAndDummies's batches of the object and dummy pools (one a frame)
#define WORLD_NUM_MANAGE_BATCHES 32
// FindGroundZForCoord, FindGroundZFor3DCoord, FindRoofZFor3DCoord and FindLowestZForCoord: the vertical line tests'
// top and bottom, and the height they give when the line hits nothing
#define WORLD_LINE_TEST_TOP_Z 1000.0f
#define WORLD_LINE_TEST_BOTTOM_Z (-1000.0f)
#define WORLD_DEFAULT_GROUND_Z 20.0f
// RemoveFallenPeds and RemoveFallenCars: below this an entity has fallen through the world; a ped with no path node to
// go back to is put back at the second height
#define WORLD_FALLEN_Z (-100.0f)
#define WORLD_FALLEN_PED_RESET_Z (-95.0f)

class CBox;
class CColLine;
class CColPoint;
class CEntity;
class CMatrix;
class CPed;
class CPhysical;
class CVehicle;
class CPtrList;
class CPtrListDoubleLink;
class CStoredCollPoly;

// a z coordinate at or below this asks for the ground's
#define SCRIPT_FIND_GROUND_Z (-100.0f)

class CWorld
{
public:
    static CEntity* pIgnoreEntity;
    static bool bNoMoreCollisionTorque;
    static bool bForceProcessControl;
    static bool bSecondShift;
    static CColPoint m_aTempColPts[32];
    static CVector SnookerTableMax;
    static CVector SnookerTableMin;
    static bool bIncludeDeadPeds;
    static bool bIncludeCarTyres;
    static bool bIncludeBikers;
    static float fWeaponSpreadRate;
    static void ResetLineTestOptions();
    static void Initialise();
    static void FindObjectsIntersectingCube(const CVector& CoorsMin, const CVector& CoorsMax, int16* pNum, int16 MaxNum, CEntity** ppResults, bool bCheckBuildings,
                                            bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies);
    static void FindObjectsInRange(const CVector& Coors, float Range, bool Dist2D, int16* pNum, int16 MaxNum, CEntity** ppResults, bool bCheckBuildings, bool bCheckVehicles,
                                   bool bCheckPeds, bool bCheckObjects, bool bCheckDummies);
    static void FindObjectsOfTypeInRange(uint32 ModelIndx, const CVector& Coors, float Range, bool Dist2D, int16* pNum, int16 MaxNum, CEntity** ppResults, bool bCheckBuildings,
                                         bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies);
    static void FindObjectsInRangeSectorList(CPtrList& list, const CVector& Coors, float Range, bool Dist2D, int16* pNum, int16 MaxNum, CEntity** ppResults);
    static void FindLodOfTypeInRange(uint32 ModelIndx, const CVector& Coors, float Range, bool Dist2D, int16* pNum, int16 MaxNum, CEntity** ppResults);
    static void FindObjectsOfTypeInRangeSectorList(uint32 ModelIndx, CPtrList& list, const CVector& Coors, float Range, bool Dist2D, int16* pNum, int16 MaxNum,
                                                   CEntity** ppResults);
    static bool CameraToIgnoreThisObject(CEntity* pObject);
    static int32 FindPlayerSlotWithVehiclePointer(CEntity* pVehicle);
    static int32 FindPlayerSlotWithPedPointer(void* pPlayersPed);
    static bool GetIsLineOfSightSectorClear(CSector& sector, CRepeatSector& rsector, const CColLine& line, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                            bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera);
    static bool GetIsLineOfSightSectorListClear(CPtrList& list, const CColLine& line, bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera);
    static void FindObjectsKindaCollidingSectorList(CPtrList& list, const CVector& Coors, float Range, bool Dist2D, int16* pNum, int16 MaxNum, CEntity** ppResults);
    static void FindObjectsIntersectingCubeSectorList(CPtrList& list, const CVector& CoorsMin, const CVector& CoorsMax, int16* pNum, int16 MaxNum, CEntity** ppResults);
    static void FindNearestObjectOfTypeSectorList(int32 ModelIndex, CPtrList& list, const CVector& Coors, float Range, bool Dist2D, CEntity** ppResult, float* pNearestDist);
    static void FindObjectsIntersectingAngledCollisionBoxSectorList(CPtrList& list, const CBox& Box, const CMatrix& RotationOfBoxMatrix, const CVector& BoxCentre, int16* pNum,
                                                                    int16 MaxNum, CEntity** ppResults);
    static void FindMissionEntitiesIntersectingCubeSectorList(CPtrList& list, const CVector& CoorsMin, const CVector& CoorsMax, int16* pNum, int16 MaxNum, CEntity** ppResults,
                                                              bool EntitiesAreVehicles, bool EntitiesArePeds, bool EntitiesAreObjects);
    static CEntity* FindNearestObjectOfType(int32 ModelIndex, const CVector& Coors, float Range, bool Dist2D, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                            bool bCheckObjects, bool bCheckDummies);
    static void FindMissionEntitiesIntersectingCube(const CVector& CoorsMin, const CVector& CoorsMax, int16* pNum, int16 MaxNum, CEntity** ppResults, bool bCheckVehicles,
                                                    bool bCheckPeds, bool bCheckObjects);
    static void FindObjectsIntersectingAngledCollisionBox(const CBox& Box, const CMatrix& RotationOfBoxMatrix, const CVector& BoxCentre, float MinX, float MinY, float MaxX,
                                                          float MaxY, int16* pNum, int16 MaxNum, CEntity** ppResults, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                                          bool bCheckObjects, bool bCheckDummies);
    static void TriggerExplosion(const CVector& vecPosition, float fEffectRadius, float fImpulseMagnitude, CEntity* pExplodingEntity, CEntity* pExplosionOwner, bool BlowUpQuick,
                                 float DamagePercentage);
    static void TriggerExplosionSectorList(CPtrList& list, const CVector& vecPosition, float fEffectRadius, float fImpulseMagnitude, CEntity* pExplodingEntity,
                                           CEntity* pExplosionOwner, bool BlowUpQuick, float DamagePercentage);
    static bool ProcessVerticalLineSector(CSector& sector, CRepeatSector& rsector, const CColLine& Line, CColPoint& colPoint, CEntity*& refEntityPtr, bool bCheckBuildings,
                                          bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff, CStoredCollPoly* pStoredPoly);
    static bool ProcessVerticalLineSectorList(CPtrList& list, const CColLine& Line, CColPoint& colPoint, float& fCollisionRatio, CEntity*& refEntityPtr, bool bSeeThroughStuff,
                                              CStoredCollPoly* pStoredPoly);
    static CPlayerInfo Players[WORLD_MAX_PLAYERS];
    static uint8 PlayerInFocus;
    static bool ProcessLineOfSight(const CVector& vecStart, const CVector& vecEnd, CColPoint& colPoint, CEntity*& refEntityPtr, bool bCheckBuildings, bool bCheckVehicles,
                                   bool bCheckPeds, bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera, bool bShootThroughStuff);
    static bool ProcessLineOfSightSector(CSector& sector, CRepeatSector& rsector, const CColLine& line, CColPoint& colPoint, float& fCollisionRatio, CEntity*& refEntityPtr,
                                         bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff,
                                         bool bIgnoreSomeObjectsForCamera, bool bShootThroughStuff);
    static bool ProcessLineOfSightSectorList(CPtrList& list, const CColLine& line, CColPoint& colPoint, float& fCollisionRatio, CEntity*& refEntityPtr, bool bSeeThroughStuff,
                                             bool bIgnoreSomeObjectsForCamera, bool bShootThroughStuff);
    static bool bDoingCarCollisions;
    static CSector ms_aSectors[NUM_SECTORS_X * NUM_SECTORS_Y];
    static CRepeatSector ms_aRepeatSectors[NUM_REPEAT_SECTORS_X * NUM_REPEAT_SECTORS_Y];
    static uint16 ms_nCurrentScanCode;
    static uint16 GetCurrentScanCode()
    {
        return ms_nCurrentScanCode;
    }
    // a range query's sectors, far off coordinates looped near forever
    static int32 ClampSector(float f, int32 num)
    {
        return !(f >= 0.0f) ? 0 : f >= (float)num ? num - 1 : (int32)f;
    }
    static CSector& GetSector(int32 x, int32 y)
    {
        x = x > 0 ? x : 0;
        x = x < NUM_SECTORS_X - 1 ? x : NUM_SECTORS_X - 1;
        y = y > 0 ? y : 0;
        y = y < NUM_SECTORS_Y - 1 ? y : NUM_SECTORS_Y - 1;
        return ms_aSectors[x + y * NUM_SECTORS_X];
    }
    static CRepeatSector& GetRepeatSector(int32 x, int32 y)
    {
        x = x & (NUM_REPEAT_SECTORS_X - 1);
        y = y & (NUM_REPEAT_SECTORS_Y - 1);
        return ms_aRepeatSectors[x + y * NUM_REPEAT_SECTORS_X];
    }
    static CPtrListSingleLink& GetLodPtrList(int32 x, int32 y)
    {
        return ms_aLodPtrLists[y * NUM_LOD_SECTORS_X + x];
    }
    static CPtrListDoubleLink& GetMovingEntityPtrList()
    {
        return ms_listMovingEntityPtrs;
    }
    static CPtrListDoubleLink& GetObjectsWithControlCodePtrList()
    {
        return ms_listObjectsWithControlCode;
    }
    static void AdvanceCurrentScanCode()
    {
        if (ms_nCurrentScanCode < 0xffff)
            ms_nCurrentScanCode++;
        else
        {
            ms_nCurrentScanCode = 1;
        }
    }
    static void Process();
    static void ShutDown();
    static void RemoveReferencesToDeletedObject(CEntity* pToBeDeletedEntity);
    static bool ProcessVerticalLine(const CVector& vecStart, float zEnd, CColPoint& colPoint, CEntity*& refEntityPtr, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds,
                                    bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff, CStoredCollPoly* pStoredPoly);
    static void FindObjectsKindaColliding(const CVector& Coors, float Range, bool Dist2D, int16* pNum, int16 MaxNum, CEntity** ppResults, bool bCheckBuildings, bool bCheckVehicles,
                                          bool bCheckPeds, bool bCheckObjects, bool bCheckDummies);
    static void ProcessPedsAfterPreRender();
    static void Remove(CEntity* pEntity);
    static void SetPedsOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity* pCulprit);
    static void SetCarsOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity* pCulprit);
    static void SetWorldOnFire(float CenterX, float CenterY, float CenterZ, float Radius, CEntity* pCulprit);
    static void Add(CEntity* pEntity);
    static void ManageObjectsAndDummies();
    static void ManageAllObjectsAndDummies();
    static void RemovePed(CPed* pPed);
    static void RemoveThisPed(CPed* pPed);
    static float FindGroundZForCoord(float x, float y);
    // the cars and peds a mission entity put at Coors would be inside, removed where they can be
    static void ClearSpaceForMissionEntity(const CVector& Coors, CEntity* pEnt);
    static float FindGroundZFor3DCoord(float x, float y, float z, bool* pBool, CEntity** ppEnt);
    static float FindRoofZFor3DCoord(float x, float y, float z, bool* pBool);
    static CPtrListDoubleLink ms_listObjectsWithControlCode;
    static CPtrListDoubleLink ms_listMovingEntityPtrs;
    static CEntity* TestSphereAgainstWorld(CVector Coors, float Radius, CEntity* pException, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                           bool bCheckDummies, bool bCamIgnoreCertainObjects);
    static CEntity* TestSphereAgainstSectorList(CPtrList& list, CVector Coors, float Radius, CEntity* pException, bool bCamIgnoreCertainObjects);
    static bool GetIsLineOfSightClear(const CVector& vecStart, const CVector& vecEnd, bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects,
                                      bool bCheckDummies, bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera);
    static void SetAllCarsCanBeDamaged(bool DmgeFlag);
    static void ExtinguishAllCarFiresInArea(CVector Centre, float Radius);
    static void ClearExcitingStuffFromArea(const CVector& Centre, float Radius, bool bRemoveProjectiles);
    static void ClearCarsFromArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ);
    static void ClearPedsFromArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ);
    static void CastShadowSectorList(CPtrList& list, float xmin, float ymin, float xmax, float ymax);
    static void ProcessAttachedEntities();
    static void RemoveFallenPeds();
    static void RemoveFallenCars();
    static void UseDetonator(CEntity* pUser);
    static void RemoveEntityInsteadOfProcessingIt(CEntity* pEntityToRemove);
    static CPtrListSingleLink ms_aLodPtrLists[NUM_LOD_SECTORS_X * NUM_LOD_SECTORS_Y];
};

// World.cpp's, with C linkage
extern "C" CColPoint gaTempSphereColPoints[32];
