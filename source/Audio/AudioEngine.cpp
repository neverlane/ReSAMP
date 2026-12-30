#include "AudioEngine.h"

#include "../App/App.h"
#include "../Core/Exceptions.h"
#include "../Core/FileMgr.h"
#include "../Core/Log.h"
#include "../Core/Threading/JobManager.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include "../Peds/Player.h"
#include "../World/Entity/Physical.h"
#include "AESoundManager.h"
#include "Entities/AECollisionAudioEntity.h"
#include "Entities/AEDoorAudioEntity.h"
#include "Entities/AEExplosionAudioEntity.h"
#include "Entities/AEFireAudioEntity.h"
#include "Entities/AEFrontendAudioEntity.h"
#include "Entities/AEGlobalWeaponAudioEntity.h"
#include "Entities/AEPedAudioEntity.h"
#include "Entities/AEPedSpeechAudioEntity.h"
#include "Entities/AEPoliceScannerAudioEntity.h"
#include "Entities/AEScriptAudioEntity.h"
#include "Entities/AETwinLoopSoundManager.h"
#include "Entities/AEVehicleAudioEntity.h"
#include "Entities/AEWaterCannonAudioEntity.h"
#include "Entities/AEWeaponAudioEntity.h"
#include "Entities/AEWeatherAudioEntity.h"
#include "GameAudioEvents.h"
#include "Hardware/AEAudioHardware.h"
#include "Hardware/AEAudioUtility.h"
#include "Hardware/AEModFiles.h"
#include "Radio/AEAmbienceTrackManager.h"
#include "Radio/AERadioTrackManager.h"
#include "Radio/AEUserRadioTrackManager.h"
#include "SoundBankSlots.h"
#include "SoundBanks.h"

#include <tracy/Tracy.hpp>

#include <new>
#include <stdio.h>
#include <string.h>

CAudioEngine AudioEngine;

void CAudioEngine::Service()
{
    ZoneScopedN("CAudioEngine::Service");

    int TrackPlayTime;

    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_WAKEUP_AMPLIFIER, 0.0f, 1.0f);

    if (TIMER_NOT_PAUSED)
        ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED, 0.0f, 1.0f);

    TrackPlayTime = AEAudioHardware.GetTrackPlayTime();

    AEAmbienceTrackManager.Service(TrackPlayTime);
    AERadioTrackManager.Service(TrackPlayTime);

    if (FindPlayerPed(0))
        m_pGlobalWeaponAudioEntity->ServiceAmbientGunFire();

    m_CollisionAudioEntity.Service();

    if (TIMER_PAUSED)
    {
        SetMusicFaderScalingFactor(1.0f);
        SetEffectsFaderScalingFactor(1.0f);
        SetNonStreamFaderScalingFactor(1.0f);
    }
    else
        SetNonStreamFaderScalingFactor(1.0f);

    m_ScriptAudioEntity.Service();
    CAEPedSpeechAudioEntity::Service();

    AESoundManager.Service();
    CAEPoliceScannerAudioEntity::Service();
}

bool CAudioEngine::IsLoadingTuneActive()
{
    return m_FrontendAudioEntity.IsLoadingTuneActive();
}

void CAudioEngine::InitialisePostLoading()
{
    m_FrontendAudioEntity.AddAudioEvent(AUDIO_EVENT_FRONTEND_LOADING_TUNE_STOP, 0.0f, 1.0f);
    AudioEngine.Service();

    m_CollisionAudioEntity.InitialisePostLoading();

    m_pGlobalWeaponAudioEntity = new CAEGlobalWeaponAudioEntity;
    m_pGlobalWeaponAudioEntity->Initialise();

    // fix: not for good, a bank BANKLKUP.DAT doesn't have never loads
    const uint64 timeout = SDL_GetTicks() + 10000;
    while (
        !(AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS) &&
          AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_BULLET_HITS, SND_BANK_SLOT_BULLET_HITS) &&
          AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN) &&
          AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC) &&
          AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME) &&
          AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS) &&
          AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN) && AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_DOORS, SND_BANK_SLOT_DOORS) &&
          AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER) && AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_HORN, SND_BANK_SLOT_HORN_AND_SIREN) &&
          AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING) && AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_APACHE_D, SND_BANK_SLOT_COP_HELI)))
    {
        if (SDL_GetTicks() > timeout)
        {
            CLog::Print("! audio: some of the sound banks didn't load");
            break;
        }
        AESoundManager.ServiceHardware();
    }
}

