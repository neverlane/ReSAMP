#include "AEFireAudioEntity.h"

#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/Timer.h"
#include "../../Renderer/World/Effects/FxSystem.h"
#include "../AESoundManager.h"
#include "../GameAudioEvents.h"
#include "../Hardware/AEAudioHardware.h"
#include "../Hardware/AEAudioUtility.h"
#include "../SoundBankSlots.h"
#include "../SoundBanks.h"
#include "../Sounds.h"

float gfFireFrequencyVariations[5] = {1.16f, 1.08f, 1.0f, 0.92f, 0.84f};

int8 CAEFireAudioEntity::m_snLastFireFrequencyIndex;

void CAEFireAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS);
}

void CAEFireAudioEntity::Initialise(FxSystem_c* pParent)
{
    m_pParentEffectSystem = pParent;

    m_pFireSound = NULL;
    m_pFireSound2 = NULL;
}

void CAEFireAudioEntity::Terminate()
{
    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);

    m_pParentEffectSystem = NULL;
}

void CAEFireAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CVector& vPosition)
{
    switch (AudioEvent)
    {
        case AUDIO_EVENT_FIRE_HYDRANT:
            if (m_pParentEffectSystem && !m_pFireSound && !m_pFireSound2)
                PlayWaterSounds(AUDIO_EVENT_FIRE_HYDRANT, vPosition);
            break;
        case AUDIO_EVENT_SMOKE_FLARE:
        case AUDIO_EVENT_TEARGAS:
        case AUDIO_EVENT_HELI_DUST:
            break;
        default:
            if (m_pParentEffectSystem && !m_pFireSound)
                PlayFireSounds(AudioEvent, vPosition);
            break;
    }
}

void CAEFireAudioEntity::UpdateParameters(CAESound* pSound, int16 PlayTime)
{
    float fOldEmittedVolume;
    rw::Matrix mFireMatrix;

    if (PlayTime > 0)
    {
        if (m_pParentEffectSystem)
        {
            m_pParentEffectSystem->GetCompositeMatrix(&mFireMatrix);
            pSound->SetPosition(mFireMatrix.pos);
        }

        if (pSound->GetAudioEvent() == 1)
        {
            fOldEmittedVolume = pSound->GetEmittedVolume();
            if (fOldEmittedVolume < pSound->GetClientVariable())
                pSound->SetEmittedVolume(MIN(fOldEmittedVolume + 2.0f * CTimer::GetTimeStepRatio30(), pSound->GetClientVariable()));
            else
                pSound->SetAudioEvent(2);
        }
        else if (pSound->GetAudioEvent() == 2)
        {
            fOldEmittedVolume = pSound->GetEmittedVolume();
            if (fOldEmittedVolume > -30.0f)
                pSound->SetEmittedVolume(fOldEmittedVolume - 0.75f * CTimer::GetTimeStepRatio30());
            else
                pSound->StopSoundAndForget();
        }
        else if (pSound->GetAudioEvent() == 4)
        {
            if (m_pParentEffectSystem && m_pParentEffectSystem->GetPlayStatus() == FX_STOPPED)
                pSound->SetEmittedVolume(AE_VOLUME_SILENT);
        }
        else if (pSound->GetAudioEvent() == 3)
        {
            if (m_pParentEffectSystem && m_pParentEffectSystem->GetPlayStatus() == FX_STOPPED)
            {
                fOldEmittedVolume = pSound->GetEmittedVolume();
                if (fOldEmittedVolume > AE_VOLUME_SILENT)
                    pSound->SetEmittedVolume(fOldEmittedVolume - 1.0f * CTimer::GetTimeStepRatio30());
            }
        }
    }
    else if (PlayTime == -1)
    {
        if (pSound == m_pFireSound)
            m_pFireSound = NULL;
        else if (pSound == m_pFireSound2)
            m_pFireSound2 = NULL;
    }
}

void CAEFireAudioEntity::PlayFireSounds(tAudioEvent AudioEvent, CVector& vPosition)
{
    int8 FireFrequencyIndex;
    float fEventVolume;
    CAESound LocalSound;

    FireFrequencyIndex = (m_snLastFireFrequencyIndex + 1) % 5;
    m_snLastFireFrequencyIndex = FireFrequencyIndex;

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_FIRE_LOOP, this, vPosition, fEventVolume, 2.0f, gfFireFrequencyVariations[FireFrequencyIndex], 1.0f, 0, 4,
                          0.0f, 0);
    m_pFireSound = AESoundManager.RequestNewSound(&LocalSound);

    if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
    {
        LocalSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_THRUST, this, vPosition, fEventVolume - 17.0f, 2.0f,
                              gfFireFrequencyVariations[FireFrequencyIndex] * 0.6f, 1.0f, 0, 4, 0.0f, 0);
        LocalSound.SetAudioEvent(1);
        LocalSound.SetClientVariable(fEventVolume + 3.0f);
        AESoundManager.RequestNewSound(&LocalSound);
    }
    else
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN);
}

void CAEFireAudioEntity::PlayWaterSounds(tAudioEvent AudioEvent, CVector& vPosition)
{
    float fEventVolume;
    CAESound LocalSound;

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_WATER_LOOP, this, vPosition, fEventVolume, 2.0f, 0.75f, 0.6f, 0, 4, 0.0f, 0);
    LocalSound.SetAudioEvent(3);
    // one ulp above 0.06f
    LocalSound.SetFrequencyVariance(0.060000002f);
    m_pFireSound = AESoundManager.RequestNewSound(&LocalSound);

    LocalSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, this, vPosition, fEventVolume + 20.0f, 2.0f, 1.78f, 0.6f, 0, 4, 0.0f, 0);
    LocalSound.SetFrequencyVariance(0.060000002f);
    LocalSound.SetAudioEvent(4);
    m_pFireSound2 = AESoundManager.RequestNewSound(&LocalSound);
}
