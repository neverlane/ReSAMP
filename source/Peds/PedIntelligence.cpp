#include "PedIntelligence.h"

#include "../Animation/AnimBlendHierarchy.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Collision/ColSphere.h"
#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Templates/PtrList.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Renderer/RwStuff/Handy.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include "../World/2dEffect.h"
#include "../World/Camera/Camera.h"
#include "../World/Fire.h"
#include "../World/Objects/Object.h"
#include "../World/Pools.h"
#include "../World/Scene/Effects/FxSystem.h"
#include "../World/Weather/Weather.h"
#include "../World/World.h"
#include "Clothes/Clothes.h"
#include "Events/EventHandler.h"
#include "Events/EventTypes.h"
#include "Events/Events.h"
#include "IK/IKChain.h"
#include "Ped.h"
#include "PedGeometryAnalyser.h"
#include "PedTaskRecord.h"
#include "Player.h"
#include "PlayerPed.h"
#include "Tasks/TaskAttack.h"
#include "Tasks/TaskBasic.h"
#include "Tasks/TaskCar.h"
#include "Tasks/TaskGoTo.h"
#include "Tasks/TaskPlayer.h"
#include "Tasks/TaskSecondary.h"
#include "Tasks/TaskTimer.h"
#include "Tasks/TaskTypes.h"

#include <float.h>
#include <stdio.h>

uint32 CEventScanner::m_sDeadPedWalkingTimer = 0;

const int CEntityScanner::ms_iScanPeriod = 16;

static const float STEALTH_KILL_RANGE = 2.5f;

CPedStuckChecker::CPedStuckChecker()
{
    m_nStuckCounter = 0;
    m_nStuck = PED_NOT_STUCK;
}

bool CPedStuckChecker::TestPedStuck(CPed* pPed, CEventGroup* pEventGroup)
{
    CEntity* pEntity;

    if (!pPed->GetUsesCollision() || pPed->m_pAttachToEntity || pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DEAD)
    {
        m_nStuckCounter = 0;
        m_nStuck = PED_NOT_STUCK;
        return false;
    }

    if (pPed->GetIsStanding() || pPed->GetWasStanding() || !((pPed->GetDamageEntity() && pPed->GetDamageImpulseMagnitude() > 0.0f) || (pPed->IsPlayer() && pPed->GetIsStuck())) ||
        pPed->GetPedIntelligence()->GetTaskSwim() || pPed->GetPedIntelligence()->GetTaskJetPack() || pPed->GetPedIntelligence()->GetTaskClimb())
    {
        m_nStuckCounter = 0;
        m_nStuck = PED_NOT_STUCK;
    }
    else
    {
        CColPoint cCol1, cCol2;
        float fZ2 = 0.0f, fZ1 = 0.0f;
        CVector vecMoveDelta(0.0f, 0.0f, 0.0f);
        CVector vecCheckDelta;
        pEntity = NULL;

        if (m_nStuckCounter > 10000 || m_nStuckCounter == 0)
        {
            m_nStuckCounter = 1;
            m_nStuck = PED_NOT_STUCK;
            m_vecPreviousPos = pPed->GetPosition();
        }
        else
        {
            vecMoveDelta = pPed->GetPosition() - m_vecPreviousPos;
            m_nStuckCounter++;
        }

        // the distances are per 30 fps frame: per ours, a ped that has only started to fall was stuck
        const float fStuckFrames30 = m_nStuckCounter * CTimer::GetTimeStepRatio30();
        if ((m_nStuckCounter > 50.0f / (MAX(0.01f, CTimer::GetTimeStep()) * 4.0f) && vecMoveDelta.MagnitudeSqr() < fStuckFrames30 * 0.01f) ||
            (pPed->m_nNoOfCollisionRecords > 1 && m_nStuckCounter > 50.0f / (MAX(0.01f, CTimer::GetTimeStep()) * 2.0f) && CMaths::Abs(vecMoveDelta.z) < fStuckFrames30 * 0.004f))
        {
            if (!((3 + pPed->RandomSeed + pPed->GetTickFrame()) & 7))
            {
                vecCheckDelta = pPed->GetPosition();
                vecCheckDelta.z += 1.0f;
                fZ2 = pPed->GetPosition().z - 1.0f;
                if (CWorld::ProcessVerticalLine(vecCheckDelta, fZ2, cCol1, pEntity, true, true, false, true, false, false, NULL))
                {
                    if ((pPed->m_nPedFlags.bHeadStuckInCollision && !(cCol1.GetPosition().z + 1.0f < pPed->GetPosition().z)) ||
                        (pPed->GetDamageImpulseMagnitude() > 0.0f && pPed->GetDamageEntity() && pPed->GetDamageEntity()->GetIsTypePed() && pPed->m_vecDamageNormal.z > 0.3f))
                    {
                    }
                    else
                    {
                        vecCheckDelta.z = cCol1.GetPosition().z + 1.0f;
                        pPed->SetPosition(vecCheckDelta);

                        if (pPed->m_nPedFlags.bHeadStuckInCollision)
                            pPed->m_nPedFlags.bHeadStuckInCollision = false;
                    }

                    pPed->SetIsStanding(true);
                    m_nStuckCounter = 0;
                    m_nStuck = PED_NOT_STUCK;
                }
            }
            else
            {
                // stores the player data in pEntity, and nothing reads it
                pEntity = (CEntity*)pPed->GetPlayerData();
                m_nStuck = PED_STUCK_STAND_FOR_JUMP;
            }
        }
        else if (pPed->m_nNoOfCollisionRecords == 1 && pPed->m_aCollisionRecordPtrs[0] && pPed->m_aCollisionRecordPtrs[0]->GetIsTypeBuilding() &&
                 m_nStuckCounter > 50.0f / (MAX(0.01f, CTimer::GetTimeStep()) * 2.0f) && CMaths::Abs(vecMoveDelta.z) < fStuckFrames30 * 0.004f)
        {
            vecCheckDelta.x = -vecMoveDelta.y;
            vecCheckDelta.y = vecMoveDelta.x;
            vecCheckDelta.z = 1.0f;
            vecCheckDelta.Normalise();

            if (CWorld::ProcessVerticalLine(pPed->GetPosition() + vecCheckDelta, -20.0f, cCol1, pEntity, true, false, false, false, false, false, NULL) &&
                CWorld::GetIsLineOfSightClear(pPed->GetPosition(), pPed->GetPosition() + vecCheckDelta, true, true, false, true, false, false, false))
                fZ1 = cCol1.GetPosition().z;
            else
                fZ1 = 5001.0f;

            if (CWorld::ProcessVerticalLine(pPed->GetPosition() - vecCheckDelta, -20.0f, cCol2, pEntity, true, false, false, false, false, false, NULL) &&
                CWorld::GetIsLineOfSightClear(pPed->GetPosition(), pPed->GetPosition() - vecCheckDelta, true, true, false, true, false, false, false))
                fZ2 = cCol2.GetPosition().z;
            else
                fZ2 = 5002.0f;

            int16 nPlaceOnGround = 0;
            if (fZ1 > 5000.0f && fZ2 > 5000.0f)
                nPlaceOnGround = -1;
            else if (fZ1 > pPed->GetPosition().z - 1.0f && fZ1 < 5000.0f && (fZ2 < 5001.0f || fZ1 < fZ2))
                nPlaceOnGround = 1;
            else if (fZ2 > pPed->GetPosition().z - 1.0f && fZ2 < 5001.0f)
                nPlaceOnGround = 2;

            if (nPlaceOnGround > 0 && !pPed->m_nPedFlags.bHeadStuckInCollision &&
                !(pPed->GetDamageImpulseMagnitude() > 0.0f && pPed->GetDamageEntity() && pPed->GetDamageEntity()->GetIsTypePed() && pPed->m_vecDamageNormal.z > 0.3f))
            {
                if (nPlaceOnGround == 2)
                    pPed->SetPosition(cCol2.GetPosition());
                else
                    pPed->SetPosition(cCol1.GetPosition());

                pPed->GetPosition().z += 1.0f;
            }

            if (fZ1 < fZ2)
                vecCheckDelta = -1.0f * vecCheckDelta;

            vecCheckDelta.z = 1.0f;
            pPed->ApplyMoveForce(4.0f * vecCheckDelta);

            if (nPlaceOnGround > -1)
            {
                pPed->SetPosition(pPed->GetPosition() + 0.25f * vecCheckDelta);
                pPed->m_fCurrentHeading = CMaths::GetRadianAngleBetweenPoints(vecCheckDelta.x, vecCheckDelta.y, 0.0f, 0.0f);
                pPed->m_fDesiredHeading = pPed->m_fCurrentHeading = CMaths::LimitRadianAngle(pPed->m_fCurrentHeading);
                pPed->SetOrientation(0.0f, 0.0f, pPed->m_fCurrentHeading);
            }

            m_nStuck = PED_STUCK_JUMP_FALLOFF_SIDE;
        }
    }

    if (m_nStuck != PED_NOT_STUCK)
    {
        bool bUnderWater = false;
        if (pEventGroup->GetEventOfType(CEventTypes::EVENT_IN_WATER) && ((CEventInWater*)pEventGroup->GetEventOfType(CEventTypes::EVENT_IN_WATER))->GetBuoyancyFraction() > 1.0f)
            bUnderWater = true;

        if (bUnderWater)
        {
            pPed->SetIsStanding(false);
            return false;
        }

        {
            CEventStuckInAir event(pPed);
            pEventGroup->Add(event, false);
        }

        return true;
    }

    return false;
}

