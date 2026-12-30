#include "FxSystem.h"

#include "../../../Audio/GameAudioEvents.h"
#include "../../../Core/General.h"
#include "../../../Core/KeyGen.h"
#include "../../../Core/Maths/Vector.h"
#include "../../../Core/MemoryMgr.h"
#include "../../../Core/Threading/JobManager.h"
#include "../../../Renderer/RwStuff/Handy.h"
#include "../../Entity/Entity.h"
#include "Fx.h"
#include "FxEmitter.h"
#include "FxManager.h"
#include "FxPrim.h"

#include <float.h>
#include <new>
#include <stdlib.h>

FxSphere_c::FxSphere_c()
{
    m_lastPlaneRejected = 0;
}

void* FxSphere_c::operator new(size_t nSize, int32 allocMethod)
{
    if (allocMethod == 0)
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    else
        return CMemoryMgr::Malloc(nSize, 0);
}

void FxSphere_c::operator delete(void* pMem)
{
    CMemoryMgr::Free(pMem);
}

void FxSphere_c::operator delete(void* pMem, int32 allocMethod)
{
    CMemoryMgr::Free(pMem);
}

bool FxSphere_c::IsCollision(FxSphere_c* sphere)
{
    rw::V3d vec;
    vec = rw::sub(sphere->m_center, m_center);
    float sqDist = vec.z * vec.z + vec.y * vec.y + vec.x * vec.x;
    float rad = m_radius + sphere->m_radius;

    return sqDist < rad * rad;
}

float FxSphere_c::GetDistToPlane(FxPlane_c* plane)
{
    return rw::dot(plane->m_normal, m_center) - plane->m_dist;
}

int32 FxFrustumInfo_c::IsCollision(FxSphere_c* sphere)
{
    if (!m_boundingSphere.IsCollision(sphere))
        return false;

    for (int32 i = 0; i < FX_NUM_FRUSTUM_PLANES; i++)
    {
        // wraps the sum: + binds tighter than &
        int32 index = sphere->m_lastPlaneRejected + i & (FX_NUM_FRUSTUM_PLANES - 1);

        if (sphere->GetDistToPlane(&m_planes[index]) > sphere->m_radius)
        {
            sphere->m_lastPlaneRejected = index;
            return false;
        }
    }

    return true;
}

FxSystemBP_c::FxSystemBP_c()
{
    m_boundingSphere = NULL;
}

FxSystemBP_c::~FxSystemBP_c() {}

void* FxSystemBP_c::operator new(size_t nSize)
{
    return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
}

int32 FxSystemBP_c::Update(float deltaTime)
{
    for (int32 i = 0; i < m_numFxPrimBPs; i++)
        m_fxPrimBPPtrs[i]->Update(deltaTime);

    return 0;
}

void FxSystemBP_c::BeforeRender()
{
    for (int32 i = 0; i < m_numFxPrimBPs; i++)
        m_fxPrimBPPtrs[i]->BeforeRender();
}

void FxSystemBP_c::Render(rw::Camera* camPtr, float brightness, bool doHeatHaze)
{
    for (int32 i = 0; i < m_numFxPrimBPs; i++)
        m_fxPrimBPPtrs[i]->Render(camPtr, 0, brightness, doHeatHaze);
}

bool FxSystemBP_c::FreePrtFromSystem(FxSystem_c* pFxSys)
{
    for (int32 i = 0; i < m_numFxPrimBPs; i++)
    {
        if (m_fxPrimBPPtrs[i]->FreePrtFromPrim(pFxSys))
            return true;
    }

    return false;
}

void FxSystemBP_c::SetBoundingSphere(rw::V3d* center, float radius)
{
    if (m_boundingSphere == NULL && radius > 0.0f)
    {
        m_boundingSphere = new (0) FxSphere_c;
        m_boundingSphere->m_center = *center;
        m_boundingSphere->m_radius = radius;
    }
}

FxSystem_c::FxSystem_c()
{
    m_bpPtr = NULL;
    m_boundingSphere = NULL;
    m_mustCreatePrts = false;
}