void CAudioEngine::Reset()
{
    AESoundManager.Service(true);

    if (IsRadioOn())
    {
        AERadioTrackManager.StopRadio(NULL, true);

        while (IsRadioOn())
        {
            AERadioTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AESoundManager.ServiceHardware();
        }
    }
    else if (IsAmbienceTrackActive())
    {
        StopAmbienceTrack(true);
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
    }

    m_CollisionAudioEntity.Reset();
    AERadioTrackManager.Reset();
    AEAmbienceTrackManager.Reset();

    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED, 0.0f, 1.0f);
    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
    m_FrontendAudioEntity.Reset();

    m_ScriptAudioEntity.Reset();

    if (m_pGlobalWeaponAudioEntity)
        m_pGlobalWeaponAudioEntity->Reset();

    CAEWeatherAudioEntity::StaticReset();

    CAEPoliceScannerAudioEntity::Reset();

    AESoundManager.Reset();
    AESoundManager.Service(true);
    AESoundManager.PauseManually(true);
}

void CAudioEngine::Restart()
{
    AESoundManager.PauseManually(false);
}

void CAudioEngine::Shutdown()
{
    if (IsRadioOn())
        AERadioTrackManager.StopRadio(NULL, true);
    else if (IsAmbienceTrackActive())
        StopAmbienceTrack(true);

    m_CollisionAudioEntity.Reset();
    AERadioTrackManager.Reset();

    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED, 0.0f, 1.0f);
    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
    m_FrontendAudioEntity.Reset();

    m_ScriptAudioEntity.Reset();

    CAEWeatherAudioEntity::StaticReset();

    delete m_pGlobalWeaponAudioEntity;

    AESoundManager.Reset();
    AESoundManager.Terminate();

    AEAudioHardware.Terminate();

    delete[] CAEAudioEntity::m_pAudioEventVolumes;
    CAEAudioEntity::m_pAudioEventVolumes = NULL;

    AEUserRadioTrackManager.Shutdown();
}

void CAudioEngine::SetMusicMasterVolume(int8 Volume)
{
    AEAudioHardware.SetMusicMasterScalingFactor(Volume * (1.0f / 64.0f));
}

void CAudioEngine::SetEffectsMasterVolume(int8 Volume)
{
    AEAudioHardware.SetEffectsMasterScalingFactor(Volume * (1.0f / 64.0f));
}

void CAudioEngine::SetMusicFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetMusicFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::SetEffectsFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetEffectsFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::SetStreamFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetStreamFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::SetNonStreamFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetNonStreamFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::DisableEffectsLoading()
{
    AEAudioHardware.DisableEffectsLoading();
}

void CAudioEngine::EnableEffectsLoading()
{
    AEAudioHardware.EnableEffectsLoading();
}

void CAudioEngine::ReportFrontendAudioEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fFrequencyScaling)
{
    ASSERT_NOT_IN_JOB();
    m_FrontendAudioEntity.AddAudioEvent(AudioEvent, fVolumeOffsetdB, fFrequencyScaling);
}

void CAudioEngine::ReportCollision(CEntity* pEntityA, CEntity* pEntityB, uint8 SurfaceA, uint8 SurfaceB, CVector& vPosition, CVector* pvNormal, float fImpulseMagnitude,
                                   float fRelVelSqr, bool bForceOneShot, bool bForceLooping)
{
    ASSERT_NOT_IN_JOB();
    m_CollisionAudioEntity.ReportCollision(pEntityA, pEntityB, SurfaceA, SurfaceB, vPosition, pvNormal, fImpulseMagnitude, fRelVelSqr, bForceOneShot, bForceLooping);
}

void CAudioEngine::ReportBulletHit(CEntity* pHitEntity, uint8 HitSurface, CVector& vPosition, float fAngleOfIncidence)
{
    m_CollisionAudioEntity.ReportBulletHit(pHitEntity, HitSurface, vPosition, fAngleOfIncidence);
}

void CAudioEngine::ReportObjectDestruction(CEntity* pEntity)
{
    m_CollisionAudioEntity.ReportObjectDestruction(pEntity);
}

void CAudioEngine::ReportGlassCollisionEvent(tAudioEvent AudioEvent, CVector& vPosition)
{
    m_CollisionAudioEntity.ReportGlassCollisionEvent(AudioEvent, vPosition, 0);
}

void CAudioEngine::ReportWaterSplash(CPhysical* pPhysical, float fForcedVolumeOffsetdB, bool bForceSplash)
{
    m_CollisionAudioEntity.ReportWaterSplash(pPhysical, fForcedVolumeOffsetdB, bForceSplash);
}

void CAudioEngine::ReportWaterSplash(CVector vPosition, float fForcedVolumeOffsetdB)
{
    m_CollisionAudioEntity.ReportWaterSplash(vPosition, fForcedVolumeOffsetdB);
}

