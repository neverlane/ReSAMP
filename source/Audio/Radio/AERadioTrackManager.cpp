#include "AERadioTrackManager.h"

#include "../../App/Skeleton.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Frontend.h"
#include "../../FrontEnd/HudColour.h"
#include "../../FrontEnd/Text.h"
#include "../../Peds/Input/Pad.h"
#include "../../Peds/Player.h"
#include "../../Renderer/Font.h"
#include "../../Renderer/ScreenScale.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Game.h"
#include "../../World/Weather/Clock.h"
#include "../../World/Weather/Weather.h"
#include "../AEAudioEnvironment.h"
#include "../AudioEngine.h"
#include "../Entities/AEPedSpeechAudioEntity.h"
#include "../GameAudioEvents.h"
#include "../Hardware/AEAudioHardware.h"
#include "../Hardware/AEAudioUtility.h"
#include "../Hardware/AEStreamingChannel.h"
#include "AudioTracks.h"
#include "RadioLookup.h"
#include "RadioStations.h"

#include <stdio.h>
#include <string.h>

// the radio channel's streams (the hardware client's channel)
enum eRadioStreams
{
    RADIO_STREAM_FULL,
};

enum eTalkRadioShows
{
    TALK_SHOW_AREA53_1,
    TALK_SHOW_AREA53_2,
    TALK_SHOW_AREA53_3,
    TALK_SHOW_ENTERTAIN_1,
    TALK_SHOW_ENTERTAIN_2,
    TALK_SHOW_ENTERTAIN_3,
    TALK_SHOW_ENTERTAIN_LAZ_PROMO,
    TALK_SHOW_I_SAY_U_SAY1,
    TALK_SHOW_I_SAY_U_SAY2,
    TALK_SHOW_LONELY_HEARTS1,
    TALK_SHOW_LONELY_HEARTS2,
    TALK_SHOW_LONELY_HEARTS3,
    TALK_SHOW_MAURICE_PROMO1,
    TALK_SHOW_MAURICE_PROMO2,
    TALK_SHOW_MAURICE_SHOW1,
    TALK_SHOW_MAURICE_SHOW2,
    TALK_SHOW_NEWS_1,
    TALK_SHOW_NEWS_2,
    TALK_SHOW_NEWS_3,
    TALK_SHOW_NEWS_4,
    TALK_SHOW_NEWS_5,
    TALK_SHOW_NEWS_6,
    TALK_SHOW_NEWS_7,
    TALK_SHOW_NEWS_8,
    TALK_SHOW_NEWS_9,
    TALK_SHOW_NEWS_10,
    TALK_SHOW_NEWS_11,
    TALK_SHOW_TIGHT_END1,
    TALK_SHOW_TIGHT_END2,
    TALK_SHOW_TRAVELLER1,
    TALK_SHOW_TRAVELLER2,
    NUM_TALK_SHOWS,
};

#include "AEUserRadioTrackManager.h"

#include <tracy/Tracy.hpp>

int32 gnTalkRadioShowLengthsMs[NUM_TALK_SHOWS] = {
    156000, 167000, 178000, 356000, 282000, 400000, 21000,  334000, 272000, 219000, 178000, 318000, 58000,  80000,  241000, 351000,
    128000, 117000, 100000, 112000, 141000, 129000, 129000, 120000, 46000,  58000,  165000, 355000, 243000, 325000, 351000,
};

