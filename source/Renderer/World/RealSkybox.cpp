// ported from junior_djjr's realskybox 1.3.4, https://github.com/JuniorDjjr/RealSkybox
//
// MIT License
//
// Copyright (c) 2020 Valdir da Costa Júnior
//
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
// documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
// rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
// permit persons to whom the Software is furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all copies or substantial portions of
// the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
// WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
// COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
// OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
#include "RealSkybox.h"

#include "../../Core/FileMgr.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Platform/platform.h"
#include "../../Core/Timer.h"
#include "../../GUI/Menu/ExtraSettings.h"
#include "../../ModLoader/ModFiles.h"
#include "../../ModLoader/ModLoader.h"
#include "../../ModLoader/ModLoaderIni.h"
#include "../../World/Camera/Camera.h"
#include "../../World/Game.h"
#include "../../World/Weather/Clock.h"
#include "../../World/Weather/TimeCycle.h"
#include "../../World/Weather/Weather.h"
#include "../RenderZone.h"
#include "../RwStuff/Handy.h"
#include "../RwStuff/Setup.h"
#include "../RwStuff/TxdLoad.h"
#include "Coronas.h"

#include <tracy/Tracy.hpp>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

static const char* const SKYBOX_MODEL_FILE = "realskybox/skybox.dff";
static const char* const SKYBOX_TXD_FILE = "realskybox/skyboxes.txd";
static const char* const SKYBOX_DAT_FILE = "realskybox/skyboxes.dat";
static const char* const SKYBOX_INI_FILE = "RealSkybox.SA.ini";
// skyboxes.dat's weather slot of the stars
static const int32 SKYBOX_STARS = WEATHER_UNDERWATER;
static const int32 SKYBOX_NUM_SLOTS = SKYBOX_STARS + 1;
// each layer over the one under it: old weather, new weather, stars
static const float SKYBOX_LAYER_SCALE = 1.05f;
// drawn inside the far clip, the mod forced the far clip up to fit it
static const float SKYBOX_FAR_SHARE = 0.9f;
static const float SKYBOX_CITY_RATE = 0.001f;
// the mod's rates are per 30 fps frame
static const float SKYBOX_FRAME_STEP = 50.0f / 30.0f;

// RealSkybox.SA.ini's [Skybox], with the mod's defaults
struct sSkyboxIni
{
    float fFogDistance = 0.0012f;
    int32 fogType = 2;
    float fCloudsRotationSpeed = 0.002f;
    float fStarsRotationSpeed = 0.0002f;
    float fSizeXY = 0.4f;
    float fSizeZ = 0.2f;
    float fCloudsMultBrightness = 0.4f;
    float fCloudsNightDarkLimit = 0.8f;
    float fCloudsMinBrightness = 0.05f;
    float fCloudsCityOrange = 1.0f;
    float fStarsCityAlphaRemove = 0.8f;
    float fCloudsMultSunrise = 2.5f;
};

// weathers sharing a texture share its rotation
struct sSkyboxTexture
{
    rw::Texture* pTexture;
    float fRotation;
    bool bInUse;
};

enum eSkyboxState
{
    SKYBOX_UNKNOWN,
    SKYBOX_MISSING,
    SKYBOX_FOUND,
    SKYBOX_LOADED,
    SKYBOX_FAILED,
};

static eSkyboxState s_state = SKYBOX_UNKNOWN;
static sSkyboxIni s_ini;
static rw::TexDictionary* s_pTxd;
static int32 s_numVertices;
static int32 s_numIndices;
static rw::V3d* s_pPositions;
static rw::TexCoords* s_pTexCoords;
static uint16* s_pIndices;
static rw::RWDEVICE::Im3DVertex* s_pVertices;
static rw::RGBA s_materialColour;
static sSkyboxTexture s_aTextures[SKYBOX_NUM_SLOTS];
static int32 s_numTextures;
// index into s_aTextures per weather, -1 for none
static int32 s_aWeatherTexture[SKYBOX_NUM_SLOTS];
static float s_fCity;
static bool s_bFirstFrame = true;

static bool FileExists(const char* pPath)
{
    return PathExists(pPath) || CModFiles::ResolveOpen(pPath, "rb");
}

