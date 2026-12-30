#include "../../../Core/FileMgr.h"
#include "../../../Core/KeyGen.h"
#include "../../../Renderer/RwStuff/TxdStore.h"
#include "FxEmitter.h"
#include "FxInfo.h"
#include "FxInterp.h"
#include "FxManager.h"

#include <stdio.h>
#include <string.h>

#define FX_LINE_LENGTH 256

bool FxSystemBP_c::Load(const char* filename, FILE* fileId, int32 version)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[32];
    char nameBuff[128];
    char nameBuff2[32];
    int32 intVar;
    float floatVar;

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);

    if (version > 100)
    {
        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%31s %127s", charBuff, nameBuff);
    }

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%31s %31s", charBuff, nameBuff2);
    m_hashName = CKeyGen::GetUppercaseKey(nameBuff2);

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%31s %f", charBuff, &m_length);

    if (version >= 106)
    {
        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%31s %f", charBuff, &m_loopIntervalMin);
        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%31s %f", charBuff, &m_loopIntervalMax);
    }
    else
    {
        m_loopIntervalMin = 0.0f;
        m_loopIntervalMax = 0.0f;
    }

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%31s %d", charBuff, &intVar);
    m_playMode = intVar;

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%31s %f", charBuff, &floatVar);
    m_cullDist_ui16 = floatVar * FX_FIXED_SCALE;

    if (version > 103)
    {
        rw::V3d center;
        float radius;

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%31s %f %f %f %f", charBuff, &center.x, &center.y, &center.z, &radius);

        m_boundingSphere = NULL;
        SetBoundingSphere(&center, radius);
    }

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%31s %d", charBuff, &intVar);
    m_numFxPrimBPs = intVar;

    m_fxPrimBPPtrs = (FxPrimBP_c**)g_fxMan.m_fxMemPool.GetMem(m_numFxPrimBPs * sizeof(FxPrimBP_c*), FX_MEM_ALIGN);

    FxName32_t textureInfo[FX_MAX_PRIMS][FX_NUM_PRIM_TEXTURES];

    for (int32 i = 0; i < m_numFxPrimBPs; i++)
    {
        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%31s", charBuff);

        if (strcmp(charBuff, "FX_PRIM_EMITTER_DATA:") == 0)
        {
            m_fxPrimBPPtrs[i] = new FxEmitterBP_c;
            ((FxEmitterBP_c*)m_fxPrimBPPtrs[i])->m_hasHeatHazeFxInfo = false;

            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            m_fxPrimBPPtrs[i]->Load(fileId, version, textureInfo[i]);

            ((FxEmitterBP_c*)m_fxPrimBPPtrs[i])->m_hasHeatHazeFxInfo = ((FxEmitterBP_c*)m_fxPrimBPPtrs[i])->IsFxInfoPresent(FX_INFO_HEATHAZE_DATA);
        }
    }

    if (version >= 108)
    {
        int32 omit;

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%31s %d", charBuff, &omit);
    }

    if (version >= 109)
    {
        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%31s %127s", charBuff, nameBuff);
    }

    for (int32 i = 0; i < m_numFxPrimBPs; i++)
        m_fxPrimBPPtrs[i]->LoadTextures(textureInfo[i], version);

    return false;
}

