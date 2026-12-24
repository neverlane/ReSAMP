#include "BreakObject.h"

#include "../../Collision/ColModel.h"
#include "../../Collision/ColPoint.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Matrix.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/RwStuff/Lights.h"
#include "../../Renderer/World/Effects/Fx.h"
#include "../../Renderer/World/Effects/FxEmitter.h"
#include "../../Renderer/World/Effects/FxSystem.h"
#include "../../Renderer/World/Effects/FxUtils.h"
#include "../../Renderer/World/PostEffects.h"
#include "../World.h"
#include "Object.h"
#include "ObjectData.h"

#include <tracy/Tracy.hpp>

#include <math.h>

// BreakInfo_t as a breakable geometry's plugin data stores it, the pointers as 32-bit values
typedef struct
{
    uint32 version;
    uint16 numVerts;
    uint32 verts;
    uint32 texCoords;
    uint32 preLitCols;
    uint16 numTris;
    uint32 vtxIndices;
    uint32 groupId;
    uint16 numGroups;
    uint32 pTexture;
    uint32 texNames;
    uint32 texMaskNames;
    uint32 matCols;
} BreakInfo_tSerialize;
static_assert(sizeof(BreakInfo_tSerialize) == 0x34, "the breakable plugin's header is 0x34 bytes");

// the breakable plugin's ID
#define rwID_BREAKABLEPLUGIN 0x253F2FD

BreakManager_c g_breakMan;
int32 g_BreakablePlugin;

void* BreakableConstructor(void* geom, int32 offset, int32 size)
{
    if (g_BreakablePlugin > 0)
    {
        *PLUGINOFFSET(BreakInfo_t*, geom, g_BreakablePlugin) = NULL;
    }

    return geom;
}

void* BreakableDestructor(void* geom, int32 offset, int32 size)
{
    BreakInfo_t** ppInfo = PLUGINOFFSET(BreakInfo_t*, geom, g_BreakablePlugin);
    BreakInfo_t* pInfo = *ppInfo;

    if (g_BreakablePlugin > 0 && pInfo)
    {
        for (int32 groupId = 0; groupId < pInfo->numGroups; groupId++)
        {
            if (pInfo->pTexture[groupId])
                pInfo->pTexture[groupId]->destroy();
        }

        delete pInfo;
    }

    return geom;
}

rw::Stream* BreakableStreamWrite(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size)
{
    BreakInfo_t** ppInfo = PLUGINOFFSET(BreakInfo_t*, pData, g_BreakablePlugin);

    uint32 Present = *ppInfo != NULL;
    pStream->write8(&Present, sizeof(Present));

    BreakInfo_t* pInfo = *ppInfo;

    if (!pInfo)
        return pStream;

    BreakInfo_tSerialize Header;
    memset(&Header, 0, sizeof(Header));
    Header.version = pInfo->version;
    Header.numVerts = pInfo->numVerts;
    Header.numTris = pInfo->numTris;
    Header.numGroups = pInfo->numGroups;
    pStream->write8(&Header, sizeof(Header));

    pStream->write8(pInfo->verts, pInfo->numVerts * 3 * sizeof(float));
    pStream->write8(pInfo->texCoords, pInfo->numVerts * 2 * sizeof(float));
    pStream->write8(pInfo->preLitCols, pInfo->numVerts * 4 * sizeof(uint8));
    pStream->write8(pInfo->vtxIndices, pInfo->numTris * 3 * sizeof(uint16));
    pStream->write8(pInfo->groupId, sizeof(uint16) * pInfo->numTris);
    pStream->write8(pInfo->texNames, sizeof(Name32_t) * pInfo->numGroups);
    pStream->write8(pInfo->texMaskNames, sizeof(Name32_t) * pInfo->numGroups);
    pStream->write8(pInfo->matCols, pInfo->numGroups * 3 * sizeof(float));

    return pStream;
}

