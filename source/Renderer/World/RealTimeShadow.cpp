#include "RealTimeShadow.h"

#include "../../Core/Maths/Maths.h"
#include "../../Core/Timer.h"
#include "../../Peds/Ped.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/Player.h"
#include "../../Peds/Tasks/TaskJumpFall.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/Weapon.h"
#include "../../Weapons/WeaponInfo.h"
#include "../../World/Entity/Physical.h"
#include "../../World/Weather/TimeCycle.h"
#include "../../World/World.h"
#include "../Color.h"
#include "../RwStuff/Handy.h"
#include "Effects/Fx.h"
#include "Shadows.h"

#include <tracy/Tracy.hpp>

#include <stdlib.h>

CRealTimeShadowManager g_realTimeShadowMan;

CShadowCamera::CShadowCamera()
{
    m_pShadowCamera = NULL;
    m_pShadowTexture = NULL;
}

CShadowCamera::~CShadowCamera()
{
    Destroy();
}

rw::Camera* CShadowCamera::Create(int32 res)
{
    const int size = 1 << res;

    m_pShadowCamera = rw::Camera::create();
    if (m_pShadowCamera)
    {
        m_pShadowCamera->setFrame(rw::Frame::create());
        if (m_pShadowCamera->getFrame())
        {
            rw::Raster* raster;
            raster = rw::Raster::create(size, size, 0, rw::Raster::CAMERATEXTURE);

            if (!raster)
            {
                Destroy();
                return NULL;
            }
            m_pShadowCamera->frameBuffer = raster;

            m_pShadowTexture = rw::Texture::create(raster);
            if (!m_pShadowTexture)
            {
                Destroy();
                return NULL;
            }
            m_pShadowTexture->setAddressU(rw::Texture::CLAMP);
            m_pShadowTexture->setAddressV(rw::Texture::CLAMP);
            m_pShadowTexture->setFilter(rw::Texture::LINEAR);

            m_pShadowCamera->setProjection(rw::Camera::PARALLEL);

            return m_pShadowCamera;
        }
    }

    Destroy();

    return NULL;
}

void CShadowCamera::Destroy()
{
    if (m_pShadowCamera)
    {
        rw::Frame* frame = m_pShadowCamera->getFrame();
        if (frame)
        {
            m_pShadowCamera->setFrame(NULL);
            frame->destroy();
        }

        rw::Raster* raster = m_pShadowCamera->frameBuffer;
        if (raster)
        {
            m_pShadowCamera->frameBuffer = NULL;
            raster->destroy();
        }

        if (m_pShadowTexture)
        {
            m_pShadowTexture->raster = NULL;
            m_pShadowTexture->destroy();
            m_pShadowTexture = NULL;
        }

        m_pShadowCamera->destroy();
        m_pShadowCamera = NULL;
    }
}

void CShadowCamera::ReInitRasters()
{
    rw::Raster* pRaster = m_pShadowCamera->frameBuffer;

    int32 size = pRaster->width;

    m_pShadowCamera->frameBuffer = NULL;
    pRaster->destroy();

    rw::Raster* pNewRaster;
    pNewRaster = rw::Raster::create(size, size, 0, rw::Raster::CAMERATEXTURE);

    m_pShadowCamera->frameBuffer = pNewRaster;
    m_pShadowTexture->raster = pNewRaster;
}

rw::Camera* CShadowCamera::SetFrustum(float objectRadius)
{
    m_pShadowCamera->setFarPlane(2.0f * objectRadius);
    m_pShadowCamera->setNearPlane(objectRadius * 0.001f);

    rw::V2d vw;
    vw.x = objectRadius;
    vw.y = objectRadius;

    m_pShadowCamera->setViewWindow(&vw);

    return m_pShadowCamera;
}

rw::Camera* CShadowCamera::SetLight(rw::Light* light)
{
    rw::Frame* camFrame = m_pShadowCamera->getFrame();
    rw::Frame* lightFrame = light->getFrame();
    rw::Matrix* camMatrix = (&camFrame->matrix);
    rw::Matrix* lightMatrix = (&lightFrame->matrix);

    camMatrix->right = lightMatrix->right;
    camMatrix->up = lightMatrix->up;
    camMatrix->at = lightMatrix->at;

    camMatrix->update();
    camFrame->updateObjects();

    return m_pShadowCamera;
}

rw::Camera* CShadowCamera::SetCenter(rw::V3d* center)
{
    rw::Frame* camFrame = m_pShadowCamera->getFrame();
    rw::Matrix* camMatrix = (&camFrame->matrix);

    rw::V3d* camPos = &camMatrix->pos;
    *camPos = *center;
    *camPos = rw::add(*camPos, rw::scale(camMatrix->at, -0.5f * m_pShadowCamera->farPlane));

    camMatrix->update();
    camFrame->updateObjects();
    FrameOrthoNormalize(camFrame);

    return m_pShadowCamera;
}

