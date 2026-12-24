#include "AEPedAudioEntity.h"

#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Collision/SurfaceTable.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Peds/Ped.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/Weapon.h"
#include "../../World/Camera/Camera.h"
#include "../AESoundManager.h"
#include "../AudioEngine.h"
#include "../GameAudioEvents.h"
#include "../Hardware/AEAudioHardware.h"
#include "../Hardware/AEAudioUtility.h"
#include "../SoundBankSlots.h"
#include "../SoundBanks.h"
#include "../Sounds.h"
#include "AECollisionAudioEntity.h"

#include <tracy/Tracy.hpp>

// the jetpack's tuning values: the thrust's frequencies run from 1.0 at its minimum to 0.93 at its maximum
static const float AE_JETPACK_MASTER_VOLUME = 0.0f;
static float AE_JETPACK_GAS_MIN_VOLUME = AE_VOLUME_SILENT;
static const float AE_JETPACK_GAS_MAX_VOLUME = -17.0f;
static const float AE_JETPACK_GAS_MIN_FREQ = 0.56f;
static const float AE_JETPACK_GAS_MAX_FREQ = 0.56f;
static float AE_JETPACK_THRUST_MIN_VOLUME = AE_VOLUME_SILENT;
static const float AE_JETPACK_THRUST_MAX_VOLUME = -15.0f;
static const float AE_JETPACK_THRUST_MIN_FREQ = 1.0f;
static const float AE_JETPACK_THRUST_MAX_FREQ = 0.93f;
static float AE_JETPACK_THRUST_FREQ_RANGE = AE_JETPACK_THRUST_MAX_FREQ - AE_JETPACK_THRUST_MIN_FREQ;
static const float AE_JETPACK_ROAR_MIN_VOLUME = 2.0f;
static const float AE_JETPACK_ROAR_MAX_VOLUME = 11.0f;
static const float AE_JETPACK_ROAR_MIN_FREQ = 0.4f;
static const float AE_JETPACK_ROAR_MAX_FREQ = 0.71f;
static const float AE_JETPACK_ROAR_FREQ_RANGE_ANGLE = 0.2f;
static const float AE_ROAR_DEC = 0.3f;
static const float AE_ROAR_INC = 0.3f;
static const float AE_ROAR_FREQ_INC = 0.031f;
static const float AE_ROAR_FREQ_DEC = 0.031f;
static const float AE_GAS_DEC = 7.1f;
static const float AE_GAS_INC = 6.0f;
static const float AE_THRUST_DEC = 5.0f;
static const float AE_THRUST_INC = 15.0f;

// Service's other tuning values
static const float AE_SHIRT_FLAP_SKYDIVE_FREQ = 0.5f;
static const float AE_SHIRT_FLAP_SKYDIVE_VOLUME = 4.0f;
static const float AE_SHIRT_FLAP_PARA_DECEL_VOLUME = -6.0f;
static const float AE_SHIRT_FLAP_BIKE_MAX_VOL = -10.0f;
static const float AE_SHIRT_FLAP_BMX_MAX_VOL = -17.0f;
static const float AE_SHIRT_FLAP_BIKE_MIN_FREQ = 0.8f;
static const float AE_SHIRT_FLAP_BIKE_MAX_FREQ = 1.2f;
static float AE_SHIRT_FLAP_BIKE_FREQ_RANGE = AE_SHIRT_FLAP_BIKE_MAX_FREQ - AE_SHIRT_FLAP_BIKE_MIN_FREQ;
static const float AE_SHIRT_FLAP_ON_FOOT_MAX_VOL = -16.0f;
static const float AE_SHIRT_FLAP_PARACHUTE_MAX_VOL = -7.0f;
static const float AE_SHIRT_FLAP_PARACHUTE_MIN_FREQ = 0.8f;
static const float AE_SHIRT_FLAP_PARACHUTE_MAX_FREQ = 1.6f;
static float AE_SHIRT_FLAP_PARACHUTE_FREQ_RANGE = AE_SHIRT_FLAP_PARACHUTE_MAX_FREQ - AE_SHIRT_FLAP_PARACHUTE_MIN_FREQ;
static const float AE_SHIRT_FLAP_INC = 5.0f;
static const float AE_SHIRT_FLAP_DEC = 2.0f;
// unread
static const float AE_SHIRT_FLAP2_BIKE_MIN_FREQ = 0.8f;
static const float AE_SHIRT_FLAP2_BIKE_MAX_FREQ = 1.2f;
static const float AE_SHIRT_FLAP2_PARACHUTE_MIN_FREQ = 1.0f;
static const float AE_SHIRT_FLAP2_PARACHUTE_MAX_FREQ = 1.6f;
static const float MIN_AUDIO_FLAP_SPEED_ON_FOOT = 0.5f;
static float AUDIO_FLAP_SPEED_RANGE_ON_FOOT = 1.0f - MIN_AUDIO_FLAP_SPEED_ON_FOOT;
static const float AE_WIND_SHIRT_MIN_SMOOTHED_VOLUME = -20.0f;
static const float AE_MAX_PED_SPEED = 0.7f;

void CAEPedAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING);
}

void CAEPedAudioEntity::Initialise(CEntity* pPed)
{
    m_pParentPed = (CPed*)pPed;
    m_nLastSwimSplashSoundID = 0;
    m_nLastSwimWakeTriggerTimeMs = 0;
    m_bJetPackOn = false;
    m_pJetPackThrustSound = NULL;
    m_fCurrentJetPackThrustVolume = AE_VOLUME_SILENT;
    m_pJetPackGasSound = NULL;
    m_fCurrentJetPackGasVolume = AE_VOLUME_SILENT;
    m_pWindRushSound = NULL;
    m_fCurrentShirtFlapVolume = AE_VOLUME_SILENT;
    m_bInitialised = true;
}

