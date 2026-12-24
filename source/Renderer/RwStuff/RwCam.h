// RwCam.cpp's camera helpers
#pragma once

void CameraSize(rw::Camera* camera, rw::Rect* rect, float viewWindow, float aspectRatio);
// NULL when a raster couldn't be made
rw::Camera* CameraCreate(int32 width, int32 height, rw::bool32 zBuffer);
void CameraDestroy(rw::Camera* camera);