static void ShCamRenderAtomic(rw::Atomic* pAtomic)
{
    if (!(pAtomic->getFlags() & rw::Atomic::RENDER))
        return;

    rw::Geometry* pGeometry = pAtomic->geometry;
    uint32 oldFlags = pGeometry->flags;
    pGeometry->flags &= ~(rw::Geometry::TEXTURED | rw::Geometry::PRELIT | rw::Geometry::LIGHT | rw::Geometry::MODULATE | rw::Geometry::TEXTURED2);

    rw::Atomic::RenderCB pOldCB = pAtomic->renderCB;
    pAtomic->setRenderCB(rw::Atomic::defaultRenderCB);
    pAtomic->render();
    pAtomic->setRenderCB(pOldCB);

    pGeometry->flags = oldFlags;
}

rw::Camera* CShadowCamera::Update(rw::Clump* pClump, CPed* pPed, bool bInvert)
{
    rw::RGBA bgColor;
    bgColor.red = 255;
    bgColor.green = 255;
    bgColor.blue = 255;
    bgColor.alpha = 0;

    m_pShadowCamera->clear(&bgColor, rw::Camera::CLEARIMAGE | rw::Camera::CLEARZ);

    m_pShadowCamera->beginUpdate();
    {
        // silentpatch: the flags were only cleared on the first atomic's geometry
        FORLIST(lnk, pClump->atomics)
        ShCamRenderAtomic(rw::Atomic::fromClump(lnk));

        // silentpatch: the weapon and the jetpack cast shadows too
        if (pPed)
        {
            bool bRenderWeapon = !pPed->GetPlayerData() || pPed->GetPlayerData()->m_bRenderWeapon;
            if (bRenderWeapon && (!pPed->m_nPhysicalFlags.bIsInWater || !pPed->GetPedIntelligence()->GetTaskSwim()))
            {
                bool bTwinPistol = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill())->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL);
                for (int32 i = 0; i < (bTwinPistol ? 2 : 1); i++)
                {
                    rw::Clump* pWeaponClump = pPed->PlaceWeapon(i != 0);
                    if (!pWeaponClump)
                        break;
                    FORLIST(lnk, pWeaponClump->atomics)
                    {
                        rw::Atomic* pAtomic = rw::Atomic::fromClump(lnk);
                        if (pAtomic->getFrame() != pPed->m_pWeaponFlashFrame)
                            ShCamRenderAtomic(pAtomic);
                    }
                }
            }

            CTaskSimpleJetPack* pJetPackTask = pPed->GetPedIntelligence()->GetTaskJetPack();
            if (rw::Clump* pJetPackClump = pJetPackTask ? pJetPackTask->PlaceJetPack(pPed) : NULL)
            {
                FORLIST(lnk, pJetPackClump->atomics)
                ShCamRenderAtomic(rw::Atomic::fromClump(lnk));
            }
        }

        if (bInvert)
            InvertRaster();

        m_pShadowCamera->endUpdate();
    }

    return m_pShadowCamera;
}

rw::Camera* CShadowCamera::Update(rw::Atomic* pAtomic, bool bInvert)
{
    rw::RGBA bgColor;
    bgColor.red = 255;
    bgColor.green = 255;
    bgColor.blue = 255;
    bgColor.alpha = 0;

    m_pShadowCamera->clear(&bgColor, rw::Camera::CLEARIMAGE | rw::Camera::CLEARZ);

    m_pShadowCamera->beginUpdate();
    {
        rw::Geometry* pGeometry = pAtomic->geometry;

        uint32 flags, oldFlags;
        flags = oldFlags = pGeometry->flags;
        flags &= ~(rw::Geometry::TEXTURED | rw::Geometry::PRELIT | rw::Geometry::NORMALS | rw::Geometry::LIGHT | rw::Geometry::MODULATE | rw::Geometry::TEXTURED2);

        pGeometry->flags = flags;

        rw::Atomic::RenderCB pOldCB = pAtomic->renderCB;
        pAtomic->setRenderCB(rw::Atomic::defaultRenderCB);
        pAtomic->render();
        pAtomic->setRenderCB(pOldCB);

        pGeometry->flags = oldFlags;

        if (bInvert)
            InvertRaster();

        m_pShadowCamera->endUpdate();
    }

    return m_pShadowCamera;
}

void CShadowCamera::InvertRaster()
{
    rw::Raster* camRas = m_pShadowCamera->frameBuffer;
    float crw = (float)camRas->width;
    float crh = (float)camRas->height;

    float recipZ = 1.0f / m_pShadowCamera->nearPlane;

    rw::RWDEVICE::Im2DVertex vx[4];
    vx[0].setScreenX(0.0f);
    vx[0].setScreenY(0.0f);
    vx[0].setScreenZ(rw::im2d::GetNearZ());
    vx[0].setRecipCameraZ(recipZ);
    vx[0].setColor(255, 255, 255, 255);

    vx[1].setScreenX(0.0f);
    vx[1].setScreenY(crh);
    vx[1].setScreenZ(rw::im2d::GetNearZ());
    vx[1].setRecipCameraZ(recipZ);
    vx[1].setColor(255, 255, 255, 255);

    vx[2].setScreenX(crw);
    vx[2].setScreenY(0.0f);
    vx[2].setScreenZ(rw::im2d::GetNearZ());
    vx[2].setRecipCameraZ(recipZ);
    vx[2].setColor(255, 255, 255, 255);

    vx[3].setScreenX(crw);
    vx[3].setScreenY(crh);
    vx[3].setScreenZ(rw::im2d::GetNearZ());
    vx[3].setRecipCameraZ(recipZ);
    vx[3].setColor(255, 255, 255, 255);

    rw::SetRenderState(rw::ZTESTENABLE, FALSE);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDINVDESTCOLOR);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDZERO);

    rw::im2d::RenderPrimitive(rw::PRIMTYPETRISTRIP, vx, 4);

    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
}

