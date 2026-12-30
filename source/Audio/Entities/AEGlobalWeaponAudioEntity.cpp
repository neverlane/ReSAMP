#include "AEGlobalWeaponAudioEntity.h"

#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../Peds/Player.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Entity/Physical.h"
#include "../../World/Weather/Weather.h"
#include "../AESoundManager.h"
#include "../AudioEngine.h"
#include "../GameAudioEvents.h"
#include "../Hardware/AEAudioHardware.h"
#include "../Hardware/AEAudioUtility.h"
#include "../SoundBankSlots.h"
#include "../SoundBanks.h"
#include "../Sounds.h"

float gfRocketFrequencyVariations[3] = {1.08f, 1.0f, 0.92f};

CAESound* pFogHorn;
CAESound* pWaterfall[3];

void CAEGlobalWeaponAudioEntity::UpdateParameters(CAESound* pSound, int16 PlayTime)
{
    if (PlayTime == -1)
    {
        if (pSound == pFogHorn)
        {
            pFogHorn = NULL;
        }
        else
        {
            for (int i = 0; i < 3; i++)
            {
                if (pSound == pWaterfall[i])
                {
                    pWaterfall[i] = NULL;
                    break;
                }
            }
        }
    }

    // the gun tails and loops it plays need the weapon entity's handling
    CAEWeaponAudioEntity::UpdateParameters(pSound, PlayTime);
}

void CAEGlobalWeaponAudioEntity::PickAmbientGunFire(int32& GunShots, eWeaponType& Weapon, int32& Delay)
{
    switch (CAEAudioUtility::GetRandomNumberInRange(0, 1))
    {
        case 0:
            GunShots = CAEAudioUtility::GetRandomNumberInRange(4, 14);
            Weapon = WEAPONTYPE_AK47;
            Delay = CAEAudioUtility::GetRandomNumberInRange(90, 350);
            break;
        case 1:
            GunShots = CAEAudioUtility::GetRandomNumberInRange(2, 4);
            Weapon = WEAPONTYPE_PISTOL;
            Delay = CAEAudioUtility::GetRandomNumberInRange(500, 1200);
            break;
    }
}

void CAEGlobalWeaponAudioEntity::ProjectileFire(eWeaponType WeaponType, CPhysical* pParentPhysical, tAudioEvent AudioEvent)
{
    int8 MissileFrequencyIndex;
    float fEventVolume = (float)m_pAudioEventVolumes[AudioEvent];

    switch (WeaponType)
    {
        case WEAPONTYPE_ROCKET:
        case WEAPONTYPE_ROCKET_HS:
            MissileFrequencyIndex = (m_nLastMissileFrequencyIndex + 1) % 3;

            m_nLastMissileFrequencyIndex = MissileFrequencyIndex;

            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN))
            {
                if (!AudioEngine.IsLoadingTuneActive())
                    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN);
                return;
            }

            ScratchSound.Initialise(SND_BANK_SLOT_WEAPON_GEN, SND_GENRL_WEAPONS_ROCKET_LAUNCH, this, pParentPhysical->GetPosition(), fEventVolume - 8.0f, 3.0f,
                                    gfRocketFrequencyVariations[MissileFrequencyIndex], 1.0f, 0, 0x80, 0.02f, 0);
            ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
            AESoundManager.RequestNewSound(&ScratchSound);

            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN);
                return;
            }

            ScratchSound.Initialise(SND_BANK_SLOT_VEHICLE_GEN, SND_GENRL_VEHICLE_GEN_THRUST, this, pParentPhysical->GetPosition(), fEventVolume, 3.0f,
                                    1.25f * gfRocketFrequencyVariations[MissileFrequencyIndex], 1.0f, 0, 0x80, 0.02f, 0);
            ScratchSound.RegisterWithPhysicalEntity(pParentPhysical);
            AESoundManager.RequestNewSound(&ScratchSound);
            break;
    }
}

