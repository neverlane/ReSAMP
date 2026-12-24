#pragma once

#include "../../Core/_types.h"
#include "AEAudioEntity.h"

class CAEAudioEntity;
class CAESound;
class CVector;

class CAETwinLoopSoundEntity : private CAEAudioEntity
{
    int16 m_BankSlotID;
    int16 m_FirstSoundID;
    int16 m_SecondSoundID;
    CAEAudioEntity* m_pAudioEntity;
    uint16 m_bCurrentlyInUse;
    uint16 m_MinSwapTime;
    uint16 m_MaxSwapTime;
    uint32 m_SwapTime;
    bool m_bPlayingFirst;
    int16 m_StartPercentFirst;
    int16 m_StartPercentSecond;
    CAESound* m_pFirstSoundPtr;
    CAESound* m_pSecondSoundPtr;

public:
    CAETwinLoopSoundEntity()
    {
        m_bCurrentlyInUse = false;
        m_pFirstSoundPtr = NULL;
        m_pSecondSoundPtr = NULL;
    }
    CAETwinLoopSoundEntity(int16, int16, int16, CAEAudioEntity*, uint16, uint16, int16, int16);
    ~CAETwinLoopSoundEntity();
    void Initialise(int16 BankSlotID, int16 FirstSoundID, int16 SecondSoundID, CAEAudioEntity* pAudioEntity, uint16 MinSwapTime, uint16 MaxSwapTime, int16 StartPercentFirst,
                    int16 StartPercentSecond);
    void StopSound();
    void StopSoundAndForget();
    bool GetCurrentlyInUse()
    {
        return m_bCurrentlyInUse;
    }
    void SetEmittedVolume(float ev);
    float GetEmittedVolume();
    virtual void UpdateParameters(CAESound* pSound, int16 PlayPosition);
    void PlayTwinLoopSound(CVector Position, float Volume, float RelativeFrequency, float RollOffFactor, float Doppler, uint16 Environment);
    void UpdateTwinLoopSound(CVector Position, float Volume, float RelativeFrequency);
    void SwapSounds();
    bool DoSoundsSwitchThisFrame();
};
