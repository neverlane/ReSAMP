#include "AETwinLoopSoundManager.h"

#include "../../Core/Timer.h"
#include "../AESoundManager.h"
#include "../Hardware/AEAudioUtility.h"

void CAETwinLoopSoundEntity::Initialise(int16 BankSlotID, int16 FirstSoundID, int16 SecondSoundID, CAEAudioEntity* pAudioEntity, uint16 MinSwapTime, uint16 MaxSwapTime,
                                        int16 StartPercentFirst, int16 StartPercentSecond)
{
    m_BankSlotID = BankSlotID;
    m_FirstSoundID = FirstSoundID;
    m_SecondSoundID = SecondSoundID;
    m_pAudioEntity = pAudioEntity;

    m_MinSwapTime = MinSwapTime;
    m_MaxSwapTime = MaxSwapTime;
    m_bPlayingFirst = true;

    m_pFirstSoundPtr = NULL;
    m_pSecondSoundPtr = NULL;

    m_StartPercentFirst = StartPercentFirst;
    m_StartPercentSecond = StartPercentSecond;

    m_bCurrentlyInUse = true;
}

void CAETwinLoopSoundEntity::StopSound()
{
    if (m_pFirstSoundPtr)
        m_pFirstSoundPtr->StopSound();

    if (m_pSecondSoundPtr)
        m_pSecondSoundPtr->StopSound();
}

void CAETwinLoopSoundEntity::StopSoundAndForget()
{
    if (m_pFirstSoundPtr)
    {
        m_pFirstSoundPtr->StopSoundAndForget();
        m_pFirstSoundPtr = NULL;
    }

    if (m_pSecondSoundPtr)
    {
        m_pSecondSoundPtr->StopSoundAndForget();
        m_pSecondSoundPtr = NULL;
    }

    m_bCurrentlyInUse = false;
}

void CAETwinLoopSoundEntity::UpdateTwinLoopSound(CVector Position, float Volume, float RelativeFrequency)
{
    if (m_pFirstSoundPtr)
    {
        m_pFirstSoundPtr->SetPosition(Position);
        if (m_bPlayingFirst)
            m_pFirstSoundPtr->SetEmittedVolume(Volume);
        m_pFirstSoundPtr->SetRelativeFrequency(RelativeFrequency);
    }

    if (m_pSecondSoundPtr)
    {
        m_pSecondSoundPtr->SetPosition(Position);
        if (!m_bPlayingFirst)
            m_pSecondSoundPtr->SetEmittedVolume(Volume);
        m_pSecondSoundPtr->SetRelativeFrequency(RelativeFrequency);
    }
}

void CAETwinLoopSoundEntity::SetEmittedVolume(float ev)
{
    if (m_pFirstSoundPtr)
    {
        if (m_bPlayingFirst)
            m_pFirstSoundPtr->SetEmittedVolume(ev);
    }

    if (m_pSecondSoundPtr)
    {
        if (!m_bPlayingFirst)
            m_pSecondSoundPtr->SetEmittedVolume(ev);
    }
}

float CAETwinLoopSoundEntity::GetEmittedVolume()
{
    if (m_pFirstSoundPtr)
    {
        if (m_bPlayingFirst)
            return m_pFirstSoundPtr->GetEmittedVolume();
    }

    if (m_pSecondSoundPtr)
    {
        if (!m_bPlayingFirst)
            return m_pSecondSoundPtr->GetEmittedVolume();
    }

    return AE_VOLUME_SILENT;
}

CAETwinLoopSoundEntity::CAETwinLoopSoundEntity(int16 BankSlotID, int16 FirstSoundID, int16 SecondSoundID, CAEAudioEntity* pAudioEntity, uint16 MinSwapTime, uint16 MaxSwapTime,
                                               int16 StartPercentFirst, int16 StartPercentSecond)
{
    m_BankSlotID = BankSlotID;
    m_FirstSoundID = FirstSoundID;
    m_SecondSoundID = SecondSoundID;
    m_pAudioEntity = pAudioEntity;

    m_MinSwapTime = MinSwapTime;
    m_MaxSwapTime = MaxSwapTime;
    m_bPlayingFirst = true;

    m_pFirstSoundPtr = NULL;
    m_pSecondSoundPtr = NULL;

    m_StartPercentFirst = StartPercentFirst;
    m_StartPercentSecond = StartPercentSecond;

    m_bCurrentlyInUse = true;
}

