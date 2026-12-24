#include "GpuScene.h"

#include "../../Collision/ColModel.h"
#include "../../Core/Maths/Maths.h"
#include "../../GUI/Windows/CmdProcs.h"
#include "../../ModelInfo/AtomicModelInfo.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Entity/Entity.h"
#include "../../World/Entity/Physical.h"
#include "../../World/Objects/Object.h"
#include "../../World/Objects/ObjectMaterial.h"
#include "../Draw.h"
#include "../Pipes/CustomPipelinesCommon.h"
#include "../RwStuff/Lights.h"
#include "../RwStuff/Setup.h"
#include "Occlusion.h"
#include "PointLights.h"
#include "PostEffects.h"
#include "Renderer.h"

#include <tracy/Tracy.hpp>

#include <string.h>

#ifdef RW_VULKAN
extern int32 NumExtraDirLightsInWorld;

#define GPU_SCENE_MAX_CANDIDATES rw::vk::SCENE_CANDIDATES
// the lit objects' light sets without point lights, by their light multiplier
#define GPU_SCENE_LIGHT_CACHE 64
// as CRenderer::SetupVehiclePedLights'
static const float GPU_SCENE_BASE_LIGHTING = 0.05f;
// what the gpu saw in its last dispatches is what's on screen, a new candidate is until it can tell
#define GPU_SCENE_SEEN_DISPATCHES 2
#define GPU_SCENE_NEW_FRAMES 6
// how often a model's atomic is checked again, its materials and textures
#define GPU_SCENE_MODEL_CHECK_FRAMES 8
// an object's frame is checked every few frames too, in case it changed without its matrix
#define GPU_SCENE_OBJECT_CHECK_FRAMES 64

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
    uint32 levels[12];
    uint32 sets[4];
};

// a candidate's lights: the world's as the buildings are drawn with, or a lit object's own
enum
{
    GPU_LIGHTS_WORLD,
    GPU_LIGHTS_OBJECT,
};

// what an instance was last set to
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

// a model info's scene model this frame, for the atomics of its geometry
struct tGpuModel
{
    const rw::Geometry* pGeometry;
    const rw::ObjPipeline* pPipeline;
    uint32 frame;
    uint32 checkFrame;
    int32 model;
    // what the model index is, checked with its atomic
    bool bGlass;
    bool bRoad;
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
static const rw::vk::OcclusionDepth* s_pLastDepth;
static uint32 s_nLastDepthTag;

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

// whether the entity's matrix is what SetRows made the rows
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
#endif

void CGpuScene::BeginScan()
{
#ifdef RW_VULKAN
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
    }
#endif
}

void CGpuScene::EndScan()
{
#ifdef RW_VULKAN
    if (!s_bEnabled)
        return;
    tGpuSceneParams& p = s_params;
    memset(&p, 0, sizeof(p));
    // as CCamera::IsSphereVisible's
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

    // as COcclusion::IsBehindDepth's, its levels go up when the gpu has a new depth
    const float* const* apLevels;
    float margin;
    const rw::vk::OcclusionDepth* pDepth = COcclusion::GetDepthCulling(&apLevels, &margin);
    if (pDepth)
    {
        const bool bUpload = pDepth != s_pLastDepth || pDepth->tag != s_nLastDepthTag;
        uint32 offset = 0;
        for (int32 l = 0; l < OCCLUSION_DEPTH_LEVELS; l++)
        {
            const uint32 size = (((rw::vk::OCCLUSION_W - 1) >> l) + 1) * (((rw::vk::OCCLUSION_H - 1) >> l) + 1);
            p.levels[l] = offset;
            if (bUpload)
                rw::vk::sceneAppData(offset * sizeof(float), apLevels[l], size * sizeof(float));
            offset += size;
        }
        s_pLastDepth = pDepth;
        s_nLastDepthTag = pDepth->tag;
        memcpy(p.viewProj, pDepth->viewProj, sizeof(p.viewProj));
        p.depthCam[0] = pDepth->camPos.x;
        p.depthCam[1] = pDepth->camPos.y;
        p.depthCam[2] = pDepth->camPos.z;
        p.depthCam[3] = margin;
        memcpy(p.pixelToNdc, pDepth->pixelToNdc, sizeof(p.pixelToNdc));
        memcpy(p.rect, pDepth->rect, sizeof(p.rect));
        p.clip[3] = 1.0f;
    }
#endif
}

