#include "Object.h"

#include "../../Audio/AudioEngine.h"
#include "../../Collision/ColModel.h"
#include "../../Collision/ColPoint.h"
#include "../../Collision/ColStore.h"
#include "../../Collision/ColTriangle.h"
#include "../../Collision/CollisionGrid.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Templates/PtrList.h"
#include "../../Core/Timer.h"
#include "../../FrontEnd/Radar.h"
#include "../../ModelInfo/AtomicModelInfo.h"
#include "../../ModelInfo/ClumpModelInfo.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Renderer/Pipes/CarFXRenderer.h"
#include "../../Renderer/Pipes/CustomBuildingRenderer.h"
#include "../../Renderer/RwStuff/Handy.h"
#include "../../Renderer/RwStuff/TxdStore.h"
#include "../../Vehicles/Automobile.h"
#include "../../Vehicles/Floater.h"
#include "../../Vehicles/Train.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/Explosion.h"
#include "../../Weapons/ProjectileInfo.h"
#include "../Camera/Camera.h"
#include "../Fire.h"
#include "../Garages.h"
#include "../Pools.h"
#include "../Ropes.h"
#include "../Scene/Effects/Fx.h"
#include "../Scene/Effects/FxManager.h"
#include "../Scene/Effects/FxSystem.h"
#include "../Scene/Effects/FxUtils.h"
#include "../Scene/Effects/SpecialFX.h"
#include "../Scene/Shadows.h"
#include "../Scene/VisibilityPlugins.h"
#include "../Streaming/Streaming.h"
#include "../Water/WaterCreatures.h"
#include "../Weather/TimeCycle.h"
#include "../World.h"
#include "BreakObject.h"
#include "DummyObject.h"
#include "ObjectData.h"
#include "ObjectMaterial.h"

#include <tracy/Tracy.hpp>

typedef const float TweakFloat;

static TweakFloat BOMB_TAIL_FORCEMULT = -0.05f;
static TweakFloat BOMB_TAIL_DAMPMULT = 0.2f;
static TweakFloat OBJECT_AUTO_ATTACH_SPEED = 0.0001f;
static TweakFloat OBJECT_AUTO_ATTACH_ROTSPEED = 0.0001f;
static TweakFloat DOOR_MIN_OPEN_ANGLE = 0.5235988f;            // PI / 6

float CObject::fDistToNearestTree = 999999.9f;
uint16 CObject::nNoTempObjects;

CObject::CObject()
{
    m_pRelatedDummy = NULL;
    Init();

    ObjectCreatedBy = UNUSED_OBJECT;
}

CObject::CObject(int32 nModelIndex, bool CreateRWObject)
{
    m_pRelatedDummy = NULL;
    if (CreateRWObject)
        SetModelIndex(nModelIndex);
    else
        SetModelIndexNoCreate(nModelIndex);

    Init();
}

CObject::CObject(CDummyObject* pDummy)
{
    SetModelIndexNoCreate(pDummy->GetModelIndex());

    if (pDummy->m_pRwObject)
        AttachToRwObject(pDummy->GetRwObject(), true);
    else
        SetMatrix(pDummy->GetMatrix());

    pDummy->DetachFromRwObject();

    Init();

    SetIplIndex(pDummy->GetIplIndex());
    SetAreaCode(pDummy->GetAreaCode());
    m_nFlags.bRenderDamaged = pDummy->m_nFlags.bRenderDamaged;

    if (m_pRwObject)
    {
        rw::Atomic* pAtomic;
        if (m_pRwObject->type == rw::Atomic::ID)
            pAtomic = (rw::Atomic*)m_pRwObject;
        else
            pAtomic = GetFirstAtomic((rw::Clump*)m_pRwObject);

        if (!CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic))
            m_nFlags.bLightObject = true;
    }
}
void* CObject::operator new(size_t nSize)
{
    return CPools::GetObjectPool().New();
}

CObject::~CObject()
{
    if (m_nObjectFlags.bReferencedCollision)
    {
        CColModel& colModel = CModelInfo::GetColModel(m_nModelIndex);
        CColStore::RemoveRef(colModel.GetLevel());
    }

    CRadar::ClearBlipForEntity(BLIPTYPE_OBJECT, CPools::GetObjectPool().GetIndex(this));

    if (m_nParentModelIndex != -1)
        CModelInfo::GetModelInfo(m_nParentModelIndex)->RemoveRef();

    if (m_remapTxdIndex != -1)
        CTxdStore::RemoveRef(m_remapTxdIndex);

    if (ObjectCreatedBy == TEMP_OBJECT && nNoTempObjects > 0)
        nNoTempObjects--;

    RemoveFromControlCodeList();

    if (m_pFire)
        m_pFire->Extinguish();
}

void CObject::operator delete(void* pVoid)
{
    CPools::GetObjectPool().Delete((CObject*)pVoid);
}

CObject* CObject::Create(int32 nModelIndex, bool CreateRWObject)
{
    CObject* pObject = new CObject(nModelIndex, false);

    if (pObject == NULL)
    {
        TryToFreeUpTempObjects(NUM_TEMP_OBJECTS_TO_FREE);
        g_waterCreatureMan.TryToFreeUpWaterCreatures(NUM_TEMP_OBJECTS_TO_FREE);
        pObject = new CObject(nModelIndex, false);
    }

    return pObject;
}

CObject* CObject::Create(CDummyObject* pDummy)
{
    CObject* pObject = new CObject(pDummy);

    if (pObject == NULL)
    {
        TryToFreeUpTempObjects(NUM_TEMP_OBJECTS_TO_FREE);
        g_waterCreatureMan.TryToFreeUpWaterCreatures(NUM_TEMP_OBJECTS_TO_FREE);
        pObject = new CObject(pDummy);
    }

    return pObject;
}

