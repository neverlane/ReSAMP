#include "FurnitureManager.h"

#include "../../Collision/ColModel.h"
#include "../../Core/FileMgr.h"
#include "../../Core/General.h"
#include "../../ModLoader/DataMerge.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../2dEffect.h"
#include "InteriorManager.h"

#include <stdio.h>
#include <string.h>

FurnitureManager_c g_furnitureMan;

uint16 g_currSubGroupId;
FurnitureSubGroup_c g_subGroupStore[MAX_FURNITURE_SUBGROUPS];

uint16 g_currFurnitureId;
Furniture_c g_furnitureStore[MAX_FURNITURE];

Furniture_c* FurnitureSubGroup_c::GetFurniture(int16 refId, uint8 rating)
{
    if (refId > -1)
    {
        Furniture_c* pFurn = (Furniture_c*)m_furnitureList.GetHead();
        while (pFurn)
        {
            if (pFurn->m_refId == refId)
                return pFurn;
            pFurn = (Furniture_c*)m_furnitureList.GetNext(pFurn);
        }
    }
    else
    {
        int32 itemReqd;

        if (rating == -1)
        {
            int32 numItems = m_furnitureList.GetNumItems();
            return (Furniture_c*)m_furnitureList.GetItemOffset(true, CGeneral::GetRandomNumberInRange(0, numItems));
        }
        else
        {
            Furniture_c* pFurn = (Furniture_c*)m_furnitureList.GetHead();
            int32 numItems = 0;
            while (pFurn)
            {
                if (rating >= pFurn->m_ratingMin && rating <= pFurn->m_ratingMax)
                    numItems++;
                pFurn = (Furniture_c*)m_furnitureList.GetNext(pFurn);
            }

            itemReqd = CGeneral::GetRandomNumberInRange(0, numItems);

            pFurn = (Furniture_c*)m_furnitureList.GetHead();
            int32 currItem = 0;
            while (pFurn)
            {
                if (rating >= pFurn->m_ratingMin && rating <= pFurn->m_ratingMax)
                {
                    if (currItem == itemReqd)
                        return pFurn;
                    currItem++;
                }
                pFurn = (Furniture_c*)m_furnitureList.GetNext(pFurn);
            }
        }
    }

    return NULL;
}

int32 FurnitureSubGroup_c::GetRandomId(uint8 rating)
{
    if (rating == -1)
    {
        int32 numItems = m_furnitureList.GetNumItems();
        int32 itemReqd = CGeneral::GetRandomNumberInRange(0, numItems);
        return ((Furniture_c*)m_furnitureList.GetItemOffset(true, itemReqd))->m_refId;
    }
    else
    {
        Furniture_c* pFurn = (Furniture_c*)m_furnitureList.GetHead();
        int32 numItems = 0;
        while (pFurn)
        {
            if (rating >= pFurn->m_ratingMin && rating <= pFurn->m_ratingMax)
                numItems++;
            pFurn = (Furniture_c*)m_furnitureList.GetNext(pFurn);
        }

        int32 itemReqd = CGeneral::GetRandomNumberInRange(0, numItems);

        pFurn = (Furniture_c*)m_furnitureList.GetHead();
        int32 currItem = 0;
        while (pFurn)
        {
            if (rating >= pFurn->m_ratingMin && rating <= pFurn->m_ratingMax)
            {
                if (currItem == itemReqd)
                    return pFurn->m_refId;
                currItem++;
            }
            pFurn = (Furniture_c*)m_furnitureList.GetNext(pFurn);
        }

        return -1;
    }
}

int32 FurnitureGroup_c::Init()
{
    return true;
}

void FurnitureGroup_c::Exit()
{
    FurnitureSubGroup_c* pSubGroup = (FurnitureSubGroup_c*)m_subGroupList.GetHead();
    while (pSubGroup)
    {
        pSubGroup->m_furnitureList.RemoveAll();
        pSubGroup = (FurnitureSubGroup_c*)m_subGroupList.GetNext(pSubGroup);
    }

    m_subGroupList.RemoveAll();
}

