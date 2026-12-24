#include "AEDoorAudioEntity.h"

#include "../../Core/Maths/Vector.h"
#include "../../Core/Timer.h"
#include "../../World/Entity/Physical.h"
#include "../AESoundManager.h"
#include "../GameAudioEvents.h"
#include "../Hardware/AEAudioHardware.h"
#include "../SoundBankSlots.h"
#include "../SoundBanks.h"
#include "../Sounds.h"
// for MIN_HORIZONTAL_ACCEL
#include "../../World/Camera/Camera.h"

void CAEDoorAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_DOORS, SND_BANK_SLOT_DOORS);
}

void CAEDoorAudioEntity::Reset()
{
    m_nLastGarageDoorEventTimeMs = 0;
    m_nLastEntryExitDoorEventTimeMs = 0;

    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
}

void CAEDoorAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CVector& vPosition, float fVolumeOffsetdB, float fFrequencyScaling)
{
    uint32 CurrentTimeMs = CTimer::GetTimeInMilliseconds();

    switch (AudioEvent)
    {
        case AUDIO_EVENT_GARAGE_DOOR_OPENING:
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AudioEvent, this))
            {
                AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);

                if (CurrentTimeMs > m_nLastGarageDoorEventTimeMs + 300)
                    PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LIMITS, AudioEvent, vPosition, fVolumeOffsetdB, 0.79f);

                PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LOOP, AudioEvent, vPosition, fVolumeOffsetdB, fFrequencyScaling);
            }
            m_nLastGarageDoorEventTimeMs = CurrentTimeMs;
            break;
        case AUDIO_EVENT_GARAGE_DOOR_OPENED:
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AudioEvent, this))
            {
                if (AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_OPENING, this))
                {
                    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
                    PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LIMITS, AudioEvent, vPosition, fVolumeOffsetdB, 1.0f);
                }
            }
            m_nLastGarageDoorEventTimeMs = CurrentTimeMs;
            break;
        case AUDIO_EVENT_GARAGE_DOOR_CLOSING:
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AudioEvent, this))
            {
                AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);

                if (CurrentTimeMs > m_nLastGarageDoorEventTimeMs + 300)
                    PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LIMITS, AudioEvent, vPosition, fVolumeOffsetdB, 1.0f);

                PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LOOP, AudioEvent, vPosition, fVolumeOffsetdB, fFrequencyScaling);
            }
            m_nLastGarageDoorEventTimeMs = CurrentTimeMs;
            break;
        case AUDIO_EVENT_GARAGE_DOOR_CLOSED:
            if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AudioEvent, this))
            {
                if (AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_CLOSING, this))
                {
                    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
                    PlayDoorSound(SND_GENRL_DOORS_GARAGE_DOOR_LIMITS, AudioEvent, vPosition, fVolumeOffsetdB, 0.79f);
                }
            }
            m_nLastGarageDoorEventTimeMs = CurrentTimeMs;
            break;
    }
}

void CAEDoorAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CPhysical* pPhysical)
{
    uint32 CurrentTimeMs = CTimer::GetTimeInMilliseconds();

    if (AudioEvent == AUDIO_EVENT_ENTRY_EXIT_DOOR_MOVING)
    {
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_ENTRY_EXIT_DOOR_MOVING, this) && CurrentTimeMs > m_nLastEntryExitDoorEventTimeMs + 4000)
        {
            PlayDoorSound(SND_GENRL_DOORS_DOOR_OPEN, AUDIO_EVENT_ENTRY_EXIT_DOOR_MOVING, pPhysical->GetPosition(), 0.0f, 1.0f);

            m_nLastEntryExitDoorEventTimeMs = CurrentTimeMs;
        }
    }
}

void CAEDoorAudioEntity::UpdateParameters(CAESound* pSound, int16 PlayTime)
{
    uint32 CurrentTimeMs = CTimer::GetTimeInMilliseconds();

    if (PlayTime > 0)
    {
        if (pSound->GetAudioEvent() == AUDIO_EVENT_GARAGE_DOOR_OPENING)
        {
            if (CurrentTimeMs > m_nLastGarageDoorEventTimeMs + 10000)
            {
                AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENED, *pSound->GetpPosition(), 0.0f, 1.0f);
                pSound->StopSoundAndForget();
            }
            else if (AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_OPENED, this))
                pSound->StopSoundAndForget();
        }
        else if (pSound->GetAudioEvent() == AUDIO_EVENT_GARAGE_DOOR_CLOSING)
        {
            if (CurrentTimeMs > m_nLastGarageDoorEventTimeMs + 10000)
            {
                AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_CLOSED, *pSound->GetpPosition(), 0.0f, 1.0f);
                pSound->StopSoundAndForget();
            }
            else if (AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_GARAGE_DOOR_CLOSED, this))
                pSound->StopSoundAndForget();
        }
    }
}

void CAEDoorAudioEntity::PlayDoorSound(short SoundID, tAudioEvent AudioEvent, CVector& vPosition, float fVolumeOffsetdB, float fFrequencyScaling)
{
    bool bFrontend = false;
    float fEventVolume;
    CVector vSoundPosition;
    CAESound LocalSound;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_DOORS, SND_BANK_SLOT_DOORS))
    {
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_DOORS, SND_BANK_SLOT_DOORS);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    if (vPosition == CVector(AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION) || vPosition == CVector(0.0f, 0.0f, 0.0f))
    {
        vSoundPosition = CVector(0.0f, 1.0f, 0.0f);
        bFrontend = true;
    }
    else
        vSoundPosition = vPosition;

    LocalSound.Initialise(SND_BANK_SLOT_DOORS, SoundID, this, vSoundPosition, fEventVolume, 2.0f, fFrequencyScaling, 1.0f, 0, 4, 0.0f, 0);
    LocalSound.SetIndividualEnvironment(1, bFrontend);
    LocalSound.SetAudioEvent(AudioEvent);
    AESoundManager.RequestNewSound(&LocalSound);
}