CEntityScanner::CEntityScanner()
{
    int i;
    for (i = 0; i < MAX_NUM_ENTITIES; i++)
    {
        m_entities[i] = NULL;
    }
    m_pClosestEntity = NULL;
    m_timer.SetPeriod(ms_iScanPeriod);
}

CEntityScanner::~CEntityScanner()
{
    Clear();
}

void CEntityScanner::Clear()
{
    int i;
    for (i = 0; i < MAX_NUM_ENTITIES; i++)
    {
        if (m_entities[i])
        {
            m_entities[i]->CleanUpOldReference(&m_entities[i]);
            m_entities[i] = NULL;
        }
    }

    if (m_pClosestEntity)
    {
        m_pClosestEntity->CleanUpOldReference(&m_pClosestEntity);
        m_pClosestEntity = NULL;
    }
}

void CEntityScanner::ScanForEntitiesInRange(const int iScanType, const CPed& ped)
{
    if (!m_timer.Tick())
        return;

    Clear();

    bool bIsPlayer = ped.IsPlayer();

    const float fRadius = ped.GetPedIntelligence()->GetSenseRange();
    const CVector& vCentre = ped.GetPosition();

    int iNoOfEntities = 0;
    float fDistanceSqr[MAX_NUM_ENTITIES];
    for (int i = 0; i < MAX_NUM_ENTITIES; i++)
    {
        fDistanceSqr[i] = FLT_MAX;
    }

    const int iLeft = MAX((int32)CMaths::Floor((vCentre.x - fRadius) / 50.0f + 60.0f), 0);
    const int iBottom = MAX((int32)CMaths::Floor((vCentre.y - fRadius) / 50.0f + 60.0f), 0);
    const int iRight = MIN((int32)CMaths::Floor((vCentre.x + fRadius) / 50.0f + 60.0f), NUM_SECTORS_X - 1);
    const int iTop = MIN((int32)CMaths::Floor((vCentre.y + fRadius) / 50.0f + 60.0f), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();
    ((CPed&)ped).SetScanCode(CWorld::GetCurrentScanCode());

    int y;
    for (y = iBottom; y <= iTop; y++)
    {
        int x;
        for (x = iLeft; x <= iRight; x++)
        {
            CRepeatSector& sector = CWorld::GetRepeatSector(x, y);

            CPtrList* pEntityPtrList = NULL;
            switch (iScanType)
            {
                case VEHICLE_SCAN:
                    pEntityPtrList = &sector.GetOverlapVehiclePtrList();
                    break;
                case PED_SCAN:
                    pEntityPtrList = &sector.GetOverlapPedPtrList();
                    break;
                case OBJECT_SCAN:
                    pEntityPtrList = &sector.GetOverlapObjectPtrList();
                    break;
            }

            CPtrNode* pNode = pEntityPtrList->GetHeadPtr();
            while (pNode)
            {
                CEntity* pEntity = (CEntity*)pNode->GetPtr();
                pNode = pNode->GetNextPtr();

                if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());

                    if (iScanType == PED_SCAN && !bIsPlayer)
                    {
                        if (((CPed*)pEntity)->GetPedState() == PED_DEAD)
                            continue;
                    }

                    float fDistSqr = (pEntity->GetPosition() - vCentre).MagnitudeSqr();
                    if (fDistSqr < fRadius * fRadius)
                    {
                        for (int nTestDist = 0; nTestDist < MAX_NUM_ENTITIES; nTestDist++)
                        {
                            if (m_entities[nTestDist] == NULL)
                            {
                                m_entities[nTestDist] = pEntity;
                                fDistanceSqr[nTestDist] = fDistSqr;
                                iNoOfEntities++;
                                break;
                            }
                            else if (fDistSqr < fDistanceSqr[nTestDist])
                            {
                                for (int nShuffle = CMaths::Min(iNoOfEntities, MAX_NUM_ENTITIES - 1); nShuffle > nTestDist; nShuffle--)
                                {
                                    m_entities[nShuffle] = m_entities[nShuffle - 1];
                                    fDistanceSqr[nShuffle] = fDistanceSqr[nShuffle - 1];
                                }

                                m_entities[nTestDist] = pEntity;
                                fDistanceSqr[nTestDist] = fDistSqr;

                                if (iNoOfEntities < MAX_NUM_ENTITIES)
                                    iNoOfEntities++;
                                break;
                            }
                        }
                    }
                }
            }
        }
    }

    for (int nReference = 0; nReference < iNoOfEntities; nReference++)
    {
        if (m_entities[nReference])
            REGISTER_REFERENCE(m_entities[nReference], &m_entities[nReference]);
    }

    if (m_entities[0])
    {
        m_pClosestEntity = m_entities[0];
        REGISTER_REFERENCE(m_pClosestEntity, &m_pClosestEntity);
    }
}