int32 gnRadioStationRestrictedAdverts[13][23] = {
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {70, 71, 72, 77, 94, 95, 103, 106, 107, 120, 121, 122, 125, 127, 128, 129, -1, -1, -1, -1, -1, -1, -1},
    {68, 69, 76, 99, 100, 121, 123, 127, 129, 130, 133, 134, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {76, 78, 92, 112, 118, 119, 122, 123, 126, 128, 130, 132, 133, 134, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {70, 72, 77, 81, 95, 122, 123, 126, 128, 130, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {67, 70, 72, 73, 74, 77, 78, 79, 81, 82, 83, 84, 86, 94, 113, 114, 121, 122, 123, 124, 126, 129, 130},
    {71, 72, 77, 81, 82, 92, 95, 103, 106, 107, 115, 116, 120, 121, 122, 125, 127, 128, 130, -1, -1, -1, -1},
    {70, 71, 73, 74, 75, 77, 78, 79, 86, 94, 113, 114, 121, 122, 127, 128, 129, 133, 134, -1, -1, -1, -1},
    {68, 69, 81, 85, 99, 118, 119, 122, 123, 126, 128, 129, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {70, 72, 75, 76, 78, 92, 95, 103, 115, 116, 121, 123, 126, 129, 130, -1, -1, -1, -1, -1, -1, -1, -1},
    {68, 69, 72, 77, 95, 99, 121, 123, 127, 129, 130, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {66, 68, 69, 74, 78, 99, 110, 133, 134, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
};

CAERadioTrackManager AERadioTrackManager;

int8 CAERadioTrackManager::m_nMusicTrackIndexHistory[14][RADIO_MUSIC_TRACK_HISTORY_SIZE];
int32 CAERadioTrackManager::m_nIdentIndexHistory[14][RADIO_IDENT_HISTORY_SIZE];
int32 CAERadioTrackManager::m_nAdvertIndexHistory[14][RADIO_ADVERT_HISTORY_SIZE];
int32 CAERadioTrackManager::m_nDJBanterIndexHistory[14][RADIO_DJ_BANTER_HISTORY_SIZE];

bool CAERadioTrackManager::Initialise(int HardwareClientHandle)
{
    int i, i2;

    m_nHardwareClientHandle = HardwareClientHandle;
    m_nRadioStatus = RADIO_STOPPED;
    m_bStationChangePending = false;
    m_bDisplayNewStationName = false;

    for (i = 0; i < NUM_RADIO_STATIONS; i++)
    {
        for (i2 = 0; i2 < 20; i2++)
            m_nMusicTrackIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < 8; i2++)
            m_nIdentIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < 40; i2++)
            m_nAdvertIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < 15; i2++)
            m_nDJBanterIndexHistory[i][i2] = -1;

        m_StationTrackingList[i].GameTimeWhenStoppedMs = -1;
        m_StationTrackingList[i].GameClockDaysWhenStopped = -1;
        m_StationTrackingList[i].GameClockHoursWhenStopped = -1;
        m_StationTrackingList[i].OldPlayTimeMs = -1;
        for (i2 = 0; i2 < 3; i2++)
        {
            m_StationTrackingList[i].TrackingPeriodsMs[i2] = 0;
            m_StationTrackingList[i].OldTrackIDs[i2] = -1;
            m_StationTrackingList[i].OldTrackTypes[i2] = RADIO_TRACK_TYPE_NONE;
        }

        m_nTracksSinceLastAdvertOrDJList[i] = 0;
    }

    m_RequestedSettings.StationID = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    m_RequestedSettings.BassSetting = BASS_NORMAL;
    m_RequestedSettings.TrackFlags = 2; // not looped (STREAM_FLAG_LOOP)
    for (i2 = 0; i2 < 5; i2++)
    {
        m_RequestedSettings.MusicTrackIndices[i2] = -1;
        m_RequestedSettings.TrackIDs[i2] = -1;
        m_RequestedSettings.TrackTypes[i2] = RADIO_TRACK_TYPE_NONE;
    }
    m_RequestedSettings.PlayingTrackID = -1;
    m_RequestedSettings.PreviousTrackID = -1;
    m_RequestedSettings.PlayingTrackType = RADIO_TRACK_TYPE_NONE;
    m_RequestedSettings.PlayingTrackMusicTrackIndex = -1;
    m_RequestedSettings.PreviousTrackType = RADIO_TRACK_TYPE_NONE;
    m_RequestedSettings.PreviousMusicTrackIndex = -1;
    m_RequestedSettings.PlayTime = 0;
    m_RequestedSettings.TrackLengthMs = 0;

    m_ActiveSettings = m_RequestedSettings;

    m_nRetunesPending = 0;
    m_nPreviousRetunesPending = 0;
    m_nLastRetuneTimeMs = 0;
    m_nStationNameDisplayEndTimeMs = 0;
    m_nLastVehicleExitTimeMs = 0;
    m_nLastVehicleExitGameClockDays = -1;
    m_nLastVehicleExitGameClockHours = -1;
    m_nLastVehicleStationID = -1;
    m_nLastPlayStartTimeMs = 0;
    m_nRetuneTimeMs = 0;
    m_nRetuneStationID = -1;
    m_bPlayRadioDuringPause = false;
    m_nScriptRetuneStationID = -1;
    m_bUseRadioAutoRetune = true;
    m_bUseBassEnhance = true;
    m_bRetuneStartedThisFrame = false;
    m_fDialogueRadioDuckingVolume = 0.0f;
    m_fDialogueRadioDuckingReleaseStep = 0.0f;

    m_lastRadioMode = userTracksStuff.GetPlayMode();

    return true;
}

void CAERadioTrackManager::Service(int TrackPlayTime)
{
    ZoneScopedN("CAERadioTrackManager::Service");

    int8 TrackIndex;
    static int OldPlayTime = -1; // written and never read

    OldPlayTime = m_ActiveSettings.PlayTime;
    m_ActiveSettings.PlayTime = TrackPlayTime;
    m_ActiveSettings.TrackLengthMs = AEAudioHardware.GetTrackLengthMs();
    m_ActiveSettings.PlayingTrackID = AEAudioHardware.GetPlayingTrackID();

    if (TIMER_PAUSED)
        CheckForStationRetuneDuringPause();
    else
    {
        CheckForStationRetune();
    }

    if (m_bStationChangePending && m_nRadioStatus == RADIO_STOPPED)
    {
        if (m_RequestedSettings.StationID == RS_OFF)
        {
            m_ActiveSettings = m_RequestedSettings;
            if (IsVehicleRadioActive())
                m_bDisplayNewStationName = true;
            m_bStationChangePending = false;
        }
        else if (!AudioEngine.IsAmbienceTrackActive())
        {
            m_ActiveSettings = m_RequestedSettings;
            m_nRadioStatus = RADIO_STARTING;
            if (IsVehicleRadioActive())
                m_bDisplayNewStationName = true;
            m_bStationChangePending = false;
        }
    }

    switch (m_nRadioStatus)
    {
        case RADIO_STARTING:
            if (m_ActiveSettings.PlayTime < 0)
                m_ActiveSettings.PlayTime = 0;
            if (m_bUseBassEnhance)
                AEAudioHardware.SetBassSetting(m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor);
            else
                AEAudioHardware.SetBassSetting(BASS_EQ_NORMAL, m_ActiveSettings.BassFactor);
            AEAudioHardware.PlayTrack(m_ActiveSettings.TrackIDs[0], m_ActiveSettings.TrackIDs[1], m_ActiveSettings.PlayTime, m_ActiveSettings.TrackFlags,
                                      m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_USER, m_ActiveSettings.TrackTypes[1] == RADIO_TRACK_TYPE_USER);
            m_nRadioStatus = RADIO_WAITING_TO_PLAY;
            break;
        case RADIO_WAITING_TO_PLAY:
            // Service's TrackPlayTime is the hardware's play time, or a stream status when the track isn't playing
            if (m_ActiveSettings.PlayTime == STREAM_STATUS_READY)
            {
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
                StartTrackPlayback();
                m_nLastPlayStartTimeMs = CTimer::GetTimeInMilliseconds();
                m_nRadioStatus = RADIO_PLAYING;
            }
            else if (m_ActiveSettings.PlayTime == STREAM_STATUS_NO_TRACK && m_ActiveSettings.StationID == RS_MP3)
            {
                // a user track that couldn't be opened gives way to an advert and the next user track. another
                // station whose tracks can't be opened stays silent rather than playing user tracks
                if (m_ActiveSettings.PlayingTrackID == m_ActiveSettings.TrackIDs[1] ||
                    (m_ActiveSettings.PlayingTrackID == m_ActiveSettings.TrackIDs[0] && m_ActiveSettings.TrackIDs[1] == -1))
                {
                    TrackIndex = 0;
                    QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_ActiveSettings);
                    QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
                    m_nRadioStatus = RADIO_STARTING;
                }
            }
            break;
        case RADIO_PLAYING:
            // only the MP3 player's user tracks get here when one ends
            if (m_ActiveSettings.StationID == RS_MP3 && m_ActiveSettings.PlayTime == STREAM_STATUS_STOPPED)
            {
                if (AEAudioHardware.GetActiveTrackID() == m_ActiveSettings.TrackIDs[0] && m_ActiveSettings.TrackIDs[1] != -1)
                {
                    m_ActiveSettings.TrackIDs[0] = m_ActiveSettings.TrackIDs[1];
                    m_ActiveSettings.TrackTypes[0] = m_ActiveSettings.TrackTypes[1];
                    m_ActiveSettings.MusicTrackIndices[0] = m_ActiveSettings.MusicTrackIndices[1];
                    TrackIndex = 1;
                    QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
                }
                else
                {
                    TrackIndex = 0;
                    QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
                    QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
                }
                m_nRadioStatus = RADIO_STARTING;
            }

            if (m_ActiveSettings.TrackIDs[0] == m_ActiveSettings.PlayingTrackID)
            {
                if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_INTRO || m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_MUSIC ||
                    m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_OUTRO || m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_USER)
                    AddMusicTrackIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.MusicTrackIndices[0]);
                else if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_IDENT)
                    AddIdentIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.TrackIDs[0]);
                else if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_ADVERT)
                    AddAdvertIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.TrackIDs[0]);
                else if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_DJ)
                    AddDJBanterIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.TrackIDs[0]);
                m_ActiveSettings.PlayingTrackType = m_ActiveSettings.TrackTypes[0];
                m_ActiveSettings.PlayingTrackMusicTrackIndex = m_ActiveSettings.MusicTrackIndices[0];
            }
            else if (m_ActiveSettings.PreviousTrackID == m_ActiveSettings.PlayingTrackID)
            {
                if (m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_INTRO || m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_MUSIC ||
                    m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_OUTRO || m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_USER)
                    AddMusicTrackIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.PreviousMusicTrackIndex);
                else if (m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_IDENT)
                    AddIdentIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.PreviousTrackID);
                else if (m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_ADVERT)
                    AddAdvertIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.PreviousTrackID);
                else if (m_ActiveSettings.PreviousTrackType == RADIO_TRACK_TYPE_DJ)
                    AddDJBanterIndexToHistory(m_ActiveSettings.StationID, m_ActiveSettings.PreviousTrackID);
                m_ActiveSettings.PlayingTrackType = m_ActiveSettings.PreviousTrackType;
                m_ActiveSettings.PlayingTrackMusicTrackIndex = m_ActiveSettings.PreviousMusicTrackIndex;
            }

            // the user track skip button stops the MP3 player and starts it again on its next track
            if (m_ActiveSettings.StationID == RS_MP3 && (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_USER || userTracksStuff.GetPlayMode() == AE_PLAY_MODE_RADIO) &&
                CPad::GetPad(0)->UserTrackSkipButtonJustPressed())
            {
                // the station change waits for the stop in the next frames instead of spinning here until the stream
                // thread has stopped
                StopRadio(NULL, true);
                StartRadio(m_ActiveSettings.StationID, m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor, true);
                break;
            }

            CheckForPause();
            UpdateRadioVolumes();
            CheckForTrackConcatenation();
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
            break;
        case RADIO_STOPPING:
            AEAudioHardware.StopTrack();
            m_nRadioStatus = RADIO_WAITING_TO_STOP;
            break;
        case RADIO_STOPPING_SILENCED:
            m_nRadioStatus = RADIO_STOPPING_CHANNELS_STOPPED;
            break;
        case RADIO_STOPPING_CHANNELS_STOPPED:
            AEAudioHardware.StopTrack();
            m_nRadioStatus = RADIO_WAITING_TO_STOP;
            break;
        case RADIO_WAITING_TO_STOP:
            if (m_ActiveSettings.PlayTime == STREAM_STATUS_STOPPED || m_ActiveSettings.PlayTime == STREAM_STATUS_NO_TRACK)
                m_nRadioStatus = RADIO_STOPPED;
            else if (m_ActiveSettings.PlayTime == STREAM_STATUS_PAUSED || m_ActiveSettings.PlayTime == STREAM_STATUS_READY)
                AEAudioHardware.StopTrack();
            break;
    }
}