void CAudioEngine::ReportWeaponEvent(tAudioEvent AudioEvent, eWeaponType WeaponType, CPhysical* pParentPhysical)
{
    m_pGlobalWeaponAudioEntity->AddAudioEvent(AudioEvent, WeaponType, pParentPhysical);
}

void CAudioEngine::ReportDoorMovement(CPhysical* pDoor)
{
    m_GlobalDoorAudioEntity.AddAudioEvent(AUDIO_EVENT_ENTRY_EXIT_DOOR_MOVING, pDoor);
}

void CAudioEngine::StartRadio(int8 Station, int8 BassSetting)
{
    AERadioTrackManager.StartRadio(Station, BassSetting, 0.0f, false);
}

void CAudioEngine::StartRadio(tVehicleAudioSettings* pSettings)
{
    AERadioTrackManager.StartRadio(pSettings);
}

void CAudioEngine::StopRadio(tVehicleAudioSettings* pSettings, bool bForceStop)
{
    AERadioTrackManager.StopRadio(pSettings, bForceStop);
}

void CAudioEngine::RetuneRadio(int8 Station)
{
    AERadioTrackManager.RetuneRadio(Station);
}

void CAudioEngine::SetRadioAutoRetuneOnOff(bool On)
{
    AERadioTrackManager.SetRadioAutoRetuneOnOff(On);
}

void CAudioEngine::SetBassEnhanceOnOff(bool On)
{
    AERadioTrackManager.SetBassEnhanceOnOff(On);
}

void CAudioEngine::SetRadioBassSetting(int8 Setting)
{
    AERadioTrackManager.SetBassSetting(Setting, 1.0f);
}

void CAudioEngine::InitialiseRadioStationID(int8 Station)
{
    AERadioTrackManager.InitialiseRadioStationID(Station);
}

bool CAudioEngine::IsRadioOn()
{
    return AERadioTrackManager.IsRadioOn();
}

bool CAudioEngine::HasRadioRetuneJustStarted()
{
    return AERadioTrackManager.HasRadioRetuneJustStarted();
}

bool CAudioEngine::IsRadioRetuneInProgress()
{
    return m_FrontendAudioEntity.IsRadioTuneSoundActive();
}

GxtChar* CAudioEngine::GetRadioStationName(int8 Station)
{
    return AERadioTrackManager.GetRadioStationName(Station);
}

void CAudioEngine::GetRadioStationNameKey(int8 Station, char* KeyName)
{
    AERadioTrackManager.GetRadioStationNameKey(Station, KeyName);
}

void CAudioEngine::DisplayRadioStationName()
{
    AERadioTrackManager.DisplayRadioStationName();
}

int8 CAudioEngine::GetCurrentRadioStationID()
{
    return AERadioTrackManager.GetCurrentRadioStationID();
}

bool CAudioEngine::IsVehicleRadioActive()
{
    return AERadioTrackManager.IsVehicleRadioActive();
}

bool CAudioEngine::IsAmbienceTrackActive()
{
    return AEAmbienceTrackManager.IsAmbienceTrackActive();
}

void CAudioEngine::StopAmbienceTrack(bool bWaitForFinish)
{
    AEAmbienceTrackManager.StopAmbienceTrack();

    if (bWaitForFinish)
    {
        while (IsAmbienceTrackActive())
        {
            AEAmbienceTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AESoundManager.ServiceHardware();
        }
    }
}

bool CAudioEngine::DoesAmbienceTrackOverrideRadio()
{
    return AEAmbienceTrackManager.DoesAmbienceTrackOverrideRadio();
}

bool CAudioEngine::IsAmbienceRadioActive()
{
    return AEAmbienceTrackManager.IsAmbienceRadioActive();
}

void CAudioEngine::PreloadMissionAudio(uint8 Slot, tAudioEvent ScriptSlotAudioEvent)
{
    m_ScriptAudioEntity.PreloadMissionAudio(Slot, ScriptSlotAudioEvent);
}

uint8 CAudioEngine::GetMissionAudioLoadingStatus(uint8 Slot)
{
    return m_ScriptAudioEntity.GetMissionAudioLoadingStatus(Slot);
}

void CAudioEngine::PlayLoadedMissionAudio(uint8 Slot)
{
    m_ScriptAudioEntity.PlayLoadedMissionAudio(Slot);
}

bool CAudioEngine::IsMissionAudioSampleFinished(uint8 Slot)
{
    return m_ScriptAudioEntity.IsMissionAudioSampleFinished(Slot);
}

tAudioEvent CAudioEngine::GetMissionAudioEvent(uint8 Slot)
{
    return m_ScriptAudioEntity.GetMissionAudioEvent(Slot);
}