void CVehicleScanner::ScanForVehiclesInRange(const CPed& ped)
{
    if (ped.IsAlive())
    {
        if (ped.m_pMyVehicle && ped.m_nPedFlags.bInVehicle)
        {
            CEntityScanner::ScanForEntitiesInRange(VEHICLE_SCAN, ped);

            if (m_pClosestEntity)
                CLEAN_UP_REFERENCE(m_pClosestEntity, &m_pClosestEntity);
            m_pClosestEntity = ped.m_pMyVehicle;
            if (m_pClosestEntity)
                REGISTER_REFERENCE(m_pClosestEntity, &m_pClosestEntity);
        }
        else
        {
            CEntityScanner::ScanForEntitiesInRange(VEHICLE_SCAN, ped);
        }
    }
}

CVehicle* CVehicleScanner::GetClosestVehicleInRange() const
{
    CEntity* p = GetClosestEntity();
    return (CVehicle*)p;
}

void CPedScanner::ScanForPedsInRange(const CPed& ped)
{
    if (ped.IsAlive())
    {
        CEntityScanner::ScanForEntitiesInRange(PED_SCAN, ped);
    }
}

CPed* CPedScanner::GetClosestPedInRange() const
{
    CEntity* p = GetClosestEntity();
    return (CPed*)p;
}

CPedIntelligence::CPedIntelligence(CPed* pPed) :
    m_pPed(pPed), m_eventGroup(pPed), m_taskManager(pPed), m_eventHandler(pPed), m_fHearingRange(ms_fSenseRange), m_fSeeingRange(ms_fSenseRange), m_iNextEventResponseSequence(-1),
    m_iStaticCounter(0), m_iNumFramesWithoutCollision(0)
{}

CPedIntelligence::~CPedIntelligence() {}

CEventScanner::~CEventScanner() {}

