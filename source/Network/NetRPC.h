#pragma once

class RakClientInterface;

// core rpcs (join, players, vehicles, chat, spawn...)
void RegisterRPCs(RakClientInterface* pRakClient);
void UnRegisterRPCs(RakClientInterface* pRakClient);

#include "../Scripts/Native/CarMod.h"

void NetCarModEvent(eCarModEvent Event, CVehicle* pVehicle, int32 Param1, int32 Param2);
