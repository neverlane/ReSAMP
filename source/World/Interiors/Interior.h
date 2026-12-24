#pragma once

#include "../../Core/_types.h"
#include "../2dEffect.h"
#include "FurnitureManager.h"

class CEntity;

class CVector;
class InteriorGroup_c;

// an interior's tile grid (m_tiles: 30 by 30 at most), and its goto points and exit points
#define MAX_INTERIOR_TILES 30
#define MAX_INTERIOR_GOTO_PTS 16
#define MAX_INTERIOR_EXIT_PTS 8

// the statuses of Interior_c::m_tiles (SetTilesStatus, GetTileStatus); nothing sets 1
#define TILE_EMPTY 0
#define TILE_RESERVED 2             // kept free of furniture: corners, beside beds, rugs and the items left on the floor
#define TILE_ROUTE 3                // the walkway the furnishing leaves, where the goto points go
#define TILE_GOTO_PT 4              // a goto point's tile (AddGotoPt)
#define TILE_FURNITURE 5            // under a piece of furniture
#define TILE_TALL_FURNITURE 6       // under a tall one (Furniture_c::m_isTall)
#define TILE_DOORWAY 7              // in front of the door
#define TILE_DOOR 8                 // a door in a side wall (CInteriorAttr's door ranges)
#define TILE_WINDOW 9               // a window (CInteriorAttr's window ranges): furniture that fits may stand there
#define TILE_FURNITURE_ON_WINDOW 10 // furniture placed on a window tile
#define TILE_NOGO 11                // CInteriorAttr's no-go areas

typedef struct
{
    int8 tileX;
    int8 tileY;
    int8 link1;
    int8 link2;
    rw::V3d pos;
} GotoPt_t;

// local tile axes, from GetNumEmptyTiles
#define INTERIOR_DIR_NEG_Y 0
#define INTERIOR_DIR_POS_X 1
#define INTERIOR_DIR_POS_Y 2
#define INTERIOR_DIR_NEG_X 3

class Interior_c : public ListItem_c
{
    // the group reads the private tile helpers
    friend class InteriorGroup_c;

public:
    int32 m_id;
    InteriorGroup_c* m_pInteriorGroup;
    int32 m_areaCode;
    CInteriorAttr* m_box;
    rw::Matrix m_mat;
    float m_distSq;
    List_c m_furnitureEntityList;
    uint8 m_tiles[MAX_INTERIOR_TILES][MAX_INTERIOR_TILES];
    rw::V3d m_doorPos;
    int8 m_numGotoPts;
    GotoPt_t m_gotoPts[MAX_INTERIOR_GOTO_PTS];
    GotoPt_t m_exitPts[MAX_INTERIOR_EXIT_PTS];
    int8 m_shopSubType;
    int8 m_style;
    int8 m_style2;
    Interior_c();
    ~Interior_c();
    int32 Init(rw::V3d* pos);
    void Exit();
    FurnitureEntity_c* GetFurnitureEntity(CEntity* pEntity);
    bool GetBoundingBox(FurnitureEntity_c* pFurnitureEntity, CVector* pCorner);
    void FindBoundingBox(int32 x, int32 y, int32* minX, int32* maxX, int32* minY, int32* maxY, int32* tileInfo);
    bool IsPtInside(rw::V3d* pos, float widthBias, float depthBias, float heightBias);

private:
    void CalcMatrix(rw::V3d* pos);
    void CalcExitPts();
    bool IsVisible();
    void Furnish();
    void Unfurnish();
    CEntity* PlaceFurniture(Furniture_c* pFurn, int32 x, int32 y, float z, int32 heightInfo, int32 dir, int32* w, int32* d, bool force);
    CEntity* PlaceFurnitureOnWall(int32 interior, int32 subGroup, int32 type, float z, int32 heightInfo, int32 wallId, int32 pos, int32 offset, int32* retWallId, int32* retPos,
                                  int32* x, int32* y, int32* w, int32* d);
    CEntity* PlaceFurnitureInCorner(int32 interior, int32 subGroup, int32 type, float z, int32 heightInfo, int32 wallId, int32 offset, int32* retWallId, int32* x, int32* y,
                                    int32* w, int32* d);
    CEntity* PlaceObject(bool isStealable, Furniture_c* pFurn, float x, float y, float z, float rot);
    void ResetTiles();
    bool CheckTilesEmpty(int32 x, int32 y, int32 w, int32 d, bool canPlaceOnWindow);
    void SetTilesStatus(int32 x, int32 y, int32 w, int32 d, int32 status, bool force);
    void SetCornerTiles(int32 wallId, int32 size, int32 status, bool force);
    int32 GetTileStatus(int32 x, int32 y);
    int32 GetNumEmptyTiles(int32 x, int32 y, int32 dir, int32 size);
    void GetTileCentre(float x, float y, rw::V3d* centre);
    bool FindEmptyTiles(int32 w, int32 h, int32* x, int32* y);
    void AddGotoPt(int32 tileX, int32 tileY, float offsetX, float offsetY);
    void FurnishShop(int32 subType);
    int32 Shop_PlaceCounter(bool onLeft);
    void Shop_PlaceFixedUnits();
    void Shop_FurnishEdges();
    int32 Shop_GetRandomUnitType();
    int32 Shop_PlaceEdgeUnits(int32 type, int32 x, int32 y, int32 dir);
    bool Shop_Place3PieceUnit(int32 type, int32 x, int32 y, int32 dir, int32 len);
    void Shop_FurnishAisles();
    void FurnishOffice();
    void Office_FurnishEdges();
    void Office_FurnishCenter();
    int32 Office_PlaceEdgeDesks(int32 type, int32 x, int32 y, int32 dir, int32 wall);
    int32 Office_PlaceEdgeFillers(int32 type, int32 x, int32 y, int32 dir, int32 wall);
    int32 Office_PlaceDeskQuad(int32 formation, int32 tileX, int32 tileY, int32 type);
    int32 Office_PlaceDesk(int32 tileX, int32 tileY, int32 dir, int32 pedChance, bool lShape, int32 type);
    void FurnishLounge();
    void Lounge_AddTV(int32 wallId, int32 x, int32 y, int32 d);
    void Lounge_AddHifi(int32 wallId, int32 x, int32 y, int32 d);
    void FurnishKitchen();
    void Kitchen_FurnishEdges();
    void FurnishBedroom();
    void Bedroom_AddTableItem(int32 interior, int32 subGroup, int32 wallId, int32 x, int32 y, int32 d);
};