// the step is (end - start) / Height added each line, the lines stop short of Height and the right end is at Width - 1
rw::Raster* CShadowCamera::MakeGradientRaster()
{
    if (!m_pShadowCamera)
        return NULL;

    rw::RWDEVICE::Im2DVertex vertex[2];
    rw::RWDEVICE::Im2DVertex* v0 = &vertex[0];
    rw::RWDEVICE::Im2DVertex* v1 = &vertex[1];

    const float RecipCamZ = 1.0f / m_pShadowCamera->nearPlane;
    const float VertZ = rw::im2d::GetNearZ();

    rw::Raster* pRaster = GetRwRenderRaster();
    const int Width = pRaster->width;
    const int Height = pRaster->height;

    if (Height < 1)
        return NULL;

    m_pShadowCamera->beginUpdate();
    {
        rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);
        rw::SetRenderState(rw::ZTESTENABLE, FALSE);
        rw::SetRenderState(rw::VERTEXALPHA, FALSE);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDZERO);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDINVDESTCOLOR);

        static const int startColor = 128;
        static const int endColor = 64;

        const float stepColor = (float)(endColor - startColor) / Height;

        float currColor = startColor;

        for (int y = 0; y < Height; y++)
        {
            const int col = currColor;

            v0->setScreenX(0.0f);
            v0->setScreenY(y);
            v0->setScreenZ(VertZ);
            v0->setRecipCameraZ(RecipCamZ);
            v0->setColor(col, col, col, col);

            v1->setScreenX(Width - 1);
            v1->setScreenY(y);
            v1->setScreenZ(VertZ);
            v1->setRecipCameraZ(RecipCamZ);
            v1->setColor(col, col, col, col);

            rw::im2d::RenderLine(vertex, 2, 0, 1);

            currColor += stepColor;
        }

        rw::SetRenderState(rw::ZTESTENABLE, TRUE);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);

        m_pShadowCamera->endUpdate();
    }

    return pRaster;
}

rw::Raster* CShadowCamera::ShadowRasterRender(rw::V2d* _vx)
{
    rw::V2d vx[2];
    vx[0].x = 0.83f;
    vx[0].y = 0.02f;
    vx[1].x = 0.98f;
    vx[1].y = 0.17f;

    if (_vx)
    {
        vx[0] = _vx[0];
        vx[1] = _vx[1];
    }

    rw::Camera* camera = rw::engine->currentCamera;

    rw::Raster* camRas = camera->frameBuffer;
    float crw = (float)camRas->width;
    float crh = (float)camRas->height;

    float recipCamZ = 1.0f / camera->nearPlane;

    rw::SetRenderState(rw::DESTBLEND, rw::BLENDZERO);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
    rw::SetRenderStatePtr(rw::TEXTURERASTER, GetRwRenderRaster());

    Im2DRenderQuad(vx[0].x * crw, vx[0].y * crh, vx[1].x * crw, vx[1].y * crh, rw::im2d::GetNearZ(), recipCamZ, 0.0f);

    rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
    rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);

    return camRas;
}

rw::Raster* CShadowCamera::GetRwRenderRaster()
{
    return m_pShadowCamera->frameBuffer;
}

rw::Texture* CShadowCamera::GetRwRenderTexture()
{
    return m_pShadowTexture;
}

#if defined(RW_GL3) || defined(RW_VULKAN)
#ifdef RW_VULKAN
// built from librw's im2d.vert and shaders/vk/shadowblur.frag by shaders/gen.py
#include "../shaders/vk/spv/im2d_vert.spv.inc"
#include "../shaders/vk/spv/shadowblur_frag.spv.inc"
namespace rwshadow = rw::vk;
#else
// built from shaders/gl/im2d.vert and shaders/gl/shadowblur.frag by shaders/gen.py
#include "../shaders/gl/inc/im2d_vert.inc"
#include "../shaders/gl/inc/shadowblur_frag.inc"
namespace rwshadow = rw::gl3;
#endif

static rwshadow::Shader* GetShadowFilterShader()
{
    static rwshadow::Shader* s_pShader;
    static bool s_bTried;
    if (!s_bTried)
    {
        s_bTried = true;
#ifdef RW_VULKAN
        s_pShader = rwshadow::Shader::create(im2d_vert_spv, sizeof(im2d_vert_spv), shadowblur_frag_spv, sizeof(shadowblur_frag_spv));
#else
        const char* vs[] = {rwshadow::shaderDecl, rwshadow::header_vert_src, im2d_vert_src, NULL};
        const char* fs[] = {rwshadow::shaderDecl, rwshadow::header_frag_src, shadowblur_frag_src, NULL};
        s_pShader = rwshadow::Shader::create(vs, fs);
#endif
    }
    return s_pShader;
}
#endif

