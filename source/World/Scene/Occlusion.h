#pragma once

#include "../../Core/_types.h"

namespace rw
{
namespace vk
{
struct OcclusionDepth;
}
}

// hi-z: the depth of what the gpu drew a frame or few ago, CGpuScene culls what's behind it. the ipls' occluders aren't
// used
class COcclusion
{
public:
    static void CaptureDepth();            // the frame's gpu culled buildings drawn once more, small. after their dispatch, outside the camera's update
    static void Shutdown();
    static int32 GetDepthAge();            // -1 off, -2 without a depth, else its age in ms
    // the last captured: its levels' address and the margin for the camera's move since. NULL if the frame can't be
    // culled with it
    static const rw::vk::OcclusionDepth* GetDepth(uint64* pAddress, float* pMargin);
};
