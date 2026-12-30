#pragma once

#include "../../Core/_types.h"
#include "../../Weapons/WeaponInfo.h"
#include "../AEBasicDefinitions.h"
#include "AEAudioEntity.h"

class CAESound;
class CPhysical;

class CAEWeaponAudioEntity : public CAEAudioEntity
{
    bool m_bMiniGunSpinActive;
    bool m_bMiniGunFireActive;
    int8 m_nLastWeaponPlaneFrequencyIndex;
    int8 m_nMiniGunState;
    int8 m_nChainsawState;
    uint32 m_nLastFlameThrowerFireTimeMs;
    uint32 m_nLastSprayCanFireTimeMs;
    uint32 m_nLastFireExtFireTimeMs;
    uint32 m_nLastMiniGunFireTimeMs;
    uint32 m_nLastChainsawEventTimeMs;
    uint32 m_nLastGunFireTimeMs;
    CPhysical* m_pLastGunFirePhysical;            // only compared: the global entity plays every plane's guns
    CAESound* m_pFlameThrowerIdleGasLoopSound;

public:
    CAEWeaponAudioEntity()
    {
        m_nLastFlameThrowerFireTimeMs = 0;
        m_nLastSprayCanFireTimeMs = 0;
        m_nLastFireExtFireTimeMs = 0;
        m_pFlameThrowerIdleGasLoopSound = NULL;
        m_nLastWeaponPlaneFrequencyIndex = 0;
        m_nLastMiniGunFireTimeMs = 0;
        m_bMiniGunSpinActive = false;
        m_bMiniGunFireActive = false;
        m_nLastChainsawEventTimeMs = 0;
        m_nLastGunFireTimeMs = 0;
        m_pLastGunFirePhysical = NULL;
    }
    ~CAEWeaponAudioEntity() {}
    virtual void UpdateParameters(CAESound* pSound, int16 PlayTime);
    void Initialise();
    void Terminate();
    void Reset();

protected:
    void WeaponFire(eWeaponType WeaponType, CPhysical* pParentPhysical, tAudioEvent AudioEvent);
    void WeaponReload(eWeaponType WeaponType, CPhysical* pParentPhysical, tAudioEvent AudioEvent);
    void PlayFlameThrowerIdleGasLoop(CPhysical* pParentPhysical);
    void StopFlameThrowerIdleGasLoop();
    void ReportChainsawEvent(CPhysical* pParentPhysical, tAudioEvent AudioEvent);
    void ReportStealthKill(eWeaponType WeaponType, CPhysical* pParentPhysical, tAudioEvent AudioEvent);

private:
    bool PlayGunSounds(CPhysical* pParentPhysical, int16 DryFireID, int16 SubID, int16 MainLeftID, int16 MainRightID, int16 TailID, tAudioEvent AudioEvent, float fVolumeOffsetdB,
                       float fPrimaryFrequencyScalingFactor, float fTailFrequencyScalingFactor);
    void PlayFlameThrowerSounds(CPhysical* pParentPhysical, int16 DryFireID, int16 FlameID, tAudioEvent AudioEvent, float fVolumeOffsetdB, float fFrequencyScalingFactor);
    void PlayWeaponLoopSound(CPhysical* pParentPhysical, int16 LoopSoundID, tAudioEvent AudioEvent, float fVolumeOffsetdB, float fFrequencyScalingFactor, int SoundCategory);
    void PlayCameraSound(CPhysical* pParentPhysical, tAudioEvent AudioEvent, float fVolumeOffsetdB);
    void PlayMiniGunFireSounds(CPhysical* pParentPhysical, tAudioEvent AudioEvent);
    void PlayMiniGunStopSound(CPhysical* pParentPhysical);
    void PlayChainsawStopSound(CPhysical* pParentPhysical);
    void PlayGoggleSound(short SoundID, tAudioEvent AudioEvent);
};