// no half texel offset, gl doesn't need d3d9's
const float TEXELOFFSET = 0.0f;

rw::Raster* CShadowCamera::RasterResample(rw::Raster* pSourceRaster)
{
    if (!m_pShadowCamera)
        return NULL;

    rw::Raster* destRaster = GetRwRenderRaster();

    float size = (float)destRaster->width;
    float uvOffset = TEXELOFFSET / size;
    float recipCamZ = 1.0f / m_pShadowCamera->nearPlane;

    m_pShadowCamera->beginUpdate();
    {
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDZERO);
        rw::SetRenderState(rw::ZTESTENABLE, FALSE);
        rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
        rw::SetRenderStatePtr(rw::TEXTURERASTER, pSourceRaster);

        Im2DRenderQuad(0.0f, 0.0f, size, size, rw::im2d::GetNearZ(), recipCamZ, uvOffset);

        rw::SetRenderState(rw::ZTESTENABLE, TRUE);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);

        m_pShadowCamera->endUpdate();
    }

    return destRaster;
}

rw::Raster* CShadowCamera::RasterBlur(rw::Raster* pSourceRaster, int numPass)
{
    if (m_pShadowCamera == NULL)
        return NULL;

    rw::Raster* destRaster = m_pShadowCamera->frameBuffer;
    float size = (float)pSourceRaster->width;
    float texel = 1.0f / size;
    float recipCamZ = 1.0f / m_pShadowCamera->nearPlane;

    for (int32 i = 0; i < numPass; i++)
    {
        m_pShadowCamera->frameBuffer = destRaster;

        m_pShadowCamera->beginUpdate();
        {
            if (i == 0)
            {
                rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
                rw::SetRenderState(rw::DESTBLEND, rw::BLENDZERO);
                rw::SetRenderState(rw::ZTESTENABLE, FALSE);
                rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
            }

            rw::SetRenderStatePtr(rw::TEXTURERASTER, pSourceRaster);

            Im2DRenderQuad(0.0f, 0.0f, size, size, rw::im2d::GetNearZ(), recipCamZ, (TEXELOFFSET + 0.5f) * texel);

            m_pShadowCamera->endUpdate();
        }

        m_pShadowCamera->frameBuffer = pSourceRaster;

        m_pShadowCamera->beginUpdate();
        {
            rw::SetRenderStatePtr(rw::TEXTURERASTER, destRaster);

            Im2DRenderQuad(0.0f, 0.0f, size, size, rw::im2d::GetNearZ(), recipCamZ, (TEXELOFFSET - 0.5f) * texel);

            if (i == numPass - 1)
            {
                rw::SetRenderState(rw::ZTESTENABLE, TRUE);
                rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
                rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
            }

            m_pShadowCamera->endUpdate();
        }
    }

    m_pShadowCamera->frameBuffer = destRaster;

    return pSourceRaster;
}

rw::Raster* CShadowCamera::RasterGradient(rw::Raster* pSourceRaster)
{
    rw::Raster* shadowRaster = pSourceRaster;
    rw::Raster* gradientRaster = GetRwRenderRaster();

    float size = (float)pSourceRaster->width;
    float recipCamZ = 1.0f / m_pShadowCamera->nearPlane;

    m_pShadowCamera->frameBuffer = pSourceRaster;

    m_pShadowCamera->beginUpdate();
    {
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDZERO);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDSRCCOLOR);
        rw::SetRenderState(rw::ZTESTENABLE, FALSE);
        rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
        rw::SetRenderStatePtr(rw::TEXTURERASTER, gradientRaster);

        Im2DRenderQuad(0.0f, 0.0f, size, size, rw::im2d::GetNearZ(), recipCamZ, 0.0f);

        rw::SetRenderState(rw::ZTESTENABLE, TRUE);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);

        m_pShadowCamera->endUpdate();
    }

    m_pShadowCamera->frameBuffer = gradientRaster;

    return shadowRaster;
}

#if defined(RW_GL3) || defined(RW_VULKAN)
// optimisation: the inversion, resample, blur passes and gradient in one pass, see shadowblur.frag. a raster of the
// size the shadow camera's is resampled from, into this camera's
rw::Raster* CShadowCamera::RasterFilter(rw::Raster* pSourceRaster, rw::Texture* pGradientTexture)
{
    rw::Raster* destRaster = GetRwRenderRaster();
    float size = (float)destRaster->width;
    float recipCamZ = 1.0f / m_pShadowCamera->nearPlane;

    m_pShadowCamera->beginUpdate();
    {
        rw::SetRenderState(rw::VERTEXALPHA, TRUE);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDZERO);
        rw::SetRenderState(rw::ZTESTENABLE, FALSE);
        rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);
        rw::SetRenderStatePtr(rw::TEXTURERASTER, pSourceRaster);
        rwshadow::setTexture(1, pGradientTexture);
        rwshadow::im2dOverrideShader = GetShadowFilterShader();

        Im2DRenderQuad(0.0f, 0.0f, size, size, rw::im2d::GetNearZ(), recipCamZ, 0.0f);

        rwshadow::im2dOverrideShader = NULL;
        rwshadow::setTexture(1, NULL);
        rw::SetRenderState(rw::ZTESTENABLE, TRUE);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);

        m_pShadowCamera->endUpdate();
    }

    return destRaster;
}
#endif

