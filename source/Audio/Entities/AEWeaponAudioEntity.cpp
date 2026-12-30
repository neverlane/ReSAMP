#include "AEWeaponAudioEntity.h"

#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Peds/Ped.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Game.h"
#include "../AEAudioEnvironment.h"
#include "../AESoundManager.h"
#include "../AudioEngine.h"
#include "../GameAudioEvents.h"
#include "../Hardware/AEAudioHardware.h"
#include "../Hardware/AEAudioUtility.h"
#include "../SoundBankSlots.h"
#include "../SoundBanks.h"
#include "../Sounds.h"

enum eWeaponSoundCategories
{
    AE_WEAPON_SOUND_CAT_TAIL = 1,
    AE_WEAPON_SOUND_CAT_FLAME,
    AE_WEAPON_SOUND_CAT_SPRAY,
    AE_WEAPON_SOUND_CAT_EXT,
    AE_WEAPON_SOUND_CAT_MINIGUN_SPIN,
    AE_WEAPON_SOUND_CAT_MINIGUN_FIRE,
    AE_WEAPON_SOUND_CAT_MINIGUN_TAIL,
    AE_WEAPON_SOUND_CAT_MINIGUN_STOP,
    AE_WEAPON_SOUND_CAT_CHAINSAW_IDLE,
    AE_WEAPON_SOUND_CAT_CHAINSAW_ACTIVE,
    AE_WEAPON_SOUND_CAT_CHAINSAW_CUTTING,
    AE_WEAPON_SOUND_CAT_CHAINSAW_STOP,
    AE_WEAPON_SOUND_CAT_STEALTH_KNIFE_IN,
    AE_WEAPON_SOUND_CAT_STEALTH_KNIFE_OUT,
};

float gfWeaponPlaneFrequencyVariations[2] = {1.08f, 1.0f};

enum eMiniGunState
{
    AE_WEAPON_MINIGUN_STATE_SPINNING,
    AE_WEAPON_MINIGUN_STATE_FIRING,
    AE_WEAPON_MINIGUN_STATE_STOPPING,
    AE_WEAPON_MINIGUN_STATE_STOPPED,
};

enum eChainsawState
{
    AE_WEAPON_CHAINSAW_STATE_IDLE,
    AE_WEAPON_CHAINSAW_STATE_ACTIVE,
    AE_WEAPON_CHAINSAW_STATE_CUTTING,
    AE_WEAPON_CHAINSAW_STATE_STOPPING,
    AE_WEAPON_CHAINSAW_STATE_STOPPED,
};