FxSystem_c::~FxSystem_c()
{
    m_bpPtr = NULL;

    if (m_boundingSphere)
        delete m_boundingSphere;

    if (m_allocatedParentMat)
        m_parentMat->destroy();
}

void FxSystem_c::Play()
{
    ASSERT_NOT_IN_JOB();
    if (m_playStatus != FX_PAUSED)
    {
        m_currTime = 0.0f;

        for (int32 i = 0; i < m_bpPtr->m_numFxPrimBPs; i++)
            m_fxPrimPtrs[i]->Reset();
    }

    m_killStatus = FX_NOT_KILLED;
    m_playStatus = FX_PLAYING;

    m_loopInterval = m_bpPtr->m_loopIntervalMin + ((rand() % 10000) * 0.0001f + 0.0f) * (m_bpPtr->m_loopIntervalMax - m_bpPtr->m_loopIntervalMin);
    m_stopParticleCreation = false;
    m_prevCulled = false;
}

void FxSystem_c::Pause()
{
    if (m_playStatus != FX_STOPPED)
    {
        if (m_playStatus == FX_PAUSED)
            m_playStatus = FX_PLAYING;
        else
            m_playStatus = FX_PAUSED;
    }
}

void FxSystem_c::Stop()
{
    ASSERT_NOT_IN_JOB();
    m_playStatus = FX_STOPPED;
    m_currTime = 0.0f;

    for (int32 i = 0; i < m_bpPtr->m_numFxPrimBPs; i++)
        m_fxPrimPtrs[i]->Reset();
}

void FxSystem_c::PlayAndKill()
{
    Play();

    if (m_bpPtr->m_playMode == FX_PLAY_ONCE)
        m_killStatus = FX_KILL_WHEN_DONE;
}

void FxSystem_c::Kill()
{
    ASSERT_NOT_IN_JOB();
    Stop();

    m_killStatus = FX_KILL;
}

void FxSystem_c::AddParticle(rw::V3d* pos, rw::V3d* vel, float timeSince, FxPrtMult_c* fxMults, float zRot, float lightMult, float lightMultLimit, bool createLocal)
{
    ASSERT_NOT_IN_JOB();
    int32 particleChance = CGeneral::GetRandomNumberInRange(0, 100);

    if (g_fx.GetFxQuality() == FX_QUALITY_LOW && particleChance < FX_LOW_QUALITY_SKIP_PERCENT)
        return;

    if (g_fx.GetFxQuality() == FX_QUALITY_MEDIUM && particleChance < FX_MEDIUM_QUALITY_SKIP_PERCENT)
        return;

    float prtBrightness = 1.0f;
    if (lightMult < lightMultLimit)
        prtBrightness = 1.0f - lightMultLimit + lightMult;

    for (int32 i = 0; i < m_bpPtr->m_numFxPrimBPs; i++)
    {
        if (m_fxPrimPtrs[i]->m_enabled)
            m_fxPrimPtrs[i]->AddParticle(pos, vel, timeSince, fxMults, zRot, prtBrightness, createLocal);
    }
}

void FxSystem_c::AddParticle(rw::Matrix* mat, rw::V3d* vel, float timeSince, FxPrtMult_c* fxMults, float zRot, float lightMult, float lightMultLimit, bool createLocal)
{
    ASSERT_NOT_IN_JOB();
    int32 particleChance = CGeneral::GetRandomNumberInRange(0, 100);

    if (g_fx.GetFxQuality() == FX_QUALITY_LOW && particleChance < FX_LOW_QUALITY_SKIP_PERCENT)
        return;

    if (g_fx.GetFxQuality() == FX_QUALITY_MEDIUM && particleChance < FX_MEDIUM_QUALITY_SKIP_PERCENT)
        return;

    float prtBrightness = 1.0f;
    if (lightMult < lightMultLimit)
        prtBrightness = 1.0f - lightMultLimit + lightMult;

    for (int32 i = 0; i < m_bpPtr->m_numFxPrimBPs; i++)
    {
        if (m_fxPrimPtrs[i]->m_enabled)
            m_fxPrimPtrs[i]->AddParticle(mat, vel, timeSince, fxMults, zRot, prtBrightness, createLocal);
    }
}

void FxSystem_c::EnablePrim(int32 primId, bool on)
{
    m_fxPrimPtrs[primId]->Enable(on);
}