void CAERadioTrackManager::Reset()
{
    int i, i2;

    m_bStationChangePending = false;
    m_bDisplayNewStationName = false;

    for (i = 0; i < NUM_RADIO_STATIONS; i++)
    {
        for (i2 = 0; i2 < RADIO_MUSIC_TRACK_HISTORY_SIZE; i2++)
            m_nMusicTrackIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < RADIO_IDENT_HISTORY_SIZE; i2++)
            m_nIdentIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < RADIO_ADVERT_HISTORY_SIZE; i2++)
            m_nAdvertIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < RADIO_DJ_BANTER_HISTORY_SIZE; i2++)
            m_nDJBanterIndexHistory[i][i2] = -1;

        m_StationTrackingList[i].GameTimeWhenStoppedMs = -1;
        m_StationTrackingList[i].GameClockDaysWhenStopped = -1;
        m_StationTrackingList[i].GameClockHoursWhenStopped = -1;
        m_StationTrackingList[i].OldPlayTimeMs = -1;
        for (i2 = 0; i2 < 3; i2++)
        {
            m_StationTrackingList[i].TrackingPeriodsMs[i2] = 0;
            m_StationTrackingList[i].OldTrackIDs[i2] = -1;
            m_StationTrackingList[i].OldTrackTypes[i2] = RADIO_TRACK_TYPE_NONE;
        }

        m_nTracksSinceLastAdvertOrDJList[i] = 0;
    }

    // a random station to start on: any but the police band (the range takes in the MP3 player and RS_OFF too)
    m_RequestedSettings.StationID = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    m_RequestedSettings.BassSetting = BASS_NORMAL;
    m_RequestedSettings.TrackFlags = 2;
    for (i = 0; i < 5; i++)
    {
        m_RequestedSettings.MusicTrackIndices[i] = -1;
        m_RequestedSettings.TrackIDs[i] = -1;
        m_RequestedSettings.TrackTypes[i] = RADIO_TRACK_TYPE_NONE;
    }
    m_RequestedSettings.PlayingTrackType = RADIO_TRACK_TYPE_NONE;
    m_RequestedSettings.PlayingTrackMusicTrackIndex = -1;
    m_RequestedSettings.PreviousTrackType = RADIO_TRACK_TYPE_NONE;
    m_RequestedSettings.PreviousMusicTrackIndex = -1;
    m_RequestedSettings.PlayingTrackID = -1;
    m_RequestedSettings.PreviousTrackID = -1;
    m_RequestedSettings.PlayTime = 0;
    m_RequestedSettings.TrackLengthMs = 0;

    m_ActiveSettings = m_RequestedSettings;

    m_nRetunesPending = 0;
    m_nPreviousRetunesPending = 0;
    m_nLastRetuneTimeMs = 0;
    m_nStationNameDisplayEndTimeMs = 0;
    m_nLastVehicleExitTimeMs = 0;
    m_nLastVehicleExitGameClockDays = -1;
    m_nLastVehicleExitGameClockHours = -1;
    m_nLastVehicleStationID = -1;
    m_nLastPlayStartTimeMs = 0;
    m_nRetuneStationID = -1;
    m_nRetuneTimeMs = 0;
    m_bPlayRadioDuringPause = false;
    m_nScriptRetuneStationID = -1;
    m_bUseRadioAutoRetune = true;
    m_bUseBassEnhance = true;
    m_bRetuneStartedThisFrame = false;
    m_fDialogueRadioDuckingVolume = 0.0f;
    m_fDialogueRadioDuckingReleaseStep = 0.0f;
}

void CAERadioTrackManager::StartRadio(int8 Station, int8 BassSetting, float BassFactor, bool bSkipTrack)
{
    // no user tracks (a rescan can leave none), the MP3 player is off rather than silent
    if (Station >= NUM_RADIO_STATIONS || (Station == RS_MP3 && !userTracksStuff.HasTracks()))
        Station = RS_OFF;

    if (TIMER_PAUSED)
    {
        m_bPlayRadioDuringPause = true;
        if (IsRadioOn() && Station == m_ActiveSettings.StationID)
            return;
    }

    if (Station != RS_OFF && AudioEngine.IsAmbienceTrackActive())
    {
        if (TIMER_NOT_PAUSED && AudioEngine.DoesAmbienceTrackOverrideRadio())
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
            return;
        }
        AudioEngine.StopAmbienceTrack(false);
    }

    m_RequestedSettings.StationID = Station;
    m_RequestedSettings.BassSetting = BassSetting;
    m_RequestedSettings.BassFactor = BassFactor;

    if (Station == RS_OFF)
    {
        for (int i = 0; i < 5; i++)
        {
            m_RequestedSettings.TrackIDs[i] = -1;
            m_RequestedSettings.TrackTypes[i] = RADIO_TRACK_TYPE_NONE;
            m_RequestedSettings.MusicTrackIndices[i] = -1;
        }
    }
    else if (m_StationTrackingList[Station].GameTimeWhenStoppedMs < 0 || !TrackRadioStation(Station, bSkipTrack))
    {
        ChooseTracksForStation(m_RequestedSettings.StationID);
        m_RequestedSettings.PlayTime = CAEAudioUtility::GetRandomNumberInRange(0, 300000);
    }

    m_bStationChangePending = true;
    if (m_nRadioStatus == RADIO_STARTING || m_nRadioStatus == RADIO_WAITING_TO_PLAY || m_nRadioStatus == RADIO_PLAYING)
        m_nRadioStatus = RADIO_STOPPING;
}

void CAERadioTrackManager::StartRadio(tVehicleAudioSettings* pSettings)
{
    int8 LastMonth;
    int32 GameClockDaysPassed, GameClockHoursPassed;
    uint32 CurrentTimeMs;

    if (pSettings->RadioType == AE_RADIO_ES)
        StartRadio(RS_POLICE_BAND, pSettings->BassSetting, pSettings->BassFactor, false);
    else if (pSettings->RadioType == AE_RADIO)
    {
        // Auto-retune: back in a vehicle within a minute of leaving the last one (and within 5 game hours), the radio
        // goes back to that vehicle's station instead of this one's
        CurrentTimeMs = CTimer::GetTimeInMilliseconds();
        if (m_bUseRadioAutoRetune && m_nLastVehicleStationID >= 0 && m_nLastVehicleStationID != pSettings->RadioStation && m_nLastVehicleStationID != RS_OFF &&
            m_nLastVehicleStationID != RS_POLICE_BAND && CurrentTimeMs <= m_nLastVehicleExitTimeMs + 60000)
        {
            if (m_nLastVehicleExitGameClockHours >= 0 && m_nLastVehicleExitGameClockDays >= 0)
            {
                GameClockDaysPassed = CClock::GetGameClockDays() - m_nLastVehicleExitGameClockDays;
                if (GameClockDaysPassed < 0)
                {
                    LastMonth = CClock::GetGameClockMonths() - 1;
                    if (LastMonth < 0)
                        LastMonth += 12;
                    GameClockDaysPassed += CClock::daysInMonth[LastMonth];
                }
                GameClockHoursPassed = CClock::GetGameClockHours() + GameClockDaysPassed * 24 - m_nLastVehicleExitGameClockHours;
                if (GameClockHoursPassed <= 5)
                {
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_START, 0.0f, 1.0f);
                    StartRadio(m_nLastVehicleStationID, pSettings->BassSetting, pSettings->BassFactor, false);
                    return;
                }
            }
        }
        StartRadio(pSettings->RadioStation, pSettings->BassSetting, pSettings->BassFactor, false);
    }
}

void CAERadioTrackManager::StopRadio(tVehicleAudioSettings* pSettings, bool bForceStop)
{
    int i;

    if (m_nRadioStatus == RADIO_STARTING || m_nRadioStatus == RADIO_WAITING_TO_PLAY || m_nRadioStatus == RADIO_PLAYING)
    {
        // in a pause the radio plays on unless forced to stop
        if (!(TIMER_PAUSED && !bForceStop))
            m_nRadioStatus = RADIO_STOPPING;

        // Remember where the station was (time, track and its place in it) so that TrackRadioStation can carry on
        // as if it had played on meanwhile

        for (i = 0; i < 3; i++)
        {
            m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[i] = 0;
            m_StationTrackingList[m_ActiveSettings.StationID].OldPlayTimeMs = -1;
            m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[i] = -1;
            m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[i] = RADIO_TRACK_TYPE_NONE;
        }

        m_StationTrackingList[m_ActiveSettings.StationID].GameTimeWhenStoppedMs = CTimer::GetTimeInMilliseconds();
        m_StationTrackingList[m_ActiveSettings.StationID].GameClockDaysWhenStopped = CClock::GetGameClockDays();
        m_StationTrackingList[m_ActiveSettings.StationID].GameClockHoursWhenStopped = CClock::GetGameClockHours();

        if (m_ActiveSettings.StationID == RS_OFF)
        {
            m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[0] = 0;
        }
        else
        {
            m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[0] = m_ActiveSettings.TrackLengthMs - 100 - m_ActiveSettings.PlayTime;

            switch (m_ActiveSettings.PlayingTrackType)
            {
                case RADIO_TRACK_TYPE_IDENT:
                case RADIO_TRACK_TYPE_ADVERT:
                case RADIO_TRACK_TYPE_DJ:
                case RADIO_TRACK_TYPE_OUTRO:
                    m_StationTrackingList[m_ActiveSettings.StationID].OldPlayTimeMs = m_ActiveSettings.PlayTime;
                    m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[0] = m_ActiveSettings.PlayingTrackID;
                    m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[0] = m_ActiveSettings.PlayingTrackType;
                    break;
                case RADIO_TRACK_TYPE_INTRO:
                    if (m_ActiveSettings.StationID == RS_TALK)
                        m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[1] = gnTalkRadioShowLengthsMs[m_ActiveSettings.MusicTrackIndices[0]];
                    else
                        m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[1] = 150000;
                    m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[2] = 5000;
                    m_StationTrackingList[m_ActiveSettings.StationID].OldPlayTimeMs = m_ActiveSettings.PlayTime;
                    if (m_ActiveSettings.TrackIDs[0] == m_ActiveSettings.PlayingTrackID)
                    {
                        for (i = 0; i < 3; i++)
                        {
                            m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[i] = m_ActiveSettings.TrackIDs[i];
                            m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[i] = m_ActiveSettings.TrackTypes[i];
                        }
                    }
                    else
                    {
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[0] = m_ActiveSettings.PlayingTrackID;
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[0] = m_ActiveSettings.PlayingTrackType;
                        for (i = 1; i < 3; i++)
                        {
                            m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[i] = m_ActiveSettings.TrackIDs[i - 1];
                            m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[i] = m_ActiveSettings.TrackTypes[i - 1];
                        }
                    }
                    break;
                case RADIO_TRACK_TYPE_MUSIC:
                case RADIO_TRACK_TYPE_USER:
                    m_StationTrackingList[m_ActiveSettings.StationID].TrackingPeriodsMs[1] = 5000;
                    m_StationTrackingList[m_ActiveSettings.StationID].OldPlayTimeMs = m_ActiveSettings.PlayTime;
                    if (m_ActiveSettings.TrackIDs[0] == m_ActiveSettings.PlayingTrackID)
                    {
                        for (i = 0; i < 2; i++)
                        {
                            m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[i] = m_ActiveSettings.TrackIDs[i];
                            m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[i] = m_ActiveSettings.TrackTypes[i];
                        }
                    }
                    else
                    {
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[0] = m_ActiveSettings.PlayingTrackID;
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[0] = m_ActiveSettings.PlayingTrackType;
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackIDs[1] = m_ActiveSettings.TrackIDs[0];
                        m_StationTrackingList[m_ActiveSettings.StationID].OldTrackTypes[1] = m_ActiveSettings.TrackTypes[0];
                    }
                    break;
            }
        }
    }

    m_bStationChangePending = false;
    m_bPlayRadioDuringPause = false;

    if (TIMER_PAUSED && !bForceStop)
    {
        m_nRetuneStationID = -1;
        m_nRetuneTimeMs = 0;
    }

    if (pSettings)
    {
        m_nRetunesPending = 0;
        m_nPreviousRetunesPending = 0;
        m_nScriptRetuneStationID = -1;
        m_bDisplayNewStationName = false;
        m_bRetuneStartedThisFrame = false;
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);

        if (m_ActiveSettings.StationID == -1)
            m_ActiveSettings.StationID = RS_OFF;

        pSettings->RadioStation = m_ActiveSettings.StationID;
        pSettings->BassSetting = m_ActiveSettings.BassSetting;

        if (IsRadioOn())
        {
            m_nLastVehicleExitTimeMs = CTimer::GetTimeInMilliseconds();
            m_nLastVehicleExitGameClockDays = CClock::GetGameClockDays();
            m_nLastVehicleExitGameClockHours = CClock::GetGameClockHours();
            m_nLastVehicleStationID = m_ActiveSettings.StationID;
        }

        if (m_ActiveSettings.StationID == RS_POLICE_BAND)
            m_ActiveSettings.StationID = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    }
    else if (bForceStop)
    {
        m_nRetunesPending = 0;
        m_nPreviousRetunesPending = 0;
        m_bRetuneStartedThisFrame = false;
    }
}

