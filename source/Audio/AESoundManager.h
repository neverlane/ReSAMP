#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"
#include "AEAudioEnvironment.h"
#include "AEBasicDefinitions.h"

struct SDL_Semaphore;
struct SDL_Thread;
class CAEAudioEntity;
class CAEPhysicallyPlayingSound;
class CAESound;
class CEntity;
class CPhysical;

#define SOUND_FRONT_END 0x1
#define SOUND_UNCANCELLABLE 0x2
#define SOUND_REQUEST_UPDATES 0x4            // the owner's UpdateParameters is called with the sound on every update
#define SOUND_PLAY_PHYSICALLY 0x8
#define SOUND_UNPAUSABLE 0x10
#define SOUND_START_PERCENTAGE 0x20            // starts at the play time Initialise gets, as a percentage of the sample
#define SOUND_MUSIC_MASTERED 0x40
#define SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY 0x80            // follows RegisterWithPhysicalEntity's entity, stops when it goes
#define SOUND_UNDUCKABLE 0x100
#define SOUND_UNCOMPRESSABLE 0x200
#define SOUND_ROLLED_OFF 0x400
#define SOUND_SMOOTH_DUCKING 0x800
#define SOUND_FORCED_FRONT 0x1000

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
    int32 m_nDelay;             // the ms before it starts, a far sound's way to the camera
    float m_fGainHF;            // the high frequencies left, 1 for all of them
    bool m_bOutside;            // a front end sound of something out in the world, a car's cabin muffles it
    uint16 m_Environment;
    uint16 m_bCurrentlyInUse;
    uint16 m_bAudioHardwareAware;
    int16 m_nPlayTime;
    uint16 m_bPhysicallyPlaying;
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
    int32 GetDelay()
    {
        return m_nDelay;
    }
    void SetDelay(int32 delay)
    {
        m_nDelay = delay;
    }
    float GetGainHF()
    {
        return m_fGainHF;
    }
    void SetGainHF(float gainHF)
    {
        m_fGainHF = gainHF;
    }
    bool GetOutside()
    {
        return m_bOutside;
    }
    void SetOutside(bool outside)
    {
        m_bOutside = outside;
    }
    bool HasStarted()
    {
        return m_FrameDelay == 0 && m_nDelay == 0;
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
    void CalculateFrequency();
    void UpdateFrequency();
    void UpdatePlayTime(int16 VirtualChannelSoundLength, int16 VirtualChannelSoundLoopStartTime, int16 TimeElapsed);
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

struct tAEVoice
{
    uint32 nId;            // 0 for none, another one's in the same place has another
    int16 nBankSlot;
    int16 nSound;
    int16 nPlayTime;
    int16 nFlags;            // AE_CHANNEL_*
    CVector vPosition;
    float fVolume;            // where it is, its headroom taken off
    float fRollOff;
    float fFrequency;
    float fRelativeFrequency;
    float fGainHF;
    float fRadius;
    float fOcclusion;
    bool bStarted;
    bool bStopped;
    bool bHeld;            // waits for the ray that tells if it's behind a wall
    bool bPaused;
    bool bUncancellable;
    bool bPlayPhysically;
    bool bOutside;
};

struct tAEVoiceState
{
    uint32 nId;
    int16 nPlayTime;            // on a channel, -1 once it has ended
    int16 nLength;
    int16 nLoopStart;
    bool bOnChannel;
};

struct tAEFrame
{
    tAEVoice aVoices[MAX_VIRTUAL_SOUNDS];
    int32 nVoices;
    tAEListener listener;
    tAEReverbChange reverb;
    bool bUnderwater;
    bool bCar;
    CVector vCar;
    float fCarRadius;
    float fInCar;
};

// the sounds are the game's: it starts, moves and stops them, and gives the sound thread a frame of what they are now. The
// thread has the channels and the banks: it picks who's heard, plays them and tells the next frame what became of each.
// nobody waits: a frame that comes while the thread is at the last one isn't given, the sounds' times go on with the next
class CAESoundManager
{
    uint16 m_AllocatedPhysicalChannels;
    int16 m_AudioHardwareHandle;
    CAESound m_VirtuallyPlayingSoundList[MAX_VIRTUAL_SOUNDS];
    uint32 m_aIds[MAX_VIRTUAL_SOUNDS];
    uint32 m_nLastId;
    uint32 m_TimeLastCalled;
    bool m_GamePausedLastFrame;
    bool m_bManualPause;
    uint32 m_TimeLastCalledUnpaused;
    // how much each sound is behind a wall from the camera, 0 to 1 eased to its ray's, -1 for a new one's untested
    float m_afOcclusion[MAX_VIRTUAL_SOUNDS];
    float m_afOcclusionTarget[MAX_VIRTUAL_SOUNDS];
    uint16 m_nNextOcclusionSound;
    int32 m_nOcclusionRayTime;
    int16 m_nSoundsInUseEnd;            // one past the last sound in use when the service started, or requested since

    float m_fInCar;

    SDL_Thread* m_pThread;
    SDL_Semaphore* m_pFrameGiven;
    SDL_Semaphore* m_pFrameDone;
    bool m_bGiven;            // the thread has the frame, the states and all below
    bool m_bStatesNew;
    bool m_bStops;
    tAEFrame m_frame;
    tAEVoiceState m_aStates[MAX_VIRTUAL_SOUNDS];

    CAEPhysicallyPlayingSound* m_PhysicallyPlayingSoundList;
    uint32* m_aChannelIds;
    int16* m_ChannelPosition;
    tSoundReference* m_PrioritisedSoundList;
    int16 m_VirtualChannelSoundLengths[MAX_VIRTUAL_SOUNDS];
    int16 m_VirtualChannelSoundLoopStartTimes[MAX_VIRTUAL_SOUNDS];

    static int ThreadMain(void* pManager);
    bool IsPaused();
    void TakeStates(int16 TimeElapsed);
    void UpdateOcclusion(int16 TimeElapsed);
    void GiveFrame();
    void ServiceChannels();
    void SetChannelLowPass(int32 nChannel, const tAEVoice& voice);

public:
    CAESoundManager() {}
    ~CAESoundManager() {}
    bool Initialise();
    void Terminate();
    void Service(bool bWait = false);            // the sounds' frame, given to the sound thread. Waiting, it isn't left out and is done with after
    void WaitForChannels();                      // the thread is done with what it was given and waits for the next: for who has to touch the channels itself
    void ServiceHardware();                      // the channels' and the banks' alone, by the caller, for the loops that wait for them without a frame
    void Reset();
    void PauseManually(bool On);
    CAESound* RequestNewSound(CAESound* pRequestedSound, int32 nDelay = 0);
    int16 AreSoundsPlayingInBankSlot(int16 BankSlotID);
    int16 AreSoundsOfThisEventPlayingForThisEntity(int16 nAudioEvent, CAEAudioEntity* pAudioEntity);
    int16 AreSoundsOfThisEventPlayingForThisEntityAndPhysical(int16 nAudioEvent, CAEAudioEntity* pAudioEntity, CPhysical* pPhysical);
    void CancelSoundsOfThisEventPlayingForThisEntity(int16 nAudioEvent, CAEAudioEntity* pAudioEntity);
    void CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(int16 nAudioEvent, CAEAudioEntity* pAudioEntity, CPhysical* pPhysical);
    void CancelSoundsInBankSlot(int16 BankSlotID, bool Forget);
    void CancelSoundsOwnedByAudioEntity(CAEAudioEntity* pAudioEntity, bool Forget);
    void GetDebugStats(int32* pNumSounds, int32* pNumPlaying, int32* pNumChannels);
};

extern CAESoundManager AESoundManager;
