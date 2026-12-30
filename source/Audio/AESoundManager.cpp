#include "AESoundManager.h"

#include "../Collision/ColPoint.h"
#include "../Collision/SurfaceTable.h"
#include "../Core/Log.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../GUI/Menu/ExtraSettings.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Player.h"
#include "../Vehicles/Vehicle.h"
#include "../World/Camera/Camera.h"
#include "../World/Entity/Entity.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"
#include "AEAudioEnvironment.h"
#include "Entities/AEAudioEntity.h"
#include "Hardware/AEAudioHardware.h"
#include "Hardware/AEAudioUtility.h"

#include <SDL3/SDL.h>
#include <tracy/Tracy.hpp>

static const float AE_SLOW_MO_FREQ_SCALING_FACTOR = 0.5f;

CAESoundManager AESoundManager;

CAESound::CAESound(int16 BankSlotID, int16 SoundID, CAEAudioEntity* pAudioEntity, CVector Position, float Volume, float RollOffFactor, float RelativeFrequency, float Doppler,
                   uint8 FrameDelay, uint16 Environment, float FrequencyVariance)
{
    m_BankSlotID = BankSlotID;
    m_SoundID = SoundID;
    m_pAudioEntity = pAudioEntity;
    m_pPhysicalEntity = NULL;

    m_ClientVariable = -1.0f;
    m_AudioEvent = -1;

    m_FramePositionLastUpdated = 0;
    m_PositionLastFrame = CVector(0.0f, 0.0f, 0.0f);
    SetPosition(Position);
    m_EmittedVolume = Volume;
    m_RollOffFactor = RollOffFactor;
    m_RelativeFrequency = RelativeFrequency;
    m_Doppler = Doppler;
    m_FrameDelay = FrameDelay;
    m_nDelay = 0;
    m_fGainHF = 1.0f;
    m_bOutside = false;
    m_Environment = Environment;
    m_FrequencyVariance = FrequencyVariance;

    m_bCurrentlyInUse = TRUE;
    m_bPhysicallyPlaying = FALSE;
    m_nPlayTime = 0;
    m_RelativePlaybackFrequency = 1.0f;

    m_fHeadroom = 0.0f;

    m_nLength = -1;
}

CAESound::CAESound(CAESound& CS)
{
    m_BankSlotID = CS.m_BankSlotID;
    m_SoundID = CS.m_SoundID;
    m_pAudioEntity = CS.m_pAudioEntity;

    m_AudioEvent = CS.m_AudioEvent;
    m_ClientVariable = CS.m_ClientVariable;
    m_EmittedVolume = CS.m_EmittedVolume;
    m_RollOffFactor = CS.m_RollOffFactor;
    m_RelativeFrequency = CS.m_RelativeFrequency;
    m_FrequencyVariance = CS.m_FrequencyVariance;
    m_Position = CS.m_Position;
    m_PositionLastFrame = CS.m_PositionLastFrame;
    m_FramePositionLastUpdated = CS.m_FramePositionLastUpdated;
    m_TimePositionUpdated = CS.m_TimePositionUpdated;
    m_TimeLastPositionUpdated = CS.m_TimeLastPositionUpdated;
    m_fDistanceFromCamera = CS.m_fDistanceFromCamera;
    m_fDistanceFromCameraLastFrame = CS.m_fDistanceFromCameraLastFrame;
    m_Doppler = CS.m_Doppler;
    m_FrameDelay = CS.m_FrameDelay;
    m_nDelay = CS.m_nDelay;
    m_fGainHF = CS.m_fGainHF;
    m_bOutside = CS.m_bOutside;
    m_Environment = CS.m_Environment;
    m_bCurrentlyInUse = CS.m_bCurrentlyInUse;
    m_nPlayTime = CS.m_nPlayTime;
    m_bPhysicallyPlaying = CS.m_bPhysicallyPlaying;
    m_RelativePlaybackFrequency = CS.m_RelativePlaybackFrequency;
    m_bRequestedStopped = CS.m_bRequestedStopped;
    m_fHeadroom = CS.m_fHeadroom;
    m_nLength = CS.m_nLength;

    m_pPhysicalEntity = NULL;

    if (CS.GetpPhysicalEntity())
    {
        m_pPhysicalEntity = CS.GetpPhysicalEntity();

        REGISTER_REFERENCE(CS.GetpPhysicalEntity(), &m_pPhysicalEntity);
    }
}

CAESound::~CAESound()
{
    UnregisterWithPhysicalEntity();
}

CAESound& CAESound::operator=(CAESound& CS)
{
    if (this == &CS)
        return *this;

    UnregisterWithPhysicalEntity();

    m_BankSlotID = CS.m_BankSlotID;
    m_SoundID = CS.m_SoundID;
    m_pAudioEntity = CS.m_pAudioEntity;

    m_AudioEvent = CS.m_AudioEvent;
    m_ClientVariable = CS.m_ClientVariable;
    m_EmittedVolume = CS.m_EmittedVolume;
    m_RollOffFactor = CS.m_RollOffFactor;
    m_RelativeFrequency = CS.m_RelativeFrequency;
    m_FrequencyVariance = CS.m_FrequencyVariance;
    m_Position = CS.m_Position;
    m_PositionLastFrame = CS.m_PositionLastFrame;
    m_FramePositionLastUpdated = CS.m_FramePositionLastUpdated;
    m_TimePositionUpdated = CS.m_TimePositionUpdated;
    m_TimeLastPositionUpdated = CS.m_TimeLastPositionUpdated;
    m_fDistanceFromCamera = CS.m_fDistanceFromCamera;
    m_fDistanceFromCameraLastFrame = CS.m_fDistanceFromCameraLastFrame;
    m_Doppler = CS.m_Doppler;
    m_FrameDelay = CS.m_FrameDelay;
    m_nDelay = CS.m_nDelay;
    m_fGainHF = CS.m_fGainHF;
    m_bOutside = CS.m_bOutside;
    m_Environment = CS.m_Environment;
    m_bCurrentlyInUse = CS.m_bCurrentlyInUse;
    m_nPlayTime = CS.m_nPlayTime;
    m_bPhysicallyPlaying = CS.m_bPhysicallyPlaying;
    m_RelativePlaybackFrequency = CS.m_RelativePlaybackFrequency;
    m_bRequestedStopped = CS.m_bRequestedStopped;
    m_fHeadroom = CS.m_fHeadroom;
    m_nLength = CS.m_nLength;

    m_pPhysicalEntity = NULL;

    if (CS.GetpPhysicalEntity())
    {
        m_pPhysicalEntity = CS.GetpPhysicalEntity();

        REGISTER_REFERENCE(CS.GetpPhysicalEntity(), &m_pPhysicalEntity);
    }

    return *this;
}

