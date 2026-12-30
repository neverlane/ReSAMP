#include "Floater.h"

#include "../Audio/AudioEngine.h"
#include "../Audio/GameAudioEvents.h"
#include "../Collision/ColModel.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Player.h"
#include "../World/Camera/Camera.h"
#include "../World/Entity/Physical.h"
#include "../World/Scene/Effects/Fx.h"
#include "../World/Scene/Effects/FxSystem.h"
#include "../World/Scene/Effects/FxUtils.h"
#include "../World/Water/WaterLevel.h"
#include "HandlingMgr.h"
#include "Vehicle.h"

float fVolMultiplier = 1.0f;

float fBoatVolumeDistribution[3][3] = {
    {0.75f, 0.9f, 0.75f},
    {0.95f, 1.0f, 0.95f},
    {0.4f, 0.7f, 0.4f},
};
float fBoatVolumeDistributionSail[3][3] = {
    {0.55f, 0.95f, 0.55f},
    {0.75f, 1.1f, 0.75f},
    {0.3f, 0.8f, 0.3f},
};
float fBoatVolumeDistributionDinghy[3][3] = {
    {0.65f, 0.85f, 0.65f},
    {0.85f, 1.1f, 0.85f},
    {0.65f, 0.95f, 0.65f},
};
float fBoatVolumeDistributionSpeed[3][3] = {
    {0.7f, 0.9f, 0.7f},
    {0.95f, 1.0f, 0.95f},
    {0.6f, 0.7f, 0.6f},
};

cBuoyancy mod_Buoyancy;

cBuoyancy::cBuoyancy() {}

bool cBuoyancy::ProcessBuoyancy(CPhysical* pPhysical, float fBouyConst, CVector* pCentreOfBuoyancy, CVector* pBuoyancyForce)
{
    CVector vec = pPhysical->GetPosition();

    if (CWaterLevel::GetWaterLevel(vec.x, vec.y, vec.z, &fWaterLevel, pPhysical->m_nPhysicalFlags.bForceFullWaterCheck, NULL))
    {
        mat = pPhysical->GetMatrix();

        PreCalcSetup(pPhysical, fBouyConst);

        if (pPhysical->GetIsTypePed())
        {
            VolumeUnderWater = fWaterLevel - pPhysical->GetPosition().z - -1.0f;

            VolumeUnderWater *= 1.0f / 1.9f;

            bBuoyancyCalcValid = true;
            if (VolumeUnderWater > 1.0f)
                VolumeUnderWater = 1.0f;
            else if (VolumeUnderWater < 0.0f)
            {
                VolumeUnderWater = 0.0f;
                bBuoyancyCalcValid = false;
            }

            CentreOfBuoyancy = CVector(0.0f, 0.0f, 0.0f);

            if (VolumeUnderWater > 0.0f && VolumeUnderWater < 1.0f)
            {
                CVector pos1;
                pos1.x = 0.0f;
                pos1.y = 0.0f;
                pos1.z = fWaterLevel - pPhysical->GetPosition().z;
                CVector pos2(pos1);
                AddSplashParticles(pPhysical, pos1, pos2, -pPhysical->GetForward(), true);
            }
        }
        else
        {
            SimpleCalcBuoyancy(pPhysical);
        }

        float fForce = CalcBuoyancyForce(pPhysical, pCentreOfBuoyancy, pBuoyancyForce);

        if (bIsBoat)
            return true;

        if (fForce != 0.0f)
            return true;
    }

    return false;
}