void CAEPedAudioEntity::UpdateJetPack(float fThrust, float fAngle)
{
    float fThrustFrequency;
    float fGasFrequency;
    float fRoarFrequency;

    if (m_bJetPackOn && m_pJetPackGasSound && m_pJetPackThrustSound && m_pJetPackRoarSound)
    {
        if (fThrust > 0.5)
        {
            m_fCurrentJetPackThrustVolume = MIN(AE_THRUST_INC + m_fCurrentJetPackThrustVolume, AE_JETPACK_THRUST_MAX_VOLUME);
            m_fCurrentJetPackGasVolume = MAX(m_fCurrentJetPackGasVolume - AE_GAS_DEC, AE_JETPACK_GAS_MIN_VOLUME);
            m_fCurrentJetPackRoarVolume = MIN(AE_ROAR_INC + m_fCurrentJetPackRoarVolume, AE_JETPACK_ROAR_MAX_VOLUME);
            m_fCurrentJetPackRoarFrequency = MIN(AE_ROAR_FREQ_INC + m_fCurrentJetPackRoarFrequency, AE_JETPACK_ROAR_MAX_FREQ);
        }
        else
        {
            m_fCurrentJetPackThrustVolume = MAX(m_fCurrentJetPackThrustVolume - AE_THRUST_DEC, AE_JETPACK_THRUST_MIN_VOLUME);
            m_fCurrentJetPackGasVolume = MIN(AE_GAS_INC + m_fCurrentJetPackGasVolume, AE_JETPACK_GAS_MAX_VOLUME);
            m_fCurrentJetPackRoarVolume = MAX(m_fCurrentJetPackRoarVolume - AE_ROAR_DEC, AE_JETPACK_ROAR_MIN_VOLUME);
            m_fCurrentJetPackRoarFrequency = MAX(m_fCurrentJetPackRoarFrequency - AE_ROAR_FREQ_DEC, AE_JETPACK_ROAR_MIN_FREQ);
        }

        fThrustFrequency = ABS(CMaths::Sin(fAngle)) * AE_JETPACK_THRUST_FREQ_RANGE + AE_JETPACK_THRUST_MIN_FREQ;
        fRoarFrequency = ABS(CMaths::Sin(fAngle)) * AE_JETPACK_ROAR_FREQ_RANGE_ANGLE + 1.0f;
        fGasFrequency = AE_JETPACK_GAS_MIN_FREQ;

        m_pJetPackThrustSound->SetEmittedVolume(m_fCurrentJetPackThrustVolume + AE_JETPACK_MASTER_VOLUME);
        m_pJetPackThrustSound->SetRelativeFrequency(fThrustFrequency);

        m_pJetPackGasSound->SetEmittedVolume(m_fCurrentJetPackGasVolume + AE_JETPACK_MASTER_VOLUME);
        m_pJetPackGasSound->SetRelativeFrequency(fGasFrequency);

        m_pJetPackRoarSound->SetEmittedVolume(m_fCurrentJetPackRoarVolume + AE_JETPACK_MASTER_VOLUME);
        m_pJetPackRoarSound->SetRelativeFrequency(fRoarFrequency * m_fCurrentJetPackRoarFrequency);
    }
}

void CAEPedAudioEntity::UpdateParameters(CAESound* pSound, int16 PlayTime)
{
    float fEventVolume, fOldEmittedVolume;

    if (pSound == m_pJetPackGasSound)
    {
        if (PlayTime == -1)
            m_pJetPackGasSound = NULL;
        else if (m_pParentPed)
            pSound->SetPosition(m_pParentPed->GetPosition());
    }
    else if (pSound == m_pJetPackThrustSound)
    {
        if (PlayTime == -1)
            m_pJetPackThrustSound = NULL;
        else if (m_pParentPed)
            pSound->SetPosition(m_pParentPed->GetPosition());
    }
    else if (pSound == m_pJetPackRoarSound)
    {
        if (PlayTime == -1)
            m_pJetPackRoarSound = NULL;
        else if (m_pParentPed)
            pSound->SetPosition(m_pParentPed->GetPosition());
    }
    else if (pSound == m_pWindRushSound)
    {
        if (PlayTime == -1)
            m_pWindRushSound = NULL;
    }
    else if (PlayTime >= 0)
    {
        // Delayed hits start at frequency 0 (silent) with their start time in the client variable; they play from then
        // on. The swim wake fades out once no stroke has triggered it for 100 ms.
        switch (pSound->GetAudioEvent())
        {
            case AUDIO_EVENT_PED_JACKED_CAR_PUNCH:
            case AUDIO_EVENT_PED_JACKED_CAR_HEAD_BANG:
            case AUDIO_EVENT_PED_JACKED_CAR_KICK:
            case AUDIO_EVENT_PED_JACKED_BIKE:
            case AUDIO_EVENT_PED_JACKED_DOZER:
                if (CTimer::GetTimeInMilliseconds() >= (uint32)pSound->GetClientVariable())
                    pSound->SetRelativeFrequency(1.0f);
                break;
            case AUDIO_EVENT_PED_SWIM_WAKE:
                fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_PED_SWIM_WAKE];
                if (CTimer::GetTimeInMilliseconds() > m_nLastSwimWakeTriggerTimeMs + 100)
                {
                    fEventVolume -= 20.0f;
                    fOldEmittedVolume = pSound->GetEmittedVolume();
                    if (fOldEmittedVolume > fEventVolume)
                    {
                        pSound->SetEmittedVolume(MAX(fOldEmittedVolume - 0.6f * CTimer::GetTimeStepRatio30(), fEventVolume));
                    }
                    else
                    {
                        pSound->StopSoundAndForget();
                        m_nLastSwimWakeTriggerTimeMs = 0;
                    }
                }
                else
                {
                    fOldEmittedVolume = pSound->GetEmittedVolume();
                    if (fOldEmittedVolume < fEventVolume)
                    {
                        pSound->SetEmittedVolume(MIN(fOldEmittedVolume + 0.6f * CTimer::GetTimeStepRatio30(), fEventVolume));
                    }
                }
                break;
            case AUDIO_EVENT_PED_SWING:
            case AUDIO_EVENT_PED_HIT_HIGH:
            case AUDIO_EVENT_PED_HIT_LOW:
            case AUDIO_EVENT_PED_HIT_GROUND:
            case AUDIO_EVENT_PED_HIT_GROUND_KICK:
            case AUDIO_EVENT_PED_HIT_HIGH_UNARMED:
            case AUDIO_EVENT_PED_HIT_LOW_UNARMED:
            case AUDIO_EVENT_PED_HIT_MARTIAL_PUNCH:
            case AUDIO_EVENT_PED_HIT_MARTIAL_KICK:
                if (CTimer::GetTimeInMilliseconds() >= (uint32)pSound->GetClientVariable())
                    pSound->SetRelativeFrequency(1.0f);
                break;
        }
    }
}

void CAEPedAudioEntity::Terminate()
{
    m_bInitialised = false;
    m_pParentPed = NULL;
    StopJetPackSound();
    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
    if (m_ShirtFlapTwinLoopSound.GetCurrentlyInUse())
        m_ShirtFlapTwinLoopSound.StopSoundAndForget();
}

