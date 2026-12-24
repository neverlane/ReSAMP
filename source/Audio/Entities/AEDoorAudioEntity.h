#pragma once

#include "../../Core/_types.h"
#include "../AEBasicDefinitions.h"
#include "AEAudioEntity.h"

class CAESound;
class CPhysical;
class CVector;

class CAEDoorAudioEntity : public CAEAudioEntity
{
    uint32 m_nLastGarageDoorEventTimeMs;
    uint32 m_nLastEntryExitDoorEventTimeMs;

public:
    CAEDoorAudioEntity()
    {
        m_nLastGarageDoorEventTimeMs = 0;
        m_nLastEntryExitDoorEventTimeMs = 0;
    }
    ~CAEDoorAudioEntity() {}
    static void StaticInitialise();
    void Reset();
    void AddAudioEvent(tAudioEvent AudioEvent, CVector& vPosition, float fVolumeOffsetdB, float fFrequencyScaling);
    void AddAudioEvent(tAudioEvent AudioEvent, CPhysical* pPhysical);
    virtual void UpdateParameters(CAESound* pSound, int16 PlayTime);

private:
    void PlayDoorSound(short SoundID, tAudioEvent AudioEvent, CVector& vPosition, float fVolumeOffsetdB, float fFrequencyScaling);
};
