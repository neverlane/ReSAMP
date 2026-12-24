#pragma once

#include "../Core/Maths/Rect.h"
#include "../Core/Maths/Vector.h"
#include "../Core/Templates/Pool.h"
#include "../Core/_types.h"

class CEntity;
class CEntryExit;
class CPed;
class CPtrList;
class CQuadTreeNode;
class CVector2D;

// the entry-exit pool's size
#define NUM_ENTRY_EXITS 400

// CEntryExitManager's quad tree over the world (WORLD_HALF_SIZE's square), its stack of the entry exits the player went
// through, the objects it moves into every area for a transition, and an entry exit's title
#define ENTRYEXIT_QUADTREE_DEPTH 4
#define ENTRYEXIT_STACK_SIZE 4
#define ENTRYEXIT_MAX_VISIBLE_ENTITIES 32
#define ENTRYEXIT_MAX_FRUSTUM_ENTITIES 512
#define ENTRYEXIT_VISIBLE_OBJECTS_RANGE 6.0f // GetObjectsInFrustum's far plane for them
#define ENTRYEXIT_TITLE_LENGTH 8             // Renderer/2DEffect.h defines it too, identically
// shutTime for an entry exit open all day (with openTime 0), also defined in Renderer/2DEffect.h
#define ENTRYEXIT_OPEN_ALL_DAY_SHUT_TIME 24

// the yellow cone marking an enabled entry exit near the camera
#define ENTRYEXIT_MARKER_AHEAD_DIST 30.0f   // the search square's centre ahead of the camera
#define ENTRYEXIT_MARKER_SEARCH_RANGE 30.0f // and its half size
#define ENTRYEXIT_MARKER_VISIBLE_RADIUS 1.0f
#define ENTRYEXIT_MARKER_RANGE 40.0f // from the camera, in 2D
#define ENTRYEXIT_MARKER_Z_OFFSET 1.0f
#define ENTRYEXIT_MARKER_SIZE 2.0f
#define ENTRYEXIT_MARKER_PERIOD 1024         // PlaceMarkerCone's nPeriod
#define ENTRYEXIT_MARKER_PULSE_FRACTION 1.0f // PlaceMarkerCone's fPulseFrac
#define ENTRYEXIT_MARKER_ROTATE_RATE 5       // PlaceMarkerCone's nRotRate

// an entry exit's area and its transition
#define ENTRYEXIT_RAISE_Z 1.0f               // AddOne raises the area and the spawn point by this
#define ENTRYEXIT_AREA_HEIGHT 1.0f           // IsInArea's z tolerance
#define ENTRYEXIT_WARP_DIST 10.0f            // a spawn point further than this from the door is a warp
#define ENTRYEXIT_DOOR_RANGE 10.0f           // the door the player walks to is within this
#define ENTRYEXIT_DOOR_SEARCH_SIZE 100       // FindNearestDoor's buffer of objects
#define ENTRYEXIT_WALK_IN_DIST 4.0f          // with no door, the player walks this far towards the spawn
#define ENTRYEXIT_QUICK_FADE_TIME 0.5f       // the fade out with no walk in (or in a vehicle)
#define ENTRYEXIT_FADE_TIME 1.0f             // the fade out after the walk in, and the fade in
#define ENTRYEXIT_TELEPORT_TEST_RADIUS 0.35f // the sphere a spawn point must be clear for
#define ENTRYEXIT_TELEPORT_NUM_ANGLES 8      // the eighth turns EIGHTH_TURN_ANGLE steps round
#define ENTRYEXIT_TELEPORT_NEAR_RING 1.25f   // the first ring tried round a blocked spawn point
#define ENTRYEXIT_TELEPORT_FAR_RING 2.0f     // and the second

// CEntryExit::flags
#define EEFLAG_RUBBISH_VISIBLE 0x0001
#define EEFLAG_SKIP_WALK_IN 0x0002
#define EEFLAG_LINK_TO_PAIR 0x0004
#define EEFLAG_SHOP 0x0008
#define EEFLAG_LEAVE_SHOP 0x0010
#define EEFLAG_CARS_ALLOWED 0x0020
#define EEFLAG_BIKES_ALLOWED 0x0040
#define EEFLAG_NO_TELEPORT 0x0200
#define EEFLAG_RANDOMLY_CLOSED 0x0400
#define EEFLAG_VEHICLES_ONLY 0x0800
#define EEFLAG_BURGLARY_HOUSE 0x1000
#define EEFLAG_IN_USE 0x2000
#define EEFLAG_ENABLED 0x4000
#define EEFLAG_DELETE_AFTER_USE 0x8000

