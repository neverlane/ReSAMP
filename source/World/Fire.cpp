#include "Fire.h"

#include "../Collision/ColPoint.h"
#include "../Core/General.h"
#include "../Core/Maths/Vector2D.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/Player.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/World/Coronas.h"
#include "../Renderer/World/Effects/Fx.h"
#include "../Renderer/World/Effects/FxManager.h"
#include "../Renderer/World/Effects/FxSystem.h"
#include "../Renderer/World/Effects/FxUtils.h"
#include "../Renderer/World/PointLights.h"
#include "../Renderer/World/RtShadows.h"
#include "../Renderer/World/Shadows.h"
#include "../Scripts/Script.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "Camera/Camera.h"
#include "Objects/Object.h"
#include "Pools.h"
#include "Water/WaterLevel.h"
#include "World.h"

#include <tracy/Tracy.hpp>

#include <float.h>
#include <string.h>

CFireManager gFireManager;

// ray traced lights: a fire's light, how far over the flames, how much further than the original's it reaches, how
// much further each strength on from 1 and its colour
static const float RT_FIRE_LIGHT_HEIGHT = 1.0f;
static const float RT_FIRE_LIGHT_RANGE_SCALE = 1.4f;
static const float RT_FIRE_LIGHT_RANGE_PER_STRENGTH = 0.5f;
static const float RT_FIRE_LIGHT_COLOUR[3] = {2.2f, 1.07f, 0.27f};

CFire::CFire()
{
    Initialise();
}

void CFire::Initialise()
{
    m_bActive = false;
    m_bCreatedByScript = false;
    m_bMakesNoise = true;
    m_bBeingExtinguished = false;
    ScriptReferenceIndex = 1;
    m_vLocation = CVector(0.0f, 0.0f, 0.0f);
    m_nTimeToBurn = 0;
    m_pEntityOnFire = NULL;
    m_pEntityStartedFire = NULL;
    m_Strength = 1.0f;
    m_bFirstGeneration = true;
    m_fxSysPtr = NULL;
    m_nNumGenerationsAllowed = FIRE_DEFAULT_GENERATIONS;
    m_RemovalDist = FIRE_REMOVAL_DIST;
}

CFire::~CFire() {}

CFireManager::CFireManager()
{
    Init();
}

CFireManager::~CFireManager() {}

void CFireManager::Init()
{
    for (int32 FireNum = 0; FireNum < MAX_NUM_FIRES; FireNum++)
        m_Fires[FireNum].Initialise();

    m_nMaxGenerationsAllowed = FIRE_NO_GENERATIONS_LIMIT;
}

void CFireManager::Shutdown()
{
    for (int32 FireNum = 0; FireNum < MAX_NUM_FIRES; FireNum++)
    {
        m_Fires[FireNum].m_bCreatedByScript = false;
        m_Fires[FireNum].Extinguish();
    }
}

CFire* CFireManager::GetNextFreeFire(bool bCanOverwriteAnExistingFire)
{
    int32 i;

    for (i = 0; i < MAX_NUM_FIRES; i++)
    {
        if (!m_Fires[i].m_bActive && !m_Fires[i].m_bCreatedByScript)
            return &m_Fires[i];
    }

    if (bCanOverwriteAnExistingFire)
    {
        for (i = 0; i < MAX_NUM_FIRES; i++)
        {
            if (!m_Fires[i].m_bCreatedByScript || !m_Fires[i].m_bFirstGeneration)
            {
                m_Fires[i].m_bCreatedByScript = false;
                m_Fires[i].Extinguish();
                return &m_Fires[i];
            }
        }
    }

    return NULL;
}

CFire* CFireManager::StartFire(CVector vecLocation, float fFireSize, bool bExtinguishEnabled, CEntity* pStartedFireEntity, uint32 ArgBurnTime, int8 NumGenerationsAllowed,
                               bool bReportFire)
{
    float WaterZ;

    if (CWaterLevel::GetWaterLevelNoWaves(vecLocation.x, vecLocation.y, vecLocation.z, &WaterZ, NULL, NULL))
    {
        if (WaterZ > vecLocation.z)
            return NULL;
    }

    CFire* pNewFire = GetNextFreeFire(false);
    if (pNewFire)
    {
        pNewFire->m_bActive = true;
        pNewFire->m_bCreatedByScript = false;
        pNewFire->m_bMakesNoise = true;
        pNewFire->m_bFirstGeneration = true;
        pNewFire->m_vLocation = vecLocation;
        pNewFire->m_nTimeToBurn = CTimer::GetTimeInMilliseconds() + (uint32)(ArgBurnTime * CGeneral::GetRandomNumberInRange(1.0f, FIRE_BURN_TIME_MAX_SCALE));
        CLEAR_REFERENCE(pNewFire->m_pEntityOnFire);
        pNewFire->m_pEntityOnFire = NULL;
        pNewFire->m_bBeingExtinguished = false;
        CLEAR_REFERENCE(pNewFire->m_pEntityStartedFire);
        pNewFire->m_pEntityStartedFire = pStartedFireEntity;
        pNewFire->m_nNumGenerationsAllowed = NumGenerationsAllowed < gFireManager.m_nMaxGenerationsAllowed ? NumGenerationsAllowed : gFireManager.m_nMaxGenerationsAllowed;
        pNewFire->m_Strength = 1.0f;

        if (pStartedFireEntity)
            REGISTER_REFERENCE(pStartedFireEntity, &pNewFire->m_pEntityStartedFire);

        pNewFire->CreateFxSysForStrength(&pNewFire->m_vLocation, NULL);
    }

    return pNewFire;
}