void CAESound::Initialise(int16 BankSlotID, int16 SoundID, CAEAudioEntity* pAudioEntity, CVector Position, float Volume, float RollOffFactor, float RelativeFrequency,
                          float Doppler, uint8 FrameDelay, uint16 Environment, float FrequencyVariance, int16 PlayTime)
{
    m_BankSlotID = BankSlotID;
    m_SoundID = SoundID;

    m_pAudioEntity = pAudioEntity;
    UnregisterWithPhysicalEntity();

    m_AudioEvent = -1;
    m_ClientVariable = -1.0f;

    m_EmittedVolume = Volume;
    m_RollOffFactor = RollOffFactor;

    m_RelativeFrequency = RelativeFrequency;
    m_FrequencyVariance = FrequencyVariance;

    m_PositionLastFrame = CVector(0.0f, 0.0f, 0.0f);
    m_FramePositionLastUpdated = 0;
    SetPosition(Position);

    m_Doppler = Doppler;
    m_FrameDelay = FrameDelay;
    m_nDelay = 0;
    m_fGainHF = 1.0f;
    m_bOutside = false;
    m_Environment = Environment;

    m_bCurrentlyInUse = TRUE;
    m_nPlayTime = PlayTime;

    m_bPhysicallyPlaying = FALSE;

    m_RelativePlaybackFrequency = 1.0f;

    m_bRequestedStopped = FALSE;

    m_fHeadroom = 0.0f;

    m_nLength = -1;
}

void CAESound::NewVPSLentry()
{
    SetCurrentlyInUse(TRUE);
    SetPhysicallyPlaying(FALSE);
    SetRequestedStopped(FALSE);
    SetAudioHardwareAware(FALSE);

    m_fHeadroom = AEAudioHardware.GetSoundHeadroom(m_SoundID, m_BankSlotID);

    CalculateFrequency();
}

void CAESound::UpdateParameters(int16 PlayTime)
{
    if (GetLifespanTiedToPhysicalEntity())
    {
        if (m_pPhysicalEntity)
        {
            SetPosition(m_pPhysicalEntity->GetPosition());
        }
        else
        {
            StopSound();
        }
    }

    if (GetRequestUpdates())
    {
        if (m_pAudioEntity)
        {
            m_pAudioEntity->UpdateParameters(this, PlayTime);
            UpdateFrequency();
        }
    }
}

void CAESound::RegisterWithPhysicalEntity(CEntity* pPhysicalEntity)
{
    UnregisterWithPhysicalEntity();

    if (pPhysicalEntity)
    {
        m_pPhysicalEntity = pPhysicalEntity;

        REGISTER_REFERENCE(m_pPhysicalEntity, &m_pPhysicalEntity);
    }
}

void CAESound::UnregisterWithPhysicalEntity()
{
    if (m_pPhysicalEntity)
    {
        m_pPhysicalEntity->CleanUpOldReference(&m_pPhysicalEntity);
        m_pPhysicalEntity = NULL;
    }
}

void CAESound::StopSound()
{
    SetRequestedStopped(TRUE);
    m_nDelay = 0;
    UnregisterWithPhysicalEntity();
}

void CAESound::StopSoundAndForget()
{
    SetRequestedStopped(TRUE);
    m_nDelay = 0;
    SetIndividualEnvironment(SOUND_REQUEST_UPDATES, FALSE);
    m_pAudioEntity = NULL;
    UnregisterWithPhysicalEntity();
}

void CAESound::SetPosition(CVector position)
{
    CVector PositionRelativeToCamera;

    if (m_FramePositionLastUpdated == 0)
    {
        m_PositionLastFrame = position;
        m_Position = position;

        m_fDistanceFromCamera = (position - TheCamera.GetPosition()).Magnitude();

        m_fDistanceFromCameraLastFrame = m_fDistanceFromCamera;

        m_FramePositionLastUpdated = CTimer::m_FrameCounter;
        m_TimeLastPositionUpdated = m_TimePositionUpdated = CTimer::GetTimeInMilliseconds();
    }
    else if (CTimer::m_FrameCounter != m_FramePositionLastUpdated)
    {
        m_PositionLastFrame = m_Position;
        m_fDistanceFromCameraLastFrame = m_fDistanceFromCamera;
        m_TimeLastPositionUpdated = m_TimePositionUpdated;

        m_Position = position;

        m_fDistanceFromCamera = (position - TheCamera.GetPosition()).Magnitude();

        m_FramePositionLastUpdated = CTimer::m_FrameCounter;
        m_TimePositionUpdated = CTimer::GetTimeInMilliseconds();
    }
    else
    {
        m_Position = position;

        m_fDistanceFromCamera = (position - TheCamera.GetPosition()).Magnitude();

        m_TimePositionUpdated = CTimer::GetTimeInMilliseconds();
    }
}

bool CAESound::GetUncancellable()
{
    if (m_Environment & SOUND_UNCANCELLABLE)
        return TRUE;
    return FALSE;
}

bool CAESound::GetFrontEnd()
{
    if (m_Environment & SOUND_FRONT_END)
        return TRUE;
    return FALSE;
}

bool CAESound::GetRequestUpdates()
{
    if (m_Environment & SOUND_REQUEST_UPDATES)
        return TRUE;
    return FALSE;
}

bool CAESound::GetUnpausable()
{
    if (m_Environment & SOUND_UNPAUSABLE)
        return TRUE;
    return FALSE;
}

bool CAESound::GetPlayPhysically()
{
    if (m_Environment & SOUND_PLAY_PHYSICALLY)
        return TRUE;
    return FALSE;
}

bool CAESound::GetStartPercentage()
{
    if (m_Environment & SOUND_START_PERCENTAGE)
        return TRUE;
    return FALSE;
}

