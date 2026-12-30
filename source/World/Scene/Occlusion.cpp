#include "Occlusion.h"

#include "../../Core/Timer.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/RwStuff/Setup.h"
#include "../Camera/Camera.h"
#include "FrameView.h"
#include "GpuScene.h"
#include "Renderer.h"

// past this the camera's view differs too much from the depth's
static const float DEPTH_CULL_MAX_CAMERA_MOVE = 5.0f;
static const float DEPTH_CULL_MARGIN = 0.5f;
// ms, what it saw has moved since: the first frames after a pause or after it was turned on
static const uint32 DEPTH_CULL_MAX_AGE = 300;
// optimisation: the gpu's capture costs more than the culling saves every frame at high fps
static const uint32 DEPTH_CULL_CAPTURE_INTERVAL = 8;

// optimisation: its own single sampled depth and not the scene's. that one's multisampled and its reading alone costs
// the gpu more than all of this. a multiple of the levels' size, their texels are the farthest of 2x2
static const int32 DEPTH_WIDTH = rw::vk::OCCLUSION_W * 2;
static const int32 DEPTH_HEIGHT = rw::vk::OCCLUSION_H * 2;

static rw::Camera* s_pCamera;
static uint32 s_nLastCapture;

static bool CreateCamera()
{
    rw::Raster* pRaster = rw::Raster::create(DEPTH_WIDTH, DEPTH_HEIGHT, 0, rw::Raster::CAMERATEXTURE);
    rw::Raster* pZRaster = rw::Raster::create(DEPTH_WIDTH, DEPTH_HEIGHT, 0, rw::Raster::ZBUFFER);
    if (!pRaster || !pZRaster)
    {
        if (pRaster)
            pRaster->destroy();
        if (pZRaster)
            pZRaster->destroy();
        return false;
    }
    s_pCamera = rw::Camera::create();
    s_pCamera->setFrame(rw::Frame::create());
    s_pCamera->frameBuffer = pRaster;
    s_pCamera->zBuffer = pZRaster;
    return true;
}

void COcclusion::CaptureDepth()
{
    CRenderZone zone("COcclusion::CaptureDepth");
    uint32 now = g_view.time;
    if (!CGpuScene::IsEnabled() || (now - s_nLastCapture < DEPTH_CULL_CAPTURE_INTERVAL && now >= s_nLastCapture))
        return;
    if (CGpuScene::GetNumCandidates() == 0 || (!s_pCamera && !CreateCamera()))
        return;
    s_nLastCapture = now;

    rw::V2d viewWindow;
    viewWindow.x = CMaths::Tan(g_view.fov * (PI / 360.0f));
    viewWindow.y = viewWindow.x / g_view.aspectRatio;
    s_pCamera->setViewWindow(&viewWindow);
    s_pCamera->setNearPlane(Scene.camera->nearPlane);
    s_pCamera->setFarPlane(g_view.colours.m_fFarClip);
    s_pCamera->getFrame()->transform(Scene.camera->getFrame()->getLTM(), rw::COMBINEREPLACE);

    rw::RGBA black = {0, 0, 0, 255};
    s_pCamera->clear(&black, rw::Camera::CLEARIMAGE | rw::Camera::CLEARZ);
    s_pCamera->beginUpdate();
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
    CGpuScene::DrawDepth(GPU_SCENE_ROADS);
    CGpuScene::DrawDepth(GPU_SCENE_MAIN);
    s_pCamera->endUpdate();

    // the lods as far behind as they're drawn
    float zShift = s_pCamera->zShift;
    s_pCamera->zShift += CRenderer::LOD_Z_SHIFT;
    s_pCamera->beginUpdate();
    CGpuScene::DrawDepth(GPU_SCENE_LODS);
    s_pCamera->endUpdate();
    s_pCamera->zShift = zShift;

    s_pCamera->beginUpdate();
    rw::vk::occlusionCapture(now);
    s_pCamera->endUpdate();
}

void COcclusion::Shutdown()
{
    if (!s_pCamera)
        return;
    rw::Frame* pFrame = s_pCamera->getFrame();
    s_pCamera->setFrame(NULL);
    pFrame->destroy();
    s_pCamera->frameBuffer->destroy();
    s_pCamera->zBuffer->destroy();
    s_pCamera->frameBuffer = NULL;
    s_pCamera->zBuffer = NULL;
    s_pCamera->destroy();
    s_pCamera = NULL;
}

int32 COcclusion::GetDepthAge()
{
    if (!CGpuScene::IsEnabled())
        return -1;
    uint64 address;
    float margin;
    const rw::vk::OcclusionDepth* pDepth = GetDepth(&address, &margin);
    return pDepth ? (int32)(CTimer::GetTimeInMilliseconds() - pDepth->tag) : -2;
}

const rw::vk::OcclusionDepth* COcclusion::GetDepth(uint64* pAddress, float* pMargin)
{
    rw::uint64 address;
    const rw::vk::OcclusionDepth* pDepth = rw::vk::occlusionDepth(&address);
    *pAddress = address;
    if (pDepth == NULL || TheCamera.m_bMirrorActive || CTimer::GetTimeInMilliseconds() - pDepth->tag > DEPTH_CULL_MAX_AGE)
        return NULL;
    float fMove = (TheCamera.GetPosition() - CVector(pDepth->camPos.x, pDepth->camPos.y, pDepth->camPos.z)).Magnitude();
    *pMargin = fMove + DEPTH_CULL_MARGIN;
    return fMove <= DEPTH_CULL_MAX_CAMERA_MOVE ? pDepth : NULL;
}
