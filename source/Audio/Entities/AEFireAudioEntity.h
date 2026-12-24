#pragma once

#include "../../Core/_types.h"
#include "../AEBasicDefinitions.h"
#include "AEAudioEntity.h"

class CAESound;
class CVector;
class FxSystem_c;

class CAEFireAudioEntity : public CAEAudioEntity
{
    static int8 m_snLastFireFrequencyIndex;
    CAESound* m_pFireSound;
    CAESound* m_pFireSound2;
    FxSystem_c* m_pParentEffectSystem;

public:
    CAEFireAudioEntity()
    {
        m_pParentEffectSystem = NULL;
    }
    ~CAEFireAudioEntity() {}
    static void StaticInitialise();
    void Initialise(FxSystem_c* pParent);
    void Terminate();
    void AddAudioEvent(tAudioEvent AudioEvent, CVector& vPosition);
    virtual void UpdateParameters(CAESound* pSound, int16 PlayTime);

private:
    void PlayFireSounds(tAudioEvent AudioEvent, CVector& vPosition);
    void PlayWaterSounds(tAudioEvent AudioEvent, CVector& vPosition);
};