class CEntryExit
{
public:
    char cTitle[ENTRYEXIT_TITLE_LENGTH];
    CRect rect;
    float pz;
    float prot;
    float spawnx;
    float spawny;
    float spawnz;
    float spawnrot;
    uint16 flags;
    uint8 areacode;
    uint8 extracol;
    uint8 openTime;
    uint8 shutTime;
    int8 NumRandomPedsToCreate;
    CEntryExit* pLink;
    static CEntryExit* ms_spawnPoint;
    static CEntity* ms_pDoor;
    static bool ms_bWarping;
    void SetFlag(uint16 flag)
    {
        flags |= flag;
    }
    bool IsInArea(const CVector& posn);
    bool TransitionStarted(CPed* pPed);
    bool TransitionFinished(CPed* pPed);
    void FindValidTeleportPoint(CVector& posn);
    void GetCentre(CVector& c)
    {
        rect.GetCentre(c.x, c.y);
        c.z = pz;
    }
    void GetPositionRelativeToOutsideWorld(CVector& posn);
    void RequestObjectsInFrustum();
    CEntryExit* GetEntryExitToDisplayNameOf();
};

typedef class CPool<CEntryExit, CEntryExit> CEntryExitPool;

// CEntryExitManager::ms_exitEnterState
enum
{
    EE_DOING_NOTHING,
    EE_ENTERING,     // walking to the door under a fixed camera
    EE_CAMERA_FADE,  // fading out
    EE_JUST_ENTERED, // arrived
    EE_JUST_ENTERED2,
};

// the statics CEntryExit's TransitionStarted, TransitionFinished and GetEntryExitToDisplayNameOf use stay public
class CEntryExitManager
{
private:
    static CQuadTreeNode* mp_QuadTree;

public:
    static CEntryExitPool* mp_poolEntryExits;

private:
    static CEntryExit* mp_Active;

public:
    static CEntryExit* ms_entryExitStack[ENTRYEXIT_STACK_SIZE];
    static int32 ms_entryExitStackPosn;

private:
    static CEntity* ms_visibleEntityList[ENTRYEXIT_MAX_VISIBLE_ENTITIES];

public:
    static int32 ms_numVisibleEntities;

private:
    static int32 ms_oldAreaCode;

public:
    static int32 ms_exitEnterState;

private:
    static bool ms_bDisabled;

public:
    static void Init();
    static void Shutdown();
    static void Update();
    static int32 AddOne(float px, float py, float pz, float prot, float wx, float wy, float wz, float spawnx, float spawny, float spawnz, float spawnrot, int32 areacode,
                        int32 flags, int32 extracol, int32 openTime, int32 shutTime, int32 ArgNumRandomPedsToCreate, const char* p_cTitle);
    static void DeleteOne(int32 index);
    static int32 GetEntryExitIndex(const char* pName, uint8 flagsSet, uint8 flagsClear);
    static int32 GetEnterState()
    {
        return ms_exitEnterState;
    }
    static CEntryExit* GetEntryExit(int32 index)
    {
        return mp_poolEntryExits->GetSlot(index);
    }
    static void SetEnabled(int32 index, bool enabled);
    static void SetEnabledByName(const char* p_cName, bool enabled);
    static void SetEntryExitFlag(const char* pName, uint32 flag, bool bSet);
    static void SetEntryExitFlagWithIndex(const int32 index, uint32 flag, bool bSet);
    static void DisableAllEntryExits(bool bDisable)
    {
        ms_bDisabled = bDisable;
    }
    static int32 FindNearestEntryExit(const CVector2D& pos, float range, int32 areaLeaving);
    static void PostEntryExitsCreation();
    static void LinkEntryExit(CEntryExit* pEntryExit);
    static void AddEntryExitToStack(CEntryExit* pEE);
    static void ClearEntryExitStack()
    {
        ms_entryExitStackPosn = 0;
    }
    static void GetPositionRelativeToOutsideWorld(CVector& posn);
    static CEntity* FindNearestDoor(const CEntryExit& entryExit, float range);
    static void SetAreaCodeForVisibleObjects();
    static void ResetAreaCodeForVisibleObjects();
};