void cBuoyancy::PreCalcSetup(CPhysical* pPhysical, float fBouyConst)
{
    if (pPhysical->GetIsTypeVehicle())
    {
        CVehicle* pTargetVehicle = (CVehicle*)pPhysical;

        if (pTargetVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            bIsBoat = true;
        else
            bIsBoat = false;
    }
    else
        bIsBoat = false;

    CColModel* pColModel = &pPhysical->GetColModel();
    MinLimits = pColModel->GetBoundBoxMin();
    MaxLimits = pColModel->GetBoundBoxMax();

    if (bIsBoat)
    {
        switch (pPhysical->GetModelIndex())
        {
            case MODEL_SPEEDER:
                MaxLimits.y *= 1.25f;
                MinLimits.y *= 0.83f;
                break;
            case MODEL_REEFER:
                MinLimits.y *= 0.9f;
                break;
            case MODEL_SQUALO:
                MaxLimits.y *= 0.9f;
                MinLimits.y *= 0.9f;
                break;
            case MODEL_TROPIC:
                MaxLimits.y *= 1.3f;
                MinLimits.y *= 0.82f;
                MinLimits.z -= 0.2f;
                break;
            case MODEL_COASTG:
                MaxLimits.y *= 1.1f;
                MinLimits.y *= 0.9f;
                MinLimits.z -= 0.3f;
                break;
            case MODEL_DINGHY:
                MaxLimits.y *= 1.3f;
                MinLimits.y *= 0.9f;
                MinLimits.z -= 0.2f;
                break;
            case MODEL_MARQUIS:
                MaxLimits.y *= 1.1f;
                MinLimits.y *= 0.9f;
                break;
            case MODEL_JETMAX:
                MinLimits.y *= 0.9f;
                break;
            case MODEL_LAUNCH:
                MaxLimits.y *= 1.25f;
                MinLimits.y *= 0.8f;
                MinLimits.z -= 0.1f;
                break;
            default:
                MaxLimits.y *= 1.05f;
                MinLimits.y *= 0.9f;
                break;
        }
    }
    else if (pPhysical->GetModelIndex() == MODEL_LEVIATHN)
    {
        MaxLimits.y *= 1.15f;
        MinLimits.y *= 0.4f;
    }
    else if (pPhysical->GetModelIndex() == MODEL_SKIMMER)
    {
        MinLimits.y = MaxLimits.y * -0.6f;
        MaxLimits.y *= 1.4f;
        MaxLimits.x *= 0.3f;
        MinLimits.x *= 0.3f;
        MinLimits.z -= 0.1f;
    }
    else if (pPhysical->GetIsTypeVehicle() && ((CVehicle*)pPhysical)->GetVehicleType() == VEHICLE_TYPE_HELI)
    {
        MinLimits.y = -MaxLimits.y;
        MaxLimits.z = MinLimits.z * -1.1f;
        MinLimits.z *= 0.85f;
    }

    xstep = (MaxLimits.x - MinLimits.x) * 0.5f;
    ystep = (MaxLimits.y - MinLimits.y) * 0.5f;
    zstep = (MaxLimits.z - MinLimits.z) * 0.5f;

    if (zstep > xstep && zstep > ystep)
    {
        xsc = xstep / zstep;
        ysc = ystep / zstep;
        zsc = 1.0f;
    }
    else if (ystep > xstep && ystep > zstep)
    {
        xsc = xstep / ystep;
        ysc = 1.0f;
        zsc = zstep / ystep;
    }
    else
    {
        xsc = 1.0f;
        ysc = ystep / xstep;
        zsc = zstep / xstep;
    }

    bBuoyancyCalcValid = false;
    count = 1.0f;
    VolumeUnderWater = 0.0f;
    CentreOfBuoyancy = CVector(0.0f, 0.0f, 0.0f);
    Pos = pPhysical->GetPosition();

    ShipPos.x = 0.0f;
    ShipPos.y = 0.0f;
    ShipPos.z = Pos.z;

    BuoyancyConstant = fBouyConst;

    fWaterLevel += fWaveOffset;
}

bool cBuoyancy::CalcBuoyancyForce(CPhysical* pPhysical, CVector* pCentreOfBuoyancy, CVector* pBuoyancyForce)
{
    if (bBuoyancyCalcValid)
    {
        *pCentreOfBuoyancy = Multiply3x3(mat, CentreOfBuoyancy);

        pBuoyancyForce->x = 0.0f;
        pBuoyancyForce->y = 0.0f;
        pBuoyancyForce->z = VolumeUnderWater * BuoyancyConstant * CTimer::GetTimeStep();

        // against the force per 30 fps frame, else the buoyancy is lost early at a high frame rate and it rises slowly
        float fDrag = pPhysical->m_vecMoveSpeed.z * pPhysical->m_fMass * CTimer::GetTimeStepRatio30();
        if (fDrag > pBuoyancyForce->z * 4.0f)
        {
            pBuoyancyForce->z = CMaths::Max(0.0f, pBuoyancyForce->z - fDrag);
        }

        return true;
    }

    return false;
}

void cBuoyancy::FindWaterLevel(const CVector& vecShipPos, CVector* pWaterLevelLocation, tWaterLevel* pWaterLevelStatus)
{
    *pWaterLevelStatus = IN_WATER;

    CVector vecGlobalPos = Multiply3x3(mat, *pWaterLevelLocation);
    vecGlobalPos.x += Pos.x;
    vecGlobalPos.y += Pos.y;

    CWaterLevel::GetWaterLevel(vecGlobalPos.x, vecGlobalPos.y, Pos.z, &pWaterLevelLocation->z, true, NULL);
    pWaterLevelLocation->z -= vecGlobalPos.z + vecShipPos.z;

    if (pWaterLevelLocation->z > MaxLimits.z)
    {
        pWaterLevelLocation->z = MaxLimits.z;
        *pWaterLevelStatus = SUBMERGED;
    }
    else if (pWaterLevelLocation->z < MinLimits.z)
    {
        pWaterLevelLocation->z = MinLimits.z;
        *pWaterLevelStatus = HIGH_N_DRY;
    }
}

void cBuoyancy::FindWaterLevelNorm(const CVector& vecShipPos, CVector* pWaterLevelLocation, tWaterLevel* pWaterLevelStatus, CVector* pVecNormal)
{
    *pWaterLevelStatus = IN_WATER;

    CVector vecGlobalPos = Multiply3x3(mat, *pWaterLevelLocation);
    vecGlobalPos.x += Pos.x;
    vecGlobalPos.y += Pos.y;

    CWaterLevel::GetWaterLevel(vecGlobalPos.x, vecGlobalPos.y, Pos.z, &pWaterLevelLocation->z, true, pVecNormal);
    pWaterLevelLocation->z -= vecGlobalPos.z + vecShipPos.z;

    if (pWaterLevelLocation->z > MaxLimits.z)
    {
        pWaterLevelLocation->z = MaxLimits.z;
        *pWaterLevelStatus = SUBMERGED;
    }
    else if (pWaterLevelLocation->z < MinLimits.z)
    {
        pWaterLevelLocation->z = MinLimits.z;
        *pWaterLevelStatus = HIGH_N_DRY;
    }
}

void cBuoyancy::SimpleCalcBuoyancy(CPhysical* pPhysical)
{
    tWaterLevel WaterLevelStatus;
    CVector WaterLoc;
    float x, y;
    int16 i, j;

    CVector waterValues[3][3];

    for (i = 0, x = MinLimits.x; i < 3; i++, x += xstep)
    {
        for (j = 0, y = MinLimits.y; j < 3; j++, y += ystep)
        {
            waterValues[i][j].x = waterValues[i][j].y = waterValues[i][j].z = 0.0f;

            WaterLoc.x = x;
            WaterLoc.y = y;
            WaterLoc.z = 0.0f;

            FindWaterLevel(ShipPos, &WaterLoc, &WaterLevelStatus);

            fVolMultiplier = 1.0f;

            if (WaterLevelStatus != HIGH_N_DRY)
            {
                SimpleSumBuoyancyData(WaterLoc, WaterLevelStatus);

                waterValues[i][j] = WaterLoc;
            }
            else
            {
                waterValues[i][j].z = MinLimits.z;
            }
        }
    }

    VolumeUnderWater /= (MaxLimits.z - MinLimits.z) * 9.0f;

    float zThresh = MinLimits.z + (MaxLimits.z - MinLimits.z) * 0.5f;

    for (int32 ix = 0; ix < 2; ix++)
    {
        if (waterValues[ix][0].z > zThresh && waterValues[ix][0].z < MaxLimits.z && waterValues[ix + 1][0].z > zThresh && waterValues[ix + 1][0].z < MaxLimits.z)
        {
            AddSplashParticles(pPhysical, waterValues[ix][0], waterValues[ix + 1][0], CVector(0.0f, -1.0f, 0.0f), false);
        }
        if (waterValues[ix][2].z > zThresh && waterValues[ix][2].z < MaxLimits.z && waterValues[ix + 1][2].z > zThresh && waterValues[ix + 1][2].z < MaxLimits.z)
        {
            AddSplashParticles(pPhysical, waterValues[ix][2], waterValues[ix + 1][2], CVector(0.0f, 1.0f, 0.0f), false);
        }
    }

    for (int32 iy = 0; iy < 2; iy++)
    {
        if (waterValues[0][iy].z > zThresh && waterValues[0][iy].z < MaxLimits.z && waterValues[0][iy + 1].z > zThresh && waterValues[0][iy + 1].z < MaxLimits.z)
        {
            AddSplashParticles(pPhysical, waterValues[0][iy], waterValues[0][iy + 1], CVector(-1.0f, 0.0f, 0.0f), false);
        }
        if (waterValues[2][iy].z > zThresh && waterValues[2][iy].z < MaxLimits.z && waterValues[2][iy + 1].z > zThresh && waterValues[2][iy + 1].z < MaxLimits.z)
        {
            AddSplashParticles(pPhysical, waterValues[2][iy], waterValues[2][iy + 1], CVector(1.0f, 0.0f, 0.0f), false);
        }
    }
}

float cBuoyancy::SimpleSumBuoyancyData(CVector& WaterLevelLocation, tWaterLevel WaterLevelStatus)
{
    static float fFraction, fRemainingSlice, fThisVolume;
    static CVector AverageOfWaterLevel;

    fThisVolume = CMaths::Abs(WaterLevelLocation.z - MinLimits.z);
    fThisVolume -= 1.0f - fVolMultiplier;
    if (fThisVolume < 0.0f)
        return 0.0f;

    if (bIsBoat)
    {
        fThisVolume *= fVolMultiplier;
        fThisVolume *= fThisVolume;
    }

    VolumeUnderWater += fThisVolume;

    AverageOfWaterLevel.z = (WaterLevelLocation.z + MinLimits.z) * 0.5f * zsc;
    AverageOfWaterLevel.x = WaterLevelLocation.x * xsc;
    AverageOfWaterLevel.y = WaterLevelLocation.y * ysc;

    if (bUpsideDown)
        AverageOfWaterLevel = AverageOfWaterLevel * -1.0f;

    fFraction = 1.0f / count;
    fRemainingSlice = 1.0f - fFraction;
    CentreOfBuoyancy = CentreOfBuoyancy * fRemainingSlice + AverageOfWaterLevel * fFraction * fThisVolume;

    count += 1.0f;

    bBuoyancyCalcValid = true;

    return fThisVolume;
}

cBuoyancy::~cBuoyancy() {}

bool cBuoyancy::ProcessBuoyancyBoat(CVehicle* pVehicle, float fBouyConst, CVector* pCentreOfBuoyancy, CVector* pBuoyancyForce, bool bCollidingWithMap)
{
    CVector vec = pVehicle->GetPosition();

    if (CWaterLevel::GetWaterLevel(vec.x, vec.y, vec.z, &fWaterLevel, pVehicle->m_nPhysicalFlags.bForceFullWaterCheck, NULL))
    {
        mat = pVehicle->GetMatrix();

        PreCalcSetup(pVehicle, fBouyConst);

        tWaterLevel WaterLevelStatus;
        CVector vecWaterLoc, vecWaterNorm;
        float x, y;
        int16 i, j;
        float fCurrentVolume = 0.0f;
        float fVolumeMult = 1.0f / ((MaxLimits.z - MinLimits.z) * 9.0f);

        for (x = MinLimits.x, i = 0; i < 3; i++, x += xstep)
        {
            for (j = 0, y = MinLimits.y; j < 3; j++, y += ystep)
            {
                vecWaterLoc.x = x;
                vecWaterLoc.y = y;
                vecWaterLoc.z = 0.0f;
                vecWaterNorm.x = 0.0f;
                vecWaterNorm.y = 0.0f;
                vecWaterNorm.z = 1.0f;

                FindWaterLevelNorm(ShipPos, &vecWaterLoc, &WaterLevelStatus, &vecWaterNorm);

                static const float MellowNormal = 2.0f;
                vecWaterNorm = (vecWaterNorm + MellowNormal * CVector(0.0f, 0.0f, 1.0f)) / (MellowNormal + 1.0f);

                switch (pVehicle->GetModelIndex())
                {
                    case MODEL_MARQUIS:
                        fVolMultiplier = fBoatVolumeDistributionSail[j][i];
                        break;
                    case MODEL_COASTG:
                    case MODEL_DINGHY:
                        fVolMultiplier = fBoatVolumeDistributionDinghy[j][i];
                        break;
                    case MODEL_SQUALO:
                    case MODEL_SPEEDER:
                    case MODEL_JETMAX:
                    case MODEL_LAUNCH:
                        fVolMultiplier = fBoatVolumeDistributionSpeed[j][i];
                        break;
                    default:
                        fVolMultiplier = fBoatVolumeDistribution[j][i];
                        break;
                }

                if (WaterLevelStatus != HIGH_N_DRY)
                {
                    fCurrentVolume = fVolumeMult * SimpleSumBuoyancyData(vecWaterLoc, WaterLevelStatus);
                    fCurrentVolume = fCurrentVolume * BuoyancyConstant * CTimer::GetTimeStep();

                    CVector vecPointSpeed(x, y, 0.0f);
                    vecPointSpeed = Multiply3x3(pVehicle->GetMatrix(), vecPointSpeed);
                    vecPointSpeed = pVehicle->GetSpeed(vecPointSpeed);

                    float fNormalSpeed = DotProduct(vecPointSpeed, vecWaterNorm);
                    fCurrentVolume *= MAX(0.0f, 1.0f - pVehicle->pHandling->fSuspensionDamping * fNormalSpeed);

                    pBuoyancyForce->z += fCurrentVolume;

                    if (!bCollidingWithMap)
                        pVehicle->ApplyTurnForce(fCurrentVolume * vecWaterNorm, Multiply3x3(mat, vecWaterLoc));
                }
            }
        }

        VolumeUnderWater = fVolumeMult * VolumeUnderWater;

        *pCentreOfBuoyancy = Multiply3x3(mat, CentreOfBuoyancy);

        if (bIsBoat)
            return true;

        return bBuoyancyCalcValid;
    }

    return false;
}

void cBuoyancy::AddSplashParticles(CPhysical* pPhysical, CVector pos1, CVector pos2, CVector normal, bool isPed)
{
    CVector vec = pos2 - pos1;
    float vecLength = vec.Magnitude();

    CVector velocity = pPhysical->m_vecMoveSpeed;
    float velMag = velocity.Magnitude();

    static const float velCap = 0.1f;
    if (velMag > velCap)
    {
        velocity = velocity / velMag * velCap;
        velMag = velCap;
    }

    if (velMag > 0.05f)
    {
        FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.1f, 0.5f, 1.0f, 0.2f);

        if (isPed)
        {
            fxMults.m_size *= 0.5f;
            fxMults.m_life *= 0.5f;
        }

        // on 30 Hz ticks, see FxWheelEmitTimeStep
        const bool bEmitTick = CTimer::GetTicks30() != 0;
        int32 numParticles = bEmitTick ? MAX(1, (int32)(vecLength * 2.0f)) : 0;

        CVector vel;
        const float constA = 120.0f;
        const float constB = 60.0f;
        const float constC = 0.0f;
        CVector vecA = constA * (velocity * CVector(0.0f, 0.0f, -1.0f));
        CVector vecC = constC * (pPhysical->m_vecMoveSpeed * CVector(1.0f, 1.0f, 0.0f));

        for (int32 i = 0; i < numParticles; i++)
        {
            CVector pos = pPhysical->GetMatrix() * (pos1 + vec * (i / (float)numParticles));

            if (!pPhysical->GetIsTypePed())
            {
                normal = pos - pPhysical->GetPosition();
            }
            normal.z = 0.0f;
            normal.Normalise();

            CVector vecB = constB * (normal * velMag);
            vel = vecA + vecB + vecC;

            pos += normal * CGeneral::GetRandomNumberInRange(0.0f, 0.5f);

            g_fx.m_fxSysWaterSplash->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
        }

        if (pPhysical->GetIsTypePed())
        {
            CPed* pPed = (CPed*)pPhysical;

            CVector forward = pPhysical->GetMatrix().GetForward();
            float angle = CMaths::GetAngleBetweenPoints(forward.x, forward.y, 0.0f, 0.0f);
            angle = 180.0f + CMaths::LimitAngle(angle);

            FxPrtMult_c fxMultsWake(1.0f, 1.0f, 1.0f, 0.2f, 0.4f, 0.0f, 0.5f);
            CVector velWake(0.0f, 0.0f, 0.0f);
            CVector pos = pPhysical->GetPosition() + 0.4f * pPhysical->GetForward();

            if (!pPed->GetPedIntelligence()->GetTaskSwim())
            {
                if (pPed->GetPlayerData())
                {
                    pos.z = pPed->GetPlayerData()->m_waterHeight;
                }
                else
                {
                    pos.z += 0.5f;
                }

                if (bEmitTick)
                    g_fx.m_fxSysWake->AddParticle(&pos, &velWake, 0.0f, &fxMultsWake, angle, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);

                pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_WAKE, 0.0f, 1.0f, NULL, 0, 0, 0);
            }
        }

        AudioEngine.ReportWaterSplash(pPhysical, -100.0f, false);
    }
}