bool FurnitureGroup_c::AddSubGroup(int32 subGroupId, int32 minW, int32 minD, int32 maxW, int32 maxD, bool onWindow, bool isTall, bool isStealable)
{
    if (g_currSubGroupId < MAX_FURNITURE_SUBGROUPS)
    {
        FurnitureSubGroup_c* pSubGroup = &g_subGroupStore[g_currSubGroupId++];

        pSubGroup->m_id = subGroupId;
        pSubGroup->m_onWindowTile = onWindow;
        pSubGroup->m_isTall = isTall;
        pSubGroup->m_isStealable = isStealable;

        m_subGroupList.AddItem(pSubGroup);

        return true;
    }

    return false;
}

Furniture_c* FurnitureGroup_c::GetFurniture(int32 subGroupId, int16 refId, uint8 rating)
{
    FurnitureSubGroup_c* pSubGroup = (FurnitureSubGroup_c*)m_subGroupList.GetHead();
    while (pSubGroup)
    {
        if (pSubGroup->m_id == subGroupId)
            return pSubGroup->GetFurniture(refId, rating);
        pSubGroup = (FurnitureSubGroup_c*)m_subGroupList.GetNext(pSubGroup);
    }

    return NULL;
}

int32 FurnitureGroup_c::GetRandomId(int32 subGroupId, uint8 rating)
{
    FurnitureSubGroup_c* pSubGroup = (FurnitureSubGroup_c*)m_subGroupList.GetHead();
    while (pSubGroup)
    {
        if (pSubGroup->m_id == subGroupId)
            return pSubGroup->GetRandomId(rating);
        pSubGroup = (FurnitureSubGroup_c*)m_subGroupList.GetNext(pSubGroup);
    }

    return -1;
}

void FurnitureManager_c::Exit()
{
    m_furnitureEntityPool.RemoveAll();

    for (int32 i = 0; i < MAX_NUM_INTERIOR_TYPES; i++)
        m_groups[i].Exit();
}

Furniture_c* FurnitureManager_c::GetFurniture(int32 groupId, int32 subGroupId, int16 refId, uint8 rating)
{
    return m_groups[groupId].GetFurniture(subGroupId, refId, rating);
}

int32 FurnitureManager_c::GetRandomId(int32 groupId, int32 subGroupId, uint8 rating)
{
    return m_groups[groupId].GetRandomId(subGroupId, rating);
}

int32 FurnitureManager_c::Init()
{
    g_currSubGroupId = 0;
    g_currFurnitureId = 0;

    for (int32 i = 0; i < MAX_FURNITURE_ENTITIES; i++)
    {
        m_furnitureEntityPool.AddItem(&m_furnitureEntities[i]);
    }

    for (int32 i = 0; i < MAX_NUM_INTERIOR_TYPES; i++)
    {
        m_groups[i].Init();
    }

    LoadFurniture();

    return true;
}