rw::Stream* BreakableStreamRead(rw::Stream* pStream, int32 len, void* pData, int32 offset, int32 size)
{
    BreakInfo_t** ppInfo = PLUGINOFFSET(BreakInfo_t*, pData, g_BreakablePlugin);

    uint32 Present = 0;
    pStream->read8(&Present, sizeof(Present));
    *ppInfo = (BreakInfo_t*)(uintptr_t)Present;

    if (*ppInfo == NULL)
        return pStream;

    BreakInfo_tSerialize Header;
    pStream->read8(&Header, sizeof(Header));
    BreakInfo_t info;
    memset(&info, 0, sizeof(info));
    info.version = Header.version;
    info.numVerts = Header.numVerts;
    info.numTris = Header.numTris;
    info.numGroups = Header.numGroups;

    int32 sizePInfo = sizeof(BreakInfo_t);
    int32 sizeVerts = info.numVerts * 3 * sizeof(float);
    int32 sizeTexCoords = info.numVerts * 2 * sizeof(float);
    int32 sizePreLitCols = info.numVerts * 4 * sizeof(uint8);
    int32 sizeVtxIndices = info.numTris * 3 * sizeof(uint16);
    int32 sizeGroupId = info.numTris * sizeof(uint16);
    int32 sizeTexNames = info.numGroups * sizeof(Name32_t);
    int32 sizeTexNamesM = info.numGroups * sizeof(Name32_t);
    int32 sizeMatCols = info.numGroups * 3 * sizeof(float);
    int32 sizePTexture = info.numGroups * sizeof(rw::Texture*);

    int32 offVerts = sizePInfo;
    int32 offTexCoords = offVerts + sizeVerts;
    int32 offPreLitCols = offTexCoords + sizeTexCoords;
    int32 offVtxIndices = offPreLitCols + sizePreLitCols;
    int32 offGroupId = offVtxIndices + sizeVtxIndices;
    int32 offTexNames = offGroupId + sizeGroupId;
    int32 offTexNamesM = offTexNames + sizeTexNames;
    int32 offMatCols = offTexNamesM + sizeTexNamesM;
    int32 offPTexture = offMatCols + sizeMatCols;

    int32 allocSize = offPTexture + sizePTexture;

    *ppInfo = (BreakInfo_t*)new char[allocSize];
    BreakInfo_t* pInfo = *ppInfo;

    *pInfo = info;

    char* memPtr = (char*)pInfo;

    pInfo->verts = (float*)(memPtr + offVerts);
    pStream->read8((*ppInfo)->verts, sizeVerts);

    pInfo->texCoords = (float*)(memPtr + offTexCoords);
    pStream->read8((*ppInfo)->texCoords, sizeTexCoords);

    pInfo->preLitCols = (uint8*)(memPtr + offPreLitCols);
    pStream->read8((*ppInfo)->preLitCols, sizePreLitCols);

    pInfo->vtxIndices = (uint16*)(memPtr + offVtxIndices);
    pStream->read8((*ppInfo)->vtxIndices, sizeVtxIndices);

    pInfo->groupId = (uint16*)(memPtr + offGroupId);
    pStream->read8((*ppInfo)->groupId, sizeGroupId);

    pInfo->texNames = (Name32_t*)(memPtr + offTexNames);
    pStream->read8((*ppInfo)->texNames, sizeTexNames);

    pInfo->texMaskNames = (Name32_t*)(memPtr + offTexNamesM);
    pStream->read8((*ppInfo)->texMaskNames, sizeTexNamesM);

    pInfo->matCols = (float*)(memPtr + offMatCols);
    pStream->read8((*ppInfo)->matCols, sizeMatCols);

    pInfo->pTexture = (rw::Texture**)(memPtr + offPTexture);

    for (int32 groupId = 0; groupId < pInfo->numGroups; groupId++)
    {
        rw::Texture* pTexture;
        if (pInfo->texMaskNames[groupId].name[0] == 0)
            pTexture = rw::Texture::read(pInfo->texNames[groupId].name, NULL);
        else
            pTexture = rw::Texture::read(pInfo->texNames[groupId].name, pInfo->texMaskNames[groupId].name);
        if (pTexture)
            pInfo->pTexture[groupId] = pTexture;
        else
            pInfo->pTexture[groupId] = NULL;
    }

    return pStream;
}

int32 BreakableStreamGetSize(void* pData, int32 offset, int32 size)
{
    return sizeof(BreakInfo_t);
}

