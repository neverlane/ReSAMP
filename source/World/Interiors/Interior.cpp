#include "Interior.h"

#include "../../Collision/ColModel.h"
#include "../../Core/General.h"
#include "../../Core/Maths/Maths.h"
#include "../../Core/Maths/Matrix.h"
#include "../../Core/Maths/Vector.h"
#include "../../Core/Timer.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Peds/Ped.h"
#include "../../Peds/PedGeometryAnalyser.h"
#include "../../Peds/PlayerPed.h"
#include "../../Vehicles/HandlingMgr.h"
#include "../../Weapons/WeaponInfo.h"
#include "../2dEffect.h"
#include "../Buildings/Building.h"
#include "../Camera/Camera.h"
#include "../EntryExits.h"
#include "../Objects/Object.h"
#include "../Pickups.h"
#include "../World.h"
#include "FurnitureManager.h"
#include "InteriorGroup.h"
#include "InteriorManager.h"

Interior_c::Interior_c() {}

Interior_c::~Interior_c() {}

int32 Interior_c::Init(rw::V3d* pos)
{
    CalcMatrix(pos);

    ResetTiles();

    CMatrix entityMat(m_pInteriorGroup->GetEntity()->GetMatrix());
    if (m_box->m_type != IT_TESTROOM)
    {
        if (g_interiorMan.m_pEntryExit)
        {
            uint32 intSeed = (int32)entityMat.GetTranslate().x * (int32)entityMat.GetTranslate().y * (int32)entityMat.GetTranslate().z +
                             (int32)g_interiorMan.m_pEntryExit->rect.left * (int32)g_interiorMan.m_pEntryExit->rect.bottom * (int32)g_interiorMan.m_pEntryExit->pz + m_box->m_seed;
            CGeneral::SetRandomSeed(intSeed);
        }
        else
        {
            // via int64, so a negative seed (a position's product) wraps as on PC instead of being undefined
            CGeneral::SetRandomSeed((uint32)(int64)(entityMat.GetTranslate().x * entityMat.GetTranslate().y * entityMat.GetTranslate().z + m_box->m_seed));
        }
    }

    m_numGotoPts = 0;

    Furnish();

    CalcExitPts();

    return true;
}

void Interior_c::Exit()
{
    // no interior pickups are added, so the server's pickups nearby aren't removed

    Unfurnish();
}

FurnitureEntity_c* Interior_c::GetFurnitureEntity(CEntity* pEntity)
{
    FurnitureEntity_c* pFurnEntity = (FurnitureEntity_c*)m_furnitureEntityList.GetHead();

    while (pFurnEntity)
    {
        if (pFurnEntity->m_pData == pEntity)
            return pFurnEntity;

        pFurnEntity = (FurnitureEntity_c*)m_furnitureEntityList.GetNext(pFurnEntity);
    }

    return NULL;
}

bool Interior_c::GetBoundingBox(FurnitureEntity_c* pFurnitureEntity, CVector* pCorner)
{
    if (m_box->m_type == IT_SHOP || m_box->m_type == IT_OFFICE || m_box->m_type == IT_OFFLICENSE)
    {
        int32 tileX = pFurnitureEntity->m_tileX;
        int32 tileY = pFurnitureEntity->m_tileY;

        int32 tileInfo[MAX_INTERIOR_TILES][MAX_INTERIOR_TILES];
        for (int32 i = 0; i < MAX_INTERIOR_TILES; i++)
        {
            for (int32 j = 0; j < MAX_INTERIOR_TILES; j++)
                tileInfo[i][j] = 0;
        }

        tileInfo[tileX][tileY] = 1;

        int32 minX = tileX;
        int32 maxX = tileX;
        int32 minY = tileY;
        int32 maxY = tileY;
        FindBoundingBox(tileX, tileY, &minX, &maxX, &minY, &maxY, &tileInfo[0][0]);

        const float fTolerance = CPedGeometryAnalyser::ms_fPedNominalRadius;
        GetTileCentre(minX - 0.5f - fTolerance, maxY + 0.5f + fTolerance, (rw::V3d*)&pCorner[0]);
        GetTileCentre(minX - 0.5f - fTolerance, minY - 0.5f - fTolerance, (rw::V3d*)&pCorner[1]);
        GetTileCentre(maxX + 0.5f + fTolerance, minY - 0.5f - fTolerance, (rw::V3d*)&pCorner[2]);
        GetTileCentre(maxX + 0.5f + fTolerance, maxY + 0.5f + fTolerance, (rw::V3d*)&pCorner[3]);

        return true;
    }

    return false;
}