void CAEPedAudioEntity::HandleFootstepEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fRelativeFrequency, uint8 ForcedSurfaceType)
{
    short BankSlotID, SoundID;
    int16 PlayPercentage = 0;
    float fEventVolume;

    if (m_pParentPed->m_nPedFlags.bIsInTheAir)
        return;

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    fEventVolume += CAEAudioUtility::GetRandomNumberInRange(-3, 3);

    // The player's steps come from the surface's own bank in the player footstep slot (or the swimming bank, started
    // halfway in); while that bank loads, cancelling whatever the slot still plays, the generic concrete steps stand
    // in. Other peds always use the generic ones, 3 dB quieter.
    if (FindPlayerPed() == (CPlayerPed*)m_pParentPed)
    {
        if (g_surfaceInfos.IsAudioWater(ForcedSurfaceType) || g_surfaceInfos.IsAudioWater(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING);
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
                {
                    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                    return;
                }
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
            }
            else
            {
                BankSlotID = SND_BANK_SLOT_SWIMMING;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_SWIMMING_SWIM1, SND_GENRL_SWIMMING_SWIM5);
                PlayPercentage = 50;
            }
        }
        else if (g_surfaceInfos.IsAudioConcrete(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                return;
            }
            BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
            SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
        }
        else if (g_surfaceInfos.IsAudioGrass(m_pParentPed->m_LastMaterialToHaveBeenStandingOn) || g_surfaceInfos.IsAudioLongGrass(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GRASS, SND_BANK_SLOT_FOOTSTEPS_PLAYER))
            {
                switch (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER))
                {
                    case AE_SOUND_VIRTUALLY_PLAYING:;
                    case AE_SOUND_PHYSICALLY_PLAYING:
                        AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER, false);
                        break;
                }
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GRASS, SND_BANK_SLOT_FOOTSTEPS_PLAYER);
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
                {
                    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                    return;
                }
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
            }
            else
            {
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_PLAYER;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GRASS_GRASS1, SND_FEET_GRASS_GRASS5);
            }
        }
        else if (g_surfaceInfos.IsAudioSand(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_SAND, SND_BANK_SLOT_FOOTSTEPS_PLAYER))
            {
                switch (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER))
                {
                    case AE_SOUND_VIRTUALLY_PLAYING:;
                    case AE_SOUND_PHYSICALLY_PLAYING:
                        AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER, false);
                        break;
                }
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_SAND, SND_BANK_SLOT_FOOTSTEPS_PLAYER);
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
                {
                    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                    return;
                }
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
            }
            else
            {
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_PLAYER;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_SAND_SAND1, SND_FEET_SAND_SAND4);
            }
        }
        else if (g_surfaceInfos.IsAudioGravel(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GRAVEL, SND_BANK_SLOT_FOOTSTEPS_PLAYER))
            {
                switch (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER))
                {
                    case AE_SOUND_VIRTUALLY_PLAYING:;
                    case AE_SOUND_PHYSICALLY_PLAYING:
                        AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER, false);
                        break;
                }
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GRAVEL, SND_BANK_SLOT_FOOTSTEPS_PLAYER);
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
                {
                    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                    return;
                }
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
            }
            else
            {
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_PLAYER;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GRAVEL_GRAVEL1, SND_FEET_GRAVEL_GRAVEL5);
            }
        }
        else if (g_surfaceInfos.IsAudioWood(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_WOOD, SND_BANK_SLOT_FOOTSTEPS_PLAYER))
            {
                switch (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER))
                {
                    case AE_SOUND_VIRTUALLY_PLAYING:;
                    case AE_SOUND_PHYSICALLY_PLAYING:
                        AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER, false);
                        break;
                }
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_WOOD, SND_BANK_SLOT_FOOTSTEPS_PLAYER);
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
                {
                    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                    return;
                }
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
            }
            else
            {
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_PLAYER;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_WOOD_WOOD1, SND_FEET_WOOD_WOOD5);
            }
        }
        else if (g_surfaceInfos.IsAudioTile(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_TILE, SND_BANK_SLOT_FOOTSTEPS_PLAYER))
            {
                switch (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER))
                {
                    case AE_SOUND_VIRTUALLY_PLAYING:;
                    case AE_SOUND_PHYSICALLY_PLAYING:
                        AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER, false);
                        break;
                }
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_TILE, SND_BANK_SLOT_FOOTSTEPS_PLAYER);
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
                {
                    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                    return;
                }
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
            }
            else
            {
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_PLAYER;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_TILE_TILE1, SND_FEET_TILE_TILE5);
            }
        }
        else if (g_surfaceInfos.IsAudioMetal(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_METAL, SND_BANK_SLOT_FOOTSTEPS_PLAYER))
            {
                switch (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER))
                {
                    case AE_SOUND_VIRTUALLY_PLAYING:;
                    case AE_SOUND_PHYSICALLY_PLAYING:
                        AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_FOOTSTEPS_PLAYER, false);
                        break;
                }
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_METAL, SND_BANK_SLOT_FOOTSTEPS_PLAYER);
                if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
                {
                    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                    return;
                }
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
            }
            else
            {
                BankSlotID = SND_BANK_SLOT_FOOTSTEPS_PLAYER;
                SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_METAL_METAL1, SND_FEET_METAL_METAL5);
            }
        }
        else
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
                return;
            }
            BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
            SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
        }
    }
    else
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
        {
            AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
            return;
        }
        fEventVolume -= 3.0f;
        BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
        SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_FEET_GENERIC_CONCRETE1, SND_FEET_GENERIC_CONCRETE5);
    }

    ScratchSound.Initialise(BankSlotID, SoundID, this, m_pParentPed->GetPosition(), fEventVolume, 1.0f, fRelativeFrequency, 1.0f, 0,
                            SOUND_START_PERCENTAGE | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0588f, PlayPercentage);
    ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEPedAudioEntity::HandleSkateEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fRelativeFrequency)
{
    short SoundID;
    float fEventVolume;

    if (m_pParentPed->m_nPedFlags.bIsInTheAir)
        return;

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    fEventVolume += CAEAudioUtility::GetRandomNumberInRange(-3, 3);

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
    {
        AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
        return;
    }

    if (AudioEvent == AUDIO_EVENT_PED_SKATE_LEFT)
        SoundID = SND_FEET_GENERIC_SKATE1;
    else
        SoundID = SND_FEET_GENERIC_SKATE2;

    ScratchSound.Initialise(SND_BANK_SLOT_FOOTSTEPS_GENERIC, SoundID, this, m_pParentPed->GetPosition(), fEventVolume, 1.0f, fRelativeFrequency, 1.0f, 0,
                            SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0588f, 0);
    ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEPedAudioEntity::HandleLandingEvent(tAudioEvent AudioEvent)
{
    short BankSlotID, SoundID;
    int16 PlayPercentage = 0;
    float fEventVolume;

    if (m_pParentPed->m_nPedFlags.bIsInTheAir)
        return;

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    if (g_surfaceInfos.IsAudioWater(m_pParentPed->m_LastMaterialToHaveBeenStandingOn))
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING))
        {
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING);
            return;
        }
        BankSlotID = SND_BANK_SLOT_SWIMMING;
        SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_SWIMMING_SWIM1, SND_GENRL_SWIMMING_SWIM5);
        PlayPercentage = 50;
        fEventVolume = MAX(fEventVolume, 0.0f);
    }
    else
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
        {
            AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
            return;
        }
        BankSlotID = SND_BANK_SLOT_FOOTSTEPS_GENERIC;
        if (AudioEvent == AUDIO_EVENT_PED_LAND_ON_FEET_AFTER_FALL)
            SoundID = SND_FEET_GENERIC_LAND_AFTER_FALL;
        else
            SoundID = SND_FEET_GENERIC_COLLAPSE_AFTER_FALL;
    }

    ScratchSound.Initialise(BankSlotID, SoundID, this, m_pParentPed->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0,
                            SOUND_START_PERCENTAGE | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0588f, PlayPercentage);
    ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEPedAudioEntity::HandlePedSwing(tAudioEvent AudioEvent, tAudioEvent SecondaryAudioEvent, uint32 PlayDelayMs)
{
    short SwingSoundID = -1;
    float fEventVolume, fSwingVolumeOffset = 0.0f, fSwingFrequencyScaling = 1.0f;
    CWeapon* pWeapon = m_pParentPed->GetWeapon();

    if (!pWeapon)
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    switch (pWeapon->m_eWeaponType)
    {
        case WEAPONTYPE_GOLFCLUB:
        case WEAPONTYPE_CANE:
            SwingSoundID = SND_GENRL_WEAPONS_CANE_SWISH;
            break;
        case WEAPONTYPE_BASEBALLBAT:
        case WEAPONTYPE_SHOVEL:
            SwingSoundID = SND_GENRL_WEAPONS_WEAPON_SWIPE;
            fSwingFrequencyScaling = 0.67f;
            break;
        case WEAPONTYPE_NIGHTSTICK:
        case WEAPONTYPE_POOL_CUE:
            SwingSoundID = SND_GENRL_WEAPONS_WEAPON_SWIPE;
            fSwingFrequencyScaling = 0.84f;
            break;
        case WEAPONTYPE_KNIFE:
        case WEAPONTYPE_KATANA:
            fSwingVolumeOffset = -3.0f;
            SwingSoundID = SND_GENRL_WEAPONS_WEAPON_SWIPE_METAL;
            break;
        case WEAPONTYPE_DILDO1:
        case WEAPONTYPE_DILDO2:
        case WEAPONTYPE_VIBE1:
        case WEAPONTYPE_VIBE2:
            fSwingVolumeOffset = -6.0f;
            SwingSoundID = SND_GENRL_WEAPONS_WEAPON_SWIPE;
            fSwingFrequencyScaling = 0.84f;
            break;
        case WEAPONTYPE_UNARMED:
        case WEAPONTYPE_BRASSKNUCKLE:
        case WEAPONTYPE_CHAINSAW:
        case WEAPONTYPE_FLOWERS:
        case WEAPONTYPE_GRENADE:
        case WEAPONTYPE_TEARGAS:
        case WEAPONTYPE_MOLOTOV:
        case WEAPONTYPE_PISTOL:
        case WEAPONTYPE_PISTOL_SILENCED:
        case WEAPONTYPE_DESERT_EAGLE:
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_SAWNOFF_SHOTGUN:
        case WEAPONTYPE_SPAS12_SHOTGUN:
        case WEAPONTYPE_MICRO_UZI:
        case WEAPONTYPE_MP5:
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
        case WEAPONTYPE_TEC9:
        case WEAPONTYPE_COUNTRYRIFLE:
        case WEAPONTYPE_SNIPERRIFLE:
        case WEAPONTYPE_FLAMETHROWER:
        case WEAPONTYPE_MINIGUN:
        case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
        case WEAPONTYPE_DETONATOR:
        case WEAPONTYPE_SPRAYCAN:
        case WEAPONTYPE_EXTINGUISHER:
        case WEAPONTYPE_CAMERA:
        case WEAPONTYPE_NIGHTVISION:
        case WEAPONTYPE_INFRARED:
            fSwingVolumeOffset = -6.0f;
            SwingSoundID = SND_GENRL_WEAPONS_WEAPON_SWIPE_FIST;
            fSwingFrequencyScaling = 0.84f;
            break;
    }

    switch (SecondaryAudioEvent)
    {
        case AUDIO_EVENT_PED_HIT_GROUND_KICK:
        case AUDIO_EVENT_PED_HIT_HIGH_UNARMED:
        case AUDIO_EVENT_PED_HIT_LOW_UNARMED:
            SwingSoundID = SND_GENRL_WEAPONS_WEAPON_SWIPE_FIST;
            fSwingVolumeOffset = -6.0f;
            fSwingFrequencyScaling = 0.84f;
            break;
        case AUDIO_EVENT_PED_HIT_MARTIAL_PUNCH:
        case AUDIO_EVENT_PED_HIT_MARTIAL_KICK:
            SwingSoundID = SND_GENRL_WEAPONS_WEAPON_SWIPE_FIST;
            fSwingVolumeOffset = -2.0f;
            fSwingFrequencyScaling = 0.84f;
            break;
    }

    if (SwingSoundID >= 0)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SwingSoundID, this, m_pParentPed->GetPosition(), fEventVolume + fSwingVolumeOffset, 1.0f, fSwingFrequencyScaling, 1.0f, 0,
                                SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.04f, 0);
        ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
        // A delayed sound starts silent (frequency 0); UpdateParameters starts it at the time in its client variable
        if (PlayDelayMs > 0)
        {
            ScratchSound.SetFrequencyVariance(0.0f);
            ScratchSound.SetRelativeFrequency(0.0f);
            ScratchSound.SetClientVariable(CTimer::GetTimeInMilliseconds() + PlayDelayMs);
            ScratchSound.SetAudioEvent(AudioEvent);
            ScratchSound.SetIndividualEnvironment(SOUND_REQUEST_UPDATES, TRUE);
        }
        AESoundManager.RequestNewSound(&ScratchSound);
    }
}