CFire* CFireManager::StartFire(CEntity* pBurningEntity, CEntity* pStartedFireEntity, float fFireSize, bool bExtinguishEnabled, uint32 ArgBurnTime, int8 NumGenerationsAllowed)
{
    CFire* pNewFire;
    CPed* pBurningPed;
    CVehicle* pBurningVehicle;
    CObject* pBurningObject;

    if (pBurningEntity->GetIsTypePed())
    {
        pBurningPed = (CPed*)pBurningEntity;
        if (pBurningPed->m_pFire)
            return NULL;
        if (!pBurningPed->IsPedInControl())
            return NULL;
        if (pBurningPed->m_nPhysicalFlags.bNotDamagedByFlames)
            return NULL;
    }
    else if (pBurningEntity->GetIsTypeVehicle())
    {
        pBurningVehicle = (CVehicle*)pBurningEntity;
        if (pBurningVehicle->m_pFire)
            return NULL;
        if (pBurningVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile*)pBurningVehicle)->Damage.GetEngineStatus() >= DT_ENGINE_ON_FIRE)
            return NULL;
        if (pBurningVehicle->m_nPhysicalFlags.bNotDamagedByFlames)
            return NULL;
    }
    else if (pBurningEntity->GetType() == ENTITY_TYPE_OBJECT)
    {
        pBurningObject = (CObject*)pBurningEntity;
        if (pBurningObject->m_pFire)
            return NULL;
    }

    pNewFire = GetNextFreeFire(false);
    if (pNewFire)
    {
        if (pBurningEntity->GetIsTypePed())
        {
            pBurningPed = (CPed*)pBurningEntity;
            pBurningPed->m_pFire = pNewFire;
        }
        else if (pBurningEntity->GetIsTypeVehicle())
        {
            CVehicle* pVehicle = (CVehicle*)pBurningEntity;
            pVehicle->m_pFire = pNewFire;
        }
        else if (pBurningEntity->GetType() == ENTITY_TYPE_OBJECT)
        {
            CObject* pObject = (CObject*)pBurningEntity;
            pObject->m_pFire = pNewFire;
        }

        CVector vecLocation = pBurningEntity->GetPosition();
        pNewFire->m_bActive = true;
        pNewFire->m_bCreatedByScript = false;
        pNewFire->m_bBeingExtinguished = false;
        pNewFire->m_bFirstGeneration = true;
        pNewFire->m_vLocation = vecLocation;
        pNewFire->m_Strength = 1.0f;

        if (pBurningEntity->GetIsTypePed() && ((CPed*)pBurningEntity)->IsPlayer())
            pNewFire->m_nTimeToBurn = CTimer::GetTimeInMilliseconds() + FIRE_PLAYER_BURN_TIME;
        else if (pBurningEntity->GetType() == ENTITY_TYPE_VEHICLE)
            pNewFire->m_nTimeToBurn = CTimer::GetTimeInMilliseconds() + FIRE_VEHICLE_BURN_TIME + CGeneral::GetRandomNumberInRange(0, FIRE_BURN_TIME_RANDOM);
        else
            pNewFire->m_nTimeToBurn = CTimer::GetTimeInMilliseconds() + ArgBurnTime + CGeneral::GetRandomNumberInRange(0, FIRE_BURN_TIME_RANDOM);

        CLEAR_REFERENCE(pNewFire->m_pEntityOnFire);
        pNewFire->m_pEntityOnFire = pBurningEntity;
        REGISTER_REFERENCE(pBurningEntity, &pNewFire->m_pEntityOnFire);

        CLEAR_REFERENCE(pNewFire->m_pEntityStartedFire);
        pNewFire->m_pEntityStartedFire = pStartedFireEntity;
        if (pStartedFireEntity)
            pStartedFireEntity->RegisterReference(&pNewFire->m_pEntityStartedFire);

        pNewFire->m_bMakesNoise = true;
        pNewFire->m_nNumGenerationsAllowed = NumGenerationsAllowed < gFireManager.m_nMaxGenerationsAllowed ? NumGenerationsAllowed : gFireManager.m_nMaxGenerationsAllowed;

        pNewFire->CreateFxSysForStrength(&pNewFire->m_vLocation, NULL);

        CVector posFire;
    }

    return pNewFire;
}