void Interior_c::FindBoundingBox(int32 x, int32 y, int32* minX, int32* maxX, int32* minY, int32* maxY, int32* tileInfo)
{
    if (x > 0 && GetTileStatus(x - 1, y) == TILE_FURNITURE && tileInfo[(x - 1) * MAX_INTERIOR_TILES + y] == 0)
    {
        tileInfo[(x - 1) * MAX_INTERIOR_TILES + y] = 1;
        if (x - 1 < *minX)
            *minX = x - 1;
        FindBoundingBox(x - 1, y, minX, maxX, minY, maxY, tileInfo);
    }

    if (y < MAX_INTERIOR_TILES - 1 && GetTileStatus(x, y + 1) == TILE_FURNITURE && tileInfo[x * MAX_INTERIOR_TILES + y + 1] == 0)
    {
        tileInfo[x * MAX_INTERIOR_TILES + y + 1] = 1;
        if (y + 1 > *maxY)
            *maxY = y + 1;
        FindBoundingBox(x, y + 1, minX, maxX, minY, maxY, tileInfo);
    }

    if (x < MAX_INTERIOR_TILES - 1 && GetTileStatus(x + 1, y) == TILE_FURNITURE && tileInfo[(x + 1) * MAX_INTERIOR_TILES + y] == 0)
    {
        tileInfo[(x + 1) * MAX_INTERIOR_TILES + y] = 1;
        if (x + 1 > *maxX)
            *maxX = x + 1;
        FindBoundingBox(x + 1, y, minX, maxX, minY, maxY, tileInfo);
    }

    if (y > 0 && GetTileStatus(x, y - 1) == TILE_FURNITURE && tileInfo[x * MAX_INTERIOR_TILES + y - 1] == 0)
    {
        tileInfo[x * MAX_INTERIOR_TILES + y - 1] = 1;
        if (y - 1 < *minY)
            *minY = y - 1;
        FindBoundingBox(x, y - 1, minX, maxX, minY, maxY, tileInfo);
    }
}

bool Interior_c::IsPtInside(rw::V3d* pos, float widthBias, float depthBias, float heightBias)
{
    rw::V3d vec;
    vec = rw::sub(*pos, m_mat.pos);

    float dotWidth = CMaths::Abs(rw::dot(vec, m_mat.right));
    float dotDepth = CMaths::Abs(rw::dot(vec, m_mat.up));
    float dotHeight = CMaths::Abs(rw::dot(vec, m_mat.at));

    if (dotWidth > m_box->m_width * 0.5f + widthBias || dotDepth > m_box->m_depth * 0.5f + depthBias || dotHeight > m_box->m_height * 0.5f + heightBias)
        return false;

    return true;
}

void Interior_c::CalcMatrix(rw::V3d* pos)
{
    rw::V3d rotAxis = {0.0f, 0.0f, 1.0f};

    m_mat.setIdentity();
    m_mat.rotate(&rotAxis, m_box->m_rot, rw::COMBINEREPLACE);
    m_mat.translate(pos, rw::COMBINEPOSTCONCAT);

    // m_mat is passed as both matrices
    rw::Matrix::mult(&m_mat, &m_mat, m_pInteriorGroup->GetEntity()->GetRwMatrix());
}