void CCollisionEventScanner::ScanForCollisionEvents(CPed& ped, CEventGroup* pEventGroup)
{
    if (ped.GetDamageEntity() && ped.GetDamageImpulseMagnitude() != 0.0f)
    {
        switch (ped.GetDamageEntity()->GetType())
        {
            case ENTITY_TYPE_VEHICLE:
                if (!m_bAlreadyHitByCar)
                {
                    CVehicle* pVehicle = (CVehicle*)ped.GetDamageEntity();
                    float fVehicleSpeedSqr = pVehicle->m_vecMoveSpeed.MagnitudeSqr();
                    float fMinVel;
                    if (pVehicle->m_pTowingVehicle)
                        fMinVel = ms_fTrailerMinVelToDamagePedSqr;
                    else
                        fMinVel = ms_fMinVelToDamagePedSqr;

                    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN && pVehicle->m_nPhysicalFlags.bInfiniteMass && ped.GetIsStuck() && ped.GetIsStanding() &&
                        !ped.m_pGroundPhysical && fVehicleSpeedSqr > 0.0001f)
                    {
                        ped.KillPedWithCar(pVehicle, 15.0f, false);
                    }

                    if (fVehicleSpeedSqr > fMinVel)
                    {
                        float fImpMag = ped.GetDamageImpulseMagnitude();
                        if (ped.GetIsStanding())
                        {
                            float fPedVelAlongCol = DotProduct(ped.m_vecCurrentVelocity, CVector2D(ped.m_vecDamageNormal));
                            if (fPedVelAlongCol < 0.0f)
                                fImpMag = MAX(0.0f, fImpMag + fPedVelAlongCol * ped.m_fMass);
                        }

                        if (ped.IsPlayer())
                        {
                            if (fImpMag > 20.0f)
                                fImpMag = 20.0f;

                            float fVehicleHeading = pVehicle->GetHeading();
                            CVector bBoxVMin = pVehicle->GetColModel().GetBoundBoxMin();
                            CVector bBoxVMax = pVehicle->GetColModel().GetBoundBoxMax();
                            CVector bBoxCentre = (bBoxVMin + bBoxVMax) / 2.0f;
                            bBoxCentre = pVehicle->GetMatrix() * bBoxCentre;
                            bBoxCentre = bBoxCentre - ped.GetPosition();

                            float theta = CMaths::ATan2(-bBoxCentre.x, bBoxCentre.y);
                            float theta2 = CMaths::LimitRadianAngle(fVehicleHeading - theta);
                            float cornerAngle = CMaths::ATan2(bBoxVMax.x - bBoxVMin.x, bBoxVMax.y - bBoxVMin.y);

                            CVector vecHitOffset = ped.GetPosition() - pVehicle->GetPosition();
                            vecHitOffset.Normalise();
                            float fHitSpeed;
                            // always 0; the arm below tests it
                            uint16 nForceStep = 0;
                            if (CMaths::Abs(theta2) < cornerAngle || CMaths::Abs(theta2) > PI - cornerAngle)
                                fHitSpeed = DotProduct(vecHitOffset, pVehicle->m_vecMoveSpeed);
                            else if (theta2 > 0.0f)
                                fHitSpeed = DotProduct(-1.0f * pVehicle->GetMatrix().GetRight(), pVehicle->m_vecMoveSpeed);
                            else
                            {
                                fHitSpeed = DotProduct(pVehicle->GetMatrix().GetRight(), pVehicle->m_vecMoveSpeed);
                                // what the body did is unknown, only the tests survive
                                if (fVehicleSpeedSqr > 0.1f * 0.1f && fHitSpeed < 0.1f)
                                {
                                    if (DotProduct(pVehicle->GetMatrix().GetRight(), ped.GetMatrix().GetForward()) < 0.0f)
                                    {
                                        // stand-in for code the exe shows was there but can't be recovered; pDbgVec and s are guesses
                                        const CVector* pDbgVec = &pVehicle->m_vecMoveSpeed;
                                        float s;
                                        if (pDbgVec->x > 0.0f)
                                            s = pDbgVec->y;
                                        else
                                            s = pDbgVec->z;
                                        if (nForceStep)
                                            fHitSpeed = s;
                                    }
                                }
                            }

                            if (fHitSpeed > 0.1f)
                                ped.KillPedWithCar(pVehicle, fImpMag, false);
                        }
                        else if (!ped.m_pAttachToEntity || ped.m_pAttachToEntity->GetType() != ENTITY_TYPE_VEHICLE)
                        {
                            ped.KillPedWithCar(pVehicle, ped.GetDamageImpulseMagnitude(), false);
                        }
                        else
                        {
                            const int iPedHitDir = CPedGeometryAnalyser::ComputePedHitSide(ped, *pVehicle);
                            CPedDamageResponseCalculator damageResponseCalculator(pVehicle, ped.GetDamageImpulseMagnitude(), WEAPONTYPE_RAMMEDBYCAR, PED_SPHERE_CHEST, false);
                            CEventDamage event(pVehicle, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_RAMMEDBYCAR, PED_SPHERE_CHEST, iPedHitDir, false, ped.m_nPedFlags.bInVehicle);
                            if (event.AffectsPed(&ped))
                                damageResponseCalculator.ComputeDamageResponse(&ped, event.GetDamageResponseData(), true);
                        }
                    }
                    else if (!ped.m_pAttachToEntity || ped.m_pAttachToEntity->GetType() != ENTITY_TYPE_VEHICLE)
                    {
                        if (!ped.IsPlayer())
                        {
                            CEventVehicleCollision event(ped.m_nDamagedPieceType, ped.m_fDamageImpulseMagnitude, (CVehicle*)ped.m_pDamageEntity, ped.m_vecDamageNormal,
                                                         ped.m_vecDamagePos, ped.GetPedIntelligence()->GetMoveStateFromGoToTask());
                            pEventGroup->Add(event, false);
                        }
                    }
                    else
                    {
                        const int iPedHitDir = CPedGeometryAnalyser::ComputePedHitSide(ped, *pVehicle);
                        CPedDamageResponseCalculator damageResponseCalculator(pVehicle, ped.GetDamageImpulseMagnitude(), WEAPONTYPE_RAMMEDBYCAR, PED_SPHERE_CHEST, false);
                        CEventDamage event(pVehicle, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_RAMMEDBYCAR, PED_SPHERE_CHEST, iPedHitDir, false, ped.m_nPedFlags.bInVehicle);
                        if (event.AffectsPed(&ped))
                            damageResponseCalculator.ComputeDamageResponse(&ped, event.GetDamageResponseData(), true);
                    }
                }
                break;
            case ENTITY_TYPE_PED:
                // sa-mp: no ped against ped collision events, they only fed the single player ai's reactions to
                // bumping into someone, and a crowd made one for each ped it pushed each frame
                break;
            case ENTITY_TYPE_OBJECT:
            {
                CObject* pDamageObj = (CObject*)ped.GetDamageEntity();
                float fTempDamageImpuse = ped.m_fDamageImpulseMagnitude;
                if (ped.GetIsStanding() && !pDamageObj->GetIsStatic())
                {
                    float fPedVelAlongCol = DotProduct(ped.m_vecCurrentVelocity, CVector2D(ped.m_vecDamageNormal));
                    if (fPedVelAlongCol < 0.0f)
                        fTempDamageImpuse = CMaths::Max(0.0f, fTempDamageImpuse + fPedVelAlongCol * ped.m_fMass);
                }

                static const float PED_OBJECT_COLLISION_DAMAGE_THRESHOLD = 1.0f;
                static const float PLAYER_OBJECT_COLLISION_DAMAGE_THRESHOLD = 2.0f;
                float fCollisionDamageThreshold = PED_OBJECT_COLLISION_DAMAGE_THRESHOLD;
                if (ped.GetPlayerData())
                    fCollisionDamageThreshold = PLAYER_OBJECT_COLLISION_DAMAGE_THRESHOLD;

                if (fTempDamageImpuse > fCollisionDamageThreshold && !pDamageObj->GetIsStatic() && ped.GetIsStanding() && pDamageObj != ped.m_pEntityStandingOn &&
                    !(pDamageObj->m_pAttachToEntity && pDamageObj == pDamageObj->m_pAttachToEntity))
                {
                    static const float OBJECT_COLLISION_DAMAGE_MULTIPLIER = 10.0f;
                    fTempDamageImpuse = fTempDamageImpuse / fCollisionDamageThreshold * OBJECT_COLLISION_DAMAGE_MULTIPLIER;

                    int32 dir = ped.GetLocalDirection(-CVector2D::ConvertTo2D(ped.m_vecDamageNormal));
                    CWeapon::GenerateDamageEvent(&ped, ped.m_pDamageEntity, WEAPONTYPE_FALL, (int32)fTempDamageImpuse, PED_SPHERE_CHEST, dir);
                    ped.m_pNOCollisionVehicle = ped.m_pDamageEntity;
                }
                // sa-mp: no object or building collision events, they only steered go-to tasks round the obstacle
                break;
            }
        }
    }

    m_bAlreadyHitByCar = false;
}