void CAEWeaponAudioEntity::UpdateParameters(CAESound* pSound, int16 PlayTime)
{
    float fOldEmittedVolume, fOldRelativeFrequency;
    int32 CurrentTimeMs = CTimer::GetTimeInMilliseconds();

    if (PlayTime >= 0)
    {
        switch (pSound->GetAudioEvent())
        {
            case AE_WEAPON_SOUND_CAT_TAIL:
                if (CGame::currArea != AREA_MAIN_MAP)
                {
                    fOldEmittedVolume = pSound->GetEmittedVolume();
                    pSound->SetEmittedVolume(fOldEmittedVolume - 1.0f * CTimer::GetTimeStepRatio30());
                }
                break;
            case AE_WEAPON_SOUND_CAT_FLAME:
                if (m_nLastFlameThrowerFireTimeMs + 300 < (uint32)CurrentTimeMs)
                {
                    pSound->StopSoundAndForget();
                    m_nLastFlameThrowerFireTimeMs = 0;
                }
                else
                {
                    fOldEmittedVolume = pSound->GetEmittedVolume();
                    if (fOldEmittedVolume < m_pAudioEventVolumes[AUDIO_EVENT_WEAPON_FIRE] - 14.0f)
                    {
                        pSound->SetEmittedVolume(MIN(fOldEmittedVolume + 2.0f * CTimer::GetTimeStepRatio30(), m_pAudioEventVolumes[AUDIO_EVENT_WEAPON_FIRE] - 14.0f));
                    }
                }
                break;
            case AE_WEAPON_SOUND_CAT_SPRAY:
                if (m_nLastSprayCanFireTimeMs + 300 < (uint32)CurrentTimeMs)
                {
                    pSound->StopSoundAndForget();
                    m_nLastSprayCanFireTimeMs = 0;
                }
                break;
            case AE_WEAPON_SOUND_CAT_EXT:
                if (m_nLastFireExtFireTimeMs + 300 < (uint32)CurrentTimeMs)
                {
                    pSound->StopSoundAndForget();
                    m_nLastFireExtFireTimeMs = 0;
                }
                else
                {
                    fOldRelativeFrequency = pSound->GetRelativeFrequency();
                    if (fOldRelativeFrequency < 0.85f)
                    {
                        pSound->SetRelativeFrequency(MIN(fOldRelativeFrequency + 0.01f * CTimer::GetTimeStepRatio30(), 0.85f));
                    }
                }
                break;
            case AE_WEAPON_SOUND_CAT_MINIGUN_SPIN:
                if (m_nLastMiniGunFireTimeMs + 300 < (uint32)CurrentTimeMs)
                    PlayMiniGunStopSound((CPhysical*)pSound->GetpPhysicalEntity());
                if (m_nMiniGunState != AE_WEAPON_MINIGUN_STATE_SPINNING && m_nMiniGunState != AE_WEAPON_MINIGUN_STATE_FIRING)
                {
                    pSound->StopSoundAndForget();
                    m_bMiniGunSpinActive = false;
                }
                break;
            case AE_WEAPON_SOUND_CAT_MINIGUN_FIRE:
                if (m_nLastMiniGunFireTimeMs + 300 < (uint32)CurrentTimeMs)
                    PlayMiniGunStopSound((CPhysical*)pSound->GetpPhysicalEntity());
                if (m_nMiniGunState != AE_WEAPON_MINIGUN_STATE_FIRING)
                {
                    pSound->StopSoundAndForget();
                    m_bMiniGunFireActive = false;
                }
                break;
            case AE_WEAPON_SOUND_CAT_MINIGUN_TAIL:
                if (m_nMiniGunState != AE_WEAPON_MINIGUN_STATE_FIRING)
                {
                    fOldEmittedVolume = pSound->GetEmittedVolume();
                    if (fOldEmittedVolume > -30.0f)
                        pSound->SetEmittedVolume(fOldEmittedVolume - 1.5f * CTimer::GetTimeStepRatio30());
                    else
                        pSound->StopSoundAndForget();
                }
                break;
            case AE_WEAPON_SOUND_CAT_CHAINSAW_IDLE:
                if (m_nLastChainsawEventTimeMs + 300 < (uint32)CurrentTimeMs)
                    m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_STOPPED;
                if (m_nChainsawState != AE_WEAPON_CHAINSAW_STATE_IDLE)
                    pSound->StopSoundAndForget();
                break;
            case AE_WEAPON_SOUND_CAT_CHAINSAW_ACTIVE:
                if (m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_CUTTING)
                {
                    if (m_nLastChainsawEventTimeMs + 400 < (uint32)CurrentTimeMs)
                    {
                        m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_ACTIVE;
                        m_nLastChainsawEventTimeMs = CurrentTimeMs;
                    }
                    else
                    {
                        fOldRelativeFrequency = pSound->GetRelativeFrequency();
                        if (fOldRelativeFrequency > 0.85f)
                        {
                            pSound->SetRelativeFrequency(MAX(fOldRelativeFrequency - 0.15f * CTimer::GetTimeStepRatio30(), 0.85f));
                        }
                    }
                }
                else if (m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_ACTIVE)
                {
                    fOldRelativeFrequency = pSound->GetRelativeFrequency();
                    if (fOldRelativeFrequency < 1.0f)
                    {
                        pSound->SetRelativeFrequency(MIN(fOldRelativeFrequency + 0.03f * CTimer::GetTimeStepRatio30(), 1.0f));
                    }
                    if (m_nLastChainsawEventTimeMs + 300 < (uint32)CurrentTimeMs)
                        PlayChainsawStopSound((CPhysical*)pSound->GetpPhysicalEntity());
                }
                else
                    pSound->StopSoundAndForget();
                break;
            case AE_WEAPON_SOUND_CAT_CHAINSAW_STOP:
                if (m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_STOPPING && PlayTime > 1000)
                    m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_IDLE;
                break;
            case AE_WEAPON_SOUND_CAT_STEALTH_KNIFE_IN:
                if ((int32)pSound->GetClientVariable() + 820 < CurrentTimeMs)
                    pSound->SetRelativeFrequency(0.84f);
                break;
            case AE_WEAPON_SOUND_CAT_STEALTH_KNIFE_OUT:
                if ((int32)pSound->GetClientVariable() + 2200 < CurrentTimeMs)
                    pSound->SetRelativeFrequency(1.0f);
                break;
            default:
                fOldEmittedVolume = pSound->GetEmittedVolume();
                if (fOldEmittedVolume > 0.0f)
                {
                    pSound->SetEmittedVolume(MAX(fOldEmittedVolume - 2.5f * CTimer::GetTimeStepRatio30(), 0.0f));
                }
                break;
        }
    }
    else if (PlayTime == -1)
    {
        if (pSound == m_pFlameThrowerIdleGasLoopSound)
            m_pFlameThrowerIdleGasLoopSound = NULL;
        else if (pSound->GetAudioEvent() == AE_WEAPON_SOUND_CAT_MINIGUN_STOP && m_nMiniGunState == AE_WEAPON_MINIGUN_STATE_STOPPING)
            m_nMiniGunState = AE_WEAPON_MINIGUN_STATE_STOPPED;
    }
}

void CAEWeaponAudioEntity::Initialise()
{
    m_nMiniGunState = AE_WEAPON_MINIGUN_STATE_STOPPED;
    m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_STOPPED;

    if (!AudioEngine.IsLoadingTuneActive())
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
}

void CAEWeaponAudioEntity::Terminate()
{
    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
}

void CAEWeaponAudioEntity::Reset()
{
    AESoundManager.CancelSoundsOwnedByAudioEntity(this, true);
    m_nLastFlameThrowerFireTimeMs = 0;
    m_nLastSprayCanFireTimeMs = 0;
    m_nLastFireExtFireTimeMs = 0;
    m_pFlameThrowerIdleGasLoopSound = NULL;
    m_nLastWeaponPlaneFrequencyIndex = 0;
    m_nLastMiniGunFireTimeMs = 0;
    m_bMiniGunSpinActive = false;
    m_bMiniGunFireActive = false;
    m_nLastChainsawEventTimeMs = 0;
    m_nLastGunFireTimeMs = 0;
    m_pLastGunFirePhysical = NULL;
}

static bool IsLoudGun(eWeaponType WeaponType)
{
    return (WeaponType >= WEAPONTYPE_PISTOL && WeaponType <= WEAPONTYPE_SNIPERRIFLE && WeaponType != WEAPONTYPE_PISTOL_SILENCED) || WeaponType == WEAPONTYPE_MINIGUN;
}