bool CAESound::GetMusicMastered()
{
    if (m_Environment & SOUND_MUSIC_MASTERED)
        return TRUE;
    return FALSE;
}

bool CAESound::GetLifespanTiedToPhysicalEntity()
{
    if (m_Environment & SOUND_LIFESPAN_TIED_TO_PHYSICAL_ENTITY)
        return TRUE;
    return FALSE;
}

bool CAESound::GetUnduckable()
{
    if (m_Environment & SOUND_UNDUCKABLE)
        return TRUE;
    return FALSE;
}

bool CAESound::GetUncompressable()
{
    if (m_Environment & SOUND_UNCOMPRESSABLE)
        return TRUE;
    return FALSE;
}

bool CAESound::GetRolledOff()
{
    if (m_Environment & SOUND_ROLLED_OFF)
        return TRUE;
    return FALSE;
}

bool CAESound::GetSmoothDucking()
{
    if (m_Environment & SOUND_SMOOTH_DUCKING)
        return TRUE;
    return FALSE;
}

bool CAESound::GetForcedFront()
{
    if (m_Environment & SOUND_FORCED_FRONT)
        return TRUE;
    return FALSE;
}

void CAESound::SetIndividualEnvironment(uint16 environment, bool tf)
{
    if (tf)
        m_Environment = m_Environment | environment;
    else
        m_Environment = m_Environment & (~environment);
}

void CAESound::SoundHasFinished()
{
    UpdateParameters(-1);

    m_bCurrentlyInUse = FALSE;

    UnregisterWithPhysicalEntity();

    m_bPhysicallyPlaying = FALSE;
    m_nPlayTime = 0;
}

void CAESound::UpdatePlayTime(int16 VirtualChannelSoundLength, int16 VirtualChannelSoundLoopStartTime, int16 TimeElapsed)
{
    SetLength(VirtualChannelSoundLength);

    if (m_bPhysicallyPlaying)
        return;

    if (GetRequestedStopped())
    {
        m_nPlayTime = -1;
        return;
    }

    m_nPlayTime = m_nPlayTime + m_RelativePlaybackFrequency * TimeElapsed;

    if (m_nPlayTime >= VirtualChannelSoundLength)
    {
        if (VirtualChannelSoundLoopStartTime == -1)
        {
            m_nPlayTime = -1;
        }
        else
        {
            // an empty sound has no length to loop
            m_nPlayTime = VirtualChannelSoundLoopStartTime + (VirtualChannelSoundLength > 0 ? m_nPlayTime % VirtualChannelSoundLength : 0);
        }
    }
}

void CAESound::CalculateFrequency()
{
    if (m_FrequencyVariance > 0.0f && m_FrequencyVariance < m_RelativeFrequency)
    {
        m_RelativePlaybackFrequency = CAEAudioUtility::GetRandomNumberInRange(-1.0f * m_FrequencyVariance, m_FrequencyVariance) + m_RelativeFrequency;
    }
    else
    {
        m_RelativePlaybackFrequency = m_RelativeFrequency;
    }
}

void CAESound::UpdateFrequency()
{
    if (m_FrequencyVariance == 0.0f)
        m_RelativePlaybackFrequency = m_RelativeFrequency;
}

float CAESound::GetRelativePlaybackFrequencyWithDoppler()
{
    if (GetFrontEnd())
        return GetRelativePlaybackFrequency();

    return (CAEAudioEnvironment::GetDopplerRelativeFrequency(GetDistanceFromCameraLastFrame(), GetDistanceFromCamera(), m_TimeLastPositionUpdated, m_TimePositionUpdated,
                                                             GetDoppler()) *
            m_RelativePlaybackFrequency);
}

float CAESound::GetSlowMoFrequencyScalingFactor()
{
    if (GetUnpausable())
        return 1.0f;
    if (CTimer::GetIsSlowMotionActive())
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_CAMERA)
            return AE_SLOW_MO_FREQ_SCALING_FACTOR;
    }
    return 1.0f;
}

bool CAESoundManager::Initialise()
{
    uint16 AvailableChannels;
    int16 i;

    AvailableChannels = AEAudioHardware.GetNumAvailableChannels();
    if (AvailableChannels <= 10)
        return false;

    m_AllocatedPhysicalChannels = AvailableChannels < MAX_VIRTUAL_SOUNDS ? AvailableChannels : MAX_VIRTUAL_SOUNDS;
    m_AudioHardwareHandle = AEAudioHardware.AllocateChannels(m_AllocatedPhysicalChannels);
    if (m_AudioHardwareHandle == -1)
        return false;

    m_PhysicallyPlayingSoundList = new CAEPhysicallyPlayingSound[m_AllocatedPhysicalChannels];
    m_aChannelIds = new uint32[m_AllocatedPhysicalChannels];
    m_ChannelPosition = new int16[m_AllocatedPhysicalChannels];
    m_PrioritisedSoundList = new tSoundReference[m_AllocatedPhysicalChannels];

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        m_VirtuallyPlayingSoundList[i].SetCurrentlyInUse(false);
        m_VirtuallyPlayingSoundList[i].SetPhysicallyPlaying(false);
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
        m_PhysicallyPlayingSoundList[i].SetSoundReference(-1);

    m_TimeLastCalled = CTimer::GetTimeInMilliseconds();
    m_GamePausedLastFrame = false;
    m_TimeLastCalledUnpaused = 0;
    m_bManualPause = false;
    m_fInCar = 0.0f;

    m_bGiven = m_bStatesNew = m_bStops = false;
    m_pFrameGiven = SDL_CreateSemaphore(0);
    m_pFrameDone = SDL_CreateSemaphore(0);
    m_pThread = SDL_CreateThread(ThreadMain, "Sound", this);
    if (!m_pThread)
        CLog::Print("! audio: the sound thread couldn't be created: %s", SDL_GetError());

    return true;
}

