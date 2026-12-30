#include "FxManager.h"

#include "../../../Core/KeyGen.h"
#include "../../../Core/Maths/Maths.h"
#include "../../../Core/Threading/JobManager.h"
#include "../../../Renderer/Pipes/CustomBuildingRenderer.h"
#include "../../../Renderer/RwStuff/TxdStore.h"
#include "Fx.h"
#include "FxEmitter.h"

#include <tracy/Tracy.hpp>

#include <stdio.h>
#include <stdlib.h>

FxManager_c g_fxMan;

FxManager_c::FxManager_c()
{
    m_emitterParticles = NULL;
}

FxManager_c::~FxManager_c() {}

bool FxManager_c::Init()
{
    m_fxMemPool.Init();

    m_currTempMatrix = 0;

    for (int32 i = 0; i < FX_NUM_TEMP_MATRICES; i++)
        m_pFxMatrices[i] = rw::Matrix::create();

    m_emitterParticles = new FxEmitterPrt_c[FX_NUM_EMITTER_PARTICLES];

    for (int32 i = 0; i < FX_NUM_EMITTER_PARTICLES; i++)
        m_emitterParticleList.AddItem(&m_emitterParticles[i]);

    return true;
}

void FxManager_c::Exit()
{
    DestroyAllFxSystems();

    m_fxSystemBPList.RemoveAll();

    m_emitterParticles = NULL;
    m_emitterParticleList.RemoveAll();

    CTxdStore::RemoveTxdSlot(m_txdIndex);

    for (int32 i = 0; i < FX_NUM_TEMP_MATRICES; i++)
        m_pFxMatrices[i]->destroy();

    m_fxMemPool.Exit();
}

FxFrustumInfo_c* FxManager_c::GetFrustumInfo()
{
    return &m_frustumInfo;
}

#define FX_RAD2DEG(x) ((x) * (180.0f / 3.14159f))
#define FX_DEG2RAD(x) ((x) * (3.14159f / 180.0f))

void FxManager_c::CalcFrustumInfo(rw::Camera* camPtr)
{
    rw::Matrix* camMatPtr = (&camPtr->getFrame()->matrix);

    const rw::V2d* pVw = &camPtr->viewWindow;
    float farPlane = camPtr->farPlane;

    float dy = CMaths::Sqrt(pVw->x * pVw->x + pVw->y * pVw->y);
    float dw = farPlane * CMaths::Sqrt(dy * dy + 1.0f);

    float beta = CMaths::ATan2(dy, 1.0f);
    beta = FX_RAD2DEG(beta);
    float alpha = 180.0f - 2.0f * beta;

    float sa = CMaths::Sin(FX_DEG2RAD(alpha));
    float sb = CMaths::Sin(FX_DEG2RAD(beta));

    float x = dw / sa * sb;

    rw::V3d c;
    c = rw::scale(camMatPtr->at, x);

    c = rw::add(c, camMatPtr->pos);

    m_frustumInfo.m_boundingSphere.m_center = c;
    m_frustumInfo.m_boundingSphere.m_radius = x;

    for (int32 i = 0; i < FX_NUM_FRUSTUM_PLANES; i++)
    {
        m_frustumInfo.m_planes[i].m_normal = camPtr->frustumPlanes[i + 2].plane.normal;
        m_frustumInfo.m_planes[i].m_dist = camPtr->frustumPlanes[i + 2].plane.distance;
    }
}

void FxManager_c::Update(rw::Camera* camPtr, float deltaTime)
{
    ZoneScopedN("FxManager_c::Update");
    TracyPlot("fx particles", (int64_t)(FX_NUM_EMITTER_PARTICLES - m_emitterParticleList.GetNumItems()));
    TracyPlot("fx systems", (int64_t)m_fxSystemList.GetNumItems());
    CalcFrustumInfo(camPtr);

    {
        ZoneScopedN("fx particles");
        FxSystemBP_c* fxSysBPPtr;

        for (fxSysBPPtr = (FxSystemBP_c*)m_fxSystemBPList.GetHead(); fxSysBPPtr; fxSysBPPtr = (FxSystemBP_c*)m_fxSystemBPList.GetNext(fxSysBPPtr))
            fxSysBPPtr->Update(deltaTime);
    }

    {
        ZoneScopedN("fx systems");
        FxSystem_c* fxSysPtr = (FxSystem_c*)m_fxSystemList.GetHead();
        while (fxSysPtr)
        {
            FxSystem_c* nextPtr = (FxSystem_c*)m_fxSystemList.GetNext(fxSysPtr);

            if (fxSysPtr->Update(camPtr, deltaTime))
                DestroyFxSystem(fxSysPtr);

            fxSysPtr = nextPtr;
        }
    }
}

