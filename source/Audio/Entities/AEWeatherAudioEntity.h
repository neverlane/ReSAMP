#pragma once

#include "../../Core/_types.h"
#include "../AEBasicDefinitions.h"
#include "AEAudioEntity.h"

class CAESound;
class CAETwinLoopSoundEntity;

class CAEWeatherAudioEntity : public CAEAudioEntity
{
public:
    static float m_sfRainVolume;

private:
    int8 m_nLastThunderFrequencyIndex;
    static int16 m_snLastRainDropSoundID;
    static CAETwinLoopSoundEntity m_sRainSoundL;
    static CAETwinLoopSoundEntity m_sRainSoundR;

public:
    CAEWeatherAudioEntity()
    {
        m_nLastThunderFrequencyIndex = 0;
    }
    ~CAEWeatherAudioEntity() {}
    static void StaticInitialise();
    static void StaticReset();
    void Service();
    virtual void UpdateParameters(CAESound* pSound, int16 PlayTime);
    void AddAudioEvent(tAudioEvent AudioEvent);
};
