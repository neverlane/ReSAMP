#include "AEWeatherAudioEntity.h"

#include "../../Collision/ColPoint.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../Network/NetGame.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Game.h"
#include "../../World/Weather/Weather.h"
#include "../../World/World.h"
#include "../../World/ZoneCull.h"
#include "../AESoundManager.h"
#include "../GameAudioEvents.h"
#include "../Hardware/AEAudioHardware.h"
#include "../Hardware/AEAudioUtility.h"
#include "../SoundBankSlots.h"
#include "../SoundBanks.h"
#include "../Sounds.h"
#include "AETwinLoopSoundManager.h"

#include <tracy/Tracy.hpp>

// the weather's own tags for its sounds (CAESound::SetAudioEvent), which UpdateParameters tests: GameAudioEvents'
// values, but not its names (AddAudioEvent's AUDIO_EVENT_THUNDER is one)
#define AE_WEATHER_SOUND_THUNDER_NEAR 1
#define AE_WEATHER_SOUND_THUNDER_DISTANT 2
#define AE_WEATHER_SOUND_CITY_NOISE 3
#define AE_WEATHER_SOUND_WIND_LEFT 4
#define AE_WEATHER_SOUND_WIND_RIGHT 5

CAETwinLoopSoundEntity CAEWeatherAudioEntity::m_sRainSoundL;
CAETwinLoopSoundEntity CAEWeatherAudioEntity::m_sRainSoundR;

void CAEWeatherAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER);
}

void CAEWeatherAudioEntity::StaticReset()
{
    m_sfRainVolume = AE_VOLUME_SILENT;

    if (m_sRainSoundL.GetCurrentlyInUse())
        m_sRainSoundL.StopSoundAndForget();
    if (m_sRainSoundR.GetCurrentlyInUse())
        m_sRainSoundR.StopSoundAndForget();
}

