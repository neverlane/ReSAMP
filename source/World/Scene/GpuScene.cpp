#include "GpuScene.h"

#include "../../Collision/ColModel.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/AtomicModelInfo.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Peds/PlayerPed.h"
#include "../../Renderer/Draw.h"
#include "../../Renderer/Pipes/CustomPipelinesCommon.h"
#include "../../Renderer/RwStuff/Lights.h"
#include "../../Renderer/RwStuff/Setup.h"
#include "../../Vehicles/Vehicle.h"
#include "../Buildings/Building.h"
#include "../Camera/Camera.h"
#include "../Entity/Entity.h"
#include "../Entity/Physical.h"
#include "../Objects/Dummy.h"
#include "../Objects/Object.h"
#include "../Objects/ObjectMaterial.h"
#include "../Pools.h"
#include "FrameView.h"
#include "Occlusion.h"
#include "PointLights.h"
#include "PostEffects.h"
#include "Renderer.h"

#include <tracy/Tracy.hpp>

#include <string.h>

extern thread_local int32 NumExtraDirLightsInWorld;

#define GPU_SCENE_MAX_CANDIDATES rw::vk::SCENE_CANDIDATES
#define GPU_SCENE_LIGHT_CACHE 64
static const float GPU_SCENE_BASE_LIGHTING = 0.05f;
// what the gpu saw in its last dispatches is what's on screen, a new candidate is until it can tell
#define GPU_SCENE_SEEN_DISPATCHES 2
#define GPU_SCENE_NEW_FRAMES 6
// how often a model's atomic is checked again, its materials and textures
#define GPU_SCENE_MODEL_CHECK_FRAMES 8
// an object's frame is checked every few frames too, in case it changed without its matrix
#define GPU_SCENE_OBJECT_CHECK_FRAMES 64

// the tests' slots: the peds', vehicles' and objects' are the pools', the buildings and dummies share the rest, two in
// one slot aren't culled
#define GPU_TEST_SHARED_SLOTS 1024
#define GPU_TEST_SLOTS (NUM_PEDS + NUM_VEHICLES + NUM_OBJECTS + GPU_TEST_SHARED_SLOTS)
static_assert(GPU_TEST_SLOTS <= rw::vk::SCENE_TESTS, "too few test slots");
// this many of the last dispatches have to find it hidden
#define GPU_TEST_HIDDEN_DISPATCHES 3
// the last dispatches' spheres kept, more than the frames an answer takes
#define GPU_TEST_HISTORY 8
// ms, an older answer isn't used
#define GPU_TEST_MAX_AGE 300
// on what moves, besides what the move in the answer's delay takes
static const float GPU_TEST_MARGIN = 0.25f;
// the camera's move shifts what's far behind an occluder this near by more than the move
static const float GPU_TEST_NEAR_OCCLUDER = 5.0f;

// keep in sync with shaders/vk/gpuscene.comp's Params
struct tGpuSceneParams
{
    float mainRows[12];
    float mirrorRows[12];
    float frustum[4];
    float frustum2[4];
    float clip[4];
    float viewProj[16];
    float depthCam[4];
    float pixelToNdc[4];
    int32 rect[4];
    uint32 depth[4];
    uint32 sets[4];
};

enum
{
    GPU_LIGHTS_WORLD,
    GPU_LIGHTS_OBJECT,
};

struct tGpuSlot
{
    float rows[12];
    int32 model;
    uint32 flags;
    uint32 boundsGen;
    // the entity's position when the rows were set
    float pos[3];
    // the frames it's been a candidate since
    uint32 firstFrame;
    uint32 lastFrame;
    // its lights' multiplier when it was last seen, below 0 if never
    float fLightMult;
    // the model with the server's materials, the frame it was checked in
    rw::vk::BatchCache* pOwnCache;
    int32 ownModel;
    uint32 ownFrame;
    uint8 group;
    uint8 lights;
};

struct tGpuCandidate
{
    CEntity* pEntity;
    int32 slot;
    uint8 group;
    uint8 lights;
    bool bSeen;
};

struct tGpuModel
{
    const rw::Geometry* pGeometry;
    const rw::ObjPipeline* pPipeline;
    uint32 frame;
    uint32 checkFrame;
    int32 model;
    // what the model index is, checked with its atomic
    // it's drawn by the time or its own way
    bool bSpecial;
    bool bGlass;
    bool bRoad;
};

struct tGpuTestSphere
{
    CVector vecCentre;
    float fRadius;
};

