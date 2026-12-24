#pragma once

#include "../../../Core/_types.h"
#include "FxInterp.h"
#include "FxManager.h"

#include <stddef.h>

class FxInfo_c;

// the room GetValue's key values have (an info's keys have up to 9 attributes)
#define FX_INFO_MAX_ATTRIBS 16

// FxInfo_c::m_type values. The high bits are the group: 0x1000 emission, 0x2000 movement, 0x4000 and up render
#define FX_INFO_EMISSION_GROUP 0x1000
#define FX_INFO_MOVEMENT_GROUP 0x2000
#define FX_INFO_RENDER_GROUP 0x4000  // the first render group (0x8000 is the other)
#define FX_INFO_RENDER_GROUP2 0x8000 // the other render group (smoke)
#define FX_INFO_RENDER_GROUPS 0xC000
#define FX_INFO_EMRATE_DATA 0x1001
#define FX_INFO_EMSIZE_DATA 0x1004
#define FX_INFO_EMSPEED_DATA 0x1008
#define FX_INFO_EMDIR_DATA 0x1010
#define FX_INFO_EMANGLE_DATA 0x1020
#define FX_INFO_EMLIFE_DATA 0x1040
#define FX_INFO_EMPOS_DATA 0x1080
#define FX_INFO_EMWEATHER_DATA 0x1100
#define FX_INFO_EMROTATION_DATA 0x1200
#define FX_INFO_NOISE_DATA 0x2001
#define FX_INFO_FORCE_DATA 0x2002
#define FX_INFO_FRICTION_DATA 0x2004
#define FX_INFO_ATTRACTPT_DATA 0x2008
#define FX_INFO_ATTRACTLINE_DATA 0x2010
#define FX_INFO_GROUNDCOLLIDE_DATA 0x2020
#define FX_INFO_WIND_DATA 0x2040
#define FX_INFO_JITTER_DATA 0x2080
#define FX_INFO_ROTSPEED_DATA 0x2100
#define FX_INFO_FLOAT_DATA 0x2200
#define FX_INFO_UNDERWATER_DATA 0x2400
#define FX_INFO_COLOUR_DATA 0x4001
#define FX_INFO_SIZE_DATA 0x4002
#define FX_INFO_SPRITERECT_DATA 0x4004
#define FX_INFO_HEATHAZE_DATA 0x4008
#define FX_INFO_TRAIL_DATA 0x4010
#define FX_INFO_FLAT_DATA 0x4020
#define FX_INFO_DIR_DATA 0x4040
#define FX_INFO_ANIMTEX_DATA 0x4080
#define FX_INFO_COLOURRANGE_DATA 0x4100
#define FX_INFO_SELFLIT_DATA 0x4200
#define FX_INFO_COLOURBRIGHT_DATA 0x4400
#define FX_INFO_SMOKE_DATA 0x8001

typedef struct
{
    float count;
    float radius;
    rw::V3d sizeMin;
    rw::V3d sizeMax;
    rw::V2d speed;
    rw::V3d dir;
    rw::V2d angle;
    rw::V2d life;
    rw::V3d pos;
    float rot[2];
    float weather[4];
} EmissionInfo_t;

typedef struct
{
    rw::V3d pos;
    rw::V3d vel;
    float rot[4];
    bool hasFloatInfo;
    bool hasUnderwaterInfo;
} MovementInfo_t;

// RenderInfo_t::colId, how colour2 varies a particle's colour
#define FX_COLOUR_PLAIN 0
#define FX_COLOUR_RANGE 1  // FxInfoColourRange_c: a random blend towards colour2
#define FX_COLOUR_BRIGHT 2 // FxInfoColourBright_c: a random brightness change of up to colour2.alpha

// RenderInfo_t::trailId
#define FX_TRAIL_NONE 0
#define FX_TRAIL 1
#define FX_TRAIL_CAMERA_RELATIVE 2 // the trail's previous point follows the camera's movement

typedef struct
{
    rw::RGBA colour;
    rw::RGBA colour2;
    int32 colId;
    rw::V2d size;
    rw::V2d sizeBias;
    rw::V4d spriteRect;
    int32 trailId;
    float trailTime;
    bool hasAnimTextures;
    int8 currTexId;
    bool hasHeatHaze;
    bool isSelfLit;
    rw::Matrix flatMat;
    bool isFlat;
    bool hasDir;
    bool useVel;
    int8 smokeType;
    rw::V3d dirVec;
    float smokeRed;
    float smokeGreen;
    float smokeBlue;
    float smokeAlpha;
    float smokeBright;
    float smokeSize;
    float smokeTime;
} RenderInfo_t;

class FxInfo_c
{
    // FxInfoManager_c's Process*Info and FxEmitterBP_c::IsFxInfoPresent pick the infos by type
    friend class FxInfoManager_c;
    friend class FxEmitterBP_c;

protected:
    uint16 m_type;
    bool m_timeModeParticle;
    virtual ~FxInfo_c() = 0;
    virtual void Load(FILE*, int32) = 0;
    virtual void GetValue(float, float, float, float, bool, void*) = 0;
};

class FxInfoManager_c
{
    // FxEmitterBP_c::IsFxInfoPresent walks the infos
    friend class FxEmitterBP_c;

