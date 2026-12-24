#include "PathFind.h"

#include "../Collision/Collision.h"
#include "../Core/General.h"
#include "../Core/MemoryMgr.h"
#include "../Core/Timer.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Player.h"
#include "../Vehicles/Vehicle.h"
#include "Pools.h"
#include "Streaming/Streaming.h"
#include "World.h"

#include <stdio.h>
#include <string.h>

// CPathNode as nodes*.dat stores it, the pointers as 32-bit values
struct CPathNodeSerialize
{
    uint32 pNext, pPrevious;
    int16 CoorsX, CoorsY, CoorsZ;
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
};
static_assert(sizeof(CPathNodeSerialize) == 28, "nodes*.dat's nodes are 28 bytes");
static_assert(sizeof(CPathNode) == sizeof(CPathNodeSerialize) - 2 * sizeof(uint32), "CPathNode is a file node less its pointers");

CPathFind ThePaths;

uint8 ToBeStreamed[NUM_PATH_MAP_AREA_X][NUM_PATH_MAP_AREA_Y];

static bool gNeedExtraPaths = false;
static CVector gPathPosn;

void CPathFind::Init()
{
    for (int32 C = 0; C < NUM_PATH_MAP_AREAS; C++)
    {
        pNodes[C] = NULL;
        pAdjacentNodes[C] = NULL;
        pLinks[C] = NULL;
        pAdjacentLinks[C] = NULL;
    }
    bActiveRequestForRegions = false;
}

void CPathFind::LoadPathFindData(rw::Stream* pStream, int32 Region)
{
    int32 NumCarPathLinks, NumAdjNodesOnList;

    pStream->read8(&NumNodes[Region], 4);
    pStream->read8(&NumNodesCarNodes[Region], 4);
    // the ped node count, then the car path links' and adjacent nodes'
    pStream->seek(4);
    pStream->read8(&NumCarPathLinks, 4);
    pStream->read8(&NumAdjNodesOnList, 4);

    if (NumNodes[Region])
    {
        pNodes[Region] = (CPathNode*)CMemoryMgr::Malloc(NumNodes[Region] * sizeof(CPathNode), 0);
        CPathNodeSerialize* pFileNodes = (CPathNodeSerialize*)CMemoryMgr::Malloc(NumNodes[Region] * sizeof(CPathNodeSerialize), 0);
        pStream->read8(pFileNodes, NumNodes[Region] * sizeof(CPathNodeSerialize));
        for (int32 i = 0; i < NumNodes[Region]; i++)
            memcpy(&pNodes[Region][i], &pFileNodes[i].CoorsX, sizeof(CPathNode));
        CMemoryMgr::Free(pFileNodes);
    }
    else
    {
        pNodes[Region] = (CPathNode*)CMemoryMgr::Malloc(sizeof(CPathNode), 0);
    }

    if (NumCarPathLinks)
    {
        pLinks[Region] = (CCarPathLink*)CMemoryMgr::Malloc(NumCarPathLinks * sizeof(CCarPathLink), 0);
        pStream->read8(pLinks[Region], NumCarPathLinks * sizeof(CCarPathLink));
    }
    else
    {
        pLinks[Region] = NULL;
    }

    // the dists and flags after the adjacent links aren't kept
    if (NumAdjNodesOnList)
    {
        pAdjacentNodes[Region] = (CNodeAddress*)CMemoryMgr::Malloc((NumAdjNodesOnList + PF_NUM_SPARE_ADJ_NODES) * sizeof(CNodeAddress), 0);
        pStream->read8(pAdjacentNodes[Region], (NumAdjNodesOnList + PF_NUM_SPARE_ADJ_NODES) * sizeof(CNodeAddress));
        pAdjacentLinks[Region] = (CLinkAddress*)CMemoryMgr::Malloc(NumAdjNodesOnList * sizeof(CLinkAddress), 0);
        pStream->read8(pAdjacentLinks[Region], NumAdjNodesOnList * sizeof(CLinkAddress));
    }
    else
    {
        pAdjacentNodes[Region] = NULL;
        pAdjacentLinks[Region] = NULL;
    }
}

void CPathFind::UnLoadPathFindData(int32 Region)
{
    if (pNodes[Region])
        CMemoryMgr::Free(pNodes[Region]);
    if (pAdjacentNodes[Region])
        CMemoryMgr::Free(pAdjacentNodes[Region]);
    if (pLinks[Region])
        CMemoryMgr::Free(pLinks[Region]);
    if (pAdjacentLinks[Region])
        CMemoryMgr::Free(pAdjacentLinks[Region]);
    pLinks[Region] = NULL;
    pAdjacentLinks[Region] = NULL;

    pNodes[Region] = NULL;
    pAdjacentNodes[Region] = NULL;
}