CVector* CAudioEngine::GetMissionAudioPosition(uint8 Slot)
{
    return m_ScriptAudioEntity.GetMissionAudioPosition(Slot);
}

void CAudioEngine::ClearMissionAudio(uint8 Slot)
{
    m_ScriptAudioEntity.ClearMissionAudio(Slot);
}

void CAudioEngine::SetMissionAudioPosition(uint8 Slot, CVector& vPosition)
{
    m_ScriptAudioEntity.SetMissionAudioPosition(Slot, vPosition);
}

void CAudioEngine::AttachMissionAudioToPed(uint8 Slot, CPed* pPed)
{
    m_ScriptAudioEntity.AttachMissionAudioToPhysical(Slot, (CPhysical*)pPed);
}

void CAudioEngine::AttachMissionAudioToPhysical(uint8 Slot, CPhysical* pPhysical)
{
    m_ScriptAudioEntity.AttachMissionAudioToPhysical(Slot, pPhysical);
}

void CAudioEngine::ReportMissionAudioEvent(uint16 Event, CVector& vPosition)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, vPosition);
}

void CAudioEngine::ReportMissionAudioEvent(uint16 Event, CObject* pObject)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, (CPhysical*)pObject, 0.0f, 1.0f);
}

void CAudioEngine::ReportMissionAudioEvent(uint16 Event, CPed* pPed)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, (CPhysical*)pPed, 0.0f, 1.0f);
}

void CAudioEngine::ReportMissionAudioEvent(uint16 Event, CPhysical* pPhysical, float fVolumeOffsetdB, float fFrequencyScaling)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, pPhysical, fVolumeOffsetdB, fFrequencyScaling);
}

void CAudioEngine::PauseAllSounds()
{
    AESoundManager.WaitForChannels();
    AEAudioHardware.PauseAllSounds();
}

void CAudioEngine::ResumeAllSounds()
{
    AESoundManager.WaitForChannels();
    AEAudioHardware.ResumeAllSounds();
}

static CAEStreamingDecoder* CreateUserTrackDecoder(int32 TrackID)
{
    return AEUserRadioTrackManager.CreateDecoder(TrackID);
}

bool CAudioEngine::Initialise()
{
    FILE* hFile = NULL;
    int BytesRead = 0;

    CAEAudioUtility::StaticInitialise();

    if (FrontEndMenuManager.m_PrefsAutoMediaScan)
    {
        AEUserRadioTrackManager.startUtraxThread();
        while (AEUserRadioTrackManager.GetScanResult() == 1)
            SDL_Delay(100);
    }
    AEUserRadioTrackManager.InitializeUtrax();

    if (!AEAudioHardware.Initialise({CreateUserTrackDecoder, IsAudioForeground}))
        return false;

    m_nAudioStreamClientHandle = AEAudioHardware.AllocateChannels(1);

    if (!AERadioTrackManager.Initialise(m_nAudioStreamClientHandle))
        return false;

    if (!AEAmbienceTrackManager.Initialise(m_nAudioStreamClientHandle))
        return false;

    if (!AESoundManager.Initialise())
        return false;

    CAEAudioEntity::m_pAudioEventVolumes = new signed char[AUDIO_EVENT_VOLUMES_SIZE];

    hFile = CFileMgr::OpenFile(g_pAEModFiles->GetConfigPath("AUDIO\\CONFIG\\EVENTVOL.DAT"), "r");
    if (!hFile)
        FatalError("AUDIO\\CONFIG\\EVENTVOL.DAT is missing");

    BytesRead = CFileMgr::Read(hFile, (char*)CAEAudioEntity::m_pAudioEventVolumes, AUDIO_EVENT_VOLUMES_SIZE);
    if (BytesRead != AUDIO_EVENT_VOLUMES_SIZE)
        FatalError("AUDIO\\CONFIG\\EVENTVOL.DAT is cut short");
    CFileMgr::CloseFile(hFile);

    m_FrontendAudioEntity.Initialise();

    SetEffectsFaderScalingFactor(0.0f);

    CAEPedAudioEntity::StaticInitialise();
    CAEPedSpeechAudioEntity::StaticInitialise();
    CAEVehicleAudioEntity::StaticInitialise();
    CAEExplosionAudioEntity::StaticInitialise();
    CAEWeatherAudioEntity::StaticInitialise();
    CAEDoorAudioEntity::StaticInitialise();
    CAEFireAudioEntity::StaticInitialise();
    CAEPoliceScannerAudioEntity::StaticInitialise();
    m_ScriptAudioEntity.Initialise();
    m_CollisionAudioEntity.Initialise();

    return true;
}
