#include "AEStreamThread.h"

#include "../../Core/Platform/platform.h"
#include "../../Core/Threading/Thread.h"
#include "AEAudioUtility.h"
#include "AEStreamingChannel.h"
#include "AEStreamingDecoder.h"
#include "AETrackLoader.h"
#include "AEVorbisDecoder.h"

#include <tracy/Tracy.hpp>

CAEStreamThread::CAEStreamThread() {}

CAEStreamThread::~CAEStreamThread()
{
    if (m_thread.joinable())
        m_thread.detach();
}

bool CAEStreamThread::Initialise(CAEStreamingChannel* pStreamingChannel, const tStreamThreadCallbacks& callbacks)
{
    m_bInitialised = true;
    m_bActive = false;
    m_bNeedService = false;
    m_bInvalidTrack = false;
    m_bShouldStop = false;

    m_playingTrackID = pStreamingChannel->GetPlayingTrackID();
    m_activeTrackID = pStreamingChannel->GetActiveTrackID();
    m_trackLengthMs = pStreamingChannel->GetLength();

    m_pStreamingChannel = pStreamingChannel;
    m_callbacks = callbacks;

    m_pTrackLoader = new CAETrackLoader;
    m_pTrackLoader->Initialise();

    return m_bInitialised;
}

void CAEStreamThread::Start()
{
    m_bActive = true;
    m_thread = CThread::Start("Audio stream", THREADPRIORITY_NORMAL, MainLoop, this);
}

void CAEStreamThread::Stop()
{
    m_bActive = false;
    // the loop uses the loader until it ends
    WaitForExit();

    if (m_bInitialised)
        delete m_pTrackLoader;
    m_bInitialised = false;
}

// a flag the loop tests in place of SuspendThread and ResumeThread, which std::thread doesn't have
void CAEStreamThread::Pause()
{
    m_bPaused = true;
}

void CAEStreamThread::Resume()
{
    m_bPaused = false;
}

void CAEStreamThread::WaitForExit()
{
    if (m_thread.joinable())
        m_thread.join();
}

// the stream pauses while the game is in the background, and plays again when it comes back
void CAEStreamThread::MainLoop(void* pData)
{
    CAEStreamThread* _this = (CAEStreamThread*)pData;
    uint32 lastTime, now;

    bool wasForeground = true, Foreground, wasPlaying = false;

    while (_this->m_bActive)
    {
        if (_this->m_bPaused)
        {
            SDL_Delay(5);
            continue;
        }

        // sa-mp: windowed keeps streaming in the background
        Foreground = _this->m_callbacks.IsForeground();

        if (Foreground)
        {
            if (!wasForeground && wasPlaying)
                _this->m_pStreamingChannel->Play(0, 0, 1.0f);

            lastTime = (uint32)CAEAudioUtility::GetCurrentTimeInMilliseconds();
            _this->Service();
            _this->m_pStreamingChannel->Service();
            now = (uint32)CAEAudioUtility::GetCurrentTimeInMilliseconds();

            if (now - lastTime < 5)
                SDL_Delay(5 - (now - lastTime));
        }
        else
        {
            if (wasForeground)
            {
                if (_this->m_pStreamingChannel->IsBufferPlaying())
                {
                    _this->m_pStreamingChannel->Pause();
                    wasPlaying = true;
                }
                else
                    wasPlaying = false;
            }
            SDL_Delay(100);
        }

        // optimisation: in the foreground only the pass's own 5 ms, a new track starts without waiting 100 more
        wasForeground = Foreground;
    }
}

void CAEStreamThread::PlayTrack(unsigned int TrackID, int NextTrackID, unsigned int StartOffsetMs, char TrackFlags, bool bUserTrack, bool bUserNextTrack)
{
    m_mutex.lock();

    if (m_pStreamingChannel->GetPlayTime() == STREAM_STATUS_READY)
        m_pStreamingChannel->Stop();

    m_trackID = TrackID;
    m_nextTrackID = NextTrackID;
    m_startOffsetMs = StartOffsetMs;
    m_trackFlags = TrackFlags;
    m_bUserTrack = bUserTrack;
    m_bUserNextTrack = bUserNextTrack;

    m_bNeedService = true;

    m_mutex.unlock();
}

