#include "AEAmbienceTrackManager.h"

#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Frontend.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Game.h"
#include "../../World/Weather/Weather.h"
#include "../../World/ZoneCull.h"
#include "../AEAudioEnvironment.h"
#include "../AudioEngine.h"
#include "../AudioZones.h"
#include "../GameAudioEvents.h"
#include "../Hardware/AEAudioHardware.h"
#include "../Hardware/AEAudioUtility.h"
#include "../Hardware/AEStreamingChannel.h"
#include "AERadioTrackManager.h"
#include "AudioTracks.h"
#include "RadioStations.h"

#include <tracy/Tracy.hpp>

enum eAmbienceStreams
{
    AMBIENCE_STREAM,
};

CAEAmbienceTrackManager AEAmbienceTrackManager;

bool CAEAmbienceTrackManager::Initialise(int HardwareClientHandle)
{
    m_nHardwareClientHandle = HardwareClientHandle;
    m_nAmbienceStatus = AMBIENCE_STOPPED;
    m_fAmbienceVolume = AE_VOLUME_SILENT;
    m_fAmbienceFrequencyScalingFactor = 1.0f;
    m_RequestedSettings.TrackFlags = 3; // looped (STREAM_FLAG_LOOP), and bit 1 as the radio's
    m_RequestedSettings.TrackID = -1;
    m_RequestedSettings.PlayingTrackID = -1;
    return true;
}

void CAEAmbienceTrackManager::Service(int TrackPlayTime)
{
    ZoneScopedN("CAEAmbienceTrackManager::Service");

    int PlayTime;

    if (TIMER_NOT_PAUSED && !FrontEndMenuManager.m_MainMenu)
        UpdateAmbienceTrackAndVolume();

    switch (m_nAmbienceStatus)
    {
        case AMBIENCE_STARTING:
            if (m_bStartAmbienceAtBeginning)
                PlayTime = 0;
            else if (m_nPreviousAmbiencePlayTimeMs >= 0)
            {
                PlayTime = m_nPreviousAmbiencePlayTimeMs;
                if (m_nPreviousAmbienceStopTimeMs > 0)
                    PlayTime += CTimer::GetTimeInMilliseconds() - m_nPreviousAmbienceStopTimeMs;
                PlayTime = MAX(PlayTime, m_nPreviousAmbiencePlayTimeMs + 7000);
            }
            else
            {
                PlayTime = CAEAudioUtility::GetRandomNumberInRange(0, 600000);
            }
            AEAudioHardware.PlayTrack(m_RequestedSettings.TrackID, -1, PlayTime, m_RequestedSettings.TrackFlags, false, false);
            m_nAmbienceStatus = AMBIENCE_WAITING_TO_PLAY;
            break;
        case AMBIENCE_WAITING_TO_PLAY:
            if (TrackPlayTime == STREAM_STATUS_READY)
                m_nAmbienceStatus = AMBIENCE_READY_TO_PLAY;
            break;
        case AMBIENCE_READY_TO_PLAY:
            StartTrackPlayback();
            m_nAmbienceStatus = AMBIENCE_PLAYING;
            break;
        case AMBIENCE_PLAYING:
            CheckForPause();
            AEAudioHardware.SetChannelVolume(m_nHardwareClientHandle, AMBIENCE_STREAM, m_fAmbienceVolume, false);
            break;
        case AMBIENCE_STOPPING:
            if (m_RequestedSettings.TrackID == m_nSpecialMissionAmbienceTrackID)
            {
                m_nPreviousAmbiencePlayTimeMs = -1;
                m_nPreviousAmbienceStopTimeMs = 0;
            }
            else
            {
                m_nPreviousAmbiencePlayTimeMs = TrackPlayTime;
                m_nPreviousAmbienceStopTimeMs = CTimer::GetTimeInMilliseconds();
            }
            m_fAmbienceVolume = AE_VOLUME_SILENT;
            AEAudioHardware.StopTrack();
            m_nAmbienceStatus = AMBIENCE_WAITING_TO_STOP;
            break;
        case AMBIENCE_STOPPING_SILENCED:
            AEAudioHardware.StopSound(m_nHardwareClientHandle, AMBIENCE_STREAM);
            m_nAmbienceStatus = AMBIENCE_STOPPING_CHANNELS_STOPPED;
            break;
        case AMBIENCE_STOPPING_CHANNELS_STOPPED:
            AEAudioHardware.StopTrack();
            m_nAmbienceStatus = AMBIENCE_WAITING_TO_STOP;
            break;
        case AMBIENCE_WAITING_TO_STOP:
            // a missing track never reports stopped
            if (TrackPlayTime == STREAM_STATUS_STOPPED || TrackPlayTime == STREAM_STATUS_NO_TRACK)
                m_nAmbienceStatus = AMBIENCE_STOPPED;
            else if (TrackPlayTime == STREAM_STATUS_PAUSED || TrackPlayTime == STREAM_STATUS_READY)
                AEAudioHardware.StopTrack();
            break;
    }
}