void CAEWeaponAudioEntity::WeaponFire(eWeaponType WeaponType, CPhysical* pParentPhysical, tAudioEvent AudioEvent)
{
    if (pParentPhysical)
    {
        if (IsLoudGun(WeaponType) && AudioEvent != AUDIO_EVENT_WEAPON_FIRE_MINIGUN_NO_AMMO && (pParentPhysical == FindPlayerPed() || pParentPhysical == FindPlayerVehicle()))
            AEAudioHardware.DuckStreams();

        switch (WeaponType)
        {
            case WEAPONTYPE_PISTOL:
                PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_EAGLE_DRYFIRE, SND_GENRL_WEAPONS_EAGLE_LOWS, SND_GENRL_WEAPONS_EAGLE_SHOT_L, SND_GENRL_WEAPONS_EAGLE_SHOT_R,
                              SND_GENRL_WEAPONS_EAGLE_TAIL_L, AudioEvent, 0.0f, 1.41421f, 1.0f);
                break;
            case WEAPONTYPE_DESERT_EAGLE:
                PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_EAGLE_DRYFIRE, SND_GENRL_WEAPONS_EAGLE_LOWS, SND_GENRL_WEAPONS_EAGLE_SHOT_L, SND_GENRL_WEAPONS_EAGLE_SHOT_R,
                              SND_GENRL_WEAPONS_EAGLE_TAIL_L, AudioEvent, 0.0f, 0.94387f, 1.0f);
                break;
            case WEAPONTYPE_PISTOL_SILENCED:
                PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_SILENCED_DRYFIRE, SND_GENRL_WEAPONS_SILENCED_LOWS, SND_GENRL_WEAPONS_SILENCED_SHOT_L,
                              SND_GENRL_WEAPONS_SILENCED_SHOT_L, -1, AudioEvent, -7.0f, 1.0f, 1.0f);
                break;
            case WEAPONTYPE_AK47:
            case WEAPONTYPE_M4:
                PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_AK_DRYFIRE, SND_GENRL_WEAPONS_EAGLE_LOWS, SND_GENRL_WEAPONS_AK_SHOT_L, SND_GENRL_WEAPONS_AK_SHOT_R,
                              SND_GENRL_WEAPONS_AK_TAIL_L, AudioEvent, 0.0f, 1.0f, 1.0f);
                break;
            case WEAPONTYPE_MICRO_UZI:
                PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_9MM1DRY, SND_GENRL_WEAPONS_9MM1LOWS, SND_GENRL_WEAPONS_9MM1SHOT_L, SND_GENRL_WEAPONS_9MM1SHOT_R,
                              SND_GENRL_WEAPONS_9MM1TAIL, AudioEvent, 0.0f, 1.0f, 1.0f);
                break;
            case WEAPONTYPE_TEC9:
                PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_9MM1DRY, SND_GENRL_WEAPONS_9MM1LOWS, SND_GENRL_WEAPONS_9MM1SHOT_L, SND_GENRL_WEAPONS_9MM1SHOT_R,
                              SND_GENRL_WEAPONS_9MM1TAIL, AudioEvent, 0.0f, 1.25992f, 1.0f);
                break;
            case WEAPONTYPE_MP5:
                PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_9MM1DRY, SND_GENRL_WEAPONS_9MM1LOWS, SND_GENRL_WEAPONS_MP5SHOT_L, SND_GENRL_WEAPONS_MP5SHOT_R,
                              SND_GENRL_WEAPONS_9MM1TAIL, AudioEvent, 0.0f, 1.0f, 1.0f);
                break;
            case WEAPONTYPE_SNIPERRIFLE:
                PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_EAGLE_DRYFIRE, SND_GENRL_WEAPONS_EAGLE_LOWS, SND_GENRL_WEAPONS_SNIPER_SHOT_L, SND_GENRL_WEAPONS_SNIPER_SHOT_R,
                              SND_GENRL_WEAPONS_SHOTGUN_TAIL_R, AudioEvent, 0.0f, 1.0f, 1.0f);
                break;
            case WEAPONTYPE_COUNTRYRIFLE:
                PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_EAGLE_DRYFIRE, SND_GENRL_WEAPONS_EAGLE_LOWS, SND_GENRL_WEAPONS_SNIPER_SHOT_L, SND_GENRL_WEAPONS_SNIPER_SHOT_R,
                              SND_GENRL_WEAPONS_SHOTGUN_TAIL_R, AudioEvent, 0.0f, 0.89f, 1.0f);
                break;
            case WEAPONTYPE_SHOTGUN:
            case WEAPONTYPE_SPAS12_SHOTGUN:
                PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_SHOTGUN_DRYFIRE, SND_GENRL_WEAPONS_SHOTGUN_LOWS, SND_GENRL_WEAPONS_SHOTGUN_SHOT_L,
                              SND_GENRL_WEAPONS_SHOTGUN_SHOT_R, SND_GENRL_WEAPONS_SHOTGUN_TAIL_R, AudioEvent, 0.0f, 1.0f, 1.0f);
                break;
            case WEAPONTYPE_SAWNOFF_SHOTGUN:
                PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_SHOTGUN_DRYFIRE, SND_GENRL_WEAPONS_SHOTGUN_LOWS, SND_GENRL_WEAPONS_SHOTGUN_SHOT_L,
                              SND_GENRL_WEAPONS_SHOTGUN_SHOT_R, SND_GENRL_WEAPONS_SHOTGUN_TAIL_R, AudioEvent, 0.0f, 0.7937f, 0.93f);
                break;
            case WEAPONTYPE_FLAMETHROWER:
                if (m_nLastFlameThrowerFireTimeMs == 0)
                    PlayFlameThrowerSounds(pParentPhysical, SND_GENRL_WEAPONS_TRIGGER, SND_GENRL_VEHICLE_GEN_THRUST, AudioEvent, -14.0f, 1.0f);
                m_nLastFlameThrowerFireTimeMs = CTimer::GetTimeInMilliseconds();
                break;
            case WEAPONTYPE_SPRAYCAN:
                if (m_nLastSprayCanFireTimeMs == 0)
                    PlayWeaponLoopSound(pParentPhysical, SND_GENRL_WEAPONS_SPRAY_PAINT, AudioEvent, -20.0f, 1.0f, AE_WEAPON_SOUND_CAT_SPRAY);
                m_nLastSprayCanFireTimeMs = CTimer::GetTimeInMilliseconds();
                break;
            case WEAPONTYPE_EXTINGUISHER:
                if (m_nLastFireExtFireTimeMs == 0)
                    PlayWeaponLoopSound(pParentPhysical, SND_GENRL_WEAPONS_FIRE_EXT, AudioEvent, -20.0f, 0.7937f, AE_WEAPON_SOUND_CAT_EXT);
                m_nLastFireExtFireTimeMs = CTimer::GetTimeInMilliseconds();
                break;
            case WEAPONTYPE_CAMERA:
                PlayCameraSound(pParentPhysical, AudioEvent, -14.0f);
                break;
            case WEAPONTYPE_DETONATOR:
                PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_DETONATOR_BEEP, -1, -1, -1, -1, AudioEvent, -14.0f, 1.0f, 1.0f);
                break;
            case WEAPONTYPE_MINIGUN:
                PlayMiniGunFireSounds(pParentPhysical, AudioEvent);
                break;
            case WEAPONTYPE_NIGHTVISION:
            case WEAPONTYPE_INFRARED:
                PlayGoggleSound(SND_GENRL_WEAPONS_NIGHT_VISION, AudioEvent);
                break;
            default:
                break;
        }
    }
}

