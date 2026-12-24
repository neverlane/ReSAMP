#include "AEWaterCannonAudioEntity.h"

#include "../../Renderer/World/Effects/WaterCannon.h"
#include "../AESoundManager.h"
#include "../Hardware/AEAudioHardware.h"
#include "../Hardware/AEAudioUtility.h"
#include "../SoundBankSlots.h"
#include "../SoundBanks.h"
#include "../Sounds.h"
// for MIN_HORIZONTAL_ACCEL
#include "../../World/Camera/Camera.h"

// the sounds' settings
static const float AE_WATER_CANNON_SQUIRT_1_VOLUME = 6.0f;
static const float AE_WATER_CANNON_SQUIRT_1_FREQUENCY = 1.78f;
static const float AE_WATER_CANNON_SQUIRT_1_ROLL_OFF = 2.0f;

static const float AE_WATER_CANNON_SQUIRT_2_VOLUME = -9.0f;
static const float AE_WATER_CANNON_SQUIRT_2_FREQUENCY = 0.5f;
static const float AE_WATER_CANNON_SQUIRT_2_ROLL_OFF = 2.0f;

static const float AE_WATER_CANNON_SPLASH_VOLUME = -3.0f;
static const float AE_WATER_CANNON_SPLASH_FREQUENCY = 1.0f;
static const float AE_WATER_CANNON_SPLASH_ROLL_OFF = 2.0f;

void CAEWaterCannonAudioEntity::Initialise(CWaterCannon* pWaterCannon)
{
    m_pGameEntity = (CEntity*)pWaterCannon;

    ClearSplashInfo();

    m_bInitialised = true;
}

void CAEWaterCannonAudioEntity::Terminate()
{
    int16 i;
    for (i = 0; i < AE_WATER_CANNON_MAX; i++)
        UpdateGenericWaterCannonSound(false, i, -1, -1, 1.0f, AE_VOLUME_SILENT, m_vSplashPosition, 1.0f);
}

void CAEWaterCannonAudioEntity::UpdateParameters(CAESound* pSound, int16 PlayTime)
{
    int16 i;
    if (PlayTime == -1)
    {
        for (i = 0; i < AE_WATER_CANNON_MAX; i++)
        {
            if (m_WaterCannonSounds[i].SoundPtr == pSound)
                m_WaterCannonSounds[i].SoundPtr = NULL;
        }
    }
}

void CAEWaterCannonAudioEntity::Service()
{
    bool bSquirt = false;
    CWaterCannon* pWaterCannon = (CWaterCannon*)m_pGameEntity;

    if (!m_bInitialised)
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
        return;
    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
        return;

    if (pWaterCannon->aPointsUsed[pWaterCannon->PointClosestToOrigin] && pWaterCannon->ID)
        bSquirt = true;

    UpdateGenericWaterCannonSound(bSquirt, AE_WATER_CANNON_SQUIRT_1, SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, AE_WATER_CANNON_SQUIRT_1_FREQUENCY,
                                  AE_WATER_CANNON_SQUIRT_1_VOLUME, pWaterCannon->aPoints[pWaterCannon->PointClosestToOrigin], AE_WATER_CANNON_SQUIRT_1_ROLL_OFF);
    UpdateGenericWaterCannonSound(bSquirt, AE_WATER_CANNON_SQUIRT_2, SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_WATER_LOOP, AE_WATER_CANNON_SQUIRT_2_FREQUENCY,
                                  AE_WATER_CANNON_SQUIRT_2_VOLUME, pWaterCannon->aPoints[pWaterCannon->PointClosestToOrigin], AE_WATER_CANNON_SQUIRT_2_ROLL_OFF);
    UpdateGenericWaterCannonSound(m_bCurrentlySplashing, AE_WATER_CANNON_SPLASH_1, SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_WATER_LOOP, AE_WATER_CANNON_SPLASH_FREQUENCY,
                                  AE_WATER_CANNON_SPLASH_VOLUME, m_vSplashPosition, AE_WATER_CANNON_SPLASH_ROLL_OFF);
    UpdateGenericWaterCannonSound(m_bCurrentlySplashing, AE_WATER_CANNON_SPLASH_2, SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_WATER_LOOP,
                                  AE_WATER_CANNON_SPLASH_FREQUENCY * 0.5f, AE_WATER_CANNON_SPLASH_VOLUME - 6.0f, m_vSplashPosition, AE_WATER_CANNON_SPLASH_ROLL_OFF);
}

void CAEWaterCannonAudioEntity::ClearSplashInfo()
{
    m_bCurrentlySplashing = false;
    m_vSplashPosition = CVector(0.0f, 0.0f, 0.0f);
}

void CAEWaterCannonAudioEntity::SetSplashInfo(CVector vPosition, float fStrength)
{
    m_bCurrentlySplashing = true;
    m_vSplashPosition = vPosition;
}

void CAEWaterCannonAudioEntity::UpdateGenericWaterCannonSound(bool bPlaying, int16 SoundType, int16 SlotID, int16 SoundID, float fFrequency, float fVolume, CVector vPosition,
                                                              float fRollOff)
{
    if (bPlaying)
    {
        if (m_WaterCannonSounds[SoundType].SoundPtr == NULL)
        {
            ScratchSound.Initialise(SlotID, SoundID, this, vPosition, fVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
            ScratchSound.SetRollOffFactor(fRollOff);
            ScratchSound.SetEmittedVolume(fVolume);
            ScratchSound.SetRelativeFrequency(fFrequency);
            ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
            m_WaterCannonSounds[SoundType].SoundPtr = AESoundManager.RequestNewSound(&ScratchSound);
        }
        else
        {
            m_WaterCannonSounds[SoundType].SoundPtr->SetEmittedVolume(fVolume);
            m_WaterCannonSounds[SoundType].SoundPtr->SetRelativeFrequency(fFrequency);
            m_WaterCannonSounds[SoundType].SoundPtr->SetPosition(vPosition);
        }
    }
    else
    {
        if (m_WaterCannonSounds[SoundType].SoundPtr)
            m_WaterCannonSounds[SoundType].SoundPtr->StopSound();
    }
}
