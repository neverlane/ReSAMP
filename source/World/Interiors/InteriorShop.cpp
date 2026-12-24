#include "../../Core/General.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../Camera/Camera.h"
#include "FurnitureManager.h"
#include "Interior.h"

bool Interior_c::Shop_Place3PieceUnit(int32 type, int32 x, int32 y, int32 dir, int32 len)
{
    int32 w, d;
    Furniture_c* pFurnL;
    Furniture_c* pFurnM;
    Furniture_c* pFurnR;

    if (dir == INTERIOR_DIR_POS_Y || dir == INTERIOR_DIR_NEG_X)
    {
        pFurnL = g_furnitureMan.GetFurniture(m_shopSubType, type + 1, -1, m_box->m_status);
        pFurnR = g_furnitureMan.GetFurniture(m_shopSubType, type, pFurnL->m_refId, m_box->m_status);
    }
    else
    {
        pFurnL = g_furnitureMan.GetFurniture(m_shopSubType, type, -1, m_box->m_status);
        pFurnR = g_furnitureMan.GetFurniture(m_shopSubType, type + 1, pFurnL->m_refId, m_box->m_status);
    }

    pFurnM = g_furnitureMan.GetFurniture(m_shopSubType, type + 2, pFurnL->m_refId, m_box->m_status);

    if (dir == 2 || dir == 0)
    {
        PlaceFurniture(pFurnL, x, y, 0.0f, 1, dir, &w, &d, false);
        x += w;

        for (int32 i = 0; i < len - 2; i++)
        {
            PlaceFurniture(pFurnM, x, y, 0.0f, 1, dir, &w, &d, false);
            x += w;
        }

        PlaceFurniture(pFurnR, x, y, 0.0f, 1, dir, &w, &d, false);
    }
    else
    {
        PlaceFurniture(pFurnL, x, y, 0.0f, 1, dir, &w, &d, false);
        y += d;

        for (int32 i = 0; i < len - 2; i++)
        {
            PlaceFurniture(pFurnM, x, y, 0.0f, 1, dir, &w, &d, false);
            y += d;
        }

        PlaceFurniture(pFurnR, x, y, 0.0f, 1, dir, &w, &d, false);
    }

    return true;
}

int32 Interior_c::Shop_PlaceEdgeUnits(int32 type, int32 x, int32 y, int32 dir)
{
    int32 dir2;

    if (dir == 2 || dir == 0)
    {
        dir2 = 1;
    }
    else
    {
        dir2 = 2;
    }

    int32 space = GetNumEmptyTiles(x, y, dir2, 1);

    if (space <= 1)
        return 1;

    int32 len = 2 + CGeneral::GetRandomNumberInRange(0, 3);

    if (space == 3)
    {
        len = 3;
    }
    else if (space - len < 0)
    {
        len = space;
    }
    else if (space - len == 1)
    {
        len--;
    }

    if (type == -1)
    {
        // nothing writes this, so it's always 0 and the last arm is the one taken
        static int32 unitId;
        if (unitId > 50)
            Shop_Place3PieceUnit(SHOP_UNIT1_L, x, y, dir, len);
        else if (unitId > 25)
            Shop_Place3PieceUnit(SHOP_UNIT2_L, x, y, dir, len);
        else if (unitId > 10)
            Shop_Place3PieceUnit(SHOP_UNIT3_L, x, y, dir, len);
        else
            Shop_Place3PieceUnit(SHOP_UNIT4_L, x, y, dir, len);
    }
    else
    {
        Shop_Place3PieceUnit(type, x, y, dir, len);
    }

    return len;
}

int32 Interior_c::Shop_PlaceCounter(bool onLeft)
{
    int32 w, d;
    Furniture_c* pCheckout = g_furnitureMan.GetFurniture(IT_SHOP, SHOP_CHECKOUTS, -1, m_box->m_status);
    Furniture_c* pBasket = g_furnitureMan.GetFurniture(IT_SHOP, SHOP_BASKETS, -1, m_box->m_status);
    int32 dir = CGeneral::GetRandomNumberInRange(0, 4);

    if (onLeft)
    {
        int32 currX = m_box->m_door - 5;
        PlaceFurniture(pCheckout, currX, 1, 0.0f, 1, 0, &w, &d, false);
        SetTilesStatus(currX - 1, 0, w + 1, 1, TILE_RESERVED, false);
        PlaceFurniture(pBasket, m_box->m_door + 1, 0, 0.0f, 1, dir, &w, &d, true);
        return currX + 2;
    }
    else
    {
        int32 currX = m_box->m_door + 2;
        PlaceFurniture(pCheckout, currX, 1, 0.0f, 1, 0, &w, &d, false);
        SetTilesStatus(currX, 0, w + 1, 1, TILE_RESERVED, false);
        PlaceFurniture(pBasket, m_box->m_door - 2, 0, 0.0f, 1, dir, &w, &d, true);
        return currX + 2;
    }
}