void CAESoundManager::Terminate()
{
    WaitForChannels();
    if (m_pThread)
    {
        m_bStops = true;
        SDL_SignalSemaphore(m_pFrameGiven);
        SDL_WaitThread(m_pThread, NULL);
        m_pThread = NULL;
    }
    SDL_DestroySemaphore(m_pFrameGiven);
    SDL_DestroySemaphore(m_pFrameDone);

    delete[] m_PhysicallyPlayingSoundList;
    delete[] m_aChannelIds;
    delete[] m_ChannelPosition;
    delete[] m_PrioritisedSoundList;

    m_PhysicallyPlayingSoundList = NULL;
    m_ChannelPosition = NULL;
    m_PrioritisedSoundList = NULL;
}

void CAESoundManager::Reset()
{
    int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i].StopSound();
        }
    }
}

void CAESoundManager::PauseManually(bool On)
{
    m_bManualPause = On;
}

// optimisation: a channel's rays every few ms (two a frame at 60 fps) whatever the frame rate, a new sound's at once
static const int32 OCCLUSION_RAY_MS = 8;
static const int32 OCCLUSION_RAYS_MAX = 4;
// the new sounds that get theirs in a frame, the rest start with the next ones
static const int32 OCCLUSION_NEW_SOUNDS_MAX = 8;
static const float OCCLUSION_FADE_MS = 200.0f;
// closer there's nothing between, and the ray stops short of the sound, often on a wall or in a door
static const float OCCLUSION_MIN_DISTANCE = 2.0f;
static const float OCCLUSION_END_SHORT = 1.0f;
// behind a wall, -6 db and the highs cut, and under water, everything but the frontend's
static const float OCCLUSION_GAIN = 0.5f;
static const float OCCLUSION_GAIN_HF = 0.15f;
static const float UNDERWATER_GAIN = 0.7f;
static const float UNDERWATER_GAIN_HF = 0.05f;
// a car's, a ped's or a heli's sound as big as it, a big object's no bigger than this
static const float SOUND_MAX_RADIUS = 8.0f;

// how much of the wall's muffling the lighter materials have
static const float OCCLUSION_GLASS = 0.35f;
static const float OCCLUSION_THIN = 0.6f;

static float GetSurfaceOcclusion(uint32 surface)
{
    // poles, the sound goes round them
    if (surface == SURFACE_TYPE_LAMP_POST || surface == SURFACE_TYPE_SCAFFOLD_POLE)
        return 0.0f;
    if (g_surfaceInfos.IsGlass(surface))
        return OCCLUSION_GLASS;
    if (g_surfaceInfos.IsAudioWood(surface) || surface == SURFACE_TYPE_THIN_METAL_SHEET || surface == SURFACE_TYPE_CARDBOARDBOX || surface == SURFACE_TYPE_HEDGE)
        return OCCLUSION_THIN;
    return 1.0f;
}

// 0 to 1 by what's between: buildings and objects but the sound's own. Chain fences let it through
static float GetOcclusion(CAESound* pSound)
{
    CVector camPos = TheCamera.GetPosition();
    CVector toSound = *pSound->GetpPosition() - camPos;
    float distance = toSound.Magnitude();
    if (distance < OCCLUSION_MIN_DISTANCE)
        return 0.0f;
    CWorld::pIgnoreEntity = pSound->GetpPhysicalEntity();
    CVector end = camPos + toSound * ((distance - OCCLUSION_END_SHORT) / distance);
    CColPoint colPoint;
    CEntity* pHit = NULL;
    float occlusion = 0.0f;
    if (CWorld::ProcessLineOfSight(camPos, end, colPoint, pHit, true, false, false, true, false, true, false, false))
    {
        occlusion = GetSurfaceOcclusion(colPoint.GetSurfaceTypeB());
        if (occlusion < 1.0f && CWorld::ProcessLineOfSight(end, camPos, colPoint, pHit, true, false, false, true, false, true, false, false))
            occlusion = CMaths::Max(occlusion, GetSurfaceOcclusion(colPoint.GetSurfaceTypeB()));
    }
    else if (CWorld::ProcessLineOfSight(camPos, end, colPoint, pHit, true, false, false, true, false, false, false, false) && g_surfaceInfos.IsGlass(colPoint.GetSurfaceTypeB()))
        occlusion = OCCLUSION_GLASS;
    CWorld::pIgnoreEntity = NULL;
    return occlusion;
}

// eased to what the rays found, the main thread's: the world isn't for two to scan. A new sound behind a wall starts muffled,
// it waits for its ray
void CAESoundManager::UpdateOcclusion(int16 TimeElapsed)
{
    ZoneScopedN("UpdateOcclusion");

    float step = TimeElapsed / OCCLUSION_FADE_MS;
    int32 numNew = 0, numPlaying = 0;
    tSoundReference aPlaying[MAX_VIRTUAL_SOUNDS];
    for (int16 i = 0; i < m_nSoundsInUseEnd; i++)
    {
        CAESound& sound = m_VirtuallyPlayingSoundList[i];
        if (!sound.GetCurrentlyInUse())
            continue;
        float& occlusion = m_afOcclusion[i];
        float& target = m_afOcclusionTarget[i];
        if (target < 0.0f && sound.HasStarted() && !sound.GetRequestedStopped())
        {
            if (sound.GetFrontEnd())
                occlusion = target = 0.0f;
            else if (numNew++ < OCCLUSION_NEW_SOUNDS_MAX)
                occlusion = target = GetOcclusion(&sound);
        }
        if (!sound.GetPhysicallyPlaying())
            continue;
        aPlaying[numPlaying++] = i;
        if (target >= 0.0f)
            occlusion = occlusion < target ? CMaths::Min(occlusion + step, target) : CMaths::Max(occlusion - step, target);
    }

    if (TimeElapsed > 0)
        m_nOcclusionRayTime += TimeElapsed;
    int32 rays = m_nOcclusionRayTime / OCCLUSION_RAY_MS;
    if (rays >= OCCLUSION_RAYS_MAX)
    {
        rays = OCCLUSION_RAYS_MAX;
        m_nOcclusionRayTime = 0;
    }
    else
        m_nOcclusionRayTime -= rays * OCCLUSION_RAY_MS;
    for (int32 i = 0; i < rays; i++)
    {
        // as many turns as there are channels, however few of them play
        int32 turn = m_nNextOcclusionSound++ % m_AllocatedPhysicalChannels;
        if (turn < numPlaying && !m_VirtuallyPlayingSoundList[aPlaying[turn]].GetFrontEnd())
            m_afOcclusionTarget[aPlaying[turn]] = GetOcclusion(&m_VirtuallyPlayingSoundList[aPlaying[turn]]);
    }
}

