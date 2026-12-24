#pragma once

#include "../../../Audio/Entities/AEFireAudioEntity.h"
#include "../../../Core/Templates/ItemList.h"
#include "../../../Core/_types.h"

#include <stddef.h>

class CEntity;
class CVector;
class FxPrimBP_c;
class FxPrim_c;
class FxPrtMult_c;
class Particle_c;

typedef void (*particleCB)(Particle_c*, int32, void**);

typedef struct
{
    char txt[32];
} FxName32_t;

class FxBox_c
{
public:
    float minX;
    float maxX;
    float minY;
    float maxY;
    float minZ;
    float maxZ;
};

class FxPlane_c
{
public:
    rw::V3d m_normal;
    float m_dist;
};

class FxSphere_c
{
public:
    rw::V3d m_center;
    float m_radius;
    int32 m_lastPlaneRejected;
    FxSphere_c();
    static void* operator new(size_t nSize, int32 allocMethod);
    static void operator delete(void* pMem);
    static void operator delete(void* pMem, int32 allocMethod);
    bool IsCollision(FxSphere_c* sphere);
    float GetDistToPlane(FxPlane_c* plane);
};

// FxFrustumInfo_c's planes: the camera's four side planes (RwCamera's frustumPlanes from the third)
#define FX_NUM_FRUSTUM_PLANES 4

class FxFrustumInfo_c
{
public:
    FxSphere_c m_boundingSphere;
    FxPlane_c m_planes[FX_NUM_FRUSTUM_PLANES];
    int32 IsCollision(FxSphere_c* sphere);
};

// FxSystemBP_c::m_playMode, what a system does at the end of its length
#define FX_PLAY_ONCE 0      // stops (and is never culled by distance)
#define FX_PLAY_ONCE_HOLD 1 // stays on its last frame
#define FX_PLAY_LOOP 2      // starts again, after a random interval if the blueprint has one
#define FX_PLAY_IN_RANGE 3  // stops, and plays again when the camera comes back within its cull distance

// FxSystem_c::m_playStatus and m_killStatus
#define FX_PLAYING 0
#define FX_STOPPED 1
#define FX_PAUSED 2
#define FX_NOT_KILLED 0
#define FX_KILL_WHEN_DONE 1 // PlayAndKill: killed once it stops
#define FX_KILL 2           // to be killed: the next update marks it killed
#define FX_KILLED 3         // the manager deletes it (an emitter's live particles set it back to FX_KILL)

class FxSystemBP_c : public ListItem_c
{
    // FxManager_c updates, renders and frees the blueprints; FxSystem_c reads its blueprint
    friend class FxManager_c;
    friend class FxSystem_c;
    // the particles' lifetimes go by the blueprint's length
    friend class FxEmitterBP_c;
    friend class FxEmitter_c;

    uint32 m_hashName;
    float m_length;
    float m_loopIntervalMin;
    float m_loopIntervalMax;
    uint16 m_cullDist_ui16;
    int8 m_playMode;
    int8 m_numFxPrimBPs;
    FxPrimBP_c** m_fxPrimBPPtrs;
    FxSphere_c* m_boundingSphere;

public:
    FxSystemBP_c();
    ~FxSystemBP_c();
    static void* operator new(size_t nSize);

private:
    bool Load(const char* filename, FILE* fileId, int32 version);
    int32 Update(float deltaTime);
    void Render(rw::Camera* camPtr, float brightness, bool doHeatHaze);
    bool FreePrtFromSystem(FxSystem_c* pFxSys);

public:
    void SetBoundingSphere(rw::V3d* center, float radius);
};

// FxSystem_c's rate and time multipliers (m_rateMult_ui16, m_timeMult_ui16) are in 1000ths
#define FX_MULT_ONE 1000
#define FX_MULT_SCALE 1000.0f
// AddParticle: a particle is dropped this percent of the time at low and at medium quality, and the systems are made
// with these rate multipliers there
#define FX_LOW_QUALITY_SKIP_PERCENT 50
#define FX_MEDIUM_QUALITY_SKIP_PERCENT 25
#define FX_LOW_QUALITY_RATE 0.5f
#define FX_MEDIUM_QUALITY_RATE 0.75f
// AddParticle's arguments as most callers pass them: no z rotation (any negative zRot), and a light multiplier over
// the usual limit, so the particle is at full brightness
#define FX_NO_ZROT -1.0f
#define FX_LIGHT_MULT_FULL 1.2f
#define FX_LIGHT_MULT_LIMIT 0.6f
// GetBoundingBox's starting extents, before the particles grow it
#define FX_BOUNDING_BOX_EXTENT 999999.0f

class FxSystem_c : public ListItem_c
{
    // FxManager_c creates, updates and destroys the systems
    friend class FxManager_c;
    // particles are created from, and timed by, their system
    friend class FxEmitterBP_c;
    friend class FxEmitter_c;
    // entity systems drop their parent matrix when the entity goes
    friend class Fx_c;

    FxSystemBP_c* m_bpPtr;
    rw::Matrix* m_parentMat;
    rw::Matrix m_offsetMat;
    int8 m_playStatus;
    int8 m_killStatus;
    bool m_useConstTime;
    float m_currTime;
    float m_distToCam;
    uint16 m_constTime_ui16;
    uint16 m_rateMult_ui16;
    uint16 m_timeMult_ui16;
    bool m_allocatedParentMat : 1;
    bool m_createLocal : 1;
    bool m_useZTest : 1;
    bool m_stopParticleCreation : 1;
    bool m_prevCulled : 1;
    bool m_mustCreatePrts : 1;
    float m_loopInterval;
    rw::V3d m_velAdd;
    FxSphere_c* m_boundingSphere;
    FxPrim_c** m_fxPrimPtrs;
    CAEFireAudioEntity m_FireAudioEntity;

public:
    void AttachToBone(CEntity* pEntity, int32 boneTag);
    FxSystem_c();
    ~FxSystem_c();
    void Play();
    void Pause();
    void Stop();
    void PlayAndKill();
    void Kill();
    void AddParticle(rw::V3d* pos, rw::V3d* vel, float timeSince, FxPrtMult_c* fxMults, float zRot, float lightMult, float lightMultLimit, bool createLocal);
    void AddParticle(rw::Matrix* mat, rw::V3d* vel, float timeSince, FxPrtMult_c* fxMults, float zRot, float lightMult, float lightMultLimit, bool createLocal);
    void EnablePrim(int32 primId, bool on);
    void SetMatrix(rw::Matrix* mat);
    void SetOffsetPos(rw::V3d* pos);
    void SetConstTime(bool on, float time);
    void SetRateMult(float rateMult);
    void SetVelAdd(rw::V3d* vel);
    void CopyParentMatrix();
    void GetCompositeMatrix(rw::Matrix* compMat);
    int32 GetPlayStatus();
    void SetLocalParticles(bool on);
    int32 ForAllParticles(particleCB particleCB, void* userPtr);
    static void UpdateBoundingBoxCB(Particle_c* prtPtr, int32 type, void** userPtr);
    void GetBoundingBox(FxBox_c* bBox);
    bool GetBoundingSphereWld(FxSphere_c* bSphere);
    void SetBoundingSphere(FxSphere_c* bSphere);
    void SetMustCreatePrts(bool on);

private:
    bool Init(FxSystemBP_c* fxSysBPPtr, rw::Matrix* offsetMat, rw::Matrix* parentMat);
    void Exit();
    bool Update(rw::Camera* camPtr, float deltaTime);
    bool IsVisible();
    void DoFxAudio(CVector fxPos);
};
