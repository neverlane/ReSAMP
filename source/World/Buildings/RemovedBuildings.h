#pragma once

class CVector;

// RemoveBuildingForPlayer: out of the world until the next gmx or disconnect
void RemoveBuilding(int iModel, const CVector& vecPos, float fRadius);
void RestoreRemovedBuildings();

class CEntity;

// RemoveBuildingForPlayer and the ipl streaming: false when a removal covers an ipl entity being streamed in (it
// stays out of the world), IsRemovedBuilding guards re-adds, a deleted entity leaves the removed list
bool CanAddIplEntity(CEntity* pEntity);
bool IsRemovedBuilding(CEntity* pEntity);
void ForgetRemovedBuilding(CEntity* pEntity);