void CAERadioTrackManager::RetuneRadio(int8 Station)
{
    if (Station == RS_MP3 && !userTracksStuff.HasTracks())
        Station = RS_OFF;

    if (TIMER_PAUSED)
    {
        m_nRetuneStationID = Station;
        m_nRetuneTimeMs = CTimer::GetCurrentTimeInPauseMode();
    }
    else
        m_nScriptRetuneStationID = Station;
}

void CAERadioTrackManager::SetRadioAutoRetuneOnOff(bool On)
{
    m_bUseRadioAutoRetune = On;
}

void CAERadioTrackManager::SetBassEnhanceOnOff(bool On)
{
    m_bUseBassEnhance = On;

    if (m_nRadioStatus == RADIO_PLAYING)
        SetBassSetting(m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor);
}

void CAERadioTrackManager::SetBassSetting(int8 Setting, float BassFactor)
{
    m_RequestedSettings.BassSetting = Setting;
    m_ActiveSettings.BassSetting = Setting;
    m_RequestedSettings.BassFactor = BassFactor;
    m_ActiveSettings.BassFactor = BassFactor;

    if (m_bUseBassEnhance)
        AEAudioHardware.SetBassSetting(Setting, BassFactor);
    else
        AEAudioHardware.SetBassSetting(BASS_EQ_NORMAL, BassFactor);
}

void CAERadioTrackManager::InitialiseRadioStationID(int8 Station)
{
    m_RequestedSettings.StationID = Station;
    m_ActiveSettings.StationID = Station;
}

bool CAERadioTrackManager::IsRadioOn()
{
    if ((m_nRadioStatus == RADIO_STOPPED) && !m_bStationChangePending && (m_nRetunesPending == 0) && (m_nPreviousRetunesPending == 0))
        return false;
    return true;
}

bool CAERadioTrackManager::HasRadioRetuneJustStarted()
{
    return m_bRetuneStartedThisFrame;
}

GxtChar* CAERadioTrackManager::GetRadioStationName(int8 Station)
{
    char KeyName[8];

    if (Station > RS_POLICE_BAND)
    {
        GetRadioStationNameKey(Station, KeyName);
        return (GxtChar*)TheText.Get(KeyName);
    }
    return NULL;
}

void CAERadioTrackManager::GetRadioStationNameKey(int8 Station, char* KeyName)
{
    if (Station == RS_OFF)
        strcpy(KeyName, "FEA_NON");
    else if (Station == RS_MP3)
        strcpy(KeyName, "FEA_MP3");
    else
        sprintf(KeyName, "FEA_R%d", Station - 1);
}

void CAERadioTrackManager::DisplayRadioStationName()
{
    int CurrentStationID;
    char* pStationName;

    if (TIMER_NOT_PAUSED && !TheCamera.m_WideScreenOn && FindPlayerVehicle())
    {
        if (m_bDisplayNewStationName && IsVehicleRadioActive())
        {
            m_nStationNameDisplayEndTimeMs = CTimer::GetTimeInMilliseconds() + 2500;
            m_bDisplayNewStationName = false;
        }

        if (CTimer::GetTimeInMilliseconds() < m_nStationNameDisplayEndTimeMs)
        {
            // the station the pending retunes land on, wrapping round past RS_OFF
            CurrentStationID = m_RequestedSettings.StationID + m_nRetunesPending;
            if (CurrentStationID != RS_POLICE_BAND)
            {
                if (CurrentStationID <= 0)
                    CurrentStationID += RS_OFF;
                else if (CurrentStationID >= NUM_RADIO_STATIONS)
                    CurrentStationID -= RS_OFF;
                pStationName = (char*)GetRadioStationName(CurrentStationID);
                CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
                CFont::SetJustify(false);
                CFont::SetBackground(false, false);
                CFont::SetScale(ScreenSizeX(0.6f), ScreenSizeY(0.9f));
                CFont::SetProportional(true);
                CFont::SetOrientation(FO_CENTRE);
                CFont::SetRightJustifyWrap(0.0f);
                CFont::SetEdge(1);
                CFont::SetDropColor(CRGBA(0, 0, 0, 255));
                if (m_nRetunesPending || m_nPreviousRetunesPending)
                    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_GREY));
                else
                    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_YELLOW));
                CFont::PrintString(RsGlobal.screenWidth / 2, ScreenTop(22.0f), pStationName);
                RenderFontBuffer();
            }
        }
    }
}

int8 CAERadioTrackManager::GetCurrentRadioStationID()
{
    if (m_ActiveSettings.StationID == -1)
        return RS_OFF;
    return m_ActiveSettings.StationID;
}

void CAERadioTrackManager::StartTrackPlayback()
{
    AEAudioHardware.SetChannelFlags(m_nHardwareClientHandle, RADIO_STREAM_FULL,
                                    AE_CHANNEL_FRONT_END | AE_CHANNEL_UNCOMPRESSABLE | AE_CHANNEL_UNDUCKABLE | AE_CHANNEL_MUSIC_MASTERED | AE_CHANNEL_STREAM);
    AEAudioHardware.StartTrackPlayback();
    UpdateRadioVolumes();
}