// the street from inside a car, and the metres past the car over which it gets so: the car's and its people's own sounds stay
static const float IN_CAR_GAIN = 0.9f;
static const float IN_CAR_GAIN_HF = 0.6f;
static const float IN_CAR_FADE_DISTANCE = 3.0f;
static const float IN_CAR_FADE_MS = 400.0f;

// a car with a roof and doors. The handling's convertible flag is on many that have a roof
static bool IsClosedCar(CVehicle* pVehicle)
{
    if (pVehicle->GetVehicleType() != VEHICLE_TYPE_CAR && pVehicle->GetVehicleType() != VEHICLE_TYPE_MONSTERTRUCK)
        return false;
    if ((pVehicle->pHandling->mFlags & MF_NO_DOORS) || pVehicle->IsOpenTopCar())
        return false;
    switch (pVehicle->GetModelIndex())
    {
        case MODEL_FELTZER:
        case MODEL_WINDSOR:
        case MODEL_TUG:
            return false;
        case MODEL_MESA:
            return pVehicle->CarHasRoof();
    }
    return true;
}

void CAESoundManager::SetChannelLowPass(int32 nChannel, const tAEVoice& voice)
{
    const bool bFrontEnd = (voice.nFlags & AE_CHANNEL_FRONT_END) != 0;
    float gain = 1.0f, gainHF = voice.fGainHF;
    if (!bFrontEnd)
    {
        gainHF *= CAEAudioEnvironment::GetAirAbsorption((voice.vPosition - m_frame.listener.vCamera).Magnitude());
        gain = 1.0f + (OCCLUSION_GAIN - 1.0f) * voice.fOcclusion;
        gainHF *= 1.0f + (OCCLUSION_GAIN_HF - 1.0f) * voice.fOcclusion;
        if (m_frame.bUnderwater)
        {
            gain *= UNDERWATER_GAIN;
            gainHF *= UNDERWATER_GAIN_HF;
        }
    }
    float inCar = 0.0f;
    if (!bFrontEnd && m_frame.bCar)
    {
        float past = (voice.vPosition - m_frame.vCar).Magnitude() - m_frame.fCarRadius;
        inCar = m_frame.fInCar * CMaths::Clamp(past / IN_CAR_FADE_DISTANCE, 0.0f, 1.0f);
    }
    else if (!bFrontEnd || voice.bOutside)
        inCar = m_frame.fInCar;
    gain *= CMaths::Lerp(1.0f, IN_CAR_GAIN, inCar);
    gainHF *= CMaths::Lerp(1.0f, IN_CAR_GAIN_HF, inCar);
    AEAudioHardware.SetChannelLowPass(m_AudioHardwareHandle, nChannel, gain, gainHF);
}

int CAESoundManager::ThreadMain(void* pManager)
{
    CAESoundManager& manager = *(CAESoundManager*)pManager;
    for (;;)
    {
        SDL_WaitSemaphore(manager.m_pFrameGiven);
        if (manager.m_bStops)
            return 0;
        manager.ServiceChannels();
        SDL_SignalSemaphore(manager.m_pFrameDone);
    }
}

void CAESoundManager::WaitForChannels()
{
    if (!m_bGiven)
        return;
    ZoneScopedN("CAESoundManager::WaitForChannels");
    SDL_WaitSemaphore(m_pFrameDone);
    m_bGiven = false;
}

void CAESoundManager::ServiceHardware()
{
    WaitForChannels();
    AEAudioHardware.Service();
}

bool CAESoundManager::IsPaused()
{
    return CTimer::m_UserPause || CTimer::m_CodePause || m_bManualPause;
}

void CAESoundManager::Service(bool bWait)
{
    ZoneScopedN("CAESoundManager::Service");

    int16 i;
    int16 TimeElapsed;
    uint32 TimeNow;

    if (bWait)
        WaitForChannels();
    else if (m_bGiven)
    {
        if (!SDL_TryWaitSemaphore(m_pFrameDone))
            return;
        m_bGiven = false;
    }

    // optimisation: the loops stop past the last sound in use, RequestNewSound moves it on for what's requested meanwhile
    m_nSoundsInUseEnd = MAX_VIRTUAL_SOUNDS;
    while (m_nSoundsInUseEnd > 0 && !m_VirtuallyPlayingSoundList[m_nSoundsInUseEnd - 1].GetCurrentlyInUse())
        m_nSoundsInUseEnd--;

    if (IsPaused())
    {
        TimeNow = CTimer::GetCurrentTimeInPauseMode();
        if (!m_GamePausedLastFrame)
        {
            m_TimeLastCalledUnpaused = m_TimeLastCalled;
            m_TimeLastCalled = TimeNow;
            TimeElapsed = 0;
        }
        else
        {
            TimeElapsed = TimeNow - m_TimeLastCalled;
            m_TimeLastCalled = TimeNow;
        }
        m_GamePausedLastFrame = TRUE;
    }
    else
    {
        TimeNow = CTimer::GetTimeInMilliseconds();
        if (!m_GamePausedLastFrame)
        {
            TimeElapsed = TimeNow - m_TimeLastCalled;
        }
        else
        {
            TimeElapsed = TimeNow - m_TimeLastCalledUnpaused;
        }
        m_TimeLastCalled = CTimer::GetTimeInMilliseconds();
        m_GamePausedLastFrame = FALSE;
    }

    TakeStates(TimeElapsed);

    // after the play times, a sound that starts now starts at its beginning
    for (i = 0; i < m_nSoundsInUseEnd; i++)
    {
        CAESound& sound = m_VirtuallyPlayingSoundList[i];
        if (sound.GetCurrentlyInUse() && sound.GetAudioHardwareAware() && sound.GetDelay() > 0 && (!m_GamePausedLastFrame || sound.GetUnpausable()))
            sound.SetDelay(CMaths::Max(sound.GetDelay() - TimeElapsed, 0));
    }

    for (i = 0; i < m_nSoundsInUseEnd; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse() && m_VirtuallyPlayingSoundList[i].HasStarted())
        {
            if (m_VirtuallyPlayingSoundList[i].GetPlayTime() == -1)
            {
                m_VirtuallyPlayingSoundList[i].SoundHasFinished();
            }
        }
    }

    for (i = 0; i < m_nSoundsInUseEnd; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse() && m_VirtuallyPlayingSoundList[i].GetDelay() == 0)
        {
            m_VirtuallyPlayingSoundList[i].UpdateParameters(m_VirtuallyPlayingSoundList[i].GetPlayTime());
        }
    }

    CVehicle* pCar = FindPlayerVehicle();
    float fInCarStep = CMaths::Max(TimeElapsed, 0) / IN_CAR_FADE_MS;
    if (pCar && IsClosedCar(pCar))
        m_fInCar = CMaths::Min(m_fInCar + fInCarStep, 1.0f);
    else
        m_fInCar = CMaths::Max(m_fInCar - fInCarStep, 0.0f);
    m_frame.bCar = pCar != NULL;
    if (pCar)
    {
        m_frame.vCar = pCar->GetPosition();
        m_frame.fCarRadius = pCar->GetBoundRadius();
    }

    // a new device is opened by the thread the first one was
    AEAudioHardware.ServiceMixer();
    m_frame.reverb = CAEAudioEnvironment::UpdateMixer();

    if (CExtraSettings::Get(EXTRA_SETTING_OCCLUSION) != 0)
        UpdateOcclusion(TimeElapsed);

    GiveFrame();
    if (bWait)
        WaitForChannels();
}

