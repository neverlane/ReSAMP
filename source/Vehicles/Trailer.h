#pragma once

#include "../Collision/ColPoint.h"
#include "../Core/_types.h"
#include "Automobile.h"

class CColPoint;
class CEntity;
class CVector;
class CVehicle;

#define TRAILER_NO_SUPPORTS (-1000.0f)            // m_fSupportExtension for a trailer that needs no supports (the baggage trailers): NoSupportRequired
// the col lines are the four wheels', then the left support's and the right's
#define NUM_TRAILER_SUPPORTS 2
#define TRAILER_SUPPORT_LINE_LEFT 4
#define TRAILER_SUPPORT_LINE_RIGHT 5
#define NUM_TRAILER_LINES 6
#define TRAILER_TOW_SCAN_RANGE 10.0f            // ScanForTowLink's search radius around the tow hitch
#define TRAILER_TOW_SCAN_MAX_ENTITIES 16

class CTrailer : public CAutomobile
{
public:
    CColPoint m_aSupportColPoints[NUM_TRAILER_SUPPORTS];
    float m_aSupportRatios[NUM_TRAILER_SUPPORTS];
    float m_fSupportStartZ;
    float m_fSupportExtension;
    float m_fSupportMinRatio;
    static constexpr float m_fTrailerSuspensionForce = 1.5f;
    static constexpr float m_fTrailerDampingForce = 0.1f;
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
