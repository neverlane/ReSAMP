#include "AEStreamingChannel.h"

#include "AEAudioUtility.h"
#include "AESmoothFadeThread.h"
#include "AEStreamingDecoder.h"

#include <tracy/Tracy.hpp>

#include <string.h>

// the only bit of the track flags this code tests
#define STREAM_FLAG_LOOP 0x1

// the DirectSound buffer is the mixer's here (AEAudioMixer.h)

// the two parametric EQ bands of each BassEQMode, in order of the effects SetFX adds
tAEParamEq aBassEqParams[3][2] = {
    {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {{80.0f, 30.0f, 4.0f}, {180.0f, 30.0f, 1.5f}},
    {{80.0f, 36.0f, -15.0f}, {80.0f, 36.0f, -15.0f}},
};

CAEStreamingChannel::CAEStreamingChannel(uint16 channelID) :
    CAEAudioChannel(channelID, 48000, 16), m_bLoopTrack(false), m_pReadBuffer(NULL), m_pNextStream(NULL), m_pCurrentStream(NULL), m_bNeedSwitch(false),
    m_trackStatus(STREAM_STATUS_STOPPED), m_bInitialised(false), m_bSilenced(false), m_bNeedToFinish(false), m_bEQEnabled(false), m_lStreamTime(0), m_lastSlot(0),
    m_fEQScaleFactor(1.0f), m_lStoppingFrameCount(0), m_lastWrittenSlot(0)
{}

CAEStreamingChannel::~CAEStreamingChannel()
{
    Stop();

    // not counted in g_numSoundChannelsUsed, so not ReleaseBuffer's
    if (m_pSoundBuffer)
        m_pSoundBuffer->Release();
    m_pSoundBuffer = NULL;

    if (m_pCurrentStream)
    {
        delete m_pCurrentStream;
        m_pCurrentStream = NULL;
    }
    if (m_pNextStream)
    {
        delete m_pNextStream;
        m_pNextStream = NULL;
    }
}

long CAEStreamingChannel::GetLength()
{
    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (!m_pCurrentStream)
        return -1;
    return m_pCurrentStream->GetStreamLengthMs();
}

long CAEStreamingChannel::UpdatePlayTime()
{
    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (m_trackStatus != STREAM_STATUS_PLAYING && m_trackStatus != STREAM_STATUS_STARTING)
    {
        m_lPlayTime = m_trackStatus;
        return m_lPlayTime;
    }

    if (CAEAudioUtility::GetCurrentTimeInMilliseconds() - m_timeLastUpdate < 1000)
        return GetPlayTime();

    uint32 playPos = m_pSoundBuffer->GetCurrentPosition();

    float streamTime = (float)m_lStreamTime;
    char lastSlot = m_lastWrittenSlot;
    float readBufSizeMs = 393216.0f / ((float)m_frequency * 0.004f);
    float bufCurTime = (float)playPos / ((float)m_frequency * 0.004f);
    char playSlot = (char)(playPos / 0x60000);

    if (playSlot == 0)
    {
        if (lastSlot == 0)
            m_lPlayTime = (long)(streamTime - readBufSizeMs + bufCurTime);
        else
            m_lPlayTime = (long)(bufCurTime + streamTime);
    }
    else
    {
        if (lastSlot == 1)
            m_lPlayTime = (long)(streamTime - readBufSizeMs + (bufCurTime - readBufSizeMs));
        else
            m_lPlayTime = (long)(bufCurTime - readBufSizeMs + streamTime);
    }

    if (m_lPlayTime >= readBufSizeMs)
        m_lPlayTime = (long)(m_lPlayTime - readBufSizeMs);

    m_lPlayTime = m_lPlayTime > 0 ? m_lPlayTime : 0;
    m_timeLastUpdate = CAEAudioUtility::GetCurrentTimeInMilliseconds();
    return m_lPlayTime < 0 ? 0 : m_lPlayTime;
}

// within a second of the last update, the play time moves on by the clock rather than being read again
long CAEStreamingChannel::GetPlayTime()
{
    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (m_trackStatus == STREAM_STATUS_STARTING || m_trackStatus == STREAM_STATUS_PLAYING)
    {
        if (CAEAudioUtility::GetCurrentTimeInMilliseconds() - m_timeLastUpdate < 1000)
            return m_lPlayTime + (long)(CAEAudioUtility::GetCurrentTimeInMilliseconds() - m_timeLastUpdate);
        return UpdatePlayTime();
    }
    return m_trackStatus;
}

int CAEStreamingChannel::GetActiveTrackID()
{
    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (m_pCurrentStream)
        return m_pCurrentStream->GetStreamID();
    return -1;
}

int CAEStreamingChannel::GetPlayingTrackID()
{
    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (m_pCurrentStream &&
        (m_trackStatus == STREAM_STATUS_PLAYING || m_trackStatus == STREAM_STATUS_STARVED || m_trackStatus == STREAM_STATUS_STARTING || m_trackStatus == STREAM_STATUS_STOPPING))
        return m_pCurrentStream->GetStreamID();
    return -1;
}

void CAEStreamingChannel::Stop(bool bUpdateState)
{
    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (!AESmoothFadeThread.RequestFade(m_pSoundBuffer, AE_VOLUME_SILENT, 35, true))
        m_pSoundBuffer->Stop();

    if (bUpdateState)
    {
        m_trackStatus = STREAM_STATUS_STOPPING;
        m_lStoppingFrameCount = 0;
    }
}

// the original stops a playing buffer around SetFX, which DirectSound needs: the mixer's eq changes while it plays
bool CAEStreamingChannel::InitialiseEQ()
{
    if (m_bEQEnabled)
        return true;

    if (!m_pSoundBuffer)
        return false;

    m_pSoundBuffer->SetEQ(true, aBassEqParams[BASS_EQ_NORMAL]);

    m_bEQEnabled = true;
    return true;
}

void CAEStreamingChannel::RemoveEQ()
{
    m_pSoundBuffer->SetEQ(false, NULL);

    m_bEQEnabled = false;
}

bool CAEStreamingChannel::Initialise()
{
    bool ret = false;

    m_WaveFormat.nChannels = 2;
    m_WaveFormat.wBitsPerSample = 16;
    m_WaveFormat.nSamplesPerSec = 48000;
    m_WaveFormat.nAvgBytesPerSec = 192000;
    m_WaveFormat.nBlockAlign = 4;

    m_pSoundBuffer = CAESoundBuffer::Create(0xc0000, m_WaveFormat, false);
    if (m_pSoundBuffer)
    {
        ret = true;
        m_bInitialised = true;
        SetOriginalFrequency(m_WaveFormat.nSamplesPerSec);
        m_pReadBuffer = m_ReadBuffer;
        m_bLooping = true;
    }

    return ret;
}

int CAEStreamingChannel::PrepareStream(CAEStreamingDecoder* stream, int8 SoundFlags, bool bNeedStop)
{
    ZoneScopedN("CAEStreamingChannel::PrepareStream");

    if (stream == NULL || m_pSoundBuffer == NULL)
        return -1;

    {
        std::lock_guard<std::recursive_mutex> lock(m_Mutex);
        if (bNeedStop)
        {
            if (m_trackStatus == STREAM_STATUS_PLAYING || m_trackStatus == STREAM_STATUS_STARVED || m_trackStatus == STREAM_STATUS_STARTING)
            {
                if (!AESmoothFadeThread.RequestFade(m_pSoundBuffer, AE_VOLUME_SILENT, 35, true))
                    m_pSoundBuffer->Stop();
            }
            m_trackStatus = STREAM_STATUS_STOPPED;
        }

        if (m_pCurrentStream)
        {
            delete m_pCurrentStream;
            m_pCurrentStream = NULL;
        }
        m_pCurrentStream = stream;

        m_bLoopTrack = SoundFlags & STREAM_FLAG_LOOP;
    }

    // the whole buffer, decoded into the read buffer and then written under the mixer's lock
    void* pAudio = m_ReadBuffer;
    uint32 dwBytes = m_pSoundBuffer->GetSize();
    {
        unsigned long read = FillBuffer(pAudio, dwBytes);
        if (read != dwBytes)
        {
            memset((char*)pAudio + read, 0, dwBytes - read);
            m_bNeedToFinish = true;
        }
        else
            m_bNeedToFinish = false;

        m_pSoundBuffer->Write(0, pAudio, dwBytes);
    }

    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (m_trackStatus != STREAM_STATUS_PLAYING && m_trackStatus != STREAM_STATUS_STARTING && m_trackStatus != STREAM_STATUS_PAUSED)
        m_trackStatus = STREAM_STATUS_READY;

    m_lastSlot = 0;

    SetOriginalFrequency(m_pCurrentStream->GetSampleRate());

    m_bSilenced = false;
    m_bNeedSwitch = false;
    m_bShouldStop = false;

    m_pSoundBuffer->SetCurrentPosition(0);

    return 0;
}

void CAEStreamingChannel::Play(int16 StartOffsetMs, int8 SoundFlags, float freqFac)
{
    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (m_pCurrentStream && m_pSoundBuffer)
    {
        SetOriginalFrequency(m_pCurrentStream->GetSampleRate());

        if (m_trackStatus != STREAM_STATUS_PAUSED)
            m_bLoopTrack = SoundFlags & STREAM_FLAG_LOOP;

        if (m_trackStatus == STREAM_STATUS_STOPPING)
        {
            AESmoothFadeThread.CancelFade(m_pSoundBuffer);
            m_pSoundBuffer->Stop();
            m_trackStatus = STREAM_STATUS_STOPPED;
        }

        m_trackStatus = STREAM_STATUS_STARTING;

        m_pSoundBuffer->SetVolume((int32)(m_fVol * 100.0f));
        m_pSoundBuffer->Play(true);
    }
}

int CAEStreamingChannel::SetNextStream(CAEStreamingDecoder* stream)
{
    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (m_pNextStream)
    {
        delete m_pNextStream;
        m_pNextStream = NULL;
    }
    m_pNextStream = stream;
    return 0;
}

unsigned long CAEStreamingChannel::FillBuffer(void* pBuf, unsigned long dwSize)
{
    ZoneScopedN("CAEStreamingChannel::FillBuffer");

    unsigned long read = m_pCurrentStream->FillBuffer(pBuf, dwSize);

    if (read < dwSize)
    {
        if (m_bLoopTrack)
        {
            while (read < dwSize)
            {
                m_pCurrentStream->SetCursor(1);
                read += m_pCurrentStream->FillBuffer(((uint8*)pBuf + read), dwSize - read);
            }
        }
        else if (m_pNextStream)
        {
            if (m_pCurrentStream->GetSampleRate() == m_pNextStream->GetSampleRate())
            {
                {
                    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
                    delete m_pCurrentStream;
                    m_pCurrentStream = m_pNextStream;
                    m_pNextStream = NULL;
                }
                read += m_pCurrentStream->FillBuffer(((uint8*)pBuf + read), dwSize - read);
            }
            else
            {
                memset(((uint8*)pBuf + read), 0, dwSize - read);
                read = dwSize;
                m_bSilenced = true;
            }
        }
        else
        {
            std::lock_guard<std::recursive_mutex> lock(m_Mutex);
            m_trackStatus = STREAM_STATUS_STARVED;
        }
    }

    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (m_pCurrentStream)
        m_lStreamTime = m_pCurrentStream->GetStreamPlayTimeMs();

    return read;
}

void CAEStreamingChannel::SetBassEQ(int8 mode, float fScalingFactor)
{
    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (mode == BASS_EQ_NORMAL)
    {
        if (m_bEQEnabled)
            RemoveEQ();
        return;
    }

    if (!m_bEQEnabled && !InitialiseEQ())
        return;

    tAEParamEq params[2];
    for (int i = 0; i < 2; i++)
    {
        params[i] = aBassEqParams[mode][i];
        params[i].fGain *= fScalingFactor;
    }
    m_pSoundBuffer->SetEQ(true, params);
}

void CAEStreamingChannel::SetReady()
{
    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (m_trackStatus == STREAM_STATUS_STOPPING)
    {
        AESmoothFadeThread.CancelFade(m_pSoundBuffer);
        m_pSoundBuffer->Stop();
        m_trackStatus = STREAM_STATUS_STOPPED;
    }
    if (m_trackStatus == STREAM_STATUS_STOPPED && m_pCurrentStream)
        m_trackStatus = STREAM_STATUS_READY;
}

// no test for STREAM_STATUS_PAUSED
bool CAEStreamingChannel::IsSoundPlaying()
{
    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (m_trackStatus == STREAM_STATUS_PLAYING || m_trackStatus == STREAM_STATUS_STARVED || m_trackStatus == STREAM_STATUS_STOPPING || m_trackStatus == STREAM_STATUS_STARTING)
        return true;
    return false;
}

void CAEStreamingChannel::SetFrequencyScalingFactor(float fScalingFactor)
{
    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (fScalingFactor == 0.0f)
    {
        if (m_pSoundBuffer && m_trackStatus != STREAM_STATUS_PAUSED && IsBufferPlaying())
        {
            if (!AESmoothFadeThread.RequestFade(m_pSoundBuffer, AE_VOLUME_SILENT, 35, true))
                m_pSoundBuffer->Stop();
            m_trackStatus = STREAM_STATUS_PAUSED;
        }
    }
    else
    {
        SetFrequency(m_originalFrequency * fScalingFactor);

        if (m_trackStatus == STREAM_STATUS_PAUSED)
        {
            if (m_pSoundBuffer)
            {
                // a pause's fade still running would stop the buffer after it plays again, leaving it silent
                AESmoothFadeThread.CancelFade(m_pSoundBuffer);
                m_pSoundBuffer->SetVolume(AE_BUFFER_VOLUME_MIN);
                m_pSoundBuffer->Play(m_bLooping != 0);
                if (!AESmoothFadeThread.RequestFade(m_pSoundBuffer, m_fVol, 35, false))
                    m_pSoundBuffer->SetVolume((int32)(m_fVol * 100.0f));
            }
            m_trackStatus = STREAM_STATUS_STARTING;
        }
    }
}

void CAEStreamingChannel::Pause()
{
    std::lock_guard<std::recursive_mutex> lock(m_Mutex);
    if (m_pSoundBuffer && IsBufferPlaying())
    {
        if (!AESmoothFadeThread.RequestFade(m_pSoundBuffer, AE_VOLUME_SILENT, 35, true))
            m_pSoundBuffer->Stop();
        m_trackStatus = STREAM_STATUS_PAUSED;
    }
}

void CAEStreamingChannel::Service()
{
    ZoneScopedN("CAEStreamingChannel::Service");

    unsigned long read = 0;
    std::unique_lock<std::recursive_mutex> lock(m_Mutex);

    UpdateStatus();

    if (m_dwBufferStatus & AE_BUFFER_STATUS_PLAYING)
    {
        if (m_trackStatus == STREAM_STATUS_STARTING)
            m_trackStatus = STREAM_STATUS_PLAYING;
        else if (m_trackStatus != STREAM_STATUS_PLAYING && m_trackStatus != STREAM_STATUS_STARVED)
        {
            if (m_trackStatus == STREAM_STATUS_STOPPING)
            {
                if (++m_lStoppingFrameCount > 6)
                    m_pSoundBuffer->Stop();
            }
            else
            {
                m_lStoppingFrameCount = 0;
                if (m_trackStatus != STREAM_STATUS_READY && m_trackStatus == STREAM_STATUS_STOPPED)
                    m_pSoundBuffer->Stop();
            }
        }
    }
    else if (m_trackStatus == STREAM_STATUS_STOPPING)
        m_trackStatus = STREAM_STATUS_STOPPED;

    if (m_trackStatus == STREAM_STATUS_PLAYING && !m_dwBufferStatus)
        m_trackStatus = STREAM_STATUS_PAUSED;

    if (m_trackStatus != STREAM_STATUS_PLAYING && m_trackStatus != STREAM_STATUS_STARVED && m_trackStatus != STREAM_STATUS_PAUSED)
        return;

    if (m_pCurrentStream->GetSampleRate() != m_originalFrequency)
        SetOriginalFrequency(m_pCurrentStream->GetSampleRate());

    uint32 playPos = m_pSoundBuffer->GetCurrentPosition();
    uint8 playSlot = (uint8)(playPos / 0x60000);

    if (playSlot == m_lastSlot)
        return;

    bool bStarved = false;
    if (m_trackStatus == STREAM_STATUS_STARVED)
    {
        bStarved = true;
        if (m_bShouldStop)
        {
            m_pSoundBuffer->Stop();
            m_trackStatus = STREAM_STATUS_STOPPED;
            m_bShouldStop = false;
            return;
        }
        read = 0;
        m_bShouldStop = true;
    }
    if (!bStarved)
    {
        if (m_bSilenced)
        {
            read = 0;
            m_bSilenced = false;
            m_bNeedSwitch = true;
        }
        else if (m_bNeedSwitch)
        {
            CAEStreamingDecoder* tempStream = m_pNextStream;
            m_pNextStream = NULL;
            m_trackStatus = STREAM_STATUS_PAUSED;
            // stop the buffer at once instead of Stop(false)'s fade
            // (fixes the original's bug: the fade would stop the buffer after Play below starts the next track, which
            // then stays silent; the buffer only holds silence)
            AESmoothFadeThread.CancelFade(m_pSoundBuffer);
            m_pSoundBuffer->Stop();
            PrepareStream(tempStream, 0, false);
            Play(0, 0, 1.0f);
            return;
        }
        else if (!m_bNeedToFinish)
        {
            lock.unlock();
            read = FillBuffer(m_pReadBuffer, 0x60000);
            lock.lock();
            m_lastWrittenSlot = playSlot;
        }
        else
        {
            m_trackStatus = STREAM_STATUS_STARVED;
            return;
        }
    }

    // the slot's made in the read buffer, where the original makes it in the locked DirectSound buffer, and then
    // written under the mixer's lock
    {
        char* pAudio = (char*)m_pReadBuffer;
        uint32 dwBytes = 0x60000;

        memset(pAudio + read, 0, 0x60000 - read);

        m_pSoundBuffer->Write(m_lastSlot * 0x60000, pAudio, dwBytes);
    }

    m_lastSlot = playSlot;
}
