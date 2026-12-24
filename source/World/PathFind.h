#pragma once

#include "../Core/Maths/Vector.h"
#include "../Core/_types.h"

#include <stddef.h>

// the path map's regions: 8 x 8 regions of 750 m over the 6000 m square map (from -3000, -3000), indexed X + Y * 8
#define NUM_PATH_MAP_AREA_X 8
#define NUM_PATH_MAP_AREA_Y 8
#define NUM_PATH_MAP_AREAS (NUM_PATH_MAP_AREA_X * NUM_PATH_MAP_AREA_Y)
#define PATH_MAP_AREA_SIZE 750.0f
#define PATH_MAP_HALF_WIDTH 3000.0f // same as WORLD_HALF_SIZE (World.h)

// The two node graphs a search can use
#define PFGRAPH_CARS 0
#define PFGRAPH_PEDS 1

#define EMPTY_NODE_REGION 0xffff

// a closest-node search with no cutoff (larger than any distance found)
#define PF_HUGE_DIST 999999.9f

// The closest-node searches: the scale on a node's distance, the weight of its height difference and of its distance
// to its links, and how far out (in rings of regions) FindNodeClosestToCoors looks
#define PF_CLOSEST_NODE_DIST_SCALE 0.3f
#define PF_NODE_SEARCH_Z_WEIGHT 3.0f
#define PF_CLOSEST_NODE_LINK_WEIGHT 0.2f
#define PF_NUM_SEARCH_RINGS 5 // rings 1 to 4 round the centre region

// UpdateStreaming: it runs when the time crosses a multiple of 512 ms, and loads the regions within these ranges of
// the player (and of LoadSceneForPathNodes' centre), and of the extra position and mission vehicles
#define PF_STREAMING_PERIOD_MASK 511
#define PF_PLAYER_STREAM_RANGE 350.0f
#define PF_EXTRA_STREAM_RANGE 300.0f

// nodes*.dat's car path links, skipped: 14 bytes each
#define PF_FILE_CAR_PATH_LINK_SIZE 14
#define PF_NUM_SPARE_ADJ_NODES (16 * 12) // dynamic link slots after each region's adjacent nodes
#define PF_SCRIPT_NODE_SIDE_OFFSET 2.7f
#define PF_HALF_WIDTH_SCALE 16.0f

#define EMPTY_LINK_ADDRESS 0xffff
#define PF_LINK_INDEX_BITS 10
#define PF_LINK_INDEX_MASK 0x3ff

class CLinkAddress
{
    uint16 Address;

public:
    CLinkAddress()
    {
        Address = EMPTY_LINK_ADDRESS;
    }
    uint32 GetRegion() const
    {
        return Address >> PF_LINK_INDEX_BITS;
    }
    uint32 GetIndex() const
    {
        return Address & PF_LINK_INDEX_MASK;
    }
};

class CCarPathLink
{
public:
    int16 CoorsX;
    int16 CoorsY;
    uint16 Node1Region;
    uint16 Node1Index;
    int8 DirXb;
    int8 DirYb;
    uint8 Width;
    uint8 LanesTo : 3;
    uint8 LanesFro : 3;
    uint8 TrafficLightsNode1HasMoreNeighbours : 1;
    uint8 Dummy1 : 1;
    uint8 TrafficLightsCycle : 2;
    uint8 BridgeLights : 1;
};
static_assert(sizeof(CCarPathLink) == PF_FILE_CAR_PATH_LINK_SIZE, "nodes*.dat link size");

class CNodeAddress
{
    uint16 Region;
    uint16 Index;

public:
    CNodeAddress()
    {
        SetEmpty();
    }
    uint32 GetRegion() const
    {
        return Region;
    }
    uint32 GetIndex() const
    {
        return Index;
    }
    void Set(uint32 ArgRegion, uint32 ArgIndex)
    {
        Region = ArgRegion;
        Index = ArgIndex;
    }
    void SetEmpty()
    {
        Region = EMPTY_NODE_REGION;
    }
    bool IsEmpty() const
    {
        return Region == EMPTY_NODE_REGION;
    }
    bool operator==(const CNodeAddress& Other) const
    {
        return Region == Other.Region && Index == Other.Index;
    }
    bool operator!=(const CNodeAddress& Other) const
    {
        return Region != Other.Region || Index != Other.Index;
    }
};