void CObject::Init()
{
    SetTypeObject();
    m_pObjectInfo = &CObjectData::ms_aObjectInfo[0];
    m_nCollisionDamageEffect = D_EFFECT_NONE;
    m_nStoredCollisionDamageEffect = D_EFFECT_NONE;

    ObjectCreatedBy = RANDOM_OBJECT;

    SetIsStatic(true);

    m_nObjectFlags.bIsPickUp = false;
    m_nObjectFlags.bNoPickUpEffects = false;
    m_nObjectFlags.bPickUpCostsMoney = false;
    m_nObjectFlags.bPickUpOutOfStock = false;
    m_nObjectFlags.bGlassShattered = false;
    m_nObjectFlags.bGlassBrokenAltogether = false;
    m_nObjectFlags.bHasExploded = false;
    m_nObjectFlags.bParentIsACar = false;
    m_nObjectFlags.bLampPostCollision = false;
    m_nObjectFlags.bCanBeTargettedByPlayer = false;
    m_nObjectFlags.bHasBeenShattered = false;
    m_nObjectFlags.bTrainNearby = false;
    m_nObjectFlags.bIsStealable = false;
    m_nObjectFlags.bWasDoorLocked = false;
    m_nObjectFlags.bDoorOpenedEnough = false;
    m_nObjectFlags.bReferencedCollision = false;
    m_nObjectFlags.bScaled = false;
    m_nObjectFlags.bWinchCanPickMeUp = true;
    m_nObjectFlags.bLandedOnMovingCol = false;
    m_nObjectFlags.ScriptBrainStatus = OBJECT_DOESNT_USE_SCRIPT_BRAIN;
    m_nObjectFlags.bFadeOut = false;
    m_nObjectFlags.bCalculateLighting = false;
    m_nObjectFlags.bEnableDisabledAttractors = false;
    m_nObjectFlags.bDoPreRenderButDontRender = false;
    m_nObjectFlags.bOnlyCarried = false;

    if (m_nModelIndex != -1)
    {
        CObjectData::SetObjectData(m_nModelIndex, *this);

        CColModel& colModel = CModelInfo::GetColModel(m_nModelIndex);
        if (colModel.m_hasCollisionVolumes)
        {
            CColStore::AddRef(colModel.GetLevel());
            m_nObjectFlags.bReferencedCollision = true;
        }

        CAtomicModelInfo* pAtomicModel = CModelInfo::GetModelInfo(m_nModelIndex)->AsAtomicModelInfoPtr();
        if (pAtomicModel && pAtomicModel->GetIsAnyTree() && !m_nPhysicalFlags.bInfiniteMass)
        {
            m_vecCOM.z = colModel.GetBoundBoxMin().z + (colModel.GetBoundBoxMax().z - colModel.GetBoundBoxMin().z) * 0.2f;
        }
    }
    else
    {
        m_nObjectFlags.bReferencedCollision = false;
    }

    if (m_nPhysicalFlags.bDoorPhysics)
    {
        CCollisionData* pColData = GetColModel().GetCollisionData();
        if (pColData)
            pColData->m_nNoOfSpheres = 0;
    }

    m_fHealth = OBJECT_HEALTH_FULL;
    m_fOriginalAngle = OBJECT_ANGLE_NOT_SET;
    m_nEndOfLifeTime = 0;

    ObjectMessage = 0;
    ObjectMessageAmount = 0;
    m_colour1 = m_colour2 = 0;
    m_dirtLevel = 0;
    m_nParentModelIndex = -1;
    m_Garage = -1;
    LastDamagedWeaponType = -1;

    m_pFire = NULL;

    if (m_nModelIndex == MODEL_BOUY)
        m_nPhysicalFlags.bForceFullWaterCheck = true;

    if (m_nModelIndex != -1 && CModelInfo::GetModelInfo(m_nModelIndex)->GetModelType() == MI_TYPE_WEAPON)
        m_nFlags.bLightObject = true;

    if (m_nModelIndex == MODEL_MTRAFFIC1 || m_nModelIndex == MODEL_MLAMPPOST || m_nModelIndex == MODEL_LAMPPOST1 || m_nModelIndex == MODEL_LAMPPOST2 ||
        m_nModelIndex == MODEL_LAMPPOST3 || m_nModelIndex == MODEL_DOUBLESTREETLGHT1 || m_nModelIndex == MODEL_MTRAFFIC2 || m_nModelIndex == MODEL_VGSSTRIPTLIGHTS1)
    {
        m_nObjectFlags.bLampPostCollision = true;
    }
    else if (m_nModelIndex != -1 && CModelInfo::GetModelInfo(m_nModelIndex)->AsAtomicModelInfoPtr() &&
             CModelInfo::GetModelInfo(m_nModelIndex)->AsAtomicModelInfoPtr()->GetIsAnyTree())
    {
        m_nObjectFlags.bLampPostCollision = true;
    }
    else
    {
        m_nObjectFlags.bLampPostCollision = false;
    }

    SetAreaCode(AREA_EVERYWHERE);
    m_nObjectFlags.bCanBeTargettedByPlayer = false;
    m_remapTxdIndex = -1;
    m_pRemapTexture = NULL;
    SetNeverGoStatic(false);

    m_pControlListNode = NULL;
    if (GetModelIndex() == MODEL_TRAINCROSS2 || m_nModelIndex == MODEL_TRAINCROSS1 || m_nModelIndex == MODEL_MAGNOCRANE_03 || m_nModelIndex == MODEL_TWRCRANE_M_02 ||
        m_nModelIndex == MODEL_QUARRY_CRANEARM || CGarages::IsModelIndexADoor(m_nModelIndex))
    {
        AddToControlCodeList();
    }

    m_burnTimer = 0;
    m_fScale = 1.0f;

    m_storedCollisionLighting = COL_LIGHTING_DEFAULT;

    StreamedScriptBrainToLoad = -1;
}

void CObject::CreateRwObject()
{
    CEntity::CreateRwObject();
}

bool CObject::CanBeDeleted()
{
    switch (ObjectCreatedBy)
    {
        case RANDOM_OBJECT:
            return true;
        case MISSION_OBJECT:
            return false;
        case TEMP_OBJECT:
            return true;
        case CUTSCENE_OBJECT:
            return false;
        case GAME_OBJECT:
            return false;
        case MISSION_BRAIN_OBJECT:
            return false;
    }

    return true;
}

void CObject::SetRelatedDummy(CDummyObject* pDummy)
{
    m_pRelatedDummy = pDummy;
    REGISTER_REFERENCE(pDummy, (CEntity**)&m_pRelatedDummy);
}

static bool IsMagnet(int32 MI)
{
    return MI == MODEL_INDUS_MAGNET || MI == MODEL_MINI_MAGNET || MI == MODEL_DYN_WREKING_BALL;
}