struct tGpuTestSlot
{
    // the pool's handle, another entity in the slot has another one
    int32 ref;
    // the frame it was last tested in, the dispatches it was in one after the other since the first
    uint32 frame;
    uint32 firstDispatch;
    uint32 lastDispatch;
    // the answer's, once a frame
    uint32 hiddenFrame;
    bool bHidden;
    // the frame's, then the last dispatches'
    tGpuTestSphere sphere;
    tGpuTestSphere aSpheres[GPU_TEST_HISTORY];
};

struct tGpuTestDispatch
{
    uint32 number;
    uint32 time;
    // the depth's it was made with
    CVector vecCamera;
};

static bool s_bEnabled;
static uint32 s_nFrame = 1;
static tGpuSlot* s_aSlots;
static tGpuModel* s_aModels;
static tGpuCandidate* s_aCandidates;
static uint32* s_aPairs;
static int32* s_aPairCandidates;
static int32 s_nCandidates;
static tGpuSceneParams s_params;

static tGpuTestSlot* s_aTestSlots;
static rw::vk::SceneTest s_aTests[GPU_TEST_SLOTS];
static int32 s_nTests;
static tGpuTestDispatch s_aTestDispatches[GPU_TEST_HISTORY];
static uint32 s_nLastTestDispatch;
// the frame's answer, the last dispatch the gpu finished. NULL if there's none to go by
static const uint32* s_pTestFeedback;
static uint32 s_nTestDone;
static float s_fTestCameraMove;
// seconds
static float s_fTestDelay;
// metres a second
static float s_fCameraSpeed;

// the x, y and z rows, as rw::V3d::transformPoints applies it
static void SetRows(float* pRows, const rw::Matrix* m)
{
    pRows[0] = m->right.x;
    pRows[1] = m->up.x;
    pRows[2] = m->at.x;
    pRows[3] = m->pos.x;
    pRows[4] = m->right.y;
    pRows[5] = m->up.y;
    pRows[6] = m->at.y;
    pRows[7] = m->pos.y;
    pRows[8] = m->right.z;
    pRows[9] = m->up.z;
    pRows[10] = m->at.z;
    pRows[11] = m->pos.z;
}

static bool IsMatrixAtRows(const CMatrix& m, const float* pRows)
{
    const CVector& r = m.GetRight();
    const CVector& f = m.GetForward();
    const CVector& u = m.GetUp();
    const CVector& p = m.GetTranslate();
    return pRows[0] == r.x && pRows[1] == f.x && pRows[2] == u.x && pRows[3] == p.x && pRows[4] == r.y && pRows[5] == f.y && pRows[6] == u.y && pRows[7] == p.y &&
           pRows[8] == r.z && pRows[9] == f.z && pRows[10] == u.z && pRows[11] == p.z;
}

static void Fallback(const tGpuCandidate* c)
{
    CRenderer::AddGpuFallback(c->pEntity, c->group == GPU_SCENE_LODS);
}

// how much more than the camera's move what's behind something gets into view by
static float GetCameraReach(const CVector& vecCentre)
{
    float fDist = (vecCentre - TheCamera.GetPosition()).Magnitude();
    return MAX(fDist / GPU_TEST_NEAR_OCCLUDER - 1.0f, 1.0f);
}

// NULL if it isn't in the pools
static tGpuTestSlot* GetTestSlot(CEntity* pEntity, int32* pRef)
{
    int32 slot;
    switch (pEntity->GetType())
    {
        case ENTITY_TYPE_PED:
            *pRef = CPools::GetPedPool().GetIndex((CPed*)pEntity);
            slot = CPools::GetPedPool().GetJustIndex((CPed*)pEntity);
            break;
        case ENTITY_TYPE_VEHICLE:
            *pRef = CPools::GetVehiclePool().GetIndex((CVehicle*)pEntity);
            slot = NUM_PEDS + CPools::GetVehiclePool().GetJustIndex((CVehicle*)pEntity);
            break;
        case ENTITY_TYPE_OBJECT:
            *pRef = CPools::GetObjectPool().GetIndex((CObject*)pEntity);
            slot = NUM_PEDS + NUM_VEHICLES + CPools::GetObjectPool().GetJustIndex((CObject*)pEntity);
            break;
        case ENTITY_TYPE_BUILDING:
            *pRef = CPools::GetBuildingPool().GetIndex((CBuilding*)pEntity);
            slot = NUM_PEDS + NUM_VEHICLES + NUM_OBJECTS + CPools::GetBuildingPool().GetJustIndex((CBuilding*)pEntity) % GPU_TEST_SHARED_SLOTS;
            break;
        case ENTITY_TYPE_DUMMY:
            *pRef = ~CPools::GetDummyPool().GetIndex((CDummy*)pEntity);
            slot = NUM_PEDS + NUM_VEHICLES + NUM_OBJECTS + CPools::GetDummyPool().GetJustIndex((CDummy*)pEntity) % GPU_TEST_SHARED_SLOTS;
            break;
        default:
            return NULL;
    }
    return &s_aTestSlots[slot];
}

