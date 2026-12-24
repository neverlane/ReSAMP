#include "AEAudioHardware.h"

#include "../../Core/Exceptions.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "AEAudioChannel.h"
#include "AEAudioMixer.h"
#include "AEAudioUtility.h"
#include "AEMP3BankLoader.h"
#include "AESmoothFadeThread.h"
#include "AEStaticChannel.h"
#include "AEStreamingChannel.h"
#include "AETrackLoader.h"

#include <tracy/Tracy.hpp>

#include <string.h>

CAEAudioHardware AEAudioHardware;
CAESmoothFadeThread AESmoothFadeThread;

int16 CAEAudioHardware::AllocateChannels(uint16 NumChannels)
{
    int ChannelsAllocated;

    // an early return when there aren't enough channels
    if (NumChannels > m_nAvailableChannels || NumChannels < 1)
        return -1;

    for (int Channel = 0; Channel < 64;)
    {
        ChannelsAllocated = m_ClientChannelAllocationList[Channel];
        if (ChannelsAllocated <= 0)
        {
            m_ClientChannelAllocationList[Channel] = NumChannels;
            m_nAvailableChannels -= NumChannels;
            return Channel;
        }
        Channel += ChannelsAllocated;
    }

    return -1;
}

CAEAudioHardware::CAEAudioHardware()
{
    for (int i = 0; i < 64; i++)
    {
        m_ClientChannelAllocationList[i] = 0;
        m_fRequestedChannelVolumeList[i] = -1000.0f;
        m_nRequestedChannelSoundFlagsList[i] = 0;
    }

    for (int i = 0; i < 300; i++)
    {
        m_VirtualChannelSettings.BankSlotIDs[i] = -1;
        m_VirtualChannelSettings.SoundIDs[i] = -1;
    }

    m_fMusicMasterScalingFactor = 1.0f;
    m_fEffectsMasterScalingFactor = 1.0f;
    m_fMusicFaderScalingFactor = 1.0f;
    m_fEffectsFaderScalingFactor = 1.0f;
    m_fStreamFaderScalingFactor = 1.0f;
    m_fNonStreamFaderScalingFactor = 1.0f;

    m_nAvailableChannels = 0;

    m_bEffectsLoadingDisabled = false;
    m_bInitialised = false;
}

void CAEAudioHardware::Terminate()
{
    m_bInitialised = false;

    m_streamThread.Stop();
    AESmoothFadeThread.Stop();

    m_streamThread.WaitForExit();
    AESmoothFadeThread.WaitForExit();

    for (uint32 i = 0; i < 64; i++)
    {
        if (m_pPhysicalAudioChannels[i])
        {
            delete m_pPhysicalAudioChannels[i];
            m_pPhysicalAudioChannels[i] = NULL;
        }
    }

    if (m_pBankLoader)
    {
        delete m_pBankLoader;
        m_pBankLoader = NULL;
    }
    if (m_pTrackLoader)
    {
        delete m_pTrackLoader;
        m_pTrackLoader = NULL;
    }

    AEAudioMixer.Shutdown();
}

void CAEAudioHardware::Service()
{
    ZoneScopedN("CAEAudioHardware::Service");

    AEAudioMixer.Service();

    // the original commits the 3D listener's deferred settings here: the mixer's positions apply at once
    RescaleChannelVolumes();

    for (int i = 1; i < m_nNumAudioChannels; i++)
        m_pPhysicalAudioChannels[i]->SynchPlayback();

    for (int i = 1; i < m_nNumAudioChannels; i++)
        m_pPhysicalAudioChannels[i]->Service();

    m_pBankLoader->UpdateVirtualChannels(&m_VirtualChannelSettings, m_VirtualChannelSoundLengths, m_VirtualChannelLoopTimes);
    m_pBankLoader->readAudioStreams();
}