void CAEWeaponAudioEntity::WeaponReload(eWeaponType WeaponType, CPhysical* pParentPhysical, tAudioEvent AudioEvent)
{
    short SoundID;
    float fVolumeOffsetdB = 0.0f, fEventVolume;

    if (pParentPhysical == NULL)
        return;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    switch (WeaponType)
    {
        case WEAPONTYPE_PISTOL:
        case WEAPONTYPE_PISTOL_SILENCED:
            if (AudioEvent == AUDIO_EVENT_WEAPON_RELOAD_A)
                SoundID = SND_GENRL_WEAPONS_HANDGUN_A;
            else
                SoundID = SND_GENRL_WEAPONS_PISTOL_B;
            break;
        case WEAPONTYPE_DESERT_EAGLE:
            if (AudioEvent == AUDIO_EVENT_WEAPON_RELOAD_A)
                SoundID = SND_GENRL_WEAPONS_HANDGUN_A;
            else
                SoundID = SND_GENRL_WEAPONS_EAGLE_B;
            break;
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
            if (AudioEvent == AUDIO_EVENT_WEAPON_RELOAD_A)
                SoundID = SND_GENRL_WEAPONS_AK_A;
            else
                SoundID = SND_GENRL_WEAPONS_AK_B;
            break;
        case WEAPONTYPE_MICRO_UZI:
        case WEAPONTYPE_MP5:
        case WEAPONTYPE_TEC9:
            if (AudioEvent == AUDIO_EVENT_WEAPON_RELOAD_A)
                SoundID = SND_GENRL_WEAPONS_UZI_A;
            else
                SoundID = SND_GENRL_WEAPONS_UZI_B;
            break;
        case WEAPONTYPE_SNIPERRIFLE:
            if (AudioEvent == AUDIO_EVENT_WEAPON_RELOAD_A)
                SoundID = SND_GENRL_WEAPONS_HANDGUN_A;
            else
                SoundID = SND_GENRL_WEAPONS_AK_B;
            break;
        case WEAPONTYPE_COUNTRYRIFLE:
            if (AudioEvent != AUDIO_EVENT_WEAPON_RELOAD_A)
                return;
            SoundID = SND_GENRL_WEAPONS_AK_B;
            fVolumeOffsetdB = -6.0f;
            break;
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_SPAS12_SHOTGUN:
            if (AudioEvent == AUDIO_EVENT_WEAPON_RELOAD_A)
                SoundID = SND_GENRL_WEAPONS_SHOTGUN_A;
            else
                SoundID = SND_GENRL_WEAPONS_SHOTGUN_B;
            break;
        case WEAPONTYPE_SAWNOFF_SHOTGUN:
            if (AudioEvent == AUDIO_EVENT_WEAPON_RELOAD_A)
                SoundID = SND_GENRL_WEAPONS_SAWNOFF_A;
            else
                SoundID = SND_GENRL_WEAPONS_SAWNOFF_B;
            break;
        default:
            return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SoundID, this, pParentPhysical->GetPosition(), fEventVolume, 0.66f, 1.0f, 1.0f, 0, 0x80, 0.0f, 0);
    ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEWeaponAudioEntity::PlayFlameThrowerIdleGasLoop(CPhysical* pParentPhysical)
{
    if (m_pFlameThrowerIdleGasLoopSound == NULL)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_GAS_LOOP, this, pParentPhysical->GetPosition(), m_pAudioEventVolumes[AUDIO_EVENT_FLAMETHROWER_IDLE],
                                0.66f, 1.0f, 1.0f, 0, 0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        m_pFlameThrowerIdleGasLoopSound = AESoundManager.RequestNewSound(&ScratchSound);
    }
}

void CAEWeaponAudioEntity::StopFlameThrowerIdleGasLoop()
{
    if (m_pFlameThrowerIdleGasLoopSound)
    {
        m_pFlameThrowerIdleGasLoopSound->StopSoundAndForget();
        m_pFlameThrowerIdleGasLoopSound = NULL;
    }
}