// whether the model's box is around all of it: a sphere that's much bigger is around more than the collision
static bool IsBoxWhole(const CBoundingBox& bounds)
{
    const CVector vecCentre = (bounds.GetBoundBoxMin() + bounds.GetBoundBoxMax()) * 0.5f;
    const float fSphereReach = (bounds.GetBoundOffset() - vecCentre).Magnitude() + bounds.GetBoundRadius();
    return fSphereReach <= (bounds.GetBoundBoxMax() - vecCentre).Magnitude() * 1.1f + 0.5f;
}

static void SetTestAxis(float* pAxis, const CVector& vecAxis, float fHalf)
{
    pAxis[0] = vecAxis.x;
    pAxis[1] = vecAxis.y;
    pAxis[2] = vecAxis.z;
    pAxis[3] = fHalf;
}

static void BeginTests()
{
    static CVector vecLastCamera;
    static uint32 nLastTime;
    const CVector& vecCamera = TheCamera.GetPosition();
    uint32 now = CTimer::GetTimeInMilliseconds();
    if (now != nLastTime)
    {
        // it slows down gradually, the frames' times are whole ms
        s_fCameraSpeed = MAX((vecCamera - vecLastCamera).Magnitude() * 1000.0f / (float)(now - nLastTime), s_fCameraSpeed * 0.9f);
        vecLastCamera = vecCamera;
        nLastTime = now;
    }

    s_nTests = 0;
    s_pTestFeedback = NULL;
    if (!s_bEnabled || TheCamera.m_bMirrorActive)
        return;
    const uint32* pFeedback = rw::vk::sceneFeedback(&s_nTestDone);
    const tGpuTestDispatch* pDispatch = &s_aTestDispatches[s_nTestDone % GPU_TEST_HISTORY];
    if (!pFeedback || s_nTestDone == 0 || pDispatch->number != s_nTestDone || now - pDispatch->time > GPU_TEST_MAX_AGE)
        return;
    s_pTestFeedback = pFeedback;
    s_fTestDelay = MAX((now - pDispatch->time) / 1000.0f, s_fTestDelay * 0.98f);
    s_fTestCameraMove = (vecCamera - pDispatch->vecCamera).Magnitude();
}

static void EndTests(uint32 dispatch)
{
    if (dispatch == 0)
        return;
    tGpuTestDispatch* pDispatch = &s_aTestDispatches[dispatch % GPU_TEST_HISTORY];
    pDispatch->number = dispatch;
    pDispatch->time = g_view.time;
    pDispatch->vecCamera = s_params.clip[3] != 0.0f ? CVector(s_params.depthCam[0], s_params.depthCam[1], s_params.depthCam[2]) : g_view.GetCamPosition();
    for (int32 i = 0; i < s_nTests; i++)
    {
        tGpuTestSlot* pSlot = &s_aTestSlots[s_aTests[i].slot];
        if (pSlot->frame + 1 != s_nFrame || pSlot->lastDispatch + 1 != dispatch)
            pSlot->firstDispatch = dispatch;
        pSlot->frame = s_nFrame;
        pSlot->lastDispatch = dispatch;
        pSlot->aSpheres[dispatch % GPU_TEST_HISTORY] = pSlot->sphere;
    }
    s_nLastTestDispatch = dispatch;
}

