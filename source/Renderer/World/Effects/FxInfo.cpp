#include "FxInfo.h"

#include "../../../Collision/ColPoint.h"
#include "../../../Core/Maths/Maths.h"
#include "../../../Core/Maths/Vector.h"
#include "../../../World/World.h"

#include <tracy/Tracy.hpp>

#include <stdlib.h>

// a frame at 30 fps, in seconds
#define FX_RANDOM_WALK_STEP (1.0f / 30.0f)

void FindClosestPtOnLine(rw::V3d* res, rw::V3d* lineA, rw::V3d* lineB, rw::V3d* pt)
{
    rw::V3d ab;
    ab = rw::sub(*lineB, *lineA);

    float d = ((pt->z - lineA->z) * (lineB->z - lineA->z) + (pt->y - lineA->y) * (lineB->y - lineA->y) + (pt->x - lineA->x) * (lineB->x - lineA->x)) /
              (ab.z * ab.z + ab.y * ab.y + ab.x * ab.x);

    if (d < 0.0f)
        d = 0.0f;
    else if (d > 1.0f)
        d = 1.0f;

    res->x = lineA->x + (lineB->x - lineA->x) * d;
    res->y = lineA->y + (lineB->y - lineA->y) * d;
    res->z = lineA->z + (lineB->z - lineA->z) * d;
}

FxInfo_c::~FxInfo_c() {}

FxInfoManager_c::~FxInfoManager_c() {}

FxInfo_c* FxInfoManager_c::AddFxInfo(int32 type)
{
    switch (type)
    {
        case FX_INFO_EMRATE_DATA:
        {
            FxInfoEmRate_c* fxInfo = new FxInfoEmRate_c;
            return fxInfo;
        }
        case FX_INFO_EMSIZE_DATA:
        {
            FxInfoEmSize_c* fxInfo = new FxInfoEmSize_c;
            return fxInfo;
        }
        case FX_INFO_EMSPEED_DATA:
        {
            FxInfoEmSpeed_c* fxInfo = new FxInfoEmSpeed_c;
            return fxInfo;
        }
        case FX_INFO_EMDIR_DATA:
        {
            FxInfoEmDir_c* fxInfo = new FxInfoEmDir_c;
            return fxInfo;
        }
        case FX_INFO_EMANGLE_DATA:
        {
            FxInfoEmAngle_c* fxInfo = new FxInfoEmAngle_c;
            return fxInfo;
        }
        case FX_INFO_EMLIFE_DATA:
        {
            FxInfoEmLife_c* fxInfo = new FxInfoEmLife_c;
            return fxInfo;
        }
        case FX_INFO_EMPOS_DATA:
        {
            FxInfoEmPos_c* fxInfo = new FxInfoEmPos_c;
            return fxInfo;
        }
        case FX_INFO_EMWEATHER_DATA:
        {
            FxInfoEmWeather_c* fxInfo = new FxInfoEmWeather_c;
            return fxInfo;
        }
        case FX_INFO_EMROTATION_DATA:
        {
            FxInfoEmRotation_c* fxInfo = new FxInfoEmRotation_c;
            return fxInfo;
        }
        case FX_INFO_NOISE_DATA:
        {
            FxInfoNoise_c* fxInfo = new FxInfoNoise_c;
            return fxInfo;
        }
        case FX_INFO_FORCE_DATA:
        {
            FxInfoForce_c* fxInfo = new FxInfoForce_c;
            return fxInfo;
        }
        case FX_INFO_FRICTION_DATA:
        {
            FxInfoFriction_c* fxInfo = new FxInfoFriction_c;
            return fxInfo;
        }
        case FX_INFO_ATTRACTPT_DATA:
        {
            FxInfoAttractPt_c* fxInfo = new FxInfoAttractPt_c;
            return fxInfo;
        }
        case FX_INFO_ATTRACTLINE_DATA:
        {
            FxInfoAttractLine_c* fxInfo = new FxInfoAttractLine_c;
            return fxInfo;
        }
        case FX_INFO_GROUNDCOLLIDE_DATA:
        {
            FxInfoGroundCollide_c* fxInfo = new FxInfoGroundCollide_c;
            return fxInfo;
        }
        case FX_INFO_WIND_DATA:
        {
            FxInfoWind_c* fxInfo = new FxInfoWind_c;
            return fxInfo;
        }
        case FX_INFO_JITTER_DATA:
        {
            FxInfoJitter_c* fxInfo = new FxInfoJitter_c;
            return fxInfo;
        }
        case FX_INFO_ROTSPEED_DATA:
        {
            FxInfoRotSpeed_c* fxInfo = new FxInfoRotSpeed_c;
            return fxInfo;
        }
        case FX_INFO_FLOAT_DATA:
        {
            FxInfoFloat_c* fxInfo = new FxInfoFloat_c;
            return fxInfo;
        }
        case FX_INFO_UNDERWATER_DATA:
        {
            FxInfoUnderwater_c* fxInfo = new FxInfoUnderwater_c;
            return fxInfo;
        }
        case FX_INFO_COLOUR_DATA:
        {
            FxInfoColour_c* fxInfo = new FxInfoColour_c;
            return fxInfo;
        }
        case FX_INFO_SIZE_DATA:
        {
            FxInfoSize_c* fxInfo = new FxInfoSize_c;
            return fxInfo;
        }
        case FX_INFO_SPRITERECT_DATA:
        {
            FxInfoSpriteRect_c* fxInfo = new FxInfoSpriteRect_c;
            return fxInfo;
        }
        case FX_INFO_HEATHAZE_DATA:
        {
            FxInfoHeatHaze_c* fxInfo = new FxInfoHeatHaze_c;
            return fxInfo;
        }
        case FX_INFO_TRAIL_DATA:
        {
            FxInfoTrail_c* fxInfo = new FxInfoTrail_c;
            return fxInfo;
        }
        case FX_INFO_FLAT_DATA:
        {
            FxInfoFlat_c* fxInfo = new FxInfoFlat_c;
            return fxInfo;
        }
        case FX_INFO_DIR_DATA:
        {
            FxInfoDir_c* fxInfo = new FxInfoDir_c;
            return fxInfo;
        }
        case FX_INFO_ANIMTEX_DATA:
        {
            FxInfoAnimTexture_c* fxInfo = new FxInfoAnimTexture_c;
            return fxInfo;
        }
        case FX_INFO_COLOURRANGE_DATA:
        {
            FxInfoColourRange_c* fxInfo = new FxInfoColourRange_c;
            return fxInfo;
        }
        case FX_INFO_SELFLIT_DATA:
        {
            FxInfoSelfLit_c* fxInfo = new FxInfoSelfLit_c;
            return fxInfo;
        }
        case FX_INFO_COLOURBRIGHT_DATA:
        {
            FxInfoColourBright_c* fxInfo = new FxInfoColourBright_c;
            return fxInfo;
        }
        case FX_INFO_SMOKE_DATA:
        {
            FxInfoSmoke_c* fxInfo = new FxInfoSmoke_c;
            return fxInfo;
        }
    }

    return NULL;
}