// nodes*.dat's node, less its two list pointers
class CPathNode
{
public:
    enum
    {
        SPECIAL_NONE,
        SPECIAL_PARKING_PARALLEL,
        SPECIAL_PARKING_PERPENDICULAR,
    };

public:
    int16 CoorsX;
    int16 CoorsY;
    int16 CoorsZ;
    int16 DistanceToTarget;
    int16 IndexAdjacentNodes;
    CNodeAddress Address;
    uint8 Width;
    uint8 Group;
    uint8 NumberAdjNodes : 4;
    uint8 OnDeadEnd : 1;
    uint8 SwitchedOff : 1;
    uint8 RoadBlock : 1;
    uint8 WaterNode : 1;
    uint8 SwitchedOffOriginal : 1;
    uint8 AlreadyFound : 1;
    uint8 DontWanderHere : 1;
    uint8 InteriorNode : 1;
    uint8 Speed : 2;
    uint8 Dummy : 2;
    uint8 Density : 4;
    uint8 SpecialFunction : 4;
    CVector GetCoors()
    {
        return CVector((CoorsX / 8.0f), (CoorsY / 8.0f), (CoorsZ / 8.0f));
    }
};

class CPathFind
{
public:
    CPathNode* pNodes[NUM_PATH_MAP_AREAS];
    CNodeAddress* pAdjacentNodes[NUM_PATH_MAP_AREAS];
    CCarPathLink* pLinks[NUM_PATH_MAP_AREAS];
    CLinkAddress* pAdjacentLinks[NUM_PATH_MAP_AREAS];
    bool bActiveRequestForRegions;
    float RequestMinX, RequestMaxX, RequestMinY, RequestMaxY;
    int32 NumNodes[NUM_PATH_MAP_AREAS];
    int32 NumNodesCarNodes[NUM_PATH_MAP_AREAS];
    CPathFind() {}
    void Init();
    float CalcDistToAnyConnectingLinks(CPathNode* pNode, CVector SearchCoors);
    int32 FindXRegionForCoors(float X);
    int32 FindYRegionForCoors(float Y);
    float FindXCoorsForRegion(int32 Region);
    float FindYCoorsForRegion(int32 Region);
    void MarkRegionsForCoors(CVector Coors, float Range);
    void SetPathsNeededAtPosition(const CVector& posn);
    void FindNodeClosestInRegion(CNodeAddress* pNodeFound, uint16 Region, CVector SearchCoors, uint8 GraphType, float* pClosestDist, bool bIgnoreSwitchedOff,
                                 bool bIgnoreAlreadyFound, bool bBoatNodes);
    CNodeAddress FindNodeClosestToCoors(CVector SearchCoors, uint8 GraphType, float CutoffDist, bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels, bool bIgnoreAlreadyFound,
                                        bool bBoatNodes, bool bIgnoreInteriors);
    void LoadPathFindData(rw::Stream* pStream, int32 Region);
    void UnLoadPathFindData(int32 Region);
    void LoadSceneForPathNodes(CVector CenterCoors);
    void Shutdown();
    void UpdateStreaming(bool bForceLoad);
    bool AreNodesLoadedForArea(float MinX, float MaxX, float MinY, float MaxY);
    CNodeAddress FindNthNodeClosestToCoors(CVector SearchCoors, uint8 GraphType, float CutoffDist, bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels, int32 N, bool bWaterNode,
                                           bool bIgnoreInteriors, CNodeAddress* pNMinus1th);
    float FindNodeOrientationForCarPlacement(CNodeAddress CarNode);
    CVector FindNodeCoorsForScript(CNodeAddress Node, bool* pSuccess);
    CVector FindNodeCoorsForScript(CNodeAddress CurrentNode, CNodeAddress NewNode, float* pOrientation, bool* pSuccess);
    CVector FindParkingNodeInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ);
    void MakeRequestForNodesToBeLoaded(float MinX, float MaxX, float MinY, float MaxY);
    void ReleaseRequestedNodes()
    {
        bActiveRequestForRegions = false;
    }
    bool IsRegionLoaded(CNodeAddress Node)
    {
        return pNodes[Node.GetRegion()] != NULL;
    }
    CPathNode* FindNodePointer(CNodeAddress Node)
    {
        return &pNodes[Node.GetRegion()][Node.GetIndex()];
    }
};

extern CPathFind ThePaths;