void CAEGlobalWeaponAudioEntity::ServiceAmbientGunFire()
{
    static int32 State = 0;
    static int32 GunShots;
    static eWeaponType Weapon;
    static int32 Delay, LastTime = CTimer::GetTimeInMilliseconds();
    CAESound LocalSound;
    static CVector vFogHornPosition(-2683.0f, 1445.0f, 37.0f);
    static CVector vFogHornPosition2(-2683.0f, 1804.0f, 69.0f);
    static const float fFogHornRadiusSqr = 4000000.0f;
    static const float AE_FOG_HORN_VOLUME = 12.0f;
    static const float AE_FOG_HORN_ROLL_OFF = 60.0f;
    static const int32 AE_FOG_HORN_LENGTH = 5000;
    static const int32 AE_FOG_HORN_FULL_VOLUME_LENGTH = 5000;
    static const int32 AE_SECOND_FOG_HORN_DELAY = 6500;
    static const float AE_FOG_HORN_VOLUME_DEC = 3.3f;
    static const float AE_FOG_HORN_FREQ = 1.0f;
    static const float AE_FOG_HORN_FREQ_2 = 1.2f;

    static CVector vWaterfallPosition1(2075.3f, 1925.9f, 13.0f);
    static CVector vWaterfallPosition2(2085.8f, 1905.5f, 11.3f);
    static CVector vWaterfallPosition3(2091.5f, 1888.9f, 11.1f);

    static const float AE_WATERFALL_VOLUME = -3.0f;
    static const float AE_WATERFALL_FREQ = 1.0f;
    static const float AE_WATERFALL_ROLL_OFF = 2.5f;
    static const float fWaterfallRadiusSqr = 10000.0f;
    static const float AE_WATERFALL_ANTIPHASE_FREQ = 0.01f;

    float fDistanceToFogHornSqr;
    float fDistanceToWaterfallSqr;

    // State: 0 idle (starts ambient gunfire in LA, the fog horn in SF's fog, the waterfall in Vegas), 1 gunfire,
    // 2 the first fog horn, 3 the wait before the second, 4 the second, 5 the waterfall playing
    switch (State)
    {
        case 0:
            if (CWeather::WeatherRegion == WEATHERREGION_LA)
            {
                if (CTimer::IsTick30Period(0x400))            // every 1024 ticks of 30 Hz, at any frame rate as at 30 fps
                {
                    m_pGunFirePhysical->SetPosition(TheCamera.GetPosition());
                    float Angle = CGeneral::GetRandomNumberInRange(0.0f, TWOPI);
                    float Dist = CGeneral::GetRandomNumberInRange(40.0f, 80.0f);
                    m_pGunFirePhysical->GetPosition().x += Dist * CMaths::Cos(Angle);
                    m_pGunFirePhysical->GetPosition().y += Dist * CMaths::Sin(Angle);
                    m_pGunFirePhysical->GetPosition().z = CMaths::Min(m_pGunFirePhysical->GetPosition().z, 20.0f);
                    State = 1;
                    PickAmbientGunFire(GunShots, Weapon, Delay);
                }
            }
            else if (CWeather::WeatherRegion != WEATHERREGION_VEGAS)
            {
                if (CWeather::WeatherRegion != WEATHERREGION_DESERT)
                {
                    if (CWeather::Foggyness_SF >= 0.5f)
                    {
                        if (CTimer::IsTick30Period(0x400))            // every 1024 ticks of 30 Hz, at any frame rate as at 30 fps
                        {
                            fDistanceToFogHornSqr = (TheCamera.GetPosition() - vFogHornPosition).MagnitudeSqr();
                            if (fDistanceToFogHornSqr < fFogHornRadiusSqr)
                            {
                                // the fog horn plays from the horn slot, but the test is on the frontend bank
                                if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
                                {
                                    if (!pFogHorn)
                                    {
                                        LocalSound.Initialise(SND_BANK_SLOT_HORN_AND_SIREN, SND_GENRL_HORN_GOODFOGHORN, this, vFogHornPosition, AE_FOG_HORN_VOLUME, 1.0f, 1.0f,
                                                              1.0f, 0, 0, 0.0f, 0);
                                        LocalSound.SetRelativeFrequency(AE_FOG_HORN_FREQ);
                                        LocalSound.SetRollOffFactor(AE_FOG_HORN_ROLL_OFF);
                                        LocalSound.SetEnvironment(4);
                                        pFogHorn = AESoundManager.RequestNewSound(&LocalSound);

                                        LastTime = CTimer::GetTimeInMilliseconds();
                                        State = 2;
                                    }
                                }
                            }
                        }
                    }
                }
            }
            else
            {
                fDistanceToWaterfallSqr = (TheCamera.GetPosition() - vWaterfallPosition2).MagnitudeSqr();
                if (fDistanceToWaterfallSqr < fWaterfallRadiusSqr)
                {
                    if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS))
                    {
                        if (!pWaterfall[0] && !pWaterfall[1] && !pWaterfall[2])
                        {
                            LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_WATER_LOOP, this, vWaterfallPosition1, AE_WATERFALL_VOLUME, 1.0f, 1.0f, 1.0f, 0, 0,
                                                  0.0f, 0);
                            LocalSound.SetRelativeFrequency(AE_WATERFALL_FREQ);
                            LocalSound.SetRollOffFactor(AE_WATERFALL_ROLL_OFF);
                            LocalSound.SetEnvironment(4);
                            pWaterfall[0] = AESoundManager.RequestNewSound(&LocalSound);

                            LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_WATER_LOOP, this, vWaterfallPosition2, AE_WATERFALL_VOLUME, 1.0f, 1.0f, 1.0f, 0, 0,
                                                  0.0f, 0);
                            LocalSound.SetRelativeFrequency(AE_WATERFALL_FREQ + AE_WATERFALL_ANTIPHASE_FREQ);
                            LocalSound.SetRollOffFactor(AE_WATERFALL_ROLL_OFF);
                            LocalSound.SetEnvironment(4);
                            pWaterfall[1] = AESoundManager.RequestNewSound(&LocalSound);

                            LocalSound.Initialise(SND_BANK_SLOT_COLLISIONS, SND_GENRL_COLLISIONS_WATER_LOOP, this, vWaterfallPosition3, AE_WATERFALL_VOLUME, 1.0f, 1.0f, 1.0f, 0, 0,
                                                  0.0f, 0);
                            LocalSound.SetRelativeFrequency(AE_WATERFALL_FREQ - AE_WATERFALL_ANTIPHASE_FREQ);
                            LocalSound.SetRollOffFactor(AE_WATERFALL_ROLL_OFF);
                            LocalSound.SetEnvironment(4);
                            pWaterfall[2] = AESoundManager.RequestNewSound(&LocalSound);
                            State = 5;
                        }
                    }
                }
            }
            break;
        case 1:
            // no ambient gunfire: the shots are always cancelled
            if ((uint32)(LastTime + Delay) <= CTimer::GetTimeInMilliseconds())
            {
                State = 0;
                LastTime = CTimer::GetTimeInMilliseconds();
            }
            break;
        case 2:
            if (CTimer::GetTimeInMilliseconds() > (uint32)(LastTime + AE_FOG_HORN_LENGTH))
            {
                if (pFogHorn)
                    pFogHorn->StopSound();
                State = 3;
            }
            else if (CTimer::GetTimeInMilliseconds() > (uint32)(LastTime + AE_FOG_HORN_FULL_VOLUME_LENGTH))
            {
                if (pFogHorn)
                    pFogHorn->SetEmittedVolume(pFogHorn->GetEmittedVolume() - AE_FOG_HORN_VOLUME_DEC * CTimer::GetTimeStepRatio30());
            }
            break;
        case 3:
            if (CTimer::GetTimeInMilliseconds() > (uint32)(LastTime + AE_SECOND_FOG_HORN_DELAY))
            {
                if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME) && !pFogHorn)
                {
                    LocalSound.Initialise(SND_BANK_SLOT_HORN_AND_SIREN, SND_GENRL_HORN_GOODFOGHORN, this, vFogHornPosition2, AE_FOG_HORN_VOLUME, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                    LocalSound.SetRelativeFrequency(AE_FOG_HORN_FREQ_2);
                    LocalSound.SetRollOffFactor(AE_FOG_HORN_ROLL_OFF);
                    LocalSound.SetEnvironment(4);
                    pFogHorn = AESoundManager.RequestNewSound(&LocalSound);

                    LastTime = CTimer::GetTimeInMilliseconds();
                    State = 4;
                }
            }
            break;
        case 4:
            if (CTimer::GetTimeInMilliseconds() > (uint32)(LastTime + AE_FOG_HORN_LENGTH))
            {
                if (pFogHorn)
                    pFogHorn->StopSound();
                State = 0;
            }
            else if (CTimer::GetTimeInMilliseconds() > (uint32)(LastTime + AE_FOG_HORN_FULL_VOLUME_LENGTH))
            {
                if (pFogHorn)
                    pFogHorn->SetEmittedVolume(pFogHorn->GetEmittedVolume() - AE_FOG_HORN_VOLUME_DEC * CTimer::GetTimeStepRatio30());
            }
            break;
        case 5:
            fDistanceToWaterfallSqr = (TheCamera.GetPosition() - vWaterfallPosition2).MagnitudeSqr();
            if (CWeather::WeatherRegion != WEATHERREGION_VEGAS || fDistanceToWaterfallSqr > fWaterfallRadiusSqr)
            {
                for (int i = 0; i < 3; i++)
                {
                    if (pWaterfall[i])
                        pWaterfall[i]->StopSound();
                }
                State = 0;
            }
            break;
    }
}

void CAEGlobalWeaponAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, eWeaponType WeaponType, CPhysical* pParentPhysical)
{
    if (pParentPhysical)
    {
        switch (AudioEvent)
        {
            case AUDIO_EVENT_WEAPON_FIRE:
            case AUDIO_EVENT_WEAPON_FIRE_PLANE:
                WeaponFire(WeaponType, pParentPhysical, AudioEvent);
                break;
            case AUDIO_EVENT_WEAPON_RELOAD_A:
            case AUDIO_EVENT_WEAPON_RELOAD_B:
                WeaponReload(WeaponType, pParentPhysical, AudioEvent);
                break;
            case AUDIO_EVENT_PROJECTILE_FIRE:
                ProjectileFire(WeaponType, pParentPhysical, AudioEvent);
                break;
        }
    }
}
