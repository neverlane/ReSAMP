#pragma once

#include "../../Core/_types.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../AEBasicDefinitions.h"
#include "AEAudioEntity.h"
#include "AETwinLoopSoundManager.h"

class CAESound;
class CEntity;
class CPhysical;
class CPlayerPed;
class CVehicle;

// the engine sounds, m_EngineSounds' indices
enum
{
    AE_SOUND_ENGINE_OFF,
    AE_SOUND_CAR_REV,
    AE_SOUND_CAR_ID,
    AE_SOUND_PLAYER_CRZ,
    AE_SOUND_PLAYER_AC,
    AE_SOUND_PLAYER_OFF,
    AE_SOUND_PLAYER_REVERSE,
    AE_SOUND_NITRO1,
    AE_SOUND_NITRO2,
    AE_SOUND_STEAM,
    AE_SOUND_FUCKED,
    AE_SOUND_MOVING_PARTS,
    AE_SOUND_ENGINE_MAX
};

// tVehicleAudioSettings::RadioType
enum
{
    AE_RADIO,
    AE_RADIO_NONE,
    AE_RADIO_OFF,
    AE_RADIO_ES,
    AE_RADIO_TAXI,
};

struct tVehicleAudioSettings
{
    int8 VehicleAudioType;
    short PlayerBank;
    short DummyBank;
    int8 BassSetting;
    float BassFactor;
    float EnginePitch;
    int8 HornType;
    float HornPitch;
    int8 DoorType;
    int8 EngineUpgrade;
    int8 RadioStation;
    int8 RadioType;
    int8 VehicleAudioTypeForName;
    float EngineVolumeOffset;
};

typedef struct
{
    int16 EngineSoundType;
    CAESound* SoundPtr;
} tEngineSound;

typedef struct
{
    int16 BankId;
    int16 NumberOfUsers;
} tDummyEngineSlot;

class cVehicleParams
{
public:
    int32 nBaseVehicleType;
    float fDistSqr;
    CVehicle* pVehicle;
    cTransmission* pTransmission;
    float fSpeed;
    int16 ThisAccel;
    int16 ThisBrake;
    float fAbsSpeed;
    float fZOverSpeed;
    float fSpeedRatio;
    float fPrevSpeed;
    // the speed at the last 30 hz tick, fPrevSpeed the one before
    float fTickSpeed;
    uint8 RealGear;
    bool bHandbrakeOn;
    float fRealRevsRatio;
    float fWheelSpin;
    int16 NumGears;
    uint8 NumDriveWheelsOnGround;
    uint8 NumDriveWheelsOnGroundLastFrame;
    tWheelState* pWheelState;
    cVehicleParams()
    {
        nBaseVehicleType = -1;
        fDistSqr = 0.0f;
        pVehicle = NULL;
        pTransmission = NULL;
        fSpeed = 0.0f;
        ThisAccel = 0;
        ThisBrake = 0;
        fAbsSpeed = 0.0f;
        fSpeedRatio = 0.0f;
        fPrevSpeed = 0.0f;
        fTickSpeed = 0.0f;
        RealGear = 0;
        bHandbrakeOn = FALSE;
        fRealRevsRatio = 0.0f;
        fWheelSpin = 0.0f;
    }
};

