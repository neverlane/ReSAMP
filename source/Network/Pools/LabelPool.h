#pragma once

#include "../../Core/Templates/NetPool.h"
#include "../NetGame.h"

struct TEXT_LABELS
{
    char* text;
    uint32 color;
    CVector pos;
    float drawDistance;
    bool useLineOfSight;
    uint16 attachedToPlayerID;
    uint16 attachedToVehicleID;
};

class CLabelPool : public CNetPool<TEXT_LABELS, MAX_LABELS>
{
public:
    ~CLabelPool();

    void New(uint16 wLabelID, const char* szText, uint32 dwColor, CVector vecPos, float fDrawDistance, bool bUseLOS, uint16 wAttachedToPlayerID, uint16 wAttachedToVehicleID);
    bool Delete(uint16 wLabelID);
    void BeforeRender();
};