rw::bool32 BreakablePluginAttach()
{
    g_BreakablePlugin = rw::Geometry::registerPlugin(sizeof(BreakInfo_t*), rwID_BREAKABLEPLUGIN, BreakableConstructor, BreakableDestructor, NULL);

    if (g_BreakablePlugin != -1)
    {
        if (rw::Geometry::registerPluginStream(rwID_BREAKABLEPLUGIN, BreakableStreamRead, BreakableStreamWrite, BreakableStreamGetSize) < 0)
        {
            g_BreakablePlugin = -1;
        }
    }

    return g_BreakablePlugin != -1;
}

BreakObject_c::BreakObject_c()
{
    m_smashed = false;
    m_active = false;
    m_groups = NULL;
}

BreakObject_c::~BreakObject_c() {}

void BreakObject_c::CalcGroupCenter(BreakGroup_t* group)
{
    rw::V3d minVec, maxVec;

    minVec.x = minVec.y = minVec.z = 9999999.0f;
    maxVec.x = maxVec.y = maxVec.z = -9999999.0f;

    for (int32 i = 0; i < group->m_numTris; i++)
    {
        for (int j = 0; j < 3; j++)
        {
            if (group->m_tris[i].m_verts[j].x < minVec.x)
            {
                minVec.x = group->m_tris[i].m_verts[j].x;
            }

            if (group->m_tris[i].m_verts[j].x > maxVec.x)
            {
                maxVec.x = group->m_tris[i].m_verts[j].x;
            }

            if (group->m_tris[i].m_verts[j].y < minVec.y)
            {
                minVec.y = group->m_tris[i].m_verts[j].y;
            }

            if (group->m_tris[i].m_verts[j].y > maxVec.y)
            {
                maxVec.y = group->m_tris[i].m_verts[j].y;
            }

            if (group->m_tris[i].m_verts[j].z < minVec.z)
            {
                minVec.z = group->m_tris[i].m_verts[j].z;
            }

            if (group->m_tris[i].m_verts[j].z > maxVec.z)
            {
                maxVec.z = group->m_tris[i].m_verts[j].z;
            }
        }
    }

    rw::V3d centerOffset;
    centerOffset.x = (maxVec.x + minVec.x) * 0.5f;
    centerOffset.y = (maxVec.y + minVec.y) * 0.5f;
    centerOffset.z = (maxVec.z + minVec.z) * 0.5f;

    for (int32 i = 0; i < group->m_numTris; i++)
    {
        group->m_tris[i].m_verts[0] = rw::sub(group->m_tris[i].m_verts[0], centerOffset);
        group->m_tris[i].m_verts[1] = rw::sub(group->m_tris[i].m_verts[1], centerOffset);
        group->m_tris[i].m_verts[2] = rw::sub(group->m_tris[i].m_verts[2], centerOffset);
    }

    minVec = rw::sub(minVec, centerOffset);
    maxVec = rw::sub(maxVec, centerOffset);

    rw::V3d wldCenterOffset;
    rw::V3d::transformVectors(&wldCenterOffset, &centerOffset, 1, &group->m_mat);
    group->m_mat.pos = rw::add(group->m_mat.pos, wldCenterOffset);

    float lenX = maxVec.x - minVec.x;
    float lenY = maxVec.y - minVec.y;
    float lenZ = maxVec.z - minVec.z;

    if (lenX <= lenY && lenX <= lenZ)
    {
        group->m_restAxisId = BREAK_REST_AXIS_RIGHT;
        group->m_restHeight = lenX * 0.5f;
    }
    else if (lenY <= lenX && lenY <= lenZ)
    {
        group->m_restAxisId = BREAK_REST_AXIS_UP;
        group->m_restHeight = lenY * 0.5f;
    }
    else if (lenZ <= lenY && lenZ <= lenX)
    {
        group->m_restAxisId = BREAK_REST_AXIS_AT;
        group->m_restHeight = lenZ * 0.5f;
    }
}