void FxSystem_c::SetMatrix(rw::Matrix* mat)
{
    if (m_allocatedParentMat)
        *m_parentMat = *mat;
    else
        m_parentMat = mat;
}

void FxSystem_c::SetOffsetPos(rw::V3d* pos)
{
    m_offsetMat.pos.x = pos->x;
    m_offsetMat.pos.y = pos->y;
    m_offsetMat.pos.z = pos->z;
    m_offsetMat.update();
}

void FxSystem_c::SetConstTime(bool on, float time)
{
    m_useConstTime = on;
    m_constTime_ui16 = time * FX_FIXED_SCALE;
}

void FxSystem_c::SetRateMult(float rateMult)
{
    m_rateMult_ui16 = (int32)(rateMult * FX_MULT_SCALE);
}

void FxSystem_c::SetVelAdd(rw::V3d* vel)
{
    m_velAdd = *vel;
}

bool FxSystem_c::Init(FxSystemBP_c* fxSysBPPtr, rw::Matrix* offsetMat, rw::Matrix* parentMat)
{
    m_bpPtr = fxSysBPPtr;
    m_offsetMat = *offsetMat;
    m_parentMat = parentMat;
    m_currTime = 0.0f;
    m_playStatus = FX_STOPPED;
    m_killStatus = FX_NOT_KILLED;
    m_useConstTime = false;
    m_constTime_ui16 = 0;
    m_rateMult_ui16 = FX_MULT_ONE;
    m_timeMult_ui16 = FX_MULT_ONE;
    m_velAdd.x = 0.0f;
    m_velAdd.y = 0.0f;
    m_velAdd.z = 0.0f;
    m_allocatedParentMat = false;
    m_createLocal = false;
    m_useZTest = true;
    m_boundingSphere = NULL;
    // out of range until the first update, so one made in range starts playing in range
    m_distToCam = FLT_MAX;

    if (fxSysBPPtr->m_boundingSphere)
    {
        m_boundingSphere = new (1) FxSphere_c;
        *m_boundingSphere = *fxSysBPPtr->m_boundingSphere;
    }

    m_fxPrimPtrs = new FxPrim_c*[fxSysBPPtr->m_numFxPrimBPs];

    for (int32 i = 0; i < fxSysBPPtr->m_numFxPrimBPs; i++)
    {
        m_fxPrimPtrs[i] = fxSysBPPtr->m_fxPrimBPPtrs[i]->CreateInstance();

        m_fxPrimPtrs[i]->Init(fxSysBPPtr->m_fxPrimBPPtrs[i], this);
    }

    m_FireAudioEntity.Initialise(this);

    return true;
}

void FxSystem_c::Exit()
{
    for (int32 i = 0; i < m_bpPtr->m_numFxPrimBPs; i++)
    {
        if (m_fxPrimPtrs[i])
            delete m_fxPrimPtrs[i];
    }

    delete[] m_fxPrimPtrs;

    m_FireAudioEntity.Terminate();
}

bool FxSystem_c::IsVisible()
{
    FxSphere_c sphere;

    if (GetBoundingSphereWld(&sphere))
    {
        if (!g_fxMan.GetFrustumInfo()->IsCollision(&sphere))
            return false;
    }

    return true;
}