// not android's four quads with no camera update, which fault here as nothing's being rendered to
rw::Raster* CShadowCamera::DrawOutlineBorder(const rw::RGBA& color)
{
    rw::Raster* pRaster = m_pShadowCamera->frameBuffer;
    const float size = (float)pRaster->width - 1.0f;
    const float screenZ = rw::im2d::GetNearZ();
    const float recipCamZ = 1.0f / m_pShadowCamera->nearPlane;

    rw::RWDEVICE::Im2DVertex verts[4];

    verts[0].setScreenX(0.0f);
    verts[0].setScreenY(0.0f);
    verts[0].setScreenZ(screenZ);
    verts[0].setColor(color.red, color.green, color.blue, color.alpha);
    verts[0].setRecipCameraZ(recipCamZ);

    verts[1].setScreenX(size);
    verts[1].setScreenY(0.0f);
    verts[1].setScreenZ(screenZ);
    verts[1].setColor(color.red, color.green, color.blue, color.alpha);
    verts[1].setRecipCameraZ(recipCamZ);

    verts[2].setScreenX(size);
    verts[2].setScreenY(size);
    verts[2].setScreenZ(screenZ);
    verts[2].setColor(color.red, color.green, color.blue, color.alpha);
    verts[2].setRecipCameraZ(recipCamZ);

    verts[3].setScreenX(0.0f);
    verts[3].setScreenY(size);
    verts[3].setScreenZ(screenZ);
    verts[3].setColor(color.red, color.green, color.blue, color.alpha);
    verts[3].setRecipCameraZ(recipCamZ);

    uint16 indices[5] = {0, 1, 2, 3, 0};

    m_pShadowCamera->beginUpdate();
    {
        rw::SetRenderState(rw::ZTESTENABLE, FALSE);
        rw::SetRenderState(rw::VERTEXALPHA, FALSE);
        rw::SetRenderStatePtr(rw::TEXTURERASTER, nullptr);

        rw::im2d::RenderIndexedPrimitive(rw::PRIMTYPEPOLYLINE, verts, 4, indices, 5);

        rw::SetRenderState(rw::ZTESTENABLE, TRUE);
        rw::SetRenderState(rw::VERTEXALPHA, TRUE);

        m_pShadowCamera->endUpdate();
    }

    return pRaster;
}

CRealTimeShadow::CRealTimeShadow()
{
    m_pPhysical = NULL;
    m_rpObjectType = -1;
    m_pDirectionalLight = NULL;
    m_nNumBlurPass = 0;
    m_bAAResample = false;
    m_bGradientDistDisappear = false;
    m_usedThisFrame = false;
    m_fadeVal = 0;
    m_bFiltered = false;
    m_bTextureValid = false;
    m_nUpdateTime = 0;
}

CRealTimeShadow::~CRealTimeShadow()
{
    Destroy();
}

bool CRealTimeShadow::Create(bool bResampleRaster, int NumBlurPass, bool bGradientDistDisappear)
{
    m_pDirectionalLight = rw::Light::create(rw::Light::DIRECTIONAL);
    if (!m_pDirectionalLight)
        return false;

    rw::RGBAf color;
    color.blue = 0.8f;
    color.green = 0.8f;
    color.red = 0.8f;
    color.alpha = 0.0f;
    m_pDirectionalLight->setColor(color.red, color.green, color.blue);

    m_pDirectionalLight->setFrame(rw::Frame::create());

    if (!m_ShadowCamera.Create(REALTIME_SHADOW_CAMERA_RES))
    {
        Destroy();
        return false;
    }

    m_nNumBlurPass = NumBlurPass;
    m_bAAResample = bResampleRaster;
    m_bGradientDistDisappear = bGradientDistDisappear;

    if (m_bAAResample && !m_ResampleCamera.Create(REALTIME_SHADOW_RESAMPLE_RES))
    {
        Destroy();
        return false;
    }

    m_ShadowCamera.SetLight(m_pDirectionalLight);

    return true;
}

bool CRealTimeShadow::SetShadowedObject(CPhysical* pPhysical)
{
    m_pPhysical = pPhysical;
    rw::Object* pShadowedObject = pPhysical->GetRwObject();

    if (pShadowedObject == NULL)
        return false;

    m_rpObjectType = pShadowedObject->type;

    if (m_rpObjectType <= 0 || m_rpObjectType > rw::Clump::ID)
    {
        Destroy();
        return false;
    }

    switch (m_rpObjectType)
    {
        case rw::Clump::ID:
        {
            rw::Clump* pClump = (rw::Clump*)pShadowedObject;
            RpClumpGetBoundingSphere(pClump, &m_ClumpBoundingSphere, true);

            m_ClumpWorldBoundingSphere.radius = m_ClumpBoundingSphere.radius;
            rw::V3d::transformPoints(&m_ClumpWorldBoundingSphere.center, &m_ClumpBoundingSphere.center, 1, (&pClump->getFrame()->matrix));
        }
        break;
        case rw::Atomic::ID:
        {
            rw::Atomic* pAtomic = (rw::Atomic*)pShadowedObject;
            m_ClumpBoundingSphere = *(&pAtomic->boundingSphere);

            m_ClumpWorldBoundingSphere.radius = m_ClumpBoundingSphere.radius;
            rw::V3d::transformPoints(&m_ClumpWorldBoundingSphere.center, &m_ClumpBoundingSphere.center, 1, (&pAtomic->getFrame()->matrix));
        }
        break;
    }

    m_ShadowCamera.SetFrustum(1.1f * m_ClumpBoundingSphere.radius);
    m_ShadowCamera.SetCenter(&m_ClumpWorldBoundingSphere.center);
    m_bTextureValid = false;

    return true;
}

