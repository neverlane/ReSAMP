#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../Camera/Camera.h"
#include "FurnitureManager.h"
#include "Interior.h"

void Interior_c::FurnishKitchen()
{
    SetTilesStatus(m_box->m_door - 1, 0, 2, 1, TILE_DOORWAY, false);

    int32 bottom = 0;
    int32 top = m_box->m_depth - 2;

    int32 left = 1;
    int32 right = m_box->m_width - 2;

    for (int32 j = left; j <= right; j++)
    {
        SetTilesStatus(j, top, 1, 1, TILE_ROUTE, false);
        SetTilesStatus(j, bottom, 1, 1, TILE_ROUTE, false);
    }

    for (int32 j = bottom; j <= top; j++)
    {
        SetTilesStatus(left, j, 1, 1, TILE_ROUTE, false);
        SetTilesStatus(right, j, 1, 1, TILE_ROUTE, false);
    }

    AddGotoPt(left, bottom + 1, 0.0f, 0.0f);
    AddGotoPt(left, top, 0.0f, 0.0f);
    AddGotoPt(right, bottom + 1, 0.0f, 0.0f);
    AddGotoPt(right, top, 0.0f, 0.0f);

    m_style = g_furnitureMan.GetRandomId(IT_KITCHEN, KITCHEN_UNIT_L, m_box->m_status);

    Kitchen_FurnishEdges();

    int32 w, d;
    Furniture_c* pFurn = g_furnitureMan.GetFurniture(IT_MISC, MISC_LIGHTS, -1, m_box->m_status);
    float lightX = m_box->m_width * 0.5f - pFurn->m_width * 0.5f;
    float lightY = m_box->m_depth * 0.5f - pFurn->m_depth * 0.5f;

    PlaceFurniture(pFurn, (int32)lightX, (int32)lightY, 0.0f, 0, 0, &w, &d, false);
}