void CAEPedAudioEntity::HandlePedHit(tAudioEvent AudioEvent, CPhysical* pTargetPhysical, uint8 TargetSurfaceType, float fVolumeOffsetdB, uint32 PlayDelayMs)
{
    short AttackingSoundID, AttackedSoundID, AttackedBankSlotID = SND_BANK_SLOT_WEAPON_GEN;
    float fEventVolume, fAttackingVolumeOffset = 0.0f, fAttackedVolumeOffset = -3.0f;
    float fFrequencyVariance = 0.0588f;
    CWeapon* pWeapon = m_pParentPed->GetWeapon();

    if (!pWeapon)
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    switch (pWeapon->m_eWeaponType)
    {
        case WEAPONTYPE_UNARMED:
        case WEAPONTYPE_NIGHTVISION:
        case WEAPONTYPE_INFRARED:
            AttackingSoundID = SND_GENRL_WEAPONS_KNUCKLE;
            break;
        case WEAPONTYPE_BRASSKNUCKLE:
        case WEAPONTYPE_GRENADE:
        case WEAPONTYPE_TEARGAS:
        case WEAPONTYPE_MOLOTOV:
        case WEAPONTYPE_PISTOL:
        case WEAPONTYPE_PISTOL_SILENCED:
        case WEAPONTYPE_DESERT_EAGLE:
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_SAWNOFF_SHOTGUN:
        case WEAPONTYPE_SPAS12_SHOTGUN:
        case WEAPONTYPE_MICRO_UZI:
        case WEAPONTYPE_MP5:
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
        case WEAPONTYPE_TEC9:
        case WEAPONTYPE_COUNTRYRIFLE:
        case WEAPONTYPE_SNIPERRIFLE:
        case WEAPONTYPE_FLAMETHROWER:
        case WEAPONTYPE_MINIGUN:
        case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
        case WEAPONTYPE_DETONATOR:
        case WEAPONTYPE_SPRAYCAN:
        case WEAPONTYPE_EXTINGUISHER:
        case WEAPONTYPE_CAMERA:
            AttackingSoundID = SND_GENRL_WEAPONS_BRASS_KNUCKLES;
            break;
        case WEAPONTYPE_GOLFCLUB:
            AttackingSoundID = SND_GENRL_WEAPONS_CLUB_STRIKE;
            break;
        case WEAPONTYPE_NIGHTSTICK:
            AttackingSoundID = SND_GENRL_WEAPONS_BAT_STRIKE;
            break;
        case WEAPONTYPE_POOL_CUE:
            AttackingSoundID = SND_GENRL_WEAPONS_POOLCUE;
            break;
        case WEAPONTYPE_KNIFE:
            AttackingSoundID = SND_GENRL_WEAPONS_KNIFE;
            fFrequencyVariance = 0.03f;
            break;
        case WEAPONTYPE_BASEBALLBAT:
            AttackingSoundID = SND_GENRL_WEAPONS_BASEBALL_BAT;
            break;
        case WEAPONTYPE_SHOVEL:
            AttackingSoundID = SND_GENRL_WEAPONS_SHOVEL;
            break;
        case WEAPONTYPE_KATANA:
            AttackingSoundID = SND_GENRL_WEAPONS_KATANA_SWORD;
            break;
        case WEAPONTYPE_CANE:
            AttackingSoundID = SND_GENRL_WEAPONS_CANE_STRIKE;
            break;
        case WEAPONTYPE_DILDO1:
        case WEAPONTYPE_DILDO2:
        case WEAPONTYPE_VIBE1:
        case WEAPONTYPE_VIBE2:
            AttackingSoundID = SND_GENRL_WEAPONS_DILDO;
            break;
        case WEAPONTYPE_FLOWERS:
            AttackingSoundID = SND_GENRL_WEAPONS_FLOWER_STRIKE;
            fFrequencyVariance = 0.07f;
            break;
        default:
            AttackingSoundID = -1;
            break;
    }

    if (pTargetPhysical && pTargetPhysical->GetIsTypePed())
    {
        switch (AudioEvent)
        {
            case AUDIO_EVENT_PED_HIT_HIGH:
                switch (pWeapon->m_eWeaponType)
                {
                    case WEAPONTYPE_KNIFE:
                    case WEAPONTYPE_KATANA:
                        AttackingSoundID = -1;
                        AttackedSoundID = SND_GENRL_WEAPONS_STAB;
                        fAttackedVolumeOffset = -9.0f;
                        break;
                    case WEAPONTYPE_CHAINSAW:
                        AttackingSoundID = -1;
                        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_BULLET_HITS, SND_BANK_SLOT_BULLET_HITS))
                        {
                            AttackedBankSlotID = SND_BANK_SLOT_BULLET_HITS;
                            AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_BULLET_HITS_BULPED1L, SND_GENRL_BULLET_HITS_BULPED3L);
                        }
                        else
                            AttackedSoundID = -1;
                        break;
                    case WEAPONTYPE_FLOWERS:
                        AttackedSoundID = -1;
                        break;
                    case WEAPONTYPE_BASEBALLBAT:
                        fAttackingVolumeOffset = -10.0f;
                        AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BOX_FACE1, SND_GENRL_WEAPONS_BOX_FACE4);
                        break;
                    case WEAPONTYPE_BRASSKNUCKLE:
                        fAttackingVolumeOffset = 1.0f;
                        AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BOX_FACE1, SND_GENRL_WEAPONS_BOX_FACE4);
                        break;
                    default:
                        fAttackingVolumeOffset = -15.0f;
                        AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BOX_FACE1, SND_GENRL_WEAPONS_BOX_FACE4);
                        break;
                }
                break;
            case AUDIO_EVENT_PED_HIT_LOW:
                switch (pWeapon->m_eWeaponType)
                {
                    case WEAPONTYPE_KNIFE:
                    case WEAPONTYPE_KATANA:
                        AttackingSoundID = -1;
                        AttackedSoundID = SND_GENRL_WEAPONS_STAB;
                        fAttackedVolumeOffset = -9.0f;
                        break;
                    case WEAPONTYPE_CHAINSAW:
                        AttackingSoundID = -1;
                        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_BULLET_HITS, SND_BANK_SLOT_BULLET_HITS))
                        {
                            AttackedBankSlotID = SND_BANK_SLOT_BULLET_HITS;
                            AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_BULLET_HITS_BULPED1L, SND_GENRL_BULLET_HITS_BULPED3L);
                        }
                        else
                            AttackedSoundID = -1;
                        break;
                    case WEAPONTYPE_FLOWERS:
                        AttackedSoundID = -1;
                        break;
                    case WEAPONTYPE_BASEBALLBAT:
                        fAttackingVolumeOffset = -10.0f;
                        AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BODY_PUNCH1, SND_GENRL_WEAPONS_BODY_PUNCH4);
                        break;
                    case WEAPONTYPE_BRASSKNUCKLE:
                        fAttackingVolumeOffset = 1.0f;
                        AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BODY_PUNCH1, SND_GENRL_WEAPONS_BODY_PUNCH4);
                        break;
                    default:
                        fAttackingVolumeOffset = -15.0f;
                        AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BODY_PUNCH1, SND_GENRL_WEAPONS_BODY_PUNCH4);
                        break;
                }
                break;
            case AUDIO_EVENT_PED_HIT_GROUND:
                switch (pWeapon->m_eWeaponType)
                {
                    case WEAPONTYPE_KNIFE:
                    case WEAPONTYPE_KATANA:
                        AttackingSoundID = -1;
                        AttackedSoundID = SND_GENRL_WEAPONS_STAB;
                        fAttackedVolumeOffset = -9.0f;
                        break;
                    case WEAPONTYPE_CHAINSAW:
                        AttackingSoundID = -1;
                        if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_BULLET_HITS, SND_BANK_SLOT_BULLET_HITS))
                        {
                            AttackedBankSlotID = SND_BANK_SLOT_BULLET_HITS;
                            AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_BULLET_HITS_BULPED1L, SND_GENRL_BULLET_HITS_BULPED3L);
                        }
                        else
                            AttackedSoundID = -1;
                        break;
                    case WEAPONTYPE_FLOWERS:
                        AttackedSoundID = -1;
                        break;
                    case WEAPONTYPE_BASEBALLBAT:
                        fAttackingVolumeOffset = -10.0f;
                        AttackedSoundID = SND_GENRL_WEAPONS_STOMP1;
                        fAttackedVolumeOffset = -6.0f;
                        break;
                    default:
                        fAttackingVolumeOffset = -15.0f;
                        AttackedSoundID = SND_GENRL_WEAPONS_STOMP1;
                        fAttackedVolumeOffset = -6.0f;
                        break;
                }
                break;
            case AUDIO_EVENT_PED_HIT_GROUND_KICK:
                AttackingSoundID = -1;
                AttackedSoundID = SND_GENRL_WEAPONS_STOMP1;
                fAttackedVolumeOffset = -6.0f;
                break;
            case AUDIO_EVENT_PED_HIT_HIGH_UNARMED:
            case AUDIO_EVENT_PED_HIT_MARTIAL_PUNCH:
                AttackingSoundID = SND_GENRL_WEAPONS_KNUCKLE;
                AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BOX_FACE1, SND_GENRL_WEAPONS_BOX_FACE4);
                break;
            case AUDIO_EVENT_PED_HIT_LOW_UNARMED:
                AttackingSoundID = SND_GENRL_WEAPONS_KNUCKLE;
                AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BODY_PUNCH1, SND_GENRL_WEAPONS_BODY_PUNCH4);
                break;
            case AUDIO_EVENT_PED_HIT_MARTIAL_KICK:
                AttackingSoundID = -1;
                AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_MARTIAL_STRIKE1, SND_GENRL_WEAPONS_MARTIAL_STRIKE4);
                break;
            default:
                AttackedSoundID = -1;
                break;
        }
    }
    else
    {
        AttackedSoundID = -1;
        switch (AudioEvent)
        {
            case AUDIO_EVENT_PED_HIT_HIGH:
            case AUDIO_EVENT_PED_HIT_LOW:
            case AUDIO_EVENT_PED_HIT_GROUND:
                fAttackingVolumeOffset = CAECollisionAudioEntity::GetSurfaceHardnessVolumeOffset(TargetSurfaceType);
                AudioEngine.ReportCollision(m_pParentPed, pTargetPhysical, SURFACE_TYPE_PED, TargetSurfaceType, m_pParentPed->GetPosition(), NULL, 1.0f, 1.0f, true, false);
                break;
            case AUDIO_EVENT_PED_HIT_GROUND_KICK:
            case AUDIO_EVENT_PED_HIT_MARTIAL_KICK:
                AudioEngine.ReportCollision(m_pParentPed, pTargetPhysical, SURFACE_TYPE_PED, TargetSurfaceType, m_pParentPed->GetPosition(), NULL, 1.0f, 1.0f, true, false);
                return;
            case AUDIO_EVENT_PED_HIT_HIGH_UNARMED:
            case AUDIO_EVENT_PED_HIT_LOW_UNARMED:
            case AUDIO_EVENT_PED_HIT_MARTIAL_PUNCH:
                AttackingSoundID = SND_GENRL_WEAPONS_KNUCKLE;
                fAttackingVolumeOffset = CAECollisionAudioEntity::GetSurfaceHardnessVolumeOffset(TargetSurfaceType);
                AudioEngine.ReportCollision(m_pParentPed, pTargetPhysical, SURFACE_TYPE_PED, TargetSurfaceType, m_pParentPed->GetPosition(), NULL, 1.0f, 1.0f, true, false);
                break;
        }
    }

    if (AttackingSoundID >= 0)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, AttackingSoundID, this, m_pParentPed->GetPosition(), fEventVolume + fAttackingVolumeOffset, 1.0f, 1.0f, 1.0f, 0,
                                SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, fFrequencyVariance, 0);
        ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
        // A delayed sound starts silent (frequency 0); UpdateParameters starts it at the time in its client variable
        if (PlayDelayMs > 0)
        {
            ScratchSound.SetFrequencyVariance(0.0f);
            ScratchSound.SetRelativeFrequency(0.0f);
            ScratchSound.SetClientVariable(CTimer::GetTimeInMilliseconds() + PlayDelayMs);
            ScratchSound.SetAudioEvent(AudioEvent);
            ScratchSound.SetIndividualEnvironment(SOUND_REQUEST_UPDATES, TRUE);
        }
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    if (AttackedSoundID >= 0)
    {
        ScratchSound.Initialise(AttackedBankSlotID, AttackedSoundID, this, m_pParentPed->GetPosition(), fEventVolume + fAttackedVolumeOffset, 1.0f, 1.0f, 1.0f, 0,
                                SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0588f, 0);
        ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
        // A delayed sound starts silent (frequency 0); UpdateParameters starts it at the time in its client variable
        if (PlayDelayMs > 0)
        {
            ScratchSound.SetFrequencyVariance(0.0f);
            ScratchSound.SetRelativeFrequency(0.0f);
            ScratchSound.SetClientVariable(CTimer::GetTimeInMilliseconds() + PlayDelayMs);
            ScratchSound.SetAudioEvent(AudioEvent);
            ScratchSound.SetIndividualEnvironment(SOUND_REQUEST_UPDATES, TRUE);
        }
        AESoundManager.RequestNewSound(&ScratchSound);
    }
}