void CGpuScene::AddTest(CEntity* pEntity)
{
    if (!s_bEnabled || s_nTests >= GPU_TEST_SLOTS)
        return;
    int32 ref;
    tGpuTestSlot* pSlot = GetTestSlot(pEntity, &ref);
    if (!pSlot)
        return;
    if (pSlot->ref != ref)
    {
        *pSlot = tGpuTestSlot();
        pSlot->ref = ref;
    }
    CVector vecCentre;
    float fRadius;
    pEntity->GetBoundSphere(vecCentre, fRadius);
    pSlot->sphere.vecCentre = vecCentre;
    // a bit more for the frame that's shown and for what speeds up
    const float fDelay = s_fTestDelay * 1.5f;
    float fMargin = s_fCameraSpeed * GetCameraReach(vecCentre) * fDelay;
    if (pEntity->GetIsPhysical())
    {
        // what's attached moves with what it's on. move speed is per 50 fps frame
        CPhysical* pMoving = (CPhysical*)pEntity;
        if (pMoving->m_pAttachToEntity && pMoving->m_pAttachToEntity->GetIsPhysical())
            pMoving = (CPhysical*)pMoving->m_pAttachToEntity;
        fMargin += GPU_TEST_MARGIN + pMoving->GetMoveSpeed().Magnitude() * 50.0f * fDelay;
    }
    pSlot->sphere.fRadius = fRadius + fMargin;
    rw::vk::SceneTest* pTest = &s_aTests[s_nTests++];
    pTest->slot = (uint32)(pSlot - s_aTestSlots);
    // the walls and roofs are big and flat, a sphere sticks out of what they're behind. they don't turn
    const CBoundingBox& bounds = CModelInfo::GetBoundingBox(pEntity->GetModelIndex());
    pTest->box = pEntity->GetIsTypeBuilding() && IsBoxWhole(bounds);
    pTest->sphere[3] = pTest->box ? fMargin : fRadius + fMargin;
    if (pTest->box)
    {
        const CVector vecHalf = (bounds.GetBoundBoxMax() - bounds.GetBoundBoxMin()) * 0.5f;
        vecCentre = pEntity->TransformIntoWorldSpace((bounds.GetBoundBoxMin() + bounds.GetBoundBoxMax()) * 0.5f);
        SetTestAxis(pTest->axes[0], pEntity->GetRight(), vecHalf.x);
        SetTestAxis(pTest->axes[1], pEntity->GetForward(), vecHalf.y);
        SetTestAxis(pTest->axes[2], pEntity->GetUp(), vecHalf.z);
    }
    pTest->sphere[0] = vecCentre.x;
    pTest->sphere[1] = vecCentre.y;
    pTest->sphere[2] = vecCentre.z;
}

bool CGpuScene::IsTestHidden(CEntity* pEntity)
{
    if (!s_pTestFeedback)
        return false;
    int32 ref;
    tGpuTestSlot* pSlot = GetTestSlot(pEntity, &ref);
    if (!pSlot || pSlot->ref != ref)
        return false;
    if (pSlot->hiddenFrame == s_nFrame)
        return pSlot->bHidden;
    pSlot->hiddenFrame = s_nFrame;
    pSlot->bHidden = false;
    // it was in the last dispatch and in enough of those that are done
    if (pSlot->lastDispatch != s_nLastTestDispatch || pSlot->firstDispatch + GPU_TEST_HIDDEN_DISPATCHES > s_nTestDone + 1)
        return false;
    if (s_pTestFeedback[rw::vk::SCENE_INSTANCES + (pSlot - s_aTestSlots)] + GPU_TEST_HIDDEN_DISPATCHES > s_nTestDone)
        return false;
    // what moved out of the sphere that was tested isn't known to be hidden
    const tGpuTestSphere* pSphere = &pSlot->aSpheres[s_nTestDone % GPU_TEST_HISTORY];
    CVector vecCentre;
    float fRadius;
    pEntity->GetBoundSphere(vecCentre, fRadius);
    pSlot->bHidden = (vecCentre - pSphere->vecCentre).Magnitude() + fRadius + s_fTestCameraMove * GetCameraReach(vecCentre) <= pSphere->fRadius;
    return pSlot->bHidden;
}

void CGpuScene::BeginScan()
{
    s_nCandidates = 0;
    if (++s_nFrame == 0)
        s_nFrame = 1;
    // night and heat vision light all differently
    s_bEnabled = !CPostEffects::IsVisionFXActive() && CustomPipeSceneBegin();
    if (s_bEnabled && !s_aSlots)
    {
        s_aSlots = new tGpuSlot[rw::vk::SCENE_INSTANCES];
        s_aModels = new tGpuModel[NUM_MODEL_INFOS]();
        s_aCandidates = new tGpuCandidate[GPU_SCENE_MAX_CANDIDATES];
        s_aPairs = new uint32[GPU_SCENE_MAX_CANDIDATES * 2];
        s_aPairCandidates = new int32[GPU_SCENE_MAX_CANDIDATES];
        s_aTestSlots = new tGpuTestSlot[GPU_TEST_SLOTS]();
    }
    BeginTests();
}