void FxInfoManager_c::ProcessEmissionInfo(float st, float dt, float len, bool useConst, EmissionInfo_t* emissionInfo)
{
    emissionInfo->count = dt * 10.0f;

    emissionInfo->radius = 0.0f;

    emissionInfo->sizeMin.x = 0.0f;
    emissionInfo->sizeMin.y = 0.0f;
    emissionInfo->sizeMin.z = 0.0f;
    emissionInfo->sizeMax.x = 0.0f;
    emissionInfo->sizeMax.y = 0.0f;
    emissionInfo->sizeMax.z = 0.0f;

    emissionInfo->speed.x = 0.0f;
    emissionInfo->speed.y = 0.0f;

    emissionInfo->dir.x = 0.0f;
    emissionInfo->dir.y = 0.0f;
    emissionInfo->dir.z = 1.0f;

    emissionInfo->angle.x = 0.0f;
    emissionInfo->angle.y = 0.0f;

    emissionInfo->life.x = 1.0f;
    emissionInfo->life.y = 0.0f;

    emissionInfo->pos.x = 0.0f;
    emissionInfo->pos.y = 0.0f;
    emissionInfo->pos.z = 0.0f;

    emissionInfo->rot[0] = 0.0f;
    emissionInfo->rot[1] = 0.0f;

    emissionInfo->weather[0] = 0.0f;
    emissionInfo->weather[1] = 2.0f;
    emissionInfo->weather[2] = 0.0f;
    emissionInfo->weather[3] = 2.0f;

    for (int32 i = 0; i < m_movementOffset; i++)
    {
        if (m_fxInfoPtrs[i]->m_type & FX_INFO_EMISSION_GROUP)
            m_fxInfoPtrs[i]->GetValue(st, 0.0f, dt, len, useConst, emissionInfo);
    }
}