CEventScanner::CEventScanner()
{
    m_startTime = CTimer::GetTimeInMilliseconds() + CGeneral::GetRandomNumberInRange(0, 3000);
}

void CEventScanner::ScanForEvents(CPed& ped)
{
    if (CTimer::GetTimeInMilliseconds() > (uint32)m_startTime)
    {
        CPedIntelligence& pedIntelligence = *ped.GetPedIntelligence();

        // sa-mp: none of the single player ai's scans (potential collisions, acquaintances, attractors, fires, the
        // mental state, sexy peds, kill targets' area codes), only the events a player's own tasks answer
        if (!ped.GetIsStanding() && (ped.m_nPedFlags.bIsInTheAir || CPedGeometryAnalyser::IsInAir(ped)))
        {
            CEventInAir event;
            pedIntelligence.AddEvent(event, false);
        }
        else if (ped.m_nPedFlags.bIsInTheAir && (!pedIntelligence.GetCurrentEvent() || pedIntelligence.GetCurrentEvent()->GetEventType() != CEventTypes::EVENT_IN_AIR))
        {
            ped.m_nPedFlags.bIsInTheAir = false;
        }

        if (ped.m_pFire)
        {
            CEventOnFire event;
            CTask* pCurrentTask;
            if (!ped.IsPlayer() && (pCurrentTask = pedIntelligence.GetTaskActiveSimplest()) != NULL && !pCurrentTask->MakeAbortable(&ped, CTask::ABORT_PRIORITY_URGENT, &event))
            {
                CWeapon::GenerateDamageEvent(&ped, ped.m_pFire->m_pEntityStartedFire, WEAPONTYPE_FLAMETHROWER, 5, PED_SPHERE_CHEST, 0);
            }
            else
            {
                pedIntelligence.AddEvent(event, false);
            }
        }

        if (ped.m_pEntityStandingOn)
        {
            const int iModelIndex = ped.m_pEntityStandingOn->GetModelIndex();
            if (MODEL_ESC_STEP == iModelIndex || MODEL_ESC_STEP8 == iModelIndex)
            {
                CEventEscalator event;
                ped.GetPedIntelligence()->AddEvent(event, false);
            }
        }

        if (ped.m_nHealth <= 0.0f && ped.IsAlive())
        {
            if (CTimer::GetTimeInMilliseconds() > m_sDeadPedWalkingTimer)
            {
                CEventDamage testEventDam(NULL, 0, WEAPONTYPE_UNIDENTIFIED, PED_SPHERE_CHEST, 0, false, false);
                if (!ped.GetPedIntelligence()->HasEventOfType(&testEventDam))
                {
                    CWeapon::GenerateDamageEvent(&ped, NULL, WEAPONTYPE_FALL, 10, PED_SPHERE_CHEST, 0);
                    m_sDeadPedWalkingTimer = CTimer::GetTimeInMilliseconds() + 2000;
                }
            }
        }
    }
}

void CPedIntelligence::SetHearingRange(const float fRange)
{
    m_fHearingRange = fRange;
}

void CPedIntelligence::SetSeeingRange(const float fRange)
{
    m_fSeeingRange = fRange;
}

void CPedIntelligence::AddTaskPhysResponse(CTask* pTask, const bool bForce)
{
    m_taskManager.SetTask(pTask, TASK_PRIORITY_PHYSICAL_RESPONSE, bForce);
}

void CPedIntelligence::AddTaskEventResponseTemp(CTask* pTask, const bool bForce)
{
    m_taskManager.SetTask(pTask, TASK_PRIORITY_EVENT_RESPONSE_TEMP, bForce);
}

void CPedIntelligence::AddTaskEventResponseNonTemp(CTask* pTask, const bool bForce)
{
    m_taskManager.SetTask(pTask, TASK_PRIORITY_EVENT_RESPONSE_NONTEMP, bForce);
}

void CPedIntelligence::AddTaskPrimaryMaybeInGroup(CTask* pTask, const bool bAcceptWhenDead)
{
    CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, bAcceptWhenDead);
    AddEvent(event, false);
}

CTask* CPedIntelligence::FindTaskByType(const int iType) const
{
    CTask* p;
    p = FindTaskDefaultByType(iType);
    if (p)
        return p;
    p = FindTaskPrimaryByType(iType);
    if (p)
        return p;
    p = FindTaskEventResponseByType(iType);
    if (p)
        return p;
    return NULL;
}

CTaskSimpleFight* CPedIntelligence::GetTaskFighting() const
{
    if (m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK) && m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK)->GetTaskType() == CTaskTypes::TASK_SIMPLE_FIGHT)
        return (CTaskSimpleFight*)m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK);
    return NULL;
}

CTaskSimpleUseGun* CPedIntelligence::GetTaskUseGun() const
{
    if (m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK) && m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK)->GetTaskType() == CTaskTypes::TASK_SIMPLE_USE_GUN)
        return (CTaskSimpleUseGun*)m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK);
    return NULL;
}

CTaskSimpleThrowProjectile* CPedIntelligence::GetTaskThrow() const
{
    if (m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK) && m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK)->GetTaskType() == CTaskTypes::TASK_SIMPLE_THROW)
        return (CTaskSimpleThrowProjectile*)m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK);
    return NULL;
}

CTaskSimpleHoldEntity* CPedIntelligence::GetTaskHold(const bool bOnlyReturnSecondaryTask) const
{
    if (m_taskManager.GetTaskSecondary(TASK_SECONDARY_PARTIAL_ANIM) &&
        m_taskManager.GetTaskSecondary(TASK_SECONDARY_PARTIAL_ANIM)->GetTaskType() == CTaskTypes::TASK_SIMPLE_HOLD_ENTITY)
        return (CTaskSimpleHoldEntity*)m_taskManager.GetTaskSecondary(TASK_SECONDARY_PARTIAL_ANIM);
    if (!bOnlyReturnSecondaryTask)
    {
        CTask* pTask = m_taskManager.GetSimplestActiveTask();
        if (pTask && (pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_PICKUP_ENTITY || pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_PUTDOWN_ENTITY))
            return (CTaskSimpleHoldEntity*)pTask;
    }
    return NULL;
}