void Interior_c::CalcExitPts()
{
    rw::V3d internalPos;

    if (m_box->m_door > -1)
    {
        float doorTileX = m_box->m_door - 0.5f;

        if (m_numGotoPts > 2)
        {
            int32 i;
            for (i = 0; i < m_numGotoPts; i += 2)
            {
                if (doorTileX < m_gotoPts[i].tileX)
                    break;
            }

            if (i == 0)
            {
                m_exitPts[0].link1 = 0;
                m_exitPts[0].link2 = -1;
            }
            else if (i == m_numGotoPts)
            {
                m_exitPts[0].link1 = m_numGotoPts - 2;
                m_exitPts[0].link2 = -1;
            }
            else
            {
                m_exitPts[0].link1 = i;
                m_exitPts[0].link2 = i - 2;
            }

            GetTileCentre(doorTileX, m_gotoPts[0].tileY - 0.25f, &internalPos);
        }
        else
        {
            m_exitPts[0].link1 = -1;
            m_exitPts[0].link2 = -1;

            GetTileCentre(doorTileX, 0.0f, &internalPos);
        }

        m_exitPts[0].pos.x = internalPos.x;
        m_exitPts[0].pos.y = internalPos.y;
        m_exitPts[0].pos.z = internalPos.z;

        rw::V3d doorPos;
        GetTileCentre(doorTileX, -0.25f, &doorPos);
        m_exitPts[1].pos.x = doorPos.x;
        m_exitPts[1].pos.y = doorPos.y;
        m_exitPts[1].pos.z = doorPos.z;
    }

    if (m_box->m_lDoorStart > -1)
    {
        float doorTileY = (m_box->m_lDoorEnd - m_box->m_lDoorStart) * 0.5f + m_box->m_lDoorStart - 0.5f;

        if (m_numGotoPts > 2)
        {
            if (doorTileY < m_gotoPts[0].tileY)
            {
                m_exitPts[2].link1 = 0;
                m_exitPts[2].link2 = -1;
            }
            else if (doorTileY > m_gotoPts[1].tileY)
            {
                m_exitPts[2].link1 = 1;
                m_exitPts[2].link2 = -1;
            }
            else
            {
                m_exitPts[2].link1 = 0;
                m_exitPts[2].link2 = 1;
            }

            GetTileCentre(m_gotoPts[0].tileX - 0.25f, doorTileY, &internalPos);
        }
        else
        {
            m_exitPts[2].link1 = -1;
            m_exitPts[2].link2 = -1;

            GetTileCentre(0.0f, doorTileY, &internalPos);
        }

        m_exitPts[2].pos.x = internalPos.x;
        m_exitPts[2].pos.y = internalPos.y;
        m_exitPts[2].pos.z = internalPos.z;

        rw::V3d doorPos;
        GetTileCentre(-0.25f, doorTileY, &doorPos);
        m_exitPts[3].pos.x = doorPos.x;
        m_exitPts[3].pos.y = doorPos.y;
        m_exitPts[3].pos.z = doorPos.z;
    }

    if (m_box->m_tDoorStart > -1)
    {
        float doorTileX = (m_box->m_tDoorEnd - m_box->m_tDoorStart) * 0.5f + m_box->m_tDoorStart - 0.5f;

        if (m_numGotoPts > 2)
        {
            int32 i;
            for (i = 1; i < m_numGotoPts; i += 2)
            {
                if (doorTileX < m_gotoPts[i].tileX)
                    break;
            }

            // i starts at 1, so this never happens
            if (i == 0)
            {
                m_exitPts[4].link1 = 1;
                m_exitPts[4].link2 = -1;
            }
            else if (i == m_numGotoPts)
            {
                m_exitPts[4].link1 = m_numGotoPts - 1;
                m_exitPts[4].link2 = -1;
            }
            else
            {
                m_exitPts[4].link1 = i;
                m_exitPts[4].link2 = i - 2;
            }

            GetTileCentre(doorTileX, m_gotoPts[1].tileY + 0.25f, &internalPos);
        }
        else
        {
            m_exitPts[4].link1 = -1;
            m_exitPts[4].link2 = -1;

            GetTileCentre(doorTileX, m_box->m_depth - 1, &internalPos);
        }

        m_exitPts[4].pos.x = internalPos.x;
        m_exitPts[4].pos.y = internalPos.y;
        m_exitPts[4].pos.z = internalPos.z;

        rw::V3d doorPos;
        GetTileCentre(doorTileX, m_box->m_depth - 1 + 0.25f, &doorPos);
        m_exitPts[5].pos.x = doorPos.x;
        m_exitPts[5].pos.y = doorPos.y;
        m_exitPts[5].pos.z = doorPos.z;
    }

    if (m_box->m_rDoorStart > -1)
    {
        float doorTileY = (m_box->m_rDoorEnd - m_box->m_rDoorStart) * 0.5f + m_box->m_rDoorStart - 0.5f;

        if (m_numGotoPts > 2)
        {
            if (doorTileY < m_gotoPts[m_numGotoPts - 2].tileY)
            {
                m_exitPts[6].link1 = m_numGotoPts - 2;
                m_exitPts[6].link2 = -1;
            }
            else if (doorTileY > m_gotoPts[m_numGotoPts - 1].tileY)
            {
                m_exitPts[6].link1 = m_numGotoPts - 1;
                m_exitPts[6].link2 = -1;
            }
            else
            {
                m_exitPts[6].link1 = m_numGotoPts - 1;
                m_exitPts[6].link2 = m_numGotoPts - 2;
            }

            GetTileCentre(m_gotoPts[m_numGotoPts - 2].tileX + 0.25f, doorTileY, &internalPos);
        }
        else
        {
            m_exitPts[6].link1 = -1;
            m_exitPts[6].link2 = -1;

            GetTileCentre(m_box->m_width - 1, doorTileY, &internalPos);
        }

        m_exitPts[6].pos.x = internalPos.x;
        m_exitPts[6].pos.y = internalPos.y;
        m_exitPts[6].pos.z = internalPos.z;

        rw::V3d doorPos;
        GetTileCentre(m_box->m_width - 1 + 0.25f, doorTileY, &doorPos);
        m_exitPts[7].pos.x = doorPos.x;
        m_exitPts[7].pos.y = doorPos.y;
        m_exitPts[7].pos.z = doorPos.z;
    }
}