void CAEAmbienceTrackManager::Reset()
{
    m_nSpecialMissionAmbienceTrackID = -1;
    m_bOverrideRadio = false;
    m_bLastAmbienceOverrodeRadio = false;
    m_nPreviousAmbiencePlayTimeMs = -1;
    m_nPreviousAmbienceStopTimeMs = 0;
    m_bStartAmbienceAtBeginning = false;
    m_nAmbienceRadioStation = -1;
}

void CAEAmbienceTrackManager::StopAmbienceTrack()
{
    if (m_nAmbienceStatus == AMBIENCE_STARTING || m_nAmbienceStatus == AMBIENCE_WAITING_TO_PLAY || m_nAmbienceStatus == AMBIENCE_READY_TO_PLAY ||
        m_nAmbienceStatus == AMBIENCE_PLAYING)
        m_nAmbienceStatus = AMBIENCE_STOPPING;

    m_bOverrideRadio = false;
    m_bLastAmbienceOverrodeRadio = false;
    m_bStartAmbienceAtBeginning = false;
}

bool CAEAmbienceTrackManager::IsAmbienceTrackActive()
{
    if (m_nAmbienceStatus == AMBIENCE_STOPPED)
        return false;
    return true;
}

bool CAEAmbienceTrackManager::IsAmbienceRadioActive()
{
    if (m_nAmbienceRadioStation < 0)
        return false;
    return true;
}

void CAEAmbienceTrackManager::PlaySpecialMissionAmbienceTrack(int TrackID)
{
    m_nSpecialMissionAmbienceTrackID = TrackID;
}

void CAEAmbienceTrackManager::StopSpecialMissionAmbienceTrack()
{
    StopAmbienceTrack();

    m_nSpecialMissionAmbienceTrackID = -1;
    m_bOverrideRadio = false;
    m_bLastAmbienceOverrodeRadio = false;
    m_nPreviousAmbiencePlayTimeMs = -1;
    m_nPreviousAmbienceStopTimeMs = 0;
    m_bStartAmbienceAtBeginning = false;
    m_nAmbienceRadioStation = -1;
}