void FurnitureManager_c::LoadFurniture()
{
    FILE* fileId = CFileMgr::OpenFile(CModData::GetPath("data\\furnitur.dat"), "rb");

    char* pLine;
    int32 groupId = -1;
    int32 subGroupId = -1;

    while ((pLine = CFileMgr::LoadLine(fileId)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        char tag[32];
        sscanf(pLine, "%31s", tag);

        if (strcmp(tag, "GROUP:") == 0)
        {
            char groupString[64];
            sscanf(pLine, "%31s %63s", tag, groupString);
            groupId = GetGroupId(groupString);
        }
        else if (strcmp(tag, "SUBGROUP:") == 0)
        {
            char subGroupString[64];
            int32 minW, maxW, minD, maxD, onWindow, isTall, isStealable;
            sscanf(pLine, "%31s %63s %d %d %d %d %d %d %d", tag, subGroupString, &minW, &minD, &maxW, &maxD, &onWindow, &isTall, &isStealable);
            subGroupId = GetSubGroupId(subGroupString);
            m_groups[groupId].AddSubGroup(subGroupId, minW, minD, maxW, maxD, onWindow, isTall, isStealable);
        }
        else if (strcmp(tag, "ITEM:") == 0)
        {
            char filename[64];
            int32 id;
            int32 statusMin, statusMax, maxAngle;
            sscanf(pLine, "%31s %63s %d %d %d %d", tag, filename, &id, &statusMin, &statusMax, &maxAngle);

            int32 modelIndex;
            if (CModelInfo::GetModelInfo(filename, &modelIndex))
            {
                m_groups[groupId].AddFurniture(subGroupId, modelIndex, id, statusMin, statusMax, maxAngle);
            }
            else
            {
                char txt[128];
                StrPrintf(txt, "Cannot find model %s", filename);
            }
        }
    }

    CFileMgr::CloseFile(fileId);
}

int32 FurnitureManager_c::GetGroupId(char* groupString)
{
    if (strcmp(groupString, "IT_SHOP") == 0)
    {
        return IT_SHOP;
    }

    if (strcmp(groupString, "IT_OFFICE") == 0)
    {
        return IT_OFFICE;
    }

    if (strcmp(groupString, "IT_LOUNGE") == 0)
    {
        return IT_LOUNGE;
    }

    if (strcmp(groupString, "IT_BEDROOM") == 0)
    {
        return IT_BEDROOM;
    }

    if (strcmp(groupString, "IT_KITCHEN") == 0)
    {
        return IT_KITCHEN;
    }

    if (strcmp(groupString, "IT_MISC") == 0)
    {
        return IT_MISC;
    }

    return -1;
}

int32 FurnitureManager_c::GetSubGroupId(char* subGroupString)
{
    if (strcmp(subGroupString, "SHOP_UNIT1_L") == 0)
    {
        return SHOP_UNIT1_L;
    }
    else if (strcmp(subGroupString, "SHOP_UNIT1_R") == 0)
    {
        return SHOP_UNIT1_R;
    }
    else if (strcmp(subGroupString, "SHOP_UNIT1_M") == 0)
    {
        return SHOP_UNIT1_M;
    }
    else if (strcmp(subGroupString, "SHOP_UNIT2_L") == 0)
    {
        return SHOP_UNIT2_L;
    }
    else if (strcmp(subGroupString, "SHOP_UNIT2_R") == 0)
    {
        return SHOP_UNIT2_R;
    }
    else if (strcmp(subGroupString, "SHOP_UNIT2_M") == 0)
    {
        return SHOP_UNIT2_M;
    }
    else if (strcmp(subGroupString, "SHOP_UNIT3_L") == 0)
    {
        return SHOP_UNIT3_L;
    }
    else if (strcmp(subGroupString, "SHOP_UNIT3_R") == 0)
    {
        return SHOP_UNIT3_R;
    }
    else if (strcmp(subGroupString, "SHOP_UNIT3_M") == 0)
    {
        return SHOP_UNIT3_M;
    }
    else if (strcmp(subGroupString, "SHOP_UNIT4_L") == 0)
    {
        return SHOP_UNIT4_L;
    }
    else if (strcmp(subGroupString, "SHOP_UNIT4_R") == 0)
    {
        return SHOP_UNIT4_R;
    }
    else if (strcmp(subGroupString, "SHOP_UNIT4_M") == 0)
    {
        return SHOP_UNIT4_M;
    }
    else if (strcmp(subGroupString, "SHOP_CHECKOUTS") == 0)
    {
        return SHOP_CHECKOUTS;
    }
    else if (strcmp(subGroupString, "SHOP_BASKETS") == 0)
    {
        return SHOP_BASKETS;
    }
    else if (strcmp(subGroupString, "SHOP_LIGHTS") == 0)
    {
        return SHOP_LIGHTS;
    }
    else if (strcmp(subGroupString, "OFFICE_DESKS") == 0)
    {
        return OFFICE_DESKS;
    }
    else if (strcmp(subGroupString, "OFFICE_CHAIRS") == 0)
    {
        return OFFICE_CHAIRS;
    }
    else if (strcmp(subGroupString, "OFFICE_WATERCOOLERS") == 0)
    {
        return OFFICE_WATERCOOLERS;
    }
    else if (strcmp(subGroupString, "OFFICE_FILINGCABS") == 0)
    {
        return OFFICE_FILINGCABS;
    }
    else if (strcmp(subGroupString, "LOUNGE_SOFAS") == 0)
    {
        return LOUNGE_SOFAS;
    }
    else if (strcmp(subGroupString, "LOUNGE_CHAIRS") == 0)
    {
        return LOUNGE_CHAIRS;
    }
    else if (strcmp(subGroupString, "LOUNGE_TVSTANDS") == 0)
    {
        return LOUNGE_TVSTANDS;
    }
    else if (strcmp(subGroupString, "LOUNGE_TVS") == 0)
    {
        return LOUNGE_TVS;
    }
    else if (strcmp(subGroupString, "LOUNGE_TABLES") == 0)
    {
        return LOUNGE_TABLES;
    }
    else if (strcmp(subGroupString, "LOUNGE_LAMPS") == 0)
    {
        return LOUNGE_LAMPS;
    }
    else if (strcmp(subGroupString, "LOUNGE_HIFI_TABLES") == 0)
    {
        return LOUNGE_HIFI_TABLES;
    }
    else if (strcmp(subGroupString, "LOUNGE_VIDEOS") == 0)
    {
        return LOUNGE_VIDEOS;
    }
    else if (strcmp(subGroupString, "LOUNGE_HIFIS") == 0)
    {
        return LOUNGE_HIFIS;
    }
    else if (strcmp(subGroupString, "LOUNGE_CONSOLES") == 0)
    {
        return LOUNGE_CONSOLES;
    }
    else if (strcmp(subGroupString, "BEDROOM_BEDS") == 0)
    {
        return BEDROOM_BEDS;
    }
    else if (strcmp(subGroupString, "BEDROOM_TABLES") == 0)
    {
        return BEDROOM_TABLES;
    }
    else if (strcmp(subGroupString, "BEDROOM_DRAWERS") == 0)
    {
        return BEDROOM_DRAWERS;
    }
    else if (strcmp(subGroupString, "BEDROOM_WARDROBES") == 0)
    {
        return BEDROOM_WARDROBES;
    }
    else if (strcmp(subGroupString, "KITCHEN_UNIT_L") == 0)
    {
        return KITCHEN_UNIT_L;
    }
    else if (strcmp(subGroupString, "KITCHEN_UNIT_M") == 0)
    {
        return KITCHEN_UNIT_M;
    }
    else if (strcmp(subGroupString, "KITCHEN_UNIT_R") == 0)
    {
        return KITCHEN_UNIT_R;
    }
    else if (strcmp(subGroupString, "KITCHEN_UNIT_SINKS") == 0)
    {
        return KITCHEN_UNIT_SINKS;
    }
    else if (strcmp(subGroupString, "KITCHEN_UNIT_FRIDGES") == 0)
    {
        return KITCHEN_UNIT_FRIDGES;
    }
    else if (strcmp(subGroupString, "KITCHEN_UNIT_OVENS") == 0)
    {
        return KITCHEN_UNIT_OVENS;
    }
    else if (strcmp(subGroupString, "KITCHEN_UNIT_WASHERS") == 0)
    {
        return KITCHEN_UNIT_WASHERS;
    }
    else if (strcmp(subGroupString, "KITCHEN_UNIT_CORNERS") == 0)
    {
        return KITCHEN_UNIT_CORNERS;
    }
    else if (strcmp(subGroupString, "KITCHEN_MICROWAVES") == 0)
    {
        return KITCHEN_MICROWAVES;
    }
    else if (strcmp(subGroupString, "KITCHEN_TOASTERS") == 0)
    {
        return KITCHEN_TOASTERS;
    }
    else if (strcmp(subGroupString, "KITCHEN_TVS") == 0)
    {
        return KITCHEN_TVS;
    }
    else if (strcmp(subGroupString, "MISC_PLANTS") == 0)
    {
        return MISC_PLANTS;
    }
    else if (strcmp(subGroupString, "MISC_LIGHTS") == 0)
    {
        return MISC_LIGHTS;
    }
    else if (strcmp(subGroupString, "MISC_RUGS") == 0)
    {
        return MISC_RUGS;
    }
    else if (strcmp(subGroupString, "MISC_PLATES") == 0)
    {
        return MISC_PLATES;
    }
    else if (strcmp(subGroupString, "MISC_FOOD") == 0)
    {
        return MISC_FOOD;
    }
    else if (strcmp(subGroupString, "MISC_MAGAZINES") == 0)
    {
        return MISC_MAGAZINES;
    }
    else if (strcmp(subGroupString, "MISC_CLOTHES") == 0)
    {
        return MISC_CLOTHES;
    }
    else
    {
        return -1;
    }
}

bool FurnitureGroup_c::AddFurniture(int32 subGroupId, uint16 modelIndex, int16 refId, uint8 minRating, uint8 maxRating, uint8 maxAngle)
{
    FurnitureSubGroup_c* pSubGroup = (FurnitureSubGroup_c*)m_subGroupList.GetHead();

    while (pSubGroup)
    {
        if (pSubGroup->m_id == subGroupId)
        {
            pSubGroup->AddFurniture(modelIndex, refId, minRating, maxRating, maxAngle);
        }

        pSubGroup = (FurnitureSubGroup_c*)m_subGroupList.GetNext(pSubGroup);
    }

    return true;
}

bool FurnitureSubGroup_c::AddFurniture(uint16 modelIndex, int16 refId, uint8 minRating, uint8 maxRating, uint8 maxAngle)
{
    if (g_currFurnitureId < MAX_FURNITURE)
    {
        Furniture_c* pFurn = &g_furnitureStore[g_currFurnitureId++];

        pFurn->m_modelIndex = modelIndex;
        pFurn->m_refId = refId;

        if (m_isStealable)
        {
            CColModel& colModel = CModelInfo::GetColModel(modelIndex);
            CVector bbMin = colModel.GetBoundBoxMin();
            CVector bbMax = colModel.GetBoundBoxMax();

            float objWidthF = bbMax.x - bbMin.x;
            float objDepthF = bbMax.y - bbMin.y;

            int32 castWidthF = (int32)objWidthF;
            if (objWidthF - castWidthF < 0.02f)
                pFurn->m_width = castWidthF;
            else
                pFurn->m_width = castWidthF + 1;

            int32 castDepthF = (int32)objDepthF;
            if (objDepthF - castDepthF < 0.02f)
                pFurn->m_depth = castDepthF;
            else
                pFurn->m_depth = castDepthF + 1;
        }
        else
        {
            CColModel& colModel = CModelInfo::GetColModel(modelIndex);
            CVector bbMin = colModel.GetBoundBoxMin();
            CVector bbMax = colModel.GetBoundBoxMax();

            float objWidthF = bbMax.x + 0.5f;
            float objDepthF = bbMax.y + 0.5f;

            int32 castWidthF = (int32)objWidthF;
            if (objWidthF - castWidthF < 0.02f)
                pFurn->m_width = castWidthF;
            else
                pFurn->m_width = castWidthF + 1;

            int32 castDepthF = (int32)objDepthF;
            if (objDepthF - castDepthF < 0.02f)
                pFurn->m_depth = castDepthF;
            else
                pFurn->m_depth = castDepthF + 1;
        }

        pFurn->m_ratingMin = minRating;
        pFurn->m_ratingMax = maxRating;
        pFurn->m_maxAngle = maxAngle;

        pFurn->m_onWindowTile = m_onWindowTile;
        pFurn->m_isTall = m_isTall;

        pFurn->m_isStealable = m_isStealable;

        m_furnitureList.AddItem(pFurn);

        return true;
    }

    return false;
}