void CAEWeatherAudioEntity::Service()
{
    ZoneScopedN("CAEWeatherAudioEntity::Service");

    int16 RainDropSoundID;
    float fNewRainVolume, fRainDropVolume;
    CVector vLeft(-1.0f, 0.0f, 0.0f);
    CVector vLeft65(-0.906f, 0.423f, 0.0f);
    CVector vLeft115(-0.906f, -0.423f, 0.0f);
    CVector vRight(1.0f, 0.0f, 0.0f);
    CVector vRight65(0.906f, 0.423f, 0.0f);
    CVector vRight115(0.906f, -0.423f, 0.0f);
    CVector vRainDropPosition;
    CAESound newSound;

    // the update stops them at once while the server mutes outdoor ambience
    if (CGame::currArea == AREA_MAIN_MAP && !(pNetGame && CNetGame::ms_bOutdoorAmbienceDisabled))
    {
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AE_WEATHER_SOUND_CITY_NOISE, this))
        {
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
            {
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, this, vLeft65, -50.0f, 1.0f, 1.0f, 1.0f, 0, 0x1005, 0.0f, 0);
                newSound.SetAudioEvent(AE_WEATHER_SOUND_CITY_NOISE);
                AESoundManager.RequestNewSound(&newSound);

                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, this, vRight65, -50.0f, 1.0f, 1.0f, 1.0f, 0, 0x1025, 0.0f, 50);
                newSound.SetAudioEvent(AE_WEATHER_SOUND_CITY_NOISE);
                AESoundManager.RequestNewSound(&newSound);
            }
            else
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME);
        }
    }

    if (CWeather::Rain <= 0.0f || CCullZones::PlayerNoRain() || CCullZones::CamNoRain() || CGame::currArea)
        fNewRainVolume = AE_VOLUME_SILENT;
    else
    {
        m_sfRainVolume = MAX(m_sfRainVolume, -50.0f);
        fNewRainVolume = m_pAudioEventVolumes[AUDIO_EVENT_RAIN] + CMaths::Log10((CWeather::Rain - 0.2f > 0.0f ? CWeather::Rain - 0.2f : 0.0f) / 0.8f) * 20.0f;
    }

    // the volume's steps are per 30 fps frame
    if (fNewRainVolume < m_sfRainVolume)
        m_sfRainVolume = MAX(m_sfRainVolume - 0.5f * CTimer::GetTimeStepRatio30(), fNewRainVolume);
    else if (fNewRainVolume > m_sfRainVolume)
        m_sfRainVolume = MIN(m_sfRainVolume + 0.5f * CTimer::GetTimeStepRatio30(), fNewRainVolume);

    if (fNewRainVolume == AE_VOLUME_SILENT && m_sfRainVolume <= -50.0f)
    {
        m_sfRainVolume = AE_VOLUME_SILENT;

        if (m_sRainSoundL.GetCurrentlyInUse())
            m_sRainSoundL.StopSoundAndForget();
        if (m_sRainSoundR.GetCurrentlyInUse())
            m_sRainSoundR.StopSoundAndForget();
    }
    else
    {
        if (!m_sRainSoundL.GetCurrentlyInUse())
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER);
                return;
            }

            m_sRainSoundL.Initialise(SND_BANK_SLOT_WEATHER, SND_GENRL_RAIN_RAINSHORT, SND_GENRL_RAIN_RAINLONG, this, 65, 350, 0, 0);
            m_sRainSoundL.PlayTwinLoopSound(vLeft65, m_sfRainVolume, 1.0f, 1.0f, 1.0f, 35);
        }
        else
        {
            m_sRainSoundL.UpdateTwinLoopSound(vLeft65, m_sfRainVolume, 1.0f);

            if (m_sRainSoundL.DoSoundsSwitchThisFrame())
            {
                RainDropSoundID = m_snLastRainDropSoundID + 1;
                if (RainDropSoundID > SND_GENRL_RAIN_DROP10)
                    RainDropSoundID = SND_GENRL_RAIN_DROP01;

                fRainDropVolume = m_sfRainVolume + -15.0f + CAEAudioUtility::GetRandomNumberInRange(-6.0f, 6.0f);

                if (CAEAudioUtility::ResolveProbability(0.5f))
                    vRainDropPosition = vLeft65;
                else
                    vRainDropPosition = vLeft115;

                newSound.Initialise(SND_BANK_SLOT_WEATHER, RainDropSoundID, this, vRainDropPosition, fRainDropVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetEnvironment(3);
                AESoundManager.RequestNewSound(&newSound);

                m_snLastRainDropSoundID = RainDropSoundID;
            }
        }

        if (!m_sRainSoundR.GetCurrentlyInUse())
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER);
                return;
            }

            m_sRainSoundR.Initialise(SND_BANK_SLOT_WEATHER, SND_GENRL_RAIN_RAINLONG, SND_GENRL_RAIN_RAINSHORT, this, 65, 350, 50, 50);
            m_sRainSoundR.PlayTwinLoopSound(vRight65, m_sfRainVolume, 1.0f, 1.0f, 1.0f, 35);
        }
        else
        {
            m_sRainSoundR.UpdateTwinLoopSound(vRight65, m_sfRainVolume, 1.0f);

            if (m_sRainSoundR.DoSoundsSwitchThisFrame())
            {
                RainDropSoundID = m_snLastRainDropSoundID + 1;
                if (RainDropSoundID > SND_GENRL_RAIN_DROP10)
                    RainDropSoundID = SND_GENRL_RAIN_DROP01;

                fRainDropVolume = m_sfRainVolume + -15.0f + CAEAudioUtility::GetRandomNumberInRange(-6.0f, 6.0f);

                if (CAEAudioUtility::ResolveProbability(0.5f))
                    vRainDropPosition = vRight65;
                else
                    vRainDropPosition = vRight115;

                newSound.Initialise(SND_BANK_SLOT_WEATHER, RainDropSoundID, this, vRainDropPosition, fRainDropVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
                newSound.SetEnvironment(3);
                AESoundManager.RequestNewSound(&newSound);

                m_snLastRainDropSoundID = RainDropSoundID;
            }
        }
    }
}