void CObject::ProcessControl()
{
    ZoneScopedN("CObject::ProcessControl");
    bool bIsAnimated = false;

    CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(m_nModelIndex);
    if (pModelInfo->GetRwModelType() == rw::Clump::ID && ((CClumpModelInfo*)pModelInfo)->GetIsAnimated() && GetRwObject())
        bIsAnimated = true;

    if (GetDamageImpulseMagnitude() > 0.0f && m_nObjectFlags.bLandedOnMovingCol && m_pAttachToEntity == NULL && !IsMagnet(GetModelIndex()) && !m_nPhysicalFlags.bDoorPhysics &&
        !m_nPhysicalFlags.bHangingPhysics && GetDamageEntity() &&
        (GetDamageEntity()->GetModelIndex() == MODEL_DUMPER ||
         (GetDamageEntity()->GetModelIndex() == MODEL_FORKLIFT && ((CAutomobile*)GetDamageEntity())->m_nSuspensionHydraulics > 0)) &&
        !CRopes::IsCarriedByRope(this))
    {
        if (m_nCollisionDamageEffect && GetDamageImpulseMagnitude() > 5.0f)
            ObjectDamage(GetDamageImpulseMagnitude(), &m_vecDamagePos, &m_vecDamageNormal, GetDamageEntity(), WEAPONTYPE_RAMMEDBYCAR);

        if (m_vecDamageNormal.z > 0.3f)
        {
            CVehicle* pCar = (CVehicle*)GetDamageEntity();
            m_nNoOfStaticFrames = 0;
            CVector vecOffset = GetPosition() - pCar->GetPosition();
            CVector vecSpeed = pCar->GetSpeed(vecOffset) - m_vecMoveSpeed;
            if (vecSpeed.MagnitudeSqr() < OBJECT_AUTO_ATTACH_SPEED && m_vecTurnSpeed.MagnitudeSqr() < OBJECT_AUTO_ATTACH_ROTSPEED)
            {
                AttachEntityToEntity(pCar, (CVector*)NULL, (rw::Quat*)NULL);
                SetElasticity(0.2f);
            }
        }
    }

    m_nObjectFlags.bLandedOnMovingCol = false;

    if (!GetIsStuck() && !GetIsStatic() && !m_nPhysicalFlags.bDoorPhysics && !m_nPhysicalFlags.bHangingPhysics && !m_nPhysicalFlags.bPoolBallPhysics)
    {
        // averaged, limited and counted as at 30 fps, as the cars: per frame an object could stop in the middle of a
        // fall at a high frame rate, or never come under the limit
        float fAverageShare = 1.0f - CMaths::Pow(0.5f, CTimer::GetTimeStepRatio30());
        m_vecAverageMoveSpeed += (m_vecMoveSpeed - m_vecAverageMoveSpeed) * fAverageShare;
        m_vecAverageTurnSpeed += (m_vecTurnSpeed - m_vecAverageTurnSpeed) * fAverageShare;
        if (m_vecAverageMoveSpeed.MagnitudeSqr() < CMaths::Sqr(0.003f * TIMER_STEP_AT_30FPS) && m_vecAverageTurnSpeed.MagnitudeSqr() < CMaths::Sqr(0.003f * TIMER_STEP_AT_30FPS) &&
            // and not just hit: the averages take a while to show it, at 30 fps they'd have half of it by now
            m_vecMoveSpeed.MagnitudeSqr() < CMaths::Sqr(2.0f * 0.003f * TIMER_STEP_AT_30FPS) && m_vecTurnSpeed.MagnitudeSqr() < CMaths::Sqr(2.0f * 0.003f * TIMER_STEP_AT_30FPS))
        {
            m_nNoOfStaticFrames += (uint8)MIN(CTimer::GetTicks30(), 10u);
            if (m_nNoOfStaticFrames > PHYSICAL_MAX_STATIC_FRAMES && !GetNeverGoStatic())
            {
                m_nNoOfStaticFrames = PHYSICAL_MAX_STATIC_FRAMES;

                if (!bIsAnimated)
                    SetIsStatic(true);

                m_vecMoveFriction = m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                m_vecTurnFriction = m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
                return;
            }
        }
        else
        {
            m_nNoOfStaticFrames = 0;
        }
    }

    if (!GetIsStatic())
        CPhysical::ProcessControl();

    if (bIsAnimated)
        SetIsStatic(false);

    CVector CentreOfBuoyancy;
    CVector BuoyancyForce;
    if (mod_Buoyancy.ProcessBuoyancy(this, m_fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce))
    {
        m_nPhysicalFlags.bForceFullWaterCheck = true;
        m_nPhysicalFlags.bIsInWater = true;

        SetIsStatic(false);

        ApplyMoveForce(BuoyancyForce);
        ApplyTurnForce(BuoyancyForce, CentreOfBuoyancy);

        float fPow = CMaths::Pow(0.97f, CTimer::GetTimeStep());
        m_vecMoveSpeed *= fPow;
        m_vecTurnSpeed *= fPow;
    }
    else if (m_nModelIndex != MODEL_BOUY)
    {
        m_nPhysicalFlags.bForceFullWaterCheck = false;
    }

    if (m_pObjectInfo->m_causesExplosion)
    {
        if (m_nObjectFlags.bHasExploded && m_nFlags.bIsVisible)
        {
            // a 1 in 32 chance per 30 Hz tick
            if ((uint32)(CGeneral::GetRandomNumber() & 31) < CTimer::GetTicks30())
            {
                m_nPhysicalFlags.bIgnoresExplosions = true;
                m_nFlags.bIsVisible = false;
                m_nFlags.bUsesCollision = false;
                SetMoveSpeed(0.0f, 0.0f, 0.0f);
                m_nPhysicalFlags.bDoGravity = false;

                DeleteRwObject();
            }
        }
    }

    if (GetModelIndex() == MODEL_RCBOMB)
    {
        ApplyTurnForce(m_fTurnMass * BOMB_TAIL_FORCEMULT * m_vecMoveSpeed, -GetMatrix().GetForward());
        m_vecMoveSpeed *= CMaths::Pow(1.0f - m_vecMoveSpeed.MagnitudeSqr() * BOMB_TAIL_DAMPMULT, CTimer::GetTimeStep());
    }

    if (m_nFlags.bIsBIGBuilding)
        SetIsInSafePosition(true);

    static const float DOOR_PHYSICS_SPRING_ANGLE_LIMIT = 0.3f;
    static const float DOOR_PHYSICS_SPRING_ROT_SPEED_LIMIT = 0.02f;
    static const float DOOR_PHYSICS_SPRING_ROT_FORCE = 0.002f;

    if (m_nPhysicalFlags.bDoorPhysics && m_fOriginalAngle > OBJECT_ANGLE_SET_ABOVE)
    {
        float fSwingSpring = GetHeading();
        if (fSwingSpring > m_fOriginalAngle + PI)
            fSwingSpring -= TWOPI;
        else if (fSwingSpring < m_fOriginalAngle - PI)
            fSwingSpring += TWOPI;
        fSwingSpring = m_fOriginalAngle - fSwingSpring;

        if (CMaths::Abs(fSwingSpring) > DOOR_MIN_OPEN_ANGLE)
            m_nObjectFlags.bDoorOpenedEnough = true;

        if (fSwingSpring > DOOR_PHYSICS_SPRING_ANGLE_LIMIT)
            fSwingSpring = DOOR_PHYSICS_SPRING_ANGLE_LIMIT;
        else if (fSwingSpring < -DOOR_PHYSICS_SPRING_ANGLE_LIMIT)
            fSwingSpring = -DOOR_PHYSICS_SPRING_ANGLE_LIMIT;

        if ((fSwingSpring > 0.0f && m_vecTurnSpeed.z < DOOR_PHYSICS_SPRING_ROT_SPEED_LIMIT) || (fSwingSpring < 0.0f && m_vecTurnSpeed.z > -DOOR_PHYSICS_SPRING_ROT_SPEED_LIMIT))
        {
            m_vecTurnSpeed.z += fSwingSpring * DOOR_PHYSICS_SPRING_ROT_FORCE * CTimer::GetTimeStep();
        }

        if (fSwingSpring != 0.0f && m_nObjectFlags.bWasDoorLocked)
            AudioEngine.ReportDoorMovement(this);

        if (GetIsStuck() || GetIsStatic())
            return;

        if (CMaths::Abs(fSwingSpring) < 0.01f && (m_nObjectFlags.bWasDoorLocked || CMaths::Abs(m_vecTurnSpeed.z) < 0.01f))
        {
            SetIsStatic(true);
            m_vecMoveFriction = m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            m_vecTurnFriction = m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

            if (m_nObjectFlags.bWasDoorLocked && m_nObjectFlags.bDoorOpenedEnough)
                LockDoor();
        }
    }
}