static void ReadIni()
{
    std::string path;
    if (const char* pModPath = CModFiles::ResolveOpen(SKYBOX_INI_FILE, "rb"))
        path = pModPath;
    else
        path = std::string(CFileMgr::GetRootDirectory()) + SKYBOX_INI_FILE;

    CModLoaderIni ini;
    if (!ini.Load(path.c_str()))
        return;
    const struct
    {
        const char* pKey;
        float* pValue;
    } aFloats[] = {
        {"SkyboxFogDistance", &s_ini.fFogDistance},
        {"CloudsRotationSpeed", &s_ini.fCloudsRotationSpeed},
        {"StarsRotationSpeed", &s_ini.fStarsRotationSpeed},
        {"SkyboxSizeXY", &s_ini.fSizeXY},
        {"SkyboxSizeZ", &s_ini.fSizeZ},
        {"CloudsMultBrightness", &s_ini.fCloudsMultBrightness},
        {"CloudsNightDarkLimit", &s_ini.fCloudsNightDarkLimit},
        {"CloudsMinBrightness", &s_ini.fCloudsMinBrightness},
        {"CloudsCityOrange", &s_ini.fCloudsCityOrange},
        {"StarsCityAlphaRemove", &s_ini.fStarsCityAlphaRemove},
        {"CloudsMultSunrise", &s_ini.fCloudsMultSunrise},
    };
    for (const auto& entry : aFloats)
    {
        const std::string* pValue = ini.Get("Skybox", entry.pKey);
        if (!pValue)
            continue;
        char* pEnd;
        float fValue = strtof(pValue->c_str(), &pEnd);
        if (pEnd != pValue->c_str() && isfinite(fValue))
            *entry.pValue = fValue;
    }
    if (const std::string* pValue = ini.Get("Skybox", "SkyboxFogType"))
        s_ini.fogType = atoi(pValue->c_str());
    if (s_ini.fSizeXY <= 0.0f || s_ini.fSizeZ <= 0.0f)
    {
        s_ini.fSizeXY = sSkyboxIni().fSizeXY;
        s_ini.fSizeZ = sSkyboxIni().fSizeZ;
    }
}

static bool LoadModel()
{
    rw::Stream* pStream = StreamOpenFileRead(SKYBOX_MODEL_FILE);
    if (!pStream)
        return false;
    rw::Clump* pClump = NULL;
    if (rw::findChunk(pStream, rw::ID_CLUMP, NULL, NULL))
        pClump = rw::Clump::streamRead(pStream);
    StreamClose(pStream);
    if (!pClump)
        return false;

    bool bLoaded = false;
    rw::Atomic* pAtomic = GetFirstAtomic(pClump);
    rw::Geometry* pGeometry = pAtomic ? pAtomic->geometry : NULL;
    if (pGeometry && pGeometry->numVertices > 0 && pGeometry->numTriangles > 0 && pGeometry->numTexCoordSets > 0 && pGeometry->morphTargets &&
        pGeometry->morphTargets[0].vertices && pGeometry->triangles)
    {
        s_numVertices = pGeometry->numVertices;
        s_numIndices = pGeometry->numTriangles * 3;
        s_pPositions = new rw::V3d[s_numVertices];
        s_pTexCoords = new rw::TexCoords[s_numVertices];
        s_pVertices = new rw::RWDEVICE::Im3DVertex[s_numVertices];
        s_pIndices = new uint16[s_numIndices];
        memcpy(s_pPositions, pGeometry->morphTargets[0].vertices, s_numVertices * sizeof(rw::V3d));
        memcpy(s_pTexCoords, pGeometry->texCoords[0], s_numVertices * sizeof(rw::TexCoords));
        for (int32 i = 0; i < pGeometry->numTriangles; i++)
        {
            for (int32 j = 0; j < 3; j++)
                s_pIndices[i * 3 + j] = pGeometry->triangles[i].v[j];
        }
        s_materialColour = pGeometry->matList.numMaterials > 0 ? pGeometry->matList.materials[0]->color : rw::RGBA{255, 255, 255, 255};
        bLoaded = true;
    }
    pClump->destroy();
    return bLoaded;
}