rw::Frame* CRealTimeShadow::SetLightProperties(float Azimuth, float Elevation, bool bUpdateCamera)
{
    const rw::V3d Xaxis = {1.0f, 0.0f, 0.0f};
    const rw::V3d Yaxis = {0.0f, 1.0f, 0.0f};

    rw::Frame* pFrame = m_pDirectionalLight->getFrame();
    if (!pFrame)
        return NULL;

    pFrame->rotate(&Yaxis, Azimuth, rw::COMBINEREPLACE);
    pFrame->rotate(&Xaxis, -90.0f, rw::COMBINEPOSTCONCAT);

    if (bUpdateCamera)
        m_ShadowCamera.SetLight(m_pDirectionalLight);

    return pFrame;
}

void CRealTimeShadow::Destroy()
{
    m_ShadowCamera.Destroy();
    m_ResampleCamera.Destroy();

    m_pPhysical = NULL;
    m_rpObjectType = -1;

    if (m_pDirectionalLight)
    {
        rw::Frame* frame = m_pDirectionalLight->getFrame();
        m_pDirectionalLight->setFrame(NULL);
        frame->destroy();
        m_pDirectionalLight->destroy();
        m_pDirectionalLight = NULL;
    }
}

CShadowCamera* CRealTimeShadow::GetShadowCamera()
{
    return &m_ShadowCamera;
}

rw::Texture* CRealTimeShadow::Update()
{
    // the filter's the passes CRealTimeShadowManager::Init creates every shadow with
#if defined(RW_GL3) || defined(RW_VULKAN)
    const bool bFilter = m_bAAResample && m_nNumBlurPass == REALTIME_SHADOW_BLUR_PASSES && m_bGradientDistDisappear && GetShadowFilterShader();
#else
    const bool bFilter = false;
#endif
    // optimisation: the filter's texture at 250 fps at most, a pose moves no further in between. it's in the camera's
    // space, which follows the object
    const uint32 now = CTimer::m_snTimeInMillisecondsNonClipped;
    if (bFilter && m_bFiltered && m_bTextureValid && now - m_nUpdateTime < REALTIME_SHADOW_UPDATE_TIME)
        return GetShadowRwTexture();
    m_bFiltered = bFilter;
    m_bTextureValid = true;
    m_nUpdateTime = now;

    switch (m_rpObjectType)
    {
        case rw::Clump::ID:
        {
            rw::Atomic* pAtomic = (rw::Atomic*)m_pPhysical->GetRwObject();
            rw::Frame* frame = pAtomic->getFrame();
            rw::Matrix* matrix = (&frame->matrix);
            rw::V3d::transformPoints(&m_ClumpWorldBoundingSphere.center, &m_ClumpBoundingSphere.center, 1, matrix);
        }
        break;
        case rw::Atomic::ID:
        {
            rw::Atomic* pAtomic = (rw::Atomic*)m_pPhysical->GetRwObject();
            rw::Frame* frame = pAtomic->getFrame();
            rw::Matrix* matrix = (&frame->matrix);
            rw::V3d::transformPoints(&m_ClumpWorldBoundingSphere.center, &m_ClumpBoundingSphere.center, 1, matrix);
        }
        break;
    }

    m_ShadowCamera.SetCenter(&m_ClumpWorldBoundingSphere.center);

    switch (m_rpObjectType)
    {
        case rw::Clump::ID:
            m_ShadowCamera.Update((rw::Clump*)m_pPhysical->GetRwObject(), m_pPhysical->GetIsTypePed() ? (CPed*)m_pPhysical : NULL, !bFilter);
            break;
        case rw::Atomic::ID:
            m_ShadowCamera.Update((rw::Atomic*)m_pPhysical->GetRwObject(), !bFilter);
            break;
    }

    rw::Raster* shadowRaster = m_ShadowCamera.GetRwRenderRaster();

#if defined(RW_GL3) || defined(RW_VULKAN)
    if (bFilter)
    {
        m_ResampleCamera.RasterFilter(shadowRaster, g_realTimeShadowMan.m_IPCameraGradient.GetRwRenderTexture());
        return GetShadowRwTexture();
    }
#endif

    if (m_bAAResample)
        shadowRaster = m_ResampleCamera.RasterResample(shadowRaster);

    if (m_nNumBlurPass > 0)
        shadowRaster = g_realTimeShadowMan.m_IPCameraMB.RasterBlur(shadowRaster, m_nNumBlurPass);

    if (m_bGradientDistDisappear)
        g_realTimeShadowMan.m_IPCameraGradient.RasterGradient(shadowRaster);

    return GetShadowRwTexture();
}