    int32 m_numFxInfos;
    FxInfo_c** m_fxInfoPtrs;
    int8 m_movementOffset;
    int8 m_renderOffset;

public:
    ~FxInfoManager_c();
    void Load(FILE* fileId, int32 version);
    FxInfo_c* AddFxInfo(int32 type);
    void ProcessEmissionInfo(float st, float dt, float len, bool useConst, EmissionInfo_t* emissionInfo);
    void ProcessMovementInfo(float st, float pt, float dt, float len, bool useConst, MovementInfo_t* movementInfo);
    void ProcessRenderInfo(float st, float pt, float dt, float len, bool useConst, RenderInfo_t* renderInfo);
};

class FxInfoEmRate_c : public FxInfo_c
{
    FxInterpInfoFloat_c m_interpInfo;

public:
    FxInfoEmRate_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoEmSize_c : public FxInfo_c
{
    FxInterpInfo32_c m_interpInfo;

public:
    FxInfoEmSize_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoEmSpeed_c : public FxInfo_c
{
    FxInterpInfo32_c m_interpInfo;

public:
    FxInfoEmSpeed_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoEmDir_c : public FxInfo_c
{
    FxInterpInfo32_c m_interpInfo;

public:
    FxInfoEmDir_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoEmAngle_c : public FxInfo_c
{
    FxInterpInfoFloat_c m_interpInfo;

public:
    FxInfoEmAngle_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoEmLife_c : public FxInfo_c
{
    FxInterpInfoU255_c m_interpInfo;

public:
    FxInfoEmLife_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoEmPos_c : public FxInfo_c
{
    FxInterpInfoFloat_c m_interpInfo;

public:
    FxInfoEmPos_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoEmWeather_c : public FxInfo_c
{
    FxInterpInfoFloat_c m_interpInfo;

public:
    FxInfoEmWeather_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoEmRotation_c : public FxInfo_c
{
    FxInterpInfoFloat_c m_interpInfo;

public:
    FxInfoEmRotation_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoNoise_c : public FxInfo_c
{
    FxInterpInfo32_c m_interpInfo;

public:
    FxInfoNoise_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoForce_c : public FxInfo_c
{
    FxInterpInfo32_c m_interpInfo;

public:
    FxInfoForce_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoFriction_c : public FxInfo_c
{
    FxInterpInfo32_c m_interpInfo;

public:
    FxInfoFriction_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoAttractPt_c : public FxInfo_c
{
    FxInterpInfo32_c m_interpInfo;

public:
    FxInfoAttractPt_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoAttractLine_c : public FxInfo_c
{
    FxInterpInfo32_c m_interpInfo;

public:
    FxInfoAttractLine_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoGroundCollide_c : public FxInfo_c
{
    FxInterpInfo32_c m_interpInfo;

public:
    FxInfoGroundCollide_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoWind_c : public FxInfo_c
{
    FxInterpInfo32_c m_interpInfo;

public:
    FxInfoWind_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoJitter_c : public FxInfo_c
{
    FxInterpInfo32_c m_interpInfo;

public:
    FxInfoJitter_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoRotSpeed_c : public FxInfo_c
{
    FxInterpInfoFloat_c m_interpInfo;

public:
    FxInfoRotSpeed_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoFloat_c : public FxInfo_c
{
    FxInterpInfoFloat_c m_interpInfo;

public:
    FxInfoFloat_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoUnderwater_c : public FxInfo_c
{
    FxInterpInfoU255_c m_interpInfo;

public:
    FxInfoUnderwater_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoColour_c : public FxInfo_c
{
    FxInterpInfoU255_c m_interpInfo;

public:
    FxInfoColour_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoSize_c : public FxInfo_c
{
    FxInterpInfo32_c m_interpInfo;

public:
    FxInfoSize_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoSpriteRect_c : public FxInfo_c
{
    FxInterpInfo255_c m_interpInfo;

public:
    FxInfoSpriteRect_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoHeatHaze_c : public FxInfo_c
{
    FxInterpInfo255_c m_interpInfo;

public:
    FxInfoHeatHaze_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoTrail_c : public FxInfo_c
{
    FxInterpInfoU255_c m_interpInfo;

public:
    FxInfoTrail_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoFlat_c : public FxInfo_c
{
    FxInterpInfoFloat_c m_interpInfo;

public:
    FxInfoFlat_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoDir_c : public FxInfo_c
{
    FxInterpInfoFloat_c m_interpInfo;

public:
    FxInfoDir_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoAnimTexture_c : public FxInfo_c
{
    FxInterpInfo32_c m_interpInfo;

public:
    FxInfoAnimTexture_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoColourRange_c : public FxInfo_c
{
    FxInterpInfoU255_c m_interpInfo;

public:
    FxInfoColourRange_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoSelfLit_c : public FxInfo_c
{
    FxInterpInfoU255_c m_interpInfo;

public:
    FxInfoSelfLit_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoColourBright_c : public FxInfo_c
{
    FxInterpInfoU255_c m_interpInfo;

public:
    FxInfoColourBright_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};

class FxInfoSmoke_c : public FxInfo_c
{
    FxInterpInfoU255_c m_interpInfo;

public:
    FxInfoSmoke_c();
    static void* operator new(size_t nSize)
    {
        return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
    }

private:
    virtual void Load(FILE* fileId, int32 version);
    virtual void GetValue(float st, float pt, float dt, float len, bool useConst, void* settings);
};