void CAERadioTrackManager::UpdateRadioVolumes()
{
    bool bDialogueActive = FALSE, bInvertBass = TRUE;
    float fRadioVolume = -4.0f;
    CVector *pvMissionAudioPosition, vRelativeMissionAudioPosition;

    // paused with the radio playing on, it keeps the plain volume
    if (!(TIMER_PAUSED && m_bPlayRadioDuringPause))
    {
        if (CTimer::GetIsSlowMotionActive())
            fRadioVolume = AE_VOLUME_SILENT;
        else if (TheCamera.m_WideScreenOn)
            fRadioVolume = -16.0f;
        else if (AEAudioHardware.GetEffectsMasterScalingFactor() > 0.0f && AEAudioHardware.GetMusicMasterScalingFactor() > 0.0f)
        {
            // Duck the radio under forced-audible speech and under mission audio that plays within 15 m of the
            // camera (or with no position); release the ducking over 50 updates once it stops
            if (CAEPedSpeechAudioEntity::s_bForceAudible)
                bDialogueActive = TRUE;
            else
            {
                for (int i = 0; i < 2; i++)
                {
                    if (!AudioEngine.IsMissionAudioSampleFinished(i) && AudioEngine.GetMissionAudioEvent(i) != 0xffff) // 0xffff: none loaded
                    {
                        pvMissionAudioPosition = AudioEngine.GetMissionAudioPosition(i);
                        if (!pvMissionAudioPosition)
                        {
                            bDialogueActive = TRUE;
                            break;
                        }
                        CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativeMissionAudioPosition, pvMissionAudioPosition);
                        if (vRelativeMissionAudioPosition.Magnitude() <= 15.0f)
                        {
                            bDialogueActive = TRUE;
                            break;
                        }
                    }
                }
            }

            if (bDialogueActive)
            {
                m_fDialogueRadioDuckingVolume =
                    MIN(20.0f * CMaths::Log10(AEAudioHardware.GetEffectsMasterScalingFactor() / AEAudioHardware.GetMusicMasterScalingFactor()) - 9.0f, 0.0f);
                m_fDialogueRadioDuckingReleaseStep = m_fDialogueRadioDuckingVolume * -0.02f;
                fRadioVolume = m_fDialogueRadioDuckingVolume - 4.0f;
            }
            else if (m_fDialogueRadioDuckingVolume < 0.0f)
            {
                m_fDialogueRadioDuckingVolume = MIN(m_fDialogueRadioDuckingVolume + m_fDialogueRadioDuckingReleaseStep, 0.0f);
                fRadioVolume = m_fDialogueRadioDuckingVolume - 4.0f;
            }
        }

        if (AudioEngine.IsAmbienceRadioActive())
            fRadioVolume -= 20.0f;
    }

    if (m_bUseBassEnhance)
    {
        switch (m_ActiveSettings.BassSetting)
        {
            case BASS_NORMAL:
                bInvertBass = FALSE;
                break;
            case BASS_BOOST:
                fRadioVolume -= 2.0f;
                break;
            case BASS_CUT:
                fRadioVolume += 1.5f;
                break;
        }
    }

    AEAudioHardware.SetChannelVolume(m_nHardwareClientHandle, RADIO_STREAM_FULL, fRadioVolume, false);
}

void CAERadioTrackManager::CheckForStationRetune()
{
    int8 NewStationID;
    uint32 CurrentTimeMs, PlayStartDelayTimeMs;

    if (m_ActiveSettings.StationID == RS_POLICE_BAND)
        return;

    m_bRetuneStartedThisFrame = false;

    if ((m_nRadioStatus == RADIO_STARTING || m_nRadioStatus == RADIO_WAITING_TO_PLAY || m_nRadioStatus == RADIO_PLAYING || m_bStationChangePending || m_nRetunesPending ||
         m_nPreviousRetunesPending || m_ActiveSettings.StationID == RS_OFF) &&
        IsVehicleRadioActive())
    {
        if (CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio()->RadioType != AE_RADIO)
            return;

        if (m_nScriptRetuneStationID >= 0)
        {
            m_nPreviousRetunesPending = m_nRetunesPending;
            m_nRetunesPending = m_nScriptRetuneStationID - m_RequestedSettings.StationID;
            m_nScriptRetuneStationID = -1;
            m_nLastRetuneTimeMs = CTimer::GetTimeInMilliseconds();
            m_bDisplayNewStationName = true;
            m_bRetuneStartedThisFrame = true;
        }
        else if (CPad::GetPad(0)->NextStationJustUp())
        {
            m_nPreviousRetunesPending = m_nRetunesPending;
            m_nRetunesPending++;
            m_nLastRetuneTimeMs = CTimer::GetTimeInMilliseconds();
            m_bDisplayNewStationName = true;
            m_bRetuneStartedThisFrame = true;
        }
        else if (CPad::GetPad(0)->LastStationJustUp())
        {
            m_nPreviousRetunesPending = m_nRetunesPending;
            m_nRetunesPending--;
            m_nLastRetuneTimeMs = CTimer::GetTimeInMilliseconds();
            m_bDisplayNewStationName = true;
            m_bRetuneStartedThisFrame = true;
        }
    }

    if (m_nRetunesPending || m_nPreviousRetunesPending)
    {
        NewStationID = m_RequestedSettings.StationID + m_nRetunesPending;
        if (NewStationID <= 0)
            NewStationID += RS_OFF;
        else if (NewStationID >= NUM_RADIO_STATIONS)
            NewStationID -= RS_OFF;

        if (NewStationID == RS_OFF || (NewStationID == RS_MP3 && !userTracksStuff.HasTracks()))
        {
            StopRadio(NULL, false);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_CLICK_OFF, 0.0f, 1.0f);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
            StartRadio(NewStationID, m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor, false);
            m_nRetunesPending = 0;
            m_nPreviousRetunesPending = 0;
        }
        else
        {
            if (m_ActiveSettings.StationID == RS_OFF)
            {
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_CLICK_ON, 0.0f, 1.0f);
                m_ActiveSettings.StationID = -1;
            }
            else
                StopRadio(NULL, false);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_START, 0.0f, 1.0f);
            // the new station starts 1.5 s after the last press, and no sooner than 2 s (4 s when the camera moves
            // fast) after the last one started playing
            CurrentTimeMs = CTimer::GetTimeInMilliseconds();
            if (TheCamera.GetAverageCameraSpeed() > 0.9f)
                PlayStartDelayTimeMs = 4000;
            else
                PlayStartDelayTimeMs = 2000;
            if (CurrentTimeMs > m_nLastRetuneTimeMs + 1500 && CurrentTimeMs > m_nLastPlayStartTimeMs + PlayStartDelayTimeMs)
            {
                StartRadio(NewStationID, m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor, false);
                m_nRetunesPending = 0;
                m_nPreviousRetunesPending = 0;
            }
        }
    }
}

void CAERadioTrackManager::CheckForStationRetuneDuringPause()
{
    if (m_ActiveSettings.StationID == RS_POLICE_BAND && IsRadioOn())
        return;

    if (m_nRetuneStationID == RS_OFF)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_CLICK_OFF, 0.0f, 1.0f);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
        StartRadio(RS_OFF, m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor, false);
        m_nRetuneStationID = -1;
    }
    else if (m_nRetuneStationID >= 0)
    {
        if (m_ActiveSettings.StationID == RS_OFF)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_CLICK_ON, 0.0f, 1.0f);
            m_ActiveSettings.StationID = -1;
        }
        else
            AudioEngine.StopRadio(NULL, true);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_START, 0.0f, 1.0f);
        if (CTimer::GetCurrentTimeInPauseMode() > m_nRetuneTimeMs + 700)
        {
            StartRadio(m_nRetuneStationID, m_ActiveSettings.BassSetting, m_ActiveSettings.BassFactor, false);
            m_nRetuneStationID = -1;
        }
    }
}