bool Interior_c::IsVisible()
{
    CVector camPos = TheCamera.GetPosition();

    if (IsPtInside((rw::V3d*)&camPos, 5.0f, 5.0f, 0.0f))
        return true;

    if (m_box->m_door > 0)
    {
        CVector vec = camPos - CVector(m_doorPos);
        vec.z = 0.0f;
        if (vec.MagnitudeSqr() < 100.0f)
            return true;
    }

    return false;
}

void Interior_c::Furnish()
{
    int32 interiorType = m_box->m_type;

    if (interiorType == IT_SHOP)
        FurnishShop(IT_SHOP);
    else if (interiorType == IT_OFFICE)
        FurnishOffice();
    else if (interiorType == IT_LOUNGE)
        FurnishLounge();
    else if (interiorType == IT_BEDROOM)
        FurnishBedroom();
    else if (interiorType == IT_KITCHEN)
        FurnishKitchen();
}

void Interior_c::Unfurnish()
{
    FurnitureEntity_c* pFurnEntity = (FurnitureEntity_c*)m_furnitureEntityList.GetHead();

    while (pFurnEntity)
    {
        FurnitureEntity_c* pFurnEntityNext = (FurnitureEntity_c*)m_furnitureEntityList.GetNext(pFurnEntity);

        bool deleteFromWorld = true;
        CPed* pPlayerPed = FindPlayerPed();
        if (pPlayerPed)
        {
            CEntity* pHoldEntity = pPlayerPed->GetEntityThatThisPedIsHolding();
            if (pHoldEntity && pHoldEntity == pFurnEntity->m_pData && pHoldEntity->GetIsTypeObject())
            {
                if (((CObject*)pHoldEntity)->m_nObjectFlags.bIsStealable)
                {
                    CObject::nNoTempObjects++;
                    ((CObject*)pHoldEntity)->ObjectCreatedBy = TEMP_OBJECT;
                    ((CObject*)pHoldEntity)->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 99999999;
                    deleteFromWorld = false;
                }
            }
        }

        if (deleteFromWorld)
        {
            CWorld::Remove(pFurnEntity->m_pData);
            delete pFurnEntity->m_pData;
        }

        pFurnEntity->m_pData = NULL;

        m_furnitureEntityList.RemoveItem(pFurnEntity);
        g_furnitureMan.m_furnitureEntityPool.AddItem(pFurnEntity);

        pFurnEntity = pFurnEntityNext;
    }
}