void CAEPedAudioEntity::HandlePedJacked(tAudioEvent AudioEvent)
{
    short AttackedSoundID, AttackingSoundID = -1;
    float fEventVolume;
    uint32 LandTimeMs, HitTimeMs;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent];
    AttackedSoundID = -1;
    AttackingSoundID = -1;
    LandTimeMs = HitTimeMs = CTimer::GetTimeInMilliseconds();

    // Each event's blows and the victim's fall are timed to its animation: every sound below starts silent (frequency
    // 0) and UpdateParameters starts it once its client variable's time comes

    switch (AudioEvent)
    {
        case AUDIO_EVENT_PED_JACKED_CAR_PUNCH:
            AttackingSoundID = SND_GENRL_WEAPONS_KNUCKLE;
            AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BOX_FACE1, SND_GENRL_WEAPONS_BOX_FACE4);
            HitTimeMs += 500;
            LandTimeMs += 2133;
            break;
        case AUDIO_EVENT_PED_JACKED_CAR_HEAD_BANG:
            AttackingSoundID = SND_GENRL_WEAPONS_DILDO;
            AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BODY_PUNCH1, SND_GENRL_WEAPONS_BODY_PUNCH4);
            HitTimeMs += 933;
            LandTimeMs += 2633;
            break;
        case AUDIO_EVENT_PED_JACKED_CAR_KICK:
            AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BOX_FACE1, SND_GENRL_WEAPONS_BOX_FACE4);
            HitTimeMs += 900;
            LandTimeMs += 2800;
            break;
        case AUDIO_EVENT_PED_JACKED_BIKE:
            AttackingSoundID = SND_GENRL_WEAPONS_KNUCKLE;
            AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BOX_FACE1, SND_GENRL_WEAPONS_BOX_FACE4);
            HitTimeMs += 33;
            LandTimeMs += 366;
            break;
        case AUDIO_EVENT_PED_JACKED_DOZER:
            AttackedSoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_WEAPONS_BODY_PUNCH1, SND_GENRL_WEAPONS_BODY_PUNCH4);
            HitTimeMs += 266;
            LandTimeMs += 833;
            break;
    }

    if (AttackingSoundID >= 0)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, AttackingSoundID, this, m_pParentPed->GetPosition(), fEventVolume, 2.0f, 0.0f, 1.0f, 0,
                                SOUND_REQUEST_UPDATES | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
        ScratchSound.SetAudioEvent(AudioEvent);
        ScratchSound.SetClientVariable(HitTimeMs);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    if (AttackedSoundID >= 0)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, AttackedSoundID, this, m_pParentPed->GetPosition(), fEventVolume, 2.0f, 0.0f, 1.0f, 0,
                                SOUND_REQUEST_UPDATES | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
        ScratchSound.SetAudioEvent(AudioEvent);
        ScratchSound.SetClientVariable(HitTimeMs);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC))
    {
        ScratchSound.Initialise(SND_BANK_SLOT_FOOTSTEPS_GENERIC, SND_FEET_GENERIC_COLLAPSE_AFTER_FALL, this, m_pParentPed->GetPosition(), fEventVolume, 2.0f, 0.0f, 1.0f, 0,
                                SOUND_REQUEST_UPDATES | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
        ScratchSound.SetAudioEvent(AudioEvent);
        ScratchSound.SetClientVariable(LandTimeMs);
        AESoundManager.RequestNewSound(&ScratchSound);
    }
    else
        AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
}