bool CGpuScene::IsCandidate(CEntity* pEntity)
{
#ifdef RW_VULKAN
    if (!s_bEnabled)
        return false;
    rw::Object* pObject = (rw::Object*)pEntity->GetRwObject();
    if (!pObject || pObject->type != rw::Atomic::ID)
        return false;
    if (pEntity->m_nFlags.bDrawLast || pEntity->m_nFlags.bUnderwater || pEntity->m_nFlags.bHasPreRenderEffects || pEntity->m_nFlags.bHasRoadsignText)
        return false;

    // what RenderOneNonRoad draws with the world's lights or CObject::SetupLighting's, as it is
    uint8 lights = GPU_LIGHTS_WORLD;
    if (pEntity->GetIsTypeBuilding())
    {
        if (pEntity->m_nFlags.bLightObject)
            return false;
    }
    else if (pEntity->GetIsTypeObject())
    {
        CObject* pObj = (CObject*)pEntity;
        if (pObj->m_pAttachToEntity || pObj->m_nPhysicalFlags.bRenderScorched || pObj->m_nObjectFlags.bDoPreRenderButDontRender || pObj->ObjectCreatedBy == TEMP_OBJECT ||
            ObjectHasMaterials(pObj))
            return false;
        if (pEntity->m_nFlags.bLightObject && ObjectLightingEnabled(pObj))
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
            model = bTime || mi == MODEL_JELLYFISH || mi == MODEL_JELLYFISH01 ? -1 : CustomPipeSceneModel(pAtomic);
            pModel->pGeometry = pAtomic->geometry;
            pModel->pPipeline = pAtomic->pipeline;
            pModel->checkFrame = s_nFrame;
        }
        pModel->model = model;
        pModel->frame = s_nFrame;
    }
    const int32 model = pModel->model;
    if (model < 0)
        return false;
    // as CGlass::IsObjectGlass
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
    const bool bNew = slot < 0;
    if (bNew)
    {
        slot = rw::vk::sceneNewInstance();
        if (slot < 0)
            return false;
        pEntity->m_gpuSlot = slot;
        s_aSlots[slot].model = -1;
        s_aSlots[slot].lastFrame = 0;
        s_aSlots[slot].fLightMult = -1.0f;
    }
    tGpuSlot* pSlot = &s_aSlots[slot];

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
        // the bounds IsSphereVisible and IsBehindDepth test, in model space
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
        // IsBehindDepth's sphere for a box that's much smaller than it
        const float fSphereReach = (vecOffset - vecCentre).Magnitude() + radius;
        const uint32 app = fSphereReach > vecHalf.Magnitude() * 1.1f + 0.5f ? 1 : 0;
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
#else
    return false;
#endif
}

bool CGpuScene::Add(CEntity* pEntity)
{
#ifdef RW_VULKAN
    if (!s_bEnabled || pEntity->m_gpuFrame != s_nFrame || pEntity->m_gpuSlot < 0 || s_nCandidates >= GPU_SCENE_MAX_CANDIDATES)
        return false;
    // fading, the sorted list's
    if (pEntity->m_nFlags.bDistanceFade || pEntity->m_nFlags.bDrawLast)
        return false;
    // once a frame
    pEntity->m_gpuFrame = 0;
    const tGpuSlot* pSlot = &s_aSlots[pEntity->m_gpuSlot];
    tGpuCandidate* c = &s_aCandidates[s_nCandidates++];
    c->pEntity = pEntity;
    c->slot = pEntity->m_gpuSlot;
    c->group = pSlot->group;
    c->lights = pSlot->lights;
    c->bSeen = true;
    return true;
#else
    return false;
#endif
}

void CGpuScene::PreRender()
{
#ifdef RW_VULKAN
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
        // the streaming keeps what's drawn
        pEntity->RenderedOnGpu();
    }
#endif
}

void CGpuScene::Dispatch()
{
#ifdef RW_VULKAN
    if (!s_bEnabled || s_nCandidates == 0)
        return;
    ZoneScopedN("CGpuScene::Dispatch");
    int32 n = 0;
    bool bOk = rw::vk::sceneBeginFrame() != 0;
    int32 worldSet = -1, unlitSet = -1;
    if (bOk)
    {
        // as RenderRoads and RemoveLighting leave them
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
                // as CObject::SetupLighting's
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
        if (n > 0)
            bOk = rw::vk::sceneDispatch(s_aPairs, n, &s_params, sizeof(s_params)) != 0;
        if (!bOk)
        {
            for (int32 i = 0; i < n; i++)
                Fallback(&s_aCandidates[s_aPairCandidates[i]]);
        }
        return;
    }
    for (int32 i = 0; i < s_nCandidates; i++)
        Fallback(&s_aCandidates[i]);
#endif
}

void CGpuScene::Draw(eGpuSceneGroup group)
{
#ifdef RW_VULKAN
    if (s_bEnabled && s_nCandidates > 0)
        CustomPipeSceneDraw(group);
#endif
}

void CGpuScene::Remove(CEntity* pEntity)
{
#ifdef RW_VULKAN
    if (pEntity->m_gpuSlot >= 0)
        rw::vk::sceneFreeInstance(pEntity->m_gpuSlot);
#endif
    pEntity->m_gpuSlot = -1;
    pEntity->m_gpuFrame = 0;
}

int32 CGpuScene::GetNumCandidates()
{
#ifdef RW_VULKAN
    return s_nCandidates;
#else
    return 0;
#endif
}
