// optimisation: remote players and what they drive are processed 60 times a second, 30 when they're far, whatever the
// frames are (cl_remote_tickrate). a turn is as long as its period, and what's shown is between the last two turns, a
// period behind. our own player and its vehicle are processed every frame with the frame's own time step, nothing here
// touches them
#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

class CEntity;
class CPhysical;

struct STick
{
    float fStep = 0.0f;                // how far what its last turn left is behind the frame. all 0 while it's processed every frame
    float fTurnStep = 0.0f;            // the turn it has this frame, 0 when it has none or goes by the frame's time step
    uint32 nMs = 0;                    // since the last turn, as CTimer has it for a frame
    uint32 nTicks30 = 0;
    uint32 nFramesWaited = 0;
    uint32 nFramesSkipped = 0;            // ever, so what's done once in some frames is done once in as many turns
    float fPeriod = 0.0f;                 // between its turns, 0 when it's processed every frame
    bool bWaits = false;                  // it isn't processed this frame
    bool bShown = false;                  // its matrix has the shown place and not its own
    bool bNew = false;                    // it has no turns behind it to be shown between
    bool bSmooth = false;                 // how it's shown has changed, the difference goes over some frames
    float fLastStep = 0.0f;               // the time between its last two turns
    CVector vecError = CVector(0.0f, 0.0f, 0.0f);
    bool bHadTurn = false;             // it had a turn and may wait after it, for one in a vehicle: it's shown where the vehicle is
    uint32 nBegunFrame = 0;            // the frame it was begun in, those inside a vehicle may come before it
    // it goes by its sync alone, without collision and gravity: a ped on foot that's far away, with a look at the ground
    // and the walls on its way, a vehicle that's far away and out of sight for a while. vecOffset is where a vehicle was
    // from its sync's place then, aWheelRatios how its wheels stood
    bool bLed = false;
    float fUnseen = 0.0f;
    // it's out of sight and can't get to us soon: it has a turn only for a packet with something new, the last one came at
    // nPacketTime, and only goes on at its speed till then. an actor has none
    bool bRests = false;
    bool bWakes = false;            // this turn is the last of its rest
    uint32 nPacketTime = 0;
    float fCollides = 0.0f;            // how long a ped still has its collision after there was something for it
    CVector vecOffset = CVector(0.0f, 0.0f, 0.0f);
    float aWheelRatios[4] = {1.0f, 1.0f, 1.0f, 1.0f};
};

class CWorldTick
{
public:
    static void BeginFrame();            // CWorld::Process's start, each moving entity before its animation, and all of them after the collision passes
    static void Begin(CEntity* pEntity);
    static void End();
    static bool Waits(CEntity* pEntity);
    static void Lead();            // after everything's control: puts those that are led where their sync has them, in place of their collision
    static bool IsLed(CEntity* pEntity);
    static void Forget(CPhysical* pPhysical);            // off the moving list it's nobody's turn
    static float GetStep(const CPhysical* pPhysical);
    static float GetStepShare(const CPhysical* pPhysical);            // that to the time step of what's being processed now
    // how far behind the frame its sync's place is looked for, less than 0 is ahead: what's shown is where it is now
    static float GetLateMs(const CPhysical* pPhysical);
};

// its own place in its matrix and not the shown one, around what the sync does with it between its turns
class CWorldTickPlace
{
public:
    CWorldTickPlace(CPhysical* pPhysical);
    ~CWorldTickPlace();

private:
    CPhysical* m_pPhysical;
};

// the time since the entity's last turn as the frame's, around what's done with it
class CWorldTickTime
{
public:
    CWorldTickTime(CEntity* pEntity);
    ~CWorldTickTime();

private:
    bool m_bSet;
    float m_fStep;
    uint32 m_nMs;
    uint32 m_nTicks30;
    uint32 m_nPrevious;
};