void FxInfoManager_c::ProcessMovementInfo(float st, float pt, float dt, float len, bool useConst, MovementInfo_t* movementInfo)
{
    movementInfo->rot[0] = 0.0f;
    movementInfo->rot[1] = 0.0f;
    movementInfo->rot[2] = 0.0f;
    movementInfo->rot[3] = 0.0f;
    movementInfo->hasFloatInfo = false;
    movementInfo->hasUnderwaterInfo = false;

    for (int32 i = m_movementOffset; i < m_renderOffset; i++)
    {
        if (m_fxInfoPtrs[i]->m_type & FX_INFO_MOVEMENT_GROUP)
            m_fxInfoPtrs[i]->GetValue(st, pt, dt, len, useConst, movementInfo);
    }
}

void FxInfoManager_c::ProcessRenderInfo(float st, float pt, float dt, float len, bool useConst, RenderInfo_t* renderInfo)
{
    renderInfo->colour.red = 255;
    renderInfo->colour.green = 255;
    renderInfo->colour.blue = 255;
    renderInfo->colour.alpha = 255;

    renderInfo->colId = FX_COLOUR_PLAIN;

    renderInfo->size.x = 0.1f;
    renderInfo->size.y = 0.1f;
    renderInfo->sizeBias.x = 0.0f;
    renderInfo->sizeBias.y = 0.0f;

    renderInfo->spriteRect.x = 0.5f;
    renderInfo->spriteRect.y = -0.5f;
    renderInfo->spriteRect.z = 0.5f;
    renderInfo->spriteRect.w = -0.5f;

    renderInfo->hasHeatHaze = false;
    renderInfo->isSelfLit = false;
    renderInfo->isFlat = false;
    renderInfo->hasAnimTextures = false;

    renderInfo->trailId = FX_TRAIL_NONE;
    renderInfo->hasDir = false;
    renderInfo->useVel = false;

    renderInfo->smokeType = -1;

    for (int32 i = m_renderOffset; i < m_numFxInfos; i++)
    {
        if (m_fxInfoPtrs[i]->m_type & FX_INFO_RENDER_GROUP || m_fxInfoPtrs[i]->m_type & FX_INFO_RENDER_GROUP2)
            m_fxInfoPtrs[i]->GetValue(st, pt, dt, len, useConst, renderInfo);
    }
}

FxInfoEmRate_c::FxInfoEmRate_c()
{
    m_type = FX_INFO_EMRATE_DATA;
    m_interpInfo.m_numAttribs = 1;
    m_interpInfo.m_keys = (float**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(float*), FX_MEM_ALIGN);
}

void FxInfoEmRate_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoEmRate_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float startTime = st - dt;
    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, st);

    if (useConst)
    {
        ((EmissionInfo_t*)settings)->count = values[0] * dt;
    }
    else
    {
        if (startTime < 0.0f)
        {
            ((EmissionInfo_t*)settings)->count = m_interpInfo.GetVal(0, len, -startTime);
            ((EmissionInfo_t*)settings)->count += m_interpInfo.GetVal(0, st, startTime + dt);
        }
        else
        {
            ((EmissionInfo_t*)settings)->count = m_interpInfo.GetVal(0, st, dt);
        }
    }
}

FxInfoEmSize_c::FxInfoEmSize_c()
{
    m_type = FX_INFO_EMSIZE_DATA;
    m_interpInfo.m_numAttribs = 7;
    m_interpInfo.m_keys = (int16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(int16*), FX_MEM_ALIGN);
}

void FxInfoEmSize_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoEmSize_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, st);

    ((EmissionInfo_t*)settings)->radius = values[0];
    ((EmissionInfo_t*)settings)->sizeMin.x = values[1];
    ((EmissionInfo_t*)settings)->sizeMax.x = values[2];
    ((EmissionInfo_t*)settings)->sizeMin.y = values[3];
    ((EmissionInfo_t*)settings)->sizeMax.y = values[4];
    ((EmissionInfo_t*)settings)->sizeMin.z = values[5];
    ((EmissionInfo_t*)settings)->sizeMax.z = values[6];
}

FxInfoEmSpeed_c::FxInfoEmSpeed_c()
{
    m_type = FX_INFO_EMSPEED_DATA;
    m_interpInfo.m_numAttribs = 2;
    m_interpInfo.m_keys = (int16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(int16*), FX_MEM_ALIGN);
}

void FxInfoEmSpeed_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoEmSpeed_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, st);

    ((EmissionInfo_t*)settings)->speed.x = values[0];
    ((EmissionInfo_t*)settings)->speed.y = values[1];
}

FxInfoEmDir_c::FxInfoEmDir_c()
{
    m_type = FX_INFO_EMDIR_DATA;
    m_interpInfo.m_numAttribs = 3;
    m_interpInfo.m_keys = (int16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(int16*), FX_MEM_ALIGN);
}