bool CFireManager::PlentyFiresAvailable()
{
    int32 FreeFires = 0;

    for (int32 C = 0; C < MAX_NUM_FIRES; C++)
    {
        if (!m_Fires[C].m_bActive)
        {
            FreeFires++;
            if (FreeFires >= FIRE_PLENTY_FREE_FIRES)
                return true;
        }
    }

    return false;
}

void CFire::CreateFxSysForStrength(rw::V3d* vecPosition, rw::Matrix* parentMat)
{
    if (m_fxSysPtr)
    {
        m_fxSysPtr->Kill();
        m_fxSysPtr = NULL;
    }

    if (m_Strength <= 1.0f)
        m_fxSysPtr = g_fxMan.CreateFxSystem("fire", vecPosition, parentMat, true);
    else if (m_Strength <= 2.0f)
        m_fxSysPtr = g_fxMan.CreateFxSystem("fire_med", vecPosition, parentMat, true);
    else
        m_fxSysPtr = g_fxMan.CreateFxSystem("fire_large", vecPosition, parentMat, true);

    if (m_fxSysPtr)
        m_fxSysPtr->Play();
}

void CFire::Extinguish()
{
    if (m_bActive)
    {
        m_nTimeToBurn = 0;
        m_bActive = false;
        m_bBeingExtinguished = false;
        m_bFirstGeneration = true;

        if (m_fxSysPtr)
        {
            m_fxSysPtr->Kill();
            m_fxSysPtr = NULL;
        }

        if (m_pEntityOnFire)
        {
            if (m_pEntityOnFire->GetType() == ENTITY_TYPE_PED)
            {
                CPed* pPed = (CPed*)m_pEntityOnFire;
                pPed->m_pFire = NULL;
            }
            else if (m_pEntityOnFire->GetType() == ENTITY_TYPE_VEHICLE)
            {
                CVehicle* pVehicle = (CVehicle*)m_pEntityOnFire;
                pVehicle->m_pFire = NULL;
            }

            CLEAR_REFERENCE(m_pEntityOnFire);
            m_pEntityOnFire = NULL;
        }
    }
}

void CFireManager::ExtinguishPoint(CVector Coors, float Radius)
{
    for (int32 FireIndex = 0; FireIndex < MAX_NUM_FIRES; FireIndex++)
    {
        if (m_Fires[FireIndex].m_bActive)
        {
            const float DistSqr = (Coors.x - m_Fires[FireIndex].m_vLocation.x) * (Coors.x - m_Fires[FireIndex].m_vLocation.x) +
                                  (Coors.y - m_Fires[FireIndex].m_vLocation.y) * (Coors.y - m_Fires[FireIndex].m_vLocation.y) +
                                  (Coors.z - m_Fires[FireIndex].m_vLocation.z) * (Coors.z - m_Fires[FireIndex].m_vLocation.z);

            if (DistSqr < Radius * Radius)
            {
                m_Fires[FireIndex].m_bCreatedByScript = false;
                m_Fires[FireIndex].Extinguish();
            }
        }
    }
}

bool CFireManager::ExtinguishPointWithWater(CVector Coors, float Radius, float fStrength)
{
    bool foundFireToExtinguish = false;

    for (int32 FireIndex = 0; FireIndex < MAX_NUM_FIRES; FireIndex++)
    {
        if (m_Fires[FireIndex].m_bActive)
        {
            const float DistSqr = (Coors.x - m_Fires[FireIndex].m_vLocation.x) * (Coors.x - m_Fires[FireIndex].m_vLocation.x) +
                                  (Coors.y - m_Fires[FireIndex].m_vLocation.y) * (Coors.y - m_Fires[FireIndex].m_vLocation.y) +
                                  (Coors.z - m_Fires[FireIndex].m_vLocation.z) * (Coors.z - m_Fires[FireIndex].m_vLocation.z);

            if (DistSqr < Radius * Radius)
            {
                float OldStrength = m_Fires[FireIndex].m_Strength;

                m_Fires[FireIndex].m_Strength -= (fStrength / FIRE_WATER_EXTINGUISH_STEPS) * CTimer::GetTimeStep();

                {
                    rw::V3d pos = m_Fires[FireIndex].m_vLocation;
                    pos.x += ((CGeneral::GetRandomNumber() & 255) - 128) * 0.01f;
                    pos.y += ((CGeneral::GetRandomNumber() & 255) - 128) * 0.01f;
                    pos.z += (CGeneral::GetRandomNumber() & 255) * 0.005f;

                    rw::V3d vel1 = {0.0f, 0.0f, 0.8f};
                    rw::V3d vel2 = {0.0f, 0.0f, 1.4f};

                    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.6f, 0.75f, 0.0f, 0.4f);

                    g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel1, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
                    g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel2, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);

                    m_Fires[FireIndex].m_bBeingExtinguished = true;
                }

                if (m_Fires[FireIndex].m_Strength < 0.0f)
                    m_Fires[FireIndex].Extinguish();
                else if ((int32)OldStrength != (int32)m_Fires[FireIndex].m_Strength)
                    m_Fires[FireIndex].CreateFxSysForStrength(&m_Fires[FireIndex].m_vLocation, NULL);

                foundFireToExtinguish = true;
            }
        }
    }

    return foundFireToExtinguish;
}