void CAEPedAudioEntity::HandleSwimSplash(tAudioEvent AudioEvent)
{
    short SoundID;
    float fEventVolume;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING))
    {
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    SoundID = m_nLastSwimSplashSoundID + 1;
    if (SoundID > SND_GENRL_SWIMMING_SWIM5)
        SoundID = SND_GENRL_SWIMMING_SWIM1;
    m_nLastSwimSplashSoundID = SoundID;

    ScratchSound.Initialise(SND_BANK_SLOT_SWIMMING, SoundID, this, m_pParentPed->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
    ScratchSound.SetFrequencyVariance(0.0588f);
    ScratchSound.SetIndividualEnvironment(SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY, TRUE);
    ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEPedAudioEntity::HandleSwimWake(tAudioEvent AudioEvent)
{
    float fEventVolume;

    if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntityAndPhysical(AudioEvent, this, m_pParentPed))
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
        {
            if (!AudioEngine.IsLoadingTuneActive())
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS);
            return;
        }

        fEventVolume = m_pAudioEventVolumes[AudioEvent] + -20.0f;

        ScratchSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_WATER_LOOP, this, m_pParentPed->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
        ScratchSound.SetRelativeFrequency(0.75f);
        ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES | SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY);
        ScratchSound.SetAudioEvent(AudioEvent);
        ScratchSound.RegisterWithPhysicalEntity(m_pParentPed);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    m_nLastSwimWakeTriggerTimeMs = CTimer::GetTimeInMilliseconds();
}

