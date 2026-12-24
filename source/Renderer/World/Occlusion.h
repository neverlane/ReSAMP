#pragma once

#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/_types.h"

class CActiveOccluder;
class CMatrix;
#ifdef RW_VULKAN
namespace rw
{
namespace vk
{
struct OcclusionDepth;
}
} // namespace rw
#endif

class COccluder
{
    int16 iCenterX;
    int16 iCenterY;
    int16 iCenterZ;
    int16 iLength;
    int16 iWidth;
    int16 iHeight;
    uint8 iRotZ;
    uint8 iRotY;
    uint8 iRotX;

public:
    int16 NextInList : 15;
    int16 bDontStream : 1;

    bool ProcessOneOccluder(CActiveOccluder* pActive);
    bool ProcessLineSegment(int32 Pnt1, int32 Pnt2, CActiveOccluder* pActive);
    bool NearCamera();

    float GetCenterX()
    {
        return iCenterX / 4.0f;
    }
    float GetCenterY()
    {
        return iCenterY / 4.0f;
    }
    float GetCenterZ()
    {
        return iCenterZ / 4.0f;
    }
    void SetCenterX(float Val)
    {
        iCenterX = Val * 4.0f;
    }
    void SetCenterY(float Val)
    {
        iCenterY = Val * 4.0f;
    }
    void SetCenterZ(float Val)
    {
        iCenterZ = Val * 4.0f;
    }

    float GetLength()
    {
        return iLength / 4.0f;
    }
    float GetWidth()
    {
        return iWidth / 4.0f;
    }
    float GetHeight()
    {
        return iHeight / 4.0f;
    }
    void SetLength(float Val)
    {
        iLength = Val * 4.0f;
    }
    void SetWidth(float Val)
    {
        iWidth = Val * 4.0f;
    }
    void SetHeight(float Val)
    {
        iHeight = Val * 4.0f;
    }

    float GetRotX()
    {
        return iRotX * (TWOPI / 256.0f);
    }
    float GetRotY()
    {
        return iRotY * (TWOPI / 256.0f);
    }
    float GetRotZ()
    {
        return iRotZ * (TWOPI / 256.0f);
    }
    void SetRotX(float Val)
    {
        iRotX = Val * (256.0f / TWOPI);
    }
    void SetRotY(float Val)
    {
        iRotY = Val * (256.0f / TWOPI);
    }
    void SetRotZ(float Val)
    {
        iRotZ = Val * (256.0f / TWOPI);
    }
};

struct COcclusionLine
{
    float BaseX;
    float BaseY;
    float DeltaX;
    float DeltaY;
    float Length;
};

// a CActiveOccluder's outline on screen (a box's silhouette has up to six edges) and the faces it hides behind (a box
// shows the camera up to three)
#define MAX_ACTIVE_OCCLUDER_LINES 6
#define MAX_ACTIVE_OCCLUDER_FACES 3

class CActiveOccluder
{
public:
    COcclusionLine Lines[MAX_ACTIVE_OCCLUDER_LINES];
    int16 DistToCam;
    int8 LinesUsed;
    int8 FacesUsed;
    CVector FaceNormals[MAX_ACTIVE_OCCLUDER_FACES];
    float FaceOffset[MAX_ACTIVE_OCCLUDER_FACES];

    bool IsPointWithinOcclusionArea(float PointX, float PointY, float Radius);
    bool IsPointBehindOccluder(CVector Pos, float Radius);
};

#define NUM_OCCLUDERS 1000
// the hi-z's levels: the gpu's, then down to 1x1 from its last
#define OCCLUSION_DEPTH_LEVELS 9
#define NUM_INTERIOR_OCCLUDERS 40
#define NUM_ACTIVE_OCCLUDERS 28

// ProcessLineSegment: an edge with an end behind the camera is cut where it crosses this view depth
#define OCCLUSION_NEAR_CLIP_Z 1.1f
// ProcessOneOccluder: an occluder whose centre's view depth is outside these isn't used
#define OCCLUSION_MIN_CENTRE_Z -150.0f
#define OCCLUSION_MAX_CENTRE_Z 300.0f
// ProcessOneOccluder: the screen extents' start (the minimums from it, the maximums from minus it)
#define OCCLUSION_SCREEN_EXTENT_INIT 999999.88f
// ProcessOneOccluder: an occluder narrower or lower on screen than these fractions of it hides nothing (a flat one,
// with a zero length, width or height, and a box)
#define OCCLUDER_FLAT_MIN_SCREEN_WIDTH 0.1f
#define OCCLUDER_FLAT_MIN_SCREEN_HEIGHT 0.07f
#define OCCLUDER_BOX_MIN_SCREEN_WIDTH 0.15f
#define OCCLUDER_BOX_MIN_SCREEN_HEIGHT 0.1f
// COccluder::NearCamera: an occluder whose nearest side is within this of the camera goes on the nearby list
#define OCCLUDER_NEAR_CAMERA_DIST 250.0f
// ProcessBeforeRendering: the far-away occluders tested for NearCamera each frame
#define OCCLUDERS_FAR_AWAY_PER_FRAME 16
// CEntity::IsEntityOccluded: the bound sphere's screen size is this much of its radius, and an entity longer or wider
// than OCCLUSION_BIG_ENTITY_SIZE and taller than OCCLUSION_BIG_ENTITY_HEIGHT has two more corners tested
#define OCCLUSION_ENTITY_RADIUS_SCALE 0.9f
#define OCCLUSION_BIG_ENTITY_SIZE 60.0f
#define OCCLUSION_BIG_ENTITY_HEIGHT 30.0f

// the map's occluders are in two lists linked by index (NextInList, -1 ending them): the far-away one, walked a few
// at a time each frame for those that came near the camera, and the nearby one, processed every frame
class COcclusion
{
public:
    static COccluder aOccluders[NUM_OCCLUDERS];
    static int32 NumOccludersOnMap;
    static COccluder aInteriorOccluders[NUM_INTERIOR_OCCLUDERS];
    static int32 NumInteriorOccludersOnMap;
    static CActiveOccluder aActiveOccluders[NUM_ACTIVE_OCCLUDERS];
    static int32 NumActiveOccluders;
    static int16 FarAwayList;
    static int16 NearbyList;
    static int16 ListWalkThroughFA;
    static int16 PreviousListWalkThroughFA;

    static void Init();
    static void AddOne(CMatrix);
    static void AddOne(float X, float Y, float Z, float ArgWidth, float ArgLength, float ArgHeight, float ZRot, float YRot, float XRot, uint32 Flags, bool bInterior);
    static void ProcessBeforeRendering();
    static bool OccluderHidesBehind(CActiveOccluder* pTestOcc, CActiveOccluder* pHideOcc);

    // hi-z from the gpu's depth of a few frames ago
    static bool IsDepthCullingOn();
    static void SetupDepthCulling();
    static void CaptureDepth();
    static bool IsBehindDepth(CEntity* pEntity);
    // -1 off, -2 without a depth, else its age in ms
    static int32 GetDepthAge();
#ifdef RW_VULKAN
    // what IsBehindDepth culls with this frame, NULL if it doesn't: the levels (OCCLUSION_DEPTH_LEVELS), the margin
    static const rw::vk::OcclusionDepth* GetDepthCulling(const float* const** pppLevels, float* pMargin);
#endif
};