static bool LoadTextures()
{
    rw::Stream* pStream = StreamOpenFileRead(SKYBOX_TXD_FILE);
    if (!pStream)
        return false;
    if (rw::findChunk(pStream, rw::ID_TEXDICTIONARY, NULL, NULL))
        s_pTxd = RwTexDictionaryGtaStreamRead(pStream);
    StreamClose(pStream);
    if (!s_pTxd)
        return false;

    for (int32 i = 0; i < SKYBOX_NUM_SLOTS; i++)
        s_aWeatherTexture[i] = -1;

    FILE* file = CFileMgr::OpenFile(SKYBOX_DAT_FILE, "r");
    if (!file)
        return false;
    char line[256];
    bool bInList = false;
    while (CFileMgr::ReadLine(file, line, sizeof(line)))
    {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == ';' || line[0] == '#')
            continue;
        if (!bInList)
        {
            bInList = strcmp(line, "skytexs") == 0;
            continue;
        }
        if (strcmp(line, "end") == 0)
        {
            bInList = false;
            continue;
        }
        int32 weather;
        char name[32];
        if (sscanf(line, "%d, %31s", &weather, name) != 2 || weather < 0 || weather >= SKYBOX_NUM_SLOTS)
        {
            CModLoader::Log("realskybox: %s: '%s' isn't valid", SKYBOX_DAT_FILE, line);
            continue;
        }
        rw::Texture* pTexture = s_pTxd->find(name);
        if (!pTexture)
        {
            CModLoader::Log("realskybox: %s has no %s", SKYBOX_TXD_FILE, name);
            continue;
        }
        pTexture->setFilter(rw::Texture::LINEAR);
        int32 index = 0;
        while (index < s_numTextures && s_aTextures[index].pTexture != pTexture)
            index++;
        if (index == s_numTextures)
        {
            s_aTextures[index].pTexture = pTexture;
            s_numTextures++;
        }
        s_aWeatherTexture[weather] = index;
    }
    CFileMgr::CloseFile(file);
    return s_numTextures > 0;
}

static void Unload()
{
    delete[] s_pPositions;
    delete[] s_pTexCoords;
    delete[] s_pVertices;
    delete[] s_pIndices;
    s_pPositions = NULL;
    s_pTexCoords = NULL;
    s_pVertices = NULL;
    s_pIndices = NULL;
    s_numVertices = 0;
    s_numIndices = 0;
    if (s_pTxd)
        s_pTxd->destroy();
    s_pTxd = NULL;
    s_numTextures = 0;
}

bool IsRealSkyboxAvailable()
{
    if (s_state == SKYBOX_UNKNOWN)
    {
        bool bFound = FileExists(SKYBOX_MODEL_FILE) && FileExists(SKYBOX_TXD_FILE) && FileExists(SKYBOX_DAT_FILE);
        s_state = bFound ? SKYBOX_FOUND : SKYBOX_MISSING;
    }
    return s_state == SKYBOX_FOUND || s_state == SKYBOX_LOADED;
}

// lazily, the first time it's on
static bool Load()
{
    if (s_state == SKYBOX_FOUND)
    {
        ReadIni();
        if (LoadModel() && LoadTextures())
        {
            s_state = SKYBOX_LOADED;
        }
        else
        {
            CModLoader::Log("realskybox: the files didn't load, using the default sky");
            Unload();
            s_state = SKYBOX_FAILED;
        }
    }
    return s_state == SKYBOX_LOADED;
}

bool IsRealSkyboxEnabled()
{
    return CExtraSettings::Get(EXTRA_SETTING_CLOUDS) == SKY_REAL_SKYBOX && IsRealSkyboxAvailable() && Load();
}

void RealSkyboxShutdown()
{
    Unload();
    if (s_state == SKYBOX_LOADED)
        s_state = SKYBOX_FOUND;
}

static float Clamp01(float fValue)
{
    return fValue < 0.0f ? 0.0f : fValue > 1.0f ? 1.0f : fValue;
}

// sa-mp's weathers past the table
static int32 GetSkyboxWeather(int32 weather)
{
    return weather >= 0 && weather < SKYBOX_STARS ? weather : WEATHER_SUNNY_LA;
}

static bool HasNoSunrise(int32 weather)
{
    return IsCloudy(weather) || IsRainy(weather) || IsFoggy(weather);
}

static sSkyboxTexture* GetWeatherTexture(int32 weather)
{
    return s_aWeatherTexture[weather] >= 0 ? &s_aTextures[s_aWeatherTexture[weather]] : NULL;
}