void BreakObject_c::SetGroupData(rw::Matrix* objMat, rw::V3d* vel, float error)
{
    for (int32 j = 0; j < m_numGroups; j++)
    {
        m_groups[j].m_mat = *objMat;

        CalcGroupCenter(&m_groups[j]);

        if (vel == NULL)
        {
            m_groups[j].m_vel.x = CGeneral::GetRandomNumberInRange(-error, error);
            m_groups[j].m_vel.y = CGeneral::GetRandomNumberInRange(-error, error);
            m_groups[j].m_vel.z = CGeneral::GetRandomNumberInRange(-error, error);
        }
        else
        {
            m_groups[j].m_vel = *vel;

            if (error != 0.0f)
            {
                m_groups[j].m_vel.x += CGeneral::GetRandomNumberInRange(-error, error);
                m_groups[j].m_vel.y += CGeneral::GetRandomNumberInRange(-error, error);
                m_groups[j].m_vel.z += CGeneral::GetRandomNumberInRange(-error, error);
            }
        }

        m_groups[j].m_spinSpeed = CGeneral::GetRandomNumberInRange(3.0f, 6.0f);
        m_groups[j].m_spinAxis.x = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
        m_groups[j].m_spinAxis.y = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
        m_groups[j].m_spinAxis.z = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
        V3dNormalize(&m_groups[j].m_spinAxis, &m_groups[j].m_spinAxis);

        m_groups[j].m_atRest = false;
    }
}