CTaskSimpleSwim* CPedIntelligence::GetTaskSwim() const
{
    if (CTask* pTask = m_taskManager.GetSimplestActiveTask())
    {
        if (pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_SWIM)
            return (CTaskSimpleSwim*)pTask;
    }
    return NULL;
}

CTaskSimpleDuck* CPedIntelligence::GetTaskDuck(bool bSecondaryVersionOnly) const
{
    if (m_taskManager.GetTaskSecondary(TASK_SECONDARY_DUCK) && m_taskManager.GetTaskSecondary(TASK_SECONDARY_DUCK)->GetTaskType() == CTaskTypes::TASK_SIMPLE_DUCK)
        return (CTaskSimpleDuck*)m_taskManager.GetTaskSecondary(TASK_SECONDARY_DUCK);
    if (!bSecondaryVersionOnly)
    {
        CTask* pTask = m_taskManager.GetSimplestActiveTask();
        if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_DUCK)
            return (CTaskSimpleDuck*)pTask;
    }
    return NULL;
}

CTaskSimpleJetPack* CPedIntelligence::GetTaskJetPack() const
{
    if (m_pPed->IsPlayer())
    {
        CTask* pTask = m_taskManager.GetSimplestActiveTask();
        if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_JETPACK)
            return (CTaskSimpleJetPack*)pTask;
    }
    return NULL;
}

CTaskSimpleInAir* CPedIntelligence::GetTaskInAir() const
{
    CTask* pTask = m_taskManager.GetSimplestActiveTask();
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_IN_AIR)
        return (CTaskSimpleInAir*)pTask;
    return NULL;
}

CTaskSimpleClimb* CPedIntelligence::GetTaskClimb() const
{
    CTask* pTask = m_taskManager.GetSimplestActiveTask();
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_CLIMB)
        return (CTaskSimpleClimb*)pTask;
    return NULL;
}

bool CPedIntelligence::GetUsingParachute() const
{
    if (m_pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_PARACHUTE && !m_pPed->GetIsStanding() && !m_pPed->m_nPhysicalFlags.bIsInWater)
    {
        CAnimBlendAssociation* pAnim = RpAnimBlendClumpGetFirstAssociation((rw::Clump*)m_pPed->m_pRwObject, ABA_FLAG_ISPARTIAL);
        for (; pAnim; pAnim = RpAnimBlendGetNextAssociation(pAnim))
        {
            if (!StrICmp(CAnimManager::GetAnimationBlock(pAnim->GetAnimHierarchy()->GetAnimBlock())->m_name, "parachute"))
                return true;
        }
    }
    return false;
}

void CPedIntelligence::SetTaskDuckSecondary(uint16 nTime)
{
    if (GetTaskDuck(true) && GetTaskDuck(true)->GetControlType() == DUCK_SCRIPT_CONTROLLED)
        return;

    AddTaskSecondaryDuck(new CTaskSimpleDuck(DUCK_TASK_CONTROLLED, nTime, -1));
    if (GetTaskUseGun())
        GetTaskUseGun()->ClearAnim(m_pPed);
    ((CTaskSimple*)GetTaskSecondaryDuck())->ProcessPed(m_pPed);
}

void CPedIntelligence::ClearTaskDuckSecondary()
{
    if (GetTaskSecondaryDuck())
    {
        GetTaskSecondaryDuck()->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_LEISURE, NULL);

        if (m_pPed->GetPlayerData())
            m_pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        else
            m_pPed->SetMoveState(PEDMOVE_STILL);

        if (GetTaskUseGun())
            GetTaskUseGun()->ClearAnim(m_pPed);
    }
}

void CPedIntelligence::ClearTasks(const bool bClearMainTask, const bool bClearSecondaryTask)
{
    if (bClearMainTask)
    {
        if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle)
        {
            if (!m_eventGroup.HasScriptCommandOfTaskType(CTaskTypes::TASK_SIMPLE_CAR_DRIVE))
            {
                if (GetTaskDefault()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
                {
                    CEventScriptCommand event(TASK_PRIORITY_PRIMARY, new CTaskSimpleCarDriveTimed(m_pPed->m_pMyVehicle, 0), false);
                    AddEvent(event, false);
                }
                else
                {
                    CEventScriptCommand event(TASK_PRIORITY_PRIMARY, new CTaskSimpleCarDrive(m_pPed->m_pMyVehicle, NULL, false), false);
                    AddEvent(event, false);
                }
            }
        }
        else if (!m_eventGroup.HasScriptCommandOfTaskType(CTaskTypes::TASK_SIMPLE_STAND_STILL))
        {
            CEventScriptCommand event(TASK_PRIORITY_PRIMARY, new CTaskSimpleStandStill(0, false, false, 8.0f), false);
            AddEvent(event, false);
        }

        m_eventHandler.HandleEvents();
        m_taskManager.ManageTasks();
        CPedScriptedTaskRecord::Process();
    }

    if (bClearSecondaryTask)
    {
        for (int i = 0; i < TASK_SECONDARY_MAX; i++)
        {
            if (i == TASK_SECONDARY_FACIAL_COMPLEX)
                continue;

            CTask* pTask = m_taskManager.GetTaskSecondary(i);
            if (pTask)
            {
                if (pTask->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_URGENT, NULL))
                    m_taskManager.SetTaskSecondary(NULL, i);
                else
                    pTask->MakeAbortable(m_pPed, CTask::ABORT_PRIORITY_LEISURE, NULL);
            }
        }
    }
}