void CAEAudioHardware::PlaySound(int16 ClientHandle, uint16 Channel, uint16 SoundID, uint16 BankSlotID, int16 StartOffsetMs, int16 SoundFlags, float FrequencyFac)
{
    ZoneScopedN("CAEAudioHardware::PlaySound");

    uint32 numBytes;
    uint16 freq, channel;
    void* buf;
    int loopStartOffset;
    long int SoundLengthMs;

    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
    {
        buf = m_pBankLoader->GetSoundBuffer(SoundID, BankSlotID, &numBytes, &freq);
        if (buf)
        {
            loopStartOffset = m_pBankLoader->GetLoopOffset(SoundID, BankSlotID);

            channel = ClientHandle + Channel;

            if (channel < 64)
            {
                if (((CAEStaticChannel*)m_pPhysicalAudioChannels[channel])->SetAudioData(buf, numBytes, SoundID, BankSlotID, loopStartOffset, freq))
                {
                    if (StartOffsetMs < 0)
                        StartOffsetMs = 0;

                    SoundLengthMs = m_pPhysicalAudioChannels[channel]->GetLength();

                    if ((SoundFlags & AE_CHANNEL_START_PERCENTAGE) && StartOffsetMs > 0)
                        StartOffsetMs = (int16)CMaths::Floor(SoundLengthMs * (StartOffsetMs / 100.0f));

                    if (StartOffsetMs > SoundLengthMs)
                        StartOffsetMs = SoundLengthMs;

                    m_pPhysicalAudioChannels[channel]->UpdateEnvironmentWithSoundType(!(SoundFlags & AE_CHANNEL_FRONT_END_UNPAUSABLE));
                    m_pPhysicalAudioChannels[channel]->Play(StartOffsetMs, SoundFlags, FrequencyFac);

                    m_nRequestedChannelSoundFlagsList[ClientHandle + Channel] = SoundFlags;
                }
            }
        }
    }
}

uint16 CAEAudioHardware::GetNumAvailableChannels()
{
    return m_nAvailableChannels;
}

void CAEAudioHardware::GetChannelPlayTimes(int16 ClientHandle, int16* pPlayTimes)
{
    uint32 firstChannel = ClientHandle;
    uint32 numChannels = m_ClientChannelAllocationList[ClientHandle];
    uint32 idx = 0;

    if (pPlayTimes)
    {
        for (uint32 i = firstChannel; i < firstChannel + numChannels; i++)
            pPlayTimes[idx++] = (uint16)m_pPhysicalAudioChannels[i]->GetPlayTime();
    }
}

void CAEAudioHardware::SetChannelVolume(int16 ClientHandle, uint16 Channel, float fVolume, bool bInvertPhase)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
        m_fRequestedChannelVolumeList[ClientHandle + Channel] = fVolume;
}

void CAEAudioHardware::LoadSoundBank(uint16 BankID, int16 BankSlotID)
{
    ZoneScopedN("CAEAudioHardware::LoadSoundBank");

    if (!m_bEffectsLoadingDisabled)
        m_pBankLoader->LoadSoundBank(BankID, BankSlotID);
}

void CAEAudioHardware::ReloadModBanks(void (*pStopSounds)(int16 BankSlotID))
{
    if (m_pBankLoader)
        m_pBankLoader->ReloadModBanks(pStopSounds);
}

bool CAEAudioHardware::IsSoundBankLoaded(uint16 BankID, int16 BankSlotID)
{
    return m_pBankLoader->IsSoundBankLoaded(BankID, BankSlotID);
}

uint8 CAEAudioHardware::GetSoundBankLoadingStatus(uint16 BankID, int16 BankSlotID)
{
    return m_pBankLoader->GetSoundBankLoadingStatus(BankID, BankSlotID);
}

void CAEAudioHardware::StopSound(int16 ClientHandle, uint16 Channel)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
    {
        if (m_pPhysicalAudioChannels[ClientHandle + Channel])
            m_pPhysicalAudioChannels[ClientHandle + Channel]->Stop();
    }
}

void CAEAudioHardware::SetChannelPosition(int16 ClientHandle, uint16 Channel, CVector* pPosition, bool bForceFront)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
    {
        if (m_pPhysicalAudioChannels[ClientHandle + Channel])
            m_pPhysicalAudioChannels[ClientHandle + Channel]->SetPosition(pPosition);
    }
}