void CGpuScene::EndScan()
{
    if (!s_bEnabled)
        return;
    tGpuSceneParams& p = s_params;
    memset(&p, 0, sizeof(p));
    SetRows(p.mainRows, (const rw::Matrix*)&TheCamera.GetInverseMatrix());
    SetRows(p.mirrorRows, (const rw::Matrix*)&TheCamera.GetMirrorInverseMatrix());
    p.frustum[0] = TheCamera.GetLeftFrustumNormal().x;
    p.frustum[1] = TheCamera.GetLeftFrustumNormal().y;
    p.frustum[2] = TheCamera.GetRightFrustumNormal().x;
    p.frustum[3] = TheCamera.GetRightFrustumNormal().y;
    p.frustum2[0] = TheCamera.GetBottomFrustumNormal().y;
    p.frustum2[1] = TheCamera.GetBottomFrustumNormal().z;
    p.frustum2[2] = TheCamera.GetTopFrustumNormal().y;
    p.frustum2[3] = TheCamera.GetTopFrustumNormal().z;
    p.clip[0] = CDraw::GetNearClipZ();
    p.clip[1] = CDraw::GetFarClipZ();
    p.clip[2] = TheCamera.m_bMirrorActive ? 1.0f : 0.0f;

    // the depth the gpu has made by the time it gets to the dispatch
    uint64 address;
    float margin;
    const rw::vk::OcclusionDepth* pDepth = COcclusion::GetDepth(&address, &margin);
    if (pDepth)
    {
        p.depth[0] = (uint32)address;
        p.depth[1] = (uint32)(address >> 32);
        memcpy(p.viewProj, pDepth->viewProj, sizeof(p.viewProj));
        p.depthCam[0] = pDepth->camPos.x;
        p.depthCam[1] = pDepth->camPos.y;
        p.depthCam[2] = pDepth->camPos.z;
        p.depthCam[3] = margin;
        memcpy(p.pixelToNdc, pDepth->pixelToNdc, sizeof(p.pixelToNdc));
        memcpy(p.rect, pDepth->rect, sizeof(p.rect));
        p.clip[3] = 1.0f;
    }
}

static int32 GetOwnModel(tGpuSlot* pSlot, CObject* pObject)
{
    // optimisation: checked every few frames as the others
    if (s_nFrame - pSlot->ownFrame < GPU_SCENE_MODEL_CHECK_FRAMES)
    {
        if (pSlot->ownModel < 0 || rw::vk::sceneKeepModel(pSlot->ownModel) >= 0)
            return pSlot->ownModel;
    }
    pSlot->ownFrame = s_nFrame;
    pSlot->ownModel = -1;
    if (ObjectMaterialRenderBegin(pObject))
    {
        pSlot->ownModel = CustomPipeSceneModel((rw::Atomic*)pObject->GetRwObject(), &pSlot->pOwnCache);
        ObjectMaterialRenderEnd(pObject);
    }
    return pSlot->ownModel;
}

