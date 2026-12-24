#pragma once

#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"
#include "../AEBasicDefinitions.h"
#include "AEAudioEntity.h"

class CAESound;
class CVector;
class CWaterCannon;

typedef struct
{
    CAESound* SoundPtr;
} tWaterCannonSound;

// the water cannon sound indices
enum
{
    AE_WATER_CANNON_SQUIRT_1,
    AE_WATER_CANNON_SQUIRT_2,
    AE_WATER_CANNON_SPLASH_1,
    AE_WATER_CANNON_SPLASH_2,
    AE_WATER_CANNON_MAX,
};

class CAEWaterCannonAudioEntity : public CAEAudioEntity
{
    bool m_bInitialised;
    bool m_bCurrentlySplashing;
    CVector m_vSplashPosition;
    tWaterCannonSound m_WaterCannonSounds[AE_WATER_CANNON_MAX];

public:
    CAEWaterCannonAudioEntity()
    {
        m_bInitialised = false;
    }
    ~CAEWaterCannonAudioEntity()
    {
        Terminate();
    }
    void Initialise(CWaterCannon* pWaterCannon);
    void Terminate();
    virtual void UpdateParameters(CAESound* pSound, int16 PlayTime);
    void Service();
    void SetSplashInfo(CVector vPosition, float fStrength);
    void ClearSplashInfo();

private:
    void UpdateGenericWaterCannonSound(bool bPlaying, int16 SoundType, int16 SlotID, int16 SoundID, float fFrequency, float fVolume, CVector vPosition, float fRollOff);
};
