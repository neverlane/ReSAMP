#pragma once

bool LoadModel(int iModel);            // streams a model in synchronously, false for invalid ids
bool LoadVehicleUpgrade(int iModel);

// the models the server's ids stand for, its custom ones have their own (CCustomModelSlots). the first two load nothing
int GetObjectModel(int iServerModel);                             // sa-mp's question mark (18631) for an id that has none
int LoadLateObjectModel(int iServerModel, int iModel);            // the server's own model for what was made without it, -1 if it isn't here or iModel is it already
int GetSkinModel(int iBaseSkin, int iCustomSkin = 0);             // the base for a custom one that isn't here, -1 if that's no skin either
int LoadObjectModel(int iServerModel);                            // loaded, -1 if even the question mark can't be
int LoadSkinModel(int iBaseSkin, int iCustomSkin = 0);

bool IsValidPedModel(int iModel);
bool IsValidVehicleModel(int iModel);
bool IsValidUpgradeModel(int iModel);            // upgrade models REMOVE_VEHICLE_MOD can take

int GetWeaponModel(int iWeapon);            // sa-mp's GameGetWeaponModel

bool IsTrainVehicleModel(int iModel);
bool IsTrailerVehicleModel(int iModel);
bool IsTrainPartModel(int iModel);            // sa-mp's CVehicle::IsTrainPart, engines and carriages
bool IsRCVehicleModel(int iModel);
bool HasTurretModel(int iModel);            // sa-mp's CVehicle::HasTurret