void CAEAudioHardware::SetChannelLowPass(int16 ClientHandle, uint16 Channel, float gain, float gainHF)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
    {
        if (m_pPhysicalAudioChannels[ClientHandle + Channel])
            m_pPhysicalAudioChannels[ClientHandle + Channel]->SetLowPass(gain, gainHF);
    }
}

void CAEAudioHardware::SetChannelRadius(int16 ClientHandle, uint16 Channel, float radius)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
    {
        if (m_pPhysicalAudioChannels[ClientHandle + Channel])
            m_pPhysicalAudioChannels[ClientHandle + Channel]->SetRadius(radius);
    }
}

void CAEAudioHardware::SetChannelFrequencyScalingFactor(int16 ClientHandle, uint16 Channel, float fScalingFactor)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
        m_fRequestedChannelFrequencyScalingFactors[ClientHandle + Channel] = fScalingFactor;
}

// hdr: the loudest sound sets the top, the others are pushed down under it. The original's 1.2 and 0.5 db a frame were at 30
// fps, the release is per second now
static const float DUCKING_RELEASE = 36.0f;
static const float SMOOTH_DUCKING_RELEASE = 15.0f;
static const float FRONTEND_DUCKING_RELEASE = 36.0f;
static const uint32 DUCKING_HOLD_MS = 0;
static const uint32 DUCKING_MAX_STEP_MS = 100;

