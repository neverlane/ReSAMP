#pragma once

#include "Automobile.h"

class CColModel;
class CEntity;
class CPed;
class FxSystem_c;

struct HeliSearchLight
{
    CVector vecSourcePosition;
    CVector vecTargetPosition;
    float radius;
    float brightness;
    uint32 UniqueID;
    bool ClipIfColliding;
    bool bRenderGroundLight;
    CVector vecEllipseCentre;
    CVector vecEllipseForward;
    CVector vecEllipseSide;
};

#define MAX_HELI_SEARCHLIGHTS 4            // search lights a frame draws
#define NUM_HELI_SEARCHLIGHT_SAMPLES 6
#define HELI_SEARCHLIGHT_SAMPLE_TIME 1000
// full brightness up to HELI_SEARCHLIGHT_FULL_RANGE, fading out by HELI_SEARCHLIGHT_MAX_RANGE
#define HELI_SEARCHLIGHT_FULL_RANGE 40.0f
#define HELI_SEARCHLIGHT_MAX_RANGE 60.0f
#define HELI_SEARCHLIGHT_ON_HOUR 19
#define HELI_SEARCHLIGHT_OFF_HOUR 6
// the rotor's speed, m_aWheelAngularVelocity[1]
#define HELI_ROTOR_MAX_SPEED 0.22f
#define HELI_ROTOR_SPIN_UP 0.001f
#define HELI_RC_ROTOR_SPIN_UP 0.003f
#define HELI_ROTOR_FLYING_SPEED 0.15f
#define HELI_ROTOR_SPIN_DOWN 0.00055f
#define HELI_ROTOR_WOOOP_MIN 0.0044f
#define HELI_ROTOR_WOOOP_MAX 0.154f

// the vehicle pool's slots are sized by CHeli (Pools.h)
class CHeli : public CAutomobile
{
public:
    static HeliSearchLight HeliSearchLights[MAX_HELI_SEARCHLIGHTS];
    static uint32 NumberOfSearchLights;
    static bool bHeliControlsCheat;
    float m_fYawControl;
    float m_fPitchControl;
    float m_fRollControl;
    float m_fThrottleControl;
    float m_fEngineSpeed;
    float m_fMainRotorAngle;
    float m_fRearRotorAngle;
    float m_OldSearchLightX[NUM_HELI_SEARCHLIGHT_SAMPLES];
    float m_OldSearchLightY[NUM_HELI_SEARCHLIGHT_SAMPLES];
    uint32 m_LastSearchLightSample;
    float m_SearchLightX;
    float m_SearchLightY;
    float m_SearchLightZ;
    float m_LightBrightness;
    FxSystem_c** m_GunflashFxPtrs;
    uint8 m_FiringRateMultiplier;
    bool m_bSearchLightOn;
    float m_crashAndBurnTurnSpeed;

    CHeli(int, uint8);
    virtual ~CHeli();
    virtual void ProcessControl();
    virtual void PreRender();
    virtual void Render();
    virtual void ProcessControlInputs(CPad* pPad);
    virtual void BlowUpCar(CEntity* pCulprit, bool bInACutscene);
    virtual bool SetUpWheelColModel(CColModel* pColModel)
    {
        return false;
    }
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce)
    {
        return false;
    }
    virtual void Fix();
    virtual void SetupDamageAfterLoad();
    virtual void ProcessFlyingCarStuff();
    // every frame and not only in its control: a remote one has no turn in most frames, the trees under it jumped back
    void RegisterWind();
    static void InitHelis();
    static void UpdateHelis();
    static void AddHeliSearchLight(const CVector& vecSource, const CVector& vecDest, const float radius, const float brightness, uint32 UniqueID, bool clipIfColliding,
                                   bool bRenderGroundLight);
    // once a frame, before anything is drawn: the search lights' cones, theirs and the scripts', with their lines of
    // sight, coronas and lights on the ground
    static void BeforeRender();
    static void StoreSearchLightCone(int32 UniqueID, CVector position, CVector targetPos, float radius, float brightness, bool doGroundLight, CVector* pVecEllipseCentre,
                                     CVector* pVecEllipseForward, CVector* pVecEllipseSide, float topRadius);
    static void RenderSearchLightCones();
};