void BreakObject_c::SetBreakInfo(BreakInfo_t* pInfo, int32 breakStyle)
{
    if (breakStyle == BREAKSTYLE_SMASH)
        m_numGroups = pInfo->numTris;
    else
        m_numGroups = pInfo->numGroups;

    m_groups = new BreakGroup_t[m_numGroups];

    for (int32 j = 0; j < m_numGroups; j++)
    {
        m_groups[j].m_numTris = 0;
        m_groups[j].m_pTexture = NULL;

        int32 numSpaceReqd = 0;

        if (breakStyle == BREAKSTYLE_SMASH)
        {
            numSpaceReqd = 1;
        }
        else
        {
            for (int32 i = 0; i < pInfo->numTris; i++)
            {
                if (pInfo->groupId[i] == j)
                    numSpaceReqd++;
            }
        }

        m_groups[j].m_tris = new BreakTri_t[numSpaceReqd];

        m_groups[j].m_timer = CGeneral::GetRandomNumberInRange(256, 288);
    }

    for (int32 i = 0; i < pInfo->numTris; i++)
    {
        int32 groupId;

        if (breakStyle == BREAKSTYLE_SMASH)
        {
            groupId = i;
        }
        else
        {
            groupId = pInfo->groupId[i];
        }

        uint32 triId = m_groups[groupId].m_numTris;

        int32 v1 = pInfo->vtxIndices[i * 3 + 0];
        int32 v2 = pInfo->vtxIndices[i * 3 + 1];
        int32 v3 = pInfo->vtxIndices[i * 3 + 2];

        m_groups[groupId].m_tris[triId].m_verts[0].x = pInfo->verts[v1 * 3 + 0];
        m_groups[groupId].m_tris[triId].m_verts[0].y = pInfo->verts[v1 * 3 + 1];
        m_groups[groupId].m_tris[triId].m_verts[0].z = pInfo->verts[v1 * 3 + 2];
        m_groups[groupId].m_tris[triId].m_verts[1].x = pInfo->verts[v2 * 3 + 0];
        m_groups[groupId].m_tris[triId].m_verts[1].y = pInfo->verts[v2 * 3 + 1];
        m_groups[groupId].m_tris[triId].m_verts[1].z = pInfo->verts[v2 * 3 + 2];
        m_groups[groupId].m_tris[triId].m_verts[2].x = pInfo->verts[v3 * 3 + 0];
        m_groups[groupId].m_tris[triId].m_verts[2].y = pInfo->verts[v3 * 3 + 1];
        m_groups[groupId].m_tris[triId].m_verts[2].z = pInfo->verts[v3 * 3 + 2];

        int32 groupId2;

        if (breakStyle == BREAKSTYLE_SMASH)
        {
            groupId2 = pInfo->groupId[i];
        }
        else
        {
            groupId2 = groupId;
        }

        m_groups[groupId].m_pTexture = pInfo->pTexture[groupId2];

        float matR = pInfo->matCols[groupId2 * 3 + 0];
        float matG = pInfo->matCols[groupId2 * 3 + 1];
        float matB = pInfo->matCols[groupId2 * 3 + 2];

        static float lastNonFXAmbR = 32.0f;
        static float lastNonFXAmbG = 32.0f;
        static float lastNonFXAmbB = 32.0f;

        if (!CPostEffects::IsVisionFXActive())
        {
            lastNonFXAmbR = AmbientLightColourForFrame.red * 255.0f;
            lastNonFXAmbG = AmbientLightColourForFrame.green * 255.0f;
            lastNonFXAmbB = AmbientLightColourForFrame.blue * 255.0f;
        }

        m_groups[groupId].m_tris[triId].m_col[0].red = MIN(255.0f, lastNonFXAmbR + matR * pInfo->preLitCols[v1 * 4 + 0]);
        m_groups[groupId].m_tris[triId].m_col[0].green = MIN(255.0f, lastNonFXAmbG + matG * pInfo->preLitCols[v1 * 4 + 1]);
        m_groups[groupId].m_tris[triId].m_col[0].blue = MIN(255.0f, lastNonFXAmbB + matB * pInfo->preLitCols[v1 * 4 + 2]);

        m_groups[groupId].m_tris[triId].m_col[1].red = MIN(255.0f, lastNonFXAmbR + matR * pInfo->preLitCols[v2 * 4 + 0]);
        m_groups[groupId].m_tris[triId].m_col[1].green = MIN(255.0f, lastNonFXAmbG + matG * pInfo->preLitCols[v2 * 4 + 1]);
        m_groups[groupId].m_tris[triId].m_col[1].blue = MIN(255.0f, lastNonFXAmbB + matB * pInfo->preLitCols[v2 * 4 + 2]);

        m_groups[groupId].m_tris[triId].m_col[2].red = MIN(255.0f, lastNonFXAmbR + matR * pInfo->preLitCols[v3 * 4 + 0]);
        m_groups[groupId].m_tris[triId].m_col[2].green = MIN(255.0f, lastNonFXAmbG + matG * pInfo->preLitCols[v3 * 4 + 1]);
        m_groups[groupId].m_tris[triId].m_col[2].blue = MIN(255.0f, lastNonFXAmbB + matB * pInfo->preLitCols[v3 * 4 + 2]);

        m_groups[groupId].m_tris[triId].m_texCoords[0].u = pInfo->texCoords[v1 * 2 + 0];
        m_groups[groupId].m_tris[triId].m_texCoords[0].v = pInfo->texCoords[v1 * 2 + 1];
        m_groups[groupId].m_tris[triId].m_texCoords[1].u = pInfo->texCoords[v2 * 2 + 0];
        m_groups[groupId].m_tris[triId].m_texCoords[1].v = pInfo->texCoords[v2 * 2 + 1];
        m_groups[groupId].m_tris[triId].m_texCoords[2].u = pInfo->texCoords[v3 * 2 + 0];
        m_groups[groupId].m_tris[triId].m_texCoords[2].v = pInfo->texCoords[v3 * 2 + 1];

        m_groups[groupId].m_numTris++;
    }

    for (int32 j = 0; j < m_numGroups; j++)
    {
        if (m_groups[j].m_pTexture)
            m_groups[j].m_pTexture->refCount++;
    }
}

void BreakObject_c::Exit()
{
    if (m_groups)
    {
        for (int32 j = 0; j < m_numGroups; j++)
        {
            if (m_groups[j].m_pTexture)
            {
                m_groups[j].m_pTexture->destroy();
                m_groups[j].m_pTexture = NULL;
            }

            if (m_groups[j].m_tris)
            {
                delete[] m_groups[j].m_tris;
            }
        }

        delete[] m_groups;
    }

    m_active = false;
}