void CAEPedAudioEntity::TurnOnJetPack()
{
    if (!m_pParentPed)
        return;

    if (m_bJetPackOn)
        return;

    if (m_pJetPackGasSound)
        return;

    if (m_pJetPackThrustSound)
        return;

    if (m_pJetPackRoarSound)
        return;

    m_bJetPackOn = true;

    m_fCurrentJetPackGasVolume = AE_JETPACK_GAS_MIN_VOLUME;
    m_fCurrentJetPackThrustVolume = AE_JETPACK_THRUST_MIN_VOLUME;
    m_fCurrentJetPackRoarVolume = AE_JETPACK_ROAR_MIN_VOLUME;
    m_fCurrentJetPackRoarFrequency = AE_JETPACK_ROAR_MIN_FREQ;

    ScratchSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_THRUST, this, m_pParentPed->GetPosition(), AE_VOLUME_SILENT, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
    ScratchSound.SetRelativeFrequency(1.0f);
    ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
    m_pJetPackThrustSound = AESoundManager.RequestNewSound(&ScratchSound);

    ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_GAS_LOOP, this, m_pParentPed->GetPosition(), AE_VOLUME_SILENT, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
    ScratchSound.SetRelativeFrequency(1.0f);
    ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
    m_pJetPackGasSound = AESoundManager.RequestNewSound(&ScratchSound);

    ScratchSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, this, m_pParentPed->GetPosition(), AE_VOLUME_SILENT, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f,
                            0);
    ScratchSound.SetRelativeFrequency(1.0f);
    ScratchSound.SetEnvironment(SOUND_REQUEST_UPDATES);
    m_pJetPackRoarSound = AESoundManager.RequestNewSound(&ScratchSound);

    // the update needs all three, try again next frame
    if (!m_pJetPackThrustSound || !m_pJetPackGasSound || !m_pJetPackRoarSound)
        TurnOffJetPack();
}

void CAEPedAudioEntity::TurnOffJetPack()
{
    StopJetPackSound();
    m_bJetPackOn = false;
}

void CAEPedAudioEntity::StopJetPackSound()
{
    if (m_pJetPackThrustSound)
    {
        m_pJetPackThrustSound->StopSoundAndForget();
        m_pJetPackThrustSound = NULL;
    }

    if (m_pJetPackGasSound)
    {
        m_pJetPackGasSound->StopSoundAndForget();
        m_pJetPackGasSound = NULL;
    }

    if (m_pJetPackRoarSound)
    {
        m_pJetPackRoarSound->StopSoundAndForget();
        m_pJetPackRoarSound = NULL;
    }
}

void CAEPedAudioEntity::PlayShirtFlap(float fVolume, float fFrequency)
{
    CAESound LocalSound;

    if (!m_ShirtFlapTwinLoopSound.GetCurrentlyInUse())
    {
        m_ShirtFlapTwinLoopSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_PARACHUTE_WIND_LOOP_A, SND_GENRL_WEAPONS_PARACHUTE_WIND_LOOP_B, this, 200, 1000, -1, -1);
        m_ShirtFlapTwinLoopSound.PlayTwinLoopSound(m_pParentPed->GetPosition(), fVolume, fFrequency, 2.0f, 1.0f, 0);
    }
    else
        m_ShirtFlapTwinLoopSound.UpdateTwinLoopSound(m_pParentPed->GetPosition(), fVolume, fFrequency);
}

void CAEPedAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fRelativeFrequency, CPhysical* pTargetPhysical, uint8 TargetSurfaceType,
                                      tAudioEvent SecondaryAudioEvent, uint32 PlayDelayMs)
{
    float fEventVolume;
    CAESound LocalSound;
    int16 SoundID;

    if (!m_bInitialised)
        return;

    if (!m_pParentPed)
        return;

    switch (AudioEvent)
    {
        case AUDIO_EVENT_PED_FOOTSTEP_LEFT:
        case AUDIO_EVENT_PED_FOOTSTEP_RIGHT:
            HandleFootstepEvent(AudioEvent, fVolumeOffsetdB, fRelativeFrequency, TargetSurfaceType);
            break;
        case AUDIO_EVENT_PED_SKATE_LEFT:
        case AUDIO_EVENT_PED_SKATE_RIGHT:
            HandleSkateEvent(AudioEvent, fVolumeOffsetdB, fRelativeFrequency);
            break;
        case AUDIO_EVENT_PED_LAND_ON_FEET_AFTER_FALL:
        case AUDIO_EVENT_PED_COLLAPSE_AFTER_FALL:
            HandleLandingEvent(AudioEvent);
            break;
        case AUDIO_EVENT_PED_SWING:
            HandlePedSwing(AudioEvent, SecondaryAudioEvent, PlayDelayMs);
            break;
        case AUDIO_EVENT_PED_HIT_HIGH:
        case AUDIO_EVENT_PED_HIT_LOW:
        case AUDIO_EVENT_PED_HIT_GROUND:
        case AUDIO_EVENT_PED_HIT_GROUND_KICK:
        case AUDIO_EVENT_PED_HIT_HIGH_UNARMED:
        case AUDIO_EVENT_PED_HIT_LOW_UNARMED:
        case AUDIO_EVENT_PED_HIT_MARTIAL_PUNCH:
        case AUDIO_EVENT_PED_HIT_MARTIAL_KICK:
            HandlePedHit(AudioEvent, pTargetPhysical, TargetSurfaceType, fVolumeOffsetdB, PlayDelayMs);
            break;
        case AUDIO_EVENT_PED_JACKED_CAR_PUNCH:
        case AUDIO_EVENT_PED_JACKED_CAR_HEAD_BANG:
        case AUDIO_EVENT_PED_JACKED_CAR_KICK:
        case AUDIO_EVENT_PED_JACKED_BIKE:
        case AUDIO_EVENT_PED_JACKED_DOZER:
            HandlePedJacked(AudioEvent);
            break;
        case AUDIO_EVENT_PED_SWIM_STROKE_SPLASH:
        case AUDIO_EVENT_PED_SWIM_DIVE_SPLASH:
            HandleSwimSplash(AudioEvent);
            break;
        case AUDIO_EVENT_PED_SWIM_WAKE:
            HandleSwimWake(AudioEvent);
            break;
        case AUDIO_EVENT_PED_CRUNCH:
            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_PED_CRUNCH] + fVolumeOffsetdB;
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
            {
                if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_PED_CRUNCH, this))
                {
                    LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_COLCARPED, this, pTargetPhysical->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0,
                                          0.0f, 0);
                    LocalSound.SetRelativeFrequency(fRelativeFrequency);
                    LocalSound.SetFrequencyVariance(0.060000002f);
                    LocalSound.SetRollOffFactor(1.5f);
                    LocalSound.SetAudioEvent(AUDIO_EVENT_PED_CRUNCH);
                    AESoundManager.RequestNewSound(&LocalSound);

                    if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AUDIO_EVENT_PED_KNOCK_DOWN, this))
                    {
                        SoundID = CAEAudioUtility::GetRandomNumberInRange(SND_GENRL_COLLISIONS_GORE_SPLAT1, SND_GENRL_COLLISIONS_GORE_SPLAT3);
                        LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SoundID, this, pTargetPhysical->GetPosition(), fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                        LocalSound.SetRelativeFrequency(fRelativeFrequency);
                        LocalSound.SetFrequencyVariance(0.060000002f);
                        LocalSound.SetRollOffFactor(1.5f);
                        LocalSound.SetAudioEvent(AUDIO_EVENT_PED_KNOCK_DOWN);
                        AESoundManager.RequestNewSound(&LocalSound);
                    }
                }
            }
            break;
    }
}