void CAEWeaponAudioEntity::ReportChainsawEvent(CPhysical* pParentPhysical, tAudioEvent AudioEvent)
{
    float fEventVolume;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_CHAINSAW_P, SND_BANK_SLOT_PLAYER_ENGINE_P))
    {
        // the slot holds the local player's engine while they drive
        if (FindPlayerVehicle())
            return;
        if (AESoundManager.AreSoundsPlayingInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P))
            AESoundManager.CancelSoundsInBankSlot(SND_BANK_SLOT_PLAYER_ENGINE_P, false);
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_CHAINSAW_P, SND_BANK_SLOT_PLAYER_ENGINE_P);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent];

    switch (AudioEvent)
    {
        case AUDIO_EVENT_WEAPON_CHAINSAW_IDLE:
            if (m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_STOPPED || m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_IDLE)
            {
                if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AE_WEAPON_SOUND_CAT_CHAINSAW_IDLE, this))
                {
                    ScratchSound.Initialise(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_GENRL_CHAINSAW_P_SAW_ID, this, pParentPhysical->GetPosition(), fEventVolume, 0.66f, 1.0f, 0.0f, 0,
                                            0x84, 0.0f, 0);
                    ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
                    ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_CHAINSAW_IDLE);
                    AESoundManager.RequestNewSound(&ScratchSound);
                }
                m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_IDLE;
                m_nLastChainsawEventTimeMs = CTimer::GetTimeInMilliseconds();
            }
            break;
        case AUDIO_EVENT_WEAPON_CHAINSAW_ACTIVE:
            if (m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_STOPPING || m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_IDLE || m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_ACTIVE)
            {
                if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AE_WEAPON_SOUND_CAT_CHAINSAW_ACTIVE, this))
                {
                    ScratchSound.Initialise(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_GENRL_CHAINSAW_P_SAW_CRZ, this, pParentPhysical->GetPosition(), fEventVolume, 1.25f, 1.0f, 0.0f, 0,
                                            0x84, 0.0f, 0);
                    ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
                    ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_CHAINSAW_ACTIVE);
                    AESoundManager.RequestNewSound(&ScratchSound);
                }
                m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_ACTIVE;
                m_nLastChainsawEventTimeMs = CTimer::GetTimeInMilliseconds();
            }
            break;
        case AUDIO_EVENT_WEAPON_CHAINSAW_CUTTING:
            if (m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_ACTIVE || m_nChainsawState == AE_WEAPON_CHAINSAW_STATE_CUTTING)
            {
                m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_CUTTING;
                m_nLastChainsawEventTimeMs = CTimer::GetTimeInMilliseconds();
            }
            break;
    }
}

void CAEWeaponAudioEntity::ReportStealthKill(eWeaponType WeaponType, CPhysical* pParentPhysical, tAudioEvent AudioEvent)
{
    float fEventVolume;

    if (WeaponType == WEAPONTYPE_KNIFE)
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
        {
            if (!AudioEngine.IsLoadingTuneActive())
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
            return;
        }

        fEventVolume = m_pAudioEventVolumes[AudioEvent];

        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_STAB, this, pParentPhysical->GetPosition(), fEventVolume - 6.0f, 1.0f, 0.0f, 1.0f, 0, 0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_STEALTH_KNIFE_IN);
        ScratchSound.SetClientVariable(CTimer::GetTimeInMilliseconds());
        AESoundManager.RequestNewSound(&ScratchSound);

        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
        {
            if (!AudioEngine.IsLoadingTuneActive())
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS);
            return;
        }

        ScratchSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_GORE_SPLAT1, this, pParentPhysical->GetPosition(), fEventVolume, 1.0f, 0.0f, 1.0f, 0, 0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_STEALTH_KNIFE_OUT);
        ScratchSound.SetClientVariable(CTimer::GetTimeInMilliseconds());
        AESoundManager.RequestNewSound(&ScratchSound);
    }
}

// a far shot: from where on it changes, where it has all changed, how much further it carries than up close, the high
// frequencies left of it besides the air's part, and its tail's pitch and volume, longer and louder than the shot itself
static const float FAR_SHOT_START = 20.0f;
static const float FAR_SHOT_END = 200.0f;
static const float FAR_SHOT_ROLLOFF = 4.0f;
static const float FAR_SHOT_GAIN_HF = 0.4f;
static const float FAR_SHOT_TAIL_FREQUENCY = 0.7f;
static const float FAR_SHOT_TAIL_VOLUME = 3.0f;

// no two shots are the same: the pitch, and the volumes of the layers against each other, in db
static const float SHOT_FREQUENCY_VARIANCE = 0.04f;
static const float SHOT_LAYER_VARIANCE = 2.0f;