void CPedIntelligence::FlushImmediately(const bool bRestartDefaultTasks)
{
    CTask* pTask = GetTaskHold(true);
    CTask* pTaskHold = NULL;
    int32 objCreatedBy = -1;
    bool bVisible = false;
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_HOLD_ENTITY)
    {
        CTaskSimpleHoldEntity* pHoldEntityTask = (CTaskSimpleHoldEntity*)pTask;
        if (pHoldEntityTask->GetEntityBeingHeld())
        {
            if (pHoldEntityTask->GetEntityBeingHeld()->GetIsTypeObject())
            {
                objCreatedBy = ((CObject*)pHoldEntityTask->GetEntityBeingHeld())->ObjectCreatedBy;
                bVisible = pHoldEntityTask->GetEntityBeingHeld()->m_nFlags.bIsVisible;
                pTaskHold = pTask->Clone();
            }
            else
            {
                pTaskHold = pTask->Clone();
            }
        }
    }

    pTask = GetTaskSecondaryFacialComplex();
    CTask* pTaskFacial = NULL;
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FACIAL)
    {
        pTaskFacial = pTask->Clone();
    }

    m_eventGroup.Flush();
    m_eventHandler.FlushImmediately();
    m_taskManager.FlushImmediately();

    CPedScriptedTaskRecord::Process();

    if (pTaskHold)
    {
        if (objCreatedBy != -1)
        {
            ((CObject*)((CTaskSimpleHoldEntity*)pTaskHold)->GetEntityBeingHeld())->ObjectCreatedBy = objCreatedBy;
            ((CTaskSimpleHoldEntity*)pTaskHold)->GetEntityBeingHeld()->m_nFlags.bIsVisible = bVisible;
        }
        AddTaskSecondaryPartialAnim(pTaskHold);
        ((CTaskSimple*)pTaskHold)->ProcessPed(m_pPed);
    }

    if (pTaskFacial)
        AddTaskSecondaryFacialComplex(pTaskFacial);

    if (bRestartDefaultTasks)
        RestartDefaultTask();
}

void CPedIntelligence::RestartDefaultTask()
{
    if (m_pPed->IsPlayer())
        AddTaskDefault(new CTaskSimplePlayerOnFoot(), false);
    else            // sa-mp: every other ped is a mission char
        AddTaskDefault(new CTaskSimpleStandStill(0, true, false, 8.0f), false);
}

void CPedIntelligence::ProcessFirst()
{
    ProcessStaticCounter();

    if (!m_stuckChecker.TestPedStuck(m_pPed, &m_eventGroup))
        m_collisionEventScanner.ScanForCollisionEvents(*m_pPed, &m_eventGroup);

    if (m_pPed->GetDamageImpulseMagnitude() > 0.0f && m_pPed->GetDamageEntity() && !m_pPed->GetDamageEntity()->GetIsTypePed() &&
        DotProduct(m_pPed->m_vecDamageNormal, m_pPed->GetMatrix().GetForward()) < -0.5f)
    {
        m_pPed->m_nPedFlags.bPedHitWallLastFrame = true;
    }

    if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle && m_pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike*)m_pPed->m_pMyVehicle)->m_nFixLeftHand = false;
        ((CBike*)m_pPed->m_pMyVehicle)->m_nFixRightHand = false;
    }

    m_pPed->m_nPedFlags.bMoveAnimSpeedHasBeenSetByTask = false;
}

void CPedIntelligence::Process()
{
    m_vehicleScanner.ScanForVehiclesInRange(*m_pPed);
    m_pedScanner.ScanForPedsInRange(*m_pPed);

    m_eventScanner.ScanForEvents(*m_pPed);

    m_eventHandler.HandleEvents();

    m_taskManager.ManageTasks();
}

const float CCollisionEventScanner::ms_fMinVelToDamagePedSqr = 0.05f * 0.05f;
const float CCollisionEventScanner::ms_fTrailerMinVelToDamagePedSqr = 0.05f * 0.05f;

void CPedIntelligence::ProcessAfterProcCol()
{
    bool bNoTask = true;
    bool bDidPositioning = false;
    CTask* pSimplestTask = m_taskManager.GetSimplestActiveTask();
    if (pSimplestTask && pSimplestTask->IsSimpleTask())
    {
        bNoTask = false;
        bDidPositioning = ((CTaskSimple*)pSimplestTask)->SetPedPosition(m_pPed);
    }

    // the simplest active task didn't position the ped: the default task may
    if (!bDidPositioning && !bNoTask)
    {
        pSimplestTask = m_taskManager.GetSimplestTask(TASK_PRIORITY_DEFAULT);
        if (pSimplestTask && pSimplestTask->IsSimpleTask())
            bDidPositioning = ((CTaskSimple*)pSimplestTask)->SetPedPosition(m_pPed);
    }

    if (bDidPositioning)
    {
        m_pPed->UpdateRwMatrix();
        m_pPed->UpdateRwFrame();
    }

    m_pPed->m_nPedFlags.bCalledPreRender = false;
}

void CPedIntelligence::ProcessAfterPreRender()
{
    if (GetTaskSecondaryPartialAnim() && GetTaskSecondaryPartialAnim()->IsSimpleTask())
    {
        if (((CTaskSimple*)GetTaskSecondaryPartialAnim())->SetPedPosition(m_pPed))
        {
            if (GetTaskSecondaryAttack())
            {
                if (GetTaskSecondaryAttack()->GetTaskType() == CTaskTypes::TASK_SIMPLE_HOLD_ENTITY)
                    ((CTaskSimple*)GetTaskSecondaryAttack())->SetPedPosition(m_pPed);
            }
        }
    }

    if (GetTaskUseGun())
        GetTaskUseGun()->SetPedPosition(m_pPed);

    CWeapon* pWeapon = m_pPed->GetWeapon();
    if (pWeapon->GetWeaponType() == WEAPONTYPE_MOLOTOV)
    {
        if (pWeapon->m_pWeaponFxSys)
        {
            rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)m_pPed->GetRwObject());
            int32 boneId = pHierarchy->getIndex(BONETAG_R_HAND);
            rw::Matrix* pPedHandMat = &pHierarchy->matrices[boneId];

            rw::V3d offsetPos = {0.05f, 0.05f, 0.14f};
            rw::V3d newOffsetPos;
            rw::V3d::transformPoints(&newOffsetPos, &offsetPos, 1, pPedHandMat);

            rw::Matrix fxMat = *m_pPed->GetRwMatrix();
            fxMat.pos.x = newOffsetPos.x;
            fxMat.pos.y = newOffsetPos.y;
            fxMat.pos.z = newOffsetPos.z;

            fxMat.update();
            pWeapon->m_pWeaponFxSys->SetMatrix(&fxMat);
        }
    }

    if (m_pPed->m_nPedFlags.bInVehicle && m_pPed->m_pMyVehicle && m_pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike*)m_pPed->m_pMyVehicle)->FixHandsToBars(m_pPed);
    }
}