void CAESoundManager::TakeStates(int16 TimeElapsed)
{
    for (int16 i = 0; i < m_nSoundsInUseEnd; i++)
    {
        CAESound& sound = m_VirtuallyPlayingSoundList[i];
        if (!sound.GetCurrentlyInUse())
            continue;

        const tAEVoiceState& state = m_aStates[i];
        const bool bKnown = m_bStatesNew && state.nId == m_aIds[i];
        if (bKnown)
        {
            sound.SetPhysicallyPlaying(state.bOnChannel);
            if (state.bOnChannel)
                sound.SetPlayTime(state.nPlayTime);
            sound.SetAudioHardwareAware(TRUE);
            if (sound.GetStartPercentage())
            {
                sound.SetIndividualEnvironment(SOUND_START_PERCENTAGE, FALSE);
                if (!state.bOnChannel)
                    sound.SetPlayTime(sound.GetPlayTime() * state.nLength / 100.0f);
            }
        }

        if (bKnown && sound.HasStarted())
            sound.UpdatePlayTime(state.nLength, state.nLoopStart, IsPaused() && !sound.GetUnpausable() ? 0 : TimeElapsed);
    }
    m_bStatesNew = false;
}

void CAESoundManager::GiveFrame()
{
    ZoneScopedN("CAESoundManager::GiveFrame");

    const bool bPaused = IsPaused();
    const bool bOcclusion = CExtraSettings::Get(EXTRA_SETTING_OCCLUSION) != 0;
    m_frame.listener = CAEAudioEnvironment::GetListener();
    m_frame.bUnderwater = bOcclusion && CWeather::UnderWaterness >= 0.5f;
    m_frame.fInCar = m_fInCar;
    m_frame.nVoices = m_nSoundsInUseEnd;
    for (int32 i = 0; i < m_frame.nVoices; i++)
    {
        CAESound& sound = m_VirtuallyPlayingSoundList[i];
        tAEVoice& voice = m_frame.aVoices[i];
        if (!sound.GetCurrentlyInUse())
        {
            voice.nId = 0;
            continue;
        }

        CEntity* pEntity = sound.GetpPhysicalEntity();
        voice.nId = m_aIds[i];
        voice.nBankSlot = sound.GetBankSlotID();
        voice.nSound = sound.GetSoundID();
        voice.nPlayTime = sound.GetPlayTime();
        voice.nFlags = (sound.GetFrontEnd() * AE_CHANNEL_FRONT_END) | (sound.GetStartPercentage() * AE_CHANNEL_START_PERCENTAGE) |
                       (sound.GetMusicMastered() * AE_CHANNEL_MUSIC_MASTERED) | (sound.GetUnduckable() * AE_CHANNEL_UNDUCKABLE) |
                       (sound.GetUncompressable() * AE_CHANNEL_UNCOMPRESSABLE) | (sound.GetRolledOff() * AE_CHANNEL_ROLLED_OFF) |
                       (sound.GetSmoothDucking() * AE_CHANNEL_SMOOTH_DUCKING) | (sound.GetForcedFront() * AE_CHANNEL_FORCED_FRONT) |
                       ((sound.GetFrontEnd() && sound.GetUnpausable()) * AE_CHANNEL_FRONT_END_UNPAUSABLE);
        voice.vPosition = *sound.GetpPosition();
        voice.fVolume = sound.GetEmittedVolume() - sound.GetHeadroom();
        voice.fRollOff = sound.GetRollOffFactor();
        voice.fFrequency = sound.GetRelativePlaybackFrequencyWithDoppler() * sound.GetSlowMoFrequencyScalingFactor();
        voice.fRelativeFrequency = sound.GetRelativeFrequency();
        voice.fGainHF = sound.GetGainHF();
        voice.fRadius = pEntity && !sound.GetFrontEnd() ? CMaths::Min(pEntity->GetBoundRadius(), SOUND_MAX_RADIUS) : 0.0f;
        voice.fOcclusion = bOcclusion ? CMaths::Max(m_afOcclusion[i], 0.0f) : 0.0f;
        voice.bStarted = sound.HasStarted();
        voice.bStopped = sound.GetRequestedStopped();
        voice.bHeld = bOcclusion && m_afOcclusionTarget[i] < 0.0f;
        voice.bPaused = bPaused && !sound.GetUnpausable();
        voice.bUncancellable = sound.GetUncancellable();
        voice.bPlayPhysically = sound.GetPlayPhysically();
        voice.bOutside = sound.GetOutside();

        if (sound.GetFrameDelay() > 0 && !voice.bPaused)
            sound.SetFrameDelay(sound.GetFrameDelay() - 1);
    }

    AEAudioHardware.GiveSettings();
    m_bStatesNew = true;
    if (!m_pThread)
    {
        ServiceChannels();
        return;
    }
    m_bGiven = true;
    SDL_SignalSemaphore(m_pFrameGiven);
}