float CPathFind::CalcDistToAnyConnectingLinks(CPathNode* pNode, CVector SearchCoors)
{
    float SmallestDist = PF_HUGE_DIST;

    for (int32 AdjNode = 0; AdjNode < pNode->NumberAdjNodes; AdjNode++)
    {
        CNodeAddress OtherNode = pAdjacentNodes[pNode->Address.GetRegion()][pNode->IndexAdjacentNodes + AdjNode];

        if (IsRegionLoaded(OtherNode))
        {
            CPathNode* pOtherNode = FindNodePointer(OtherNode);

            CVector Crs1 = pNode->GetCoors();
            CVector Crs2 = pOtherNode->GetCoors();

            SmallestDist = CMaths::Min(SmallestDist, CCollision::DistToLineSqr(&Crs1, &Crs2, &SearchCoors));
        }
    }

    return CMaths::Sqrt(SmallestDist);
}

void CPathFind::FindNodeClosestInRegion(CNodeAddress* pNodeFound, uint16 Region, CVector SearchCoors, uint8 GraphType, float* pClosestDist, bool bIgnoreSwitchedOff,
                                        bool bIgnoreAlreadyFound, bool bBoatNodes)
{
    int32 StartNode, EndNode, Node;

    if (pNodes[Region])
    {
        switch (GraphType)
        {
            case PFGRAPH_CARS:
                StartNode = 0;
                EndNode = NumNodesCarNodes[Region];
                break;
            case PFGRAPH_PEDS:
                StartNode = NumNodesCarNodes[Region];
                EndNode = NumNodes[Region];
                break;
        }

        for (Node = StartNode; Node < EndNode; Node++)
        {
            CPathNode* pNode = &pNodes[Region][Node];

            if ((!bIgnoreSwitchedOff || !pNode->SwitchedOff) && (!bIgnoreAlreadyFound || !pNode->AlreadyFound) && bBoatNodes == pNode->WaterNode)
            {
                float DistToNode = PF_CLOSEST_NODE_DIST_SCALE * (CMaths::Abs(pNode->GetCoors().x - SearchCoors.x) + CMaths::Abs(pNode->GetCoors().y - SearchCoors.y) +
                                                                 PF_NODE_SEARCH_Z_WEIGHT * CMaths::Abs(pNode->GetCoors().z - SearchCoors.z));

                if (DistToNode < *pClosestDist)
                {
                    float TotalDist = DistToNode + PF_CLOSEST_NODE_LINK_WEIGHT * CalcDistToAnyConnectingLinks(pNode, SearchCoors);

                    if (TotalDist < *pClosestDist)
                    {
                        *pClosestDist = TotalDist;
                        pNodeFound->Set(Region, Node);
                    }
                }
            }
        }
    }
}