static const float AE_WIND_MIN_VOLUME = -33.0f;
static const float AE_WIND_VOLUME_STEP_UP_SIZE = 0.6f;
static const float AE_WIND_VOLUME_STEP_DOWN_SIZE = 0.6f;
static const float AE_WIND_MAX_VOLUME = 21.0f;
static const float AE_WIND_MAX_FREQ = 1.2f;
static const float AE_WIND_FREQ_STEP_UP_SIZE = 0.1f;
static const float AE_WIND_FREQ_STEP_DOWN_SIZE = 0.1f;
static float sfWindOffset;
static bool sbWindOffset = true;
static float sfWindFreq;
static float sfOldFreqLeft = 1.0f;
static const float AE_SWITCH_PROBABILITY = 0.07f;
static float fWindRatioLowerRange[3][2] = {{0.0f, 0.0f}, {0.3f, 0.4f}, {1.0001f, 0.5f}};
static float fWindRatioUpperRange[3][2] = {{0.0f, 0.5f}, {0.3f, 1.0f}, {1.0001f, 1.0f}};

float gfThunderFrequencyVariations[3] = {1.15f, 1.0f, 0.85f};

float CAEWeatherAudioEntity::m_sfRainVolume = AE_VOLUME_SILENT;
int16 CAEWeatherAudioEntity::m_snLastRainDropSoundID = SND_GENRL_RAIN_DROP01;