// decodes Ogg Vorbis or a user track, and only holds the mutex while it services
void CAEStreamThread::Service()
{
    ZoneScopedN("CAEStreamThread::Service");

    unsigned int TrackID, StartOffsetMs;
    int NextTrackID;
    char TrackFlags;
    bool bUserTrack, bUserNextTrack;
    CAEStreamingDecoder *nextTrack = NULL, *track;

    m_pStreamingChannel->UpdatePlayTime();

    if (m_bShouldStop)
    {
        m_bShouldStop = false;
        m_pStreamingChannel->Stop();
    }

    if (!m_bNeedService)
    {
        if (!m_bInvalidTrack)
        {
            m_playingTrackID = m_pStreamingChannel->GetPlayingTrackID();
            m_activeTrackID = m_pStreamingChannel->GetActiveTrackID();
            m_trackLengthMs = m_pStreamingChannel->GetLength();
        }
        return;
    }

    m_mutex.lock();

    TrackID = m_trackID;
    NextTrackID = m_nextTrackID;
    bUserTrack = m_bUserTrack;
    bUserNextTrack = m_bUserNextTrack;
    TrackFlags = m_trackFlags;
    StartOffsetMs = m_startOffsetMs;

    m_bNeedService = false;

    if (NextTrackID != -1)
    {
        if (bUserNextTrack)
            nextTrack = m_callbacks.CreateUserTrackDecoder(NextTrackID);
        else
            nextTrack = new CAEVorbisDecoder(m_pTrackLoader->GetDataStream(NextTrackID), false);

        if (nextTrack && !nextTrack->Initialise())
        {
            delete nextTrack;
            nextTrack = NULL;
        }
    }
    else
        m_pStreamingChannel->SetNextStream(NULL);

    if (NextTrackID != -1 && m_pStreamingChannel->GetPlayingTrackID() == (int32)TrackID)
    {
        if (nextTrack)
            m_pStreamingChannel->SetNextStream(nextTrack);

        m_pStreamingChannel->SetReady();
    }
    else
    {
        if (bUserTrack)
            track = m_callbacks.CreateUserTrackDecoder(TrackID);
        else
            track = new CAEVorbisDecoder(m_pTrackLoader->GetDataStream(TrackID), false);

        if (track && track->Initialise())
        {
            track->SetCursor(StartOffsetMs % track->GetStreamLengthMs());

            if (nextTrack)
                m_pStreamingChannel->SetNextStream(nextTrack);
            else
                m_pStreamingChannel->SetNextStream(NULL);

            m_pStreamingChannel->PrepareStream(track, TrackFlags, true);
            m_bInvalidTrack = false;
        }
        else
        {
            delete track;
            m_pStreamingChannel->SetNextStream(NULL);

            if (nextTrack)
            {
                m_pStreamingChannel->PrepareStream(nextTrack, TrackFlags, true);
                m_bInvalidTrack = false;
            }
            else
                m_bInvalidTrack = true;
        }
    }

    if (!m_bInvalidTrack)
    {
        m_playingTrackID = m_pStreamingChannel->GetPlayingTrackID();
        m_activeTrackID = m_pStreamingChannel->GetActiveTrackID();
        m_trackLengthMs = m_pStreamingChannel->GetLength();
    }
    else
    {
        if (NextTrackID == -1)
        {
            m_playingTrackID = TrackID;
            m_activeTrackID = TrackID;
        }
        else
        {
            m_playingTrackID = NextTrackID;
            m_activeTrackID = NextTrackID;
        }
    }

    m_mutex.unlock();
}

long int CAEStreamThread::GetTrackPlayTime()
{
    if (!m_bInvalidTrack)
        return m_pStreamingChannel->GetPlayTime();
    return STREAM_STATUS_NO_TRACK;
}

int CAEStreamThread::GetTrackLengthMs()
{
    return m_trackLengthMs;
}

int CAEStreamThread::GetActiveTrackID()
{
    return m_activeTrackID;
}

int CAEStreamThread::GetPlayingTrackID()
{
    return m_playingTrackID;
}

void CAEStreamThread::StopTrack()
{
    m_bShouldStop = true;
}