// the sounds that are loud enough get the channels, and the channels what's heard. The sound thread's, it knows only the frame
void CAESoundManager::ServiceChannels()
{
    ZoneScopedN("CAESoundManager::ServiceChannels");

    int16 i, j, k, l;
    const int16 numVoices = (int16)m_frame.nVoices;
    const tAEVoice* aVoices = m_frame.aVoices;
    float afVolumes[MAX_VIRTUAL_SOUNDS];
    CVector avPositions[MAX_VIRTUAL_SOUNDS];
    bool abOnChannel[MAX_VIRTUAL_SOUNDS] = {};

    if (m_frame.reverb.nKind == tAEReverbChange::UNDERWATER)
        AEAudioMixer.SetUnderwaterReverb();
    else if (m_frame.reverb.nKind == tAEReverbChange::SET)
        AEAudioMixer.SetReverb(m_frame.reverb.reverb);

    for (i = 0; i < numVoices; i++)
    {
        const tAEVoice& voice = aVoices[i];
        m_aStates[i].nId = voice.nId;
        m_aStates[i].bOnChannel = false;
        if (!voice.nId)
            continue;
        AEAudioHardware.RequestVirtualChannelSoundInfo(i, voice.nSound, voice.nBankSlot);
        avPositions[i] = voice.vPosition;
        afVolumes[i] = voice.fVolume;
        if (!(voice.nFlags & AE_CHANNEL_FRONT_END))
        {
            avPositions[i] = CAEAudioEnvironment::GetPositionRelativeToListener(m_frame.listener, voice.vPosition);
            afVolumes[i] +=
                CAEAudioEnvironment::GetDistanceAttenuation(avPositions[i].Magnitude() / voice.fRollOff) + CAEAudioEnvironment::GetDirectionalMikeAttenuation(avPositions[i]);
        }
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        m_PrioritisedSoundList[i] = -1;
        tSoundReference ref = m_PhysicallyPlayingSoundList[i].GetSoundReference();
        if (ref == -1)
            continue;
        const bool bSame = ref < numVoices && aVoices[ref].nId == m_aChannelIds[i];
        if (bSame && !aVoices[ref].bStopped)
        {
            abOnChannel[ref] = true;
            continue;
        }
        AEAudioHardware.StopSound(m_AudioHardwareHandle, i);
        m_PhysicallyPlayingSoundList[i].SetSoundReference(-1);
        if (bSame)
        {
            m_aStates[ref].bOnChannel = true;
            m_aStates[ref].nPlayTime = -1;
        }
    }

    tSoundReference FirstFreeSlot = 0;
    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        tSoundReference ref = m_PhysicallyPlayingSoundList[i].GetSoundReference();
        if (ref != -1 && aVoices[ref].bUncancellable)
            m_PrioritisedSoundList[FirstFreeSlot++] = ref;
    }

    for (i = 0; i < numVoices; i++)
    {
        const tAEVoice& voice = aVoices[i];
        if (!voice.nId || voice.bStopped || !voice.bStarted || (abOnChannel[i] && voice.bUncancellable))
            continue;

        for (j = m_AllocatedPhysicalChannels - 1; j >= FirstFreeSlot; j--)
        {
            if (m_PrioritisedSoundList[j] != -1)
                break;
        }

        for (k = j; k >= FirstFreeSlot; k--)
        {
            tSoundReference ref = m_PrioritisedSoundList[k];
            if (afVolumes[i] < afVolumes[ref] && voice.bPlayPhysically <= aVoices[ref].bPlayPhysically)
                break;
        }

        if (k != m_AllocatedPhysicalChannels - 1)
        {
            for (l = m_AllocatedPhysicalChannels - 1; l > k + 1; l--)
                m_PrioritisedSoundList[l] = m_PrioritisedSoundList[l - 1];
            m_PrioritisedSoundList[k + 1] = i;
        }
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        tSoundReference ref = m_PhysicallyPlayingSoundList[i].GetSoundReference();
        if (ref == -1)
            continue;
        for (j = 0; j < m_AllocatedPhysicalChannels; j++)
        {
            if (ref == m_PrioritisedSoundList[j])
                break;
        }

        if (j != m_AllocatedPhysicalChannels)
        {
            m_PrioritisedSoundList[j] = -1;
        }
        else
        {
            m_PhysicallyPlayingSoundList[i].SetSoundReference(-1);
            AEAudioHardware.StopSound(m_AudioHardwareHandle, i);
        }
    }

    int16 NextChannel = 0;
    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        tSoundReference ref = m_PrioritisedSoundList[i];
        if (ref == -1)
            continue;
        while (NextChannel < m_AllocatedPhysicalChannels && m_PhysicallyPlayingSoundList[NextChannel].GetSoundReference() != -1)
            NextChannel++;
        if (NextChannel == m_AllocatedPhysicalChannels)
            break;
        const tAEVoice& voice = aVoices[ref];
        m_PhysicallyPlayingSoundList[NextChannel].SetSoundReference(ref);
        m_aChannelIds[NextChannel] = voice.nId;
        AEAudioHardware.PlaySound(m_AudioHardwareHandle, NextChannel, voice.nSound, voice.nBankSlot, voice.nPlayTime, voice.nFlags, voice.fRelativeFrequency);
    }

    uint64 channelsHeld = 0;
    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        tSoundReference ref = m_PhysicallyPlayingSoundList[i].GetSoundReference();
        if (ref == -1)
            continue;
        const tAEVoice& voice = aVoices[ref];
        if (voice.bHeld)
            channelsHeld |= 1ull << i;
        AEAudioHardware.SetChannelVolume(m_AudioHardwareHandle, i, voice.bPaused ? AE_VOLUME_SILENT : afVolumes[ref], FALSE);
        AEAudioHardware.SetChannelFrequencyScalingFactor(m_AudioHardwareHandle, i, voice.bPaused ? 0.0f : voice.fFrequency);
        AEAudioHardware.SetChannelPosition(m_AudioHardwareHandle, i, &avPositions[ref], FALSE);
        SetChannelLowPass(i, voice);
        AEAudioHardware.SetChannelRadius(m_AudioHardwareHandle, i, voice.fRadius);
    }

    AEAudioHardware.RescaleChannelVolumes();
    AEAudioHardware.ServiceChannels(~(channelsHeld << m_AudioHardwareHandle));
    AEAudioHardware.ServiceBanks();

    AEAudioHardware.GetVirtualChannelSoundLengths(m_VirtualChannelSoundLengths);
    AEAudioHardware.GetVirtualChannelSoundLoopStartTimes(m_VirtualChannelSoundLoopStartTimes);
    for (i = 0; i < numVoices; i++)
    {
        m_aStates[i].nLength = m_VirtualChannelSoundLengths[i];
        m_aStates[i].nLoopStart = m_VirtualChannelSoundLoopStartTimes[i];
    }
    AEAudioHardware.GetChannelPlayTimes(m_AudioHardwareHandle, m_ChannelPosition);
    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
    {
        tSoundReference ref = m_PhysicallyPlayingSoundList[i].GetSoundReference();
        if (ref == -1)
            continue;
        m_aStates[ref].bOnChannel = true;
        m_aStates[ref].nPlayTime = m_ChannelPosition[i];
        if (m_ChannelPosition[i] == -1)
            m_PhysicallyPlayingSoundList[i].SetSoundReference(-1);
    }
}

