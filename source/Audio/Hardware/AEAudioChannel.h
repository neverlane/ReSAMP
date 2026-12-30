#pragma once

#include "../../Core/_types.h"
#include "AEAudioMixer.h"

#include <atomic>

class CVector;

extern std::atomic<int> g_numSoundChannelsUsed;

class CAEAudioChannel
{
protected:
    CAESoundBuffer* m_pSoundBuffer;            // the mixer's buffer (AEAudioMixer.h) in place of DirectSound's; a 3D buffer pans by SetPosition
    uint32 m_dwTotalBufferBytes;
    uint32 m_dwBufSize;
    float m_fVol;
    bool m_bPaused;
    uint32 m_frequency;
    uint32 m_originalFrequency;
    bool m_bLooping;
    bool m_bShouldStop;
    bool m_bShouldPlay;
    tAEWaveFormat m_WaveFormat;            // a packed WAVEFORMATEX in the original
    uint32 m_dwBufferStatus;

public:
    CAEAudioChannel(uint16 channelID, uint32 frequency, uint16 bitsPerSample);
    virtual ~CAEAudioChannel();
    virtual void Service() = 0;
    virtual bool IsSoundPlaying() = 0;
    virtual long int GetPlayTime() = 0;
    virtual long int GetLength() = 0;
    virtual void Play(int16, int8, float) = 0;
    virtual void SynchPlayback() = 0;
    virtual void Stop() = 0;
    bool IsBufferPlaying();
    void SetVolume(float fVolume);
    float GetVolume();
    void SetPosition(CVector* pPosition);
    void SetFrequency(uint32 frequency);
    void SetOriginalFrequency(uint32 frequency);
    virtual void SetFrequencyScalingFactor(float fScalingFactor);
    // whether the sound goes to the reverb, EAX's source room. SetReverbAndDepth's reverb is the mixer's own
    void UpdateEnvironmentWithSoundType(bool bReverb);
    void SetLowPass(float gain, float gainHF);
    void SetRadius(float radius);

protected:
    void UpdateStatus();
    int16 ConvertFromBytesToMS(uint32 dwBytes);
    int32 ConvertFromMsToBytes(uint32 dwMs);
    uint32 GetCurrentPlaybackPosition();            // the mixer's buffers are never lost, so RestoreBuffer and Lost are gone
    void ReleaseBuffer();
};