bool FxEmitterBP_c::LoadTextures(FxName32_t* textureInfo, int32 version)
{
    char maskName[64];

    StrPrintf(maskName, "%sm", textureInfo[0].txt);
    m_texturePtr = rw::Texture::read(textureInfo[0].txt, maskName);
    if (m_texturePtr == NULL)
        m_texturePtr = rw::Texture::read(textureInfo[0].txt, NULL);

    if (version > 101)
    {
        if (strcmp(textureInfo[1].txt, "NULL") != 0)
        {
            StrPrintf(maskName, "%sm", textureInfo[1].txt);
            m_texturePtr2 = rw::Texture::read(textureInfo[1].txt, maskName);
            if (m_texturePtr2 == NULL)
                m_texturePtr2 = rw::Texture::read(textureInfo[1].txt, NULL);
        }

        if (strcmp(textureInfo[2].txt, "NULL") != 0)
        {
            StrPrintf(maskName, "%sm", textureInfo[2].txt);
            m_texturePtr3 = rw::Texture::read(textureInfo[2].txt, maskName);
            if (m_texturePtr3 == NULL)
                m_texturePtr3 = rw::Texture::read(textureInfo[2].txt, NULL);
        }

        if (strcmp(textureInfo[3].txt, "NULL") != 0)
        {
            StrPrintf(maskName, "%sm", textureInfo[3].txt);
            m_texturePtr4 = rw::Texture::read(textureInfo[3].txt, maskName);
            if (m_texturePtr4 == NULL)
                m_texturePtr4 = rw::Texture::read(textureInfo[3].txt, NULL);
        }
    }

    AddFxOutline(m_texturePtr);
    AddFxOutline(m_texturePtr2);
    AddFxOutline(m_texturePtr3);
    AddFxOutline(m_texturePtr4);

    m_isSoft = CanBeSoft(textureInfo, version);

    return true;
}

void FxInfoManager_c::Load(FILE* fileId, int32 version)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];
    int32 i;

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%127s %d", charBuff, &m_numFxInfos);

    m_movementOffset = -1;
    m_renderOffset = -1;

    m_fxInfoPtrs = (FxInfo_c**)g_fxMan.m_fxMemPool.GetMem(m_numFxInfos * sizeof(FxInfo_c*), FX_MEM_ALIGN);

    for (i = 0; i < m_numFxInfos; i++)
    {
        int32 timeMode = 1;

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s", charBuff);

        if (strcmp(charBuff, "FX_INFO_EMRATE_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMRATE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMSIZE_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMSIZE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMSPEED_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMSPEED_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMDIR_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMDIR_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMANGLE_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMANGLE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMLIFE_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMLIFE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMPOS_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMPOS_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMWEATHER_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMWEATHER_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMROTATION_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMROTATION_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_NOISE_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_NOISE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_FORCE_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_FORCE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_FRICTION_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_FRICTION_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_ATTRACTPT_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_ATTRACTPT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_ATTRACTLINE_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_ATTRACTLINE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_GROUNDCOLLIDE_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_GROUNDCOLLIDE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_WIND_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_WIND_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_JITTER_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_JITTER_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_ROTSPEED_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_ROTSPEED_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_FLOAT_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_FLOAT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_UNDERWATER_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_UNDERWATER_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_COLOUR_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_COLOUR_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_SIZE_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_SIZE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_SPRITERECT_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_SPRITERECT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_HEATHAZE_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_HEATHAZE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_TRAIL_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_TRAIL_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_FLAT_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_FLAT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_DIR_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_DIR_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_ANIMTEX_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_ANIMTEX_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_COLOURRANGE_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_COLOURRANGE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_SELFLIT_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_SELFLIT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_COLOURBRIGHT_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_COLOURBRIGHT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_SMOKE_DATA:") == 0)
        {
            if (version >= 0.7)
            {
                CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%127s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_SMOKE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }

        m_fxInfoPtrs[i]->m_timeModeParticle = timeMode;

        if (m_fxInfoPtrs[i]->m_type & FX_INFO_EMISSION_GROUP)
        {
        }
        else if (m_fxInfoPtrs[i]->m_type & FX_INFO_MOVEMENT_GROUP)
        {
            if (m_movementOffset == -1)
                m_movementOffset = i;
        }
        else if (m_fxInfoPtrs[i]->m_type & FX_INFO_RENDER_GROUPS)
        {
            if (m_renderOffset == -1)
                m_renderOffset = i;
        }
    }

    if (m_renderOffset == -1)
        m_renderOffset = m_numFxInfos;

    if (m_movementOffset == -1)
        m_movementOffset = m_renderOffset;
}

