#pragma once

#include "../../Core/_types.h"

#include <atomic>
#include <mutex>
#include <thread>

class CAEStreamingDecoder;
class CAETrackLoader;
class CAEStreamingChannel;

// the game's, called on the stream thread
struct tStreamThreadCallbacks
{
    CAEStreamingDecoder* (*CreateUserTrackDecoder)(int32 TrackID);            // NULL when there's none
    bool (*IsForeground)();                                                   // the stream pauses while it's false
};

// std::thread and std::mutex in place of the original's CreateThread handle and critical section
class CAEStreamThread
{
    std::thread m_thread;
    CAEStreamingChannel* m_pStreamingChannel;
    CAETrackLoader* m_pTrackLoader;
    tStreamThreadCallbacks m_callbacks;
    bool m_bInitialised;
    // these are read by the other thread outside the mutex
    std::atomic<bool> m_bActive;
    std::atomic<bool> m_bNeedService;
    bool m_bUserTrack;
    bool m_bUserNextTrack;
    std::atomic<bool> m_bInvalidTrack;
    std::atomic<bool> m_bShouldStop;
    unsigned int m_trackID;
    unsigned int m_startOffsetMs;
    int m_nextTrackID;
    char m_trackFlags;
    std::atomic<int> m_trackLengthMs;
    std::atomic<int> m_activeTrackID;
    std::atomic<int> m_playingTrackID;
    std::mutex m_mutex;
    std::atomic<bool> m_bPaused{false};

public:
    CAEStreamThread();
    ~CAEStreamThread();
    bool Initialise(CAEStreamingChannel* pStreamingChannel, const tStreamThreadCallbacks& callbacks);
    void Start();
    void Resume();
    void Pause();
    void Stop();
    void WaitForExit();
    void PlayTrack(unsigned int TrackID, int NextTrackID, unsigned int StartOffsetMs, char TrackFlags, bool bUserTrack, bool bUserNextTrack);
    void StopTrack();
    long int GetTrackPlayTime();
    int GetTrackLengthMs();
    int GetActiveTrackID();
    int GetPlayingTrackID();

private:
    void Service();
    static void MainLoop(void* pData);
};
