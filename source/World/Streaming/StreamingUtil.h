#pragma once

void SetRequiredVehicleModels(const uint8 byteCounts[212]);            // InitGame's per-model vehicle counts (400..611)
bool IsRequiredVehicleModel(int iModel);                               // /dl's preloaded

unsigned int GetStreamingBudget();
