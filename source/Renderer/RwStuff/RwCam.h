#pragma once

rw::Camera* CameraCreate(int32 width, int32 height, rw::bool32 zBuffer);            // NULL when a raster couldn't be made
void CameraDestroy(rw::Camera* camera);