bool CAERadioTrackManager::TrackRadioStation(int8 Station, bool bSkipTrack)
{
    int i;
    int8 TrackIndex = 0, LastMonth;
    int32 GameClockDaysPassed, GameClockHoursPassed;
    int32 TotalTrackingPeriodMs = 0, CurrentTimeMs, TrackingTimeMs;

    // Pick the station up where it would be had it played on since StopRadio (at most 5 game hours ago): inside one of
    // the tracks it remembered, or else in the music that would follow them
    if (m_StationTrackingList[Station].GameClockHoursWhenStopped >= 0 && m_StationTrackingList[Station].GameClockDaysWhenStopped >= 0)
    {
        GameClockDaysPassed = CClock::GetGameClockDays() - m_StationTrackingList[Station].GameClockDaysWhenStopped;
        if (GameClockDaysPassed < 0)
        {
            LastMonth = CClock::GetGameClockMonths() - 1;
            if (LastMonth < 0)
                LastMonth += 12;
            GameClockDaysPassed += CClock::daysInMonth[LastMonth];
        }
        GameClockHoursPassed = CClock::GetGameClockHours() + GameClockDaysPassed * 24 - m_StationTrackingList[Station].GameClockHoursWhenStopped;
        if (GameClockHoursPassed > 5)
            return false;
    }

    CurrentTimeMs = CTimer::GetTimeInMilliseconds();
    TrackingTimeMs = MAX(CurrentTimeMs - m_StationTrackingList[Station].GameTimeWhenStoppedMs, 7000);
    if (bSkipTrack)
        TrackingTimeMs = MAX(TrackingTimeMs, m_StationTrackingList[Station].TrackingPeriodsMs[0] + 1);

    for (i = 0; i < 5; i++)
    {
        m_RequestedSettings.TrackIDs[i] = -1;
        m_RequestedSettings.TrackTypes[i] = RADIO_TRACK_TYPE_NONE;
        m_RequestedSettings.MusicTrackIndices[i] = -1;
    }

    for (i = 0; i < 3; i++)
    {
        TotalTrackingPeriodMs += m_StationTrackingList[Station].TrackingPeriodsMs[i];
        if (TrackingTimeMs <= TotalTrackingPeriodMs)
        {
            if (i == 0)
                m_RequestedSettings.PlayTime = m_StationTrackingList[Station].OldPlayTimeMs + TrackingTimeMs;
            else
                m_RequestedSettings.PlayTime = TrackingTimeMs - (TotalTrackingPeriodMs - m_StationTrackingList[Station].TrackingPeriodsMs[i]);

            switch (m_StationTrackingList[Station].OldTrackTypes[i])
            {
                case RADIO_TRACK_TYPE_IDENT:
                case RADIO_TRACK_TYPE_ADVERT:
                case RADIO_TRACK_TYPE_DJ:
                    m_RequestedSettings.TrackIDs[0] = m_StationTrackingList[Station].OldTrackIDs[i];
                    m_RequestedSettings.TrackTypes[0] = m_StationTrackingList[Station].OldTrackTypes[i];
                    TrackIndex = 1;
                    if (Station == RS_MP3)
                        QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
                    else
                        QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
                    break;
                case RADIO_TRACK_TYPE_OUTRO:
                    m_RequestedSettings.TrackIDs[0] = m_StationTrackingList[Station].OldTrackIDs[i];
                    m_RequestedSettings.TrackTypes[0] = m_StationTrackingList[Station].OldTrackTypes[i];
                    TrackIndex = 1;
                    if (Station == RS_POLICE_BAND)
                        QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings);
                    else
                    {
                        if (CAEAudioUtility::ResolveProbability(0.5f))
                            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                        if (!QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings))
                            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
                    }
                    break;
                case RADIO_TRACK_TYPE_INTRO:
                    for (int i2 = 0; i2 < 3; i2++)
                    {
                        m_RequestedSettings.TrackIDs[i2] = m_StationTrackingList[Station].OldTrackIDs[i + i2];
                        m_RequestedSettings.TrackTypes[i2] = m_StationTrackingList[Station].OldTrackTypes[i + i2];
                    }
                    break;
                case RADIO_TRACK_TYPE_USER:
                    for (int i2 = 0; i2 < 2; i2++)
                    {
                        m_RequestedSettings.TrackIDs[i2] = m_StationTrackingList[Station].OldTrackIDs[i + i2];
                        m_RequestedSettings.TrackTypes[i2] = m_StationTrackingList[Station].OldTrackTypes[i + i2];
                    }
                    if (m_RequestedSettings.TrackIDs[1] == -1)
                    {
                        TrackIndex = 1;
                        QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
                    }
                    break;
                case RADIO_TRACK_TYPE_MUSIC:
                    for (int i2 = 0; i2 < 2; i2++)
                    {
                        m_RequestedSettings.TrackIDs[i2] = m_StationTrackingList[Station].OldTrackIDs[i + i2];
                        m_RequestedSettings.TrackTypes[i2] = m_StationTrackingList[Station].OldTrackTypes[i + i2];
                    }
                    break;
                default:
                    return false;
            }
            return true;
        }
    }

    if (TrackingTimeMs <= (TotalTrackingPeriodMs + 7000))
    {
        if (Station == RS_MP3)
        {
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
        }
        else
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
        m_RequestedSettings.PlayTime = MIN(TrackingTimeMs - TotalTrackingPeriodMs, 5000);
    }
    else if (TrackingTimeMs <= (TotalTrackingPeriodMs + 155000))
    {
        QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
        m_RequestedSettings.PlayTime = TrackingTimeMs - TotalTrackingPeriodMs - 5000;
    }
    else if (TrackingTimeMs <= (TotalTrackingPeriodMs + 160000))
    {
        if (Station == RS_MP3)
        {
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
            if (FrontEndMenuManager.m_PrefsPlayMode == AE_PLAY_MODE_RADIO && CAEAudioUtility::ResolveProbability(0.17f))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
        }
        else
        {
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_OUTRO, &m_RequestedSettings);
            AddMusicTrackIndexToHistory(Station, m_RequestedSettings.MusicTrackIndices[TrackIndex - 1]);
            if (Station == RS_POLICE_BAND)
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings);
            else if (CAEAudioUtility::ResolveProbability(0.5f))
            {
                if (CAEAudioUtility::ResolveProbability(0.5f))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
            }
            else
            {
                if (CAEAudioUtility::ResolveProbability(0.5f))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                if (!QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
            }
        }
        m_RequestedSettings.PlayTime = TrackingTimeMs - TotalTrackingPeriodMs - 155000;
    }
    else
        return false;

    return true;
}

void CAERadioTrackManager::ChooseTracksForStation(int8 Station)
{
    int8 TrackIndex = 0;

    for (int i = 0; i < 5; i++)
    {
        m_RequestedSettings.TrackIDs[i] = -1;
        m_RequestedSettings.TrackTypes[i] = RADIO_TRACK_TYPE_NONE;
        m_RequestedSettings.MusicTrackIndices[i] = -1;
    }

    if (CAEAudioUtility::ResolveProbability(0.95f))
    {
        if (Station == RS_MP3)
        {
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
            if (FrontEndMenuManager.m_PrefsPlayMode == AE_PLAY_MODE_RADIO && CAEAudioUtility::ResolveProbability(0.17f))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
        }
        else if (CAEAudioUtility::ResolveProbability(0.9f))
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
        else if (CAEAudioUtility::ResolveProbability(0.5f))
        {
            if (CAEAudioUtility::ResolveProbability(0.5f))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
        }
        else
        {
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_OUTRO, &m_RequestedSettings);
            AddMusicTrackIndexToHistory(Station, m_RequestedSettings.MusicTrackIndices[TrackIndex - 1]);
            if (Station == RS_POLICE_BAND)
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings);
            else if (CAEAudioUtility::ResolveProbability(0.5f))
            {
                if (CAEAudioUtility::ResolveProbability(0.5f))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
            }
            else
            {
                if (CAEAudioUtility::ResolveProbability(0.5f))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
                if (!QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings))
                    QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
            }
        }
    }
    else
    {
        if (Station == RS_POLICE_BAND)
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings);
        else
        {
            if (CAEAudioUtility::ResolveProbability(0.5f))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_RequestedSettings);
            if (!QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_RequestedSettings))
                QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_RequestedSettings);
        }
        if (Station == RS_MP3)
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_RequestedSettings);
        else
            QueueUpTracksForStation(Station, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_RequestedSettings);
    }
}

bool CAERadioTrackManager::QueueUpTracksForStation(int8 Station, int8* pTrackIndex, int8 TrackType, tRadioSettings* pSettings)
{
    switch (TrackType)
    {
        case RADIO_TRACK_TYPE_MUSIC:
            if (Station == RS_MP3)
            {
                pSettings->TrackIDs[*pTrackIndex] = userTracksStuff.GetNextTrackID();
                pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_USER;
                pSettings->MusicTrackIndices[*pTrackIndex] = pSettings->TrackIDs[*pTrackIndex];
                (*pTrackIndex)++;
                break;
            }
            pSettings->MusicTrackIndices[*pTrackIndex] = ChooseMusicTrackIndex(Station);
            pSettings->TrackIDs[*pTrackIndex] = gRadioMusicTracks[Station][pSettings->MusicTrackIndices[*pTrackIndex]];
            pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_MUSIC;
            (*pTrackIndex)++;
            pSettings->MusicTrackIndices[*pTrackIndex] = pSettings->MusicTrackIndices[*pTrackIndex - 1];
            pSettings->TrackIDs[*pTrackIndex] = CAEAudioUtility::GetRandomNumberInRange(gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][0],
                                                                                        gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][1]);
            pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_OUTRO;
            (*pTrackIndex)++;
            break;
        case RADIO_TRACK_TYPE_INTRO:
            if (Station == RS_MP3)
                return false;
            pSettings->MusicTrackIndices[*pTrackIndex] = ChooseMusicTrackIndex(Station);
            pSettings->TrackIDs[*pTrackIndex] = CAEAudioUtility::GetRandomNumberInRange(gRadioMusicIntros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][0],
                                                                                        gRadioMusicIntros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][1]);
            pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_INTRO;
            (*pTrackIndex)++;
            pSettings->MusicTrackIndices[*pTrackIndex] = pSettings->MusicTrackIndices[*pTrackIndex - 1];
            pSettings->TrackIDs[*pTrackIndex] = gRadioMusicTracks[Station][pSettings->MusicTrackIndices[*pTrackIndex]];
            pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_MUSIC;
            (*pTrackIndex)++;
            pSettings->MusicTrackIndices[*pTrackIndex] = pSettings->MusicTrackIndices[*pTrackIndex - 1];
            pSettings->TrackIDs[*pTrackIndex] = CAEAudioUtility::GetRandomNumberInRange(gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][0],
                                                                                        gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][1]);
            pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_OUTRO;
            (*pTrackIndex)++;
            break;
        case RADIO_TRACK_TYPE_OUTRO:
            if (Station == RS_MP3)
                return false;
            pSettings->MusicTrackIndices[*pTrackIndex] = ChooseMusicTrackIndex(Station);
            pSettings->TrackIDs[*pTrackIndex] = CAEAudioUtility::GetRandomNumberInRange(gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][0],
                                                                                        gRadioMusicOutros[Station][pSettings->MusicTrackIndices[*pTrackIndex]][1]);
            pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_OUTRO;
            (*pTrackIndex)++;
            break;
        case RADIO_TRACK_TYPE_IDENT:
            if (Station == RS_MP3)
                return false;
            if ((pSettings->TrackIDs[*pTrackIndex] = ChooseIdentIndex(Station)) == -1)
                return false;
            pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_IDENT;
            (*pTrackIndex)++;
            break;
        case RADIO_TRACK_TYPE_ADVERT:
            pSettings->TrackIDs[*pTrackIndex] = ChooseAdvertIndex(Station);
            pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_ADVERT;
            (*pTrackIndex)++;
            break;
        case RADIO_TRACK_TYPE_DJ:
            if (Station == RS_MP3)
                return false;
            if ((pSettings->TrackIDs[*pTrackIndex] = ChooseDJBanterIndex(Station)) == -1)
                return false;
            pSettings->TrackTypes[*pTrackIndex] = RADIO_TRACK_TYPE_DJ;
            (*pTrackIndex)++;
            break;
    }
    return true;
}

