#pragma once

#include "../../Core/_types.h"

// ScanWorld's points: at most the frustum's five (the camera and its far plane's corners)
#define MAX_WORLDSCAN_POINTS 5
// ScanWorld's starts: the smallest angle difference so far, and the leftmost (from it) and rightmost (from minus it)
// sector scanned
#define WORLDSCAN_ANGLE_DIFF_INIT 99999.9f
#define WORLDSCAN_EXTENT_INIT 9999

class CWorldScan
{
public:
    static void ScanWorld(rw::V2d* Points, int32 NumPoints, void (*HitFunc)(int32, int32));
};
