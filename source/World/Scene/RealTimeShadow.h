#pragma once

#include "../../Core/_types.h"

class CPed;
class CPhysical;
class CRealTimeShadow;
class CShadowCamera;

class CShadowCamera
{
    rw::Camera* m_pShadowCamera;
    rw::Texture* m_pShadowTexture;

public:
    CShadowCamera();
    ~CShadowCamera();
    rw::Camera* Create(int32 res);
    void Destroy();
    void ReInitRasters();
    rw::Camera* SetFrustum(float objectRadius);
    rw::Camera* SetLight(rw::Light* light);
    rw::Camera* SetCenter(rw::V3d* center);
    rw::Camera* Update(rw::Clump* pClump, CPed* pPed, bool bInvert);
    rw::Camera* Update(rw::Atomic* pAtomic, bool bInvert);
    rw::Raster* ShadowRasterRender(rw::V2d* _vx);
    rw::Raster* GetRwRenderRaster();
    rw::Texture* GetRwRenderTexture();
    rw::Camera* GetRwCamera()
    {
        return m_pShadowCamera;
    }
    operator rw::Camera*();
    rw::Raster* RasterResample(rw::Raster* pSourceRaster);
    rw::Raster* RasterBlur(rw::Raster* pSourceRaster, int numPass);
    rw::Raster* RasterGradient(rw::Raster* pSourceRaster);
    rw::Raster* RasterFilter(rw::Raster* pSourceRaster, rw::Texture* pGradientTexture);
    rw::Raster* MakeGradientRaster();
    rw::Raster* DrawOutlineBorder(const rw::RGBA& color);

private:
    void InvertRaster();
};

class CRealTimeShadow
{
public:
    CPhysical* m_pPhysical;
    bool m_usedThisFrame;
    int8 m_fadeVal;

private:
    CShadowCamera m_ShadowCamera;
    bool m_bAAResample;
    CShadowCamera m_ResampleCamera;
    unsigned int m_nNumBlurPass;
    bool m_bGradientDistDisappear;
    uint32 m_rpObjectType;
    rw::Light* m_pDirectionalLight;
    rw::Sphere m_ClumpBoundingSphere;
    rw::Sphere m_ClumpWorldBoundingSphere;
    // the texture is the filter's, its border drawn in. since when, valid till the object or the rasters change
    bool m_bFiltered;
    bool m_bTextureValid;
    uint32 m_nUpdateTime;
    friend class CRealTimeShadowManager;
    friend class CShadows;

public:
    CRealTimeShadow();
    ~CRealTimeShadow();
    bool Create(bool bResampleRaster, int NumBlurPass, bool bGradientDistDisappear);
    bool SetShadowedObject(CPhysical* pPhysical);
    void Destroy();
    rw::Texture* Update();
    rw::Texture* GetShadowRwTexture();
    void Render(int32 shadowNum, float ShadowStrength);
    rw::Frame* SetLightProperties(float Azimuth, float Elevation, bool bUpdateCamera);
    void DrawBorderAroundTexture(const rw::RGBA& borderColor);
    rw::Sphere* GetClumpWorldBoundingSphere()
    {
        return &m_ClumpWorldBoundingSphere;
    }
    CShadowCamera* GetShadowCamera();
};

#define MAX_NUM_REALTIME_SHADOWS 16
// powers of two
#define REALTIME_SHADOW_CAMERA_RES 7
#define REALTIME_SHADOW_RESAMPLE_RES 6
#define REALTIME_SHADOW_BLUR_PASSES 4
#define REALTIME_SHADOW_FADE_STEP 3            // a frame
#define REALTIME_SHADOW_FADE_MAX 100
#define REALTIME_SHADOW_UPDATE_TIME 4            // ms

class CRealTimeShadowManager
{
public:
    bool m_initialised;
    bool m_needReinit;
    CRealTimeShadow* m_pRealTimeShadows[MAX_NUM_REALTIME_SHADOWS];
    CShadowCamera m_IPCameraMB;
    CShadowCamera m_IPCameraGradient;
    CRealTimeShadowManager();
    ~CRealTimeShadowManager();
    void Init();
    void Exit();
    void Update();
    void ReInit();
    void DoShadowThisFrame(CPhysical* pPhysical);
    CRealTimeShadow* GetRealTimeShadow(CPhysical* pPhysical);
    void ReturnRealTimeShadow(CRealTimeShadow* pRealTimeShadow);
};

extern CRealTimeShadowManager g_realTimeShadowMan;
rw::bool32 Im2DRenderQuad(float x1, float y1, float x2, float y2, float z, float recipCamZ, float uvOffset);
