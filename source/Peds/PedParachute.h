#pragma once

#include "../Core/Maths/Vector.h"

class CPed;
class CPad;
class CObject;

// native port of main.scm's PLAYER_PARACHUTE streamed script, one per ped. Peds/PlayerPed.cpp ticks it for peds with
// a pad; the script's globals and locals are kept per ped as members (named after the script's variables)
class CPedParachute
{
public:
    enum eState
    {
        PARACHUTE_NONE,
        PARACHUTE_SKYDIVE,
        PARACHUTE_DIE,
        PARACHUTE_OPEN,
        PARACHUTE_LAND,
        PARACHUTE_LAND_WATER,
        PARACHUTE_CANCEL,
        PARACHUTE_ABORT_SKYDIVE,
    };
    enum eObjectState
    {
        CHUTE_NONE,
        CHUTE_MODEL_REQUESTED,
        CHUTE_ATTACHED,
        CHUTE_ARMED,
    };
    enum
    {
        MAX_PARACHUTES = 8
    };

    static void Update(CPed* pPed, CPad* pPad);            // a NULL pad reads as sticks centred and no buttons
    static void Remove(CPed* pPed);                        // the ped is going away: drop its chute without touching its weapons
    static CPedParachute* Find(const CPed* pPed);
    int32 GetState() const
    {
        return m_state;
    }

private:
    CPed* m_pPed;
    CPad* m_pPad;                     // the pad last read, NULL without one
    int32 m_state;                    // $1513
    int32 m_objectState;              // $1497
    int32 m_step;                     // 0@
    float m_heading;                  // 1@, degrees
    float m_roll;                     // 2@
    float m_pitch;                    // 3@
    float m_forward;                  // 4@
    float m_openForward;              // 5@
    float m_openVelZ;                 // 6@
    int32 m_anim;                     // 15@
    CObject* m_pChute;                // 17@
    int32 m_time18;                   // 18@
    int32 m_time19;                   // 19@
    CObject* m_pCollision;            // 20@
    float m_pitchRate;                // 25@
    float m_rollRate;                 // 26@
    int32 m_timer;                    // 32@ (timera)
    CVector m_velocity;               // $1507-$1509
    float m_minVelZ;                  // $8268
    int32 m_openSoundTime;            // $8270
    bool m_bWaiting;                  // inside the script's wait 0 while the chute opens
    bool m_bHasChuteModel;
    bool m_bHasAnims;

    static CPedParachute ms_aParachutes[MAX_PARACHUTES];

    static CPedParachute* Add(CPed* pPed);
    void Reset();
    void Process(CPad* pPad);
    void ProcessSkydive(CPad* pPad);
    void ProcessOpen(CPad* pPad, bool bResumed);
    void ProcessLand();
    void Terminate();
    void EndSkydive();
    void DeleteObjects();
    void RequestChuteModel();
    void ReleaseChuteModel();
    void RequestAnims();
    void ReleaseAnims();
    void SetRotation(float x, float y, float z);
};
