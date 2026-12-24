#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/Maths/Vector2D.h"
#include "../Core/_types.h"
#include "Door.h"
#include "HandlingMgr.h"
#include "Vehicle.h"

class CEntity;
class CPed;
class FxSystem_c;

// fLockedHeading while the boat's heading isn't locked
#define BOAT_NO_LOCKED_HEADING (-9999.99f)
// a boat's wake: its points (the player's boat keeps all of them, a mission boat's up to point
// BOAT_MISSION_LAST_WAKE_POINT), the boats whose wakes a frame draws, and the quadrants IsVertexAffectedByWake skips
// vertices by
#define NUM_BOAT_WAKE_POINTS 32
#define BOAT_MISSION_LAST_WAKE_POINT 20
#define MAX_WAKE_GENERATING_BOATS 4
// a collision's impulse that damages a boat (it loses the impulse above this), and one that makes its driver say so; a
// boat smokes at this much health within BOAT_DAMAGE_FX_RANGE of the camera (x and y), and on fire it blows up after
// BOAT_BLOW_UP_TIME ms
#define BOAT_DAMAGE_IMPULSE_MIN 25.0f
#define BOAT_DAMAGE_SMOKE_HEALTH 460.0f
#define BOAT_DAMAGE_FX_RANGE 200.0f
#define BOAT_BLOW_UP_TIME 5000.0f

class CBoat : public CVehicle
{
public:
    float m_fScan;           // 0x5a0
    float m_fEngineSpeed;    // 0x5a4
    float m_fPropellerAngle; // 0x5a8
    struct CBoatFlags
    {
        uint8 bBoatInWater : 1;
        uint8 bBoatEngineInWater : 1;
        uint8 bLockedToXY : 1;
    };
    CBoat::CBoatFlags m_nBoatFlags;                  // 0x5ac
    rw::Frame* m_aBoatNodes[12];                     // 0x5b0
    CDoor BoatDoor;                                  // 0x5e0
    tBoatHandlingData* pBoatHandling;                // 0x5f8
    float fLockedHeading;                            // 0x5fc
    uint32 TimeOfLastParticle;                       // 0x604
    float m_BlowUpTimer;                             // 0x608
    CEntity* pEntityThatSetUsOnFire;                 // 0x60c
    CVector m_vecOldMoveSpeed;                       // 0x610
    CVector m_vecOldTurnSpeed;                       // 0x61c
    FxSystem_c* m_fxSysProp[2];                      // 0x628
    CVector m_fxBuoyancyForce;                       // 0x630
    uint8 nPadNum;                                   // 0x63c
    float fPrevVolume;                               // 0x640
    uint16 m_nNumWakeCoords;                         // 0x644
    CVector2D m_vecWakeCoords[NUM_BOAT_WAKE_POINTS]; // 0x648
    float m_fWakePtCounters[NUM_BOAT_WAKE_POINTS];   // 0x748
    uint8 m_fWakeBoatSpeed[NUM_BOAT_WAKE_POINTS];    // 0x7c8
    static CBoat* apFrameWakeGeneratingBoats[MAX_WAKE_GENERATING_BOATS];
    static float MIN_WAKE_INTERVAL;
    static float WAKE_LIFETIME;
    CBoat(int, uint8);
    // the virtuals are in the original's vtable order
    virtual ~CBoat();
    virtual void SetModelIndex(uint32 index);
    virtual void ProcessControl();
    virtual void Teleport(CVector NewCoors, bool bClearOrientation);
    virtual void PreRender();
    virtual void Render();
    virtual void ProcessControlInputs(uint8 CtrlNum);
    virtual void GetComponentWorldPosition(int32 component, CVector& posn);
    virtual bool IsComponentPresent(int32 component) const;
    virtual void ProcessOpenDoor(CPed* pPed, uint32 nDoor, uint32 nimGroupId, uint32 nAnimId, float fCurrTime) {}
    virtual void BlowUpCar(CEntity* pCulprit, bool bInACutscene);
    void SetupModelNodes();
    void PruneWakeTrail();
    void AddWakePoint(CVector pos);
    static void FillBoatList();
};
