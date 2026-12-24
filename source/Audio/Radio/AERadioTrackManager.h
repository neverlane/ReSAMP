#pragma once

#include "../../Core/_types.h"
#include "../Entities/AEVehicleAudioEntity.h"

enum eRadioStatus
{
    RADIO_STARTING,
    RADIO_WAITING_TO_PLAY,
    RADIO_PLAYING,
    RADIO_STOPPING,
    RADIO_STOPPING_SILENCED,
    RADIO_STOPPING_CHANNELS_STOPPED,
    RADIO_WAITING_TO_STOP,
    RADIO_STOPPED,
};

enum eRadioTrackTypes
{
    RADIO_TRACK_TYPE_IDENT,
    RADIO_TRACK_TYPE_ADVERT,
    RADIO_TRACK_TYPE_DJ,
    RADIO_TRACK_TYPE_INTRO,
    RADIO_TRACK_TYPE_MUSIC,
    RADIO_TRACK_TYPE_OUTRO,
    RADIO_TRACK_TYPE_NONE,
    RADIO_TRACK_TYPE_USER,
};

enum eBassSetting
{
    BASS_NORMAL,
    BASS_BOOST,
    BASS_CUT,
};

typedef struct
{
    int32 TrackIDs[5];
    int32 PlayingTrackID;
    int32 PreviousTrackID;
    int PlayTime;
    int32 TrackLengthMs;
    char TrackFlags;
    int8 StationID;
    int8 BassSetting;
    float BassFactor;
    int8 TrackTypes[5];
    int8 PlayingTrackType;
    int8 PreviousTrackType;
    int8 MusicTrackIndices[5];
    int8 PlayingTrackMusicTrackIndex;
    int8 PreviousMusicTrackIndex;
} tRadioSettings;

typedef struct
{
    int32 TrackingPeriodsMs[3];
    int32 GameTimeWhenStoppedMs;
    int32 OldPlayTimeMs;
    int32 OldTrackIDs[3];
    int8 OldTrackTypes[3];
    int8 GameClockDaysWhenStopped;
    int8 GameClockHoursWhenStopped;
} tRadioStationTracking;

// how many of a station's last music tracks, idents, adverts and DJ banter lines are remembered, so as not to
// play them again too soon (the history arrays' depths, newest first)
#define RADIO_MUSIC_TRACK_HISTORY_SIZE 20
#define RADIO_IDENT_HISTORY_SIZE 8
#define RADIO_ADVERT_HISTORY_SIZE 40
#define RADIO_DJ_BANTER_HISTORY_SIZE 15

class CAERadioTrackManager
{
    bool m_bStationChangePending;
    bool m_bDisplayNewStationName;
    bool m_bPlayRadioDuringPause;
    bool m_bUseBassEnhance;
    bool m_bRetuneStartedThisFrame;
    bool m_bUseRadioAutoRetune;
    static int8 m_nMusicTrackIndexHistory[14][RADIO_MUSIC_TRACK_HISTORY_SIZE];
    int8 m_nTracksSinceLastAdvertOrDJList[14];
    int8 m_nLastVehicleExitGameClockDays;
    int8 m_nLastVehicleExitGameClockHours;
    static int32 m_nIdentIndexHistory[14][RADIO_IDENT_HISTORY_SIZE];
    static int32 m_nAdvertIndexHistory[14][RADIO_ADVERT_HISTORY_SIZE];
    static int32 m_nDJBanterIndexHistory[14][RADIO_DJ_BANTER_HISTORY_SIZE];
    uint32 m_nLastRetuneTimeMs;
    uint32 m_nStationNameDisplayEndTimeMs;
    uint32 m_nLastVehicleExitTimeMs;
    uint32 m_nRetuneTimeMs;
    uint32 m_nLastPlayStartTimeMs;
    int m_nHardwareClientHandle;
    int m_nRadioStatus;
    int m_nRetunesPending;
    int m_nPreviousRetunesPending;
    int m_nLastVehicleStationID;
    int m_nRetuneStationID;
    int m_nScriptRetuneStationID;
    float m_fDialogueRadioDuckingVolume;
    float m_fDialogueRadioDuckingReleaseStep;
    tRadioSettings m_RequestedSettings;
    tRadioSettings m_ActiveSettings;
    tRadioStationTracking m_StationTrackingList[14];
    int8 m_lastRadioMode;

public:
    CAERadioTrackManager()
    {
        m_nHardwareClientHandle = -1;
    }
    ~CAERadioTrackManager() {}
    bool Initialise(int HardwareClientHandle);
    void Service(int TrackPlayTime);
    void Reset();
    void StartRadio(int8 Station, int8 BassSetting, float BassFactor, bool bSkipTrack);
    void StartRadio(tVehicleAudioSettings* pSettings);
    void StopRadio(tVehicleAudioSettings* pSettings, bool bForceStop);
    void RetuneRadio(int8 Station);
    void SetRadioAutoRetuneOnOff(bool On);
    void SetBassEnhanceOnOff(bool On);
    void SetBassSetting(int8 Setting, float BassFactor);
    void InitialiseRadioStationID(int8 Station);
    bool IsRadioOn();
    bool HasRadioRetuneJustStarted();
    GxtChar* GetRadioStationName(int8 Station);
    void GetRadioStationNameKey(int8 Station, char* KeyName);
    void DisplayRadioStationName();
    int8 GetCurrentRadioStationID();
    bool IsVehicleRadioActive();

private:
    void StartTrackPlayback();
    void UpdateRadioVolumes();
    void CheckForStationRetune();
    void CheckForStationRetuneDuringPause();
    bool TrackRadioStation(int8 Station, bool bSkipTrack);
    void ChooseTracksForStation(int8 Station);
    bool QueueUpTracksForStation(int8 Station, int8* pTrackIndex, int8 TrackType, tRadioSettings* pSettings);
    void CheckForTrackConcatenation();
    int8 ChooseMusicTrackIndex(int8 Station);
    int8 ChooseTalkRadioShow();
    int32 ChooseIdentIndex(int8 Station);
    int32 ChooseAdvertIndex(int8 Station);
    int32 ChooseDJBanterIndex(int8 Station);
    int32 ChooseDJBanterIndexFromList(int8 Station, int (*DJBanterList)[2]);
    void AddMusicTrackIndexToHistory(int8 Station, int8 MusicTrackIndex);
    void AddIdentIndexToHistory(int8 Station, int32 IdentIndex);
    void AddAdvertIndexToHistory(int8 Station, int32 AdvertIndex);
    void AddDJBanterIndexToHistory(int8 Station, int32 DJBanterIndex);
    void CheckForPause();
};

extern CAERadioTrackManager AERadioTrackManager;