rw::Texture* CRealTimeShadow::GetShadowRwTexture()
{
    if (m_bAAResample)
        return m_ResampleCamera.GetRwRenderTexture();

    return m_ShadowCamera.GetRwRenderTexture();
}

void CRealTimeShadow::DrawBorderAroundTexture(const rw::RGBA& borderColor)
{
    // the filter's black border (the colour CShadows gives) is drawn with it
    if (m_bFiltered)
        return;
    if (m_bAAResample)
        m_ResampleCamera.DrawOutlineBorder(borderColor);
    else
        m_ShadowCamera.DrawOutlineBorder(borderColor);
}

void CRealTimeShadow::Render(int32 shadowNum, float ShadowStrength)
{
    int32 xPos = shadowNum % 4;
    int32 yPos = shadowNum / 4;

    rw::V2d vx[2];
    vx[0].x = xPos * 0.2f + 0.02f;
    vx[0].y = yPos * 0.2f + 0.02f;
    vx[1].x = xPos * 0.2f + 0.22f;
    vx[1].y = yPos * 0.2f + 0.22f;

    if (m_bAAResample)
        m_ResampleCamera.ShadowRasterRender(vx);
    else
        m_ShadowCamera.ShadowRasterRender(vx);
}

rw::bool32 Im2DRenderQuad(float x1, float y1, float x2, float y2, float z, float recipCamZ, float uvOffset)
{
    rw::RWDEVICE::Im2DVertex vx[4];

    vx[0].setScreenX(x1);
    vx[0].setScreenY(y1);
    vx[0].setScreenZ(z);
    vx[0].setColor(255, 255, 255, 255);
    vx[0].setRecipCameraZ(recipCamZ);
    vx[0].setU(uvOffset, recipCamZ);
    vx[0].setV(uvOffset, recipCamZ);

    vx[1].setScreenX(x1);
    vx[1].setScreenY(y2);
    vx[1].setScreenZ(z);
    vx[1].setColor(255, 255, 255, 255);
    vx[1].setRecipCameraZ(recipCamZ);
    vx[1].setU(uvOffset, recipCamZ);
    vx[1].setV(1.0f + uvOffset, recipCamZ);

    vx[2].setScreenX(x2);
    vx[2].setScreenY(y1);
    vx[2].setScreenZ(z);
    vx[2].setColor(255, 255, 255, 255);
    vx[2].setRecipCameraZ(recipCamZ);
    vx[2].setU(1.0f + uvOffset, recipCamZ);
    vx[2].setV(uvOffset, recipCamZ);

    vx[3].setScreenX(x2);
    vx[3].setScreenY(y2);
    vx[3].setScreenZ(z);
    vx[3].setColor(255, 255, 255, 255);
    vx[3].setRecipCameraZ(recipCamZ);
    vx[3].setU(1.0f + uvOffset, recipCamZ);
    vx[3].setV(1.0f + uvOffset, recipCamZ);

    rw::im2d::RenderPrimitive(rw::PRIMTYPETRISTRIP, vx, 4);

    return TRUE;
}

CRealTimeShadowManager::CRealTimeShadowManager()
{
    m_initialised = false;
    m_needReinit = false;

    for (int32 i = 0; i < MAX_NUM_REALTIME_SHADOWS; i++)
    {
        m_pRealTimeShadows[i] = NULL;
    }
}

CRealTimeShadowManager::~CRealTimeShadowManager() {}

void CRealTimeShadowManager::Init()
{
    if (m_initialised)
        return;

    for (int32 i = 0; i < MAX_NUM_REALTIME_SHADOWS; i++)
    {
        m_pRealTimeShadows[i] = new CRealTimeShadow;
        m_pRealTimeShadows[i]->Create(true, REALTIME_SHADOW_BLUR_PASSES, true);
    }

    m_IPCameraMB.Create(REALTIME_SHADOW_RESAMPLE_RES);
    m_IPCameraGradient.Create(REALTIME_SHADOW_RESAMPLE_RES);

    m_IPCameraGradient.MakeGradientRaster();
    m_initialised = true;
}

void CRealTimeShadowManager::Exit()
{
    if (m_initialised)
    {
        for (int32 i = 0; i < MAX_NUM_REALTIME_SHADOWS; i++)
        {
            delete m_pRealTimeShadows[i];
            m_pRealTimeShadows[i] = NULL;
        }

        m_IPCameraMB.Destroy();
        m_IPCameraGradient.Destroy();
        m_initialised = false;
    }
}

