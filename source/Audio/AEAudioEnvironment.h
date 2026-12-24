#pragma once

#include "../Core/_types.h"
#include "Hardware/AEAudioMixer.h"

class CPlaceable;
class CVector;

class CAEAudioEnvironment
{
public:
    CAEAudioEnvironment();
    ~CAEAudioEnvironment();
    static float GetDopplerRelativeFrequency(float fOldDistance, float fNewDistance, uint32 TimeOldDistanceUpdated, uint32 TimeNewDistanceUpdated, float fDopplerScale);
    static void GetPositionRelativeToCamera(CVector* pRelativePosition, CVector* pOriginalPosition);
    static void GetPositionRelativeToCamera(CVector* pRelativePosition, CPlaceable* pPlaceableObject);
    static float GetDistanceAttenuation(float fDistance);
    static float GetDirectionalMikeAttenuation(const CVector& RelativePosition);
    // the reverb by the listener's surroundings, eased towards what rays around the camera hit, a few cast a frame.
    // Returns true when it changed, once they've all been cast again
    static bool ProbeReverb();
    static tAEReverb ms_Reverb;
    // the reverb, the echo and hrtf by the settings and the surroundings, each frame
    static void UpdateMixer();
};