CEntity* Interior_c::PlaceFurniture(Furniture_c* pFurn, int32 x, int32 y, float z, int32 heightInfo, int32 dir, int32* w, int32* d, bool force)
{
    if (g_furnitureMan.m_furnitureEntityPool.GetNumItems() > 0)
    {
        int32 objWidth, objDepth;

        if (dir == 1 || dir == 3)
        {
            objWidth = pFurn->m_depth;
            objDepth = pFurn->m_width;
        }
        else
        {
            objWidth = pFurn->m_width;
            objDepth = pFurn->m_depth;
        }

        if (heightInfo != 1 || force || CheckTilesEmpty(x, y, objWidth, objDepth, pFurn->m_onWindowTile))
        {
            CMatrix rotMat;
            if (pFurn->m_maxAngle > 0)
            {
                CVector trans((0.5f - pFurn->m_width * 0.5f), (0.5f - pFurn->m_depth * 0.5f), 0.0f);
                CMatrix rotMat1, rotMat2, rotMat3;
                rotMat1.SetUnity();
                rotMat1.SetTranslate(trans);

                rotMat2.SetUnity();
                float angle = CGeneral::GetRandomNumberInRange(-pFurn->m_maxAngle, pFurn->m_maxAngle);
                rotMat2.RotateZ(angle * 0.017453292f);

                rotMat3.SetUnity();
                rotMat3.SetTranslate(-trans);

                rotMat = rotMat3 * rotMat2 * rotMat1;
            }
            else
            {
                rotMat.SetUnity();
            }

            CMatrix entityMat(&m_mat, false);
            CMatrix objMat, finalMat;
            objMat.SetUnity();
            objMat.RotateZ(dir * PI * 0.5f);

            int32 xOff = 0;
            int32 yOff = 0;
            if (dir == 1)
            {
                xOff = objWidth - 1;
            }
            else if (dir == 2)
            {
                xOff = objWidth - 1;
                yOff = objDepth - 1;
            }
            else if (dir == 3)
            {
                yOff = objDepth - 1;
            }

            if (heightInfo == 1 || heightInfo == 2)
            {
                objMat.Translate((-m_box->m_width * 0.5f) + x + xOff + 0.5f, (-m_box->m_depth * 0.5f) + y + yOff + 0.5f, (-m_box->m_height * 0.5f) + z);
            }
            else if (heightInfo == 0)
            {
                objMat.Translate((-m_box->m_width * 0.5f) + x + xOff + 0.5f, (-m_box->m_depth * 0.5f) + y + yOff + 0.5f, m_box->m_height * 0.5f - z);
            }

            finalMat = entityMat * objMat * rotMat;

            FurnitureEntity_c* pFurnEntity = (FurnitureEntity_c*)g_furnitureMan.m_furnitureEntityPool.RemoveHead();

            if (pFurnEntity)
            {
                pFurnEntity->m_pData = new CBuilding();
                pFurnEntity->m_pData->SetModelIndexNoCreate(pFurn->m_modelIndex);
                pFurnEntity->m_pData->SetMatrix(finalMat);
                pFurnEntity->m_pData->SetAreaCode(m_areaCode);
                pFurnEntity->m_pData->m_nFlags.bDontCastShadowsOn = true;
                pFurnEntity->m_pData->m_nFlags.bIsTempBuilding = true;
                CWorld::Add(pFurnEntity->m_pData);
                pFurnEntity->m_tileX = x;
                pFurnEntity->m_tileY = y;

                m_furnitureEntityList.AddItem(pFurnEntity);

                if (heightInfo == 1)
                {
                    if (pFurn->m_isTall)
                        SetTilesStatus(x, y, objWidth, objDepth, TILE_TALL_FURNITURE, true);
                    else
                        SetTilesStatus(x, y, objWidth, objDepth, TILE_FURNITURE, true);
                }

                *w = objWidth;
                *d = objDepth;

                return pFurnEntity->m_pData;
            }
        }
    }

    *w = 0;
    *d = 0;

    return NULL;
}

CEntity* Interior_c::PlaceFurnitureOnWall(int32 interior, int32 subGroup, int32 type, float z, int32 heightInfo, int32 wallId, int32 pos, int32 offset, int32* retWallId,
                                          int32* retPos, int32* x, int32* y, int32* w, int32* d)
{
    Furniture_c* pFurn = g_furnitureMan.GetFurniture(interior, subGroup, type, m_box->m_status);
    int32 wallIdOrig = wallId;
    int32 posOrig = pos;
    int32 countLimit = 100;
    int32 xPos, yPos;

    if (wallIdOrig != -1 && posOrig != -1)
        countLimit = 1;

    if (pFurn)
    {
        int32 count;
        count = 0;
        while (count < countLimit)
        {
            CEntity* pEntity;

            if (wallIdOrig == -1)
                wallId = CGeneral::GetRandomNumberInRange(0, 4);

            if (wallId == 1 || wallId == 3)
            {
                if (posOrig == -1)
                    pos = CGeneral::GetRandomNumberInRange(0, m_box->m_depth - pFurn->m_width);

                if (wallId == 1)
                {
                    xPos = offset;
                    yPos = pos;
                }
                else
                {
                    xPos = m_box->m_width - offset - pFurn->m_depth;
                    yPos = pos;
                }
            }
            else
            {
                if (posOrig == -1)
                    pos = CGeneral::GetRandomNumberInRange(0, m_box->m_width - pFurn->m_width);

                if (wallId == 2)
                {
                    xPos = pos;
                    yPos = offset;
                }
                else
                {
                    xPos = pos;
                    yPos = m_box->m_depth - offset - pFurn->m_depth;
                }
            }

            int32 wRet, dRet;
            pEntity = PlaceFurniture(pFurn, xPos, yPos, z, heightInfo, wallId, &wRet, &dRet, false);

            if (pEntity)
            {
                if (retWallId)
                    *retWallId = wallId;

                if (retPos)
                    *retPos = pos;

                if (x)
                    *x = xPos;

                if (y)
                    *y = yPos;

                if (w)
                    *w = wRet;

                if (d)
                    *d = dRet;

                return pEntity;
            }
            count++;
        }
    }

    return NULL;
}

