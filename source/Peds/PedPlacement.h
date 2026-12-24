#pragma once

#include "../Core/_types.h"

class CEntity;
class CPed;
class CVector;

class CPedPlacement
{
public:
    static CEntity* IsPositionClearOfCars(const CVector* pCoors);
    static CEntity* IsPositionClearOfCars(const CPed* pPed);
    static bool FindZCoorForPed(CVector* pCoors);
};