void CObject::ProcessControlLogic()
{
    ZoneScopedN("CObject::ProcessControlLogic");
    if (GetModelIndex() == MODEL_TRAINCROSS2 || GetModelIndex() == MODEL_TRAINCROSS1)
        ProcessTrainCrossingBehaviour();

    if (GetModelIndex() == MODEL_MAGNOCRANE_03 || GetModelIndex() == MODEL_TWRCRANE_M_02 || GetModelIndex() == MODEL_QUARRY_CRANEARM)
    {
        float RopeZOffset = 0.0f;
        uint32 FixedAtNode = 0;
        int32 RopeIndex = CRopes::FindRope((uintptr_t)this), RopeType;
        CVector RopeOffset(0.0f, 0.0f, 0.0f);

        if (RopeIndex >= 0)
        {
            RopeZOffset = CRopes::aRopes[RopeIndex].m_fWinchHeight * CRopes::aRopes[RopeIndex].m_RopeLength -
                          CRopes::aRopes[RopeIndex].m_SegmentLength * (int32)(CRopes::aRopes[RopeIndex].m_fWinchHeight * 32.0f) + RopeZOffset;
            FixedAtNode = CRopes::aRopes[RopeIndex].m_fWinchHeight * 32.0f;
        }

        if (GetModelIndex() == MODEL_MAGNOCRANE_03)
        {
            RopeType = ROPETYPE_CRANEDOCKS;
            RopeOffset = CVector(0.0f, 36.64f, -1.69f);
        }
        else if (GetModelIndex() == MODEL_TWRCRANE_M_02)
        {
            if (GetPosition().x < 0.0f)
                RopeType = ROPETYPE_CRANEBUILDINGSITE;
            else
                RopeType = ROPETYPE_CRANELASVEGAS;
        }
        else
        {
            RopeType = ROPETYPE_CRANEQUARRY;
            RopeOffset = CVector(0.0f, 0.0f, 59.0f);
        }

        CVector RopeBase = GetMatrix() * RopeOffset;
        RopeBase.z += RopeZOffset;
        CRopes::RegisterRope((uintptr_t)this, RopeType, RopeBase, false, FixedAtNode, true, this, 20000);
    }

    if (CGarages::IsModelIndexADoor(GetModelIndex()))
        ProcessGarageDoorBehaviour();
}

void CObject::DoBurnEffect()
{
    CVector bbMin = CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin();
    CVector bbMax = CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax();

    float volume = (bbMax.x - bbMin.x) * (bbMax.y - bbMin.y) * (bbMax.z - bbMin.z);

    int32 numParticles = m_burnMult * volume / 20.0f;

    for (int32 i = 0; i < numParticles; i++)
    {
        CVector randPos;
        randPos.x = CGeneral::GetRandomNumberInRange(bbMin.x, bbMax.x);
        randPos.y = CGeneral::GetRandomNumberInRange(bbMin.y, bbMax.y);
        randPos.z = CGeneral::GetRandomNumberInRange(bbMin.z, bbMax.z);

        randPos = GetMatrix() * randPos;

        FxPrtMult_c fxMults;
        fxMults = FxPrtMult_c(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.4f);

        CVector vel(0.0f, 0.0f, 0.02f);

        g_fx.m_fxSysSmoke2->AddParticle(&randPos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
    }
}

void CObject::GetLightingFromCollisionBelow()
{
    CColPoint TestColPoint;
    CEntity* pTestEntity;

    if (CWorld::ProcessVerticalLine(GetPosition(), -1000.0f, TestColPoint, pTestEntity, true, false, false, false, true, false, NULL))
    {
        m_storedCollisionLighting = TestColPoint.GetLightingB();
    }
}

void CObject::PreRender()
{
    ZoneScopedN("CObject::PreRender");
    if (m_nObjectFlags.bCalculateLighting)
        GetLightingFromCollisionBelow();

    if ((uint32)m_burnTimer > CTimer::GetTimeInMilliseconds())
        DoBurnEffect();

    if (m_pAttachToEntity == NULL)
        m_lightingFromCollision = CColTriangle::CalculateLighting(m_storedCollisionLighting, 0.5f);

    if (GetRwObject() && GetRwObject()->type == rw::Clump::ID)
    {
        if (m_nObjectFlags.bFadeOut)
        {
            int32 alpha = CVisibilityPlugins::GetClumpAlpha((rw::Clump*)GetRwObject());
            alpha -= OBJECT_FADE_OUT_STEP * (int32)CTimer::GetTicks30();
            if (alpha < 0)
                alpha = 0;

            CVisibilityPlugins::SetClumpAlpha((rw::Clump*)GetRwObject(), alpha);
        }
    }

    CEntity::PreRender();

    if (m_fScale != 1.0f || m_nObjectFlags.bScaled)
    {
        rw::V3d scale;
        scale.x = m_fScale;
        scale.y = m_fScale;
        scale.z = m_fScale;
        rw::Frame* pFrame = (rw::Frame*)m_pRwObject->parent;
        rw::Matrix* pRwMatrix = (&pFrame->matrix);
        UpdateRwMatrix();
        pRwMatrix->scale(&scale, rw::COMBINEPRECONCAT);
        pFrame->updateObjects();
        // set, then cleared again when the bit compares equal to 1.0f
        m_nObjectFlags.bScaled = true;
        if (m_nObjectFlags.bScaled == 1.0f)
            m_nObjectFlags.bScaled = false;
    }

    if (m_pRwObject && GetRwObject()->type == rw::Clump::ID)
        UpdateRpHAnim();
}

void CObject::Render()
{
    if (m_nObjectFlags.bDoPreRenderButDontRender)
        return;

    bool bCarPart = m_pRwObject && m_nParentModelIndex != -1 && ObjectCreatedBy == TEMP_OBJECT && m_nObjectFlags.bParentIsACar;
    uint32 cullMode = 0;
    if (bCarPart)
    {
        CVehicleModelInfo* pModelInfo = (CVehicleModelInfo*)CModelInfo::GetModelInfo(m_nParentModelIndex);
        pModelInfo->SetRemapTexture(m_pRemapTexture);
        pModelInfo->SetVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4);

        // silentpatch: the colours were set but never put on the part's materials, and its inside shows
        CVehicleModelInfo::ClearLightFlags();
        CVehicleModelInfo::SetDirtTexture(CCarFXRenderer::GetDirtTexture(m_dirtLevel));
        pModelInfo->SetEditableMaterials();
        cullMode = rw::GetRenderState(rw::CULLMODE);
        rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    }

    bool bNetMaterials = ObjectMaterialRenderBegin(this);
    CEntity::Render();
    if (bNetMaterials)
        ObjectMaterialRenderEnd(this);

    if (bCarPart)
    {
        CVehicleModelInfo::ResetEditableMaterials();
        rw::SetRenderState(rw::CULLMODE, cullMode);
    }
}

void CObject::SetNoCollisionWith(CPhysical* pPhysical)
{
    if (m_pNOCollisionVehicle == pPhysical)
        return;
    m_pNOCollisionVehicle = pPhysical;
    CCollisionGrid::ObjectChanged(this);
}

