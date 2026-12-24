#pragma once

#include "../../Core/_types.h"
#include "../AEBasicDefinitions.h"
#include "AEAudioEntity.h"

class CAESound;
class CVector;

class CAEExplosionAudioEntity : public CAEAudioEntity
{
    int8 m_nLastExplosionFrequencyIndex;

public:
    CAEExplosionAudioEntity()
    {
        m_nLastExplosionFrequencyIndex = 0;
    }
    ~CAEExplosionAudioEntity() {}
    static void StaticInitialise();
    void AddAudioEvent(tAudioEvent AudioEvent, CVector& vPosition, float fVolumeOffsetdB);
    virtual void UpdateParameters(CAESound* pSound, int16 PlayTime);
};