CEntity* Interior_c::PlaceFurnitureInCorner(int32 interior, int32 subGroup, int32 type, float z, int32 heightInfo, int32 wallId, int32 offset, int32* retWallId, int32* x, int32* y,
                                            int32* w, int32* d)
{
    Furniture_c* pFurn = g_furnitureMan.GetFurniture(interior, subGroup, type, m_box->m_status);
    int32 wallIdOrig = wallId;
    int32 countLimit = 20;

    if (wallIdOrig != -1)
        countLimit = 1;

    if (pFurn)
    {
        int32 wRet, dRet;
        int32 count;
        count = 0;
        while (count < countLimit)
        {
            CEntity* pEntity;

            if (wallIdOrig == -1)
                wallId = CGeneral::GetRandomNumberInRange(0, 4);

            int32 xPos, yPos;
            if (wallId == 1)
            {
                xPos = offset;
                yPos = 0;
            }
            else if (wallId == 3)
            {
                xPos = m_box->m_width - offset - pFurn->m_depth;
                yPos = m_box->m_depth - pFurn->m_width;
            }
            else if (wallId == 2)
            {
                xPos = m_box->m_width - pFurn->m_width;
                yPos = offset;
            }
            else if (wallId == 0)
            {
                xPos = 0;
                yPos = m_box->m_depth - offset - pFurn->m_depth;
            }

            pEntity = PlaceFurniture(pFurn, xPos, yPos, z, heightInfo, wallId, &wRet, &dRet, false);

            if (pEntity)
            {
                if (retWallId)
                    *retWallId = wallId;

                if (x)
                    *x = xPos;

                if (y)
                    *y = yPos;

                if (w)
                    *w = wRet;

                if (d)
                    *d = dRet;

                return pEntity;
            }
            count++;
        }
    }

    return NULL;
}

CEntity* Interior_c::PlaceObject(bool isStealable, Furniture_c* pFurn, float x, float y, float z, float rot)
{
    CColModel& colModel = CModelInfo::GetColModel(pFurn->m_modelIndex);
    CVector bbMin = colModel.GetBoundBox().m_vecMin;
    CVector bbMax = colModel.GetBoundBox().m_vecMax;

    CVector pos;
    pos.x = (-m_box->m_width * 0.5f) + x;
    pos.y = (-m_box->m_depth * 0.5f) + y;
    pos.z = (-m_box->m_height * 0.5f) + z - bbMin.z;

    if (g_furnitureMan.m_furnitureEntityPool.GetNumItems() > 0)
    {
        CMatrix entityMat(&m_mat, false);
        CMatrix objMat, finalMat;
        objMat.SetUnity();
        objMat.RotateZ(rot * PI / 180.0f);
        objMat.Translate(pos.x, pos.y, pos.z);
        finalMat = entityMat * objMat;

        FurnitureEntity_c* pFurnEntity = (FurnitureEntity_c*)g_furnitureMan.m_furnitureEntityPool.RemoveHead();

        if (pFurnEntity)
        {
            pFurnEntity->m_pData = new CObject(pFurn->m_modelIndex, false);
            pFurnEntity->m_pData->SetMatrix(finalMat);
            pFurnEntity->m_pData->SetAreaCode(m_areaCode);
            pFurnEntity->m_pData->m_nFlags.bDontCastShadowsOn = true;
            ((CObject*)pFurnEntity->m_pData)->ObjectCreatedBy = 5;
            pFurnEntity->m_pData->SetIsStatic(true);
            CWorld::Add(pFurnEntity->m_pData);
            pFurnEntity->m_tileX = x;
            pFurnEntity->m_tileY = y;

            m_furnitureEntityList.AddItem(pFurnEntity);

            // sa-mp: no burglary, nothing is tracked as stolen
            if (isStealable)
                ((CObject*)pFurnEntity->m_pData)->m_nObjectFlags.bIsStealable = true;

            return pFurnEntity->m_pData;
        }
    }

    return NULL;
}

