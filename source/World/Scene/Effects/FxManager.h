#pragma once

#include "../../../Core/Templates/ItemList.h"
#include "../../../Core/_types.h"
#include "FxMem.h"
#include "FxSystem.h"

#define FX_NUM_TEMP_MATRICES 8                                            // FxRwMatrixCreate's matrices
#define FX_NUM_EMITTER_PARTICLES 1000                                     // the particles all emitters share
#define FX_RAND_SIGNED() (((rand() % 10000) * 0.0002f) - 1.0f)            // in [-1, 1)

class FxEmitterPrt_c;
class Particle_c;

class FxManager_c
{
    friend class FxEmitterBP_c;
    friend class FxEmitter_c;
    friend class FxInfoWind_c;

    List_c m_fxSystemBPList;
    List_c m_fxSystemList;
    FxEmitterPrt_c* m_emitterParticles;
    List_c m_emitterParticleList;
    int32 m_txdIndex;
    rw::V3d* m_windDir;
    float* m_windStrength;
    FxFrustumInfo_c m_frustumInfo;
    int32 m_currTempMatrix;
    rw::Matrix* m_pFxMatrices[FX_NUM_TEMP_MATRICES];            // a stack: FxRwMatrixCreate takes the next, FxRwMatrixDestroy gives back the last

public:
    FxMemoryPool_c m_fxMemPool;
    bool m_foundHeatHazeInfo;
    FxManager_c();
    ~FxManager_c();
    bool Init();
    void Exit();
    void Update(rw::Camera* camPtr, float deltaTime);
    void BeforeRender();
    void Render(rw::Camera* camPtr, bool doHeatHaze);
    bool LoadFxProject(const char* filename);
    FxSystem_c* CreateFxSystem(const char* bpName, rw::Matrix* offsetMat, rw::Matrix* parentMat, bool forceCreation);
    FxSystem_c* CreateFxSystem(const char* bpName, rw::V3d* offsetPos, rw::Matrix* parentMat, bool forceCreation);
    FxSystem_c* CreateFxSystem(FxSystemBP_c* fxSysBPPtr, rw::Matrix* offsetMat, rw::Matrix* parentMat, bool forceCreation);
    FxSystem_c* CreateFxSystem(FxSystemBP_c* fxSysBPPtr, rw::V3d* offsetPos, rw::Matrix* parentMat, bool forceCreation);
    void DestroyFxSystem(FxSystem_c* fxSysPtr);
    void DestroyAllFxSystems();
    // before the matrix goes: the systems on it stay where they are
    void DetachFxSystems(const rw::Matrix* pParentMat);
    FxSystemBP_c* FindFxSystemBP(const char* name);
    void SetWindData(rw::V3d* dir, float* strength);
    FxFrustumInfo_c* GetFrustumInfo();
    rw::Matrix* FxRwMatrixCreate();
    void FxRwMatrixDestroy(rw::Matrix* pTempMatrix);

private:
    bool ShouldCreate(FxSystemBP_c* fxSysBPPtr, rw::Matrix* offsetMat, rw::Matrix* parentMat, bool forceCreation);
    FxSystemBP_c* LoadFxSystemBP(const char* filename, FILE* fileId);
    Particle_c* GetParticle(int8 primType);
    void ReturnParticle(FxEmitterPrt_c* prtPtr);
    void CalcFrustumInfo(rw::Camera* camPtr);
    void FreeUpParticle();
};

extern FxManager_c g_fxMan;
