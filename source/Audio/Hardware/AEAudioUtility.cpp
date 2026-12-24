#include "AEAudioUtility.h"

#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Platform/platform.h"

// timer state for CAEAudioUtility::GetCurrentTimeInMilliseconds
static uint64 StartTimeInMilliseconds;
static uint64 Frequency;

void CAEAudioUtility::StaticInitialise()
{
    Frequency = SDL_GetPerformanceFrequency();
    StartTimeInMilliseconds = 0;
    StartTimeInMilliseconds = GetCurrentTimeInMilliseconds();
}

int32 CAEAudioUtility::GetRandomNumberInRange(int32 Min, int32 Max)
{
    return CGeneral::GetRandomNumberInRange(Min, Max + 1);
}

float CAEAudioUtility::GetRandomNumberInRange(float Min, float Max)
{
    return CGeneral::GetRandomNumberInRange(Min, Max);
}

bool CAEAudioUtility::ResolveProbability(float Probability)
{
    if (Probability >= 1.0f)
        return true;

    return GetRandomNumberInRange(0.0f, 1.0f) < Probability;
}

float CAEAudioUtility::GetPiecewiseLinear(float fRatio, int16 Nodes, float (*Graph)[2])
{
    float fLinearRatio;
    float fOutput;
    int16 i;

    if (fRatio > Graph[Nodes - 1][0])
        return Graph[Nodes - 1][1];

    if (fRatio <= Graph[0][0])
        return Graph[0][1];

    for (i = 0; i < Nodes; i++)
    {
        if (Graph[i][0] >= fRatio)
            break;
    }

    fLinearRatio = (fRatio - Graph[i - 1][0]) / (Graph[i][0] - Graph[i - 1][0]);

    fOutput = Graph[i - 1][1] + fLinearRatio * (Graph[i][1] - Graph[i - 1][1]);

    return fOutput;
}

float CAEAudioUtility::AudioLog10(float fRatio)
{
    if (fRatio >= 0.00001f)
        return CMaths::Log10(fRatio);

    return -5.0f;
}

uint64 CAEAudioUtility::GetCurrentTimeInMilliseconds()
{
    uint64 Counter = SDL_GetPerformanceCounter();

    // silentpatch: integer maths, floats lost the precision after a while and the audio stuttered
    return Counter / Frequency * 1000 + Counter % Frequency * 1000 / Frequency - StartTimeInMilliseconds;
}

int32 CAEAudioUtility::ConvertFromBytesToMS(uint32 NumBytes, uint32 SamplesPerSecond, uint16 NumChannels)
{
    int32 ReturnVal = -1;

    ReturnVal = (int32)CMaths::Floor(NumBytes / (SamplesPerSecond * NumChannels * 0.002f));

    return ReturnVal;
}

int32 CAEAudioUtility::ConvertFromMSToBytes(uint32 NumMilliseconds, uint32 SamplesPerSecond, uint16 NumChannels)
{
    int32 ReturnVal = -1;

    ReturnVal = (int32)CMaths::Floor(NumMilliseconds * (SamplesPerSecond * NumChannels * 0.002f));

    ReturnVal += ReturnVal % (2 * NumChannels);

    return ReturnVal;
}