void FxInfoEmDir_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoEmDir_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, st);

    ((EmissionInfo_t*)settings)->dir.x = values[0];
    ((EmissionInfo_t*)settings)->dir.y = values[1];
    ((EmissionInfo_t*)settings)->dir.z = values[2];
}

FxInfoEmAngle_c::FxInfoEmAngle_c()
{
    m_type = FX_INFO_EMANGLE_DATA;
    m_interpInfo.m_numAttribs = 2;
    m_interpInfo.m_keys = (float**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(float*), FX_MEM_ALIGN);
}

void FxInfoEmAngle_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoEmAngle_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, st);

    ((EmissionInfo_t*)settings)->angle.x = values[0];
    ((EmissionInfo_t*)settings)->angle.y = values[1];
}

FxInfoEmLife_c::FxInfoEmLife_c()
{
    m_type = FX_INFO_EMLIFE_DATA;
    m_interpInfo.m_numAttribs = 2;
    m_interpInfo.m_keys = (uint16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(uint16*), FX_MEM_ALIGN);
}

void FxInfoEmLife_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoEmLife_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, st);

    ((EmissionInfo_t*)settings)->life.x = values[0];
    ((EmissionInfo_t*)settings)->life.y = values[1];
}

FxInfoEmPos_c::FxInfoEmPos_c()
{
    m_type = FX_INFO_EMPOS_DATA;
    m_interpInfo.m_numAttribs = 3;
    m_interpInfo.m_keys = (float**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(float*), FX_MEM_ALIGN);
}

void FxInfoEmPos_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoEmPos_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, st);

    ((EmissionInfo_t*)settings)->pos.x = values[0];
    ((EmissionInfo_t*)settings)->pos.y = values[1];
    ((EmissionInfo_t*)settings)->pos.z = values[2];
}

FxInfoEmWeather_c::FxInfoEmWeather_c()
{
    m_type = FX_INFO_EMWEATHER_DATA;
    m_interpInfo.m_numAttribs = 4;
    m_interpInfo.m_keys = (float**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(float*), FX_MEM_ALIGN);
}

void FxInfoEmWeather_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoEmWeather_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, st);

    ((EmissionInfo_t*)settings)->weather[0] = values[0];
    ((EmissionInfo_t*)settings)->weather[1] = values[1];
    ((EmissionInfo_t*)settings)->weather[2] = values[2];
    ((EmissionInfo_t*)settings)->weather[3] = values[3];
}

FxInfoEmRotation_c::FxInfoEmRotation_c()
{
    m_type = FX_INFO_EMROTATION_DATA;
    m_interpInfo.m_numAttribs = 2;
    m_interpInfo.m_keys = (float**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(float*), FX_MEM_ALIGN);
}

void FxInfoEmRotation_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoEmRotation_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, st);

    ((EmissionInfo_t*)settings)->rot[0] = values[0];
    ((EmissionInfo_t*)settings)->rot[1] = values[1];
}

FxInfoNoise_c::FxInfoNoise_c()
{
    m_type = FX_INFO_NOISE_DATA;
    m_interpInfo.m_numAttribs = 1;
    m_interpInfo.m_keys = (int16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(int16*), FX_MEM_ALIGN);
}

void FxInfoNoise_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoNoise_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    rw::V3d randomVec;
    randomVec.x = FX_RAND_SIGNED();
    randomVec.y = FX_RAND_SIGNED();
    randomVec.z = FX_RAND_SIGNED();

    V3dNormalize(&randomVec, &randomVec);
    // a random walk spreads by the root of the step count, so the step goes by the root of dt to stay as at 30 fps
    randomVec = rw::scale(randomVec, values[0] * CMaths::Sqrt(dt * FX_RANDOM_WALK_STEP));

    float origLen = rw::length(*(&((MovementInfo_t*)settings)->vel));

    *(&((MovementInfo_t*)settings)->vel) = rw::add(*(&((MovementInfo_t*)settings)->vel), randomVec);

    if (rw::length(*(&((MovementInfo_t*)settings)->vel)) > 0.0f)
        V3dNormalize(&((MovementInfo_t*)settings)->vel, &((MovementInfo_t*)settings)->vel);

    *(&((MovementInfo_t*)settings)->vel) = rw::scale(*(&((MovementInfo_t*)settings)->vel), origLen);
}

FxInfoForce_c::FxInfoForce_c()
{
    m_type = FX_INFO_FORCE_DATA;
    m_interpInfo.m_numAttribs = 3;
    m_interpInfo.m_keys = (int16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(int16*), FX_MEM_ALIGN);
}

