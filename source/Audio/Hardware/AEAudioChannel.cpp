#include "AEAudioChannel.h"

#include "../../Core/Maths/Vector.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESmoothFadeThread.h"

#include <stdlib.h>

// a channel of the mixer (AEAudioMixer.h), in place of the original's DirectSound buffer

std::atomic<int> g_numSoundChannelsUsed;

CAEAudioChannel::CAEAudioChannel(uint16 channelID, uint32 frequency, uint16 bitsPerSample)
{
    m_dwBufferStatus = 0;
    m_WaveFormat.wBitsPerSample = bitsPerSample;
    m_frequency = frequency;
    m_WaveFormat.nBlockAlign = 2;
    m_WaveFormat.nChannels = 1;
    m_WaveFormat.nSamplesPerSec = frequency;
    m_originalFrequency = frequency;
    m_WaveFormat.nAvgBytesPerSec = (bitsPerSample >> 3) * frequency;
    m_fVol = AE_VOLUME_SILENT;

    m_pSoundBuffer = NULL;

    m_bPaused = false;
    m_bLooping = false;
    m_bShouldStop = false;
}

CAEAudioChannel::~CAEAudioChannel()
{
    ReleaseBuffer();
}

void CAEAudioChannel::ReleaseBuffer()
{
    if (m_pSoundBuffer)
    {
        g_numSoundChannelsUsed--;
        m_pSoundBuffer->Release();
    }
    m_pSoundBuffer = NULL;
}

void CAEAudioChannel::SetVolume(float fVolume)
{
    if (m_pSoundBuffer)
    {
        if (IsBufferPlaying() && abs((int)(fVolume - m_fVol)) > 60.0f)
        {
            if (fVolume > m_fVol)
            {
                if (!AESmoothFadeThread.RequestFade(m_pSoundBuffer, fVolume, -2, false))
                    AESmoothFadeThread.SetBufferVolume(m_pSoundBuffer, fVolume);
            }
            else
            {
                if (!AESmoothFadeThread.RequestFade(m_pSoundBuffer, fVolume, -1, false))
                    AESmoothFadeThread.SetBufferVolume(m_pSoundBuffer, fVolume);
            }
        }
        else
        {
            AESmoothFadeThread.SetBufferVolume(m_pSoundBuffer, fVolume);
        }

        m_fVol = fVolume;
    }
}

void CAEAudioChannel::UpdateEnvironmentWithSoundType(bool bReverb)
{
    if (m_pSoundBuffer)
        m_pSoundBuffer->SetReverbSend(bReverb);
}

void CAEAudioChannel::SetLowPass(float gain, float gainHF)
{
    if (m_pSoundBuffer)
        m_pSoundBuffer->SetLowPass(gain, gainHF);
}

void CAEAudioChannel::SetRadius(float radius)
{
    if (m_pSoundBuffer)
        m_pSoundBuffer->SetRadius(radius);
}

void CAEAudioChannel::SetPosition(CVector* pPosition)
{
    if (m_pSoundBuffer)
        m_pSoundBuffer->SetPosition(pPosition->x, pPosition->y, pPosition->z);
}

float CAEAudioChannel::GetVolume()
{
    return m_fVol;
}

bool CAEAudioChannel::IsBufferPlaying()
{
    return m_dwBufferStatus & AE_BUFFER_STATUS_PLAYING;
}

uint32 CAEAudioChannel::GetCurrentPlaybackPosition()
{
    uint32 dwPosition = 0;

    if (m_pSoundBuffer)
        dwPosition = m_pSoundBuffer->GetCurrentPosition();

    return dwPosition;
}

int16 CAEAudioChannel::ConvertFromBytesToMS(uint32 dwBytes)
{
    int32 ReturnVal = -1;

    ReturnVal = CAEAudioUtility::ConvertFromBytesToMS(dwBytes, m_WaveFormat.nSamplesPerSec, m_WaveFormat.nChannels);

    return ReturnVal;
}

int32 CAEAudioChannel::ConvertFromMsToBytes(uint32 dwMs)
{
    return CAEAudioUtility::ConvertFromMSToBytes(dwMs, m_WaveFormat.nSamplesPerSec, m_WaveFormat.nChannels);
}

void CAEAudioChannel::SetFrequencyScalingFactor(float fScalingFactor)
{
    if (fScalingFactor == 0.0f)
    {
        if (m_pSoundBuffer && !m_bPaused && IsBufferPlaying())
        {
            if (!AESmoothFadeThread.RequestFade(m_pSoundBuffer, AE_VOLUME_SILENT, -1, true))
                m_pSoundBuffer->Stop();
        }

        m_bPaused = true;
    }
    else
    {
        SetFrequency(m_originalFrequency * fScalingFactor);

        if (m_bPaused)
        {
            if (m_pSoundBuffer)
            {
                // a pause's fade still running would stop the buffer after it plays again, leaving it silent
                AESmoothFadeThread.CancelFade(m_pSoundBuffer);

                uint32 dwPosition = m_pSoundBuffer->GetCurrentPosition();
                bool bFadeIn = dwPosition > 0;

                if (bFadeIn)
                    m_pSoundBuffer->SetVolume(AE_BUFFER_VOLUME_MIN);

                m_pSoundBuffer->Play(m_bLooping != 0);

                if (bFadeIn && !AESmoothFadeThread.RequestFade(m_pSoundBuffer, m_fVol, -2, false))
                    m_pSoundBuffer->SetVolume((int32)(m_fVol * 100.0f));
            }

            m_bPaused = false;
        }
    }
}

void CAEAudioChannel::SetFrequency(uint32 frequency)
{
    if (m_frequency != frequency)
    {
        m_frequency = frequency;

        if (m_pSoundBuffer)
            m_pSoundBuffer->SetFrequency(frequency);
    }
}

void CAEAudioChannel::SetOriginalFrequency(uint32 frequency)
{
    SetFrequency(frequency);

    m_originalFrequency = frequency;
}

void CAEAudioChannel::UpdateStatus()
{
    m_dwBufferStatus = m_pSoundBuffer->GetStatus();
}