// what's between CPhysical and pHandling in CVehicle
class CAEVehicleAudioEntity : public CAEAudioEntity
{
public:
    int16 m_nStallCounter;
    static CPlayerPed* s_pPlayerDriver;
    static CVehicle* s_pPlayerAttachedForRadio;
    tVehicleAudioSettings m_VehicleAudioSetting;
    static tDummyEngineSlot s_DummyEngineSlots[10];
    static tVehicleAudioSettings* s_pVehicleAudioSettingsForRadio;
    static int16 s_NextDummyEngineSlot;

private:
    bool m_bInitialised;
    bool m_bPlayerDriven;
    bool m_bPlayerOnlyAttached;
    bool m_bPlayerDriverAboutToExit;
    bool m_bWreckedVehicle;
    int8 m_State;
    uint8 m_AudioGear;
    float m_CrzCount;
    float m_fTickSpeed;
    bool m_bSingleGear;
    int16 m_nRainHitCount;
    int16 m_nStalledCount;
    uint32 m_nSwapStalledTime;
    bool m_bSilentStalled;
    bool m_bHelicoptorDisabled;
    bool m_bHornOn;
    bool m_bSirenOn;
    bool m_bFastSirenOn;
    float m_HornVolume;
    bool m_bUsesSiren;
    uint32 m_TimeSplashLastTriggered;
    uint32 m_TimeBeforeAllowAccelerate;
    uint32 m_TimeBeforeAllowCruise;
    float m_fEventVolume;
    int16 m_DummyEngineBank;
    int16 m_PlayerEngineBank;
    int16 m_DummySlot;
    tEngineSound m_EngineSounds[12];
    int16 m_ACPlayPositionThisFrame;
    int16 m_ACPlayPositionLastFrame;
    int16 m_FramesAgoACLooped;
    int16 m_ACPlayPercentWhenStopped;
    uint32 m_TimeACStopped;
    int16 m_ACPlayPositionWhenStopped;
    int16 m_SurfaceSoundID;
    CAESound* m_SurfaceSoundPtr;
    int16 m_RoadNoiseSoundID;
    CAESound* m_RoadNoiseSoundPtr;
    int16 m_FlatTyreSoundID;
    CAESound* m_FlatTyreSoundPtr;
    int16 m_ReverseSoundID;
    CAESound* m_ReverseSoundPtr;
    CAESound* m_HornSoundPtr;
    CAESound* m_SirenSoundPtr;
    CAESound* m_FastSirenSoundPtr;
    CAETwinLoopSoundEntity m_SkidSound;
    float m_CurrentRotorFrequency;
    float m_CurrentDummyEngineVolume;
    float m_CurrentDummyEngineFrequency;
    float m_fMovingPartSmoothedSpeed;
    float m_fFadeIn;
    float m_fFadeOut;
    bool m_bNitroOnLastFrame;
    bool m_bFreeWheelLastFrame;
    float m_CurrentNitroRatio;
    static bool s_HelicoptorsDisabled;

public:
    CAEVehicleAudioEntity();
    ~CAEVehicleAudioEntity()
    {
        if (m_bInitialised)
            Terminate();
    }
    void AddAudioEvent(tAudioEvent AudioEvent, float fParam1);
    void AddAudioEvent(tAudioEvent AudioEvent, CEntity* pEntity);
    virtual void UpdateParameters(CAESound* pSound, int16 PlayTime);
    static void StaticInitialise();
    static tVehicleAudioSettings* StaticGetPlayerVehicleAudioSettingsForRadio();
    static tVehicleAudioSettings GetVehicleAudioSettings(int16 ModelId);
    static void DisableHelicoptors();
    static void EnableHelicoptors();
    void Initialise(CEntity* pVehicle);
    void Terminate();
    // in it or attached to it
    static CVehicle* FindVehicleOfPlayer();
    void Service();
    uint32 GetTimeACStopped()
    {
        return m_TimeACStopped;
    }
    int16 GetACPlayPercentWhenStopped()
    {
        return m_ACPlayPercentWhenStopped;
    }
    void PlayerAboutToExitVehicleAsDriver();
    void DisableHelicoptor();
    void EnableHelicoptor();
    void TurnOnRadioForVehicle();
    void TurnOffRadioForVehicle();
    bool IsPlayerDriverInAnotherVehicle();

private:
    void ProcessVehicle(CPhysical* pObject);
    void ProcessDummyVehicleEngine(cVehicleParams& VehicleParams);
    void ProcessPlayerVehicleEngine(cVehicleParams& vp);
    void ProcessDummyStateTransition(int16 NewState, float fRatio, cVehicleParams& vp);
    void ProcessVehicleSkidding(cVehicleParams& VehicleParams);
    void ProcessVehicleRoadNoise(cVehicleParams& VehicleParams);
    void ProcessVehicleFlatTyre(cVehicleParams& VehicleParams);
    void ProcessReverseGear(cVehicleParams& VehicleParams);
    void CancelVehicleEngineSound(int16 SoundType);
    void UpdateVehicleEngineSound(int16 SoundType, float Frequency, float VehicleRelativeVolume);
    void StartVehicleEngineSound(int16 SoundType, float Frequency, float Volume);
    float GetVolumeForDummyIdle(float fRatio, float fFadeRatio);
    float GetFrequencyForDummyIdle(float fRatio, float fFadeRatio);
    float GetVolumeForDummyRev(float fRatio, float fFadeRatio);
    float GetFrequencyForDummyRev(float fRatio, float fFadeRatio);
    void PlaySkidSound(int16 SurfaceSoundID, float Frequency, float VehicleRelativeVolume);
    void PlayRoadNoiseSound(int16 RoadNoiseSoundID, float Frequency, float VehicleRelativeVolume);
    void PlayFlatTyreSound(int16 FlatTyreSoundID, float Frequency, float VehicleRelativeVolume);
    void PlayReverseSound(int16 ReverseSoundID, float Frequency, float VehicleRelativeVolume);
    void UpdateGasPedalAudio(CVehicle* pVehicle, int32 nVehicleType);
    int16 RequestNewPlayerCarEngineSound(int16 SoundType, float Frequency, float VehicleRelativeVolume);
    void JustGotInVehicleAsDriver();
    void JustGotOutOfVehicleAsDriver();
    void JustWreckedVehicle();
    void GetAccelAndBrake(cVehicleParams& vp);
    bool JustFinishedAccelerationLoop();
    float GetFreqForPlayerEngineSound(cVehicleParams& vp, int16 SoundType);
    float GetFreqForIdle(float fRatio);
    float GetVolForPlayerEngineSound(cVehicleParams& vp, int16 SoundType);
    float GetVehicleDriveWheelSkidValue(CVehicle* pVehicle, int32 WheelState, float fGasPedalAudioRevs, cTransmission* pTransmission, float fSpeed);
    float GetVehicleNonDriveWheelSkidValue(CVehicle* pVehicle, int32 WheelState, cTransmission* pTransmission, float fSpeed);
    bool IsAccInhibited(cVehicleParams& vp);
    bool IsAccInhibitedForLowSpeed(cVehicleParams& vp);
    bool IsAccInhibitedForTime();
    void InhibitAccForTime(uint32 Time);
    bool IsCrzInhibitedForTime();
    void InhibitCrzForTime(uint32 Time);
    void ProcessRainOnVehicle(cVehicleParams& VehicleParams);
    void ProcessNitro(cVehicleParams& vp);
    void ProcessAircraft(cVehicleParams& vp);
    CVector GetAircraftNearPosition();
    void PlayAircraftSound(int16 SoundType, int16 SlotID, int16 SoundID, float Volume, float Frequency);
    void ProcessPlayerJet(cVehicleParams& vp);
    void ProcessPlayerProp(cVehicleParams& vp);
    void ProcessPlayerHeli(cVehicleParams& vp);
    void ProcessPlayerSeaPlane(cVehicleParams& vp);
    void ProcessDummyJet(cVehicleParams& vp);
    void ProcessDummyProp(cVehicleParams& vp);
    void ProcessAIProp(cVehicleParams& vp);
    void ProcessDummyHeli(cVehicleParams& vp);
    void ProcessAIHeli(cVehicleParams& vp);
    void ProcessDummySeaPlane(cVehicleParams& vp);
    void ProcessGenericJet(bool bEngineOn, cVehicleParams& vp, float fEngineSpeed, float fAccelRatio, float fBrakeRatio, float fStalledVolume, float fStalledFrequency);
    void ProcessPlayerBicycle(cVehicleParams& vp);
    void ProcessDummyBicycle(cVehicleParams& vp);
    void PlayBicycleSound(int16 SoundType, int16 SlotID, int16 SoundID, float Volume, float Frequency);
    float GetBaseVolumeForBicycleTyre(float fRatio);
    float GetFlyingMetalVolume(CPhysical* pPhysical);
    void ProcessVehicleSirenAlarmHorn(cVehicleParams& VehicleParams);
    void GetHornState(bool* pbHornOn, cVehicleParams& VehicleParams);
    void GetSirenState(bool* pbSirenOn, bool* pbFastSirenOn, cVehicleParams& VehicleParams);
    void PlayHornOrSiren(bool bHornOn, bool bSirenOn, bool bFastSirenOn, cVehicleParams& VehicleParams);
    void ProcessBoatEngine(cVehicleParams& VehicleParams);
    void UpdateBoatSound(int16 SoundType, int16 SlotID, int16 SoundID, float Frequency, float Volume);
    void StopGenericEngineSound(int16 SoundType);
    void ProcessBoatMovingOverWater(cVehicleParams& VehicleParams);
    void ProcessDummyTrainEngine(cVehicleParams& VehicleParams);
    void UpdateTrainSound(int16 SoundType, int16 SlotID, int16 SoundID, float Frequency, float Volume);
    void ProcessTrainTrackSound(cVehicleParams& VehicleParams);
    void ProcessPlayerTrainBrakes(cVehicleParams& VehicleParams);
    void PlayTrainBrakeSound(int16 SurfaceSoundID, float Frequency, float VehicleRelativeVolume);
    void ProcessSpecialVehicle(cVehicleParams& VehicleParams);
    void ProcessDummyRCPlane(cVehicleParams& vp);
    void ProcessDummyRCHeli(cVehicleParams& vp);
    void ProcessDummyRCCar(cVehicleParams& vp);
    void ProcessDummyHovercraft(cVehicleParams& vp);
    void ProcessDummyGolfCart(cVehicleParams& vp);
    void ProcessPlayerCombine(cVehicleParams& vp);
    void ProcessEngineDamage(cVehicleParams& vp);
    void UpdateGenericVehicleSound(int16 SoundType, int16 SlotID, int16 BankID, int16 SoundID, float fFrequency, float fVolume, float fRollOff);
    void ProcessMovingParts(cVehicleParams& vp);

public:
    static int16 RequestBankSlot(int16 BankId);
    static void StoppedUsingBankSlot(int16 AbsoluteBankSlotId);
    static bool DoesBankSlotContainThisBank(int16 AbsoluteBankSlotId, int16 DummyEngineBank);
    static int16 DemandBankSlot(int16 BankId);
};