static void RenderDome(const sSkyboxTexture* pTexture, float fScale, const rw::RGBAf& colour, float fAlpha)
{
    const CVector& vecCamera = TheCamera.GetPosition();
    float fAngle = DEGTORAD(pTexture->fRotation);
    float fSin = sinf(fAngle);
    float fCos = cosf(fAngle);

    // fog by the mod's dome size, drawn scaled down: same on screen
    float fFar = 0.0f;
    for (int32 i = 0; i < s_numVertices; i++)
    {
        const rw::V3d& pos = s_pPositions[i];
        float x = pos.x * s_ini.fSizeXY;
        float y = pos.y * s_ini.fSizeXY;
        float z = pos.z * s_ini.fSizeZ;
        float fDist = sqrtf(x * x + y * y + z * z);
        fFar = CMaths::Max(fFar, fDist);
    }
    float fDrawScale = fFar > 0.0f ? Scene.camera->farPlane * SKYBOX_FAR_SHARE / (fFar * SKYBOX_LAYER_SCALE * SKYBOX_LAYER_SCALE) : 0.0f;
    float fDensity = s_ini.fFogDistance;
    if (CWeather::UnderWaterness > 0.4f)
        fDensity *= 0.1f + (CWeather::UnderWaterness - 0.4f) * 10.0f;

    for (int32 i = 0; i < s_numVertices; i++)
    {
        const rw::V3d& pos = s_pPositions[i];
        float x = (pos.x * fCos - pos.y * fSin) * s_ini.fSizeXY * fScale;
        float y = (pos.x * fSin + pos.y * fCos) * s_ini.fSizeXY * fScale;
        float z = pos.z * s_ini.fSizeZ * fScale;
        float fFog = sqrtf(x * x + y * y + z * z) * fDensity;
        // librw has no exp fog, fade into the sky behind instead. the mod's linear type as exp2
        float fClear = s_ini.fogType == 2 ? expf(-fFog) : expf(-fFog * fFog);

        rw::RWDEVICE::Im3DVertex& vertex = s_pVertices[i];
        vertex.setX(vecCamera.x + x * fDrawScale);
        vertex.setY(vecCamera.y + y * fDrawScale);
        vertex.setZ(vecCamera.z + z * fDrawScale);
        vertex.setU(s_pTexCoords[i].u);
        vertex.setV(s_pTexCoords[i].v);
        vertex.setColor(colour.red * s_materialColour.red, colour.green * s_materialColour.green, colour.blue * s_materialColour.blue, fAlpha * fClear * s_materialColour.alpha);
    }

    rw::SetRenderStatePtr(rw::TEXTURERASTER, pTexture->pTexture->raster);
    rw::im3d::Transform(s_pVertices, s_numVertices, NULL, rw::im3d::VERTEXUV);
    rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, s_pIndices, s_numIndices);
    rw::im3d::End();
}

