#pragma once

#include "../../Core/_types.h"
#include "../AEBasicDefinitions.h"
#include "AEAudioEntity.h"
#include "AETwinLoopSoundManager.h"

class CAESound;

class CAEFrontendAudioEntity : public CAEAudioEntity
{
    bool m_bWakeupAmplifierEventTriggered;
    int8 m_nLoadingTrackIndex;
    int16 m_BulletPassCount;
    int16 m_BulletPassBank;
    uint32 m_LastPickupEventFrame;
    uint32 m_LastPartMissionCompleteEventFrame;
    uint32 m_LastBulletPassEventFrame;
    uint32 m_nResprayStartTimeMs;
    uint32 m_nLastFrontendTimerCountTimeMs;
    CAESound* m_pWakeupAmplifierSound;
    CAETwinLoopSoundEntity m_RadioTuneSound;
    CAETwinLoopSoundEntity m_RadioTuneSoundInPause;

public:
    CAEFrontendAudioEntity() {}
    ~CAEFrontendAudioEntity() {}
    void Initialise();
    void Terminate();
    void Reset();
    bool IsLoadingTuneActive();
    void AddAudioEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fFrequencyScaling);
    virtual void UpdateParameters(CAESound* pSound, int16 PlayTime);
    bool IsRadioTuneSoundActive();
};