void Interior_c::Kitchen_FurnishEdges()
{
    int32 left = 0;
    int32 right = m_box->m_width - 1;

    int32 bottom = 0;
    int32 top = m_box->m_depth - 1;

    int32 w, d;
    bool topLeftCornerUnitValid = false;
    bool topRightCornerUnitValid = false;
    Furniture_c* pFurn = g_furnitureMan.GetFurniture(IT_KITCHEN, KITCHEN_UNIT_CORNERS, m_style, m_box->m_status);
    if (PlaceFurniture(pFurn, left, top, 0.0f, 1, 1, &w, &d, false))
    {
        topLeftCornerUnitValid = true;
    }
    if (PlaceFurniture(pFurn, right, top, 0.0f, 1, 0, &w, &d, false))
    {
        topRightCornerUnitValid = true;
    }

    int32 leftTile;
    leftTile = MAX(m_box->m_lDoorEnd, m_box->m_lWindowEnd);
    leftTile = MAX(leftTile, 0);

    int32 rightTile;
    rightTile = MAX(m_box->m_rDoorEnd, m_box->m_rWindowEnd);
    rightTile = MAX(rightTile, 0);

    int32 leftMin, rightMin;
    if (rightTile > 0 && leftTile > 0)
    {
        leftMin = leftTile;
        rightMin = rightTile;
    }
    else if (rightTile > 0)
    {
        leftMin = 0;
        rightMin = rightTile;
    }
    else if (leftTile > 0)
    {
        leftMin = leftTile;
        rightMin = 0;
    }
    else
    {
        leftMin = CGeneral::GetRandomNumberInRange(0, top);
        rightMin = CGeneral::GetRandomNumberInRange(0, top);
    }

    if (leftMin > 0)
        SetTilesStatus(left, bottom, 1, leftMin, TILE_RESERVED, false);

    if (rightMin > 0)
        SetTilesStatus(right, bottom, 1, rightMin, TILE_RESERVED, false);

    pFurn = g_furnitureMan.GetFurniture(IT_KITCHEN, KITCHEN_UNIT_L, m_style, m_box->m_status);
    PlaceFurniture(pFurn, left, leftMin, 0.0f, 1, 1, &w, &d, false);

    pFurn = g_furnitureMan.GetFurniture(IT_KITCHEN, KITCHEN_UNIT_R, m_style, m_box->m_status);
    PlaceFurniture(pFurn, right, rightMin, 0.0f, 1, 3, &w, &d, false);

    int32 sinkPos = -1;
    if (m_box->m_tWindowStart != -1)
        sinkPos = m_box->m_tWindowStart;

    int32 wallId, startPos;
    PlaceFurnitureOnWall(IT_KITCHEN, KITCHEN_UNIT_SINKS, m_style, 0.0f, 1, 0, sinkPos, 0, &wallId, &startPos, NULL, NULL, NULL, NULL);

    PlaceFurnitureOnWall(IT_KITCHEN, KITCHEN_UNIT_OVENS, m_style, 0.0f, 1, -1, -1, 0, &wallId, &startPos, NULL, NULL, NULL, NULL);
    PlaceFurnitureOnWall(IT_KITCHEN, KITCHEN_UNIT_FRIDGES, m_style, 0.0f, 1, -1, -1, 0, &wallId, &startPos, NULL, NULL, NULL, NULL);
    PlaceFurnitureOnWall(IT_KITCHEN, KITCHEN_UNIT_WASHERS, m_style, 0.0f, 1, -1, -1, 0, &wallId, &startPos, NULL, NULL, NULL, NULL);

    int32 currX, currY;
    pFurn = g_furnitureMan.GetFurniture(IT_KITCHEN, KITCHEN_UNIT_M, m_style, m_box->m_status);

    int32 numUnitInfos;
    float unitInfoX[32];
    float unitInfoY[32];
    float unitInfoR[32];
    float unitInfoUsed[32];

    numUnitInfos = 0;

    for (int32 i = 0; i < 32; i++)
        unitInfoUsed[i] = 0.0f;

    for (currY = leftMin + 1; currY < top; currY++)
    {
        if (PlaceFurniture(pFurn, left, currY, 0.0f, 1, 1, &w, &d, false))
        {
            unitInfoX[numUnitInfos] = left + 0.5f;
            unitInfoY[numUnitInfos] = currY + 0.5f;
            unitInfoR[numUnitInfos] = 90.0f;
            numUnitInfos++;
        }
    }

    for (currX = left + 1; currX < right; currX++)
    {
        if (PlaceFurniture(pFurn, currX, top, 0.0f, 1, 0, &w, &d, false))
        {
            unitInfoX[numUnitInfos] = currX + 0.5f;
            unitInfoY[numUnitInfos] = top + 0.5f;
            unitInfoR[numUnitInfos] = 0.0f;
            numUnitInfos++;
        }
    }

    top--;

    for (currY = rightMin + 1; currY <= top; currY++)
    {
        if (PlaceFurniture(pFurn, right, currY, 0.0f, 1, 3, &w, &d, false))
        {
            unitInfoX[numUnitInfos] = right + 0.5f;
            unitInfoY[numUnitInfos] = currY + 0.5f;
            unitInfoR[numUnitInfos] = 270.0f;
            numUnitInfos++;
        }
    }

    Furniture_c* pFurnTv = g_furnitureMan.GetFurniture(IT_KITCHEN, KITCHEN_TVS, -1, m_box->m_status);
    if (CGeneral::GetRandomTrueFalse() && topLeftCornerUnitValid)
        PlaceObject(true, pFurnTv, 0.5f, m_box->m_depth - 0.5f, 1.05f, 45.0f);
    else if (topRightCornerUnitValid)
        PlaceObject(true, pFurnTv, m_box->m_width - 0.5f, m_box->m_depth - 0.5f, 1.05f, 315.0f);

    int32 microwaveId = -1;
    int32 toasterId = -1;

    if (numUnitInfos > 0)
    {
        microwaveId = CGeneral::GetRandomNumberInRange(0, numUnitInfos);
        unitInfoUsed[microwaveId] = 1.0f;

        toasterId = CGeneral::GetRandomNumberInRange(0, numUnitInfos);
        int32 tries = 0;
        while (unitInfoUsed[toasterId] == 1.0f && tries < 30)
        {
            toasterId = CGeneral::GetRandomNumberInRange(0, numUnitInfos);
            tries++;
        }

        if (tries == 30)
            toasterId = -1;

        int32 randChance;
        if (m_box->m_status >= 75)
            randChance = CGeneral::GetRandomNumberInRange(0, 20);
        else if (m_box->m_status >= 50)
            randChance = CGeneral::GetRandomNumberInRange(20, 50);
        else
            randChance = CGeneral::GetRandomNumberInRange(50, 100);

        for (int32 i = 0; i < numUnitInfos; i++)
        {
            if (unitInfoUsed[i] == 0.0f)
            {
                if (CGeneral::GetRandomNumberInRange(0, 100) < randChance)
                {
                    Furniture_c* pFurn;
                    if (CGeneral::GetRandomTrueFalse())
                        pFurn = g_furnitureMan.GetFurniture(IT_MISC, MISC_PLATES, -1, m_box->m_status);
                    else
                        pFurn = g_furnitureMan.GetFurniture(IT_MISC, MISC_FOOD, -1, m_box->m_status);

                    if (pFurn)
                        PlaceObject(false, pFurn, unitInfoX[i], unitInfoY[i], 1.05f, unitInfoR[i]);
                }
            }
        }

        if (microwaveId != -1)
        {
            Furniture_c* pFurn = g_furnitureMan.GetFurniture(IT_KITCHEN, KITCHEN_MICROWAVES, -1, m_box->m_status);
            PlaceObject(true, pFurn, unitInfoX[microwaveId], unitInfoY[microwaveId], 1.05f, unitInfoR[microwaveId]);
        }

        if (toasterId != -1)
        {
            Furniture_c* pFurn = g_furnitureMan.GetFurniture(IT_KITCHEN, KITCHEN_TOASTERS, -1, m_box->m_status);
            PlaceObject(true, pFurn, unitInfoX[toasterId], unitInfoY[toasterId], 1.05f, unitInfoR[toasterId]);
        }
    }
}