void FxInfoForce_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoForce_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    ((MovementInfo_t*)settings)->vel.x += values[0] * dt;
    ((MovementInfo_t*)settings)->vel.y += values[1] * dt;
    ((MovementInfo_t*)settings)->vel.z += values[2] * dt;
}

FxInfoFriction_c::FxInfoFriction_c()
{
    m_type = FX_INFO_FRICTION_DATA;
    m_interpInfo.m_numAttribs = 1;
    m_interpInfo.m_keys = (int16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(int16*), FX_MEM_ALIGN);
}

void FxInfoFriction_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoFriction_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    float scale = CMaths::Pow(values[0], dt * 50.0f);

    *(&((MovementInfo_t*)settings)->vel) = rw::scale(*(&((MovementInfo_t*)settings)->vel), scale);
}

FxInfoAttractPt_c::FxInfoAttractPt_c()
{
    m_type = FX_INFO_ATTRACTPT_DATA;
    m_interpInfo.m_numAttribs = 4;
    m_interpInfo.m_keys = (int16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(int16*), FX_MEM_ALIGN);
}

void FxInfoAttractPt_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoAttractPt_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    rw::V3d attPos;
    rw::V3d prtToAtt;
    attPos.x = values[0];
    attPos.y = values[1];
    attPos.z = values[2];

    prtToAtt = rw::sub(attPos, *(&((MovementInfo_t*)settings)->pos));

    float dist = rw::length(prtToAtt);
    if (dist > 0.0f)
        V3dNormalize(&prtToAtt, &prtToAtt);

    if (dist > 0.1f)
    {
        prtToAtt = rw::scale(prtToAtt, values[0] * dt);

        *(&((MovementInfo_t*)settings)->vel) = rw::add(*(&((MovementInfo_t*)settings)->vel), prtToAtt);
    }
}

FxInfoAttractLine_c::FxInfoAttractLine_c()
{
    m_type = FX_INFO_ATTRACTLINE_DATA;
    m_interpInfo.m_numAttribs = 7;
    m_interpInfo.m_keys = (int16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(int16*), FX_MEM_ALIGN);
}

void FxInfoAttractLine_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoAttractLine_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    rw::V3d attPos;
    rw::V3d lineA, lineB;

    lineA.x = values[0];
    lineA.y = values[1];
    lineA.z = values[2];

    lineB.x = values[3];
    lineB.y = values[4];
    lineB.z = values[5];

    FindClosestPtOnLine(&attPos, &lineA, &lineB, &((MovementInfo_t*)settings)->pos);

    rw::V3d prtToAtt;
    prtToAtt = rw::sub(attPos, *(&((MovementInfo_t*)settings)->pos));

    float dist = rw::length(prtToAtt);
    if (dist > 0.0f)
        V3dNormalize(&prtToAtt, &prtToAtt);

    if (dist > 0.1f)
    {
        prtToAtt = rw::scale(prtToAtt, values[6] * dt);

        *(&((MovementInfo_t*)settings)->vel) = rw::add(*(&((MovementInfo_t*)settings)->vel), prtToAtt);
    }
}

FxInfoGroundCollide_c::FxInfoGroundCollide_c()
{
    m_type = FX_INFO_GROUNDCOLLIDE_DATA;
    m_interpInfo.m_numAttribs = 3;
    m_interpInfo.m_keys = (int16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(int16*), FX_MEM_ALIGN);
}

