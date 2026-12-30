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

#define BOAT_NO_LOCKED_HEADING (-9999.99f)            // fLockedHeading while the boat's heading isn't locked
#define NUM_BOAT_WAKE_POINTS 32                       // the player's boat keeps all of its wake's points, a mission boat fewer
#define BOAT_MISSION_LAST_WAKE_POINT 20
#define MAX_WAKE_GENERATING_BOATS 4
#define BOAT_DAMAGE_IMPULSE_MIN 25.0f            // a collision's impulse that damages a boat, it loses what's above this
#define BOAT_DAMAGE_SMOKE_HEALTH 460.0f
#define BOAT_DAMAGE_FX_RANGE 200.0f
#define BOAT_BLOW_UP_TIME 5000.0f

class CBoat : public CVehicle
{
public:
    float m_fScan;
    float m_fEngineSpeed;
    float m_fPropellerAngle;
    struct CBoatFlags
    {
        uint8 bBoatInWater : 1;
        uint8 bBoatEngineInWater : 1;
        uint8 bLockedToXY : 1;
    };
    CBoat::CBoatFlags m_nBoatFlags;
    rw::Frame* m_aBoatNodes[12];
    CDoor BoatDoor;
    tBoatHandlingData* pBoatHandling;
    float fLockedHeading;
    uint32 TimeOfLastParticle;
    float m_BlowUpTimer;
    CEntity* pEntityThatSetUsOnFire;
    CVector m_vecOldMoveSpeed;
    CVector m_vecOldTurnSpeed;
    FxSystem_c* m_fxSysProp[2];
    CVector m_fxBuoyancyForce;
    float fPrevVolume;
    uint16 m_nNumWakeCoords;
    CVector2D m_vecWakeCoords[NUM_BOAT_WAKE_POINTS];
    float m_fWakePtCounters[NUM_BOAT_WAKE_POINTS];
    uint8 m_fWakeBoatSpeed[NUM_BOAT_WAKE_POINTS];
    static CBoat* apFrameWakeGeneratingBoats[MAX_WAKE_GENERATING_BOATS];
    static constexpr float MIN_WAKE_INTERVAL = 2.0f;
    static constexpr float WAKE_LIFETIME = 150.0f;
    CBoat(int, uint8);
    virtual ~CBoat();
    virtual void SetModelIndex(uint32 index);
    virtual void ProcessControl();
    virtual void Teleport(CVector NewCoors, bool bClearOrientation);
    virtual void PreRender();
    virtual void Render();
    virtual void ProcessControlInputs(CPad* pPad);
    virtual void GetComponentWorldPosition(int32 component, CVector& posn);
    virtual bool IsComponentPresent(int32 component) const;
    virtual void ProcessOpenDoor(CPed* pPed, uint32 nDoor, uint32 nimGroupId, uint32 nAnimId, float fCurrTime) {}
    virtual void BlowUpCar(CEntity* pCulprit, bool bInACutscene);
    void SetupModelNodes();
    void PruneWakeTrail();
    void AddWakePoint(CVector pos);
    static void FillBoatList();
};