void CAEAudioHardware::RescaleChannelVolumes()
{
    ZoneScopedN("CAEAudioHardware::RescaleChannelVolumes");

    uint32 now = CTimer::GetCurrentTimeInMilleseconds();
    float elapsed = CMaths::Min(now - m_nLastRescaleTime, DUCKING_MAX_STEP_MS) / 1000.0f;
    m_nLastRescaleTime = now;

    bool bLoudestIsSmoothDucking = false, bLoudestFrontendIsSmoothDucking = false;
    int16 SoundLengthMs;
    int Channel;
    float fLoudest = 0.0f, fLoudestFrontend = 0.0f, fTotalCompressableVolume = 0.0f;
    float fTotalUncompressableVolume = 0.0f, fCompressedHardwareScalingFactor;
    float fCompressionContribution;

    for (Channel = 0; Channel < m_nNumAudioChannels; Channel++)
    {
        if (m_pPhysicalAudioChannels[Channel] && m_pPhysicalAudioChannels[Channel]->GetPlayTime() != -1)
        {
            if (m_fRequestedChannelVolumeList[Channel] > fLoudest)
            {
                fLoudest = m_fRequestedChannelVolumeList[Channel];
                bLoudestIsSmoothDucking = (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_SMOOTH_DUCKING) != 0;
            }

            if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_FRONT_END)
            {
                if (m_fRequestedChannelVolumeList[Channel] > fLoudestFrontend)
                {
                    fLoudestFrontend = m_fRequestedChannelVolumeList[Channel];
                    bLoudestFrontendIsSmoothDucking = (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_SMOOTH_DUCKING) != 0;
                }
            }
        }
        else
            m_fRequestedChannelVolumeList[Channel] = AE_VOLUME_SILENT;
    }

    if (fLoudest >= m_fLoudestOverallSoundVolumeLastFrame)
        m_nLoudestOverallSoundPeakTime = now;
    else if (now - m_nLoudestOverallSoundPeakTime < DUCKING_HOLD_MS)
    {
        fLoudest = m_fLoudestOverallSoundVolumeLastFrame;
        bLoudestIsSmoothDucking = m_bLoudestOverallSoundWasSmoothDucking;
    }
    else if (m_bLoudestOverallSoundWasSmoothDucking)
    {
        if (m_fLoudestOverallSoundVolumeLastFrame - SMOOTH_DUCKING_RELEASE * elapsed > fLoudest)
        {
            fLoudest = m_fLoudestOverallSoundVolumeLastFrame - SMOOTH_DUCKING_RELEASE * elapsed;
            bLoudestIsSmoothDucking = true;
        }
    }
    else
        fLoudest = CMaths::Max(m_fLoudestOverallSoundVolumeLastFrame - DUCKING_RELEASE * elapsed, fLoudest);

    if (fLoudestFrontend < m_fLoudestFrontendSoundVolumeLastFrame)
    {
        if (m_bLoudestFrontendSoundWasSmoothDucking)
        {
            if (m_fLoudestFrontendSoundVolumeLastFrame - SMOOTH_DUCKING_RELEASE * elapsed > fLoudestFrontend)
            {
                fLoudestFrontend = m_fLoudestFrontendSoundVolumeLastFrame - SMOOTH_DUCKING_RELEASE * elapsed;
                bLoudestFrontendIsSmoothDucking = true;
            }
        }
        else
            fLoudestFrontend = MAX(m_fLoudestFrontendSoundVolumeLastFrame - FRONTEND_DUCKING_RELEASE * elapsed, fLoudestFrontend);
    }

    for (Channel = 0; Channel < m_nNumAudioChannels; Channel++)
    {
        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_UNDUCKABLE)
        {
            m_fRequestedChannelVolumeList[Channel] = MIN(m_fRequestedChannelVolumeList[Channel], 0.0f);
        }
        else
        {
            if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_FRONT_END)
                m_fRequestedChannelVolumeList[Channel] -= fLoudestFrontend;
            else
                m_fRequestedChannelVolumeList[Channel] -= fLoudest;
        }

        m_fLinearChannelVolumeList[Channel] = CMaths::Pow(10.0f, m_fRequestedChannelVolumeList[Channel] / 20.0f);

        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_UNCOMPRESSABLE)
            fTotalUncompressableVolume += m_fLinearChannelVolumeList[Channel];
        else if ((m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_ROLLED_OFF) && m_pPhysicalAudioChannels[Channel] && m_pPhysicalAudioChannels[Channel]->GetPlayTime() >= 0)
        {
            SoundLengthMs = (int16)(m_pPhysicalAudioChannels[Channel]->GetLength());
            fCompressionContribution = m_fLinearChannelVolumeList[Channel] * (float)(SoundLengthMs - m_pPhysicalAudioChannels[Channel]->GetPlayTime()) / (float)SoundLengthMs;
            if (fCompressionContribution < 0.0f)
                fCompressionContribution = 0.0f;
            else if (fCompressionContribution > m_fLinearChannelVolumeList[Channel])
                fCompressionContribution = m_fLinearChannelVolumeList[Channel];
            fTotalCompressableVolume += fCompressionContribution;
        }
        else
            fTotalCompressableVolume += m_fLinearChannelVolumeList[Channel];
    }

    m_fLoudestFrontendSoundVolumeLastFrame = fLoudestFrontend;
    m_fLoudestOverallSoundVolumeLastFrame = fLoudest;
    m_bLoudestFrontendSoundWasSmoothDucking = bLoudestFrontendIsSmoothDucking;
    m_bLoudestOverallSoundWasSmoothDucking = bLoudestIsSmoothDucking;

    if (fTotalCompressableVolume == 0.0f)
        fCompressedHardwareScalingFactor = 0.0f;
    else
    {
        fCompressedHardwareScalingFactor = ((6.4f - (fTotalUncompressableVolume * 0.8f)) * 16383.0f) / fTotalCompressableVolume;
    }

    if (fCompressedHardwareScalingFactor > 16383.0f)
        fCompressedHardwareScalingFactor = 16383.0f;

    for (Channel = 0; Channel < m_nNumAudioChannels; Channel++)
    {
        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_UNCOMPRESSABLE)
            m_fLinearChannelVolumeList[Channel] *= 16383.0f;
        else
            m_fLinearChannelVolumeList[Channel] *= fCompressedHardwareScalingFactor;

        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_MUSIC_MASTERED)
            m_fLinearChannelVolumeList[Channel] *= m_fMusicMasterScalingFactor * m_fMusicFaderScalingFactor;
        else
            m_fLinearChannelVolumeList[Channel] *= m_fEffectsMasterScalingFactor * m_fEffectsFaderScalingFactor;

        if (m_nRequestedChannelSoundFlagsList[Channel] & AE_CHANNEL_STREAM)
            m_fLinearChannelVolumeList[Channel] *= m_fStreamFaderScalingFactor;
        else
            m_fLinearChannelVolumeList[Channel] *= m_fNonStreamFaderScalingFactor;

        if (m_fLinearChannelVolumeList[Channel] == 0.0f)
        {
            if (m_pPhysicalAudioChannels[Channel])
                m_pPhysicalAudioChannels[Channel]->SetVolume(AE_VOLUME_SILENT);
        }
        else
        {
            if (m_pPhysicalAudioChannels[Channel])
                m_pPhysicalAudioChannels[Channel]->SetVolume(CAEAudioUtility::AudioLog10(m_fLinearChannelVolumeList[Channel] / 16383.0f) * 20.0f);
        }

        if (m_pPhysicalAudioChannels[Channel])
            m_pPhysicalAudioChannels[Channel]->SetFrequencyScalingFactor(m_fRequestedChannelFrequencyScalingFactors[Channel]);
    }
}