// outside the main map the volume steps down by AE_WIND_VOLUME_STEP_DOWN_SIZE, the city noise's too; the right
// side's distance is from vLeftStartOffset
void CAEWeatherAudioEntity::UpdateParameters(CAESound* pSound, int16 PlayTime)
{
    uint32 FadeInMs;
    float fCityNoiseVolumeBoost = 0.0f;
    float fCityNoiseFrequencyScaling = 1.0f;
    float fEventVolume, fLinearVolume, fMaxWindVolume, fOldEmittedVolume, fMaxCityNoiseVolume;
    float fRelativeVelocity = 0.0f;
    static float fCityNoiseVolumeBoostResidueLeft = 0.0f;
    static float fCityNoiseVolumeBoostResidueRight = 0.0f;
    // sa-mp: PlayerPlaySound 1 runs this as if in an interior
    bool bOutside = CGame::currArea == AREA_MAIN_MAP && !(pNetGame && CNetGame::ms_bOutdoorAmbienceDisabled);
    CVector vLeft65(-0.906f, 0.423f, 0.0f);
    CVector vRight65;
    CVector vPlayerMoveSpeed(0.0f, 0.0f, 0.0f);
    CVector vEntityMoveSpeed(0.0f, 0.0f, 0.0f);
    CVector vRelativeMoveSpeed;
    static CEntity* pLastEntityLeft = NULL;
    static CEntity* pLastEntityRight = NULL;
    float fHeightRatio, fWindRatioLower, fWindRatioUpper, fWind, fWindRatio;

    if (PlayTime <= 0)
        return;

    if (pSound->GetAudioEvent() == AE_WEATHER_SOUND_THUNDER_NEAR)
    {
        fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_THUNDER] + CMaths::Log10((CWeather::LightningDuration * 0.75f / 20.0f + 0.25)) * 20.0f;
        FadeInMs = (uint32)((1.0f - CWeather::LightningDuration / 20.0f) * 500.0f) + 100;

        if ((uint32)PlayTime <= FadeInMs)
            pSound->SetEmittedVolume(fEventVolume + CMaths::Log10((float)PlayTime / FadeInMs) * 20.0f);
        else if ((uint32)PlayTime <= FadeInMs + 200 && fEventVolume > 0.0f)
        {
            fLinearVolume = CMaths::Pow(10.0f, fEventVolume / 20.0f);
            pSound->SetEmittedVolume(CMaths::Log10(fLinearVolume + (1.0f - fLinearVolume) * (PlayTime - FadeInMs) / 200.0f) * 20.0f);
        }
        else
            pSound->SetEmittedVolume(MIN(fEventVolume, 0.0f));
        return;
    }
    else if (pSound->GetAudioEvent() == AE_WEATHER_SOUND_WIND_LEFT || pSound->GetAudioEvent() == AE_WEATHER_SOUND_WIND_RIGHT)
    {
        fHeightRatio = 0.0f > ((TheCamera.GetPosition().z / 500.0f) > 1.0f ? 1.0f : (TheCamera.GetPosition().z / 500.0f))
                           ? 0.0f
                           : ((TheCamera.GetPosition().z / 500.0f) > 1.0f ? 1.0f : (TheCamera.GetPosition().z / 500.0f));
        fWindRatioLower = CAEAudioUtility::GetPiecewiseLinear(fHeightRatio, 3, fWindRatioLowerRange);
        fWindRatioUpper = CAEAudioUtility::GetPiecewiseLinear(fHeightRatio, 3, fWindRatioUpperRange);
        fWind = 0.0f > (1.0f < CWeather::WindClipped ? 1.0f : CWeather::WindClipped) ? 0.0f : (1.0f < CWeather::WindClipped ? 1.0f : CWeather::WindClipped);
        fWindRatio = fWindRatioLower + (fWindRatioUpper - fWindRatioLower) * fWind;

        if (CAEAudioUtility::ResolveProbability(AE_SWITCH_PROBABILITY))
            sbWindOffset = !sbWindOffset;

        sfWindOffset = AE_WIND_MAX_VOLUME * sbWindOffset * fWindRatio;
        sfWindFreq = AE_WIND_MAX_FREQ * sbWindOffset * fWindRatio;

        if (bOutside)
        {
            fMaxWindVolume = AE_WIND_MIN_VOLUME + sfWindOffset;

            fOldEmittedVolume = pSound->GetEmittedVolume();
            if (fOldEmittedVolume < fMaxWindVolume)
                pSound->SetEmittedVolume(MIN(fOldEmittedVolume + AE_WIND_VOLUME_STEP_UP_SIZE, fMaxWindVolume));
            else if (fOldEmittedVolume > fMaxWindVolume)
                pSound->SetEmittedVolume(MAX(fOldEmittedVolume - AE_WIND_VOLUME_STEP_DOWN_SIZE, fMaxWindVolume));

            if (sfOldFreqLeft < sfWindFreq)
                sfOldFreqLeft = MIN(sfOldFreqLeft + AE_WIND_FREQ_STEP_UP_SIZE, sfWindFreq);
            else if (sfOldFreqLeft > sfWindFreq)
                sfOldFreqLeft = MAX(sfOldFreqLeft - AE_WIND_FREQ_STEP_DOWN_SIZE, 1.0f);

            pSound->SetRelativeFrequency(sfOldFreqLeft);
            return;
        }
    }
    else if (pSound->GetAudioEvent() == AE_WEATHER_SOUND_CITY_NOISE)
    {
        if (bOutside)
        {
            fMaxCityNoiseVolume = m_pAudioEventVolumes[AUDIO_EVENT_CITY_NOISE];

            CVector vCentre = TheCamera.GetPosition();
            CPlayerPed* pPlayerPed = FindPlayerPed();
            if (pPlayerPed)
                vCentre.z = pPlayerPed->GetPosition().z;

            CVector vLeftStartOffset = TheCamera.GetRight();
            vLeftStartOffset.Normalise();
            CVector vLeftEndOffset = vLeftStartOffset * 4.0f;

            CEntity* pEntity = NULL;
            CColPoint CamColPoint;

            if (*pSound->GetpPosition() == vLeft65)
            {
                CWorld::ProcessLineOfSight(vCentre + vLeftStartOffset, vCentre + vLeftEndOffset, CamColPoint, pEntity, true, true, false, true, true, false, false, false);

                if (pEntity && pEntity != pLastEntityLeft && CMaths::Abs(TheCamera.GetPosition().z - vCentre.z) < 6.0f)
                {
                    if (pPlayerPed && pPlayerPed->m_nPedFlags.bInVehicle && pPlayerPed->m_pMyVehicle)
                        vPlayerMoveSpeed = pPlayerPed->m_pMyVehicle->GetMoveSpeed();

                    if (pEntity->GetIsPhysical())
                        vEntityMoveSpeed = ((CPhysical*)pEntity)->GetMoveSpeed();

                    CVector vFront = TheCamera.GetForward();
                    vFront.Normalise();
                    vRelativeMoveSpeed = DotProduct(vPlayerMoveSpeed, vFront) * vFront - DotProduct(vEntityMoveSpeed, vFront) * vFront;
                    fRelativeVelocity = vRelativeMoveSpeed.Magnitude();

                    if (fRelativeVelocity > 0.35f)
                    {
                        float fVelocityScalingFactor = MIN((fRelativeVelocity - 0.35f) / (1.3f - 0.35f), 1.0f);
                        CVector vRelativeDistance = vCentre + vLeftStartOffset - CamColPoint.GetPosition();
                        float fDistanceScalingFactor = 1.0f - vRelativeDistance.Magnitude() / 6.0f;
                        fCityNoiseVolumeBoost = CMaths::Log10(fDistanceScalingFactor * fVelocityScalingFactor) * 20.0f + 30.0f;
                        fCityNoiseFrequencyScaling = (fVelocityScalingFactor * 1.75f) + 1.75f;
                    }
                }

                fOldEmittedVolume = pSound->GetEmittedVolume();
                if (fOldEmittedVolume < fMaxCityNoiseVolume + fCityNoiseVolumeBoost)
                {
                    pSound->SetEmittedVolume(MIN(fOldEmittedVolume + fCityNoiseVolumeBoost + 0.3f * CTimer::GetTimeStepRatio30(), fMaxCityNoiseVolume + fCityNoiseVolumeBoost));
                    fCityNoiseVolumeBoostResidueLeft = fCityNoiseVolumeBoost;
                }
                else if (fOldEmittedVolume > fMaxCityNoiseVolume + fCityNoiseVolumeBoost)
                {
                    if (fCityNoiseVolumeBoostResidueLeft > 0.0f)
                    {
                        pSound->SetEmittedVolume(
                            MAX(fOldEmittedVolume - 0.3f * CTimer::GetTimeStepRatio30() - MIN(1.3f * CTimer::GetTimeStepRatio30(), fCityNoiseVolumeBoostResidueLeft),
                                fMaxCityNoiseVolume - MIN(1.3f * CTimer::GetTimeStepRatio30(), fCityNoiseVolumeBoostResidueLeft)));
                        fCityNoiseVolumeBoostResidueLeft -= MIN(1.3f * CTimer::GetTimeStepRatio30(), fCityNoiseVolumeBoostResidueLeft);
                    }
                    else
                        pSound->SetEmittedVolume(MAX(fOldEmittedVolume - 0.3f * CTimer::GetTimeStepRatio30(), fMaxCityNoiseVolume));
                }
                pLastEntityLeft = pEntity;
                pSound->SetRelativeFrequency(fCityNoiseFrequencyScaling);
            }
            else
            {
                CVector vRightStartOffset = vLeftStartOffset * -1.0f;
                CVector vRightEndOffset = vLeftEndOffset * -1.0f;
                CWorld::ProcessLineOfSight(vCentre + vRightStartOffset, vCentre + vRightEndOffset, CamColPoint, pEntity, true, true, false, true, true, false, false, false);

                if (pEntity && pEntity != pLastEntityRight && CMaths::Abs(TheCamera.GetPosition().z - vCentre.z) < 6.0f)
                {
                    if (pPlayerPed && pPlayerPed->m_nPedFlags.bInVehicle && pPlayerPed->m_pMyVehicle)
                        vPlayerMoveSpeed = pPlayerPed->m_pMyVehicle->GetMoveSpeed();

                    if (pEntity->GetIsPhysical())
                        vEntityMoveSpeed = ((CPhysical*)pEntity)->GetMoveSpeed();

                    CVector vFront = TheCamera.GetForward();
                    vFront.Normalise();
                    vRelativeMoveSpeed = DotProduct(vPlayerMoveSpeed, vFront) * vFront - DotProduct(vEntityMoveSpeed, vFront) * vFront;
                    fRelativeVelocity = vRelativeMoveSpeed.Magnitude();

                    if (fRelativeVelocity > 0.35f)
                    {
                        float fVelocityScalingFactor = MIN((fRelativeVelocity - 0.35f) / (1.3f - 0.35f), 1.0f);
                        CVector vRelativeDistance = vCentre + vRightStartOffset - CamColPoint.GetPosition();
                        float fDistanceScalingFactor = 1.0f - vRelativeDistance.Magnitude() / 6.0f;
                        fCityNoiseVolumeBoost = CMaths::Log10(fDistanceScalingFactor * fVelocityScalingFactor) * 20.0f + 30.0f;
                        fCityNoiseFrequencyScaling = (fVelocityScalingFactor * 1.75f) + 1.75f;
                    }
                }

                fOldEmittedVolume = pSound->GetEmittedVolume();
                if (fOldEmittedVolume < fMaxCityNoiseVolume + fCityNoiseVolumeBoost)
                {
                    pSound->SetEmittedVolume(MIN(fOldEmittedVolume + fCityNoiseVolumeBoost + 0.3f * CTimer::GetTimeStepRatio30(), fMaxCityNoiseVolume + fCityNoiseVolumeBoost));
                    fCityNoiseVolumeBoostResidueRight = fCityNoiseVolumeBoost;
                }
                else if (fOldEmittedVolume > fMaxCityNoiseVolume + fCityNoiseVolumeBoost)
                {
                    if (fCityNoiseVolumeBoostResidueRight > 0.0f)
                    {
                        pSound->SetEmittedVolume(
                            MAX(fOldEmittedVolume - 0.3f * CTimer::GetTimeStepRatio30() - MIN(1.3f * CTimer::GetTimeStepRatio30(), fCityNoiseVolumeBoostResidueRight),
                                fMaxCityNoiseVolume - MIN(1.3f * CTimer::GetTimeStepRatio30(), fCityNoiseVolumeBoostResidueRight)));
                        fCityNoiseVolumeBoostResidueRight -= MIN(1.3f * CTimer::GetTimeStepRatio30(), fCityNoiseVolumeBoostResidueRight);
                    }
                    else
                        pSound->SetEmittedVolume(MAX(fOldEmittedVolume - 0.3f * CTimer::GetTimeStepRatio30(), fMaxCityNoiseVolume));
                }
                pLastEntityRight = pEntity;
                pSound->SetRelativeFrequency(fCityNoiseFrequencyScaling);
            }
            return;
        }
    }
    else
        return;

    fOldEmittedVolume = pSound->GetEmittedVolume();
    if (fOldEmittedVolume > -50.0f)
        pSound->SetEmittedVolume(MAX(fOldEmittedVolume - AE_WIND_VOLUME_STEP_DOWN_SIZE, -50.0f));
    else
        pSound->StopSoundAndForget();
}