bool FxSystem_c::Update(rw::Camera* camPtr, float deltaTime)
{
    if (m_killStatus == FX_KILLED)
        return true;

    if (m_killStatus == FX_KILL)
    {
        m_killStatus = FX_KILLED;
        return false;
    }
    else
    {
        rw::Matrix* pCompositeMat = g_fxMan.FxRwMatrixCreate();
        GetCompositeMatrix(pCompositeMat);

        float prevDistToCam = m_distToCam;
        rw::V3d* camPos = &camPtr->getFrame()->matrix.pos;
        // a copy, the temp matrix is reused by the visibility test and the prims before the audio reads it
        rw::V3d fxPos = pCompositeMat->pos;

        g_fxMan.FxRwMatrixDestroy(pCompositeMat);

        rw::V3d fx2Cam;
        fx2Cam = rw::sub(*camPos, fxPos);
        m_distToCam = rw::length(fx2Cam);

        float cullDist = FX_DIV256(m_bpPtr->m_cullDist_ui16);

        bool culled = false;

        if (m_bpPtr->m_playMode != FX_PLAY_ONCE)
        {
            if (m_distToCam < cullDist)
            {
                if (!IsVisible())
                    culled = true;
            }
            else
                culled = true;
        }

        if (!culled && m_playStatus == FX_PLAYING)
        {
            deltaTime = (m_timeMult_ui16 / FX_MULT_SCALE) * deltaTime;

            if (m_useConstTime)
                m_currTime = FX_DIV256(m_constTime_ui16);
            else
                m_currTime += deltaTime;

            if (m_bpPtr->m_playMode == FX_PLAY_LOOP && m_bpPtr->m_loopIntervalMin > 0.0f)
            {
                if (m_currTime > m_bpPtr->m_length)
                    m_stopParticleCreation = true;

                if (m_currTime > m_bpPtr->m_length + m_loopInterval)
                {
                    m_currTime -= m_bpPtr->m_length + m_loopInterval;
                    m_loopInterval = m_bpPtr->m_loopIntervalMin + ((rand() % 10000) * 0.0001f + 0.0f) * (m_bpPtr->m_loopIntervalMax - m_bpPtr->m_loopIntervalMin);
                    m_stopParticleCreation = false;
                }
            }
            else if (m_currTime > m_bpPtr->m_length)
            {
                if (m_bpPtr->m_playMode == FX_PLAY_ONCE)
                {
                    if (m_killStatus == FX_KILL_WHEN_DONE)
                    {
                        Stop();
                        m_killStatus = FX_KILL;
                    }
                    else
                    {
                        Stop();
                    }
                }
                else if (m_bpPtr->m_playMode == FX_PLAY_ONCE_HOLD)
                {
                    m_currTime = m_bpPtr->m_length;
                }
                else if (m_bpPtr->m_playMode == FX_PLAY_LOOP)
                {
                    m_currTime -= m_bpPtr->m_length;
                }
                else if (m_bpPtr->m_playMode == FX_PLAY_IN_RANGE)
                {
                    Stop();
                }
            }

            if (m_prevCulled)
                deltaTime += 0.25f;

            for (int32 i = 0; i < m_bpPtr->m_numFxPrimBPs; i++)
                m_fxPrimPtrs[i]->Update(m_currTime, deltaTime);
        }
        else if (m_playStatus == FX_STOPPED)
        {
            if (m_distToCam < cullDist && prevDistToCam >= cullDist)
            {
                if (m_bpPtr->m_playMode == FX_PLAY_IN_RANGE)
                    Play();
            }
        }

        m_prevCulled = culled;

        if (m_playStatus == FX_PLAYING)
            DoFxAudio(fxPos);

        return false;
    }
}

void FxSystem_c::CopyParentMatrix()
{
    rw::Matrix* parentMat = m_parentMat;

    m_parentMat = rw::Matrix::create();
    *m_parentMat = *parentMat;

    m_allocatedParentMat = true;
}

void FxSystem_c::GetCompositeMatrix(rw::Matrix* compMat)
{
    if (m_parentMat == NULL)
    {
        *compMat = m_offsetMat;
    }
    else
    {
        rw::Matrix::mult(compMat, &m_offsetMat, m_parentMat);
    }
}

int32 FxSystem_c::GetPlayStatus()
{
    return m_playStatus;
}

void FxSystem_c::SetLocalParticles(bool on)
{
    m_createLocal = on;
}

int32 FxSystem_c::ForAllParticles(particleCB particleCB, void* userPtr)
{
    int32 numParticles = 0;

    for (int32 i = 0; i < m_bpPtr->m_numFxPrimBPs; i++)
    {
        Particle_c* prtPtr = (Particle_c*)m_bpPtr->m_fxPrimBPPtrs[i]->m_particleList.GetHead();
        while (prtPtr)
        {
            if (m_bpPtr->m_fxPrimBPPtrs[i]->m_type == 0)
            {
                if (this == ((FxEmitterPrt_c*)prtPtr)->m_fxSysPtr)
                {
                    particleCB(prtPtr, m_bpPtr->m_fxPrimBPPtrs[i]->m_type, &userPtr);
                    numParticles++;
                }
            }

            prtPtr = (Particle_c*)m_bpPtr->m_fxPrimBPPtrs[i]->m_particleList.GetNext(prtPtr);
        }
    }

    return numParticles;
}