void CAERadioTrackManager::CheckForTrackConcatenation()
{
    int8 TrackIndex = 1, OldRadioMode;

    // when the user track player's play mode changes to or from sequential, the next user track is chosen again
    if (m_ActiveSettings.StationID == RS_MP3)
    {
        OldRadioMode = m_lastRadioMode;
        if (OldRadioMode != userTracksStuff.GetPlayMode())
        {
            if ((OldRadioMode == AE_PLAY_MODE_SEQUENTIAL || userTracksStuff.GetPlayMode() == AE_PLAY_MODE_SEQUENTIAL) && m_ActiveSettings.PlayTime != -4)
            {
                userTracksStuff.SetLastTrackID(m_ActiveSettings.TrackIDs[0]);
                QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
                AEAudioHardware.PlayTrack(m_ActiveSettings.TrackIDs[0], m_ActiveSettings.TrackIDs[1], 0, m_ActiveSettings.TrackFlags,
                                          m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_USER, m_ActiveSettings.TrackTypes[1] == RADIO_TRACK_TYPE_USER);
            }
            m_lastRadioMode = userTracksStuff.GetPlayMode();
        }
    }

    if (AEAudioHardware.GetActiveTrackID() == m_ActiveSettings.TrackIDs[1] && m_ActiveSettings.TrackIDs[1] >= 0)
    {
        m_ActiveSettings.PreviousTrackID = m_ActiveSettings.TrackIDs[0];
        m_ActiveSettings.PreviousTrackType = m_ActiveSettings.TrackTypes[0];
        m_ActiveSettings.PreviousMusicTrackIndex = m_ActiveSettings.MusicTrackIndices[0];
        for (int i = 0; i < 4; i++)
        {
            m_ActiveSettings.TrackIDs[i] = m_ActiveSettings.TrackIDs[i + 1];
            m_ActiveSettings.TrackTypes[i] = m_ActiveSettings.TrackTypes[i + 1];
            m_ActiveSettings.MusicTrackIndices[i] = m_ActiveSettings.MusicTrackIndices[i + 1];
        }
        m_ActiveSettings.TrackIDs[4] = -1;
        m_ActiveSettings.TrackTypes[4] = RADIO_TRACK_TYPE_NONE;
        m_ActiveSettings.MusicTrackIndices[4] = -1;

        // when both run in one frame (the play mode changed to or from sequential just as the stream moved on to the
        // next track), the queue started at TrackIDs[2] with TrackIDs[1] left -1, and the MP3 player went silent
        // queue starts at the next track's slot, the mp3 player no longer goes silent
        TrackIndex = 1;
        if (m_ActiveSettings.TrackIDs[1] == -1)
        {
            if (m_ActiveSettings.StationID == RS_MP3)
            {
                if (FrontEndMenuManager.m_PrefsPlayMode == AE_PLAY_MODE_RADIO && CAEAudioUtility::ResolveProbability(0.17f))
                    QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_ActiveSettings);
                QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
                QueueUpTracksForStation(RS_MP3, &TrackIndex, RADIO_TRACK_TYPE_MUSIC, &m_ActiveSettings);
            }
            else
            {
                if (m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_INTRO || m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_MUSIC ||
                    m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_OUTRO)
                {
                    if (m_ActiveSettings.StationID == RS_POLICE_BAND)
                        QueueUpTracksForStation(RS_POLICE_BAND, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_ActiveSettings);
                    else if (m_nTracksSinceLastAdvertOrDJList[m_ActiveSettings.StationID] >= 2 || !CAEAudioUtility::ResolveProbability(0.5f))
                    {
                        if (CAEAudioUtility::ResolveProbability(0.5f))
                            QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_ActiveSettings);
                        if (!QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_DJ, &m_ActiveSettings))
                            QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_ADVERT, &m_ActiveSettings);
                    }
                    else
                    {
                        if (CAEAudioUtility::ResolveProbability(0.5f))
                            QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_IDENT, &m_ActiveSettings);
                        QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_ActiveSettings);
                    }
                }
                else
                    QueueUpTracksForStation(m_ActiveSettings.StationID, &TrackIndex, RADIO_TRACK_TYPE_INTRO, &m_ActiveSettings);
            }
        }

        AEAudioHardware.PlayTrack(m_ActiveSettings.TrackIDs[0], m_ActiveSettings.TrackIDs[1], 0, m_ActiveSettings.TrackFlags,
                                  m_ActiveSettings.TrackTypes[0] == RADIO_TRACK_TYPE_USER, m_ActiveSettings.TrackTypes[1] == RADIO_TRACK_TYPE_USER);
    }
}

int8 CAERadioTrackManager::ChooseMusicTrackIndex(int8 Station)
{
    bool bDuplicateTrack;
    int8 i, MusicTrackIndex;

    if (Station == RS_TALK)
        return ChooseTalkRadioShow();

    do
    {
        MusicTrackIndex = CAEAudioUtility::GetRandomNumberInRange(0, gRadioNumMusicTracksPerStation[Station] - 1);
        bDuplicateTrack = FALSE;
        for (i = 0; i < MIN(RADIO_MUSIC_TRACK_HISTORY_SIZE, gRadioNumMusicTracksPerStation[Station] - 2); i++)
        {
            if (MusicTrackIndex == m_nMusicTrackIndexHistory[Station][i])
            {
                bDuplicateTrack = TRUE;
                break;
            }
        }
    }
    while (bDuplicateTrack);

    return MusicTrackIndex;
}

int8 CAERadioTrackManager::ChooseTalkRadioShow()
{
    bool bDuplicateTrack;
    int8 ShowHotList[NUM_TALK_SHOWS], i, ShowIndex = 0, SelectedShow;

    for (i = 0; i < NUM_TALK_SHOWS; i++)
        ShowHotList[i] = -1;

    // the shows the story picks once every mission is passed
    ShowHotList[ShowIndex++] = TALK_SHOW_MAURICE_SHOW2;
    ShowHotList[ShowIndex++] = TALK_SHOW_ENTERTAIN_3;
    ShowHotList[ShowIndex++] = TALK_SHOW_I_SAY_U_SAY2;
    ShowHotList[ShowIndex++] = TALK_SHOW_LONELY_HEARTS3;
    ShowHotList[ShowIndex++] = TALK_SHOW_TIGHT_END2;
    ShowHotList[ShowIndex++] = TALK_SHOW_TRAVELLER2;
    ShowHotList[ShowIndex++] = TALK_SHOW_AREA53_3;
    ShowHotList[ShowIndex++] = TALK_SHOW_NEWS_11;

    do
    {
        SelectedShow = ShowHotList[CAEAudioUtility::GetRandomNumberInRange(0, ShowIndex - 1)];
        bDuplicateTrack = FALSE;
        for (i = 0; i < ShowIndex - 1; i++)
        {
            if (SelectedShow == m_nMusicTrackIndexHistory[RS_TALK][i])
            {
                bDuplicateTrack = TRUE;
                break;
            }
        }
    }
    while (bDuplicateTrack);

    return SelectedShow;
}

int32 CAERadioTrackManager::ChooseIdentIndex(int8 Station)
{
    bool bDuplicateTrack;
    int32 IdentIndex = -1, i;

    if (gRadioIdents[Station][0] != NUM_AUDIO_TRACKS)
    {
        do
        {
            IdentIndex = CAEAudioUtility::GetRandomNumberInRange(gRadioIdents[Station][0], gRadioIdents[Station][1]);
            bDuplicateTrack = FALSE;
            for (i = 0; i < MIN(RADIO_IDENT_HISTORY_SIZE, gRadioIdents[Station][1] - gRadioIdents[Station][0] - 1); i++)
            {
                if (IdentIndex == m_nIdentIndexHistory[Station][i])
                {
                    bDuplicateTrack = TRUE;
                    break;
                }
            }
        }
        while (bDuplicateTrack);
    }

    return IdentIndex;
}

