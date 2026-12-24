#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"
#include "../AEBasicDefinitions.h"
#include "AEAudioEntity.h"
#include "AEDoorAudioEntity.h"
#include "AEExplosionAudioEntity.h"

#define NUM_MISSION_AUDIO_SLOTS 4

class CAESound;
class CPhysical;
class CVector;

typedef struct
{
    CVector vAudioPosition;
    CPhysical* pAttachedPhysical;
    CAESound* pSound;
    tAudioEvent AudioEvent;
    int BankID;
    int SoundID;
} tMissionSlotSettings;

class CAEScriptAudioEntity : public CAEAudioEntity
{
    bool m_bMiniGameOneShotTriggered;
    bool m_bInACrane;
    int8 m_nMeshGateTriggerCount;
    uint32 m_nLastMiniGameLoopTriggerTimeMs;
    float m_fCraneVolume;
    float m_fCraneFrequencyScaling;
    float m_fMissionSoundEnvelopePhase;
    tMissionSlotSettings m_MissionSlotSettings[NUM_MISSION_AUDIO_SLOTS];
    CPhysical* m_pCrane;
    CAEDoorAudioEntity m_DoorAudioEntity;
    CAEExplosionAudioEntity m_ExplosionAudioEntity;

public:
    CAEScriptAudioEntity()
    {
        m_nLastMiniGameLoopTriggerTimeMs = 0;
        m_nMeshGateTriggerCount = 0;
        m_bMiniGameOneShotTriggered = false;
        m_fCraneVolume = 0.0f;
        m_fCraneFrequencyScaling = 1.0f;
        m_pCrane = NULL;
        m_bInACrane = false;
        m_fMissionSoundEnvelopePhase = 0.0f;
    }
    ~CAEScriptAudioEntity() {}
    void Initialise();
    void Reset();
    void Service();
    virtual void UpdateParameters(CAESound* pSound, int16 PlayTime);
    void PreloadMissionAudio(uint8 Slot, tAudioEvent ScriptSlotAudioEvent);
    uint8 GetMissionAudioLoadingStatus(uint8 Slot);
    void PlayLoadedMissionAudio(uint8 Slot);
    bool IsMissionAudioSampleFinished(uint8 Slot);
    tAudioEvent GetMissionAudioEvent(uint8 Slot);
    CVector* GetMissionAudioPosition(uint8 Slot);
    void ClearMissionAudio(uint8 Slot);
    void SetMissionAudioPosition(uint8 Slot, CVector& vPosition);
    void AttachMissionAudioToPhysical(uint8 Slot, CPhysical* pPhysical);
    void ReportMissionAudioEvent(uint16 Event, CVector& vPosition);
    void ReportMissionAudioEvent(uint16 Event, CPhysical* pPhysical, float fVolumeOffsetdB, float fFrequencyScaling);

private:
    void ProcessMissionAudioEvent(uint16 Event, CVector& vPosition, CPhysical* pPhysical, float fVolumeOffsetdB, float fFrequencyScaling);
    void PlayResidentSoundEvent(int16 BankSlotID, int16 BankID, int16 SoundID, uint16 Event, CVector& vPosition, CPhysical* pPhysical, float fVolumeOffsetdB,
                                float fFrequencyScaling, int16 StartPercentage, float fRolloff);
    void PlayMissionBankSound(uint16 Event, CVector& vPosition, CPhysical* pPhysical, int16 SoundID, uint8 Slot, bool bInhibitOverlap, float fVolumeOffsetdB, float fRolloff,
                              float fFrequencyScaling);
};
