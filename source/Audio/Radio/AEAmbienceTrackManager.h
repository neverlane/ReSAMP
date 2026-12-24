#pragma once

#include "../../Core/_types.h"

enum eSimpleAmbienceTrackStatus
{
    AMBIENCE_TRACK_STOPPED,
    AMBIENCE_TRACK_LOADING,
    AMBIENCE_TRACK_LOADED,
    AMBIENCE_TRACK_PLAYING,
    AMBIENCE_TRACK_STOPPING,
};

enum eAmbienceStatus
{
    AMBIENCE_STARTING,
    AMBIENCE_WAITING_TO_PLAY,
    AMBIENCE_READY_TO_PLAY,
    AMBIENCE_PLAYING,
    AMBIENCE_STOPPING,
    AMBIENCE_STOPPING_SILENCED,
    AMBIENCE_STOPPING_CHANNELS_STOPPED,
    AMBIENCE_WAITING_TO_STOP,
    AMBIENCE_STOPPED,
};

typedef struct
{
    int32 TrackID;
    int32 PlayingTrackID;
    uint8 TrackFlags;
} tAmbienceSettings;

class CAEAmbienceTrackManager
{
    bool m_bOverrideRadio;
    bool m_bLastAmbienceOverrodeRadio;
    bool m_bStartAmbienceAtBeginning;
    int8 m_nAmbienceRadioStation;
    int m_nHardwareClientHandle;
    int m_nAmbienceStatus;
    int m_nSpecialMissionAmbienceTrackID;
    int m_nPreviousAmbiencePlayTimeMs;
    uint32 m_nPreviousAmbienceStopTimeMs;
    float m_fAmbienceVolume;
    float m_fAmbienceFrequencyScalingFactor;
    tAmbienceSettings m_RequestedSettings;
    tAmbienceSettings m_ActiveSettings;

public:
    CAEAmbienceTrackManager()
    {
        m_nHardwareClientHandle = -1;
        m_nSpecialMissionAmbienceTrackID = -1;
        m_bOverrideRadio = false;
        m_bLastAmbienceOverrodeRadio = false;
        m_nPreviousAmbiencePlayTimeMs = -1;
        m_nPreviousAmbienceStopTimeMs = 0;
        m_bStartAmbienceAtBeginning = false;
        m_nAmbienceRadioStation = -1;
    }
    ~CAEAmbienceTrackManager() {}
    bool Initialise(int HardwareClientHandle);
    void Service(int TrackPlayTime);
    void Reset();
    bool DoesAmbienceTrackOverrideRadio()
    {
        return m_bOverrideRadio;
    }
    void StopAmbienceTrack();
    bool IsAmbienceTrackActive();
    bool IsAmbienceRadioActive();
    void PlaySpecialMissionAmbienceTrack(int TrackID);
    void StopSpecialMissionAmbienceTrack();

private:
    void UpdateAmbienceTrackAndVolume();
    void StartTrackPlayback();
    void CheckForPause();
};

extern CAEAmbienceTrackManager AEAmbienceTrackManager;