void CAEAmbienceTrackManager::UpdateAmbienceTrackAndVolume()
{
    bool bFadeOut = false;
    int8 AmbienceRadioStationLastFrame;
    int16 AudioZoneSound = -1;
    int NewAmbienceTrackID = -1;
    float fMaxAudioZoneVolume = -6.0f;
    CVector vAudioZoneCentre, vRelativePosition;

    m_bOverrideRadio = false;
    m_bStartAmbienceAtBeginning = false;
    AmbienceRadioStationLastFrame = m_nAmbienceRadioStation;
    m_nAmbienceRadioStation = -1;

    if (m_nSpecialMissionAmbienceTrackID >= 0)
    {
        NewAmbienceTrackID = m_nSpecialMissionAmbienceTrackID;
        m_bStartAmbienceAtBeginning = true;
        m_bOverrideRadio = true;
    }
    else if (CWeather::Sandstorm > 0.0f)
    {
        if (CGame::currArea == AREA_MAIN_MAP && !CCullZones::PlayerNoRain() && !CCullZones::CamNoRain())
        {
            NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_SANDSTORM;
            fMaxAudioZoneVolume = fMaxAudioZoneVolume + (20.0f * CMaths::Log10(CWeather::Sandstorm));
        }
        bFadeOut = true;
    }

    if (NewAmbienceTrackID == -1)
    {
        if (CAudioZones::m_NumActiveSpheres > 0)
        {
            AudioZoneSound = CAudioZones::m_aSpheres[CAudioZones::m_aActiveSpheres[0]].m_Sound;
            vAudioZoneCentre = CAudioZones::m_aSpheres[CAudioZones::m_aActiveSpheres[0]].m_Coors;
        }
        else if (CAudioZones::m_NumActiveBoxes > 0)
        {
            AudioZoneSound = CAudioZones::m_aBoxes[CAudioZones::m_aActiveBoxes[0]].m_Sound;
        }

        if (AudioZoneSound >= 0)
        {
            switch (AudioZoneSound)
            {
                case AZ_ABATTOIR:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_ABATTOIR;
                    break;
                case AZ_JETINT:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_JETINT;
                    break;
                case AZ_STADIUM:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_STADIUM;
                    m_bOverrideRadio = true;
                    break;
                case AZ_BAR:
                case AZ_CLUB:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_CLUB;
                    break;
                case AZ_AREA69:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_AREA69;
                    break;
                case AZ_BEACHPARTY:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_BEACHPARTY;
                    CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativePosition, &vAudioZoneCentre);
                    fMaxAudioZoneVolume = -6.0f + CAEAudioEnvironment::GetDistanceAttenuation(vRelativePosition.Magnitude() / 5.0f);
                    break;
                case AZ_LOUD:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_LOUD;
                    CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativePosition, &vAudioZoneCentre);
                    fMaxAudioZoneVolume = -6.0f + CAEAudioEnvironment::GetDistanceAttenuation(vRelativePosition.Magnitude() / 5.0f);
                    m_bOverrideRadio = true;
                    break;
                case AZ_REFINERY:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_REFINERY;
                    break;
                case AZ_SHIPDECK:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_SHIPDECK;
                    break;
                case AZ_RADIOROOM:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_RADIOROOM;
                    break;
                case AZ_AWARDCEREMONY:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_AWARDCEREMONY;
                    CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativePosition, &vAudioZoneCentre);
                    fMaxAudioZoneVolume = -6.0f + CAEAudioEnvironment::GetDistanceAttenuation(vRelativePosition.Magnitude() / 5.0f);
                    break;
                case AZ_BISTRO:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_BISTRO;
                    if (TheCamera.GetPosition().z > 1372.0f)
                        fMaxAudioZoneVolume = -6.0f;
                    else
                        fMaxAudioZoneVolume = -6.0f - ((1372.0f - TheCamera.GetPosition().z) * 9.0f);
                    break;
                case AZ_COUNTRYBAR:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_BISTRO2;
                    m_bStartAmbienceAtBeginning = true;
                    break;
                case AZ_CASINO:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_CASINO;
                    break;
                case AZ_DAMGENERATORSINTERIOR:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_DAMGENERATORSINTERIOR;
                    break;
                case AZ_FASTFOOD:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_FASTFOOD;
                    break;
                case AZ_HOUSE:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_HOUSE;
                    break;
                case AZ_CARGOJETINT:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_JETINT_CARGO;
                    break;
                case AZ_OFFICE:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_OFFICE;
                    break;
                case AZ_OFFTRACKBETTING:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_OFFTRACKBETTING;
                    break;
                case AZ_WAREHOUSE:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_WAREHOUSE;
                    break;
                case AZ_PLEASUREDOMES:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_PLEASUREDOMES;
                    break;
                case AZ_STRIP_CLUB:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_STRIP_CLUB;
                    break;
                case AZ_STRIP_CLUB2:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_STRIP_CLUB2;
                    break;
                case AZ_SEVEN11:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_7_11;
                    break;
                case AZ_AMMUNATION:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_AMMUNATION;
                    break;
                case AZ_ELECTRICAL_STORE:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_ELECTRICAL_STORE;
                    break;
                case AZ_POICESTATION:
                    NewAmbienceTrackID = AUDIO_TRACK_AMBIENCE_POLICE_STATION;
                    break;
                case AZ_RADIO_CLASSIC_HIP_HOP:
                    m_nAmbienceRadioStation = RS_CLASSIC_HIP_HOP;
                    break;
                case AZ_RADIO_COUNTRY:
                    m_nAmbienceRadioStation = RS_COUNTRY;
                    break;
                case AZ_RADIO_CLASSIC_ROCK:
                    m_nAmbienceRadioStation = RS_CLASSIC_ROCK;
                    break;
                case AZ_RADIO_DISCO_FUNK_SOUL:
                    m_nAmbienceRadioStation = RS_DISCO_FUNK_SOUL;
                    break;
                case AZ_RADIO_HOUSE_CLASSICS:
                    m_nAmbienceRadioStation = RS_HOUSE_CLASSICS;
                    break;
                case AZ_RADIO_MODERN_HIP_HOP:
                    m_nAmbienceRadioStation = RS_MODERN_HIP_HOP;
                    break;
                case AZ_RADIO_MODERN_ROCK:
                    m_nAmbienceRadioStation = RS_MODERN_ROCK;
                    break;
                case AZ_RADIO_NEW_JACK_SWING:
                    m_nAmbienceRadioStation = RS_NEW_JACK_SWING;
                    break;
                case AZ_RADIO_REGGAE:
                    m_nAmbienceRadioStation = RS_REGGAE;
                    break;
                case AZ_RADIO_RARE_GROOVE:
                    m_nAmbienceRadioStation = RS_RARE_GROOVE;
                    break;
                case AZ_RADIO_TALK:
                    m_nAmbienceRadioStation = RS_TALK;
                    break;
                case AZ_RADIO:
                    m_nAmbienceRadioStation = RS_CLASSIC_HIP_HOP; // sa-mp: no favourite station stat, its empty list gave this
                    break;
            }
        }
    }

    if (m_nAmbienceRadioStation >= 0)
    {
        if (AudioEngine.IsRadioOn() == false)
            AudioEngine.StartRadio(m_nAmbienceRadioStation, BASS_CUT);
        else if (AudioEngine.GetCurrentRadioStationID() != m_nAmbienceRadioStation)
            AudioEngine.StopRadio(NULL, false);
        return;
    }
    else if (AmbienceRadioStationLastFrame >= 0)
    {
        if (AudioEngine.IsRadioOn())
            AudioEngine.StopRadio(NULL, false);
        return;
    }

    if (AudioEngine.IsRadioOn())
    {
        if (m_bOverrideRadio)
        {
            AudioEngine.StopRadio(NULL, false);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
        }
        m_bLastAmbienceOverrodeRadio = m_bOverrideRadio;
        return;
    }

    if (NewAmbienceTrackID >= 0)
    {
        if (NewAmbienceTrackID == m_nSpecialMissionAmbienceTrackID)
        {
            if (!IsAmbienceTrackActive())
            {
                m_RequestedSettings.TrackID = NewAmbienceTrackID;
                m_nAmbienceStatus = AMBIENCE_STARTING;
                m_fAmbienceVolume = -2.0f;
                m_fAmbienceFrequencyScalingFactor = 1.0f;
            }
            else if (m_RequestedSettings.TrackID != NewAmbienceTrackID)
                StopAmbienceTrack();
        }
        else if (!IsAmbienceTrackActive())
        {
            m_RequestedSettings.TrackID = NewAmbienceTrackID;
            m_nAmbienceStatus = AMBIENCE_STARTING;
            m_fAmbienceVolume = -34.0f;
            m_fAmbienceFrequencyScalingFactor = 1.0f;
        }
        else if (m_RequestedSettings.TrackID != NewAmbienceTrackID)
        {
            if (m_fAmbienceVolume > -40.0f)
                m_fAmbienceVolume -= 0.4f;
            else
                StopAmbienceTrack();
        }
        else
        {
            m_fAmbienceVolume = MIN(m_fAmbienceVolume + 1.0f, fMaxAudioZoneVolume);
        }
    }
    else
    {
        float fWaterAmbienceVolume = 0.0f;
        float fWaterAmbienceFrequencyScalingFactor = 0.0f;

        if (CWeather::UnderWaterness >= 0.5f)
        {
            fWaterAmbienceVolume = 14.0f;
            fWaterAmbienceFrequencyScalingFactor = 0.0625f;
        }
        else
        {
            fWaterAmbienceVolume =
                -12.0f + CAEAudioEnvironment::GetDistanceAttenuation(
                             CMaths::Sqrt(CMaths::Sqr(TheCamera.DistanceToWater) + CMaths::Sqr(TheCamera.GetPosition().z - TheCamera.HeightOfNearestWater)) / 1.75f);
            fWaterAmbienceFrequencyScalingFactor = 1.0f;
        }

        if (fWaterAmbienceVolume > -34.0f)
        {
            if (!IsAmbienceTrackActive())
            {
                m_RequestedSettings.TrackID = AUDIO_TRACK_AMBIENCE_WATER;
                m_nAmbienceStatus = AMBIENCE_STARTING;
                m_fAmbienceVolume = -34.0f;
                if (CWeather::UnderWaterness >= 0.5f)
                    m_fAmbienceFrequencyScalingFactor = 0.0625f;
                else
                    m_fAmbienceFrequencyScalingFactor = 1.0f;
            }
            else if (m_RequestedSettings.TrackID != AUDIO_TRACK_AMBIENCE_WATER)
            {
                if (m_fAmbienceVolume > -40.0f)
                    m_fAmbienceVolume -= 0.4f;
                else
                    StopAmbienceTrack();
            }
            else if (fWaterAmbienceVolume > m_fAmbienceVolume)
            {
                m_fAmbienceVolume = MIN(m_fAmbienceVolume + 1.0f, fWaterAmbienceVolume);
            }
            else if (fWaterAmbienceVolume < m_fAmbienceVolume)
            {
                m_fAmbienceVolume = MAX(m_fAmbienceVolume - 1.0f, fWaterAmbienceVolume);
            }

            if (fWaterAmbienceFrequencyScalingFactor > m_fAmbienceFrequencyScalingFactor)
            {
                m_fAmbienceFrequencyScalingFactor = MIN(m_fAmbienceFrequencyScalingFactor + 0.25f, fWaterAmbienceFrequencyScalingFactor);
            }
            else if (fWaterAmbienceFrequencyScalingFactor < m_fAmbienceFrequencyScalingFactor)
            {
                m_fAmbienceFrequencyScalingFactor = MAX(m_fAmbienceFrequencyScalingFactor - 0.25f, fWaterAmbienceFrequencyScalingFactor);
            }
        }
        else if (IsAmbienceTrackActive())
        {
            if (m_RequestedSettings.TrackID == AUDIO_TRACK_AMBIENCE_WATER)
            {
                if (fWaterAmbienceVolume < -40.0f)
                    StopAmbienceTrack();
                m_fAmbienceVolume = AE_VOLUME_SILENT;
            }
            else
            {
                if (bFadeOut && m_fAmbienceVolume > -40.0f)
                    m_fAmbienceVolume -= 0.4f;
                else
                {
                    StopAmbienceTrack();
                    if (m_bLastAmbienceOverrodeRadio)
                        AudioEngine.StartRadio(AudioEngine.GetCurrentRadioStationID(), BASS_NORMAL);
                    else if (AudioEngine.IsVehicleRadioActive())
                        AudioEngine.StartRadio(AudioEngine.GetCurrentRadioStationID(), BASS_NORMAL);
                }
            }
            m_fAmbienceFrequencyScalingFactor = 1.0f;
        }
    }
}

void CAEAmbienceTrackManager::StartTrackPlayback()
{
    AEAudioHardware.DisableBassEq();
    AEAudioHardware.SetChannelVolume(m_nHardwareClientHandle, AMBIENCE_STREAM, m_fAmbienceVolume, false);
    AEAudioHardware.SetChannelFlags(m_nHardwareClientHandle, AMBIENCE_STREAM, 0x21);
    AEAudioHardware.StartTrackPlayback();
}

void CAEAmbienceTrackManager::CheckForPause()
{
    float fFrequencyScalingFactor;

    if (TIMER_PAUSED || FrontEndMenuManager.m_MainMenu)
        fFrequencyScalingFactor = 0.0f;
    else
        fFrequencyScalingFactor = m_fAmbienceFrequencyScalingFactor;

    AEAudioHardware.SetChannelFrequencyScalingFactor(m_nHardwareClientHandle, AMBIENCE_STREAM, fFrequencyScalingFactor);
    AEAudioHardware.SetChannelFrequencyScalingFactor(m_nHardwareClientHandle, AMBIENCE_STREAM, fFrequencyScalingFactor);
}