CNodeAddress CPathFind::FindNodeClosestToCoors(CVector SearchCoors, uint8 GraphType, float CutoffDist, bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels, bool bIgnoreAlreadyFound,
                                               bool bBoatNodes, bool bIgnoreInteriors)
{
    int32 CenterRegionX, CenterRegionY, RegionX, RegionY;
    int32 Area;
    CNodeAddress ClosestNode;
    float ClosestDist = CutoffDist, DistToBorderOfRegion;
    uint16 Region;

    ClosestNode.SetEmpty();

    CenterRegionX = FindXRegionForCoors(SearchCoors.x);
    CenterRegionY = FindYRegionForCoors(SearchCoors.y);
    Region = CenterRegionX + CenterRegionY * NUM_PATH_MAP_AREA_X;

    DistToBorderOfRegion = SearchCoors.x - FindXCoorsForRegion(CenterRegionX);
    DistToBorderOfRegion = MIN(DistToBorderOfRegion, FindXCoorsForRegion(CenterRegionX + 1) - SearchCoors.x);
    DistToBorderOfRegion = MIN(DistToBorderOfRegion, SearchCoors.y - FindYCoorsForRegion(CenterRegionY));
    DistToBorderOfRegion = MIN(DistToBorderOfRegion, FindYCoorsForRegion(CenterRegionY + 1) - SearchCoors.y);
    FindNodeClosestInRegion(&ClosestNode, Region, SearchCoors, GraphType, &ClosestDist, bIgnoreSwitchedOff, bIgnoreAlreadyFound, bBoatNodes);

    if (ClosestDist > DistToBorderOfRegion)
    {
        for (Area = 1; Area < PF_NUM_SEARCH_RINGS; Area++)
        {
            RegionX = CenterRegionX - Area;
            if (RegionX >= 0 && RegionX < NUM_PATH_MAP_AREA_X)
            {
                for (RegionY = CenterRegionY - Area; RegionY <= CenterRegionY + Area; RegionY++)
                {
                    if (RegionY >= 0 && RegionY < NUM_PATH_MAP_AREA_Y)
                    {
                        FindNodeClosestInRegion(&ClosestNode, RegionX + RegionY * NUM_PATH_MAP_AREA_X, SearchCoors, GraphType, &ClosestDist, bIgnoreSwitchedOff,
                                                bIgnoreAlreadyFound, bBoatNodes);
                    }
                }
            }

            RegionX = CenterRegionX + Area;
            if (RegionX >= 0 && RegionX < NUM_PATH_MAP_AREA_X)
            {
                for (RegionY = CenterRegionY - Area; RegionY <= CenterRegionY + Area; RegionY++)
                {
                    if (RegionY >= 0 && RegionY < NUM_PATH_MAP_AREA_Y)
                    {
                        FindNodeClosestInRegion(&ClosestNode, RegionX + RegionY * NUM_PATH_MAP_AREA_X, SearchCoors, GraphType, &ClosestDist, bIgnoreSwitchedOff,
                                                bIgnoreAlreadyFound, bBoatNodes);
                    }
                }
            }

            RegionY = CenterRegionY - Area;
            if (RegionY >= 0 && RegionY < NUM_PATH_MAP_AREA_Y)
            {
                for (RegionX = CenterRegionX - Area + 1; RegionX < CenterRegionX + Area; RegionX++)
                {
                    if (RegionX >= 0 && RegionX < NUM_PATH_MAP_AREA_X)
                    {
                        FindNodeClosestInRegion(&ClosestNode, RegionX + RegionY * NUM_PATH_MAP_AREA_X, SearchCoors, GraphType, &ClosestDist, bIgnoreSwitchedOff,
                                                bIgnoreAlreadyFound, bBoatNodes);
                    }
                }
            }

            RegionY = CenterRegionY + Area;
            if (RegionY >= 0 && RegionY < NUM_PATH_MAP_AREA_Y)
            {
                for (RegionX = CenterRegionX - Area + 1; RegionX < CenterRegionX + Area; RegionX++)
                {
                    if (RegionX >= 0 && RegionX < NUM_PATH_MAP_AREA_X)
                    {
                        FindNodeClosestInRegion(&ClosestNode, RegionX + RegionY * NUM_PATH_MAP_AREA_X, SearchCoors, GraphType, &ClosestDist, bIgnoreSwitchedOff,
                                                bIgnoreAlreadyFound, bBoatNodes);
                    }
                }
            }

            DistToBorderOfRegion += PATH_MAP_AREA_SIZE;

            if (ClosestDist < DistToBorderOfRegion)
                break;
        }
    }

    return ClosestNode;
}

int32 CPathFind::FindXRegionForCoors(float X)
{
    int32 ResultX = (X - -PATH_MAP_HALF_WIDTH) / PATH_MAP_AREA_SIZE;
    ResultX = MAX(ResultX, 0);
    ResultX = MIN(ResultX, NUM_PATH_MAP_AREA_X - 1);
    return ResultX;
}

int32 CPathFind::FindYRegionForCoors(float Y)
{
    int32 ResultY = (Y - -PATH_MAP_HALF_WIDTH) / PATH_MAP_AREA_SIZE;
    ResultY = MAX(ResultY, 0);
    ResultY = MIN(ResultY, NUM_PATH_MAP_AREA_Y - 1);
    return ResultY;
}

float CPathFind::FindXCoorsForRegion(int32 Region)
{
    return Region * PATH_MAP_AREA_SIZE - PATH_MAP_HALF_WIDTH;
}

float CPathFind::FindYCoorsForRegion(int32 Region)
{
    return Region * PATH_MAP_AREA_SIZE - PATH_MAP_HALF_WIDTH;
}