bool CAEWeaponAudioEntity::PlayGunSounds(CPhysical* pParentPhysical, int16 DryFireID, int16 SubID, int16 MainLeftID, int16 MainRightID, int16 TailID, tAudioEvent AudioEvent,
                                         float fVolumeOffsetdB, float fPrimaryFrequencyScalingFactor, float fTailFrequencyScalingFactor)
{
    int8 WeaponPlaneFrequencyIndex;
    float fEventVolume, fDistance, fNormalisedDistance, fDistanceRatio, fStereoVolumeRatio;
    float fStereoShotVolume, fMonoShotVolume;
    float fShotFrequencyScalingFactor, fFrequencyScalingFactorL, fFrequencyScalingFactorR;
    float fRolloffFactor = 1.0f, fTailVolume;
    CVector vLeft(-1.0f, 0.0f, 0.0f);
    CVector vRight(1.0f, 0.0f, 0.0f);
    CVector vRelativePosition;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return false;
    }

    uint32 CurrentTimeMs = CTimer::GetTimeInMilliseconds();
    // the same shooter's shots 25 ms apart at least, other shooters aren't held back
    if (pParentPhysical == m_pLastGunFirePhysical && CurrentTimeMs < m_nLastGunFireTimeMs + 25)
        return false;
    m_nLastGunFireTimeMs = CurrentTimeMs;
    m_pLastGunFirePhysical = pParentPhysical;

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_PLANE)
    {
        fRolloffFactor = 1.6f;
        WeaponPlaneFrequencyIndex = (m_nLastWeaponPlaneFrequencyIndex + 1) % 2;
        m_nLastWeaponPlaneFrequencyIndex = WeaponPlaneFrequencyIndex;
        fPrimaryFrequencyScalingFactor *= gfWeaponPlaneFrequencyVariations[WeaponPlaneFrequencyIndex] * 0.7937f;
    }
    else if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
    {
        fRolloffFactor = 1.8f;
        fPrimaryFrequencyScalingFactor *= 0.7937f;
    }

    // the minigun's sounds follow its state, they can't come late
    int32 nDelay = 0;
    float fDryVolume = fEventVolume, fSubVolume = fEventVolume, fTailOffset = -20.0f;
    float fGainHF = 1.0f, fTailGainHF = 1.0f;
    if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE)
    {
        if (pParentPhysical != FindPlayerPed() && pParentPhysical != FindPlayerVehicle())
        {
            fDistance = (pParentPhysical->GetPosition() - TheCamera.GetPosition()).Magnitude();
            nDelay = CAEAudioEnvironment::GetSoundDelay(fDistance);

            // the silenced ones, which have no tail, don't carry
            if (TailID != -1)
            {
                float fFar = CMaths::Clamp((fDistance - FAR_SHOT_START) / (FAR_SHOT_END - FAR_SHOT_START), 0.0f, 1.0f);
                fRolloffFactor = CMaths::Lerp(1.0f, FAR_SHOT_ROLLOFF, fFar);
                fGainHF = CMaths::Lerp(1.0f, FAR_SHOT_GAIN_HF, fFar);
                // the tail is front end, the sound manager doesn't know how far it is
                fTailGainHF = fGainHF * CAEAudioEnvironment::GetAirAbsorption(fDistance);
                fTailFrequencyScalingFactor *= CMaths::Lerp(1.0f, FAR_SHOT_TAIL_FREQUENCY, fFar);
                fTailOffset += FAR_SHOT_TAIL_VOLUME * fFar;
            }
        }

        fPrimaryFrequencyScalingFactor *= 1.0f + CAEAudioUtility::GetRandomNumberInRange(-SHOT_FREQUENCY_VARIANCE, SHOT_FREQUENCY_VARIANCE);
        fTailFrequencyScalingFactor *= 1.0f + CAEAudioUtility::GetRandomNumberInRange(-SHOT_FREQUENCY_VARIANCE, SHOT_FREQUENCY_VARIANCE);
        fDryVolume += CAEAudioUtility::GetRandomNumberInRange(-SHOT_LAYER_VARIANCE, SHOT_LAYER_VARIANCE);
        fSubVolume += CAEAudioUtility::GetRandomNumberInRange(-SHOT_LAYER_VARIANCE, SHOT_LAYER_VARIANCE);
        fTailOffset += CAEAudioUtility::GetRandomNumberInRange(-SHOT_LAYER_VARIANCE, SHOT_LAYER_VARIANCE);
    }

    if (DryFireID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, DryFireID, this, pParentPhysical->GetPosition(), fDryVolume, 0.66f * fRolloffFactor, fPrimaryFrequencyScalingFactor, 1.0f,
                                0, 0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO || AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_FIRE);
        ScratchSound.SetGainHF(fGainHF);
        AESoundManager.RequestNewSound(&ScratchSound, nDelay);
    }

    if (SubID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SubID, this, pParentPhysical->GetPosition(), fSubVolume, 0.9f * fRolloffFactor, fPrimaryFrequencyScalingFactor, 1.0f, 0,
                                0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO || AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_FIRE);
        ScratchSound.SetGainHF(fGainHF);
        AESoundManager.RequestNewSound(&ScratchSound, nDelay);
    }

    if (AudioEvent != AUDIO_EVENT_WEAPON_FIRE_PLANE && AudioEvent != AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
    {
        CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativePosition, pParentPhysical);
        fDistance = vRelativePosition.Magnitude();
        fNormalisedDistance = fDistance / (1.25f * fRolloffFactor);
        // the stereo layer and the tail from the shot's side, not from both
        if (fDistance > 0.0f)
            vLeft = vRight = vRelativePosition / fDistance;

        float fInverseRolloff = 1.0f / fRolloffFactor;
        float fNearDistance = 5.0f * fInverseRolloff;

        if (fNormalisedDistance <= fNearDistance)
        {
            float fNearVolume = fEventVolume - 3.0f;
            fStereoShotVolume = fNearVolume + CAEAudioEnvironment::GetDistanceAttenuation(fNormalisedDistance);
            fMonoShotVolume = fNearVolume;
        }
        else
        {
            float fFarDistance = 12.0f * fInverseRolloff;

            if (fNormalisedDistance >= fFarDistance)
            {
                fStereoShotVolume = AE_VOLUME_SILENT;
                fMonoShotVolume = fEventVolume;
            }
            else
            {
                fDistanceRatio = (fFarDistance - fNormalisedDistance) / (fFarDistance - fNearDistance);
                fStereoVolumeRatio = fDistanceRatio * 0.7071f;
                fStereoShotVolume = CAEAudioEnvironment::GetDistanceAttenuation(fNormalisedDistance) + 20.0f * CMaths::Log10(fStereoVolumeRatio) + fEventVolume;
                fMonoShotVolume = fEventVolume + 20.0f * CMaths::Log10((1.0f - fDistanceRatio) * (1.0f - 0.7071f) + 0.7071f);
            }
        }
    }
    else
    {
        fStereoShotVolume = AE_VOLUME_SILENT;
        fMonoShotVolume = fEventVolume;
    }

    fShotFrequencyScalingFactor = fPrimaryFrequencyScalingFactor * (1.0f + CAEAudioUtility::GetRandomNumberInRange(-0.02f, 0.02f));

    if (MainLeftID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, MainLeftID, this, vLeft, fStereoShotVolume, 1.25f * fRolloffFactor, fShotFrequencyScalingFactor, 1.0f, 0, 0x1005, 0.0f,
                                0);
        if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO || AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_FIRE);
        ScratchSound.SetGainHF(fGainHF);
        AESoundManager.RequestNewSound(&ScratchSound, nDelay);
    }

    if (MainRightID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, MainRightID, this, vRight, fStereoShotVolume, 1.25f * fRolloffFactor, fShotFrequencyScalingFactor, 1.0f, 0, 0x1005, 0.0f,
                                0);
        if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO || AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_FIRE);
        ScratchSound.SetGainHF(fGainHF);
        AESoundManager.RequestNewSound(&ScratchSound, nDelay);
    }

    if (MainLeftID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, MainLeftID, this, pParentPhysical->GetPosition(), fMonoShotVolume, 1.25f * fRolloffFactor, fShotFrequencyScalingFactor,
                                1.0f, 0, 0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO || AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_FIRE);
        ScratchSound.SetGainHF(fGainHF);
        AESoundManager.RequestNewSound(&ScratchSound, nDelay);
    }

    if (MainRightID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, MainRightID, this, pParentPhysical->GetPosition(), fMonoShotVolume, 1.25f * fRolloffFactor, fShotFrequencyScalingFactor,
                                1.0f, 0, 0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO || AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_FIRE);
        ScratchSound.SetGainHF(fGainHF);
        AESoundManager.RequestNewSound(&ScratchSound, nDelay);
    }

    if ((TailID != -1) && AudioEvent != AUDIO_EVENT_WEAPON_FIRE_PLANE && AudioEvent != AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE)
    {
        if (CAEAudioUtility::ResolveProbability(0.5f))
        {
            fFrequencyScalingFactorL = fTailFrequencyScalingFactor * 1.18921f;
            fFrequencyScalingFactorR = fTailFrequencyScalingFactor;
        }
        else
        {
            fFrequencyScalingFactorL = fTailFrequencyScalingFactor;
            fFrequencyScalingFactorR = fTailFrequencyScalingFactor * 1.18921f;
        }

        CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativePosition, pParentPhysical);
        float fTailRolloffFactor = fRolloffFactor * 3.5f;
        fNormalisedDistance = vRelativePosition.Magnitude() / fTailRolloffFactor;
        fTailVolume = fEventVolume + fTailOffset + CAEAudioEnvironment::GetDistanceAttenuation(fNormalisedDistance);

        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, TailID, this, vLeft, MIN(fTailVolume, 0.0f), fTailRolloffFactor, fFrequencyScalingFactorL, 1.0f, 0, 0x1405, 0.0f, 0);
        if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO)
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_TAIL);
        else
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_TAIL);
        ScratchSound.SetGainHF(fTailGainHF);
        ScratchSound.SetOutside(nDelay > 0);
        AESoundManager.RequestNewSound(&ScratchSound, nDelay);

        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, TailID, this, vRight, fTailVolume < 0.0f ? fTailVolume : 0.0f, fTailRolloffFactor, fFrequencyScalingFactorR, 1.0f, 0,
                                0x1405, 0.0f, 0);
        ScratchSound.SetAudioEvent(AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO ? AE_WEAPON_SOUND_CAT_MINIGUN_TAIL : AE_WEAPON_SOUND_CAT_TAIL);
        ScratchSound.SetGainHF(fTailGainHF);
        ScratchSound.SetOutside(nDelay > 0);
        AESoundManager.RequestNewSound(&ScratchSound, nDelay);
    }
    return true;
}

