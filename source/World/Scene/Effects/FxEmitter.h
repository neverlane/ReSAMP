#pragma once

#include "FxPrim.h"

class FxSystem_c;

// in 255ths, the brightness in percent
#define FX_PRT_MULT_ONE 255
#define FX_PRT_MULT_SCALE 255.0f
#define FX_PRT_BRIGHTNESS_SCALE 100.0f
#define FX_PRT_FULL_BRIGHTNESS 100
#define FX_PRT_NO_ZROT 255
#define FX_LOD_SCALE 64.0f            // FxEmitterBP_c's LOD distances (m_lodStart_ui16, m_lodEnd_ui16) are in 64ths

class FxEmitterPrt_c : public Particle_c
{
    friend class FxManager_c;
    friend class FxSystem_c;
    friend class FxEmitterBP_c;
    friend class FxEmitter_c;

    float m_life;
    float m_currLife;
    rw::V3d m_pos;
    rw::V3d m_vel;
    FxSystem_c* m_fxSysPtr;
    // FxPrtMult_c's multipliers in 255ths (255: 1, left out when rendering)
    uint8 m_multR;
    uint8 m_multG;
    uint8 m_multB;
    uint8 m_multA;
    uint8 m_multSize;
    uint8 m_multRot;
    uint8 m_randR;
    uint8 m_randG;
    uint8 m_randB;
    uint8 m_brightness;            // percent (above 100: the system's brightness instead)
    uint8 m_zRot;                  // in 2-degree steps; 255: none (m_currRot runs free)
    bool m_localToSystem;
    float m_currRot;

public:
    static void* operator new[](size_t nSize);
};

class FxEmitterBP_c : public FxPrimBP_c
{
    friend class FxSystemBP_c;
    friend class FxEmitter_c;

    uint16 m_lodStart_ui16;
    uint16 m_lodEnd_ui16;
    bool m_hasHeatHazeFxInfo;
    bool m_isSoft;            // smoke, dust, fire, steam or splashes facing the camera: soft particles (LoadTextures)
    int32 m_firstDrawn;
    int32 m_numDrawn;

public:
    FxEmitterBP_c();
    virtual ~FxEmitterBP_c();
    static void* operator new(size_t nSize);
    virtual bool Load(FILE* fileId, int32 version, FxName32_t* textureInfo);
    virtual bool LoadTextures(FxName32_t* textureInfo, int32 version);
    virtual FxPrim_c* CreateInstance();
    virtual int32 Update(float deltaTime);
    virtual void BeforeRender();
    static void ClearDrawn();
    virtual void Render(rw::Camera* camPtr, uint32 txdHashKey, float brightness, bool doHeatHaze);
    void RenderHeatHaze(rw::Camera* camPtr, uint32 txdHashKey, float brightness);
    bool HasSoftParticles();
    static void WarmUpSoft(rw::Camera* camPtr);
    virtual bool FreePrtFromPrim(FxSystem_c* pFxSys);
    bool UpdateParticle(float deltaTime, FxEmitterPrt_c* prtPtr);
    bool IsFxInfoPresent(int32 type);
    bool CanBeSoft(FxName32_t* textureInfo, int32 version);
};

class FxEmitter_c : public FxPrim_c
{
    float m_particleCount;

private:
    virtual bool Init(FxPrimBP_c* fxPrimBPPtr, FxSystem_c* fxSysPtr);
    virtual void Update(float currTime, float deltaTime);
    virtual void Reset();
    virtual void AddParticle(rw::V3d* pos, rw::V3d* vel, float timeSince, FxPrtMult_c* fxMults, float zRot, float brightness, bool createLocal);
    virtual void AddParticle(rw::Matrix* mat, rw::V3d* vel, float timeSince, FxPrtMult_c* fxMults, float zRot, float brightness, bool createLocal);
    void CreateParticles(float currTime, float deltaTime);
    FxEmitterPrt_c* CreateParticle(EmissionInfo_t* emissionInfo, rw::Matrix* wldMat, rw::V3d* velOverride, float timeSince, FxPrtMult_c* fxMults, float brightness,
                                   bool createLocal);
};

void RenderBegin(rw::Raster* pRaster, rw::Matrix* pMatrix, uint32 rwFlags);
void RenderAddTri(float x1, float y1, float z1, float x2, float y2, float z2, float x3, float y3, float z3, float u1, float v1, float u2, float v2, float u3, float v3, int32 r1,
                  int32 g1, int32 b1, int32 a1, int32 r2, int32 g2, int32 b2, int32 a2, int32 r3, int32 g3, int32 b3, int32 a3);
void RenderEnd();
void AddFxOutline(rw::Texture* pTexture);            // finds what of the texture shows, before it's drawn
