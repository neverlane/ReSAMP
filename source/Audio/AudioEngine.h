#pragma once

#include "../Core/_types.h"
#include "../Weapons/WeaponInfo.h"
#include "AEBasicDefinitions.h"
#include "Entities/AECollisionAudioEntity.h"
#include "Entities/AEDoorAudioEntity.h"
#include "Entities/AEFrontendAudioEntity.h"
#include "Entities/AEPedSpeechAudioEntity.h"
#include "Entities/AEScriptAudioEntity.h"
#include "Entities/AEVehicleAudioEntity.h"

class CAEGlobalWeaponAudioEntity;
class CEntity;
class CObject;
class CPed;
class CPhysical;
class CVector;
class CVehicle;

class CAudioEngine
{
    int32 m_nAudioStreamClientHandle;
    CAEFrontendAudioEntity m_FrontendAudioEntity;
    CAEScriptAudioEntity m_ScriptAudioEntity;
    CAECollisionAudioEntity m_CollisionAudioEntity;
    CAEGlobalWeaponAudioEntity* m_pGlobalWeaponAudioEntity;
    CAEDoorAudioEntity m_GlobalDoorAudioEntity;

public:
    CAudioEngine() {}
    ~CAudioEngine() {}
    bool Initialise();
    void Service();
    bool IsLoadingTuneActive();
    void InitialisePostLoading();
    void Reset();
    void Restart();
    void Shutdown();
    void SetMusicMasterVolume(int8 Volume);
    void SetEffectsMasterVolume(int8 Volume);
    void SetMusicFaderScalingFactor(float fScalingFactor);
    void SetEffectsFaderScalingFactor(float fScalingFactor);
    void SetStreamFaderScalingFactor(float fScalingFactor);
    void SetNonStreamFaderScalingFactor(float fScalingFactor);
    void DisableEffectsLoading();
    void EnableEffectsLoading();
    void ReportFrontendAudioEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fFrequencyScaling);
    void ReportCollision(CEntity* pEntityA, CEntity* pEntityB, uint8 SurfaceA, uint8 SurfaceB, CVector& vPosition, CVector* pvNormal, float fImpulseMagnitude, float fRelVelSqr,
                         bool bForceOneShot, bool bForceLooping);
    void ReportBulletHit(CEntity* pHitEntity, uint8 HitSurface, CVector& vPosition, float fAngleOfIncidence);
    void ReportObjectDestruction(CEntity* pEntity);
    void ReportGlassCollisionEvent(tAudioEvent AudioEvent, CVector& vPosition);
    void ReportWaterSplash(CPhysical* pPhysical, float fForcedVolumeOffsetdB, bool bForceSplash);
    void ReportWaterSplash(CVector vPosition, float fForcedVolumeOffsetdB);
    void ReportWeaponEvent(tAudioEvent AudioEvent, eWeaponType WeaponType, CPhysical* pParentPhysical);
    void ReportDoorMovement(CPhysical* pDoor);
    void StartRadio(int8 Station, int8 BassSetting);
    void StartRadio(tVehicleAudioSettings* pSettings);
    void StopRadio(tVehicleAudioSettings* pSettings, bool bForceStop);
    void RetuneRadio(int8 Station);
    void SetRadioAutoRetuneOnOff(bool On);
    void SetBassEnhanceOnOff(bool On);
    void SetRadioBassSetting(int8 Setting);
    void InitialiseRadioStationID(int8 Station);
    bool IsRadioOn();
    bool HasRadioRetuneJustStarted();
    bool IsRadioRetuneInProgress();
    GxtChar* GetRadioStationName(int8 Station);
    void GetRadioStationNameKey(int8 Station, char* KeyName);
    void DisplayRadioStationName();
    int8 GetCurrentRadioStationID();
    bool IsVehicleRadioActive();
    bool IsAmbienceTrackActive();
    void StopAmbienceTrack(bool bWaitForFinish);
    bool DoesAmbienceTrackOverrideRadio();
    bool IsAmbienceRadioActive();
    void PreloadMissionAudio(uint8 Slot, tAudioEvent ScriptSlotAudioEvent);
    uint8 GetMissionAudioLoadingStatus(uint8 Slot);
    void PlayLoadedMissionAudio(uint8 Slot);
    bool IsMissionAudioSampleFinished(uint8 Slot);
    tAudioEvent GetMissionAudioEvent(uint8 Slot);
    CVector* GetMissionAudioPosition(uint8 Slot);
    void ClearMissionAudio(uint8 Slot);
    void SetMissionAudioPosition(uint8 Slot, CVector& vPosition);
    void AttachMissionAudioToPhysical(uint8 Slot, CPhysical* pPhysical);
    void AttachMissionAudioToPed(uint8 Slot, CPed* pPed);
    void ReportMissionAudioEvent(uint16 Event, CVector& vPosition);
    void ReportMissionAudioEvent(uint16 Event, CObject* pObject);
    void ReportMissionAudioEvent(uint16 Event, CPed* pPed);
    void ReportMissionAudioEvent(uint16 Event, CPhysical* pPhysical, float fVolumeOffsetdB, float fFrequencyScaling);
    void PauseAllSounds();
    void ResumeAllSounds();
};

// defined in AudioEngine.cpp
extern "C" CAudioEngine AudioEngine;