void CAEWeatherAudioEntity::AddAudioEvent(tAudioEvent AudioEvent)
{
    int8 ThunderFrequencyIndex;
    float fEventVolume;
    CVector vLeft65(-0.906f, 0.423f, 0.0f);
    CVector vRight65(0.906f, 0.423f, 0.0f);
    CAESound LocalSound;

    if (AudioEvent == AUDIO_EVENT_THUNDER)
    {
        if (CGame::currArea == AREA_MAIN_MAP && !CCullZones::PlayerNoRain() && !CCullZones::CamNoRain())
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS))
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS);
            else
            {
                fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_THUNDER] + 20.0f * CMaths::Log10((CWeather::LightningDuration * 0.75f / 20.0f) + 0.25);

                ThunderFrequencyIndex = (m_nLastThunderFrequencyIndex + 1) % 3;
                m_nLastThunderFrequencyIndex = ThunderFrequencyIndex;

                LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_NEAR_L, this, vLeft65, AE_VOLUME_SILENT, 1.0f,
                                      gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f * 0.8909f, 1.0f, 0, 7, 0.0f, 0);
                LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_NEAR);
                AESoundManager.RequestNewSound(&LocalSound);
                LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_NEAR_L, this, vRight65, AE_VOLUME_SILENT, 1.0f,
                                      gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f, 1.0f, 0, 7, 0.0f, 0);
                LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_NEAR);
                AESoundManager.RequestNewSound(&LocalSound);

                LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_DISTANT_L, this, vLeft65, fEventVolume < 0.0f ? fEventVolume : 0.0f, 1.0f,
                                      gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f * 0.8909f, 1.0f, 0, 0x407, 0.0f, 0);
                LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_DISTANT);
                AESoundManager.RequestNewSound(&LocalSound);
                LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_DISTANT_L, this, vRight65, fEventVolume < 0.0f ? fEventVolume : 0.0f, 1.0f,
                                      gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f, 1.0f, 0, 0x407, 0.0f, 0);
                LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_DISTANT);
                AESoundManager.RequestNewSound(&LocalSound);
            }
        }
    }
}