void CAEWeaponAudioEntity::PlayFlameThrowerSounds(CPhysical* pParentPhysical, int16 DryFireID, int16 FlameID, tAudioEvent AudioEvent, float fVolumeOffsetdB,
                                                  float fFrequencyScalingFactor)
{
    float fEventVolume;
    CVector vLeft(-1.0f, 0.0f, 0.0f);
    CVector vRight(1.0f, 0.0f, 0.0f);

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    if (DryFireID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, DryFireID, this, pParentPhysical->GetPosition(), fEventVolume - 6.0f, 0.66f, fFrequencyScalingFactor, 1.0f, 0, 0x84,
                                0.02f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
    {
        AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN);
        return;
    }

    if (FlameID != -1)
    {
        ScratchSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, FlameID, this, pParentPhysical->GetPosition(), fEventVolume - 20.0f, 2.0f, fFrequencyScalingFactor * 0.7937f, 1.0f, 0,
                                0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_FLAME);
        AESoundManager.RequestNewSound(&ScratchSound);
    }
}

void CAEWeaponAudioEntity::PlayWeaponLoopSound(CPhysical* pParentPhysical, int16 LoopSoundID, tAudioEvent AudioEvent, float fVolumeOffsetdB, float fFrequencyScalingFactor,
                                               int SoundCategory)
{
    float fEventVolume;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, LoopSoundID, this, pParentPhysical->GetPosition(), fEventVolume, 1.0f, fFrequencyScalingFactor, 1.0f, 0, 0xa4, 0.0f, 0);
    ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
    ScratchSound.SetAudioEvent(SoundCategory);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEWeaponAudioEntity::PlayCameraSound(CPhysical* pParentPhysical, tAudioEvent AudioEvent, float fVolumeOffsetdB)
{
    float fEventVolume;

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

    ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_CAMERA, this, pParentPhysical->GetPosition(), fEventVolume, 0.66f, 1.0f, 1.0f, 0, 0x90, 0.0f, 0);
    ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
    AESoundManager.RequestNewSound(&ScratchSound);
}

