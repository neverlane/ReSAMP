#pragma once

// InitGame's per-model vehicle counts (400..611)
void SetRequiredVehicleModels(const uint8 byteCounts[212]);
// whether the model is in that kept set (/dl's preloaded)
bool IsRequiredVehicleModel(int iModel);

// sa-mp scales the streaming memory budget by physical memory
unsigned int GetStreamingBudget();