int CPedIntelligence::ms_iDesiredMoveState = PEDMOVE_RUN;
const float CPedIntelligence::ms_fSenseRange = 15.0f;
const float CPedIntelligence::ms_fSenseRangeOfMissionPeds = 30.0f;
const int CPedIntelligence::ms_iStaticCounterStuckCount = 30;

bool CPedIntelligence::IsFriendlyWith(const CPed& otherPed) const
{
    // sa-mp: ped.dat's likes and respects never name a type sa-mp has
    return m_pPed->GetPedType() == otherPed.GetPedType();
}

const uint32 CPedIntelligence::ms_iNumCollisionFramesTolerance = 4;
const float CPedIntelligence::ms_iStaticCountColPosToleranceSqr = 0.0625f;

bool CPedIntelligence::AreFriends(const CPed& ped1, const CPed& ped2)
{
    return ped1.GetPedIntelligence()->IsFriendlyWith(ped2) || ped2.GetPedIntelligence()->IsFriendlyWith(ped1) ? TRUE : FALSE;
}

// Counts the frames a ped going somewhere stays near the place it last collided at.
void CPedIntelligence::ProcessStaticCounter()
{
    CTask* pTaskSimplest = GetTaskActiveSimplest();
    if (pTaskSimplest && CTask::IsGoToTask(pTaskSimplest))
    {
        const int ePedMoveState = m_pPed->GetPedIntelligence()->GetMoveStateFromGoToTask();
        if (ePedMoveState == PEDMOVE_WALK || ePedMoveState == PEDMOVE_RUN || ePedMoveState == PEDMOVE_SPRINT)
        {
            if (m_pPed->GetDamageEntity())
            {
                if (m_iNumFramesWithoutCollision > ms_iNumCollisionFramesTolerance)
                    m_vPedPositionAtFirstCollision = m_pPed->GetPosition();
                m_iNumFramesWithoutCollision = 0;
            }
            else
            {
                m_iNumFramesWithoutCollision++;
                if (m_iNumFramesWithoutCollision == 0xffffffff)
                    m_iNumFramesWithoutCollision = ms_iNumCollisionFramesTolerance;
            }

            if (m_iNumFramesWithoutCollision > ms_iNumCollisionFramesTolerance)
            {
                m_iStaticCounter = 0;
                return;
            }

            {
                CVector vDiff = m_pPed->GetPosition() - m_vPedPositionAtFirstCollision;
                float fMagSqr = vDiff.MagnitudeSqr();
                if (fMagSqr < ms_iStaticCountColPosToleranceSqr)
                {
                    m_iStaticCounter++;
                }
                else
                {
                    m_iStaticCounter = 0;
                    m_vPedPositionAtFirstCollision = m_pPed->GetPosition();
                }
            }
        }
        else
        {
            m_iNumFramesWithoutCollision++;
            if (m_iNumFramesWithoutCollision == 0xffffffff)
                m_iNumFramesWithoutCollision = ms_iNumCollisionFramesTolerance;
            m_iStaticCounter = 0;
        }
    }
    else
    {
        m_iNumFramesWithoutCollision++;
        if (m_iNumFramesWithoutCollision == 0xffffffff)
            m_iNumFramesWithoutCollision = ms_iNumCollisionFramesTolerance;
        m_iStaticCounter = 0;
    }
}

int CPedIntelligence::GetMoveStateFromGoToTask() const
{
    CTask* pSimplestTask = GetTaskActiveSimplest();
    if (pSimplestTask && CTask::IsGoToTask(pSimplestTask))
    {
        CTaskSimpleGoTo* taskGoTo = (CTaskSimpleGoTo*)pSimplestTask;
        return taskGoTo->GetMoveState();
    }
    return PEDMOVE_STILL;
}

void CPedIntelligence::FlushIntelligence()
{
    m_taskManager.Flush();
    m_eventHandler.ResetResponse();
    m_eventHandler.ResetHistory();
    m_eventGroup.Flush();
    m_vehicleScanner.Clear();
    m_pedScanner.Clear();
}

bool CPedIntelligence::TestForStealthKill(CPed* pTargetPed, bool bAboutToDoKill)
{
    if (pTargetPed->m_nPedFlags.bInVehicle)
        return false;

    CVector vecHeadPos(0.0f, 0.0f, 0.0f);
    pTargetPed->GetBonePosition(vecHeadPos, BONETAG_HEAD, false);
    if (pTargetPed->m_nPedFlags.bIsDucking || pTargetPed->m_nHealth < 1.0f || vecHeadPos.z < pTargetPed->GetPosition().z)
        return false;

    if (bAboutToDoKill)
        return true;

    if (pTargetPed->GetMoveState() >= PEDMOVE_RUN)
        return false;

    CVector vecDelta = pTargetPed->GetPosition() - m_pPed->GetPosition();
    if (vecDelta.MagnitudeSqr() > STEALTH_KILL_RANGE * STEALTH_KILL_RANGE)
        return false;

    if (DotProduct(vecDelta, pTargetPed->GetMatrix().GetForward()) <= 0.0f)
        return false;

    // sa-mp: no ped hates or dislikes another (ped.dat)

    return true;
}

void* CPedIntelligence::operator new(size_t nSize)
{
    return CPools::GetPedIntelligencePool().New();
}

void* CPedIntelligence::operator new(size_t nSize, int32 index)
{
    return CPools::GetPedIntelligencePool().New(index);
}

void CPedIntelligence::operator delete(void* pVoid)
{
    CPools::GetPedIntelligencePool().Delete((CPedIntelligence*)pVoid);
}

void CPedIntelligence::operator delete(void* pVoid, int32 index)
{
    CPools::GetPedIntelligencePool().Delete((CPedIntelligence*)pVoid);
}
