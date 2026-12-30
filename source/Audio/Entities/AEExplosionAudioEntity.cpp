#include "AEExplosionAudioEntity.h"

#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/Timer.h"
#include "../../World/Camera/Camera.h"
#include "../AEAudioEnvironment.h"
#include "../AESoundManager.h"
#include "../GameAudioEvents.h"
#include "../Hardware/AEAudioHardware.h"
#include "../Hardware/AEAudioUtility.h"
#include "../SoundBankSlots.h"
#include "../SoundBanks.h"
#include "../Sounds.h"

float gfExplosionFrequencyVariations[3] = {1.12f, 1.0f, 0.88f};

enum eExplosionSoundCategories
{
    AE_EXPLOSION_SOUND_CAT_WAVE_LEFT = 1,
    AE_EXPLOSION_SOUND_CAT_WAVE_RIGHT,
};

// a far explosion's wave comes from its side, goes past both ears and rolls away behind: from how far on, the time it takes
// to pass, and its volume, in db, and pitch on the way
static const float WAVE_MIN_DISTANCE = 30.0f;
static const float WAVE_PASS_MS = 700.0f;
static const float WAVE_VOLUME_COMING = -5.0f;
static const float WAVE_VOLUME_PASSING = 2.0f;
static const float WAVE_VOLUME_GONE = -9.0f;
static const float WAVE_FREQUENCY_COMING = 1.06f;
static const float WAVE_FREQUENCY_GONE = 0.92f;
static const float WAVE_GAIN_HF_GONE = 0.25f;

// a far explosion is duller: from where on, where it's the dullest and the high frequencies left there, besides the air's part
static const float FAR_EXPLOSION_START = 30.0f;
static const float FAR_EXPLOSION_END = 250.0f;
static const float FAR_EXPLOSION_GAIN_HF = 0.3f;

// 0 as it comes, 1 once it has passed, the ears are at the half
static float GetWavePass(float fTimeMs)
{
    return CMaths::SmoothStep(0.0f, WAVE_PASS_MS, fTimeMs);
}

static float GetWaveVolume(float fTimeMs)
{
    const float EARS_MS = WAVE_PASS_MS * 0.5f;
    if (fTimeMs < EARS_MS)
        return CMaths::Lerp(WAVE_VOLUME_COMING, WAVE_VOLUME_PASSING, fTimeMs / EARS_MS);
    return CMaths::Lerp(WAVE_VOLUME_PASSING, WAVE_VOLUME_GONE, CMaths::Min((fTimeMs - EARS_MS) / (WAVE_PASS_MS * 2.0f), 1.0f));
}

static float GetWaveFrequency(float fTimeMs)
{
    return CMaths::Lerp(WAVE_FREQUENCY_COMING, WAVE_FREQUENCY_GONE, GetWavePass(fTimeMs));
}

static float GetWaveGainHF(float fTimeMs)
{
    return CMaths::Lerp(1.0f, WAVE_GAIN_HF_GONE, GetWavePass(fTimeMs * 0.5f));
}

// the client variable keeps the time of the last update, each one moves the sound on from there
static void UpdateWave(CAESound* pSound, float fTimeMs)
{
    float fLastTimeMs = pSound->GetClientVariable();

    float fAngle = (GetWavePass(fTimeMs) - GetWavePass(fLastTimeMs)) * PI;
    if (pSound->GetAudioEvent() == AE_EXPLOSION_SOUND_CAT_WAVE_RIGHT)
        fAngle = -fAngle;
    float fSin = CMaths::Sin(fAngle), fCos = CMaths::Cos(fAngle);
    CVector vPosition = *pSound->GetpPosition();
    pSound->SetPosition(CVector(vPosition.x * fCos - vPosition.y * fSin, vPosition.x * fSin + vPosition.y * fCos, vPosition.z));

    pSound->SetEmittedVolume(pSound->GetEmittedVolume() + GetWaveVolume(fTimeMs) - GetWaveVolume(fLastTimeMs));
    pSound->SetRelativeFrequency(pSound->GetRelativeFrequency() * GetWaveFrequency(fTimeMs) / GetWaveFrequency(fLastTimeMs));
    pSound->SetGainHF(pSound->GetGainHF() * GetWaveGainHF(fTimeMs) / GetWaveGainHF(fLastTimeMs));
    pSound->SetClientVariable(fTimeMs);
}

void CAEExplosionAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS);
}

void CAEExplosionAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, CVector& vPosition, float fVolumeOffsetdB)
{
    int8 ExplosionFrequencyIndex;
    float fEventVolume, fDistance, fNormalisedDistance, fDistVolume;
    float fFrequencyScalingFactorL, fFrequencyScalingFactorR;
    CVector vRelativePosition;
    CVector vLeft(-1.0f, 0.0f, 0.0f);
    CVector vRight(1.0f, 0.0f, 0.0f);
    CAESound LocalSound;

    if (AudioEvent == AUDIO_EVENT_EXPLOSION)
    {
        if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS))
            AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS);
        else
        {
            fEventVolume = m_pAudioEventVolumes[AudioEvent] + fVolumeOffsetdB;

            fDistance = (vPosition - TheCamera.GetPosition()).Magnitude();
            int32 nDelay = CAEAudioEnvironment::GetSoundDelay(fDistance);
            float fFar = CMaths::Clamp((fDistance - FAR_EXPLOSION_START) / (FAR_EXPLOSION_END - FAR_EXPLOSION_START), 0.0f, 1.0f);
            float fGainHF = CMaths::Lerp(1.0f, FAR_EXPLOSION_GAIN_HF, fFar);

            ExplosionFrequencyIndex = (m_nLastExplosionFrequencyIndex + 1) % 3;
            m_nLastExplosionFrequencyIndex = ExplosionFrequencyIndex;

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_NEAR_L, this, vPosition, fEventVolume, 2.0f,
                                  gfExplosionFrequencyVariations[ExplosionFrequencyIndex], 1.0f, 0, 4, 0.06f, 0);
            LocalSound.SetGainHF(fGainHF);
            LocalSound.SetOutside(true);
            AESoundManager.RequestNewSound(&LocalSound, nDelay);

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_MAIN_L, this, vPosition, fEventVolume, 4.0f,
                                  gfExplosionFrequencyVariations[ExplosionFrequencyIndex], 1.0f, 0, 4, 0.06f, 0);
            LocalSound.SetGainHF(fGainHF);
            LocalSound.SetOutside(true);
            AESoundManager.RequestNewSound(&LocalSound, nDelay);

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_LOWBEE_L, this, vPosition, fEventVolume, 7.5f,
                                  gfExplosionFrequencyVariations[ExplosionFrequencyIndex], 1.0f, 0, 4, 0.06f, 0);
            LocalSound.SetGainHF(fGainHF);
            LocalSound.SetOutside(true);
            AESoundManager.RequestNewSound(&LocalSound, nDelay);

            CAEAudioEnvironment::GetPositionRelativeToCamera(&vRelativePosition, &vPosition);
            fDistance = vRelativePosition.Magnitude();
            // the distant layer from the explosion's side, not from both
            if (fDistance > 0.0f)
                vLeft = vRight = vRelativePosition / fDistance;
            fNormalisedDistance = fDistance / 12.0f;
            fDistVolume = fEventVolume + CAEAudioEnvironment::GetDistanceAttenuation(fNormalisedDistance);

            bool bWave = fDistance >= WAVE_MIN_DISTANCE;
            // 0 db at its loudest, the mixer levels what's over it and the wave wouldn't swell
            float fDistantVolume = bWave ? CMaths::Min(fDistVolume - 3.0f, -WAVE_VOLUME_PASSING) + GetWaveVolume(0.0f) : fDistVolume - 3.0f;
            float fWaveFrequency = bWave ? GetWaveFrequency(0.0f) : 1.0f;

            if (CAEAudioUtility::ResolveProbability(0.5f))
            {
                fFrequencyScalingFactorL = gfExplosionFrequencyVariations[ExplosionFrequencyIndex] * 1.18921f;
                fFrequencyScalingFactorR = gfExplosionFrequencyVariations[ExplosionFrequencyIndex];
            }
            else
            {
                fFrequencyScalingFactorL = gfExplosionFrequencyVariations[ExplosionFrequencyIndex];
                fFrequencyScalingFactorR = gfExplosionFrequencyVariations[ExplosionFrequencyIndex] * 1.18921f;
            }

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_DISTANT_L, this, vLeft, fDistantVolume, 12.0f, fFrequencyScalingFactorL * fWaveFrequency, 1.0f, 0,
                                  0x1405, 0.0f, 0);
            if (bWave)
            {
                LocalSound.SetAudioEvent(AE_EXPLOSION_SOUND_CAT_WAVE_LEFT);
                LocalSound.SetClientVariable(0.0f);
            }
            LocalSound.SetGainHF(fGainHF);
            LocalSound.SetOutside(true);
            AESoundManager.RequestNewSound(&LocalSound, nDelay);

            LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_DISTANT_L, this, vRight, fDistantVolume, 12.0f, fFrequencyScalingFactorR * fWaveFrequency, 1.0f, 0,
                                  0x1405, 0.0f, 0);
            if (bWave)
            {
                LocalSound.SetAudioEvent(AE_EXPLOSION_SOUND_CAT_WAVE_RIGHT);
                LocalSound.SetClientVariable(0.0f);
            }
            LocalSound.SetGainHF(fGainHF);
            LocalSound.SetOutside(true);
            AESoundManager.RequestNewSound(&LocalSound, nDelay);
        }
    }
}

void CAEExplosionAudioEntity::UpdateParameters(CAESound* pSound, int16 PlayTime)
{
    float fOldEmittedVolume;

    if (PlayTime > 0)
    {
        if (pSound->GetAudioEvent() == AE_EXPLOSION_SOUND_CAT_WAVE_LEFT || pSound->GetAudioEvent() == AE_EXPLOSION_SOUND_CAT_WAVE_RIGHT)
        {
            UpdateWave(pSound, PlayTime);
            return;
        }

        if ((fOldEmittedVolume = pSound->GetEmittedVolume()) > 0.0f)
        {
            pSound->SetEmittedVolume(MAX(fOldEmittedVolume - 1.0f * CTimer::GetTimeStepRatio30(), 0.0f));
        }
    }
}