void CAEWeaponAudioEntity::PlayMiniGunFireSounds(CPhysical* pParentPhysical, tAudioEvent AudioEvent)
{
    float fFrequencyScalingFactor = 1.0f, fRolloffFactor = 1.0f, fEventVolume;

    if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO || AudioEvent == AUDIO_EVENT_WEAPON_FIRE)
    {
        if (!m_bMiniGunFireActive)
        {
            m_bMiniGunFireActive = PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_MINIGUNHIGHS, SND_GENRL_WEAPONS_MINIGUNLOWS, SND_GENRL_WEAPONS_MINIGUN_SHOT_L,
                                                 SND_GENRL_WEAPONS_MINIGUN_SHOT_R, SND_GENRL_WEAPONS_MINIGUN_TAIL, AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO, 0.0f, 1.0f, 1.0f);
        }
        m_nMiniGunState = AE_WEAPON_MINIGUN_STATE_FIRING;
    }
    else if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_PLANE)
    {
        if (!m_bMiniGunFireActive)
        {
            m_bMiniGunFireActive = PlayGunSounds(pParentPhysical, SND_GENRL_WEAPONS_MINIGUNHIGHS, SND_GENRL_WEAPONS_MINIGUNLOWS, SND_GENRL_WEAPONS_MINIGUN_SHOT_L,
                                                 SND_GENRL_WEAPONS_MINIGUN_SHOT_R, SND_GENRL_WEAPONS_MINIGUN_TAIL, AUDIO_EVENT_WEAPON_FIRE_MINIGUN_PLANE, 0.0f, 1.0f, 1.0f);
        }
        m_nMiniGunState = AE_WEAPON_MINIGUN_STATE_FIRING;
    }
    else if (AudioEvent == AUDIO_EVENT_WEAPON_FIRE_MINIGUN_NO_AMMO)
    {
        if (!m_bMiniGunSpinActive)
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
            {
                if (!AudioEngine.IsLoadingTuneActive())
                    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
                return;
            }

            fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_WEAPON_FIRE_MINIGUN_NO_AMMO];
            // 0.66f * fRolloffFactor as in PlayGunSounds is a guess
            fRolloffFactor = 1.0f;
            fFrequencyScalingFactor = 1.0f;

            ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_MINIGUNEMPTY, this, pParentPhysical->GetPosition(), fEventVolume, 0.66f * fRolloffFactor,
                                    fFrequencyScalingFactor, 0.0f, 0, 0x84, 0.0f, 0);
            ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
            ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_SPIN);
            AESoundManager.RequestNewSound(&ScratchSound);

            m_bMiniGunSpinActive = true;
        }
        m_nMiniGunState = AE_WEAPON_MINIGUN_STATE_SPINNING;
    }

    m_nLastMiniGunFireTimeMs = CTimer::GetTimeInMilliseconds();
}

void CAEWeaponAudioEntity::PlayMiniGunStopSound(CPhysical* pParentPhysical)
{
    float fRolloffFactor = 1.0f, fFrequencyScalingFactor = 1.0f, fEventVolume;

    if (pParentPhysical == NULL)
    {
        m_nMiniGunState = AE_WEAPON_MINIGUN_STATE_STOPPED;
        return;
    }

    if (m_nMiniGunState != AE_WEAPON_MINIGUN_STATE_STOPPING)
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
        {
            if (!AudioEngine.IsLoadingTuneActive())
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
            return;
        }

        fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_WEAPON_FIRE_MINIGUN_STOP];

        if (pParentPhysical->GetIsTypeVehicle())
        {
            if (((CVehicle*)pParentPhysical)->GetVehicleType() == VEHICLE_TYPE_PLANE)
            {
                fRolloffFactor = 1.8f;
                fFrequencyScalingFactor = 0.7937f;
            }
        }

        ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_MINIGUNOFF, this, pParentPhysical->GetPosition(), fEventVolume, 0.66f * fRolloffFactor,
                                fFrequencyScalingFactor, 1.0f, 0, 0x84, 0.0f, 0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_MINIGUN_STOP);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    m_nMiniGunState = AE_WEAPON_MINIGUN_STATE_STOPPING;
}

void CAEWeaponAudioEntity::PlayChainsawStopSound(CPhysical* pParentPhysical)
{
    float fEventVolume;

    if (pParentPhysical == NULL)
    {
        m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_STOPPED;
        return;
    }

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_CHAINSAW_P, SND_BANK_SLOT_PLAYER_ENGINE_P))
    {
        m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_STOPPED;
        return;
    }

    if (m_nChainsawState != AE_WEAPON_CHAINSAW_STATE_STOPPING)
    {
        fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_WEAPON_CHAINSAW_ACTIVE];

        ScratchSound.Initialise(SND_BANK_SLOT_PLAYER_ENGINE_P, SND_GENRL_CHAINSAW_P_SAW_OFF, this, pParentPhysical->GetPosition(), fEventVolume, 0.66f, 1.0f, 1.0f, 0, 0x84, 0.0f,
                                0);
        ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
        ScratchSound.SetAudioEvent(AE_WEAPON_SOUND_CAT_CHAINSAW_STOP);
        AESoundManager.RequestNewSound(&ScratchSound);
    }

    m_nChainsawState = AE_WEAPON_CHAINSAW_STATE_STOPPING;
}

void CAEWeaponAudioEntity::PlayGoggleSound(short SoundID, tAudioEvent AudioEvent)
{
    float fFrequencyScalingFactorL, fFrequencyScalingFactorR;
    float fEventVolume = m_pAudioEventVolumes[AudioEvent];
    CVector vLeft(-1.0f, 0.0f, 0.0f);
    CVector vRight(1.0f, 0.0f, 0.0f);

    if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
    {
        if (!AudioEngine.IsLoadingTuneActive())
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
        return;
    }

    if (CAEAudioUtility::ResolveProbability(0.5f))
    {
        fFrequencyScalingFactorL = 1.18921f;
        fFrequencyScalingFactorR = 1.0f;
    }
    else
    {
        fFrequencyScalingFactorL = 1.0f;
        fFrequencyScalingFactorR = 1.18921f;
    }

    ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SoundID, this, vLeft, fEventVolume - 9.0f, 1.0f, fFrequencyScalingFactorL, 1.0f, 0, 0, 0.0f, 0);
    ScratchSound.SetEnvironment(0x1001);
    AESoundManager.RequestNewSound(&ScratchSound);

    ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SoundID, this, vRight, fEventVolume - 9.0f, 1.0f, fFrequencyScalingFactorR, 1.0f, 0, 0, 0.0f, 0);
    ScratchSound.SetEnvironment(0x1001);
    AESoundManager.RequestNewSound(&ScratchSound);
}