void FxManager_c::BeforeRender()
{
    ZoneScopedN("FxManager_c::BeforeRender");
    FxEmitterBP_c::ClearDrawn();
    for (FxSystemBP_c* fxSysBPPtr = (FxSystemBP_c*)m_fxSystemBPList.GetHead(); fxSysBPPtr; fxSysBPPtr = (FxSystemBP_c*)m_fxSystemBPList.GetNext(fxSysBPPtr))
        fxSysBPPtr->BeforeRender();
}

void FxManager_c::Render(rw::Camera* camPtr, bool doHeatHaze)
{
    ZoneScopedN("FxManager_c::Render");
    float brightness = 1.0f;

    brightness = 1.0f - cbrGetDayNightBalanceParam();
    brightness = brightness * 0.6f + 0.4f;

    m_foundHeatHazeInfo = false;

    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);

    rw::SetRenderState(rw::ALPHATESTREF, 0);

    FxSystemBP_c* fxSysBPPtr;

    for (fxSysBPPtr = (FxSystemBP_c*)m_fxSystemBPList.GetHead(); fxSysBPPtr; fxSysBPPtr = (FxSystemBP_c*)m_fxSystemBPList.GetNext(fxSysBPPtr))
        fxSysBPPtr->Render(camPtr, brightness, doHeatHaze);

    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
}

FxSystem_c* FxManager_c::CreateFxSystem(const char* bpName, rw::Matrix* offsetMat, rw::Matrix* parentMat, bool forceCreation)
{
    return CreateFxSystem(FindFxSystemBP(bpName), offsetMat, parentMat, forceCreation);
}

FxSystem_c* FxManager_c::CreateFxSystem(const char* bpName, rw::V3d* offsetPos, rw::Matrix* parentMat, bool forceCreation)
{
    return CreateFxSystem(FindFxSystemBP(bpName), offsetPos, parentMat, forceCreation);
}

bool FxManager_c::ShouldCreate(FxSystemBP_c* fxSysBPPtr, rw::Matrix* offsetMat, rw::Matrix* parentMat, bool forceCreation)
{
    if (forceCreation)
        return true;

    if (fxSysBPPtr->m_boundingSphere)
    {
        rw::Matrix* pCompositeMat = g_fxMan.FxRwMatrixCreate();

        if (parentMat == NULL)
            *pCompositeMat = *offsetMat;
        else
            rw::Matrix::mult(pCompositeMat, offsetMat, parentMat);

        FxSphere_c sphere;
        rw::V3d::transformPoints(&sphere.m_center, &fxSysBPPtr->m_boundingSphere->m_center, 1, pCompositeMat);
        sphere.m_radius = fxSysBPPtr->m_boundingSphere->m_radius;

        g_fxMan.FxRwMatrixDestroy(pCompositeMat);

        if (!GetFrustumInfo()->IsCollision(&sphere))
            return false;
    }

    return true;
}

FxSystem_c* FxManager_c::CreateFxSystem(FxSystemBP_c* fxSysBPPtr, rw::Matrix* offsetMat, rw::Matrix* parentMat, bool forceCreation)
{
    ASSERT_NOT_IN_JOB();
    if (fxSysBPPtr == NULL)
        return NULL;

    if (!ShouldCreate(fxSysBPPtr, offsetMat, parentMat, forceCreation))
        return NULL;

    FxSystem_c* fxSysPtr = new FxSystem_c;
    fxSysPtr->Init(fxSysBPPtr, offsetMat, parentMat);

    m_fxSystemList.AddItem(fxSysPtr);

    if (g_fx.GetFxQuality() == FX_QUALITY_LOW)
        fxSysPtr->SetRateMult(FX_LOW_QUALITY_RATE);
    else if (g_fx.GetFxQuality() == FX_QUALITY_MEDIUM)
        fxSysPtr->SetRateMult(FX_MEDIUM_QUALITY_RATE);
    else if (g_fx.GetFxQuality() >= FX_QUALITY_HIGH)
        fxSysPtr->SetRateMult(1.0f);

    return fxSysPtr;
}

FxSystem_c* FxManager_c::CreateFxSystem(FxSystemBP_c* fxSysBPPtr, rw::V3d* offsetPos, rw::Matrix* parentMat, bool forceCreation)
{
    ASSERT_NOT_IN_JOB();
    if (fxSysBPPtr == NULL)
        return NULL;

    rw::Matrix* pFxSysMat = g_fxMan.FxRwMatrixCreate();

    pFxSysMat->setIdentity();
    pFxSysMat->pos.x = offsetPos->x;
    pFxSysMat->pos.y = offsetPos->y;
    pFxSysMat->pos.z = offsetPos->z;
    pFxSysMat->update();

    if (!ShouldCreate(fxSysBPPtr, pFxSysMat, parentMat, forceCreation))
    {
        g_fxMan.FxRwMatrixDestroy(pFxSysMat);
        return NULL;
    }

    FxSystem_c* fxSysPtr = new FxSystem_c;
    fxSysPtr->Init(fxSysBPPtr, pFxSysMat, parentMat);

    m_fxSystemList.AddItem(fxSysPtr);

    if (g_fx.GetFxQuality() == FX_QUALITY_LOW)
        fxSysPtr->SetRateMult(FX_LOW_QUALITY_RATE);
    else if (g_fx.GetFxQuality() == FX_QUALITY_MEDIUM)
        fxSysPtr->SetRateMult(FX_MEDIUM_QUALITY_RATE);
    else if (g_fx.GetFxQuality() >= FX_QUALITY_HIGH)
        fxSysPtr->SetRateMult(1.0f);

    g_fxMan.FxRwMatrixDestroy(pFxSysMat);

    return fxSysPtr;
}

