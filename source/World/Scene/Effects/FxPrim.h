#pragma once

#include "../../../Core/Templates/ItemList.h"
#include "../../../Core/_types.h"
#include "FxInfo.h"
#include "FxSystem.h"

#define FX_PRIM_EMITTER 0            // only emitters exist

#define FX_NUM_BLEND_FUNCTIONS 11
#define FX_NUM_MATRIX_VALUES 12            // right, up, at, pos, as signed 16-bit fractions of FX_MATRIX_SCALE
#define FX_MATRIX_SCALE 32767.0f
#define FX_MAX_PRIMS 8
#define FX_NUM_PRIM_TEXTURES 4

class FxPrim_c;
class FxPrtMult_c;
class FxSystem_c;

extern rw::BlendFunction g_blendFunctions[FX_NUM_BLEND_FUNCTIONS];

class Particle_c : public ListItem_c
{};

class FxPrimBP_c
{
    friend class FxManager_c;
    friend class FxSystemBP_c;
    friend class FxSystem_c;
    friend class FxEmitter_c;

protected:
    int8 m_type;
    int8 m_srcBlendId;
    int8 m_dstBlendId;
    bool m_alphaOn;
    int16* m_matVals_i16;
    rw::Texture* m_texturePtr;
    rw::Texture* m_texturePtr2;
    rw::Texture* m_texturePtr3;
    rw::Texture* m_texturePtr4;
    int32 m_txdIndex;
    List_c m_particleList;
    FxInfoManager_c m_fxInfoMan;
    FxPrimBP_c();
    virtual ~FxPrimBP_c() = 0;
    virtual bool Load(FILE* fileId, int32 version, FxName32_t* textureInfo) = 0;
    virtual bool LoadTextures(FxName32_t*, int32) = 0;
    virtual FxPrim_c* CreateInstance() = 0;
    virtual int32 Update(float) = 0;
    virtual void BeforeRender() = 0;
    virtual void Render(rw::Camera*, uint32, float, bool) = 0;
    virtual bool FreePrtFromPrim(FxSystem_c*) = 0;
    void GetRWMatrix(rw::Matrix* mat);
};

class FxPrim_c
{
    friend class FxSystem_c;

protected:
    FxPrimBP_c* m_bpPtr;
    FxSystem_c* m_fxSysPtr;
    bool m_enabled;
    FxPrim_c();
    virtual ~FxPrim_c() = 0;
    virtual bool Init(FxPrimBP_c*, FxSystem_c*) = 0;
    virtual void Update(float, float) = 0;
    virtual void Reset() = 0;
    virtual void AddParticle(rw::V3d*, rw::V3d*, float, FxPrtMult_c*, float, float, bool) = 0;
    virtual void AddParticle(rw::Matrix*, rw::V3d*, float, FxPrtMult_c*, float, float, bool) = 0;
    void Enable(bool on);
};
