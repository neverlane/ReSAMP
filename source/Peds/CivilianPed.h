#pragma once

#include "../Core/_types.h"
#include "../ModelInfo/PedModelInfo.h"
#include "Ped.h"

class CCivilianPed : public CPed
{
public:
    CCivilianPed(ePedType, uint32);
    virtual ~CCivilianPed();
    virtual void ProcessControl();
};