void CObject::SpecialEntityPreCollisionStuff(CPhysical* pPhysical, bool bDoingShift, bool& bSkipTestEntirely, bool& bSkipCol, bool& bForceBuildingCol, bool& bForceSoftCol)
{
    if (m_pNOCollisionVehicle == pPhysical || pPhysical->m_pNOCollisionVehicle == this)
    {
        bSkipCol = true;
    }
    else if (m_pAttachToEntity == pPhysical || pPhysical->m_pAttachToEntity == this || (m_pAttachToEntity && m_pAttachToEntity == pPhysical->m_pAttachToEntity))
    {
        bSkipTestEntirely = true;
    }
    else if (m_nPhysicalFlags.bPoolBallPhysics && !m_nPhysicalFlags.bDoGravity && !pPhysical->m_nPhysicalFlags.bPoolBallPhysics)
    {
        bSkipTestEntirely = true;
    }
    else if (m_nPhysicalFlags.bPoolBallPhysics)
    {
        if (bDoingShift)
            bSkipTestEntirely = true;
        else if (GetIsStuck() || pPhysical->GetIsStuck())
            bForceSoftCol = true;
    }
    else if (m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bHangingPhysics)
    {
        if (bDoingShift || GetIsStuck())
            bSkipTestEntirely = true;
        else if (pPhysical->GetIsStuck())
        {
            if (pPhysical->GetHasHitWall())
                bForceBuildingCol = true;
            else
                bForceSoftCol = true;
        }
    }
    else if (m_nObjectFlags.bLampPostCollision && (GetMatrix().zz < 0.66f || GetIsStuck()) && (pPhysical->GetIsTypeVehicle() || pPhysical->GetIsTypePed()))
    {
        bSkipCol = true;
        if (pPhysical->GetIsTypeVehicle())
            SetNoCollisionWith(pPhysical);
    }
    else if (pPhysical->GetIsTypeVehicle())
    {
        if (GetModelIndex() >= MODELID_CAR_DOOR && GetModelIndex() <= MODELID_BODYPART_2)
        {
            bSkipTestEntirely = true;
        }
        else if (ObjectCreatedBy == TEMP_OBJECT || m_nObjectFlags.bHasExploded || !GetIsStatic())
        {
            if (pPhysical->GetModelIndex() == MODEL_DUMPER || pPhysical->GetModelIndex() == MODEL_DOZER || pPhysical->GetModelIndex() == MODEL_FORKLIFT)
            {
                if (GetIsStuck() || pPhysical->GetIsStuck())
                    bForceSoftCol = true;
            }
            else if (m_nCollisionDamageEffect < D_EFFECT_SMASH_COMPLETELY)
            {
                CColModel& objCol = GetColModel();
                if (objCol.GetBoundBoxMax().x < 1.0f && objCol.GetBoundBoxMax().y < 1.0f && objCol.GetBoundBoxMax().z < 1.0f)
                {
                    CMatrix matInv;
                    // max - min is the box's size, not its centre ((max + min) / 2)
                    CVector vecCentre = objCol.GetBoundBoxMax() - objCol.GetBoundBoxMin();
                    vecCentre = GetMatrix() * vecCentre;
                    if (vecCentre.z < pPhysical->GetPosition().z)
                    {
                        bSkipCol = true;
                        SetNoCollisionWith(pPhysical);
                    }
                    else
                    {
                        matInv = Invert(pPhysical->GetMatrix(), matInv);
                        if ((matInv * vecCentre).z < 0.0f)
                        {
                            bSkipCol = true;
                            SetNoCollisionWith(pPhysical);
                        }
                    }
                }
            }
        }
    }
    else if (GetModelIndex() == MODEL_GRENADE && pPhysical->GetIsTypePed() && GetMatrix().tz < pPhysical->GetMatrix().tz)
    {
        bSkipTestEntirely = true;
    }
    else if (pPhysical->GetIsTypeObject())
    {
        CObject* pOtherObject = (CObject*)pPhysical;
        if (pOtherObject->m_pObjectInfo->m_fUprootLimit > 0.0f && pOtherObject->m_pAttachToEntity == NULL &&
            !(pOtherObject->m_nPhysicalFlags.bInfiniteMass && !pOtherObject->m_nPhysicalFlags.bInfiniteMassFixed) && m_fMass < pOtherObject->m_fMass * 10.0f)
        {
            bForceBuildingCol = true;
        }
    }

    if (!bSkipCol && (bDoingShift || GetIsStuck()))
        bForceSoftCol = true;
}

uint8 CObject::SpecialEntityCalcCollisionSteps(bool& bDoPreCheckAtFullSpeed, bool& bDoPreCheckAtHalfSpeed)
{
    uint8 nNumChecks = 1;
    float fStepDistSqr, fStepDist;

    if (m_nPhysicalFlags.bPoolBallPhysics || m_pObjectInfo->m_nCollisionSpecial == OB_COL_GRENADE)
    {
        if ((fStepDistSqr = m_vecMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep()) >= GetBoundRadius() * GetBoundRadius())
            nNumChecks = CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / GetBoundRadius());
    }
    else if (m_nPhysicalFlags.bDoorPhysics)
    {
        fStepDist = MAX(GetColModel().GetBoundBoxMax().x, GetColModel().GetBoundBoxMax().y);
        fStepDistSqr = MIN(GetColModel().GetBoundBoxMin().x, GetColModel().GetBoundBoxMin().y);
        if (fStepDist < -fStepDistSqr)
            fStepDist = fStepDistSqr;

        if ((fStepDist = CMaths::Abs(m_vecTurnSpeed.z * fStepDist)) > 0.1f)
            nNumChecks = CMaths::Ceil(fStepDist / 0.1f);
    }
    else if (m_nPhysicalFlags.bHangingPhysics)
    {
        CVector vecSpeed = Multiply3x3(GetMatrix(), GetColModel().GetBoundBoxMin());
        vecSpeed = GetSpeed(vecSpeed);
        if ((fStepDistSqr = vecSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep()) >= 0.0225f)
            nNumChecks = CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / 0.15f);
    }
    else if (ObjectCreatedBy != TEMP_OBJECT || m_nObjectFlags.bIsStealable)
    {
        if (m_pObjectInfo->m_nCollisionSpecial == OB_COL_LPOST)
        {
            CColModel& LampCol = CModelInfo::GetColModel(GetModelIndex());
            CVector vecTemp(0.0f, 0.0f, 0.0f);
            CVector vecTemp2 = vecTemp;
            vecTemp.z = LampCol.GetBoundBoxMax().z;
            vecTemp2.z = LampCol.GetBoundBoxMin().z;
            vecTemp = Multiply3x3(GetMatrix(), vecTemp);
            vecTemp2 = Multiply3x3(GetMatrix(), vecTemp2);
            vecTemp = GetSpeed(vecTemp);
            vecTemp2 = GetSpeed(vecTemp2);
            fStepDistSqr = MAX(vecTemp.MagnitudeSqr(), vecTemp2.MagnitudeSqr()) * CTimer::GetTimeStep() * CTimer::GetTimeStep();
            if (fStepDistSqr >= 0.09f)
                nNumChecks = CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / 0.3f);
        }
        else if (m_nObjectFlags.bIsStealable || m_pObjectInfo->m_nCollisionSpecial == OB_COL_SMALLBOX || m_pObjectInfo->m_nCollisionSpecial == OB_COL_FENCE)
        {
            CColModel& col = GetColModel();
            float fMinDimension = col.GetBoundBoxMax().x - col.GetBoundBoxMin().x;
            if (col.GetBoundBoxMax().y - col.GetBoundBoxMin().y < fMinDimension)
                fMinDimension = col.GetBoundBoxMax().y - col.GetBoundBoxMin().y;
            if (col.GetBoundBoxMax().z - col.GetBoundBoxMin().z < fMinDimension)
                fMinDimension = col.GetBoundBoxMax().z - col.GetBoundBoxMin().z;

            static const float TEST_STEALABLE_SPEED_LIMIT_MULT = 0.5f;
            fMinDimension *= TEST_STEALABLE_SPEED_LIMIT_MULT;

            if ((fStepDistSqr = m_vecMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep()) >= fMinDimension * fMinDimension)
                nNumChecks = CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / fMinDimension);
        }
        else
        {
            fStepDistSqr = m_vecMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep();
            if (fStepDistSqr >= 0.09f)
                nNumChecks = CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / 0.3f);
        }
    }

    return nNumChecks;
}