void FxManager_c::DestroyFxSystem(FxSystem_c* fxSysPtr)
{
    ASSERT_NOT_IN_JOB();
    for (int32 i = 0; i < fxSysPtr->m_bpPtr->m_numFxPrimBPs; i++)
    {
        FxEmitterPrt_c* prtPtr = (FxEmitterPrt_c*)fxSysPtr->m_bpPtr->m_fxPrimBPPtrs[i]->m_particleList.GetHead();
        while (prtPtr)
        {
            FxEmitterPrt_c* nextPtr = (FxEmitterPrt_c*)fxSysPtr->m_bpPtr->m_fxPrimBPPtrs[i]->m_particleList.GetNext(prtPtr);

            if (prtPtr->m_fxSysPtr == fxSysPtr)
            {
                fxSysPtr->m_bpPtr->m_fxPrimBPPtrs[i]->m_particleList.RemoveItem(prtPtr);
                g_fxMan.ReturnParticle(prtPtr);
            }

            prtPtr = nextPtr;
        }
    }

    m_fxSystemList.RemoveItem(fxSysPtr);

    fxSysPtr->Exit();
    delete fxSysPtr;
}

void FxManager_c::DestroyAllFxSystems()
{
    FxSystem_c* fxSysPtr = (FxSystem_c*)m_fxSystemList.GetHead();
    while (fxSysPtr)
    {
        FxSystem_c* nextPtr = (FxSystem_c*)m_fxSystemList.GetNext(fxSysPtr);

        DestroyFxSystem(fxSysPtr);

        fxSysPtr = nextPtr;
    }
}

void FxManager_c::DetachFxSystems(const rw::Matrix* pParentMat)
{
    for (FxSystem_c* pSystem = (FxSystem_c*)m_fxSystemList.GetHead(); pSystem; pSystem = (FxSystem_c*)m_fxSystemList.GetNext(pSystem))
    {
        if (pSystem->m_parentMat != pParentMat)
            continue;
        rw::Matrix worldMat;
        pSystem->GetCompositeMatrix(&worldMat);
        pSystem->m_offsetMat = worldMat;
        pSystem->m_parentMat = NULL;
    }
}

FxSystemBP_c* FxManager_c::FindFxSystemBP(const char* name)
{
    uint32 hashKey = CKeyGen::GetUppercaseKey(name);

    FxSystemBP_c* fxSysBPPtr = (FxSystemBP_c*)m_fxSystemBPList.GetHead();
    while (fxSysBPPtr)
    {
        if (hashKey == fxSysBPPtr->m_hashName)
            return fxSysBPPtr;

        fxSysBPPtr = (FxSystemBP_c*)m_fxSystemBPList.GetNext(fxSysBPPtr);
    }

    return NULL;
}

void FxManager_c::ReturnParticle(FxEmitterPrt_c* prtPtr)
{
    m_emitterParticleList.AddItem(prtPtr);
}

Particle_c* FxManager_c::GetParticle(int8 primType)
{
    switch (primType)
    {
        case FX_PRIM_EMITTER:
            return (Particle_c*)m_emitterParticleList.RemoveHead();
    }

    return NULL;
}

void FxManager_c::SetWindData(rw::V3d* dir, float* strength)
{
    m_windDir = dir;
    m_windStrength = strength;
}

void FxManager_c::FreeUpParticle()
{
    int32 numSystems = m_fxSystemList.GetNumItems();
    if (numSystems == 0)
        return;

    // each system once from a random one, picking at random forever hung when none could give a particle up
    FxSystem_c* pFxSys = (FxSystem_c*)m_fxSystemList.GetItemOffset(true, rand() % numSystems);
    for (int32 i = 0; i < numSystems; i++)
    {
        if (!pFxSys->m_mustCreatePrts && pFxSys->m_bpPtr->FreePrtFromSystem(pFxSys))
            return;

        pFxSys = (FxSystem_c*)m_fxSystemList.GetNext(pFxSys);
        if (pFxSys == NULL)
            pFxSys = (FxSystem_c*)m_fxSystemList.GetHead();
    }
}

rw::Matrix* FxManager_c::FxRwMatrixCreate()
{
    rw::Matrix* pReturnMat = m_pFxMatrices[m_currTempMatrix];
    m_currTempMatrix++;
    return pReturnMat;
}

void FxManager_c::FxRwMatrixDestroy(rw::Matrix* pTempMatrix)
{
    m_currTempMatrix--;
}