bool CFireManager::IsScriptFireExtinguished(int16 FireNum)
{
    return !m_Fires[FireNum].m_bActive;
}

void CFireManager::RemoveScriptFire(int16 FireNum)
{
    if (m_Fires[FireNum].m_bCreatedByScript)
    {
        m_Fires[FireNum].m_bCreatedByScript = false;
        m_Fires[FireNum].Extinguish();
    }
}

void CFireManager::RemoveAllScriptFires()
{
    for (int32 FireNum = 0; FireNum < MAX_NUM_FIRES; FireNum++)
    {
        if (m_Fires[FireNum].m_bCreatedByScript)
        {
            m_Fires[FireNum].m_bCreatedByScript = false;
            m_Fires[FireNum].Extinguish();
        }
    }
}

void CFireManager::ClearAllScriptFireFlags()
{
    for (int32 FireNum = 0; FireNum < MAX_NUM_FIRES; FireNum++)
        m_Fires[FireNum].m_bCreatedByScript = false;
}

uint8 CCreepingFire::m_aFireStatus[CRFIRE_GRIDSIZE][CRFIRE_GRIDSIZE];

int32 CFireManager::GetNumFiresInRange(CVector* pos, float range)
{
    int numFiresInRange = 0;

    for (int32 i = 0; i < MAX_NUM_FIRES; i++)
    {
        if (m_Fires[i].m_bActive && !m_Fires[i].m_bCreatedByScript)
        {
            CVector2D vecNewFire = CVector2D::ConvertTo2D(m_Fires[i].m_vLocation) - CVector2D::ConvertTo2D(*pos);

            if (vecNewFire.Magnitude() <= range)
                numFiresInRange++;
        }
    }

    return numFiresInRange;
}

void CCreepingFire::Update()
{
    ZoneScopedN("CCreepingFire::Update");
    int32 X, Y;

    // a cell per 30 Hz tick, so the grid recovers at any frame rate as at 30 fps
    for (uint32 tick = 0; tick < CTimer::GetTicks30(); tick++)
    {
        uint32 Counter = CTimer::m_FrameCounter30 - tick;
        X = Counter & (CRFIRE_GRIDSIZE - 1);
        Y = (Counter >> CRFIRE_GRIDSIZE_SHIFT) & (CRFIRE_GRIDSIZE - 1);

        switch (m_aFireStatus[X][Y])
        {
            case CRFRSTAT_BURNT1:
                m_aFireStatus[X][Y] = CRFRSTAT_READY;
                break;
            case CRFRSTAT_BURNT2:
            case CRFRSTAT_BURNT3:
                m_aFireStatus[X][Y]--;
                break;
        }
    }
}

