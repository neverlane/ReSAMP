#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"
#include "AEBasicDefinitions.h"

class CAEAudioEntity;
class CAEPhysicallyPlayingSound;
class CAESound;
class CEntity;
class CPhysical;
class CVector;

// CAESound::m_Environment's bits, each tested by its accessor (GetFrontEnd, GetUncancellable...)
#define SOUND_FRONT_END 0x1
#define SOUND_UNCANCELLABLE 0x2
#define SOUND_REQUEST_UPDATES 0x4 // the owner's UpdateParameters is called with the sound on every update
#define SOUND_PLAY_PHYSICALLY 0x8
#define SOUND_UNPAUSABLE 0x10
#define SOUND_START_PERCENTAGE 0x20 // starts at the play time Initialise gets, as a percentage of the sample
#define SOUND_MUSIC_MASTERED 0x40
#define SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY 0x80 // follows RegisterWithPhysicalEntity's entity, stops when it goes
#define SOUND_UNDUCKABLE 0x100
#define SOUND_UNCOMPRESSABLE 0x200
#define SOUND_ROLLED_OFF 0x400
#define SOUND_SMOOTH_DUCKING 0x800
#define SOUND_FORCED_FRONT 0x1000

// CAESoundManager::AreSoundsPlayingInBankSlot's result
enum
{
    AE_SOUND_NOT_PLAYING,
    AE_SOUND_VIRTUALLY_PLAYING,
    AE_SOUND_PHYSICALLY_PLAYING,
};

class CAESound
{
public:
    int16 m_BankSlotID;
    int16 m_SoundID;
    CAEAudioEntity* m_pAudioEntity;
    CEntity* m_pPhysicalEntity;
    tAudioEvent m_AudioEvent;
    float m_ClientVariable;
    float m_EmittedVolume;
    float m_RollOffFactor;
    float m_RelativeFrequency;
    float m_FrequencyVariance;
    CVector m_Position;
    CVector m_PositionLastFrame;
    uint32 m_FramePositionLastUpdated;
    uint32 m_TimePositionUpdated;
    uint32 m_TimeLastPositionUpdated;
    float m_fDistanceFromCamera;
    float m_fDistanceFromCameraLastFrame;
    float m_Doppler;
    uint8 m_FrameDelay;
    uint16 m_Environment;
    uint16 m_bCurrentlyInUse;
    uint16 m_bAudioHardwareAware;
    int16 m_nPlayTime;
    uint16 m_bPhysicallyPlaying;
    float m_ListenerVolume;
    float m_RelativePlaybackFrequency;
    uint16 m_bRequestedStopped;
    float m_fHeadroom;
    int16 m_nLength;
    CAESound()
    {
        m_pPhysicalEntity = NULL;
    }
    CAESound(int16, int16, CAEAudioEntity*, CVector, float, float, float, float, uint8, uint16, float);
    CAESound(CAESound&);
    ~CAESound();
    CAESound& operator=(CAESound& CS);
    void Initialise(int16 BankSlotID, int16 SoundID, CAEAudioEntity* pAudioEntity, CVector Position, float Volume, float RollOffFactor, float RelativeFrequency, float Doppler,
                    uint8 FrameDelay, uint16 Environment, float FrequencyVariance, int16 PlayTime);
    void NewVPSLentry();
    void UpdateParameters(int16 PlayTime);
    void StopSound();
    void StopSoundAndForget();
    int16 GetSoundID()
    {
        return m_SoundID;
    }
    int16 GetBankSlotID()
    {
        return m_BankSlotID;
    }
    CAEAudioEntity* GetpAudioEntity()
    {
        return m_pAudioEntity;
    }
    CEntity* GetpPhysicalEntity()
    {
        return m_pPhysicalEntity;
    }
    void RegisterWithPhysicalEntity(CEntity* pPhysicalEntity);
    void UnregisterWithPhysicalEntity();
    float GetEmittedVolume()
    {
        return (m_EmittedVolume);
    }
    void SetEmittedVolume(float ev)
    {
        m_EmittedVolume = ev;
    }
    float GetRollOffFactor()
    {
        return (m_RollOffFactor);
    }
    void SetRollOffFactor(float rof)
    {
        m_RollOffFactor = rof;
    }
    CVector* GetpPosition()
    {
        return &m_Position;
    }
    void SetPosition(CVector position);
    float GetDistanceFromCamera()
    {
        return (m_fDistanceFromCamera);
    }
    float GetDistanceFromCameraLastFrame()
    {
        return (m_fDistanceFromCameraLastFrame);
    }
    float GetDoppler()
    {
        return (m_Doppler);
    }
    void SetDoppler(float doppler)
    {
        m_Doppler = doppler;
    }
    uint8 GetFrameDelay()
    {
        return m_FrameDelay;
    }
    void SetFrameDelay(uint8 frameDelay)
    {
        m_FrameDelay = frameDelay;
    }
    float GetRelativeFrequency()
    {
        return (m_RelativeFrequency);
    }
    void SetRelativeFrequency(float rf)
    {
        m_RelativeFrequency = rf;
    }
    void SetFrequencyVariance(float fv)
    {
        m_FrequencyVariance = fv;
    }
    float GetRelativePlaybackFrequency()
    {
        return (m_RelativePlaybackFrequency);
    }
    float GetRelativePlaybackFrequencyWithDoppler();
    float GetSlowMoFrequencyScalingFactor();
    bool GetUncancellable();
    bool GetFrontEnd();
    bool GetRequestUpdates();
    bool GetUnpausable();
    bool GetPlayPhysically();
    bool GetStartPercentage();
    bool GetMusicMastered();
    bool GetLifespanTiedToPhysicalEntity();
    bool GetUnduckable();
    bool GetUncompressable();
    bool GetRolledOff();
    bool GetSmoothDucking();
    bool GetForcedFront();
    void SetEnvironment(uint16 environment)
    {
        m_Environment = environment;
    }
    void SetIndividualEnvironment(uint16 environment, bool tf);
    void SoundHasFinished();
    void CalculateVolume();
    void CalculateFrequency();
    void UpdateFrequency();
    void UpdatePlayTime(int16 VirtualChannelSoundLength, int16 VirtualChannelSoundLoopStartTime, int16 TimeElapsed);
    void GetRelativePosition(CVector* pRelativePosition);
    bool GetCurrentlyInUse()
    {
        return m_bCurrentlyInUse;
    }
    void SetCurrentlyInUse(bool ciu)
    {
        m_bCurrentlyInUse = ciu;
    }
    bool GetAudioHardwareAware()
    {
        return m_bAudioHardwareAware;
    }
    void SetAudioHardwareAware(bool aha)
    {
        m_bAudioHardwareAware = aha;
    }
    int16 GetPlayTime()
    {
        return m_nPlayTime;
    }
    void SetPlayTime(int16 pp)
    {
        m_nPlayTime = pp;
    }
    bool GetPhysicallyPlaying()
    {
        return m_bPhysicallyPlaying;
    }
    void SetPhysicallyPlaying(bool pp)
    {
        m_bPhysicallyPlaying = pp;
    }
    float GetListenerVolume()
    {
        return (m_ListenerVolume);
    }
    bool GetRequestedStopped()
    {
        return m_bRequestedStopped;
    }
    void SetRequestedStopped(bool rs)
    {
        m_bRequestedStopped = rs;
    }
    float GetHeadroom()
    {
        return m_fHeadroom;
    }
    int16 GetLength()
    {
        return m_nLength;
    }
    void SetLength(int16 l)
    {
        m_nLength = l;
    }
    tAudioEvent GetAudioEvent()
    {
        return m_AudioEvent;
    }
    void SetAudioEvent(tAudioEvent ae)
    {
        m_AudioEvent = ae;
    }
    float GetClientVariable()
    {
        return m_ClientVariable;
    }
    void SetClientVariable(float cv)
    {
        m_ClientVariable = cv;
    }
};

