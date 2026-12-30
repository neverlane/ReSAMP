#pragma once

#include "../Core/Maths/Rect.h"
#include "../Core/Templates/Pool.h"
#include "../Core/_types.h"

#include <vector>

struct SColRecord;
class CQuadTreeNode;
class CRect;
class CVector;

typedef struct
{
    CRect bb;
    char name[18];
    int16 firstModel;
    int16 lastModel;
    int16 refCount;
    bool loaded;
    bool required;
    bool inMemoryAlways;
    bool interior;
} ColDef;

#define NUM_COL_SLOTS 20000                  // SA-MP increases the collision file pool capacity
#define COLSTORE_QUADTREE_DEPTH 3            // CColStore's quad tree (over WORLD_HALF_SIZE's square): the tree's depth
// BoundingBoxesPostProcess grows each slot's box by COLDEF_BOX_GROWTH. A slot of another area than the current one is
// required only COLDEF_OTHER_AREA_INSET inside that box, and LoadCollision, RequestCollision and HasCollisionLoaded
// load one only COLDEF_LOAD_INSET inside it (negative: DoesIntersect's margin)
#define COLDEF_BOX_GROWTH 120.0f
#define COLDEF_OTHER_AREA_INSET -80.0f
#define COLDEF_LOAD_INSET -110.0f
#define COLSTORE_VEHICLE_LOOKAHEAD 20.0f            // LoadCollision looks this many time steps ahead of the player's vehicle

class CColStore
{
    static CPool<ColDef, ColDef>* ms_pColPool;
    static CQuadTreeNode* ms_pQuadTree;
    static bool m_onlyBB;
    static int32 ms_nNumSlots;            // optimisation: one past the highest slot ever added, the loops stop there and not at the 20000 slots sa-mp allows

public:
    static void Initialise();
    static void Shutdown();
    static int32 GetSize()
    {
        return NUM_COL_SLOTS;
    }
    static int32 AddColSlot(const char* pName);
    static void GetNumLoaded(int32* pNumSlots, int32* pNumLoaded);            // the slots and those in memory, for the debug overlay
    static void RemoveColSlot(int32 index);
    static bool IsValidSlot(int32 index)
    {
        return ms_pColPool->GetSlot(index) != NULL;
    }
    static int32 FindColSlot(const char* pName);
    static void AddRef(int32 index);
    static void RemoveRef(int32 index);
    static void LoadCol(int32 index, const char* pFilename);
    static void LoadCol(int32 index, std::vector<SColRecord>& aRecords);
    static void RemoveCol(int32 index);
    static void IncludeModelIndex(int32 index, int32 modelIndex);
    static int32 GetFirstModel(int32 index)
    {
        ColDef* pColDef = ms_pColPool->GetSlot(index);
        return pColDef->firstModel;
    }

    static int32 GetLastModel(int32 index)
    {
        ColDef* pColDef = ms_pColPool->GetSlot(index);
        return pColDef->lastModel;
    }
    static CRect& GetBoundingBox(int32 index);
    static void SetCollisionRequired(const CVector& posn, int32 areaCode);
    static void LoadCollision(CVector posn, bool bLoadScene);
    static void AddCollisionNeededAtPosn(const CVector& posn);
    static void RequestCollision(const CVector& posn, int32 areaCode);
    static bool HasCollisionLoaded(const CVector& posn, int32 areaCode);
    static void LoadAllBoundingBoxes();
    static void BoundingBoxesPostProcess();
    static void RemoveAllCollision();
    static void LoadAllCollision();
};
