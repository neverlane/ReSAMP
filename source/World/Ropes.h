#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

class CEntity;
class CObject;
class CPhysical;

// CRope::RopeType: the winches hanging from helicopters, the cranes' ropes and the others (the SWAT peds' ropes)
enum
{
    ROPETYPE_NONE,
    ROPETYPE_WINCHMAGNET,
    ROPETYPE_WINCHPEOPLEPICKUP,
    ROPETYPE_RCHELI,
    ROPETYPE_CRANEDOCKS,
    ROPETYPE_CRANEBUILDINGSITE,
    ROPETYPE_CRANEQUARRY,
    ROPETYPE_CRANELASVEGAS,
    ROPETYPE_OTHER,
};

// CRopes::PlayerControlsCrane: which crane the player is working
enum
{
    CONTROL_NONE,
    CONTROL_DOCKCRANE,
    CONTROL_BUILDINGSITECRANE,
    CONTROL_LASVEGASCRANE,
    CONTROL_QUARRYCRANE,
};

// a rope's points (aCoors, aSpeeds: point 0 is where it hangs from, the last one its end) and the ropes there can be
// (CRopes::aRopes)
#define ROPE_NUM_POINTS 32
#define MAX_ROPES 8

class CRope
{
public:
    CVector aCoors[ROPE_NUM_POINTS];
    CVector aSpeeds[ROPE_NUM_POINTS];
    uintptr_t ID;
    float GroundHeight;
    float m_RopeLength;
    float m_SegmentLength;
    CPhysical* pConnectedTo;
    CObject* m_pWinchHookObject;
    CPhysical* m_pWinchCarriedObject;
    float m_fWinchHeight;
    uint32 TimeToBeKeptAliveTill;
    uint8 FixedAtNode;
    uint8 RopeType;
    uint8 m_WinchDisabled;
    uint8 bUpdatedThisFrame : 1;
    uint8 bWeightInRope : 1;
    uint8 bSitOnGround : 1;
    bool DoControlsApply();
    void Update();
    void Render();
    void Remove();
    bool UpdateWeightInRope(CVector WeightCoors, float RelativeWeight, CVector* pNewWeightCoors);
    void CreateHookObjectForRope();
    void ReleasePickedUpObject();
};

class CRopes
{
public:
    static CRope aRopes[MAX_ROPES];
    static int32 PlayerControlsCrane;
    static void Init();
    static void Update();
    static void Render();
    static void Shutdown();
    static int32 RegisterRope(uintptr_t ID, uint32 ArgRopeType, CVector Coors, bool bKeepAliveForAWhile, uint8 ArgFixedAtNode, bool bArgSitOnGround, CPhysical* pArgConnectedTo,
                              int32 LifeTime);
    static bool IsCarriedByRope(CPhysical* pPhysical);
    static int32 FindRope(uintptr_t ID);
    static float FindPickUpHeight(CEntity* pCarried);
};
