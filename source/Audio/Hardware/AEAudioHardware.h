#pragma once

#include "../../Core/_types.h"
#include "AEStreamThread.h"

// windows.h defines this as a macro, which would rename PlaySound below
#ifdef PlaySound
#undef PlaySound
#endif

class CAEAudioChannel;
class CAEMP3BankLoader;
class CAEStreamingChannel;
class CAETrackLoader;
class CVector;

// the bits of m_nRequestedChannelSoundFlagsList: CAESoundManager::Service ORs them from the CAESound getters of
// the same names. AE_CHANNEL_STREAM, which picks the stream fader, is set only by the track managers'
// SetChannelFlags and Initialise's streaming channel
#define AE_CHANNEL_FRONT_END 0x1
#define AE_CHANNEL_UNCOMPRESSABLE 0x2
#define AE_CHANNEL_UNDUCKABLE 0x4
#define AE_CHANNEL_START_PERCENTAGE 0x8
#define AE_CHANNEL_MUSIC_MASTERED 0x10
#define AE_CHANNEL_STREAM 0x20
#define AE_CHANNEL_ROLLED_OFF 0x40
#define AE_CHANNEL_SMOOTH_DUCKING 0x80
#define AE_CHANNEL_FORCED_FRONT 0x100
#define AE_CHANNEL_FRONT_END_UNPAUSABLE 0x200

struct tVirtualChannelSettings
{
    short BankSlotIDs[300];
    short SoundIDs[300];
};

// 64 channels, playing through the mixer (AEAudioMixer.h). EAX's reverb is the mixer's effect slot
class CAEAudioHardware
{
public:
    bool m_bInitialised;

private:
    bool m_bEffectsLoadingDisabled;
    bool m_bLoudestFrontendSoundWasSmoothDucking;
    bool m_bLoudestOverallSoundWasSmoothDucking;
    // when the loudest's level last rose, held a moment before the others come back, and when the levels were rescaled
    uint32 m_nLoudestOverallSoundPeakTime;
    uint32 m_nLastRescaleTime;
    bool m_bHardwareMixing;
    int16 m_nRequestedChannelSoundFlagsList[64];
    uint16 m_nAvailableChannels;
    uint16 m_nNumAudioChannels;
    uint16 m_ClientChannelAllocationList[64];
    float m_fRequestedChannelVolumeList[64];
    float m_fLinearChannelVolumeList[64];
    float m_fRequestedChannelFrequencyScalingFactors[64];
    float m_fMusicMasterScalingFactor;
    float m_fEffectsMasterScalingFactor;
    float m_fMusicFaderScalingFactor;
    float m_fEffectsFaderScalingFactor;
    float m_fStreamFaderScalingFactor;
    float m_fNonStreamFaderScalingFactor;
    float m_fLoudestFrontendSoundVolumeLastFrame;
    float m_fLoudestOverallSoundVolumeLastFrame;
    tVirtualChannelSettings m_VirtualChannelSettings;
    int16 m_VirtualChannelLoopTimes[300];
    int16 m_VirtualChannelSoundLengths[300];
    CAEMP3BankLoader* m_pBankLoader;
    CAETrackLoader* m_pTrackLoader;
    CAEStreamingChannel* m_pStreamingChannel;
    CAEStreamThread m_streamThread;
    CAEAudioChannel* m_pPhysicalAudioChannels[64];
    int8 m_cTrackFlags;

public:
    CAEAudioHardware();
    ~CAEAudioHardware() {}
    bool Initialise(const tStreamThreadCallbacks& callbacks);
    void Service();
    void Terminate();
    uint16 GetNumAvailableChannels();
    int16 AllocateChannels(uint16 NumChannels);
    void SetMusicMasterScalingFactor(float fScalingFactor);
    void SetEffectsMasterScalingFactor(float fScalingFactor);
    void SetMusicFaderScalingFactor(float fScalingFactor);
    void SetEffectsFaderScalingFactor(float fScalingFactor);
    void SetStreamFaderScalingFactor(float fScalingFactor);
    void SetNonStreamFaderScalingFactor(float fScalingFactor);
    void DisableEffectsLoading();
    void EnableEffectsLoading();
    void GetChannelPlayTimes(int16 ClientHandle, int16* pPlayTimes);
    void PauseAllSounds();
    void ResumeAllSounds();
    float GetEffectsMasterScalingFactor();
    float GetMusicMasterScalingFactor();
    float GetSoundHeadroom(uint16 SoundID, int16 BankSlotID);
    void GetVirtualChannelSoundLengths(int16* pSoundLengths);
    void GetVirtualChannelSoundLoopStartTimes(int16* pSoundLoopStartTimes);
    long int GetTrackPlayTime();
    long int GetTrackLengthMs();
    int GetActiveTrackID();
    int GetPlayingTrackID();
    void LoadSoundBank(uint16 BankID, int16 BankSlotID);
    // mod loader: the banks whose waves a refresh changed, loaded again (CAEMP3BankLoader::ReloadModBanks)
    void ReloadModBanks(void (*pStopSounds)(int16 BankSlotID));
    bool IsSoundBankLoaded(uint16 BankID, int16 BankSlotID);
    uint8 GetSoundBankLoadingStatus(uint16 BankID, int16 BankSlotID);
    void LoadSound(uint16 BankID, uint16 SoundID, int16 BankSlotID);
    bool IsSoundLoaded(uint16 BankID, uint16 SoundID, int16 BankSlotID);
    uint8 GetSoundLoadingStatus(uint16 BankID, uint16 SoundID, int16 BankSlotID);
    void PlaySound(int16 ClientHandle, uint16 Channel, uint16 SoundID, uint16 BankSlotID, int16 StartOffsetMs, int16 SoundFlags, float FrequencyFac);
    void StopSound(int16 ClientHandle, uint16 Channel);
    void SetChannelVolume(int16 ClientHandle, uint16 Channel, float fVolume, bool bInvertPhase);
    void SetChannelPosition(int16 ClientHandle, uint16 Channel, CVector* pPosition, bool bForceFront);
    void SetChannelFrequencyScalingFactor(int16 ClientHandle, uint16 Channel, float fScalingFactor);
    // the channel's low pass, for occlusion and under water (CAESoundBuffer::SetLowPass)
    void SetChannelLowPass(int16 ClientHandle, uint16 Channel, float gain, float gainHF);
    // the sound's size in metres (CAESoundBuffer::SetRadius)
    void SetChannelRadius(int16 ClientHandle, uint16 Channel, float radius);
    void RequestVirtualChannelSoundInfo(uint16 VirtualChannel, uint16 SoundID, uint16 BankSlotID);
    void PlayTrack(unsigned int TrackID, int NextTrackID, unsigned int StartOffsetMs, char TrackFlags, bool bUserTrack, bool bUserNextTrack);
    void StopTrack();
    void StartTrackPlayback();
    void SetBassSetting(int8 bassSetting, float fScalingFactor);
    void SetChannelFlags(int16 ClientHandle, uint16 Channel, int16 flags);
    void DisableBassEq();

private:
    void RescaleChannelVolumes();
};

extern CAEAudioHardware AEAudioHardware;
