#include "AEStaticChannel.h"

#include "AESmoothFadeThread.h"

#include <tracy/Tracy.hpp>

#include <string.h>

// fills the mixer's buffer (AEAudioMixer.h) in place of the original's DirectSound buffer

CAEStaticChannel::CAEStaticChannel(uint16 channelID, bool bHardwareMixing, uint32 frequency, uint16 bitsPerSample) : CAEAudioChannel(channelID, frequency, bitsPerSample)
{
    m_bHardwareMixing = bHardwareMixing;
    m_bShouldPlay = false;
}

CAEStaticChannel::~CAEStaticChannel()
{
    ReleaseBuffer();
}

void CAEStaticChannel::Play(int16 StartOffsetMs, int8 SoundFlags, float freqFac)
{
    if (StartOffsetMs)
    {
        m_pSoundBuffer->SetCurrentPosition(ConvertFromMsToBytes(StartOffsetMs));
        m_bNeedFade = true;
    }
    else
        m_bNeedFade = false;

    if (freqFac == 0.0f)
        m_bPaused = true;
    else
        m_bPaused = false;
    m_bShouldPlay = true;
}

// a sound with a loop start plays from its
// start once and then loops from there, the buffer going back to it itself
bool CAEStaticChannel::SetAudioData(void* buffer, uint32 numBytes, uint16 SoundID, int16 BankSlotID, int16 loopStartOffset, uint32 SampleRate)
{
    if (!numBytes || !SampleRate)
        return false;

    ReleaseBuffer();

    m_bLooping = loopStartOffset != -1;
    m_bPaused = false;
    m_dwBufSize = numBytes;
    m_dwTotalBufferBytes = numBytes;

    m_WaveFormat.nAvgBytesPerSec = SampleRate * 2;
    m_WaveFormat.nSamplesPerSec = SampleRate;
    m_originalFrequency = SampleRate;
    m_frequency = SampleRate;
    m_WaveFormat.nChannels = 1;
    m_WaveFormat.wBitsPerSample = 16;
    m_WaveFormat.nBlockAlign = 2;
    m_pSoundBuffer = CAESoundBuffer::Create(numBytes, m_WaveFormat, true, buffer);
    if (!m_pSoundBuffer)
        return false;

    g_numSoundChannelsUsed++;

    if (m_bLooping)
        m_pSoundBuffer->SetLoopStart((uint32)loopStartOffset * 2);

    m_pSoundBuffer->SetCurrentPosition(0);

    m_fVol = -100.0f;
    m_pSoundBuffer->SetVolume(AE_BUFFER_VOLUME_MIN);

    return true;
}

bool CAEStaticChannel::IsSoundPlaying()
{
    if (!m_pSoundBuffer)
        return false;

    if (m_bPaused || m_bShouldPlay)
        return true;

    return m_dwBufferStatus & AE_BUFFER_STATUS_PLAYING;
}

long int CAEStaticChannel::GetPlayTime()
{
    if (!IsSoundPlaying())
        return -1;

    return ConvertFromBytesToMS(GetCurrentPlaybackPosition());
}

long int CAEStaticChannel::GetLength()
{
    return ConvertFromBytesToMS(m_dwBufSize);
}

void CAEStaticChannel::Stop()
{
    if (m_pSoundBuffer && (m_dwBufferStatus & AE_BUFFER_STATUS_PLAYING))
    {
        if (!AESmoothFadeThread.RequestFade(m_pSoundBuffer, -100.0f, -1, true))
            m_pSoundBuffer->Stop();
    }

    ReleaseBuffer();

    m_bPaused = false;
}

void CAEStaticChannel::SynchPlayback()
{
    if (m_pSoundBuffer && m_bShouldPlay && !m_bPaused)
    {
        if (m_bNeedFade)
        {
            m_pSoundBuffer->SetVolume(AE_BUFFER_VOLUME_MIN);
            if (!AESmoothFadeThread.RequestFade(m_pSoundBuffer, m_fVol, -2, false))
                m_pSoundBuffer->SetVolume((int32)(m_fVol * 100.0f));
        }

        m_pSoundBuffer->Play(m_bLooping != 0);
        m_bShouldPlay = false;
    }
}

void CAEStaticChannel::Service()
{
    ZoneScopedN("CAEStaticChannel::Service");

    if (m_pSoundBuffer)
    {
        UpdateStatus();

        if (!m_bPaused && !(m_dwBufferStatus & AE_BUFFER_STATUS_PLAYING))
            ReleaseBuffer();
    }
    else
        m_dwBufferStatus = 0;
}