void CPathFind::Shutdown()
{
    for (int32 RegionX = 0; RegionX < NUM_PATH_MAP_AREA_X; RegionX++)
    {
        for (int32 RegionY = 0; RegionY < NUM_PATH_MAP_AREA_Y; RegionY++)
        {
            int32 RegionIndex = RegionX + RegionY * NUM_PATH_MAP_AREA_X;
            if (pNodes[RegionIndex])
            {
                CStreaming::RemovePathRegion(RegionIndex);
            }
        }
    }
}

void CPathFind::MarkRegionsForCoors(CVector Coors, float Range)
{
    int32 MinRegionX = MAX(0, FindXRegionForCoors(Coors.x - Range));
    int32 MaxRegionX = MIN(NUM_PATH_MAP_AREA_X - 1, FindXRegionForCoors(Coors.x + Range));
    int32 MinRegionY = MAX(0, FindXRegionForCoors(Coors.y - Range));
    int32 MaxRegionY = MIN(NUM_PATH_MAP_AREA_Y - 1, FindYRegionForCoors(Coors.y + Range));

    for (int32 RegionX = MinRegionX; RegionX <= MaxRegionX; RegionX++)
    {
        for (int32 RegionY = MinRegionY; RegionY <= MaxRegionY; RegionY++)
        {
            ToBeStreamed[RegionX][RegionY] = true;
        }
    }
}

void CPathFind::SetPathsNeededAtPosition(const CVector& posn)
{
    gPathPosn = posn;
    gNeedExtraPaths = true;
}