CAETwinLoopSoundEntity::~CAETwinLoopSoundEntity()
{
    if (GetCurrentlyInUse())
        StopSoundAndForget();
}

void CAETwinLoopSoundEntity::SwapSounds()
{
    if (m_pFirstSoundPtr && m_pSecondSoundPtr)
    {
        if (m_bPlayingFirst)
        {
            m_pSecondSoundPtr->SetEmittedVolume(m_pFirstSoundPtr->GetEmittedVolume());
            m_pFirstSoundPtr->SetEmittedVolume(AE_VOLUME_SILENT);
            m_bPlayingFirst = false;
        }
        else
        {
            m_pFirstSoundPtr->SetEmittedVolume(m_pSecondSoundPtr->GetEmittedVolume());
            m_pSecondSoundPtr->SetEmittedVolume(AE_VOLUME_SILENT);
            m_bPlayingFirst = true;
        }

        m_SwapTime = CTimer::GetCurrentTimeInPauseMode() + CAEAudioUtility::GetRandomNumberInRange(m_MinSwapTime, m_MaxSwapTime);
    }
}

bool CAETwinLoopSoundEntity::DoSoundsSwitchThisFrame()
{
    if (CTimer::GetCurrentTimeInPauseMode() > m_SwapTime)
        return true;
    return false;
}

void CAETwinLoopSoundEntity::PlayTwinLoopSound(CVector Position, float Volume, float RelativeFrequency, float RollOffFactor, float Doppler, uint16 Environment)
{
    CAESound LocalSound;
    int16 SoundStartPos;

    if (m_pFirstSoundPtr)
        m_pFirstSoundPtr->StopSoundAndForget();

    if (m_pSecondSoundPtr)
        m_pSecondSoundPtr->StopSoundAndForget();

    if (m_StartPercentFirst != -1)
        SoundStartPos = m_StartPercentFirst;
    else
        SoundStartPos = CAEAudioUtility::GetRandomNumberInRange(0, 99);

    LocalSound.Initialise(m_BankSlotID, m_FirstSoundID, this, Position, Volume, RollOffFactor, RelativeFrequency, Doppler, 0,
                          Environment | SOUND_REQUEST_UPDATES | SOUND_START_PERCENTAGE, 0.0f, 0);
    LocalSound.SetPlayTime(SoundStartPos);
    m_pFirstSoundPtr = AESoundManager.RequestNewSound(&LocalSound);

    if (m_StartPercentSecond != -1)
        SoundStartPos = m_StartPercentSecond;
    else
        SoundStartPos = CAEAudioUtility::GetRandomNumberInRange(0, 99);

    LocalSound.Initialise(m_BankSlotID, m_SecondSoundID, this, Position, AE_VOLUME_SILENT, RollOffFactor, RelativeFrequency, Doppler, 0,
                          Environment | SOUND_REQUEST_UPDATES | SOUND_START_PERCENTAGE, 0.0f, 0);
    LocalSound.SetPlayTime(SoundStartPos);
    m_pSecondSoundPtr = AESoundManager.RequestNewSound(&LocalSound);

    m_SwapTime = CTimer::GetCurrentTimeInPauseMode() + CAEAudioUtility::GetRandomNumberInRange(m_MinSwapTime, m_MaxSwapTime);
    m_bPlayingFirst = true;
}

void CAETwinLoopSoundEntity::UpdateParameters(CAESound* pSound, int16 PlayPosition)
{
    if (PlayPosition == -1)
    {
        if (pSound == m_pFirstSoundPtr)
            m_pFirstSoundPtr = NULL;
        if (pSound == m_pSecondSoundPtr)
            m_pSecondSoundPtr = NULL;
    }

    if (pSound == m_pFirstSoundPtr)
    {
        if (CTimer::GetCurrentTimeInPauseMode() > m_SwapTime)
            SwapSounds();
    }
}