void BreakObject_c::DoCollisionResponse(BreakGroup_t* group, float timeStep, rw::V3d* groundNormal, float groundZ)
{
    static const float bounce = 0.85f;
    static const float speedMult = 0.8f;
    static const float error = 0.05f;

    rw::V3d inRay;
    inRay.x = group->m_vel.x;
    inRay.y = group->m_vel.y;
    inRay.z = group->m_vel.z;
    float twoCosTheta = 2.0f * rw::dot(*groundNormal, inRay) * bounce;

    inRay.x -= twoCosTheta * groundNormal->x;
    inRay.y -= twoCosTheta * groundNormal->y;
    inRay.z -= twoCosTheta * groundNormal->z;

    rw::V3d randomVec;
    randomVec.x = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
    randomVec.y = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
    randomVec.z = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);

    V3dNormalize(&randomVec, &randomVec);
    randomVec = rw::scale(randomVec, timeStep * error);

    float origLen = rw::length(inRay);

    inRay = rw::add(inRay, randomVec);
    V3dNormalize(&inRay, &inRay);
    inRay = rw::scale(inRay, origLen);

    group->m_vel.x = inRay.x * speedMult;
    group->m_vel.y = inRay.y * speedMult;
    group->m_vel.z = inRay.z * speedMult;

    group->m_mat.pos.z = group->m_restHeight + groundZ;

    group->m_spinSpeed = 0.0f;

    if (origLen < 0.05f)
    {
        group->m_atRest = true;

        if (m_smashed)
            group->m_timer = 32 + CGeneral::GetRandomNumberInRange(0, 32);
    }

    if (!m_smashed)
    {
        FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.1f, 0.3f, 0.0f, 0.15f);

        for (int32 i = 0; i < 4; i++)
        {
            CVector pos = CVector(group->m_mat.pos);
            pos.x += CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);
            pos.y += CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);

            CVector speed;
            speed.x = CGeneral::GetRandomNumberInRange(-0.15f, 0.15f);
            speed.y = CGeneral::GetRandomNumberInRange(-0.15f, 0.15f);
            speed.z = 0.0f;

            g_fx.m_fxSysSmoke2->AddParticle(&pos, &speed, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
        }

        if (m_produceSparks)
        {
            float speedOfObj = rw::length(group->m_vel);
            CVector pos = CVector(group->m_mat.pos);
            CVector dir = CVector(0.0f, 0.0f, 1.0f);
            CVector vecMoveSpeed;
            vecMoveSpeed.x = 0.0f;
            vecMoveSpeed.y = 0.0f;
            vecMoveSpeed.z = 0.0f;
            g_fx.AddSparks(pos, dir, 2.0f, speedOfObj * 100.0f, vecMoveSpeed, true, 0.4f, 1.0f);
        }
    }
}

void BreakObject_c::DoCollision(BreakGroup_t* group, float timeStep)
{
    if (group->m_mat.pos.z - group->m_restHeight < m_groundZ)
    {
        DoCollisionResponse(group, timeStep, &m_groundNormal, m_groundZ);
    }
}

void BreakObject_c::Update(float timeStep)
{
    bool allTimersEnded = true;

    for (int32 j = 0; j < m_numGroups; j++)
    {
        if (!m_groups[j].m_atRest)
        {
            m_groups[j].m_vel.z -= timeStep * PHYSICAL_GRAVITY;

            m_groups[j].m_mat.pos.x += m_groups[j].m_vel.x * timeStep;
            m_groups[j].m_mat.pos.y += m_groups[j].m_vel.y * timeStep;
            m_groups[j].m_mat.pos.z += m_groups[j].m_vel.z * timeStep;

            if (m_age < 5)
            {
                m_groups[j].m_mat.rotate(&m_groups[j].m_spinAxis, m_groups[j].m_spinSpeed * timeStep, rw::COMBINEPRECONCAT);
            }
            else
            {
                rw::V3d* objVec;

                if (m_groups[j].m_restAxisId == BREAK_REST_AXIS_RIGHT)
                    objVec = &m_groups[j].m_mat.right;
                else if (m_groups[j].m_restAxisId == BREAK_REST_AXIS_UP)
                    objVec = &m_groups[j].m_mat.up;
                else if (m_groups[j].m_restAxisId == BREAK_REST_AXIS_AT)
                    objVec = &m_groups[j].m_mat.at;

                rw::V3d upAlignVec = m_groundNormal;
                float angle = acos(rw::dot(upAlignVec, *objVec));

                if (CMaths::Abs(angle) > 0.01f)
                {
                    angle = RADTODEG(angle);
                    angle = angle * timeStep * 0.05f;

                    rw::V3d rotAxis;
                    rotAxis = rw::cross(*objVec, upAlignVec);
                    V3dNormalize(&rotAxis, &rotAxis);

                    rw::V3d objPos = m_groups[j].m_mat.pos;
                    m_groups[j].m_mat.rotate(&rotAxis, angle, rw::COMBINEPOSTCONCAT);
                    m_groups[j].m_mat.pos = objPos;
                }
            }

            DoCollision(&m_groups[j], timeStep);
        }

        // counts 30 Hz ticks, to last at any frame rate as at 30 fps
        m_groups[j].m_timer -= CTimer::GetTicks30();

        if (m_groups[j].m_timer > 0)
        {
            allTimersEnded = false;
        }
        else
        {
            m_groups[j].m_timer = 0;
        }
    }

    if (allTimersEnded)
    {
        Exit();
    }

    m_age += CTimer::GetTicks30(); // 30 Hz ticks, as the timers above
}