// optimisation: an attached object never goes static, but one that doesn't test the world itself (sa-mp's) is only put
// where what it's attached to is. there's nothing to process till it's hit or gets into water. its speed is kept as it is
// and doesn't move it
bool CObject::IsOnlyCarried() const
{
    if (!m_pAttachToEntity || !m_nPhysicalFlags.bDontProcessCollisionOurSelves || GetIsStatic())
        return false;
    if (m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bHangingPhysics || m_nPhysicalFlags.bPoolBallPhysics || m_nPhysicalFlags.bIsInWater ||
        (m_pAttachToEntity->GetIsPhysical() && ((CPhysical*)m_pAttachToEntity)->m_nPhysicalFlags.bIsInWater))
        return false;
    if (m_nPhysicalFlags.bCollidedThisFrame || GetHasContacted() || GetHasHitWall() || !GetIsInSafePosition() || m_nNoOfCollisionRecords || m_fDamageImpulseMagnitude != 0.0f ||
        m_nObjectFlags.bLandedOnMovingCol || m_nObjectFlags.bHasExploded)
        return false;
    if (m_vecMoveFriction.x != 0.0f || m_vecMoveFriction.y != 0.0f || m_vecMoveFriction.z != 0.0f || m_vecTurnFriction.x != 0.0f || m_vecTurnFriction.y != 0.0f ||
        m_vecTurnFriction.z != 0.0f)
        return false;
    // it may have an animation
    return !m_pRwObject || m_pRwObject->type != rw::Clump::ID;
}

void CObject::SetIsStatic(bool bIsStatic)
{
    CEntity::SetIsStatic(bIsStatic);

    if (!bIsStatic && m_nPhysicalFlags.bDoorPhysics && m_fOriginalAngle < OBJECT_ANGLE_SET_ABOVE)
        m_fOriginalAngle = GetHeading();

    m_nPhysicalFlags.bDoorHitEndStop = false;
}

void CObject::SetMatrixForTrainCrossing(CMatrix* pMatr, float Angle)
{
    CVector TempForward = CrossProduct(CVector(0.0f, 0.0f, 1.0f), pMatr->GetRight());
    CVector Forward = CVector(0.0f, 0.0f, 1.0f) * CMaths::Sin(Angle) + TempForward * CMaths::Cos(Angle);
    CVector TempUp = CrossProduct(pMatr->GetRight(), Forward);

    pMatr->xz = TempUp.x;
    pMatr->yz = TempUp.y;
    pMatr->zz = TempUp.z;
    pMatr->xy = Forward.x;
    pMatr->yy = Forward.y;
    pMatr->zy = Forward.z;
}

void CObject::ProcessTrainCrossingBehaviour()
{
    if (!((CTimer::m_FrameCounter + RandomSeed) & 16))
    {
        CTrain* pTrain = CTrain::FindNearestTrain(GetPosition(), true);

        m_nObjectFlags.bTrainNearby = false;
        if (pTrain)
        {
            if ((pTrain->GetPosition() - GetPosition()).Magnitude2D() < TRAINCROSSING_TRAIN_RANGE)
                m_nObjectFlags.bTrainNearby = true;
        }
    }

    if (GetModelIndex() == MODEL_TRAINCROSS1)
        return;

    float Angle = CMaths::ACos(GetMatrix().zz);

    if (m_nObjectFlags.bTrainNearby)
    {
        Angle = MAX(Angle - CTimer::GetTimeStep() * TRAINCROSSING_BARRIER_SPEED, 0.0f);
    }
    else
    {
        Angle = MIN(Angle + CTimer::GetTimeStep() * TRAINCROSSING_BARRIER_SPEED, TRAINCROSSING_BARRIER_OPEN_ANGLE);
    }

    SetMatrixForTrainCrossing(&GetMatrix(), Angle);
    UpdateRwMatrix();
    UpdateRwFrame();
}

void CObject::ObjectDamage(float fImpulse, CVector* colPos, CVector* colNormal, CEntity* pEntityResponsible, eWeaponType WeaponUsed)
{
    if (!GetUsesCollision())
        return;

    if (WeaponUsed == WEAPONTYPE_UNIDENTIFIED && pEntityResponsible && pEntityResponsible->GetIsTypeVehicle())
        WeaponUsed = WEAPONTYPE_RUNOVERBYCAR;

    if (!CanPhysicalBeDamaged(WeaponUsed, NULL))
        return;

    m_fHealth -= fImpulse * m_pObjectInfo->m_fCollisionDamageMultiplier;
    if (m_fHealth < 0.0f)
        m_fHealth = 0.0f;

    if (m_nCollisionDamageEffect == D_EFFECT_NONE)
        return;

    if (m_nPhysicalFlags.bOnlyDamagedByPlayer && pEntityResponsible != FindPlayerPed() && pEntityResponsible != FindPlayerVehicle())
    {
        return;
    }

    if (GetModelIndex() == MODEL_IMY_SHASH_WALL)
    {
        CPed* pPedResponsible;
        CVehicle* pVehicleResponsible = NULL;

        if (pEntityResponsible == NULL)
            return;

        if (pEntityResponsible->GetIsTypePed())
        {
            pPedResponsible = (CPed*)pEntityResponsible;
            if (pPedResponsible->m_nPedFlags.bInVehicle && pPedResponsible->m_pMyVehicle)
                pVehicleResponsible = pPedResponsible->m_pMyVehicle;
            else
                return;
        }
        else if (pEntityResponsible->GetIsTypeVehicle())
            pVehicleResponsible = (CVehicle*)pEntityResponsible;
        else
            return;

        if (pVehicleResponsible == NULL || pVehicleResponsible->GetModelIndex() != MODEL_SWATVAN)
            return;
    }

    if (pEntityResponsible && pEntityResponsible->GetModelIndex() == MODEL_FORKLIFT)
        return;

    LastDamagedWeaponType = WeaponUsed;

    bool nForceSwitch = false;
    int32 fxSystemHitType = 0;

    if (fImpulse * m_pObjectInfo->m_fCollisionDamageMultiplier > OBJECT_DAMAGE_IMPULSE || nForceSwitch || m_fHealth == 0.0f)
    {
        switch (m_nCollisionDamageEffect)
        {
            case D_EFFECT_BREAKABLE:
            case D_EFFECT_BREAKABLE_REMOVE:
            {
                rw::V3d vel = {m_pObjectInfo->m_breakVelX, m_pObjectInfo->m_breakVelY, m_pObjectInfo->m_breakVelZ};
                if (fImpulse * m_pObjectInfo->m_fCollisionDamageMultiplier > m_pObjectInfo->m_smashMult * OBJECT_DAMAGE_IMPULSE)
                    g_breakMan.Add(this, &vel, m_pObjectInfo->m_breakVelRand, BREAKSTYLE_SMASH);
                else
                    g_breakMan.Add(this, &vel, m_pObjectInfo->m_breakVelRand, BREAKSTYLE_GROUPS);

                m_nFlags.bIsVisible = false;
                m_nFlags.bUsesCollision = false;
                if (!GetIsStatic())
                    RemoveFromMovingList();
                m_nFlags.bIsStatic = true;
                SetIgnoresExplosions(true);
                m_vecMoveSpeed.x = 0.0f;
                m_vecMoveSpeed.y = 0.0f;
                m_vecMoveSpeed.z = 0.0f;
                m_vecTurnSpeed.x = 0.0f;
                m_vecTurnSpeed.y = 0.0f;
                m_vecTurnSpeed.z = 0.0f;
                m_nObjectFlags.bHasBeenShattered = true;

                DeleteRwObject();
                fxSystemHitType = 1;
                break;
            }
            case D_EFFECT_CHANGE_MODEL:
                if (!m_nFlags.bRenderDamaged)
                {
                    fxSystemHitType = 1;
                    DeleteRwObject();
                }
                m_nFlags.bRenderDamaged = true;
                break;
            case D_EFFECT_SMASH_COMPLETELY:
                m_nFlags.bIsVisible = false;
                m_nFlags.bUsesCollision = false;
                if (!GetIsStatic())
                    RemoveFromMovingList();
                m_nFlags.bIsStatic = true;
                SetIgnoresExplosions(true);
                m_vecMoveSpeed.x = 0.0f;
                m_vecMoveSpeed.y = 0.0f;
                m_vecMoveSpeed.z = 0.0f;
                m_vecTurnSpeed.x = 0.0f;
                m_vecTurnSpeed.y = 0.0f;
                m_vecTurnSpeed.z = 0.0f;
                DeleteRwObject();
                fxSystemHitType = 1;
                break;
            case D_EFFECT_CHANGE_THEN_SMASH:
                if (m_nFlags.bRenderDamaged)
                {
                    m_nFlags.bIsVisible = false;
                    m_nFlags.bUsesCollision = false;
                    if (!GetIsStatic())
                        RemoveFromMovingList();
                    m_nFlags.bIsStatic = true;
                    SetIgnoresExplosions(true);
                    m_vecMoveSpeed.x = 0.0f;
                    m_vecMoveSpeed.y = 0.0f;
                    m_vecMoveSpeed.z = 0.0f;
                    m_vecTurnSpeed.x = 0.0f;
                    m_vecTurnSpeed.y = 0.0f;
                    m_vecTurnSpeed.z = 0.0f;
                    DeleteRwObject();
                    fxSystemHitType = 1;
                }
                else
                {
                    DeleteRwObject();
                    m_nFlags.bRenderDamaged = true;
                }
                break;
        }

        if (!m_nFlags.bUsesCollision && !m_nFlags.bIsVisible)
            m_fHealth = 0.0f;
    }

    bool hasExploded = false;
    if (fxSystemHitType == 1)
    {
        if (TryToExplode())
            hasExploded = true;
        AudioEngine.ReportObjectDestruction(this);
        if (hasExploded)
            return;
    }

    if (m_pObjectInfo->m_fxMode > OBJECT_FX_NONE &&
        (m_pObjectInfo->m_fxMode == OBJECT_FX_ON_HIT_AND_DESTROY || (fxSystemHitType == 0 && m_pObjectInfo->m_fxMode == OBJECT_FX_ON_HIT && fImpulse > OBJECT_FX_HIT_IMPULSE) ||
         (fxSystemHitType == 1 && m_pObjectInfo->m_fxMode == OBJECT_FX_ON_DESTROY)))
    {
        FxSystem_c* pFxSys;
        if (m_pObjectInfo->m_fxOffset.x < OBJECT_FX_AT_HIT_POINT_BELOW)
        {
            if (colPos == NULL)
                return;

            rw::Matrix mat;
            g_fx.CreateMatFromVec(&mat, colPos, colNormal);
            pFxSys = g_fxMan.CreateFxSystem(m_pObjectInfo->m_pFxSysBP, &mat, NULL, false);
        }
        else
        {
            CVector fxPos;
            CMatrix objMat(GetMatrix());
            fxPos = Multiply3x3(objMat, CVector(m_pObjectInfo->m_fxOffset));
            fxPos += GetPosition();
            pFxSys = g_fxMan.CreateFxSystem(m_pObjectInfo->m_pFxSysBP, &fxPos, NULL, false);
        }

        if (pFxSys)
            pFxSys->PlayAndKill();
    }
}