bool CGpuScene::IsCandidate(CEntity* pEntity)
{
    if (!s_bEnabled)
        return false;
    rw::Object* pObject = (rw::Object*)pEntity->GetRwObject();
    if (!pObject || pObject->type != rw::Atomic::ID)
        return false;
    if (pEntity->m_nFlags.bDrawLast || pEntity->m_nFlags.bUnderwater || pEntity->m_nFlags.bHasPreRenderEffects || pEntity->m_nFlags.bHasRoadsignText)
        return false;

    // what RenderOneNonRoad draws with the world's lights or CObject::SetupLighting's, as it is
    uint8 lights = GPU_LIGHTS_WORLD;
    bool bMaterials = false;
    if (pEntity->GetIsTypeBuilding())
    {
        if (pEntity->m_nFlags.bLightObject)
            return false;
    }
    else if (pEntity->GetIsTypeObject())
    {
        CObject* pObj = (CObject*)pEntity;
        if (pObj->m_pAttachToEntity || pObj->m_nPhysicalFlags.bRenderScorched || pObj->m_nObjectFlags.bDoPreRenderButDontRender || pObj->ObjectCreatedBy == TEMP_OBJECT)
            return false;
        bMaterials = ObjectHasMaterials(pObj);
        if (pEntity->m_nFlags.bLightObject)
            lights = GPU_LIGHTS_OBJECT;
    }
    else
        return false;

    const int32 mi = pEntity->GetModelIndex();
    CBaseModelInfo* pModelInfo = CModelInfo::GetModelInfo(mi);
    if (pModelInfo->GetAlpha() != 255)
        return false;
    rw::Atomic* pAtomic = (rw::Atomic*)pObject;
    // optimisation: once a frame for a model, its entities share the geometry
    tGpuModel* pModel = &s_aModels[mi];
    const bool bSame = pModel->pGeometry == pAtomic->geometry && pModel->pPipeline == pAtomic->pipeline;
    if (pModel->frame != s_nFrame || !bSame)
    {
        // optimisation: its atomic's checked every few frames, the handle's kept for the dispatch in between
        int32 model = -1;
        bool bChecked = false;
        if (bSame && s_nFrame - pModel->checkFrame < GPU_SCENE_MODEL_CHECK_FRAMES)
        {
            bChecked = pModel->model < 0;
            if (!bChecked)
            {
                model = rw::vk::sceneKeepModel(pModel->model);
                bChecked = model >= 0;
            }
        }
        if (!bChecked)
        {
            CAtomicModelInfo* pAtomicInfo = pModelInfo->AsAtomicModelInfoPtr();
            const bool bTime = pModelInfo->GetModelType() == MI_TYPE_TIME;
            pModel->bGlass = pAtomicInfo && (pAtomicInfo->GetIsCodeGlass() || pAtomicInfo->GetIsArtistGlass());
            pModel->bRoad = pAtomicInfo && pAtomicInfo->GetWetRoadReflection();
            pModel->bSpecial = bTime || mi == MODEL_JELLYFISH || mi == MODEL_JELLYFISH01;
            model = pModel->bSpecial ? -1 : CustomPipeSceneModel(pAtomic);
            pModel->pGeometry = pAtomic->geometry;
            pModel->pPipeline = pAtomic->pipeline;
            pModel->checkFrame = s_nFrame;
        }
        pModel->model = model;
        pModel->frame = s_nFrame;
    }
    if (bMaterials ? pModel->bSpecial : pModel->model < 0)
        return false;
    if (pModel->bGlass && pEntity->GetIsTypeObject())
        return false;

    // the lists AddEntityToRenderList and RenderRoads would put it in
    uint8 group = GPU_SCENE_MAIN;
    if (pEntity->GetNumLodChildren() > 0)
        group = GPU_SCENE_LODS;
    else if (pEntity->GetIsTypeBuilding() && pModel->bRoad)
        group = GPU_SCENE_ROADS;
    const uint32 flags = (pEntity->m_nFlags.bBackfaceCulled ? 0 : rw::vk::SCENE_CULL_NONE) | (uint32)group << rw::vk::SCENE_GROUP_SHIFT;

    int32 slot = pEntity->m_gpuSlot;
    if (slot < 0)
    {
        slot = rw::vk::sceneNewInstance();
        if (slot < 0)
            return false;
        pEntity->m_gpuSlot = slot;
        s_aSlots[slot].model = -1;
        s_aSlots[slot].lastFrame = 0;
        s_aSlots[slot].fLightMult = -1.0f;
        s_aSlots[slot].pOwnCache = NULL;
        s_aSlots[slot].ownFrame = s_nFrame - GPU_SCENE_MODEL_CHECK_FRAMES;
    }
    tGpuSlot* pSlot = &s_aSlots[slot];
    const bool bNew = pSlot->model < 0;
    const int32 model = bMaterials ? GetOwnModel(pSlot, (CObject*)pEntity) : pModel->model;
    if (model < 0)
        return false;

    // optimisation: a building doesn't turn, its position tells if it moved. an unscaled object's frame is its matrix,
    // the matrix it was set to tells
    const CVector& vecPos = pEntity->GetPosition();
    const rw::Matrix* pLtm = NULL;
    float rows[12];
    bool bMoved = false;
    bool bCheck = bNew;
    if (!bNew && pEntity->GetIsTypeBuilding())
        bCheck = vecPos.x != pSlot->pos[0] || vecPos.y != pSlot->pos[1] || vecPos.z != pSlot->pos[2];
    else if (!bNew)
    {
        const CObject* pObj = (const CObject*)pEntity;
        bCheck = pObj->m_fScale != 1.0f || pObj->m_nObjectFlags.bScaled || (s_nFrame + (uint32)slot) % GPU_SCENE_OBJECT_CHECK_FRAMES == 0 ||
                 !IsMatrixAtRows(pEntity->GetMatrix(), pSlot->rows);
    }
    if (bCheck)
    {
        pLtm = pAtomic->getFrame()->getLTM();
        SetRows(rows, pLtm);
        bMoved = !bNew && memcmp(rows, pSlot->rows, sizeof(rows)) != 0;
    }

    if (pSlot->model != model || pSlot->flags != flags || pSlot->boundsGen != CEntity::ms_nBoundsGeneration || bMoved)
    {
        if (!pLtm)
        {
            pLtm = pAtomic->getFrame()->getLTM();
            SetRows(rows, pLtm);
        }
        const CBoundingBox& bounds = CModelInfo::GetBoundingBox(mi);
        const CVector& vecOffset = bounds.GetBoundOffset();
        const CVector& vecMin = bounds.GetBoundBoxMin();
        const CVector& vecMax = bounds.GetBoundBoxMax();
        const CVector vecCentre = (vecMin + vecMax) * 0.5f;
        const CVector vecHalf = (vecMax - vecMin) * 0.5f;
        const float radius = bounds.GetBoundRadius();
        float appData[16] = {
            vecOffset.x, vecOffset.y, vecOffset.z, radius, vecCentre.x, vecCentre.y, vecCentre.z, 0.0f, vecHalf.x, vecHalf.y, vecHalf.z, 0.0f,
        };
        // tested with the sphere
        const uint32 app = IsBoxWhole(bounds) ? 0 : 1;
        rw::vk::sceneSetInstance(slot, model, pLtm, flags, 0, app, appData);
        memcpy(pSlot->rows, rows, sizeof(rows));
        pSlot->pos[0] = vecPos.x;
        pSlot->pos[1] = vecPos.y;
        pSlot->pos[2] = vecPos.z;
        pSlot->model = model;
        pSlot->flags = flags;
        pSlot->boundsGen = CEntity::ms_nBoundsGeneration;
    }
    pSlot->group = group;
    pSlot->lights = lights;
    // what moved is drawn by the cpu, the slot's ready for when it stops
    if (bMoved)
        return false;
    if (pSlot->lastFrame != s_nFrame && pSlot->lastFrame + 1 != s_nFrame)
        pSlot->firstFrame = s_nFrame;
    pSlot->lastFrame = s_nFrame;
    pEntity->m_gpuFrame = s_nFrame;
    return true;
}