void CPathFind::UpdateStreaming(bool bForceLoad)
{
    if (bForceLoad || gNeedExtraPaths || (CTimer::GetTimeInMilliseconds() & ~PF_STREAMING_PERIOD_MASK) != (CTimer::GetPreviousTimeInMilliseconds() & ~PF_STREAMING_PERIOD_MASK))
    {
        int32 RegionY, RegionX;

        for (RegionX = 0; RegionX < NUM_PATH_MAP_AREA_X; RegionX++)
        {
            for (RegionY = 0; RegionY < NUM_PATH_MAP_AREA_Y; RegionY++)
            {
                ToBeStreamed[RegionX][RegionY] = false;
            }
        }

        if (FindPlayerPed())
        {
            MarkRegionsForCoors(FindPlayerCoors(), PF_PLAYER_STREAM_RANGE);
        }

        if (gNeedExtraPaths)
        {
            MarkRegionsForCoors(gPathPosn, PF_EXTRA_STREAM_RANGE);
            gNeedExtraPaths = false;
        }

        if (bActiveRequestForRegions)
        {
            for (RegionX = FindXRegionForCoors(RequestMinX); RegionX <= FindXRegionForCoors(RequestMaxX); RegionX++)
                for (RegionY = FindYRegionForCoors(RequestMinY); RegionY <= FindYRegionForCoors(RequestMaxY); RegionY++)
                    ToBeStreamed[RegionX][RegionY] = true;
        }

        CVehiclePool& VehPool = CPools::GetVehiclePool();
        CVehicle* pVehicle;
        int32 i = VehPool.GetSize();
        while (i--)
        {
            pVehicle = VehPool.GetSlot(i);
            if (pVehicle)
            {
                if (pVehicle->GetVehicleType() != VEHICLE_TYPE_HELI && pVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE && pVehicle->GetVehicleType() != VEHICLE_TYPE_BOAT &&
                    pVehicle->GetVehicleType() != VEHICLE_TYPE_TRAIN && pVehicle->GetVehicleType() != VEHICLE_TYPE_FAKE_PLANE)
                {
                    if (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
                    {
                        MarkRegionsForCoors(pVehicle->GetPosition(), PF_EXTRA_STREAM_RANGE);
                    }
                }
            }
        }

        for (RegionX = 0; RegionX < NUM_PATH_MAP_AREA_X; RegionX++)
        {
            for (RegionY = 0; RegionY < NUM_PATH_MAP_AREA_Y; RegionY++)
            {
                int32 RegionIndex = RegionX + RegionY * NUM_PATH_MAP_AREA_X;
                if (ToBeStreamed[RegionX][RegionY])
                {
                    if (!pNodes[RegionIndex])
                        CStreaming::RequestPathRegion(RegionIndex, STRFLAG_FORCE_LOAD);
                }
                else
                {
                    if (pNodes[RegionIndex])
                    {
                        CStreaming::RemovePathRegion(RegionIndex);
                    }
                }
            }
        }
    }
}

bool CPathFind::AreNodesLoadedForArea(float MinX, float MaxX, float MinY, float MaxY)
{
    int32 BlockXMin, BlockYMin, BlockXMax, BlockYMax, LoopX, LoopY;

    BlockXMin = FindXRegionForCoors(MinX);
    BlockYMin = FindYRegionForCoors(MinY);
    BlockXMax = FindXRegionForCoors(MaxX);
    BlockYMax = FindYRegionForCoors(MaxY);

    for (LoopX = BlockXMin; LoopX <= BlockXMax; LoopX++)
    {
        for (LoopY = BlockYMin; LoopY <= BlockYMax; LoopY++)
        {
            if (!pNodes[LoopX + LoopY * NUM_PATH_MAP_AREA_X])
                return false;
        }
    }
    return true;
}

void CPathFind::LoadSceneForPathNodes(CVector CenterCoors)
{
    int32 RegionX, RegionY;

    memset(ToBeStreamed, 0, sizeof(ToBeStreamed));

    MarkRegionsForCoors(CenterCoors, PF_PLAYER_STREAM_RANGE);

    for (RegionX = 0; RegionX < NUM_PATH_MAP_AREA_X; RegionX++)
    {
        for (RegionY = 0; RegionY < NUM_PATH_MAP_AREA_Y; RegionY++)
        {
            if (ToBeStreamed[RegionX][RegionY])
            {
                int32 RegionIndex = RegionX + RegionY * NUM_PATH_MAP_AREA_X;

                CStreaming::RequestPathRegion(RegionIndex, 0);
            }
        }
    }
}

CNodeAddress CPathFind::FindNthNodeClosestToCoors(CVector SearchCoors, uint8 GraphType, float CutoffDist, bool bIgnoreSwitchedOff, bool bIgnoreBetweenLevels, int32 N,
                                                  bool bWaterNode, bool bIgnoreInteriors, CNodeAddress* pNMinus1th)
{
    CNodeAddress NodeFound;

    for (int32 Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        if (pNodes[Region])
        {
            int32 StartNode = GraphType == PFGRAPH_CARS ? 0 : NumNodesCarNodes[Region];
            int32 EndNode = GraphType == PFGRAPH_CARS ? NumNodesCarNodes[Region] : NumNodes[Region];
            for (int32 Node = StartNode; Node < EndNode; Node++)
                pNodes[Region][Node].AlreadyFound = false;
        }
    }

    while (N > 0)
    {
        NodeFound = FindNodeClosestToCoors(SearchCoors, GraphType, CutoffDist, bIgnoreSwitchedOff, bIgnoreBetweenLevels, true, bWaterNode, bIgnoreInteriors);
        if (pNMinus1th)
            *pNMinus1th = NodeFound;
        if (NodeFound.IsEmpty())
            return NodeFound;
        FindNodePointer(NodeFound)->AlreadyFound = true;
        N--;
    }

    return FindNodeClosestToCoors(SearchCoors, GraphType, CutoffDist, bIgnoreSwitchedOff, bIgnoreBetweenLevels, true, bWaterNode, false);
}

float CPathFind::FindNodeOrientationForCarPlacement(CNodeAddress CarNode)
{
    if (CarNode.IsEmpty() || !pNodes[CarNode.GetRegion()])
        return 0.0f;

    CPathNode* pNode = FindNodePointer(CarNode);
    if (pNode->NumberAdjNodes == 0)
        return 0.0f;

    // first link with a lane going away from this node
    int32 NodeToUse;
    for (NodeToUse = 0; NodeToUse < pNode->NumberAdjNodes - 1; NodeToUse++)
    {
        CLinkAddress AdjLink = pAdjacentLinks[CarNode.GetRegion()][pNode->IndexAdjacentNodes + NodeToUse];
        if (pNodes[AdjLink.GetRegion()] && pLinks[AdjLink.GetRegion()])
        {
            CCarPathLink* pLink = &pLinks[AdjLink.GetRegion()][AdjLink.GetIndex()];
            if (pLink->Node1Region == CarNode.GetRegion() && pLink->Node1Index == CarNode.GetIndex() ? pLink->LanesFro : pLink->LanesTo)
                break;
        }
    }

    CNodeAddress AdjNode = pAdjacentNodes[CarNode.GetRegion()][pNode->IndexAdjacentNodes + NodeToUse];
    if (!pNodes[AdjNode.GetRegion()])
        return 0.0f;

    CVector Diff = FindNodePointer(AdjNode)->GetCoors() - pNode->GetCoors();
    Diff.z = 0.0f;
    Diff.Normalise();
    return RADTODEG(CMaths::ATan2(-Diff.x, Diff.y));
}

CVector CPathFind::FindNodeCoorsForScript(CNodeAddress Node, bool* pSuccess)
{
    if (Node.IsEmpty() || !IsRegionLoaded(Node))
    {
        if (pSuccess)
            *pSuccess = false;
        return CVector(0.0f, 0.0f, 0.0f);
    }
    if (pSuccess)
        *pSuccess = true;

    CPathNode* pNode = FindNodePointer(Node);
    if (pNode->Width == 0 || pNode->NumberAdjNodes == 0)
        return pNode->GetCoors();

    CNodeAddress AdjNode = pAdjacentNodes[Node.GetRegion()][pNode->IndexAdjacentNodes];
    if (!IsRegionLoaded(AdjNode))
        return pNode->GetCoors();

    CPathNode* pAdjNode = FindNodePointer(AdjNode);
    CVector2D Dir(pAdjNode->GetCoors().x - pNode->GetCoors().x, pAdjNode->GetCoors().y - pNode->GetCoors().y);
    Dir.Normalise();
    if (Dir.x < 0.0f)
    {
        Dir.x = -Dir.x;
        Dir.y = -Dir.y;
    }
    return pNode->GetCoors() + CVector(-Dir.y, Dir.x, 0.0f) * (PF_SCRIPT_NODE_SIDE_OFFSET + pNode->Width / PF_HALF_WIDTH_SCALE);
}

CVector CPathFind::FindNodeCoorsForScript(CNodeAddress CurrentNode, CNodeAddress NewNode, float* pOrientation, bool* pSuccess)
{
    if (CurrentNode.IsEmpty() || NewNode.IsEmpty() || !IsRegionLoaded(CurrentNode) || !IsRegionLoaded(NewNode))
    {
        if (pSuccess)
            *pSuccess = false;
        return CVector(0.0f, 0.0f, 0.0f);
    }
    if (pSuccess)
        *pSuccess = true;

    CPathNode* pCurrentNode = FindNodePointer(CurrentNode);
    CPathNode* pNewNode = FindNodePointer(NewNode);

    *pOrientation = RADTODEG(CMaths::ATan2(-(pNewNode->GetCoors().x - pCurrentNode->GetCoors().x), pNewNode->GetCoors().y - pCurrentNode->GetCoors().y));

    if (pCurrentNode->Width == 0)
        return pCurrentNode->GetCoors();

    CVector Dir(pNewNode->GetCoors().x - pCurrentNode->GetCoors().x, pNewNode->GetCoors().y - pCurrentNode->GetCoors().y, 0.0f);
    Dir.Normalise();
    return pCurrentNode->GetCoors() + CVector(Dir.y, -Dir.x, 0.0f) * (PF_SCRIPT_NODE_SIDE_OFFSET + pCurrentNode->Width / PF_HALF_WIDTH_SCALE);
}

CVector CPathFind::FindParkingNodeInArea(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ)
{
    static int32 LookingForIndex = 0;
    CVector Found0, FoundIndex;
    bool bFound0 = false, bFoundIndex = false;
    int32 Index = 0;

    for (int32 Region = 0; Region < NUM_PATH_MAP_AREAS; Region++)
    {
        if (!pNodes[Region])
            continue;
        for (int32 Node = 0; Node < NumNodesCarNodes[Region]; Node++)
        {
            CPathNode* pNode = &pNodes[Region][Node];
            CVector Coors = pNode->GetCoors();
            if (Coors.x > MinX && Coors.x < MaxX && Coors.y > MinY && Coors.y < MaxY && Coors.z > MinZ && Coors.z < MaxZ &&
                pNode->SpecialFunction == CPathNode::SPECIAL_PARKING_PERPENDICULAR)
            {
                if (Index == 0)
                {
                    Found0 = Coors;
                    bFound0 = true;
                }
                if (Index == LookingForIndex)
                {
                    FoundIndex = Coors;
                    bFoundIndex = true;
                }
                Index++;
            }
        }
    }

    LookingForIndex++;
    if (LookingForIndex >= Index)
        LookingForIndex = 0;

    if (!bFound0)
        return CVector(0.0f, 0.0f, 0.0f);
    return bFoundIndex ? FoundIndex : Found0;
}

void CPathFind::MakeRequestForNodesToBeLoaded(float MinX, float MaxX, float MinY, float MaxY)
{
    bActiveRequestForRegions = true;
    RequestMinX = MinX;
    RequestMaxX = MaxX;
    RequestMinY = MinY;
    RequestMaxY = MaxY;

    UpdateStreaming(true);
}
