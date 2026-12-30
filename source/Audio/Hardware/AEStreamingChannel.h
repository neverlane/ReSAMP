#pragma once

#include "../../Core/_types.h"
#include "AEAudioChannel.h"

#include <mutex>

// a channel's play time when no track is playing
#define STREAM_STATUS_STARTING (-1)
#define STREAM_STATUS_READY (-2)            // a stream is prepared (PrepareStream, SetReady)
#define STREAM_STATUS_PLAYING (-3)
#define STREAM_STATUS_STARVED (-4)
#define STREAM_STATUS_STOPPING (-5)
#define STREAM_STATUS_STOPPED (-6)
#define STREAM_STATUS_PAUSED (-7)            // Pause, a zero frequency scale, a stream switch
#define STREAM_STATUS_NO_TRACK (-8)

enum BassEQMode
{
    BASS_EQ_NORMAL,
    BASS_EQ_BOOST,
    BASS_EQ_CUT,
};

class CAEStreamingDecoder;

class CAEStreamingChannel : public CAEAudioChannel
{
    bool m_bInitialised;
    bool m_bLoopTrack;
    bool m_bNeedSwitch;
    bool m_bSilenced;
    bool m_bNeedToFinish;
    bool m_bEQEnabled;
    uint8 m_lastSlot;
    char m_lastWrittenSlot;
    void* m_pReadBuffer;
    char m_ReadBuffer[0xc0000];            // two slots, the whole buffer: PrepareStream decodes into it, then writes it under the mixer's lock
    CAEStreamingDecoder* m_pCurrentStream;
    CAEStreamingDecoder* m_pNextStream;
    int m_trackStatus;
    long m_lStreamTime;
    long m_lPlayTime;
    long m_lStoppingFrameCount;
    uint64 m_timeLastUpdate;
    // no InitialiseSilence and its looping silent DirectSound buffer: the mixer's device plays all
    // the time
    float m_fEQScaleFactor;
    // the game thread's calls against the stream thread's. the stream thread alone changes the streams, and decodes
    // without it so the game thread isn't held up
    std::recursive_mutex m_Mutex;

public:
    CAEStreamingChannel(uint16 channelID);
    virtual ~CAEStreamingChannel();
    virtual void Service();
    virtual void Play(int16 StartOffsetMs, int8 SoundFlags, float freqFac);
    virtual void SetFrequencyScalingFactor(float fScalingFactor);
    virtual long GetLength();
    virtual long GetPlayTime();
    long UpdatePlayTime();
    virtual bool IsSoundPlaying();
    void Stop(bool bUpdateState);
    virtual void Stop()
    {
        Stop(true);
    }
    virtual void SynchPlayback() {}
    int GetActiveTrackID();
    int GetPlayingTrackID();
    void SetBassEQ(int8 mode, float fScalingFactor);
    unsigned int GetDataSize();
    void Pause();
    bool Initialise();
    int PrepareStream(CAEStreamingDecoder* stream, int8 SoundFlags, bool bNeedStop);
    int SetNextStream(CAEStreamingDecoder* stream);
    void SetReady();

private:
    unsigned long FillBuffer(void* pBuf, unsigned long dwSize);
    bool InitialiseEQ();
    void RemoveEQ();
};