bool CGpuScene::Add(CEntity* pEntity)
{
    if (!s_bEnabled || pEntity->m_gpuFrame != s_nFrame || pEntity->m_gpuSlot < 0 || s_nCandidates >= GPU_SCENE_MAX_CANDIDATES)
        return false;
    // fading, the sorted list's
    if (pEntity->m_nFlags.bDistanceFade || pEntity->m_nFlags.bDrawLast)
        return false;
    pEntity->m_gpuFrame = 0;
    const tGpuSlot* pSlot = &s_aSlots[pEntity->m_gpuSlot];
    tGpuCandidate* c = &s_aCandidates[s_nCandidates++];
    c->pEntity = pEntity;
    c->slot = pEntity->m_gpuSlot;
    c->group = pSlot->group;
    c->lights = pSlot->lights;
    c->bSeen = true;
    return true;
}

void CGpuScene::PreRender()
{
    ZoneScopedN("CGpuScene::PreRender");
    uint32 done;
    const uint32* pFeedback = rw::vk::sceneFeedback(&done);
    for (int32 i = 0; i < s_nCandidates; i++)
    {
        tGpuCandidate* c = &s_aCandidates[i];
        const tGpuSlot* pSlot = &s_aSlots[c->slot];
        // optimisation: what the gpu culls is as the cpu's culled ones, not prerendered
        c->bSeen = !pFeedback || done == 0 || s_nFrame - pSlot->firstFrame < GPU_SCENE_NEW_FRAMES || pFeedback[c->slot] + GPU_SCENE_SEEN_DISPATCHES > done;
        CEntity* pEntity = c->pEntity;
        if (!c->bSeen)
        {
            // a scaled object's matrix gets its scale, the rest is for what's seen. a new one's seen, so its model's set up
            if (pEntity->GetIsTypeObject())
            {
                CObject* pObj = (CObject*)pEntity;
                if (pObj->m_fScale != 1.0f || pObj->m_nObjectFlags.bScaled)
                    pEntity->PreRender();
            }
            continue;
        }
        pEntity->PreRender();
        // the day and night colours it blended, nothing else uploads them when only the gpu draws it
        rw::Atomic* pAtomic = (rw::Atomic*)pEntity->GetRwObject();
        if (pAtomic && !rw::vk::isInstanced(pAtomic->geometry))
            pAtomic->getPipeline()->instance(pAtomic);
        pEntity->RenderedOnGpu();
    }
}

