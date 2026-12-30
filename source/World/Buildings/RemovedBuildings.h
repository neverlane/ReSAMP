#pragma once

class CVector;

void RemoveBuilding(int iModel, const CVector& vecPos, float fRadius);
void RestoreRemovedBuildings();

class CEntity;

bool CanAddIplEntity(CEntity* pEntity);            // false when a removal covers an ipl entity being streamed in, it stays out of the world
bool IsRemovedBuilding(CEntity* pEntity);
void ForgetRemovedBuilding(CEntity* pEntity);