void Interior_c::ResetTiles()
{
    for (int32 i = 0; i < MAX_INTERIOR_TILES; i++)
    {
        for (int32 j = 0; j < MAX_INTERIOR_TILES; j++)
        {
            m_tiles[i][j] = TILE_EMPTY;
        }
    }

    if (m_box->m_lDoorStart != -1)
    {
        if (m_box->m_lDoorEnd - m_box->m_lDoorStart > 0)
            SetTilesStatus(0, m_box->m_lDoorStart, 1, m_box->m_lDoorEnd - m_box->m_lDoorStart, TILE_DOOR, false);
    }

    if (m_box->m_rDoorStart != -1)
    {
        if (m_box->m_rDoorEnd - m_box->m_rDoorStart > 0)
            SetTilesStatus(m_box->m_width - 1, m_box->m_rDoorStart, 1, m_box->m_rDoorEnd - m_box->m_rDoorStart, TILE_DOOR, false);
    }

    if (m_box->m_tDoorStart != -1)
    {
        if (m_box->m_tDoorEnd - m_box->m_tDoorStart > 0)
            SetTilesStatus(m_box->m_tDoorStart, m_box->m_depth - 1, m_box->m_tDoorEnd - m_box->m_tDoorStart, 1, TILE_DOOR, false);
    }

    if (m_box->m_lWindowStart != -1)
    {
        if (m_box->m_lWindowEnd - m_box->m_lWindowStart > 0)
            SetTilesStatus(0, m_box->m_lWindowStart, 1, m_box->m_lWindowEnd - m_box->m_lWindowStart, TILE_WINDOW, false);
    }

    if (m_box->m_rWindowStart != -1)
    {
        if (m_box->m_rWindowEnd - m_box->m_rWindowStart > 0)
            SetTilesStatus(m_box->m_width - 1, m_box->m_rWindowStart, 1, m_box->m_rWindowEnd - m_box->m_rWindowStart, TILE_WINDOW, false);
    }

    if (m_box->m_tWindowStart != -1)
    {
        if (m_box->m_tWindowEnd - m_box->m_tWindowStart > 0)
            SetTilesStatus(m_box->m_tWindowStart, m_box->m_depth - 1, m_box->m_tWindowEnd - m_box->m_tWindowStart, 1, TILE_WINDOW, false);
    }

    for (int32 i = 0; i < 3; i++)
    {
        if (m_box->m_noGoLeft[i] != -1 && m_box->m_noGoBottom[i] != -1)
        {
            SetTilesStatus(m_box->m_noGoLeft[i], m_box->m_noGoBottom[i], m_box->m_noGoWidth[i], m_box->m_noGoDepth[i], TILE_NOGO, false);
        }
    }
}

bool Interior_c::CheckTilesEmpty(int32 x, int32 y, int32 w, int32 d, bool canPlaceOnWindow)
{
    if (x < 0 || y < 0 || x + w > m_box->m_width || y + d > m_box->m_depth)
        return false;

    for (int32 i = 0; i < w; i++)
    {
        for (int32 j = 0; j < d; j++)
        {
            if (m_tiles[x + i][y + j] != TILE_EMPTY)
            {
                if (!(canPlaceOnWindow && m_tiles[x + i][y + j] == TILE_WINDOW))
                    return false;
            }
        }
    }

    return true;
}

void Interior_c::SetTilesStatus(int32 x, int32 y, int32 w, int32 d, int32 status, bool force)
{
    if (x < 0 || y < 0 || x + w > m_box->m_width || y + d > m_box->m_depth)
        return;

    for (int32 i = 0; i < w; i++)
    {
        for (int32 j = 0; j < d; j++)
        {
            if (m_tiles[x + i][y + j] == 9 && status == 5)
            {
                m_tiles[x + i][y + j] = TILE_FURNITURE_ON_WINDOW;
            }
            else if (force)
            {
                if (m_tiles[x + i][y + j] != TILE_FURNITURE && m_tiles[x + i][y + j] != TILE_DOORWAY && m_tiles[x + i][y + j] != TILE_DOOR)
                    m_tiles[x + i][y + j] = status;
            }
            else if (m_tiles[x + i][y + j] == 3)
            {
                if (status == 3)
                    return;
                if (status == 4)
                    m_tiles[x + i][y + j] = status;
            }
            else if (m_tiles[x + i][y + j] == 0)
            {
                m_tiles[x + i][y + j] = status;
            }
        }
    }
}