void FxInterpInfoFloat_c::Load(FILE* fileId)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];
    int32 intVar;
    float floatVar;

    for (int32 i = 0; i < m_numAttribs; i++)
    {
        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s", charBuff);

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s", charBuff);

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s %d", charBuff, &intVar);
        m_looped = intVar;

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s %d", charBuff, &intVar);
        m_numKeys = intVar;

        if (i == 0)
            m_times = (uint16*)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        m_keys[i] = (float*)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(float), FX_MEM_ALIGN);

        for (int32 j = 0; j < m_numKeys; j++)
        {
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%127s", charBuff);

            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%127s %f", charBuff, &floatVar);
            m_times[j] = floatVar * FX_FIXED_SCALE;

            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%127s %f", charBuff, &m_keys[i][j]);
        }
    }
}

void FxInterpInfoU255_c::Load(FILE* fileId)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];
    int32 intVar;
    float floatVar;

    for (int32 i = 0; i < m_numAttribs; i++)
    {
        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s", charBuff);

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s", charBuff);

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s %d", charBuff, &intVar);
        m_looped = intVar;

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s %d", charBuff, &intVar);
        m_numKeys = intVar;

        if (i == 0)
            m_times = (uint16*)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        m_keys[i] = (uint16*)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        for (int32 j = 0; j < m_numKeys; j++)
        {
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%127s", charBuff);

            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%127s %f", charBuff, &floatVar);
            m_times[j] = floatVar * FX_FIXED_SCALE;

            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%127s %f", charBuff, &floatVar);
            m_keys[i][j] = floatVar * FX_FIXED_SCALE;
        }
    }
}

void FxInterpInfo32_c::Load(FILE* fileId)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];
    int32 intVar;
    float floatVar;

    for (int32 i = 0; i < m_numAttribs; i++)
    {
        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s", charBuff);

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s", charBuff);

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s %d", charBuff, &intVar);
        m_looped = intVar;

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s %d", charBuff, &intVar);
        m_numKeys = intVar;

        if (i == 0)
            m_times = (uint16*)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        m_keys[i] = (int16*)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(int16), 2);

        for (int32 j = 0; j < m_numKeys; j++)
        {
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%127s", charBuff);

            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%127s %f", charBuff, &floatVar);
            m_times[j] = floatVar * FX_FIXED_SCALE;

            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%127s %f", charBuff, &floatVar);
            m_keys[i][j] = floatVar * FX_KEY32_SCALE;
        }
    }
}

void FxInterpInfo255_c::Load(FILE* fileId)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];
    int32 intVar;
    float floatVar;

    for (int32 i = 0; i < m_numAttribs; i++)
    {
        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s", charBuff);

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s", charBuff);

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s %d", charBuff, &intVar);
        m_looped = intVar;

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s %d", charBuff, &intVar);
        m_numKeys = intVar;

        if (i == 0)
            m_times = (uint16*)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        m_keys[i] = (int16*)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(int16), 2);

        for (int32 j = 0; j < m_numKeys; j++)
        {
            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%127s", charBuff);

            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%127s %f", charBuff, &floatVar);
            m_times[j] = floatVar * FX_FIXED_SCALE;

            CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%127s %f", charBuff, &floatVar);
            m_keys[i][j] = floatVar * FX_KEY255_SCALE;
        }
    }
}

FxSystemBP_c* FxManager_c::LoadFxSystemBP(const char* filename, FILE* fileId)
{
    FxSystemBP_c* fxSysBPPtr;
    int32 version;
    char lineBuff[FX_LINE_LENGTH];

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%d", &version);

    fxSysBPPtr = new FxSystemBP_c;
    fxSysBPPtr->Load(filename, fileId, version);

    m_fxSystemBPList.AddItem(fxSysBPPtr);

    return fxSysBPPtr;
}