class CAEPhysicallyPlayingSound
{
public:
    tSoundReference m_SoundReference;
    CAEPhysicallyPlayingSound() {}
    ~CAEPhysicallyPlayingSound() {}
    tSoundReference GetSoundReference()
    {
        return m_SoundReference;
    }
    void SetSoundReference(tSoundReference sr)
    {
        m_SoundReference = sr;
    }
};

#define MAX_VIRTUAL_SOUNDS 300

class CAESoundManager
{
    uint16 m_AllocatedPhysicalChannels;
    int16 m_AudioHardwareHandle;
    CAESound m_VirtuallyPlayingSoundList[300];
    CAEPhysicallyPlayingSound* m_PhysicallyPlayingSoundList;
    int16* m_ChannelPosition;
    tSoundReference* m_PrioritisedSoundList;
    int16 m_VirtualChannelSoundLengths[300];
    int16 m_VirtualChannelSoundLoopStartTimes[300];
    uint32 m_TimeLastCalled;
    bool m_GamePausedLastFrame;
    bool m_bManualPause;
    uint32 m_TimeLastCalledUnpaused;
    // how much each sound is behind a wall from the camera, 0 to 1 eased to its ray's, -1 for a new one's untested
    float m_afOcclusion[MAX_VIRTUAL_SOUNDS];
    float m_afOcclusionTarget[MAX_VIRTUAL_SOUNDS];
    uint16 m_nNextOcclusionChannel;
    // ms gathered toward the next channel's rays
    int32 m_nOcclusionRayTime;
    // one past the last sound in use when the service started, or requested since
    int16 m_nSoundsInUseEnd;

    void UpdateOcclusion(int16 TimeElapsed);

public:
    CAESoundManager() {}
    ~CAESoundManager() {}
    bool Initialise();
    void Terminate();
    void Service();
    void Reset();
    void PauseManually(bool On);
    CAESound* RequestNewSound(CAESound* pRequestedSound);
    int16 AreSoundsPlayingInBankSlot(int16 BankSlotID);
    int16 AreSoundsOfThisEventPlayingForThisEntity(int16 nAudioEvent, CAEAudioEntity* pAudioEntity);
    int16 AreSoundsOfThisEventPlayingForThisEntityAndPhysical(int16 nAudioEvent, CAEAudioEntity* pAudioEntity, CPhysical* pPhysical);
    void CancelSoundsOfThisEventPlayingForThisEntity(int16 nAudioEvent, CAEAudioEntity* pAudioEntity);
    void CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(int16 nAudioEvent, CAEAudioEntity* pAudioEntity, CPhysical* pPhysical);
    void CancelSoundsInBankSlot(int16 BankSlotID, bool Forget);
    void CancelSoundsOwnedByAudioEntity(CAEAudioEntity* pAudioEntity, bool Forget);
    // the sounds in use, those of them playing on a channel and the channels, for the debug overlay
    void GetDebugStats(int32* pNumSounds, int32* pNumPlaying, int32* pNumChannels);
};

extern CAESoundManager AESoundManager;
