#pragma once

#include "../../Core/Templates/ItemList.h"
#include "../../Core/_types.h"
#include "../2dEffect.h"

class CEntity;
class Furniture_c;

// the furniture subgroups of each furniture group (an eInteriorType: IT_SHOP's, IT_OFFICE's...), as
// FurnitureManager_c::GetSubGroupId reads them from furnitur.dat; _L, _R, _M: left, right,
// middle
#define SHOP_UNIT1_L 0
#define SHOP_UNIT1_R 1
#define SHOP_UNIT1_M 2
#define SHOP_UNIT2_L 3
#define SHOP_UNIT2_R 4
#define SHOP_UNIT2_M 5
#define SHOP_UNIT3_L 6
#define SHOP_UNIT3_R 7
#define SHOP_UNIT3_M 8
#define SHOP_UNIT4_L 9
#define SHOP_UNIT4_R 10
#define SHOP_UNIT4_M 11
#define SHOP_CHECKOUTS 12
#define SHOP_BASKETS 13
#define SHOP_LIGHTS 14

#define OFFICE_DESKS 0
#define OFFICE_CHAIRS 1
#define OFFICE_WATERCOOLERS 2
#define OFFICE_FILINGCABS 3

#define LOUNGE_SOFAS 0
#define LOUNGE_CHAIRS 1
#define LOUNGE_TVSTANDS 2
#define LOUNGE_TVS 3
#define LOUNGE_TABLES 4
#define LOUNGE_LAMPS 5
#define LOUNGE_HIFI_TABLES 6
#define LOUNGE_VIDEOS 7
#define LOUNGE_HIFIS 8
#define LOUNGE_CONSOLES 9

#define BEDROOM_BEDS 0
#define BEDROOM_TABLES 1
#define BEDROOM_DRAWERS 2
#define BEDROOM_WARDROBES 3

#define KITCHEN_UNIT_L 0
#define KITCHEN_UNIT_M 1
#define KITCHEN_UNIT_R 2
#define KITCHEN_UNIT_SINKS 3
#define KITCHEN_UNIT_FRIDGES 4
#define KITCHEN_UNIT_OVENS 5
#define KITCHEN_UNIT_WASHERS 6
#define KITCHEN_UNIT_CORNERS 7
#define KITCHEN_MICROWAVES 8
#define KITCHEN_TOASTERS 9
#define KITCHEN_TVS 10

#define MISC_PLANTS 0
#define MISC_LIGHTS 1
#define MISC_RUGS 2
#define MISC_PLATES 3
#define MISC_FOOD 4
#define MISC_MAGAZINES 5
#define MISC_CLOTHES 6

// the furniture entities FurnitureManager_c has room for, and the subgroup and furniture stores furnitur.dat fills
#define MAX_FURNITURE_ENTITIES 512
#define MAX_FURNITURE_SUBGROUPS 128
#define MAX_FURNITURE 256

class FurnitureEntity_c : public ListItem_c
{
public:
    CEntity* m_pData;
    uint16 m_tileX;
    uint16 m_tileY;
};

class Furniture_c : public ListItem_c
{
public:
    uint16 m_modelIndex;
    int16 m_refId;
    uint8 m_width;
    uint8 m_depth;
    uint8 m_ratingMin;
    uint8 m_ratingMax;
    bool m_onWindowTile;
    bool m_isTall;
    bool m_isStealable;
    uint8 m_maxAngle;
};

class FurnitureSubGroup_c : public ListItem_c
{
public:
    int32 m_id;
    List_c m_furnitureList;
    bool m_onWindowTile;
    bool m_isTall;
    bool m_isStealable;
    bool AddFurniture(uint16 modelIndex, int16 refId, uint8 minRating, uint8 maxRating, uint8 maxAngle);
    Furniture_c* GetFurniture(int16 refId, uint8 rating);
    int32 GetRandomId(uint8 rating);
};

class FurnitureGroup_c
{
public:
    List_c m_subGroupList;
    int32 Init();
    void Exit();
    bool AddSubGroup(int32 subGroupId, int32 minW, int32 minD, int32 maxW, int32 maxD, bool onWindow, bool isTall, bool isStealable);
    bool AddFurniture(int32 subGroupId, uint16 modelIndex, int16 refId, uint8 minRating, uint8 maxRating, uint8 maxAngle);
    Furniture_c* GetFurniture(int32 subGroupId, int16 refId, uint8 rating);
    int32 GetRandomId(int32 subGroupId, uint8 rating);
};

class FurnitureManager_c
{
public:
    FurnitureGroup_c m_groups[MAX_NUM_INTERIOR_TYPES];
    FurnitureEntity_c m_furnitureEntities[MAX_FURNITURE_ENTITIES];
    List_c m_furnitureEntityPool;
    int32 Init();
    void Exit();
    Furniture_c* GetFurniture(int32 groupId, int32 subGroupId, int16 refId, uint8 rating);
    int32 GetRandomId(int32 groupId, int32 subGroupId, uint8 rating);
    void LoadFurniture();
    int32 GetGroupId(char* groupString);
    int32 GetSubGroupId(char* subGroupString);
};

// defined in FurnitureManager.cpp
extern FurnitureManager_c g_furnitureMan;
extern uint16 g_currSubGroupId;
extern FurnitureSubGroup_c g_subGroupStore[MAX_FURNITURE_SUBGROUPS];
extern uint16 g_currFurnitureId;
extern Furniture_c g_furnitureStore[MAX_FURNITURE];
