#pragma once

#include "../Scripts/Native/CarMod.h"

void RegisterRPCs();

void NetCarModEvent(eCarModEvent Event, CVehicle* pVehicle, int32 Param1, int32 Param2);