void Interior_c::Shop_PlaceFixedUnits()
{
    if (m_box->m_door == -1)
        return;

    SetTilesStatus(m_box->m_door - 1, 0, 2, 1, TILE_DOORWAY, false);

    int32 shopKeeperX;
    int32 spaceL = m_box->m_door - 2;
    int32 spaceR = m_box->m_width - m_box->m_door - 2;

    if (spaceR >= 6 && spaceL >= 6)
    {
        shopKeeperX = Shop_PlaceCounter(CGeneral::GetRandomTrueFalse());
    }
    else if (spaceR >= 6)
    {
        shopKeeperX = Shop_PlaceCounter(false);
    }
    else if (spaceL >= 6)
    {
        shopKeeperX = Shop_PlaceCounter(true);
    }
}

int32 Interior_c::Shop_GetRandomUnitType()
{
    int32 unitId = CGeneral::GetRandomNumberInRange(0, 100);

    if (unitId > 50)
    {
        return SHOP_UNIT1_L;
    }
    else if (unitId > 25)
    {
        return SHOP_UNIT2_L;
    }
    else if (unitId > 10)
    {
        return SHOP_UNIT3_L;
    }
    else
    {
        return SHOP_UNIT4_L;
    }
}

void Interior_c::Shop_FurnishEdges()
{
    int32 left = 0;
    int32 right = m_box->m_width - 1;

    int32 top = m_box->m_depth - 1;

    int32 currX, currY, unitType;

    currX = 1;
    unitType = Shop_GetRandomUnitType();
    for (; currX < right;)
    {
        currX += Shop_PlaceEdgeUnits(unitType, currX, top, 0);
    }

    top--;
    currY = 1;
    unitType = Shop_GetRandomUnitType();
    for (; currY <= top;)
    {
        currY += Shop_PlaceEdgeUnits(unitType, left, currY, 1);
    }

    currY = 1;
    unitType = Shop_GetRandomUnitType();
    for (; currY <= top;)
    {
        currY += Shop_PlaceEdgeUnits(unitType, right, currY, 3);
    }

    right--;

    for (int32 j = 1; j <= right; j++)
    {
        if (GetTileStatus(j, 1) == TILE_EMPTY)
        {
            SetTilesStatus(j, 1, 1, 1, TILE_RESERVED, false);
        }
    }

    top--;

    right--;

    for (int32 j = 2; j <= right; j++)
    {
        if (GetTileStatus(j, 2) == TILE_EMPTY)
        {
            SetTilesStatus(j, 2, 1, 1, TILE_RESERVED, false);
        }

        SetTilesStatus(j, top, 1, 1, TILE_ROUTE, false);
    }

    top--;

    for (int32 j = 3; j <= top; j++)
    {
        SetTilesStatus(2, j, 1, 1, TILE_ROUTE, false);
        SetTilesStatus(right, j, 1, 1, TILE_ROUTE, false);
    }

    SetTilesStatus(3, 3, right - 3, 1, TILE_ROUTE, false);
}

void Interior_c::Shop_FurnishAisles()
{
    int32 left = 3;
    int32 right = m_box->m_width - 4;

    int32 bottom = 4;
    int32 top = m_box->m_depth - 4;

    int32 width = right - left + 1;
    int32 height = top - bottom + 1;

    if (width <= 0 || height <= 0)
    {
        return;
    }

    int32 aisleSize = 4;

    AddGotoPt(left - 1, bottom - 1, -0.5f, -0.5f);
    AddGotoPt(left - 1, top + 1, -0.5f, 0.5f);

    int32 i;
    for (i = 0; i < width; i++)
    {
        int32 currY = bottom;

        int32 unitType = Shop_GetRandomUnitType();

        if (i % aisleSize == 0)
        {
            if (i != width - 1)
            {
                for (int32 j = 0; j < height; j++)
                {
                    currY += Shop_PlaceEdgeUnits(unitType, left + i, currY, 3);
                }
            }
        }
        else if (i % aisleSize == 1)
        {
            for (int32 j = 0; j < height; j++)
            {
                currY += Shop_PlaceEdgeUnits(unitType, left + i, currY, 1);
            }
        }
        else if (i % aisleSize == 3)
        {
            SetTilesStatus(left + i, bottom, 1, height, TILE_ROUTE, false);
            AddGotoPt(left + i, bottom - 1, -0.5f, -0.5f);
            AddGotoPt(left + i, top + 1, -0.5f, 0.5f);
        }
    }

    AddGotoPt(left + i, bottom - 1, 0.5f, -0.5f);
    AddGotoPt(left + i, top + 1, 0.5f, 0.5f);
}

void Interior_c::FurnishShop(int32 subType)
{
    m_shopSubType = subType;

    int32 wallSize1 = m_box->m_door - 1;
    int32 wallSize2 = m_box->m_width - m_box->m_door;

    if (wallSize1 < 6 && wallSize2 < 6)
    {
        return;
    }

    SetTilesStatus(0, 0, 1, 1, TILE_RESERVED, false);
    SetTilesStatus(0, m_box->m_depth - 1, 1, 1, TILE_RESERVED, false);
    SetTilesStatus(m_box->m_width - 1, 0, 1, 1, TILE_RESERVED, false);
    SetTilesStatus(m_box->m_width - 1, m_box->m_depth - 1, 1, 1, TILE_RESERVED, false);

    Shop_PlaceFixedUnits();
    Shop_FurnishEdges();
    Shop_FurnishAisles();
}