float CAEAudioHardware::GetSoundHeadroom(uint16 SoundID, int16 BankSlotID)
{
    return m_pBankLoader->GetSoundHeadroom(SoundID, BankSlotID);
}

void CAEAudioHardware::EnableEffectsLoading()
{
    m_bEffectsLoadingDisabled = false;
}

void CAEAudioHardware::DisableEffectsLoading()
{
    m_bEffectsLoadingDisabled = true;
}

void CAEAudioHardware::RequestVirtualChannelSoundInfo(uint16 VirtualChannel, uint16 SoundID, uint16 BankSlotID)
{
    if (VirtualChannel < 300)
    {
        m_VirtualChannelSettings.BankSlotIDs[VirtualChannel] = BankSlotID;
        m_VirtualChannelSettings.SoundIDs[VirtualChannel] = SoundID;
    }
}

void CAEAudioHardware::GetVirtualChannelSoundLengths(int16* pSoundLengths)
{
    memcpy(pSoundLengths, m_VirtualChannelSoundLengths, sizeof(m_VirtualChannelSoundLengths));
}

void CAEAudioHardware::GetVirtualChannelSoundLoopStartTimes(int16* pSoundLoopStartTimes)
{
    memcpy(pSoundLoopStartTimes, m_VirtualChannelLoopTimes, sizeof(m_VirtualChannelLoopTimes));
}

void CAEAudioHardware::LoadSound(uint16 BankID, uint16 SoundID, int16 BankSlotID)
{
    ZoneScopedN("CAEAudioHardware::LoadSound");

    if (!m_bEffectsLoadingDisabled)
        m_pBankLoader->LoadSound(BankID, SoundID, BankSlotID);
}

bool CAEAudioHardware::IsSoundLoaded(uint16 BankID, uint16 SoundID, int16 BankSlotID)
{
    return m_pBankLoader->IsSoundLoaded(BankID, SoundID, BankSlotID);
}

uint8 CAEAudioHardware::GetSoundLoadingStatus(uint16 BankID, uint16 SoundID, int16 BankSlotID)
{
    return m_pBankLoader->GetSoundLoadingStatus(BankID, SoundID, BankSlotID);
}

void CAEAudioHardware::PlayTrack(unsigned int TrackID, int NextTrackID, unsigned int StartOffsetMs, char TrackFlags, bool bUserTrack, bool bUserNextTrack)
{
    m_cTrackFlags = TrackFlags;

    m_streamThread.PlayTrack(TrackID, NextTrackID, StartOffsetMs, TrackFlags, bUserTrack, bUserNextTrack);
}

void CAEAudioHardware::StartTrackPlayback()
{
    m_pStreamingChannel->Play(0, m_cTrackFlags, 1.0f);
}

void CAEAudioHardware::StopTrack()
{
    m_streamThread.StopTrack();
}

long int CAEAudioHardware::GetTrackPlayTime()
{
    return m_streamThread.GetTrackPlayTime();
}

long int CAEAudioHardware::GetTrackLengthMs()
{
    return m_streamThread.GetTrackLengthMs();
}

int CAEAudioHardware::GetActiveTrackID()
{
    return m_streamThread.GetActiveTrackID();
}

int CAEAudioHardware::GetPlayingTrackID()
{
    return m_streamThread.GetPlayingTrackID();
}

