#pragma once

#include "../../Core/_types.h"

#define MAX_WORLDSCAN_POINTS 5            // the camera and its far plane's corners
#define WORLDSCAN_ANGLE_DIFF_INIT 99999.9f
#define WORLDSCAN_EXTENT_INIT 9999

class CWorldScan
{
public:
    static void ScanWorld(rw::V2d* Points, int32 NumPoints, void (*HitFunc)(int32, int32));
};