bool CObject::TryToExplode()
{
    if (m_pObjectInfo->m_causesExplosion && !m_nObjectFlags.bHasExploded)
    {
        m_nObjectFlags.bHasExploded = true;
        Explode();
        return true;
    }

    return false;
}

void CObject::Explode()
{
    CVector Coors;
    Coors = GetPosition();
    Coors.z += 0.5f;
    CExplosion::AddExplosion(this, FindPlayerPed(), EXP_TYPE_OBJECT, Coors, 100, true, -1.0f, false);

    if (m_nCollisionDamageEffect == D_EFFECT_BREAKABLE_REMOVE || m_nCollisionDamageEffect == D_EFFECT_BREAKABLE)
    {
        Coors.z -= 1.0f;
        CVector vecUp(0.0f, 0.0f, 1.0f);
        ObjectDamage(10000.0f, &Coors, &vecUp, this, WEAPONTYPE_EXPLOSION);
    }
    else if (!m_nPhysicalFlags.bInfiniteMass)
    {
        m_vecMoveSpeed.z += 0.5f;
        m_vecMoveSpeed.x += ((CGeneral::GetRandomNumber() & 255) - 128) * 0.0002f;
        m_vecMoveSpeed.y += ((CGeneral::GetRandomNumber() & 255) - 128) * 0.0002f;

        if (GetIsStatic())
        {
            SetIsStatic(false);
            AddToMovingList();
        }
    }

    if (m_pObjectInfo->m_fxMode == OBJECT_FX_ON_DESTROY)
    {
        FxSystem_c* pFxSys;
        CVector fxPos;
        CMatrix objMat(GetMatrix());
        fxPos = Multiply3x3(objMat, CVector(m_pObjectInfo->m_fxOffset));
        fxPos += GetPosition();

        pFxSys = g_fxMan.CreateFxSystem(m_pObjectInfo->m_pFxSysBP, &fxPos, NULL, false);
        if (pFxSys)
            pFxSys->PlayAndKill();
    }
}

void CObject::ObjectFireDamage(float Amount, CEntity* pEntityResponsible)
{
    if (GetModelIndex() == MODEL_GRASSPLANT || GetModelIndex() == MODEL_GRASSHOUSE)
    {
        m_fHealth -= Amount;
        if (m_fHealth < 0.0f)
            m_fHealth = 0.0f;

        if (m_nCollisionDamageEffect)
        {
            if (m_nPhysicalFlags.bOnlyDamagedByPlayer && pEntityResponsible != FindPlayerPed() && pEntityResponsible != FindPlayerVehicle())
            {
                return;
            }

            if (GetModelIndex() == MODEL_GRASSPLANT)
            {
                m_burnTimer = CTimer::GetTimeInMilliseconds() + OBJECT_BURN_TIME;
                m_burnMult = 1.0f - m_fHealth / 2000.0f;
            }

            if (m_fHealth == 0.0f)
            {
                m_burnTimer = 0;

                switch (m_nCollisionDamageEffect)
                {
                    case D_EFFECT_CHANGE_MODEL:
                        if (!m_nFlags.bRenderDamaged)
                        {
                            m_nFlags.bRenderDamaged = true;
                            DeleteRwObject();
                            CVector TempCoors = GetPosition();
                            CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpShadowHeliTex, &TempCoors, 3.0f, 0.0f, 0.0f, -3.0f, 200, 0, 0, 0, 10.0f, 30000, 1.0f);
                        }
                        break;
                    case D_EFFECT_BREAKABLE:
                    case D_EFFECT_BREAKABLE_REMOVE:
                    {
                        if (!m_nObjectFlags.bHasBeenShattered)
                            AudioEngine.ReportObjectDestruction(this);

                        rw::V3d vel = {m_pObjectInfo->m_breakVelX, m_pObjectInfo->m_breakVelY, m_pObjectInfo->m_breakVelZ};
                        g_breakMan.Add(this, &vel, m_pObjectInfo->m_breakVelRand, BREAKSTYLE_SMASH);

                        m_nFlags.bUsesCollision = false;
                        m_nFlags.bIsVisible = false;
                        if (!GetIsStatic())
                            RemoveFromMovingList();
                        m_nFlags.bIsStatic = true;
                        SetIgnoresExplosions(true);
                        m_vecMoveSpeed.x = 0.0f;
                        m_vecMoveSpeed.y = 0.0f;
                        m_vecMoveSpeed.z = 0.0f;
                        m_vecTurnSpeed.x = 0.0f;
                        m_vecTurnSpeed.y = 0.0f;
                        m_vecTurnSpeed.z = 0.0f;
                        m_nObjectFlags.bHasBeenShattered = true;

                        DeleteRwObject();
                        break;
                    }
                }
            }
        }
    }
}