void CRealTimeShadowManager::Update()
{
    ZoneScopedN("CRealTimeShadowManager::Update");
    if (m_initialised && m_needReinit)
    {
        ReInit();
        m_needReinit = false;
    }

    for (int32 i = 0; i < MAX_NUM_REALTIME_SHADOWS; i++)
    {
        if (m_pRealTimeShadows[i]->m_pPhysical)
        {
            if (m_pRealTimeShadows[i]->m_usedThisFrame)
                m_pRealTimeShadows[i]->m_fadeVal = m_pRealTimeShadows[i]->m_fadeVal + REALTIME_SHADOW_FADE_STEP < REALTIME_SHADOW_FADE_MAX
                                                       ? m_pRealTimeShadows[i]->m_fadeVal + REALTIME_SHADOW_FADE_STEP
                                                       : REALTIME_SHADOW_FADE_MAX;
            else
                m_pRealTimeShadows[i]->m_fadeVal =
                    m_pRealTimeShadows[i]->m_fadeVal - REALTIME_SHADOW_FADE_STEP > 0 ? m_pRealTimeShadows[i]->m_fadeVal - REALTIME_SHADOW_FADE_STEP : 0;

            if (m_pRealTimeShadows[i]->m_fadeVal == 0)
            {
                ReturnRealTimeShadow(m_pRealTimeShadows[i]);
            }
            else
            {
                m_pRealTimeShadows[i]->Update();
                CShadows::StoreRealTimeShadow(m_pRealTimeShadows[i]->m_pPhysical, CTimeCycle::m_fShadowDisplacementX[CTimeCycle::m_CurrentStoredValue],
                                              CTimeCycle::m_fShadowDisplacementY[CTimeCycle::m_CurrentStoredValue], CTimeCycle::m_fShadowFrontX[CTimeCycle::m_CurrentStoredValue],
                                              CTimeCycle::m_fShadowFrontY[CTimeCycle::m_CurrentStoredValue], CTimeCycle::m_fShadowSideX[CTimeCycle::m_CurrentStoredValue],
                                              CTimeCycle::m_fShadowSideY[CTimeCycle::m_CurrentStoredValue]);
            }
        }
    }

    for (int32 i = 0; i < MAX_NUM_REALTIME_SHADOWS; i++)
    {
        m_pRealTimeShadows[i]->m_usedThisFrame = false;
    }
}

void CRealTimeShadowManager::ReInit()
{
    for (int32 i = 0; i < MAX_NUM_REALTIME_SHADOWS; i++)
    {
        m_pRealTimeShadows[i]->m_ShadowCamera.ReInitRasters();
        m_pRealTimeShadows[i]->m_ResampleCamera.ReInitRasters();
        m_pRealTimeShadows[i]->m_bTextureValid = false;
    }

    m_IPCameraMB.ReInitRasters();
    m_IPCameraGradient.ReInitRasters();

    m_IPCameraGradient.MakeGradientRaster();
}

void CRealTimeShadowManager::DoShadowThisFrame(CPhysical* pPhysical)
{
    bool isPlayer = false;
    if (pPhysical->GetIsTypePed())
        isPlayer = ((CPed*)pPhysical)->GetPedType() == PEDTYPE_PLAYER1;

    if (g_fx.GetFxQuality() == FX_QUALITY_VERY_HIGH || (g_fx.GetFxQuality() == FX_QUALITY_HIGH && isPlayer))
    {
        if (pPhysical->m_pRealTimeShadow)
            pPhysical->m_pRealTimeShadow->m_usedThisFrame = true;
        else
            GetRealTimeShadow(pPhysical);
    }
}

CRealTimeShadow* CRealTimeShadowManager::GetRealTimeShadow(CPhysical* pPhysical)
{
    CRealTimeShadow* pRealTimeShadow = NULL;
    bool shadowsAllowed = true;
    bool isPlayer = false;
    if (pPhysical->GetIsTypePed())
        isPlayer = ((CPed*)pPhysical)->GetPedType() == PEDTYPE_PLAYER1;

    if (!isPlayer)
    {
        CPed* pPlayerPed = (CPed*)CWorld::Players[CWorld::PlayerInFocus].pPed;
        CVehicle* pVehicle = pPlayerPed->m_pMyVehicle;
        if (pPlayerPed->m_nPedFlags.bInVehicle && pVehicle && pVehicle->m_vecMoveSpeed.MagnitudeSqr() > 0.09f)
            shadowsAllowed = false;
    }

    if (m_initialised && shadowsAllowed)
    {
        if (isPlayer)
        {
            pRealTimeShadow = m_pRealTimeShadows[0];
        }
        else
        {
            for (int i = 1; i < MAX_NUM_REALTIME_SHADOWS; i++)
            {
                if (m_pRealTimeShadows[i]->m_pPhysical == NULL)
                    pRealTimeShadow = m_pRealTimeShadows[i];
            }
        }

        if (pRealTimeShadow)
        {
            // the player's shadow is taken from its last owner, which kept pointing at it and freed it
            // again when destroyed (sa-mp has several player peds, a recreated one takes over)
            if (pRealTimeShadow->m_pPhysical)
                ReturnRealTimeShadow(pRealTimeShadow);
            pRealTimeShadow->SetShadowedObject(pPhysical);
            pPhysical->m_pRealTimeShadow = pRealTimeShadow;
            pRealTimeShadow->m_usedThisFrame = true;
            pRealTimeShadow->m_fadeVal = 0;
        }
    }

    return pRealTimeShadow;
}

void CRealTimeShadowManager::ReturnRealTimeShadow(CRealTimeShadow* pRealTimeShadow)
{
    if (m_initialised)
    {
        pRealTimeShadow->m_pPhysical->m_pRealTimeShadow = NULL;
        pRealTimeShadow->m_pPhysical = NULL;
    }
}