bool FxPrimBP_c::Load(FILE* fileId, int32 version, FxName32_t* textureInfo)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];
    int32 intVar;
    float matTemp[FX_NUM_MATRIX_VALUES];

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%127s", charBuff);

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%127s %127s", charBuff, charBuff);

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%127s %f %f %f %f %f %f %f %f %f %f %f %f", charBuff, &matTemp[0], &matTemp[1], &matTemp[2], &matTemp[3], &matTemp[4], &matTemp[5], &matTemp[6], &matTemp[7],
           &matTemp[8], &matTemp[9], &matTemp[10], &matTemp[11]);

    if (matTemp[0] == 1.0f && matTemp[1] == 0.0f && matTemp[2] == 0.0f && matTemp[3] == 0.0f && matTemp[4] == 1.0f && matTemp[5] == 0.0f && matTemp[6] == 0.0f &&
        matTemp[7] == 0.0f && matTemp[8] == 1.0f && matTemp[9] == 0.0f && matTemp[10] == 0.0f && matTemp[11] == 0.0f)
    {
        m_matVals_i16 = NULL;
    }
    else
    {
        m_matVals_i16 = (int16*)g_fxMan.m_fxMemPool.GetMem(FX_NUM_MATRIX_VALUES * sizeof(int16), 2);

        for (int32 i = 0; i < FX_NUM_MATRIX_VALUES; i++)
            m_matVals_i16[i] = matTemp[i] * FX_MATRIX_SCALE;
    }

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%127s %31s", charBuff, textureInfo[0].txt);

    if (version > 101)
    {
        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s %31s", charBuff, textureInfo[1].txt);

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s %31s", charBuff, textureInfo[2].txt);

        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s %31s", charBuff, textureInfo[3].txt);
    }

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%127s %d", charBuff, &intVar);
    m_alphaOn = intVar;

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%127s %d", charBuff, &intVar);
    m_srcBlendId = intVar;

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%127s %d", charBuff, &intVar);
    m_dstBlendId = intVar;

    m_fxInfoMan.Load(fileId, version);

    return true;
}

bool FxManager_c::LoadFxProject(const char* filename)
{
    char txdFilename[128];

    StrCopy(txdFilename, filename);
    int32 len = (int32)strlen(txdFilename);

    txdFilename[len - 4] = 'P';
    txdFilename[len - 3] = 'C';
    txdFilename[len - 2] = '.';
    txdFilename[len - 1] = 't';
    txdFilename[len] = 'x';
    txdFilename[len + 1] = 'd';
    txdFilename[len + 2] = '\0';

    m_txdIndex = CTxdStore::AddTxdSlot("fx");
    CTxdStore::LoadTxd(m_txdIndex, txdFilename);
    CTxdStore::AddRef(m_txdIndex);

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(m_txdIndex);

    FILE* fileId;
    if ((fileId = CFileMgr::OpenFile(filename, "r")) == NULL)
    {
        CTxdStore::PopCurrentTxd();
        return false;
    }

    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%127s", charBuff);

    while (true)
    {
        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%127s", charBuff);

        if (strcmp(charBuff, "FX_SYSTEM_DATA:") == 0)
            LoadFxSystemBP(filename, fileId);
        else
            break;
    }

    CFileMgr::CloseFile(fileId);

    CTxdStore::PopCurrentTxd();

    return true;
}

bool FxEmitterBP_c::Load(FILE* fileId, int32 version, FxName32_t* textureInfo)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];
    float floatVar;

    FxPrimBP_c::Load(fileId, version, textureInfo);

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%127s %f", charBuff, &floatVar);
    m_lodStart_ui16 = floatVar * FX_LOD_SCALE;

    CFileMgr::ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%127s %f", charBuff, &floatVar);
    m_lodEnd_ui16 = floatVar * FX_LOD_SCALE;

    return true;
}