// clamps a ratio to [0, 1]; the argument isn't bracketed
#define CLAMP_TO_UNIT(x) 0.0f > (!(1.0f < x) ? x : 1.0f) ? 0.0f : (!(1.0f < x) == 0 ? 1.0f : x)
void CAEPedAudioEntity::Service()
{
    ZoneScopedN("CAEPedAudioEntity::Service");

    float fRatio = 0.0f;
    float fLogRatio = 0.0f;
    float fShirtFlapVolume = AE_VOLUME_SILENT;
    float fShirtFlapFrequency = 1.0f;
    bool bOnBike = false;
    bool bAllowAirNoise = true;
    bool bIsParachuting = false;
    float fShirtFlapMaxVol;
    float fSkydiveRatio = 0.0f;
    float fParaDecelRatio = 0.0f;

    if (!m_pParentPed->IsPlayer())
        return;

    if ((m_pParentPed->m_pAttachToEntity && m_pParentPed->m_pAttachToEntity->GetIsTypeVehicle()) || m_pParentPed->m_nPedFlags.bInVehicle)
        bAllowAirNoise = false;

    if (m_pParentPed->GetPedState() == PED_DRIVING && m_pParentPed->m_pMyVehicle &&
        (m_pParentPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE ||
         (m_pParentPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && m_pParentPed->m_pMyVehicle->IsOpenTopCar())))
    {
        bOnBike = true;

        float fForwardSpeed = 0.0f;

        fForwardSpeed = m_pParentPed->m_pMyVehicle->m_vecMoveSpeed.Magnitude();
        fForwardSpeed = ABS(fForwardSpeed);

        if (fForwardSpeed > 0.0f)
        {
            if (m_pParentPed->m_pMyVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.VehicleAudioType == AE_BMX)
                fShirtFlapMaxVol = AE_SHIRT_FLAP_BMX_MAX_VOL;
            else
                fShirtFlapMaxVol = AE_SHIRT_FLAP_BIKE_MAX_VOL;

            fRatio = (fForwardSpeed - 0.0f) / (1.0f - 0.0f);
            fRatio = CLAMP(fRatio, 0.0f, 1.0f);
            fLogRatio = CAEAudioUtility::AudioLog10(fRatio);

            fShirtFlapVolume = fShirtFlapMaxVol + fLogRatio * 20.0f;
            fShirtFlapFrequency = AE_SHIRT_FLAP_BIKE_FREQ_RANGE * fRatio + AE_SHIRT_FLAP_BIKE_MIN_FREQ;
        }
    }

    if (m_pParentPed->GetPedIntelligence())
        bIsParachuting = m_pParentPed->GetPedIntelligence()->GetUsingParachute();

    if (bAllowAirNoise)
    {
        fRatio = m_pParentPed->m_vecMoveSpeed.Magnitude() / AE_MAX_PED_SPEED;
        if (!bIsParachuting)
        {
            fShirtFlapMaxVol = AE_SHIRT_FLAP_ON_FOOT_MAX_VOL;
            if (fRatio < MIN_AUDIO_FLAP_SPEED_ON_FOOT)
                fRatio = 0.0f;
            else
            {
                fRatio = (fRatio - MIN_AUDIO_FLAP_SPEED_ON_FOOT) / AUDIO_FLAP_SPEED_RANGE_ON_FOOT;
                fRatio = CLAMP_TO_UNIT(fRatio);
            }
        }
        else
        {
            fShirtFlapMaxVol = AE_SHIRT_FLAP_PARACHUTE_MAX_VOL;

            CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pParentPed->m_pRwObject, "FALL_SkyDive_accel");
            if (pAnim)
            {
                fSkydiveRatio = pAnim->GetBlendAmount();
                fSkydiveRatio = CLAMP_TO_UNIT(fSkydiveRatio);
            }

            pAnim = RpAnimBlendClumpGetAssociation((rw::Clump*)m_pParentPed->m_pRwObject, "Para_decel");
            if (pAnim)
            {
                fParaDecelRatio = pAnim->GetBlendAmount();
                fParaDecelRatio = CLAMP_TO_UNIT(fParaDecelRatio);
            }

            fRatio = CLAMP_TO_UNIT(fRatio);
        }

        fLogRatio = CAEAudioUtility::AudioLog10(fRatio);

        fShirtFlapVolume = fShirtFlapMaxVol + fLogRatio * 20.0f;
        fShirtFlapFrequency = AE_SHIRT_FLAP_PARACHUTE_FREQ_RANGE * fRatio + AE_SHIRT_FLAP_PARACHUTE_MIN_FREQ;
    }

    fShirtFlapFrequency *= AE_SHIRT_FLAP_SKYDIVE_FREQ * fSkydiveRatio + 1.0f;
    fShirtFlapVolume += AE_SHIRT_FLAP_SKYDIVE_VOLUME * fSkydiveRatio;
    fShirtFlapVolume += AE_SHIRT_FLAP_PARA_DECEL_VOLUME * fParaDecelRatio;

    if (fShirtFlapVolume > m_fCurrentShirtFlapVolume)
        m_fCurrentShirtFlapVolume = MIN(m_fCurrentShirtFlapVolume + AE_SHIRT_FLAP_INC, fShirtFlapVolume);
    else if (fShirtFlapVolume <= m_fCurrentShirtFlapVolume)
        m_fCurrentShirtFlapVolume = MAX(m_fCurrentShirtFlapVolume - AE_SHIRT_FLAP_DEC, fShirtFlapVolume);

    if (fShirtFlapVolume < AE_WIND_SHIRT_MIN_SMOOTHED_VOLUME && m_fCurrentShirtFlapVolume < AE_WIND_SHIRT_MIN_SMOOTHED_VOLUME)
        m_fCurrentShirtFlapVolume = fShirtFlapVolume;

    if (m_fCurrentShirtFlapVolume <= AE_VOLUME_SILENT)
        m_ShirtFlapTwinLoopSound.StopSoundAndForget();
    else
        PlayShirtFlap(m_fCurrentShirtFlapVolume, fShirtFlapFrequency);
}