void BreakObject_c::Render(bool renderAlphas)
{
    if (renderAlphas != m_drawLast)
        return;

    if (m_numGroups <= 0)
        return;
    else
    {
        rw::Raster* pRaster = NULL;
        rw::Raster* pNewRaster;

        for (int32 j = 0; j < m_numGroups; j++)
        {
            if (m_groups[j].m_pTexture)
                pNewRaster = m_groups[j].m_pTexture->raster;
            else
                pNewRaster = NULL;

            if (pRaster != pNewRaster)
            {
                RenderEnd();
                pRaster = pNewRaster;
                RenderBegin(pRaster, NULL, rw::im3d::VERTEXUV);
            }

            if (!pNewRaster && pRaster == NULL)
            {
                RenderEnd();
                pRaster = NULL;
                RenderBegin(NULL, NULL, rw::im3d::VERTEXUV);
            }

            rw::Matrix* trMat = &m_groups[j].m_mat;

            const int32 count = m_groups[j].m_numTris;
            for (int32 i = 0; i < count; i++)
            {
                rw::V3d screenVec[3];
                rw::V3d::transformPoints(screenVec, m_groups[j].m_tris[i].m_verts, 3, trMat);

                uint8 alpha;

                if (m_smashed)
                    alpha = m_groups[j].m_timer * 8 > 255 ? 255 : m_groups[j].m_timer * 8;
                else
                    alpha = m_groups[j].m_timer * 2 > 255 ? 255 : m_groups[j].m_timer * 2;

                RenderAddTri(screenVec[0].x, screenVec[0].y, screenVec[0].z, screenVec[1].x, screenVec[1].y, screenVec[1].z, screenVec[2].x, screenVec[2].y, screenVec[2].z,
                             m_groups[j].m_tris[i].m_texCoords[0].u, m_groups[j].m_tris[i].m_texCoords[0].v, m_groups[j].m_tris[i].m_texCoords[1].u,
                             m_groups[j].m_tris[i].m_texCoords[1].v, m_groups[j].m_tris[i].m_texCoords[2].u, m_groups[j].m_tris[i].m_texCoords[2].v,
                             m_groups[j].m_tris[i].m_col[0].red, m_groups[j].m_tris[i].m_col[0].green, m_groups[j].m_tris[i].m_col[0].blue, alpha,
                             m_groups[j].m_tris[i].m_col[1].red, m_groups[j].m_tris[i].m_col[1].green, m_groups[j].m_tris[i].m_col[1].blue, alpha,
                             m_groups[j].m_tris[i].m_col[2].red, m_groups[j].m_tris[i].m_col[2].green, m_groups[j].m_tris[i].m_col[2].blue, alpha);
            }
        }

        RenderEnd();
    }
}

BreakManager_c::BreakManager_c() {}

BreakManager_c::~BreakManager_c() {}

bool BreakManager_c::Init()
{
    return true;
}

void BreakManager_c::Exit() {}

void BreakManager_c::Update(float timeStep)
{
    ZoneScopedN("BreakManager_c::Update");
    for (int32 i = 0; i < MAX_BREAK_OBJECTS; i++)
    {
        if (m_breakObjects[i].m_active)
        {
            m_breakObjects[i].Update(timeStep);
        }
    }
}

