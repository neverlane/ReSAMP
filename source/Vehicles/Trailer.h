#pragma once

#include "../Collision/ColPoint.h"
#include "../Core/_types.h"
#include "Automobile.h"

class CColPoint;
class CEntity;
class CVector;
class CVehicle;

// m_fSupportExtension for a trailer that needs no supports (the baggage trailers): NoSupportRequired
#define TRAILER_NO_SUPPORTS (-1000.0f)
// a trailer's two supports and its col lines: the four wheels' (MAX_WHEELS), then the left support's and the right's
#define NUM_TRAILER_SUPPORTS 2
#define TRAILER_SUPPORT_LINE_LEFT 4
#define TRAILER_SUPPORT_LINE_RIGHT 5
#define NUM_TRAILER_LINES 6
// ScanForTowLink's search for a vehicle to hitch to: its radius around the tow hitch and the most entities it takes
#define TRAILER_TOW_SCAN_RANGE 10.0f
#define TRAILER_TOW_SCAN_MAX_ENTITIES 16

// 0x9f4 bytes
class CTrailer : public CAutomobile
{
public:
    CColPoint m_aSupportColPoints[NUM_TRAILER_SUPPORTS]; // 0x988
    float m_aSupportRatios[NUM_TRAILER_SUPPORTS];        // 0x9e0
    float m_fSupportStartZ;                              // 0x9e8
    float m_fSupportExtension;                           // 0x9ec
    float m_fSupportMinRatio;                            // 0x9f0
    static float m_fTrailerSuspensionForce;
    static float m_fTrailerDampingForce;
    CTrailer(int, uint8);
    virtual ~CTrailer();
    virtual void SetupSuspensionLines();
    virtual void ProcessControl();
    virtual bool ProcessAI(uint32& nProcContFlags);
    virtual void ProcessSuspension();
    virtual void PreRender();
    virtual void ResetSuspension();
    virtual bool GetTowHitchPos(CVector& vecResult, bool bGenericPosOk, CVehicle* pVeh);
    virtual bool GetTowBarPos(CVector& vecResult, bool bGenericPosOk, CVehicle* pVeh);
    virtual bool SetTowLink(CVehicle* pTractor, bool bWarpPosition);
    virtual bool BreakTowLink();
    void ScanForTowLink();
    bool NoSupportRequired()
    {
        if (m_fSupportExtension == TRAILER_NO_SUPPORTS)
            return true;
        return false;
    }

protected:
    virtual int32 ProcessEntityCollision(CEntity* pEntity, CColPoint* aColPoints);
};