void Interior_c::SetCornerTiles(int32 wallId, int32 size, int32 status, bool force)
{
    if (wallId == 1)
    {
        SetTilesStatus(0, 0, size, 1, status, force);
        SetTilesStatus(0, 0, 1, size, status, force);
    }
    else if (wallId == 0)
    {
        SetTilesStatus(0, m_box->m_depth - 1, size, 1, status, force);
        SetTilesStatus(0, m_box->m_depth - size, 1, size, status, force);
    }
    else if (wallId == 2)
    {
        SetTilesStatus(m_box->m_width - size, 0, size, 1, status, force);
        SetTilesStatus(m_box->m_width - 1, 0, 1, size, status, force);
    }
    else if (wallId == 3)
    {
        SetTilesStatus(m_box->m_width - size, m_box->m_depth - 1, size, 1, status, force);
        SetTilesStatus(m_box->m_width - 1, m_box->m_depth - size, 1, size, status, force);
    }
}

int32 Interior_c::GetTileStatus(int32 x, int32 y)
{
    if (x >= m_box->m_width || y >= m_box->m_depth || x < 0 || y < 0)
        return 1;

    return m_tiles[x][y];
}

int32 Interior_c::GetNumEmptyTiles(int32 x, int32 y, int32 dir, int32 size)
{
    int32 numEmpty = 0;
    int32 increment = 1;

    if (dir == 3 || dir == 0)
        increment = -1;

    if (dir == 3 || dir == 1)
    {
        bool fail = false;
        int32 currX = x;

        while (!fail)
        {
            for (int32 i = 0; i < size; i++)
            {
                if (GetTileStatus(currX, y + i) != TILE_EMPTY)
                {
                    fail = true;
                    break;
                }
            }

            if (fail)
                break;
            numEmpty++;
            currX += increment;
        }
    }
    else
    {
        bool fail = false;
        int32 currY = y;

        while (!fail)
        {
            for (int32 i = 0; i < size; i++)
            {
                if (GetTileStatus(x + i, currY) != TILE_EMPTY)
                {
                    fail = true;
                    break;
                }
            }

            if (fail)
                break;
            numEmpty++;
            currY += increment;
        }
    }

    return numEmpty;
}

void Interior_c::GetTileCentre(float x, float y, rw::V3d* centre)
{
    centre->x = (-m_box->m_width * 0.5f) + x + 0.5f;
    centre->y = (-m_box->m_depth * 0.5f) + y + 0.5f;
    centre->z = (-m_box->m_height * 0.5f);

    rw::V3d::transformPoints(centre, centre, 1, &m_mat);
}

bool Interior_c::FindEmptyTiles(int32 w, int32 h, int32* x, int32* y)
{
    int32 tries = 0;

    while (tries < 100)
    {
        int32 tileX = CGeneral::GetRandomNumberInRange(0, m_box->m_width - w);
        int32 tileY = CGeneral::GetRandomNumberInRange(0, m_box->m_depth - h);

        if (CheckTilesEmpty(tileX, tileY, w, h, true))
        {
            *x = tileX;
            *y = tileY;
            return true;
        }

        tries++;
    }

    return false;
}

void Interior_c::AddGotoPt(int32 tileX, int32 tileY, float offsetX, float offsetY)
{
    if (m_numGotoPts < 16)
    {
        if (GetTileStatus(tileX, tileY) == TILE_ROUTE || GetTileStatus(tileX, tileY) == TILE_DOORWAY)
        {
            rw::V3d pos;
            GetTileCentre(tileX + offsetX, tileY + offsetY, &pos);

            m_gotoPts[m_numGotoPts].pos = pos;

            m_gotoPts[m_numGotoPts].tileX = tileX;
            m_gotoPts[m_numGotoPts].tileY = tileY;

            SetTilesStatus(tileX, tileY, 1, 1, TILE_GOTO_PT, false);

            m_numGotoPts++;
        }
    }
}