void FxSystem_c::UpdateBoundingBoxCB(Particle_c* prtPtr, int32 type, void** userPtr)
{
    switch (type)
    {
        case 0:
        {
            if (((FxEmitterPrt_c*)prtPtr)->m_pos.x < ((FxBox_c*)*userPtr)->minX)
                ((FxBox_c*)*userPtr)->minX = ((FxEmitterPrt_c*)prtPtr)->m_pos.x;

            if (((FxEmitterPrt_c*)prtPtr)->m_pos.x > ((FxBox_c*)*userPtr)->maxX)
                ((FxBox_c*)*userPtr)->maxX = ((FxEmitterPrt_c*)prtPtr)->m_pos.x;

            if (((FxEmitterPrt_c*)prtPtr)->m_pos.y < ((FxBox_c*)*userPtr)->minY)
                ((FxBox_c*)*userPtr)->minY = ((FxEmitterPrt_c*)prtPtr)->m_pos.y;

            if (((FxEmitterPrt_c*)prtPtr)->m_pos.y > ((FxBox_c*)*userPtr)->maxY)
                ((FxBox_c*)*userPtr)->maxY = ((FxEmitterPrt_c*)prtPtr)->m_pos.y;

            if (((FxEmitterPrt_c*)prtPtr)->m_pos.z < ((FxBox_c*)*userPtr)->minZ)
                ((FxBox_c*)*userPtr)->minZ = ((FxEmitterPrt_c*)prtPtr)->m_pos.z;

            if (((FxEmitterPrt_c*)prtPtr)->m_pos.z > ((FxBox_c*)*userPtr)->maxZ)
                ((FxBox_c*)*userPtr)->maxZ = ((FxEmitterPrt_c*)prtPtr)->m_pos.z;
            break;
        }
    }
}

void FxSystem_c::GetBoundingBox(FxBox_c* bBox)
{
    bBox->minX = bBox->minY = bBox->minZ = FX_BOUNDING_BOX_EXTENT;
    bBox->maxX = bBox->maxY = bBox->maxZ = -FX_BOUNDING_BOX_EXTENT;

    int32 numPrt = ForAllParticles(UpdateBoundingBoxCB, bBox);

    if (numPrt == 0)
    {
        rw::Matrix* pCompMat = g_fxMan.FxRwMatrixCreate();
        GetCompositeMatrix(pCompMat);

        bBox->minX = bBox->maxX = pCompMat->pos.x;
        bBox->minY = bBox->maxY = pCompMat->pos.y;
        bBox->minZ = bBox->maxZ = pCompMat->pos.z;

        g_fxMan.FxRwMatrixDestroy(pCompMat);
    }
}

bool FxSystem_c::GetBoundingSphereWld(FxSphere_c* bSphere)
{
    if (!m_boundingSphere)
        return false;

    rw::Matrix* pCompositeMat = g_fxMan.FxRwMatrixCreate();
    GetCompositeMatrix(pCompositeMat);

    rw::V3d::transformPoints(&bSphere->m_center, &m_boundingSphere->m_center, 1, pCompositeMat);
    bSphere->m_radius = m_boundingSphere->m_radius;

    g_fxMan.FxRwMatrixDestroy(pCompositeMat);

    return true;
}

void FxSystem_c::SetBoundingSphere(FxSphere_c* bSphere)
{
    if (bSphere)
    {
        if (m_boundingSphere == NULL)
            m_boundingSphere = new (1) FxSphere_c;

        *m_boundingSphere = *bSphere;
    }
    else
    {
        if (m_boundingSphere)
        {
            delete m_boundingSphere;
            m_boundingSphere = NULL;
        }
    }
}

void FxSystem_c::SetMustCreatePrts(bool on)
{
    m_mustCreatePrts = on;
}

