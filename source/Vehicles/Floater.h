#pragma once

#include "../Core/Maths/Matrix.h"
#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

class CPhysical;
class CVehicle;

typedef enum
{
    HIGH_N_DRY,
    IN_WATER,
    SUBMERGED,
} tWaterLevel;

class cBuoyancy
{
    CVector Pos;
    CMatrix mat;
    CPhysical* pObject;
    CVector ShipPos;
    float fWaterLevel;
    float fWaveOffset;
    float BuoyancyConstant;
    CVector MaxLimits;
    CVector MinLimits;
    float count;
    CVector SeaVector;
    bool bBuoyancyCalcValid;
    float xstep;
    float ystep;
    float zstep;
    float xsc;
    float ysc;
    float zsc;
    float CalcSubsample;
    bool bUpsideDown;
    bool bIsBoat;

public:
    float VolumeUnderWater;
    CVector CentreOfBuoyancy;

private:
    void PreCalcSetup(CPhysical* pPhysical, float fBouyConst);
    bool CalcBuoyancyForce(CPhysical* pPhysical, CVector* pCentreOfBuoyancy, CVector* pBuoyancyForce);
    void FindWaterLevel(const CVector& ShipPos, CVector* pWaterLevelLocation, tWaterLevel* pWaterLevelStatus);
    void SimpleCalcBuoyancy(CPhysical* pPhysical);
    float SimpleSumBuoyancyData(CVector& WaterLevelLocation, tWaterLevel WaterLevelStatus);
    void AddSplashParticles(CPhysical* pPhysical, CVector pos1, CVector pos2, CVector normal, bool isPed);
    void FindWaterLevelNorm(const CVector& ShipPos, CVector* pWaterLevelLocation, tWaterLevel* pWaterLevelStatus, CVector* pVecNormal);

public:
    cBuoyancy();
    ~cBuoyancy();
    bool ProcessBuoyancy(CPhysical* pPhysical, float fBouyConst, CVector* pCentreOfBuoyancy, CVector* pBuoyancyForce);
    bool ProcessBuoyancyBoat(CVehicle* pVehicle, float fBouyConst, CVector* pCentreOfBuoyancy, CVector* pBuoyancyForce, bool bCollidingWithMap);
    float GetWaterLevel()
    {
        return fWaterLevel;
    }
};

// defined in Floater.cpp
extern cBuoyancy mod_Buoyancy;