void CAEAudioHardware::SetBassSetting(int8 bassSetting, float fScalingFactor)
{
    m_pStreamingChannel->SetBassEQ(bassSetting, fScalingFactor);
}

void CAEAudioHardware::DisableBassEq()
{
    m_pStreamingChannel->SetBassEQ(BASS_EQ_NORMAL, 0.0f);
}

void CAEAudioHardware::SetChannelFlags(int16 ClientHandle, uint16 Channel, int16 flags)
{
    if (ClientHandle >= 0 && Channel < m_ClientChannelAllocationList[ClientHandle])
        m_nRequestedChannelSoundFlagsList[ClientHandle + Channel] = flags;
}

void CAEAudioHardware::SetMusicMasterScalingFactor(float fScalingFactor)
{
    m_fMusicMasterScalingFactor = fScalingFactor;
}

void CAEAudioHardware::SetEffectsMasterScalingFactor(float fScalingFactor)
{
    m_fEffectsMasterScalingFactor = fScalingFactor;
}

void CAEAudioHardware::SetMusicFaderScalingFactor(float fScalingFactor)
{
    m_fMusicFaderScalingFactor = fScalingFactor;
}

void CAEAudioHardware::SetEffectsFaderScalingFactor(float fScalingFactor)
{
    m_fEffectsFaderScalingFactor = fScalingFactor;
}

float CAEAudioHardware::GetEffectsMasterScalingFactor()
{
    return m_fEffectsMasterScalingFactor;
}

float CAEAudioHardware::GetMusicMasterScalingFactor()
{
    return m_fMusicMasterScalingFactor;
}

void CAEAudioHardware::SetStreamFaderScalingFactor(float fScalingFactor)
{
    m_fStreamFaderScalingFactor = fScalingFactor;
}

void CAEAudioHardware::SetNonStreamFaderScalingFactor(float fScalingFactor)
{
    m_fNonStreamFaderScalingFactor = fScalingFactor;
}

void CAEAudioHardware::PauseAllSounds()
{
    if (m_bInitialised)
    {
        for (int i = 0; i < m_nNumAudioChannels; i++)
            m_pPhysicalAudioChannels[i]->SetFrequencyScalingFactor(0.0f);
    }
}

void CAEAudioHardware::ResumeAllSounds()
{
    if (m_bInitialised)
        RescaleChannelVolumes();
}

// 48 software channels, where the original used the card's free 3D buffers; the user tracks are scanned first
bool CAEAudioHardware::Initialise(const tStreamThreadCallbacks& callbacks)
{
    m_pBankLoader = new CAEMP3BankLoader;
    m_pTrackLoader = new CAETrackLoader;

    if (!m_pBankLoader->Initialise())
        return false;

    if (!m_pTrackLoader->Initialise())
        return false;

    // no CoInitialize: sdl's video init already made this thread a single-threaded apartment

    if (!AEAudioMixer.Initialise(48000))
        FatalError("no sound device could be opened");

    m_pStreamingChannel = new CAEStreamingChannel(0);
    m_pStreamingChannel->Initialise();

    m_nNumAudioChannels = 48;
    m_bHardwareMixing = false;
    AESmoothFadeThread.SetSmoothFadeLimit(48);

    for (int i = 1; i < m_nNumAudioChannels; i++)
        m_pPhysicalAudioChannels[i] = new CAEStaticChannel(i, m_bHardwareMixing, 44100, 16);

    m_pPhysicalAudioChannels[0] = m_pStreamingChannel;
    m_pPhysicalAudioChannels[0]->SetVolume(AE_VOLUME_SILENT);

    m_nRequestedChannelSoundFlagsList[0] = AE_CHANNEL_FRONT_END | AE_CHANNEL_UNCOMPRESSABLE | AE_CHANNEL_UNDUCKABLE | AE_CHANNEL_MUSIC_MASTERED | AE_CHANNEL_STREAM;

    AESmoothFadeThread.Initialise();
    AESmoothFadeThread.Start();

    m_streamThread.Initialise(m_pStreamingChannel, callbacks);
    m_streamThread.Start();

    m_nAvailableChannels = m_nNumAudioChannels;

    m_bInitialised = true;

    return true;
}