void FxSystem_c::DoFxAudio(CVector fxPos)
{
    // optimisation: the names' hashes are worked out once, not for every system each frame
    static const uint32 hash_fire = CKeyGen::GetUppercaseKey("fire");
    static const uint32 hash_fireMed = CKeyGen::GetUppercaseKey("fire_med");
    static const uint32 hash_fireLarge = CKeyGen::GetUppercaseKey("fire_large");
    static const uint32 hash_fireCar = CKeyGen::GetUppercaseKey("fire_car");
    static const uint32 hash_fireBike = CKeyGen::GetUppercaseKey("fire_bike");
    static const uint32 hash_Flame = CKeyGen::GetUppercaseKey("Flame");
    static const uint32 hash_molotovFlame = CKeyGen::GetUppercaseKey("molotov_flame");
    static const uint32 hash_waterHydrant = CKeyGen::GetUppercaseKey("water_hydrant");
    static const uint32 hash_waterFountain = CKeyGen::GetUppercaseKey("water_fountain");
    static const uint32 hash_waterFountainTimed = CKeyGen::GetUppercaseKey("water_fnt_tme");
    static const uint32 hash_smokeFlare = CKeyGen::GetUppercaseKey("smoke_flare");
    static const uint32 hash_teargas = CKeyGen::GetUppercaseKey("teargas");
    static const uint32 hash_heliDust = CKeyGen::GetUppercaseKey("heli_dust");

    if (m_bpPtr->m_hashName == hash_fire)
        m_FireAudioEntity.AddAudioEvent(AUDIO_EVENT_FIRE, fxPos);

    if (m_bpPtr->m_hashName == hash_fireMed)
        m_FireAudioEntity.AddAudioEvent(AUDIO_EVENT_FIRE_MEDIUM, fxPos);

    if (m_bpPtr->m_hashName == hash_fireLarge)
        m_FireAudioEntity.AddAudioEvent(AUDIO_EVENT_FIRE_LARGE, fxPos);

    if (m_bpPtr->m_hashName == hash_fireCar)
        m_FireAudioEntity.AddAudioEvent(AUDIO_EVENT_FIRE_CAR, fxPos);

    if (m_bpPtr->m_hashName == hash_fireBike)
        m_FireAudioEntity.AddAudioEvent(AUDIO_EVENT_FIRE_BIKE, fxPos);

    if (m_bpPtr->m_hashName == hash_Flame)
        m_FireAudioEntity.AddAudioEvent(AUDIO_EVENT_FIRE_FLAME, fxPos);

    if (m_bpPtr->m_hashName == hash_molotovFlame)
        m_FireAudioEntity.AddAudioEvent(AUDIO_EVENT_FIRE_MOLOTOV_FLAME, fxPos);

    if (m_bpPtr->m_hashName == hash_waterHydrant)
        m_FireAudioEntity.AddAudioEvent(AUDIO_EVENT_FIRE_HYDRANT, fxPos);

    if (m_bpPtr->m_hashName == hash_waterFountain)
        m_FireAudioEntity.AddAudioEvent(AUDIO_EVENT_FIRE_HYDRANT, fxPos);

    if (m_bpPtr->m_hashName == hash_waterFountainTimed)
        m_FireAudioEntity.AddAudioEvent(AUDIO_EVENT_FIRE_HYDRANT, fxPos);

    if (m_bpPtr->m_hashName == hash_smokeFlare)
        m_FireAudioEntity.AddAudioEvent(AUDIO_EVENT_SMOKE_FLARE, fxPos);

    if (m_bpPtr->m_hashName == hash_teargas)
        m_FireAudioEntity.AddAudioEvent(AUDIO_EVENT_TEARGAS, fxPos);

    if (m_bpPtr->m_hashName == hash_heliDust)
        m_FireAudioEntity.AddAudioEvent(AUDIO_EVENT_HELI_DUST, fxPos);
}

void FxSystem_c::AttachToBone(CEntity* pEntity, int32 boneTag)
{
    rw::HAnimHierarchy* pHierarchy = GetAnimHierarchyFromSkinClump((rw::Clump*)pEntity->m_pRwObject);
    m_parentMat = &pHierarchy->matrices[pHierarchy->getIndex(boneTag)];
}
