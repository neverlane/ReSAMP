#include "../../App/Skeleton.h"
#include "../../FrontEnd/Frontend.h"
#include "../Draw.h"

void CameraSize(rw::Camera* camera, rw::Rect* rect, float viewWindow, float aspectRatio)
{
    if (camera)
    {
        rw::Rect origSize;
        rw::V2d vw;
        rw::VideoMode videoMode;
        rw::Rect r;

        rw::Engine::getVideoModeInfo(&videoMode, rw::Engine::getCurrentVideoMode());

        origSize.w = camera->frameBuffer->width;
        origSize.h = camera->frameBuffer->height;

        if (!rect)
        {
            // off windows fullscreen has no mode change (x11, wayland), the camera keeps the window's size
#if defined(PLATFORM_WINDOWS)
            if (videoMode.flags & rw::VIDEOMODEEXCLUSIVE)
            {
                r.w = videoMode.width;
                r.h = videoMode.height;
            }
            else
#endif
            {
                r.w = origSize.w;
                r.h = origSize.h;
            }

            r.x = r.y = 0;
            rect = &r;
        }

        if (origSize.w != rect->w || origSize.h != rect->h)
        {
            rw::Raster* raster;
            rw::Raster* zRaster;

            raster = camera->frameBuffer;
            zRaster = camera->zBuffer;

            raster->width = zRaster->width = rect->w;
            raster->height = zRaster->height = rect->h;
        }

        // a fixed widescreen setting applies in a window too, where the original took the window's shape
        if ((videoMode.flags & rw::VIDEOMODEEXCLUSIVE) || FrontEndMenuManager.m_PrefsUseWideScreen != ASPECT_RATIO_DEFAULT)
        {
            vw.x = viewWindow;
            vw.y = viewWindow / aspectRatio;
        }
        else if (rect->w > rect->h)
        {
            vw.x = viewWindow;
            vw.y = viewWindow * rect->h / rect->w;
        }
        else
        {
            vw.x = viewWindow * rect->w / rect->h;
            vw.y = viewWindow;
        }

        camera->setViewWindow(&vw);

        RsSetScreenSize(rect->w, rect->h);
    }
}

void CameraDestroy(rw::Camera* camera)
{
    rw::Raster *raster, *tmpRaster;
    rw::Frame* frame;

    if (camera)
    {
        frame = camera->getFrame();
        if (frame)
        {
            camera->setFrame(NULL);
            frame->destroy();
        }

        raster = camera->frameBuffer;
        if (raster)
        {
            tmpRaster = raster->parent;

            raster->destroy();

            if (tmpRaster && tmpRaster != raster)
            {
                tmpRaster->destroy();
            }
        }

        raster = camera->zBuffer;
        if (raster)
        {
            tmpRaster = raster->parent;

            raster->destroy();

            if (tmpRaster && tmpRaster != raster)
            {
                tmpRaster->destroy();
            }
        }

        camera->destroy();
    }
}

rw::Camera* CameraCreate(int32 width, int32 height, rw::bool32 zBuffer)
{
    rw::Camera* camera;

    camera = rw::Camera::create();
    if (camera)
    {
        camera->setFrame(rw::Frame::create());
        camera->frameBuffer = rw::Raster::create(width, height, 0, rw::Raster::CAMERA);
        if (zBuffer)
            camera->zBuffer = rw::Raster::create(width, height, 0, rw::Raster::ZBUFFER);

        if (camera->getFrame() && camera->frameBuffer && camera->frameBuffer->parent && (!zBuffer || (camera->zBuffer && camera->zBuffer->parent)))
        {
            return camera;
        }
    }
    CameraDestroy(camera);
    return NULL;
}