int32 CFireManager::StartScriptFire(const CVector& Coors, CEntity* pEntity, float fFireSize, bool bExtinguishEnabled, int8 NumGenerationsAllowed, int32 Strength)
{
    CFire* pNewFire;
    CPed* pBurningPed;
    CVehicle* pBurningVehicle;
    int32 FireIndex, UniqueID;

    if (pEntity)
    {
        if (pEntity->GetIsTypePed())
        {
            pBurningPed = (CPed*)pEntity;
            if (pBurningPed->m_pFire)
            {
                pBurningPed->m_pFire->m_bCreatedByScript = false;
                pBurningPed->m_pFire->Extinguish();
            }
        }
        else if (pEntity->GetIsTypeVehicle())
        {
            pBurningVehicle = (CVehicle*)pEntity;
            if (pBurningVehicle->m_pFire)
            {
                pBurningVehicle->m_pFire->m_bCreatedByScript = false;
                pBurningVehicle->m_pFire->Extinguish();
            }

            if (pBurningVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            {
                if (((CAutomobile*)pBurningVehicle)->Damage.GetEngineStatus() >= DT_ENGINE_ON_FIRE)
                    ((CAutomobile*)pBurningVehicle)->Damage.SetEngineStatus(215);
            }
        }
    }

    pNewFire = GetNextFreeFire(true);
    if (pNewFire == NULL)
        return -1;

    pNewFire->m_bActive = true;
    pNewFire->m_bCreatedByScript = true;
    pNewFire->m_bMakesNoise = true;
    pNewFire->m_vLocation = Coors;
    pNewFire->m_bBeingExtinguished = false;
    pNewFire->m_bFirstGeneration = true;
    pNewFire->m_nNumGenerationsAllowed = NumGenerationsAllowed < gFireManager.m_nMaxGenerationsAllowed ? NumGenerationsAllowed : gFireManager.m_nMaxGenerationsAllowed;

    CLEAR_REFERENCE(pNewFire->m_pEntityOnFire);
    pNewFire->m_pEntityOnFire = pEntity;
    if (pEntity)
        REGISTER_REFERENCE(pEntity, &pNewFire->m_pEntityOnFire);

    CLEAR_REFERENCE(pNewFire->m_pEntityStartedFire);
    pNewFire->m_pEntityStartedFire = NULL;

    pNewFire->m_Strength = Strength;

    if (pEntity)
    {
        CVector posFire;
        posFire.x = posFire.y = posFire.z = 0.0f;

        if (pEntity->GetIsTypePed())
        {
            ((CPed*)pEntity)->m_pFire = pNewFire;
            posFire = pEntity->GetPosition();
            pNewFire->CreateFxSysForStrength(&posFire, NULL);
        }
        else if (pEntity->GetIsTypeVehicle())
        {
            ((CVehicle*)pEntity)->m_pFire = pNewFire;
            posFire = pEntity->GetPosition();
            pNewFire->CreateFxSysForStrength(&posFire, NULL);
        }
    }
    else
        pNewFire->CreateFxSysForStrength((rw::V3d*)&Coors, NULL);

    FireIndex = (int32)(pNewFire - m_Fires);
    UniqueID = CTheScripts::GetNewUniqueScriptThingIndex(FireIndex, SCRIPT_THING_FIRE);

    return UniqueID;
}

bool CCreepingFire::TryToStartFireAtCoors(CVector NewFireCoors, int8 NewNumGenerationsAllowed, bool bIgnoreMaterial, bool bCreatedByScript, float MaxDownDist)
{
    bool bSuccess = false;

    int32 X = (int32)NewFireCoors.x & (CRFIRE_GRIDSIZE - 1);
    int32 Y = (int32)NewFireCoors.y & (CRFIRE_GRIDSIZE - 1);

    if (m_aFireStatus[X][Y] == CRFRSTAT_READY && gFireManager.PlentyFiresAvailable())
    {
        CColPoint TestColPoint;
        CEntity* TestEntity;
        CVector TestCoors = NewFireCoors;

        if (CWorld::ProcessVerticalLine(TestCoors, NewFireCoors.z - MaxDownDist, TestColPoint, TestEntity, true, false, false, false, false, false, NULL))
        {
            m_aFireStatus[X][Y] = CRFRSTAT_BURNT3;

            TestCoors.z = TestColPoint.GetPosition().z;

            // extinguishable, and reported unless a script started it
            CFire* pFire = gFireManager.StartFire(TestCoors, FIRE_DEFAULT_SIZE, true, NULL, CREEPING_FIRE_BURN_TIME, NewNumGenerationsAllowed, !bCreatedByScript);
            if (pFire)
            {
                pFire->m_bFirstGeneration = false;
                pFire->m_bCreatedByScript = bCreatedByScript;
                bSuccess = true;
            }
        }
    }

    return bSuccess;
}

void CFire::ProcessFire()
{
    float OldStrength = m_Strength;

    m_Strength = MIN(FIRE_MAX_STRENGTH, m_Strength + CTimer::GetTimeStep() * FIRE_STRENGTH_GROWTH);

    if ((int32)OldStrength != (int32)m_Strength)
        m_Strength = OldStrength;

    if (m_pEntityOnFire)
    {
        m_vLocation = m_pEntityOnFire->GetPosition();

        if (m_pEntityOnFire->GetType() == ENTITY_TYPE_PED)
        {
            CPed* pPed = (CPed*)m_pEntityOnFire;

            if (pPed->m_pFire != this)
            {
                Extinguish();
                return;
            }

            if (pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DEAD)
                m_vLocation.z -= 1.0f;

            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            {
                if (pPed->m_pMyVehicle->GetModelIndex() != MODEL_FIRETRUK && pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                    pPed->m_pMyVehicle->m_nHealth = FIRE_PED_VEHICLE_HEALTH;
            }
            else if (!pPed->IsPlayer() && !pPed->IsAlive())
            {
                pPed->m_nPhysicalFlags.bRenderScorched = true;
            }
        }
        else if (m_pEntityOnFire->GetType() == ENTITY_TYPE_VEHICLE)
        {
            if (((CVehicle*)m_pEntityOnFire)->m_pFire != this)
            {
                Extinguish();
                return;
            }

            if (!m_bCreatedByScript)
                ((CVehicle*)m_pEntityOnFire)->InflictDamage(m_pEntityStartedFire, WEAPONTYPE_FLAMETHROWER, CTimer::GetTimeStep() * FIRE_VEHICLE_DAMAGE, CVector(0.0f, 0.0f, 0.0f));

            if (((CVehicle*)m_pEntityOnFire)->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            {
                CVector offsetVec = ((CVehicleModelInfo*)CModelInfo::GetModelInfo(m_pEntityOnFire->GetModelIndex()))->GetPosnOnVehicle(VEHICLE_HEADLIGHTS_POSN);
                offsetVec.z += FIRE_ON_VEHICLE_HEIGHT;
                m_vLocation = m_pEntityOnFire->GetMatrix() * offsetVec;
            }
        }

        if (m_fxSysPtr)
        {
            CVector pos = m_vLocation + ((CPhysical*)m_pEntityOnFire)->m_vecMoveSpeed * (CTimer::GetTimeStep() * 2.0f);
            m_fxSysPtr->SetOffsetPos(&pos);
        }
    }

    if (m_pEntityOnFire == NULL || m_pEntityOnFire->GetType() != ENTITY_TYPE_VEHICLE)
    {
        if (!FindPlayerVehicle() && !FindPlayerPed()->m_pFire && !FindPlayerPed()->m_nPhysicalFlags.bNotDamagedByFlames && !FindPlayerPed()->m_pAttachToEntity)
        {
            CVector Diff;
            Diff = FindPlayerPed()->GetPosition() - m_vLocation;
            if (Diff.MagnitudeSqr() < FIRE_PLAYER_CATCH_DIST_SQR)
            {
                FindPlayerPed()->DoStuffToGoOnFire();
                gFireManager.StartFire(FindPlayerPed(), m_pEntityStartedFire, FIRE_DEFAULT_SIZE, true, FIRE_ENTITY_BURN_TIME, FIRE_DEFAULT_GENERATIONS);
            }
        }
    }

    // rolled once per 30 Hz tick, to spread at any frame rate as at 30 fps
    for (uint32 tick = 0; tick < CTimer::GetTicks30(); tick++)
    {
        if ((CGeneral::GetRandomNumber() & 31) == 0)
        {
            CVehiclePool& VehPool = CPools::GetVehiclePool();
            CVehicle* pVehicle;

            int32 i = VehPool.GetSize();
            while (i--)
            {
                pVehicle = VehPool.GetSlot(i);
                if (pVehicle && !pVehicle->m_pFire && pVehicle->GetModelIndex() != MODEL_FIRETRUK)
                {
                    if ((pVehicle->GetPosition() - m_vLocation).Magnitude() < FIRE_VEHICLE_CATCH_DIST)
                    {
                        // a burning bmx no longer sets the local player on fire
                        if (pVehicle->GetVehicleType() != VEHICLE_TYPE_BMX)
                            gFireManager.StartFire(pVehicle, m_pEntityStartedFire, FIRE_DEFAULT_SIZE, true, FIRE_ENTITY_BURN_TIME, 0);
                    }
                }
            }
        }
    }

    if ((CGeneral::GetRandomNumber() & 3) == 0)
    {
        CObjectPool& ObjPool = CPools::GetObjectPool();
        CObject* pObject;

        int32 i = ObjPool.GetSize();
        while (i--)
        {
            pObject = ObjPool.GetSlot(i);
            if (pObject && (pObject->GetPosition() - m_vLocation).Magnitude() < FIRE_OBJECT_DAMAGE_DIST)
                pObject->ObjectFireDamage(CTimer::GetTimeStep() * FIRE_OBJECT_DAMAGE, m_pEntityStartedFire);
        }
    }

    // rolled once per 30 Hz tick, to spread at any frame rate as at 30 fps
    for (uint32 tick = 0; tick < CTimer::GetTicks30(); tick++)
    {
        if (m_nNumGenerationsAllowed > 0 && (CGeneral::GetRandomNumber() & 127) == 0)
        {
            int32 numFiresActive = 0;
            for (int32 i = 0; i < MAX_NUM_FIRES; i++)
            {
                if (gFireManager.m_Fires[i].m_bActive)
                    numFiresActive++;
            }

            if (numFiresActive < FIRE_MAX_FIRES_TO_SPREAD)
            {
                CVector RandomOffset(CGeneral::GetRandomNumberInRange(-1.0f, 1.0f), CGeneral::GetRandomNumberInRange(-1.0f, 1.0f), 0.0f);
                RandomOffset.Normalise();
                RandomOffset *= CGeneral::GetRandomNumberInRange(FIRE_SPREAD_MIN_DIST, FIRE_SPREAD_MAX_DIST);
                RandomOffset += m_vLocation;
                RandomOffset.z += FIRE_SPREAD_HEIGHT;

                CCreepingFire::TryToStartFireAtCoors(RandomOffset, m_nNumGenerationsAllowed - 1, false, m_bCreatedByScript, FIRE_SPREAD_MAX_DOWN_DIST);
            }
        }
    }

    // rolled once per 30 Hz tick, to spread at any frame rate as at 30 fps
    for (uint32 tick = 0; tick < CTimer::GetTicks30(); tick++)
    {
        if (m_Strength <= 2.0f && m_nNumGenerationsAllowed && (CGeneral::GetRandomNumber() & 15) == 0)
        {
            int32 RandomFire = CGeneral::GetRandomNumberInRange(0, MAX_NUM_FIRES);

            if (&gFireManager.m_Fires[RandomFire] != this && gFireManager.m_Fires[RandomFire].m_bActive && !gFireManager.m_Fires[RandomFire].m_bCreatedByScript &&
                gFireManager.m_Fires[RandomFire].m_Strength <= 1.0f)
            {
                if ((m_vLocation - gFireManager.m_Fires[RandomFire].m_vLocation).Magnitude() < FIRE_MERGE_DIST)
                {
                    m_vLocation = 0.7f * m_vLocation + 0.3f * gFireManager.m_Fires[RandomFire].m_vLocation;
                    m_Strength += 1.0f;
                    m_nTimeToBurn = m_nTimeToBurn > CTimer::GetTimeInMilliseconds() + FIRE_LEVEL_BURN_TIME ? m_nTimeToBurn : CTimer::GetTimeInMilliseconds() + FIRE_LEVEL_BURN_TIME;
                    CreateFxSysForStrength(&m_vLocation, NULL);
                    m_nNumGenerationsAllowed = m_nNumGenerationsAllowed < gFireManager.m_Fires[RandomFire].m_nNumGenerationsAllowed
                                                   ? m_nNumGenerationsAllowed
                                                   : gFireManager.m_Fires[RandomFire].m_nNumGenerationsAllowed;
                    gFireManager.m_Fires[RandomFire].Extinguish();
                }
            }
        }
    }

    if (m_fxSysPtr)
    {
        float fireLevel = MIN(m_Strength - (int32)m_Strength, (m_nTimeToBurn - CTimer::GetTimeInMilliseconds()) / FIRE_FADE_TIME);
        m_fxSysPtr->SetConstTime(true, fireLevel);
    }

    if ((CTimer::GetTimeInMilliseconds() < m_nTimeToBurn && (TheCamera.GetPosition() - m_vLocation).Magnitude2D() < m_RemovalDist) || m_bCreatedByScript)
    {
        // ray traced lights: orange, over the flames, further the stronger it burns, flickering smoothly where a random
        // brightness each frame strobes
        if (AreRtLightsEnabled())
        {
            CVector vecLight = m_vLocation;
            vecLight.z += RT_FIRE_LIGHT_HEIGHT;
            float fRange = FIRE_LIGHT_RADIUS * RT_FIRE_LIGHT_RANGE_SCALE * (1.0f + RT_FIRE_LIGHT_RANGE_PER_STRENGTH * (MIN(m_Strength, 3.0f) - 1.0f));
            float fBrightness = RtShadowsFlicker((uint32)(this - gFireManager.m_Fires));
            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, vecLight, CVector(0.0f, 0.0f, 0.0f), fRange, RT_FIRE_LIGHT_COLOUR[0] * fBrightness,
                                   RT_FIRE_LIGHT_COLOUR[1] * fBrightness, RT_FIRE_LIGHT_COLOUR[2] * fBrightness, CPointLights::FOGEFF_OFF, false, NULL);
        }
        else
        {
            // a smooth flicker, a random brightness each frame strobed at a high frame rate
            float fBrightness = RtShadowsFlicker((uint32)(this - gFireManager.m_Fires)) * 0.25f;

            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, m_vLocation, CVector(0.0f, 0.0f, 0.0f), FIRE_LIGHT_RADIUS, fBrightness, fBrightness, 0.0f,
                                   CPointLights::FOGEFF_OFF, false, NULL);
        }
    }
    else
    {
        if (m_Strength <= 1.0f)
            Extinguish();
        else
        {
            m_Strength -= 1.0f;
            m_nTimeToBurn = CTimer::GetTimeInMilliseconds() + FIRE_LEVEL_BURN_TIME;
            CreateFxSysForStrength(&m_vLocation, NULL);
        }
    }
}

void CFireManager::Update()
{
    ZoneScopedN("CFireManager::Update");
    for (int32 i = 0; i < MAX_NUM_FIRES; i++)
    {
        if (m_Fires[i].m_bActive)
            m_Fires[i].ProcessFire();
    }

    bool bFireUsed[MAX_NUM_FIRES];
    int32 FiresLeft = 0;

    for (int32 C = 0; C < MAX_NUM_FIRES; C++)
    {
        bFireUsed[C] = false;
        if (m_Fires[C].m_bActive)
            FiresLeft++;
    }

    while (FiresLeft > 0)
    {
        int32 BiggestFire = -1;
        float BiggestStrength = -1.0f;

        for (int32 C = 0; C < MAX_NUM_FIRES; C++)
        {
            if (!bFireUsed[C] && m_Fires[C].m_bActive && m_Fires[C].m_Strength > BiggestStrength)
            {
                BiggestStrength = m_Fires[C].m_Strength;
                BiggestFire = C;
            }
        }

        float TotalStrength = 0.0f;

        for (int32 C = 0; C < MAX_NUM_FIRES; C++)
        {
            if (!bFireUsed[C] && m_Fires[C].m_bActive && (m_Fires[C].m_vLocation - m_Fires[BiggestFire].m_vLocation).Magnitude2D() < FIRE_GROUP_RADIUS)
            {
                TotalStrength += m_Fires[C].m_Strength;
                bFireUsed[C] = true;
                FiresLeft--;
            }
        }

        if (TotalStrength > FIRE_GROUP_GLOW_STRENGTH)
        {
            static const uint8 R2 = 64;
            static const uint8 G2 = 50;
            static const uint8 B2 = 32;
            float Size = MIN(7.0f, TotalStrength - 6.0f + 3.0f);
            // smooth, as the fire's light
            float Random = 0.6f + 0.4f * RtShadowsFlicker(BiggestFire);
            CVector TempCoors = m_Fires[BiggestFire].m_vLocation;
            TempCoors.z += 5.0f;
            // ray traced lights: each fire's light lights the ground
            if (!AreRtLightsEnabled())
                CShadows::StoreStaticShadow((uintptr_t)&m_Fires[BiggestFire], SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &TempCoors, Size * 1.2f, 0.0f, 0.0f, Size * -1.2f, 0,
                                            R2 * Random, G2 * Random, B2 * Random, 10.0f, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);

            if (TotalStrength > FIRE_GROUP_CORONA_STRENGTH)
            {
                Random *= 0.8f;
                CVector CoronaCoors = m_Fires[BiggestFire].m_vLocation;
                CoronaCoors.z += 2.6f;
                CVector ToCam = TheCamera.GetPosition() - CoronaCoors;
                ToCam.Normalise();
                CoronaCoors += ToCam * 3.5f;

                CCoronas::RegisterCorona((uintptr_t)&m_Fires[BiggestFire], NULL, R2 * Random, G2 * Random, B2 * Random, 255, CoronaCoors, Size * 0.5f, 70.0f,
                                         CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_HEADLIGHTS, 0, 0, 0, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false,
                                         CORONA_DEFAULT_FADE_SPEED, false, false);
                CoronaCoors.z += 2.0f;
                CCoronas::RegisterCorona((uintptr_t)&m_Fires[BiggestFire] + 1, NULL, R2 * Random, G2 * Random, B2 * Random, 255, CoronaCoors, Size * 0.5f, 70.0f,
                                         CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE, 0, 0, 0, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false,
                                         CORONA_DEFAULT_FADE_SPEED, false, false);
                CoronaCoors.z -= 2.0f;

                CVector Right = TheCamera.GetMatrix().GetRight();
                Right.z = 0.0f;
                Right.Normalise();
                CoronaCoors += Right * 2.0f;
                CCoronas::RegisterCorona((uintptr_t)&m_Fires[BiggestFire] + 2, NULL, R2 * Random, G2 * Random, B2 * Random, 255, CoronaCoors, Size * 0.5f, 70.0f,
                                         CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE, 0, 0, 0, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false,
                                         CORONA_DEFAULT_FADE_SPEED, false, false);
                CoronaCoors -= Right * 4.0f;
                CCoronas::RegisterCorona((uintptr_t)&m_Fires[BiggestFire] + 3, NULL, R2 * Random, G2 * Random, B2 * Random, 255, CoronaCoors, Size * 0.5f, 70.0f,
                                         CCoronas::CORONATYPE_HEADLIGHT, CCoronas::FLARETYPE_NONE, 0, 0, 0, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false,
                                         CORONA_DEFAULT_FADE_SPEED, false, false);
            }
        }
    }
}

int32 CFireManager::GetNumFiresInArea(float MinX, float MinY, float MinZ, float MaxX, float MaxY, float MaxZ)
{
    int32 numFiresInRange = 0;

    for (int32 i = 0; i < MAX_NUM_FIRES; i++)
    {
        if (m_Fires[i].m_bActive && !m_Fires[i].m_bCreatedByScript)
        {
            const CVector& pos = m_Fires[i].m_vLocation;
            if (pos.x >= MinX && pos.x <= MaxX && pos.y >= MinY && pos.y <= MaxY && pos.z >= MinZ && pos.z <= MaxZ)
                numFiresInRange++;
        }
    }

    return numFiresInRange;
}
