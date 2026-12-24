#include "StreamingUtil.h"

#include "../../Core/Platform/platform.h"
#include "../../ModelInfo/ModelInfo.h"
#include "Streaming.h"

// as sa-mp's CGame::SetRequiredVehicleModels: the 80 most used vehicle models (count per model from InitGame)
// are loaded and kept; the previous set becomes deletable again
static bool s_bKept[212];

bool IsRequiredVehicleModel(int iModel)
{
    return iModel >= 400 && iModel < 612 && s_bKept[iModel - 400];
}

void SetRequiredVehicleModels(const uint8 byteCounts[212])
{
    // sa-mp releases every loaded vehicle model first, not only its own kept set
    for (int i = 0; i < 212; i++)
        if (CStreaming::HasModelLoaded(400 + i))
            CStreaming::SetMissionDoesntRequireModel(400 + i);
    for (int i = 0; i < 212; i++)
    {
        if (s_bKept[i])
            CStreaming::SetMissionDoesntRequireModel(400 + i);
        s_bKept[i] = false;
    }
    int order[212];
    for (int i = 0; i < 212; i++)
        order[i] = i;
    // stable by count, highest first
    for (int i = 1; i < 212; i++)
    {
        int v = order[i], j = i;
        for (; j > 0 && byteCounts[order[j - 1]] < byteCounts[v]; j--)
            order[j] = order[j - 1];
        order[j] = v;
    }
    for (int i = 0; i < 80 && byteCounts[order[i]]; i++)
    {
        int iModel = 400 + order[i];
        if (!CModelInfo::GetModelInfo(iModel))
            continue;
        CStreaming::RequestModel(iModel, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
        s_bKept[order[i]] = true;
    }
    CStreaming::LoadAllRequestedModels(false);
}

unsigned int GetStreamingBudget()
{
    unsigned int physMB = (uint32_t)SDL_GetSystemRAM();
    if (physMB > 4000)
        return 0x40000000;
    if (physMB > 2000)
        return 0x20000000;
    if (physMB > 1000)
        return 0x10000000;
    if (physMB > 500)
        return 0x8000000;
    return 0x6000000;
}