void RealSkyboxRender()
{
    if (!IsRealSkyboxEnabled() || !CGame::CanSeeOutSideFromCurrArea())
        return;
    if (CTimeCycle::m_bExtraColourOn || CWeather::OldWeatherType == WEATHER_UNDERWATER || CWeather::NewWeatherType == WEATHER_UNDERWATER ||
        CWeather::ForcedWeatherType == WEATHER_UNDERWATER)
        return;
    CRenderZone zone("RealSkyboxRender");

    bool bInCity = CWeather::WeatherRegion != WEATHERREGION_DEFAULT && CWeather::WeatherRegion != WEATHERREGION_DESERT;
    if (s_bFirstFrame)
    {
        s_fCity = bInCity ? 1.0f : 0.0f;
        s_bFirstFrame = false;
    }
    float fFrames = CTimer::GetTimeStep() / SKYBOX_FRAME_STEP;
    s_fCity = Clamp01(s_fCity + (bInCity ? SKYBOX_CITY_RATE : -SKYBOX_CITY_RATE) * fFrames);

    int32 oldWeather = GetSkyboxWeather(CWeather::OldWeatherType);
    int32 newWeather = GetSkyboxWeather(CWeather::NewWeatherType);
    sSkyboxTexture* pOld = GetWeatherTexture(oldWeather);
    sSkyboxTexture* pNew = GetWeatherTexture(newWeather);
    sSkyboxTexture* pStars = GetWeatherTexture(SKYBOX_STARS);
    float fOldAlpha = 1.0f - CWeather::InterpolationValue;
    float fNewAlpha = CWeather::InterpolationValue;
    float fDayNight = GetDayNightBalance();

    // unused textures get a random start rotation, the stars the month's
    for (int32 i = 0; i < s_numTextures; i++)
    {
        if (!s_aTextures[i].bInUse)
            s_aTextures[i].fRotation = CGeneral::GetRandomNumberInRange(0.0f, 360.0f);
        s_aTextures[i].bInUse = false;
    }
    if (pStars && !pStars->bInUse)
        pStars->fRotation = CClock::GetGameClockMonths() * 30.0f;

    float fStarsAlpha = 0.0f;
    if (fDayNight > 0.0f)
    {
        float fSky = (CTimeCycle::GetSkyBottomRed() + CTimeCycle::GetSkyBottomGreen() + CTimeCycle::GetSkyBottomBlue() + CTimeCycle::GetSkyTopRed() + CTimeCycle::GetSkyTopGreen() +
                      CTimeCycle::GetSkyTopBlue()) /
                     255.0f;
        fStarsAlpha = (1.0f - Clamp01(fSky)) * fDayNight - s_fCity * s_ini.fStarsCityAlphaRemove * 0.5f;
    }

    bool bNewDifferent = pOld != pNew;
    if (!bNewDifferent)
        fOldAlpha = Clamp01(fOldAlpha + fNewAlpha);

    // the new weather's turns slower so the two don't move as one
    float fCloudsTurn = s_ini.fCloudsRotationSpeed * 0.5f * fFrames * CExtraSettings::GetMultiplier(EXTRA_MULT_CLOUD_SPEED);
    float fStarsTurn = s_ini.fStarsRotationSpeed * 0.5f * fFrames * CExtraSettings::GetMultiplier(EXTRA_MULT_STARS_SPEED);
    if (pOld)
        pOld->fRotation = fmodf(pOld->fRotation + fCloudsTurn, 360.0f);
    if (pNew && bNewDifferent)
        pNew->fRotation = fmodf(pNew->fRotation + fCloudsTurn * 0.7f, 360.0f);
    if (pStars)
        pStars->fRotation = fmodf(pStars->fRotation + fStarsTurn, 360.0f);

    float fLight = Clamp01((CTimeCycle::GetSkyBottomRed() + CTimeCycle::GetSkyBottomGreen() + CTimeCycle::GetSkyBottomBlue()) * s_ini.fCloudsMultBrightness / 255.0f);
    if (fDayNight != 0.0f && s_fCity != 0.0f)
        fLight -= fDayNight / 12.0f * (1.0f - s_fCity);
    fLight *= CMaths::Max(1.0f - fDayNight, s_ini.fCloudsNightDarkLimit);
    fLight *= CExtraSettings::GetMultiplier(EXTRA_MULT_SKY_BRIGHTNESS);
    fLight = Clamp01(CMaths::Max(fLight, s_ini.fCloudsMinBrightness));

    // sunrise orange, and the city's lights at night
    float fSunrise = 0.0f;
    float fSunZ = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z;
    if (fSunZ > 0.0f)
    {
        if (fSunZ > 0.2f)
            fSunZ -= (fSunZ - 0.2f) * 2.0f;
        fSunrise = CMaths::Min(fSunZ * 10.0f, 1.0f);
        if (HasNoSunrise(oldWeather))
            fSunrise -= fOldAlpha;
        if (HasNoSunrise(newWeather))
            fSunrise -= fNewAlpha;
        if (fSunrise > 0.0f)
            fSunrise = fSunrise * s_ini.fCloudsMultSunrise * CExtraSettings::GetMultiplier(EXTRA_MULT_SKY_SUNSET) + fabsf(1.0f - fSunZ) * fSunZ;
        else
            fSunrise = 0.0f;
    }
    fSunrise += s_ini.fCloudsCityOrange / 4.0f * s_fCity * fDayNight;
    rw::RGBAf colour = {fLight, Clamp01(fLight - fSunrise / 16.0f), Clamp01(fLight - fSunrise / 10.0f), 1.0f};
    rw::RGBAf white = {1.0f, 1.0f, 1.0f, 1.0f};

    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::WRAP);
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);

    if (pStars && fStarsAlpha > 0.0f)
    {
        pStars->bInUse = true;
        RenderDome(pStars, SKYBOX_LAYER_SCALE * SKYBOX_LAYER_SCALE, white, Clamp01(fStarsAlpha));
    }
    if (pOld && fOldAlpha > 0.0f)
    {
        pOld->bInUse = true;
        RenderDome(pOld, 1.0f, colour, fOldAlpha);
    }
    if (pNew && bNewDifferent && fNewAlpha > 0.0f)
    {
        pNew->bInUse = true;
        RenderDome(pNew, SKYBOX_LAYER_SCALE, colour, fNewAlpha);
    }
    if (pOld)
        pOld->bInUse = true;

    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
    rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);
}
