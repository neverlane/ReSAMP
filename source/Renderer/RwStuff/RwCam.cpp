#include "RwCam.h"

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