void FxInfoGroundCollide_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoGroundCollide_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    ZoneScopedN("fx ground collide");
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    CVector testCoords;
    CColPoint testColPoint;
    CEntity* testEntity;
    bool isCollision;
    float groundLevel;
    rw::V3d groundNormal;

    testCoords.x = ((MovementInfo_t*)settings)->pos.x;
    testCoords.y = ((MovementInfo_t*)settings)->pos.y;
    testCoords.z = ((MovementInfo_t*)settings)->pos.z;

    isCollision =
        CWorld::ProcessVerticalLine(testCoords, testCoords.z - ((MovementInfo_t*)settings)->vel.z, testColPoint, testEntity, true, false, false, false, false, false, NULL);

    if (isCollision)
    {
        groundLevel = testColPoint.GetPosition().z;
        groundNormal = testColPoint.GetNormal();

        if (groundLevel > testCoords.z)
            return;

        if (((MovementInfo_t*)settings)->pos.z < groundLevel)
        {
            float values[FX_INFO_MAX_ATTRIBS];
            m_interpInfo.GetVal(values, time);

            rw::V3d inRay;
            inRay.x = ((MovementInfo_t*)settings)->vel.x;
            inRay.y = ((MovementInfo_t*)settings)->vel.y;
            inRay.z = ((MovementInfo_t*)settings)->vel.z;
            float twoCosTheta = 2.0f * rw::dot(groundNormal, inRay) * values[0];
            float speedMult = values[1];

            inRay.x = inRay.x - groundNormal.x * twoCosTheta;
            inRay.y = inRay.y - groundNormal.y * twoCosTheta;
            inRay.z = inRay.z - groundNormal.z * twoCosTheta;

            rw::V3d randomVec;
            randomVec.x = FX_RAND_SIGNED();
            randomVec.y = FX_RAND_SIGNED();
            randomVec.z = FX_RAND_SIGNED();

            V3dNormalize(&randomVec, &randomVec);
            // once per bounce, so the 30 fps step rather than the frame's
            randomVec = rw::scale(randomVec, values[2] * FX_RANDOM_WALK_STEP * 5.0f);

            float origLen = rw::length(inRay);

            inRay = rw::add(inRay, randomVec);
            V3dNormalize(&inRay, &inRay);
            inRay = rw::scale(inRay, origLen);

            ((MovementInfo_t*)settings)->vel.x = speedMult * inRay.x;
            ((MovementInfo_t*)settings)->vel.y = speedMult * inRay.y;
            ((MovementInfo_t*)settings)->vel.z = speedMult * inRay.z;

            ((MovementInfo_t*)settings)->pos.z = groundLevel;
        }
    }
}

FxInfoWind_c::FxInfoWind_c()
{
    m_type = FX_INFO_WIND_DATA;
    m_interpInfo.m_numAttribs = 1;
    m_interpInfo.m_keys = (int16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(int16*), FX_MEM_ALIGN);
}

void FxInfoWind_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoWind_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    float windFactor = *g_fxMan.m_windStrength * values[0] * dt;

    ((MovementInfo_t*)settings)->vel.x += g_fxMan.m_windDir->x * windFactor;
    ((MovementInfo_t*)settings)->vel.y += g_fxMan.m_windDir->y * windFactor;
    ((MovementInfo_t*)settings)->vel.z += g_fxMan.m_windDir->z * windFactor;
}

FxInfoJitter_c::FxInfoJitter_c()
{
    m_type = FX_INFO_JITTER_DATA;
    m_interpInfo.m_numAttribs = 1;
    m_interpInfo.m_keys = (int16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(int16*), FX_MEM_ALIGN);
}

void FxInfoJitter_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoJitter_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    rw::V3d randomVec;
    randomVec.x = FX_RAND_SIGNED();
    randomVec.y = FX_RAND_SIGNED();
    randomVec.z = FX_RAND_SIGNED();

    V3dNormalize(&randomVec, &randomVec);
    // a random walk, as the noise's
    randomVec = rw::scale(randomVec, values[0] * CMaths::Sqrt(dt * FX_RANDOM_WALK_STEP));

    *(&((MovementInfo_t*)settings)->pos) = rw::add(*(&((MovementInfo_t*)settings)->pos), randomVec);
}

FxInfoRotSpeed_c::FxInfoRotSpeed_c()
{
    m_type = FX_INFO_ROTSPEED_DATA;
    m_interpInfo.m_numAttribs = 4;
    m_interpInfo.m_keys = (float**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(float*), FX_MEM_ALIGN);
}

void FxInfoRotSpeed_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoRotSpeed_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    ((MovementInfo_t*)settings)->rot[0] = values[0];
    ((MovementInfo_t*)settings)->rot[1] = values[1];
    ((MovementInfo_t*)settings)->rot[2] = values[2];
    ((MovementInfo_t*)settings)->rot[3] = values[3];
}

FxInfoFloat_c::FxInfoFloat_c()
{
    m_type = FX_INFO_FLOAT_DATA;
    m_interpInfo.m_numAttribs = 0;
}

void FxInfoFloat_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoFloat_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    ((MovementInfo_t*)settings)->hasFloatInfo = true;
}

FxInfoUnderwater_c::FxInfoUnderwater_c()
{
    m_type = FX_INFO_UNDERWATER_DATA;
    m_interpInfo.m_numAttribs = 0;
}

void FxInfoUnderwater_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoUnderwater_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    ((MovementInfo_t*)settings)->hasUnderwaterInfo = true;
}

FxInfoColour_c::FxInfoColour_c()
{
    m_type = FX_INFO_COLOUR_DATA;
    m_interpInfo.m_numAttribs = 4;
    m_interpInfo.m_keys = (uint16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(uint16*), FX_MEM_ALIGN);
}