int32 CAERadioTrackManager::ChooseAdvertIndex(int8 Station)
{
    bool bDuplicateTrack;
    int32 AdvertIndex, i;

    do
    {
        AdvertIndex = CAEAudioUtility::GetRandomNumberInRange(gRadioAdverts[0], gRadioAdverts[1]);

        bDuplicateTrack = FALSE;
        for (i = 0; i < 23; i++)
        {
            if (AdvertIndex == gnRadioStationRestrictedAdverts[Station][i])
            {
                bDuplicateTrack = TRUE;
                break;
            }
        }

        if (!bDuplicateTrack)
        {
            for (i = 0; i < RADIO_ADVERT_HISTORY_SIZE; i++)
            {
                if (AdvertIndex == m_nAdvertIndexHistory[Station][i])
                {
                    bDuplicateTrack = TRUE;
                    break;
                }
            }
        }
    }
    while (bDuplicateTrack);

    return AdvertIndex;
}

// each group's lists set DJBanterIndex for one test after the group
int32 CAERadioTrackManager::ChooseDJBanterIndex(int8 Station)
{
    uint8 CurrentGameHours;
    int32 DJBanterIndex = -1;

    // no riots in multiplayer
    if (Station == RS_POLICE_BAND)
        return ChooseDJBanterIndexFromList(RS_POLICE_BAND, gRadioDJBanterGN);

    if (CAEAudioUtility::ResolveProbability(0.6f) && CGame::currArea == AREA_MAIN_MAP)
    {
        // Then weather banter (rain, sun, fog), banter for the time of day, and general banter
        CurrentGameHours = CClock::GetGameClockHours();

        if (CWeather::ForecastWeather(WEATHER_RAINY_COUNTRYSIDE, 3) || CWeather::ForecastWeather(WEATHER_RAINY_SF, 3))
        {
            if (CAEAudioUtility::ResolveProbability(0.5f))
                DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterWR);
        }
        // the sunny banter's hours can never be true, so it never plays
        else if ((CWeather::ForecastWeather(WEATHER_EXTRASUNNY_LA, 3) || CWeather::ForecastWeather(WEATHER_EXTRASUNNY_SMOG_LA, 3) ||
                  CWeather::ForecastWeather(WEATHER_EXTRASUNNY_COUNTRYSIDE, 3) || CWeather::ForecastWeather(WEATHER_EXTRASUNNY_SF, 3) ||
                  CWeather::ForecastWeather(WEATHER_EXTRASUNNY_VEGAS, 3) || CWeather::ForecastWeather(WEATHER_EXTRASUNNY_DESERT, 3)) &&
                 CurrentGameHours >= 8 && CurrentGameHours < 6)
        {
            if (CAEAudioUtility::ResolveProbability(0.5f))
                DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterWS);
        }
        else if (CWeather::ForecastWeather(WEATHER_FOGGY_SF, 3) && CAEAudioUtility::ResolveProbability(0.5f))
            DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterWF);
        if (DJBanterIndex != -1)
            return DJBanterIndex;

        if (CurrentGameHours >= 6 && CurrentGameHours < 9)
        {
            if (CAEAudioUtility::ResolveProbability(0.3f))
                DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterTM);
        }
        else if (CurrentGameHours >= 18 && CurrentGameHours < 21)
        {
            if (CAEAudioUtility::ResolveProbability(0.3f))
                DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterTE);
        }
        else if (CurrentGameHours >= 22 || CurrentGameHours < 3)
        {
            if (CAEAudioUtility::ResolveProbability(0.3f))
                DJBanterIndex = ChooseDJBanterIndexFromList(Station, gRadioDJBanterTN);
        }
        if (DJBanterIndex != -1)
            return DJBanterIndex;

        return ChooseDJBanterIndexFromList(Station, gRadioDJBanterGN);
    }
    return DJBanterIndex;
}

int32 CAERadioTrackManager::ChooseDJBanterIndexFromList(int8 Station, int (*DJBanterList)[2])
{
    bool bDuplicateTrack = false;
    int32 DJBanterIndex = -1, DJBanterOffsetIndex, DJBanterStartOffset, NumDJBanterVariations, i;

    // NUM_AUDIO_TRACKS marks a station with no banter of this kind
    if (DJBanterList[Station][0] != NUM_AUDIO_TRACKS)
    {
        NumDJBanterVariations = DJBanterList[Station][1] - DJBanterList[Station][0] + 1;
        DJBanterStartOffset = CAEAudioUtility::GetRandomNumberInRange(0, NumDJBanterVariations - 1);

        for (DJBanterOffsetIndex = 0; DJBanterOffsetIndex < NumDJBanterVariations; DJBanterOffsetIndex++)
        {
            DJBanterIndex = DJBanterList[Station][0] + (DJBanterOffsetIndex + DJBanterStartOffset) % NumDJBanterVariations;
            bDuplicateTrack = FALSE;
            // the history check bounds itself by the general banter list's size, whatever list it was given
            for (i = 0; i < MIN(RADIO_DJ_BANTER_HISTORY_SIZE, gRadioDJBanterGN[Station][1] - gRadioDJBanterGN[Station][0] - 1); i++)
            {
                if (DJBanterIndex == m_nDJBanterIndexHistory[Station][i])
                {
                    bDuplicateTrack = TRUE;
                    break;
                }
            }
            if (!bDuplicateTrack)
                break;
        }

        if (bDuplicateTrack)
            DJBanterIndex = -1;
    }
    return DJBanterIndex;
}

void CAERadioTrackManager::AddMusicTrackIndexToHistory(int8 Station, int8 MusicTrackIndex)
{
    if (MusicTrackIndex >= 0 && m_nMusicTrackIndexHistory[Station][0] != MusicTrackIndex)
    {
        for (int i = RADIO_MUSIC_TRACK_HISTORY_SIZE - 1; i > 0; i--)
            m_nMusicTrackIndexHistory[Station][i] = m_nMusicTrackIndexHistory[Station][i - 1];
        m_nMusicTrackIndexHistory[Station][0] = MusicTrackIndex;
        m_nTracksSinceLastAdvertOrDJList[Station]++;
    }
}

void CAERadioTrackManager::AddIdentIndexToHistory(int8 Station, int32 IdentIndex)
{
    if (m_nIdentIndexHistory[Station][0] != IdentIndex)
    {
        for (int i = RADIO_IDENT_HISTORY_SIZE - 1; i > 0; i--)
            m_nIdentIndexHistory[Station][i] = m_nIdentIndexHistory[Station][i - 1];
        m_nIdentIndexHistory[Station][0] = IdentIndex;
    }
}

void CAERadioTrackManager::AddAdvertIndexToHistory(int8 Station, int32 AdvertIndex)
{
    if (m_nAdvertIndexHistory[Station][0] != AdvertIndex)
    {
        for (int i = RADIO_ADVERT_HISTORY_SIZE - 1; i > 0; i--)
            m_nAdvertIndexHistory[Station][i] = m_nAdvertIndexHistory[Station][i - 1];
        m_nAdvertIndexHistory[Station][0] = AdvertIndex;
        m_nTracksSinceLastAdvertOrDJList[Station] = 0;
    }
}

void CAERadioTrackManager::AddDJBanterIndexToHistory(int8 Station, int32 DJBanterIndex)
{
    if (m_nDJBanterIndexHistory[Station][0] != DJBanterIndex)
    {
        for (int i = RADIO_DJ_BANTER_HISTORY_SIZE - 1; i > 0; i--)
            m_nDJBanterIndexHistory[Station][i] = m_nDJBanterIndexHistory[Station][i - 1];
        m_nDJBanterIndexHistory[Station][0] = DJBanterIndex;
        m_nTracksSinceLastAdvertOrDJList[Station] = 0;
    }
}

void CAERadioTrackManager::CheckForPause()
{
    float fFrequencyScalingFactor;
    if (TIMER_PAUSED)
    {
        if (m_bPlayRadioDuringPause)
            fFrequencyScalingFactor = 1.0f;
        else
            fFrequencyScalingFactor = 0.0f;
    }
    else if (IsVehicleRadioActive() || AudioEngine.IsAmbienceRadioActive())
    {
        fFrequencyScalingFactor = 1.0f;
    }
    else
    {
        StopRadio(NULL, false);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
        return;
    }
    // the radio channel's one stream
    for (int StreamIndex = 0; StreamIndex < 1; StreamIndex++)
        AEAudioHardware.SetChannelFrequencyScalingFactor(m_nHardwareClientHandle, StreamIndex, fFrequencyScalingFactor);
}

bool CAERadioTrackManager::IsVehicleRadioActive()
{
    tVehicleAudioSettings* pSettings;

    if ((pSettings = CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio()))
    {
        if (pSettings->RadioType == AE_RADIO || pSettings->RadioType == AE_RADIO_ES || pSettings->RadioType == AE_RADIO_OFF)
            return true;
    }
    return false;
}