CAESound* CAESoundManager::RequestNewSound(CAESound* pRequestedSound, int32 nDelay)
{
    ZoneScopedN("CAESoundManager::RequestNewSound");

    int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (!m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            m_VirtuallyPlayingSoundList[i] = *pRequestedSound;
            pRequestedSound->UnregisterWithPhysicalEntity();
            m_VirtuallyPlayingSoundList[i].NewVPSLentry();
            m_VirtuallyPlayingSoundList[i].SetDelay(nDelay);
            if (i >= m_nSoundsInUseEnd)
                m_nSoundsInUseEnd = i + 1;
            m_afOcclusion[i] = m_afOcclusionTarget[i] = -1.0f;

            if (!++m_nLastId)
                m_nLastId = 1;
            m_aIds[i] = m_nLastId;

            break;
        }
    }

    if (i < MAX_VIRTUAL_SOUNDS)
        return &m_VirtuallyPlayingSoundList[i];

    return NULL;
}

int16 CAESoundManager::AreSoundsPlayingInBankSlot(int16 BankSlotID)
{
    int16 i;
    bool VirtuallyPlaying = FALSE;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetBankSlotID() == BankSlotID)
            {
                if (m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying())
                    return AE_SOUND_PHYSICALLY_PLAYING;
                VirtuallyPlaying = TRUE;
            }
        }
    }

    if (VirtuallyPlaying)
        return AE_SOUND_VIRTUALLY_PLAYING;

    return AE_SOUND_NOT_PLAYING;
}

int16 CAESoundManager::AreSoundsOfThisEventPlayingForThisEntity(int16 nAudioEvent, CAEAudioEntity* pAudioEntity)
{
    int16 i;
    bool VirtuallyPlaying = FALSE;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent && m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity)
            {
                if (m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying())
                    return AE_SOUND_PHYSICALLY_PLAYING;
                VirtuallyPlaying = TRUE;
            }
        }
    }

    if (VirtuallyPlaying)
        return AE_SOUND_VIRTUALLY_PLAYING;

    return AE_SOUND_NOT_PLAYING;
}

int16 CAESoundManager::AreSoundsOfThisEventPlayingForThisEntityAndPhysical(int16 nAudioEvent, CAEAudioEntity* pAudioEntity, CPhysical* pPhysical)
{
    int16 i;
    bool VirtuallyPlaying = FALSE;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent && m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity &&
                m_VirtuallyPlayingSoundList[i].GetpPhysicalEntity() == (CEntity*)pPhysical)
            {
                if (m_VirtuallyPlayingSoundList[i].GetPhysicallyPlaying())
                    return AE_SOUND_PHYSICALLY_PLAYING;
                VirtuallyPlaying = TRUE;
            }
        }
    }

    if (VirtuallyPlaying)
        return AE_SOUND_VIRTUALLY_PLAYING;

    return AE_SOUND_NOT_PLAYING;
}

void CAESoundManager::CancelSoundsOfThisEventPlayingForThisEntity(int16 nAudioEvent, CAEAudioEntity* pAudioEntity)
{
    int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent && m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity)
            {
                m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
            }
        }
    }
}

void CAESoundManager::CancelSoundsOfThisEventPlayingForThisEntityAndPhysical(int16 nAudioEvent, CAEAudioEntity* pAudioEntity, CPhysical* pPhysical)
{
    int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetAudioEvent() == nAudioEvent && m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity &&
                m_VirtuallyPlayingSoundList[i].GetpPhysicalEntity() == (CEntity*)pPhysical)
            {
                m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
            }
        }
    }
}

void CAESoundManager::CancelSoundsInBankSlot(int16 BankSlotID, bool Forget)
{
    int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetBankSlotID() == BankSlotID)
            {
                if (Forget)
                    m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
                else
                    m_VirtuallyPlayingSoundList[i].StopSound();
            }
        }
    }
}

void CAESoundManager::CancelSoundsOwnedByAudioEntity(CAEAudioEntity* pAudioEntity, bool Forget)
{
    int16 i;

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        if (m_VirtuallyPlayingSoundList[i].GetCurrentlyInUse())
        {
            if (m_VirtuallyPlayingSoundList[i].GetpAudioEntity() == pAudioEntity)
            {
                if (Forget)
                    m_VirtuallyPlayingSoundList[i].StopSoundAndForget();
                else
                    m_VirtuallyPlayingSoundList[i].StopSound();
            }
        }
    }
}

void CAESoundManager::GetDebugStats(int32* pNumSounds, int32* pNumPlaying, int32* pNumChannels)
{
    *pNumSounds = 0;
    *pNumPlaying = 0;
    for (int i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        const CAESound& sound = m_VirtuallyPlayingSoundList[i];
        if (!sound.m_bCurrentlyInUse)
            continue;
        (*pNumSounds)++;
        if (sound.m_bPhysicallyPlaying)
            (*pNumPlaying)++;
    }
    *pNumChannels = m_AllocatedPhysicalChannels;
}