void FxInfoColour_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoColour_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    ((RenderInfo_t*)settings)->colour.red = (int32)values[0];
    ((RenderInfo_t*)settings)->colour.green = (int32)values[1];
    ((RenderInfo_t*)settings)->colour.blue = (int32)values[2];
    ((RenderInfo_t*)settings)->colour.alpha = (int32)values[3];
}

FxInfoSize_c::FxInfoSize_c()
{
    m_type = FX_INFO_SIZE_DATA;
    m_interpInfo.m_numAttribs = 4;
    m_interpInfo.m_keys = (int16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(int16*), FX_MEM_ALIGN);
}

void FxInfoSize_c::Load(FILE* fileId, int32 version)
{
    if (version < 105)
        m_interpInfo.m_numAttribs = 2;

    m_interpInfo.Load(fileId);
}

void FxInfoSize_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    ((RenderInfo_t*)settings)->size.x = values[0];
    ((RenderInfo_t*)settings)->size.y = values[1];

    if (m_interpInfo.m_numAttribs == 4)
    {
        ((RenderInfo_t*)settings)->sizeBias.x = values[2];
        ((RenderInfo_t*)settings)->sizeBias.y = values[3];
    }
    else
    {
        ((RenderInfo_t*)settings)->sizeBias.x = 0.0f;
        ((RenderInfo_t*)settings)->sizeBias.y = 0.0f;
    }
}

FxInfoSpriteRect_c::FxInfoSpriteRect_c()
{
    m_type = FX_INFO_SPRITERECT_DATA;
    m_interpInfo.m_numAttribs = 4;
    m_interpInfo.m_keys = (int16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(int16*), FX_MEM_ALIGN);
}

void FxInfoSpriteRect_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoSpriteRect_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    ((RenderInfo_t*)settings)->spriteRect.x = values[0];
    ((RenderInfo_t*)settings)->spriteRect.y = values[1];
    ((RenderInfo_t*)settings)->spriteRect.z = values[2];
    ((RenderInfo_t*)settings)->spriteRect.w = values[3];
}

FxInfoHeatHaze_c::FxInfoHeatHaze_c()
{
    m_type = FX_INFO_HEATHAZE_DATA;
    m_interpInfo.m_numAttribs = 0;
}

void FxInfoHeatHaze_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoHeatHaze_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    ((RenderInfo_t*)settings)->hasHeatHaze = true;
}

FxInfoTrail_c::FxInfoTrail_c()
{
    m_type = FX_INFO_TRAIL_DATA;
    m_interpInfo.m_numAttribs = 2;
    m_interpInfo.m_keys = (uint16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(uint16*), FX_MEM_ALIGN);
}

void FxInfoTrail_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoTrail_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    ((RenderInfo_t*)settings)->trailTime = values[0];
    ((RenderInfo_t*)settings)->trailId = FX_TRAIL;

    if (values[1] > 0.1f)
        ((RenderInfo_t*)settings)->trailId = FX_TRAIL_CAMERA_RELATIVE;
}

FxInfoFlat_c::FxInfoFlat_c()
{
    m_type = FX_INFO_FLAT_DATA;
    m_interpInfo.m_numAttribs = 9;
    m_interpInfo.m_keys = (float**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(float*), FX_MEM_ALIGN);
}

void FxInfoFlat_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoFlat_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    ((RenderInfo_t*)settings)->isFlat = true;

    ((RenderInfo_t*)settings)->flatMat.right.x = values[0];
    ((RenderInfo_t*)settings)->flatMat.right.y = values[1];
    ((RenderInfo_t*)settings)->flatMat.right.z = values[2];

    ((RenderInfo_t*)settings)->flatMat.up.x = values[3];
    ((RenderInfo_t*)settings)->flatMat.up.y = values[4];
    ((RenderInfo_t*)settings)->flatMat.up.z = values[5];

    ((RenderInfo_t*)settings)->flatMat.at.x = values[6];
    ((RenderInfo_t*)settings)->flatMat.at.y = values[7];
    ((RenderInfo_t*)settings)->flatMat.at.z = values[8];

    (&((RenderInfo_t*)settings)->flatMat)->update();
}

FxInfoDir_c::FxInfoDir_c()
{
    m_type = FX_INFO_DIR_DATA;
    m_interpInfo.m_numAttribs = 3;
    m_interpInfo.m_keys = (float**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(float*), FX_MEM_ALIGN);
}

