#pragma once

#include "../../Core/_types.h"

#define AE_VOLUME_SILENT -100.0f            // a volume (in dB) that is silence: AudioLog10's floor, and what the engine sets a sound or channel to for none

class CAEAudioUtility
{
public:
    CAEAudioUtility();
    ~CAEAudioUtility();
    static void StaticInitialise();
    static int32 GetRandomNumberInRange(int32 Min, int32 Max);
    static float GetRandomNumberInRange(float Min, float Max);
    static bool ResolveProbability(float Probability);
    static float GetPiecewiseLinear(float fRatio, int16 Nodes, float (*Graph)[2]);
    static float AudioLog10(float fRatio);
    static uint64 GetCurrentTimeInMilliseconds();
    static int32 ConvertFromBytesToMS(uint32 NumBytes, uint32 SamplesPerSecond, uint16 NumChannels);
    static int32 ConvertFromMSToBytes(uint32 NumMilliseconds, uint32 SamplesPerSecond, uint16 NumChannels);
};