void BreakManager_c::Render(bool renderAlphas)
{
    CRenderZone zone("BreakManager_c::Render");
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::FOGENABLE, TRUE);

    for (int32 i = 0; i < MAX_BREAK_OBJECTS; i++)
    {
        if (m_breakObjects[i].m_active)
        {
            m_breakObjects[i].Render(renderAlphas);
        }
    }
}

BreakObject_c* BreakManager_c::GetFirstFreeSlot()
{
    for (int32 i = 0; i < MAX_BREAK_OBJECTS; i++)
    {
        if (!m_breakObjects[i].m_active)
            return &m_breakObjects[i];
    }

    return NULL;
}

bool BreakObject_c::Init(CObject* pObj, rw::V3d* vel, float error, int32 breakStyle)
{
    if (pObj->m_pRwObject == NULL)
        return false;

    if (pObj->m_pRwObject->type == rw::Atomic::ID)
    {
        rw::Atomic* pAtomic = (rw::Atomic*)pObj->m_pRwObject;
        rw::Geometry* pGeometry = pAtomic->geometry;

        BreakInfo_t** ppBreakInfo = PLUGINOFFSET(BreakInfo_t*, pGeometry, g_BreakablePlugin);

        if (*ppBreakInfo == NULL)
            return false;

        SetBreakInfo(*ppBreakInfo, breakStyle);

        rw::Matrix* objMat = pAtomic->getFrame()->getLTM();
        SetGroupData(objMat, vel, error);

        m_smashed = breakStyle;
        m_active = true;

        m_age = 0;
        m_produceSparks = pObj->m_pObjectInfo->m_produceSparks;
        m_drawLast = pObj->m_nFlags.bDrawLast;

        CColPoint testColPoint;
        CEntity* testEntity;
        rw::V3d* origPos = &objMat->pos;

        CVector objPos;

        if ((*ppBreakInfo)->version == 0)
        {
            objPos = CVector(*origPos);
            objPos.z += CModelInfo::GetColModel(pObj->GetModelIndex()).GetBoundBoxMin().z + 0.25f;
        }
        else
        {
            CVector bbMin = CModelInfo::GetColModel(pObj->GetModelIndex()).GetBoundBoxMin();
            CVector bbMax = CModelInfo::GetModelInfo(pObj->GetModelIndex())->GetColModel().GetBoundBoxMax();
            objPos.x = bbMin.x + (bbMax.x - bbMin.x) * 0.5f;
            objPos.y = bbMin.y + (bbMax.y - bbMin.y) * 0.5f;
            objPos.z = bbMin.z + (bbMax.z - bbMin.z) * 0.5f + 0.25f;
            objPos = pObj->GetMatrix() * objPos;
        }

        // sa-mp ground tests hit objects, don't land the pieces on the object itself
        CWorld::pIgnoreEntity = pObj;
        bool bHitGround = CWorld::ProcessVerticalLine(objPos, -1000.0f, testColPoint, testEntity, true, false, false, false, false, false, NULL);
        CWorld::pIgnoreEntity = NULL;
        if (bHitGround)
        {
            m_groundZ = testColPoint.GetPosition().z;
            m_groundNormal = testColPoint.GetNormal();

            if (CMaths::Abs(m_groundNormal.x) < 0.01f && CMaths::Abs(m_groundNormal.y) < 0.01f && CMaths::Abs(m_groundNormal.z) < 0.01f)
            {
                m_groundNormal.x = 0.0f;
                m_groundNormal.y = 0.0f;
                m_groundNormal.z = 1.0f;
            }
        }
        else
        {
            m_groundZ = -1000.0f;
            m_groundNormal.x = 0.0f;
            m_groundNormal.y = 0.0f;
            m_groundNormal.z = 1.0f;
        }

        return true;
    }

    return false;
}

bool BreakManager_c::Add(CObject* pObject, rw::V3d* vel, float error, int32 breakStyle)
{
    BreakObject_c* pBreakObj = GetFirstFreeSlot();

    if (pBreakObj)
    {
        if (pBreakObj->Init(pObject, vel, error, breakStyle))
        {
            return true;
        }
    }

    return false;
}