void CObject::RefModelInfo(int32 nModelIdx)
{
    m_nParentModelIndex = nModelIdx;
    CModelInfo::GetModelInfo(nModelIdx)->AddRef();
}

void CObject::SetRemapTexture(rw::Texture* pTexture, int32 txdIndex)
{
    m_pRemapTexture = pTexture;
    m_remapTxdIndex = txdIndex;
    if (txdIndex != -1)
        CTxdStore::AddRef(txdIndex);
}

void CObject::ReloadRemapTexture()
{
    rw::TexDictionary* pTxd = m_remapTxdIndex != -1 ? CTxdStore::GetTxd(m_remapTxdIndex) : NULL;
    m_pRemapTexture = pTxd ? GetFirstTexture(pTxd) : NULL;
}

void CObject::Teleport(CVector NewCoors, bool bClearOrientation)
{
    CWorld::Remove(this);
    SetPosition(NewCoors);
    UpdateRwMatrix();
    UpdateRwFrame();
    CWorld::Add(this);
}

// frees up to num temp objects, the visible ones only when forced, and counts the temp objects it went over
static int32 FreeUpTempObjects(int32 num, bool bForce, int32& numProcessed)
{
    CObjectPool& pObjPool = CPools::GetObjectPool();
    int32 numFreed = 0;
    numProcessed = 0;

    for (int32 i = pObjPool.GetSize() - 1; i >= 0 && numFreed < num; i--)
    {
        CObject* pObj = pObjPool.GetSlot(i);
        if (pObj && pObj->ObjectCreatedBy == TEMP_OBJECT)
        {
            numProcessed++;
            if (bForce || !pObj->IsVisible())
            {
                CWorld::Remove(pObj);
                delete pObj;
                numFreed++;
            }
        }
    }
    return numFreed;
}

void CObject::TryToFreeUpTempObjects(int32 num)
{
    int32 numProcessed;
    int32 numFreed = FreeUpTempObjects(num, false, numProcessed);

    // silentpatch: with the visible ones too if that wasn't enough, a full pool of them (vending machine cans) crashed
    if (numFreed < num)
        FreeUpTempObjects(CMaths::Min(numProcessed, num - numFreed), true, numProcessed);
}

void CObject::DeleteAllTempObjectsInArea(CVector Centre, float Radius)
{
    CObject* pObj;
    CObjectPool& pObjPool = CPools::GetObjectPool();
    int32 nPoolSize = pObjPool.GetSize();
    float DistSqr;

    for (int32 i = 0; i < nPoolSize; i++)
    {
        pObj = pObjPool.GetSlot(i);
        if (pObj)
        {
            if (pObj->ObjectCreatedBy == TEMP_OBJECT)
            {
                DistSqr = (Centre.x - pObj->GetPosition().x) * (Centre.x - pObj->GetPosition().x) + (Centre.y - pObj->GetPosition().y) * (Centre.y - pObj->GetPosition().y) +
                          (Centre.z - pObj->GetPosition().z) * (Centre.z - pObj->GetPosition().z);
                if (DistSqr < Radius * Radius)
                {
                    CWorld::Remove(pObj);
                    delete pObj;
                }
            }
        }
    }
}

void CObject::AddToControlCodeList()
{
    m_pControlListNode = new CPtrNodeDoubleLink(this);
    m_pControlListNode->Add(CWorld::GetObjectsWithControlCodePtrList());
}

void CObject::RemoveFromControlCodeList()
{
    if (m_pControlListNode)
    {
        m_pControlListNode->Remove(CWorld::GetObjectsWithControlCodePtrList());
        delete m_pControlListNode;
        m_pControlListNode = NULL;
    }
}

void CObject::ResetDoorAngle()
{
    if (!m_nPhysicalFlags.bDoorPhysics || m_fOriginalAngle <= OBJECT_ANGLE_SET_ABOVE)
        return;

    SetHeading(m_fOriginalAngle);
    SetIsStatic(true);
    m_vecMoveFriction = m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecTurnFriction = m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
    UpdateRwMatrix();
    UpdateRwFrame();
}

void CObject::LockDoor()
{
    m_nPhysicalFlags.bInfiniteMass = true;
    m_nPhysicalFlags.bInfiniteMassFixed = true;
    m_nObjectFlags.bDoorOpenedEnough = false;
    ResetDoorAngle();
}

bool IsObjectPointerValid_NotInWorld(CObject* pObject);

bool IsObjectPointerValid(CObject* pObject)
{
    if (!IsObjectPointerValid_NotInWorld(pObject))
        return false;

    if (!pObject->m_nFlags.bIsBIGBuilding)
        return pObject->m_listEntryInfo.GetHeadPtr();

    return true;
}

bool IsObjectPointerValid_NotInWorld(CObject* pObject)
{
    return CPools::GetObjectPool().IsValidPtr(pObject);
}

void CObject::CleanUpThisObject(CObject* pObj)
{
    if (pObj)
    {
        if (pObj->ObjectCreatedBy == MISSION_OBJECT || pObj->ObjectCreatedBy == MISSION_BRAIN_OBJECT)
        {
            pObj->ObjectCreatedBy = TEMP_OBJECT;
            pObj->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 20000000;            // about five and a half hours
            pObj->m_nParentModelIndex = -1;
            pObj->m_nObjectFlags.bParentIsACar = FALSE;
            nNoTempObjects++;
        }
    }
}

void CObject::SetObjectTargettable(bool bTargettable)
{
    m_nObjectFlags.bCanBeTargettedByPlayer = bTargettable;
}

// objects with ropes are cranes, the rope's id is the object
float CObject::GetRopeHeight()
{
    int32 RopeIndex = CRopes::FindRope((uintptr_t)this);
    return RopeIndex >= 0 ? CRopes::aRopes[RopeIndex].m_fWinchHeight : 0.0f;
}

void CObject::SetRopeHeight(float Val)
{
    int32 RopeIndex = CRopes::FindRope((uintptr_t)this);
    if (RopeIndex >= 0)
        CRopes::aRopes[RopeIndex].m_fWinchHeight = Val;
}

CPhysical* CObject::GetObjectCarriedWithRope()
{
    int32 RopeIndex = CRopes::FindRope((uintptr_t)this);
    return RopeIndex >= 0 ? CRopes::aRopes[RopeIndex].m_pWinchCarriedObject : NULL;
}

void CObject::ReleaseObjectCarriedWithRope()
{
    int32 RopeIndex = CRopes::FindRope((uintptr_t)this);
    if (RopeIndex >= 0)
        CRopes::aRopes[RopeIndex].ReleasePickedUpObject();
}
