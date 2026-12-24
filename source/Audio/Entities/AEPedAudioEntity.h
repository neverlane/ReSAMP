#pragma once

#include "../../Core/_types.h"
#include "../AEBasicDefinitions.h"
#include "AEAudioEntity.h"
#include "AETwinLoopSoundManager.h"

class CAESound;
class CEntity;
class CPed;
class CPhysical;

class CAEPedAudioEntity : public CAEAudioEntity
{
    bool m_bInitialised;
    short m_nLastSwimSplashSoundID;
    uint32 m_nLastSwimWakeTriggerTimeMs;
    float m_fCurrentJetPackThrustVolume;
    float m_fCurrentJetPackGasVolume;
    float m_fCurrentJetPackRoarVolume;
    float m_fCurrentJetPackRoarFrequency;
    CPed* m_pParentPed;
    bool m_bJetPackOn;
    CAESound* m_pJetPackThrustSound;
    CAESound* m_pJetPackGasSound;
    CAESound* m_pJetPackRoarSound;
    CAETwinLoopSoundEntity m_ShirtFlapTwinLoopSound;
    CAESound* m_pWindRushSound;
    float m_fCurrentShirtFlapVolume;

public:
    CAEPedAudioEntity()
    {
        m_pParentPed = NULL;
        m_bInitialised = false;
        m_pJetPackThrustSound = NULL;
        m_pJetPackGasSound = NULL;
        m_pJetPackRoarSound = NULL;
    }
    ~CAEPedAudioEntity() {}
    void AddAudioEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fRelativeFrequency, CPhysical* pTargetPhysical, uint8 TargetSurfaceType,
                       tAudioEvent SecondaryAudioEvent, uint32 PlayDelayMs);
    virtual void UpdateParameters(CAESound* pSound, int16 PlayTime);
    void Service();
    void TurnOnJetPack();
    void TurnOffJetPack();
    void UpdateJetPack(float fThrust, float fAngle);
    void StopJetPackSound();
    static void StaticInitialise();
    void Initialise(CEntity* pPed);
    void Terminate();
    bool IsInitialised()
    {
        return m_bInitialised;
    }

private:
    void HandleFootstepEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fRelativeFrequency, uint8 ForcedSurfaceType);
    void HandleSkateEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fRelativeFrequency);
    void HandleLandingEvent(tAudioEvent AudioEvent);
    void HandlePedSwing(tAudioEvent AudioEvent, tAudioEvent SecondaryAudioEvent, uint32 PlayDelayMs);
    void HandlePedHit(tAudioEvent AudioEvent, CPhysical* pTargetPhysical, uint8 TargetSurfaceType, float fVolumeOffsetdB, uint32 PlayDelayMs);
    void HandlePedJacked(tAudioEvent AudioEvent);
    void HandleSwimSplash(tAudioEvent AudioEvent);
    void HandleSwimWake(tAudioEvent AudioEvent);
    void PlayShirtFlap(float fVolume, float fFrequency);
};