void CGpuScene::Dispatch()
{
    if (!s_bEnabled || (s_nCandidates == 0 && s_nTests == 0))
        return;
    ZoneScopedN("CGpuScene::Dispatch");
    int32 n = 0;
    bool bOk = rw::vk::sceneBeginFrame() != 0;
    int32 worldSet = -1, unlitSet = -1;
    if (bOk)
    {
        DeActivateDirectional();
        SetAmbientColours();
        // the lights are the world's: a camera outside it (the real time shadows') left none current
        rw::engine->currentWorld = Scene.world;
        worldSet = rw::vk::batchLightSet(TRUE);
        unlitSet = rw::vk::batchLightSet(FALSE);
        bOk = worldSet >= 0 && unlitSet >= 0;
    }
    if (bOk)
    {
        float afCacheMult[GPU_SCENE_LIGHT_CACHE];
        int32 aCacheSet[GPU_SCENE_LIGHT_CACHE];
        int32 nCache = 0;
        bool bDirectional = false;
        for (int32 i = 0; i < s_nCandidates; i++)
        {
            const tGpuCandidate* c = &s_aCandidates[i];
            int32 set = worldSet;
            if (c->lights == GPU_LIGHTS_OBJECT)
            {
                if (!bDirectional)
                {
                    ActivateDirectional();
                    bDirectional = true;
                }
                CObject* pObj = (CObject*)c->pEntity;
                tGpuSlot* pSlot = &s_aSlots[c->slot];
                // optimisation: what isn't seen keeps its last lights, without the point lights'
                const bool bLights = c->bSeen || pSlot->fLightMult < 0.0f;
                float fMult = pSlot->fLightMult;
                if (bLights)
                {
                    CVector vecPos = pObj->GetPosition();
                    pObj->m_lightingFromPointLights = 0.0f;
                    fMult = CPointLights::GenerateLightsAffectingObject(&vecPos, &pObj->m_lightingFromPointLights, pObj);
                    fMult = CMaths::MultNorm(fMult, GPU_SCENE_BASE_LIGHTING + CMaths::MultNorm(pObj->GetLightingFromCol(true), 1.0f - GPU_SCENE_BASE_LIGHTING));
                    pSlot->fLightMult = fMult;
                }
                if (bLights && NumExtraDirLightsInWorld > 0)
                {
                    SetLightColoursForPedsCarsAndObjects(fMult);
                    set = rw::vk::batchLightSet(TRUE);
                    CPointLights::RemoveLightsAffectingObject();
                }
                else
                {
                    // optimisation: most share theirs
                    set = -1;
                    for (int32 k = 0; k < nCache; k++)
                    {
                        if (afCacheMult[k] == fMult)
                        {
                            set = aCacheSet[k];
                            break;
                        }
                    }
                    if (set < 0)
                    {
                        SetLightColoursForPedsCarsAndObjects(fMult);
                        set = rw::vk::batchLightSet(TRUE);
                        if (set >= 0 && nCache < GPU_SCENE_LIGHT_CACHE)
                        {
                            afCacheMult[nCache] = fMult;
                            aCacheSet[nCache] = set;
                            nCache++;
                        }
                    }
                }
            }
            // the frame's light sets ran out
            if (set < 0)
            {
                Fallback(c);
                continue;
            }
            s_aPairs[n * 2] = (uint32)c->slot;
            s_aPairs[n * 2 + 1] = (uint32)set;
            s_aPairCandidates[n] = i;
            n++;
        }
        if (bDirectional)
        {
            DeActivateDirectional();
            SetAmbientColours();
        }
        s_params.sets[0] = (uint32)unlitSet;
        if (n > 0 || s_nTests > 0)
        {
            uint32 dispatch;
            bOk = rw::vk::sceneDispatch(s_aPairs, n, &s_params, sizeof(s_params), s_aTests, s_nTests, &dispatch) != 0;
            EndTests(dispatch);
        }
        if (!bOk)
        {
            for (int32 i = 0; i < n; i++)
                Fallback(&s_aCandidates[s_aPairCandidates[i]]);
        }
        return;
    }
    for (int32 i = 0; i < s_nCandidates; i++)
        Fallback(&s_aCandidates[i]);
}

void CGpuScene::Draw(eGpuSceneGroup group)
{
    if (s_bEnabled && s_nCandidates > 0)
        CustomPipeSceneDraw(group);
}

void CGpuScene::DrawDepth(eGpuSceneGroup group)
{
    if (s_bEnabled && s_nCandidates > 0)
        CustomPipeSceneDrawDepth(group);
}

void CGpuScene::Remove(CEntity* pEntity)
{
    if (pEntity->m_gpuSlot >= 0)
    {
        rw::vk::sceneFreeCache(&s_aSlots[pEntity->m_gpuSlot].pOwnCache);
        rw::vk::sceneFreeInstance(pEntity->m_gpuSlot);
    }
    pEntity->m_gpuSlot = -1;
    pEntity->m_gpuFrame = 0;
}

void CGpuScene::MaterialsChanged(CEntity* pEntity)
{
    if (pEntity->m_gpuSlot >= 0)
        s_aSlots[pEntity->m_gpuSlot].ownFrame = s_nFrame - GPU_SCENE_MODEL_CHECK_FRAMES;
}

bool CGpuScene::IsEnabled()
{
    return s_bEnabled;
}

int32 CGpuScene::GetNumCandidates()
{
    return s_nCandidates;
}