void FxInfoDir_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoDir_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    ((RenderInfo_t*)settings)->hasDir = true;
    ((RenderInfo_t*)settings)->dirVec.x = values[0];
    ((RenderInfo_t*)settings)->dirVec.y = values[1];
    ((RenderInfo_t*)settings)->dirVec.z = values[2];

    if (rw::length(*(&((RenderInfo_t*)settings)->dirVec)) < 0.001f)
        ((RenderInfo_t*)settings)->useVel = true;
}

FxInfoAnimTexture_c::FxInfoAnimTexture_c()
{
    m_type = FX_INFO_ANIMTEX_DATA;
    m_interpInfo.m_numAttribs = 1;
    m_interpInfo.m_keys = (int16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(int16*), FX_MEM_ALIGN);
}

void FxInfoAnimTexture_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoAnimTexture_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    ((RenderInfo_t*)settings)->hasAnimTextures = true;

    ((RenderInfo_t*)settings)->currTexId = (int8)values[0];
}

FxInfoColourRange_c::FxInfoColourRange_c()
{
    m_type = FX_INFO_COLOURRANGE_DATA;
    m_interpInfo.m_numAttribs = 7;
    m_interpInfo.m_keys = (uint16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(uint16*), FX_MEM_ALIGN);
}

void FxInfoColourRange_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoColourRange_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    ((RenderInfo_t*)settings)->colour.red = (uint32)values[0];
    ((RenderInfo_t*)settings)->colour.green = (uint32)values[2];
    ((RenderInfo_t*)settings)->colour.blue = (uint32)values[4];
    ((RenderInfo_t*)settings)->colour.alpha = (uint32)values[6];

    ((RenderInfo_t*)settings)->colour2.red = (uint32)values[1];
    ((RenderInfo_t*)settings)->colour2.green = (uint32)values[3];
    ((RenderInfo_t*)settings)->colour2.blue = (uint32)values[5];

    ((RenderInfo_t*)settings)->colId = FX_COLOUR_RANGE;
}

FxInfoSelfLit_c::FxInfoSelfLit_c()
{
    m_type = FX_INFO_SELFLIT_DATA;
    m_interpInfo.m_numAttribs = 0;
}

void FxInfoSelfLit_c::Load(FILE* fileId, int32 version) {}

void FxInfoSelfLit_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    ((RenderInfo_t*)settings)->isSelfLit = true;
}

FxInfoColourBright_c::FxInfoColourBright_c()
{
    m_type = FX_INFO_COLOURBRIGHT_DATA;
    m_interpInfo.m_numAttribs = 5;
    m_interpInfo.m_keys = (uint16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(uint16*), FX_MEM_ALIGN);
}

void FxInfoColourBright_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoColourBright_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    ((RenderInfo_t*)settings)->colour.red = (uint32)values[0];
    ((RenderInfo_t*)settings)->colour.green = (uint32)values[1];
    ((RenderInfo_t*)settings)->colour.blue = (uint32)values[2];
    ((RenderInfo_t*)settings)->colour.alpha = (uint32)values[3];
    ((RenderInfo_t*)settings)->colour2.alpha = (uint32)values[4];

    ((RenderInfo_t*)settings)->colId = FX_COLOUR_BRIGHT;
}

FxInfoSmoke_c::FxInfoSmoke_c()
{
    m_type = FX_INFO_SMOKE_DATA;
    m_interpInfo.m_numAttribs = 8;
    m_interpInfo.m_keys = (uint16**)g_fxMan.m_fxMemPool.GetMem(m_interpInfo.m_numAttribs * sizeof(uint16*), FX_MEM_ALIGN);
}

void FxInfoSmoke_c::Load(FILE* fileId, int32 version)
{
    m_interpInfo.Load(fileId);
}

void FxInfoSmoke_c::GetValue(float st, float pt, float dt, float len, bool useConst, void* settings)
{
    float time;
    if (m_timeModeParticle)
        time = pt;
    else
        time = st / len;

    float values[FX_INFO_MAX_ATTRIBS];
    m_interpInfo.GetVal(values, time);

    ((RenderInfo_t*)settings)->smokeType = (int8)values[0];

    ((RenderInfo_t*)settings)->smokeRed = values[1];
    ((RenderInfo_t*)settings)->smokeGreen = values[2];
    ((RenderInfo_t*)settings)->smokeBlue = values[3];
    ((RenderInfo_t*)settings)->smokeAlpha = values[4];

    ((RenderInfo_t*)settings)->smokeBright = values[5];
    ((RenderInfo_t*)settings)->smokeSize = values[6];
    ((RenderInfo_t*)settings)->smokeTime = values[7];
}
