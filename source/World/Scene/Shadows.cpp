#include "Shadows.h"

#include "../../Collision/ColBvh.h"
#include "../../Collision/ColModel.h"
#include "../../Collision/ColSphere.h"
#include "../../Collision/ColTriangle.h"
#include "../../Collision/Collision.h"
#include "../../Core/Maths/Rect.h"
#include "../../Core/Maths/Vector2D.h"
#include "../../Core/Templates/PtrList.h"
#include "../../Core/Threading/JobManager.h"
#include "../../Core/Timer.h"
#include "../../GUI/Menu/ExtraSettings.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/ModelIds.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Peds/Ped.h"
#include "../../Peds/Player.h"
#include "../../Peds/PlayerPed.h"
#include "../../Renderer/Pipes/CustomBuildingRenderer.h"
#include "../../Renderer/RenderZone.h"
#include "../../Renderer/RwStuff/TxdStore.h"
#include "../../Renderer/Sprite.h"
#include "../../Vehicles/Bike.h"
#include "../../Vehicles/Vehicle.h"
#include "../Camera/Camera.h"
#include "../Entity/Physical.h"
#include "../Fire.h"
#include "../Water/WaterLevel.h"
#include "../Weather/TimeCycle.h"
#include "../World.h"
#include "Effects/SpecialFX.h"
#include "FrameView.h"
#include "PointLights.h"
#include "RealTimeShadow.h"

#include <tracy/Tracy.hpp>

#include <vector>

// nothing reads it
uint32 Colours[8] = {0xffffffff, 0xff0000ff, 0x00ff00ff, 0x0000ffff, 0xffff00ff, 0xff00ffff, 0x00ffffff, 0x000000ff};

rw::Texture* gpPostShadowTex;
rw::Texture* gpCrackedGlassTex;
rw::Texture* gpHandManTex;
rw::Texture* gpBloodPoolTex;
rw::Texture* gpShadowHeadLightsTex2;
rw::Texture* gpShadowHeadLightsTex;
rw::Texture* gpShadowExplosionTex;
rw::Texture* gpShadowBaronTex;
rw::Texture* gpShadowBikeTex;
rw::Texture* gpShadowHeliTex;
rw::Texture* gpShadowPedTex;
rw::Texture* gpShadowCarTex;
uint16 CShadows::ShadowsStoredToBeRendered;
CPolyBunch* CShadows::pEmptyBunchList;

CStoredShadow CShadows::asShadowsStored[MAX_STORED_SHADOWS];
CPolyBunch CShadows::aPolyBunches[MAX_POLYBUNCHES];
CStaticShadow CShadows::aStaticShadows[MAX_STATIC_SHADOWS];
CPermanentShadow CShadows::aPermanentShadows[MAX_PERMANENT_SHADOWS];

static uint16 ShadowIndexList[SHADOW_INDEX_LIST_SIZE];

struct SShadowPolys
{
    struct SBatch
    {
        uint8 Type;
        rw::Texture* pTex;
        int32 FirstVertex;
        int32 NumVertices;
        int32 FirstIndex;
        int32 NumIndices;
    };
    std::vector<SBatch> Batches;
    std::vector<rw::RWDEVICE::Im3DVertex> Vertices;
    std::vector<uint16> Indices;

    void Clear();
    void StartBatch(uint8 Type, rw::Texture* pTex);
    void StartStoring(int32 IndicesWeNeed, int32 VerticesWeNeed, uint16** ppIndex, rw::RWDEVICE::Im3DVertex** ppVertex);
    void StopStoring(int32 IndicesStored, int32 VerticesStored);
    void Render();
};
static SShadowPolys s_StaticShadowPolys;
static SShadowPolys s_StoredShadowPolys;

void CShadows::Init()
{
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    gpShadowCarTex = rw::Texture::read("shad_car", NULL);
    gpShadowPedTex = rw::Texture::read("shad_ped", NULL);
    gpShadowHeliTex = rw::Texture::read("shad_heli", NULL);
    gpShadowBikeTex = rw::Texture::read("shad_bike", NULL);
    gpShadowBaronTex = rw::Texture::read("shad_rcbaron", NULL);
    gpShadowExplosionTex = rw::Texture::read("shad_exp", NULL);
    gpShadowHeadLightsTex = rw::Texture::read("headlight", NULL);
    gpShadowHeadLightsTex2 = rw::Texture::read("headlight1", NULL);
    gpBloodPoolTex = rw::Texture::read("bloodpool_64", NULL);
    gpHandManTex = rw::Texture::read("handman", NULL);
    gpCrackedGlassTex = rw::Texture::read("wincrack_32", NULL);
    gpPostShadowTex = rw::Texture::read("lamp_shad_64", NULL);

    CTxdStore::PopCurrentTxd();

    uint16* pIndex = ShadowIndexList;
    for (int32 C = 0; C < NUM_SHADOW_FAN_TRIANGLES; C++)
    {
        *pIndex++ = 0;
        *pIndex++ = C + 2;
        *pIndex++ = C + 1;
    }

    for (int32 C = 0; C < MAX_STATIC_SHADOWS; C++)
    {
        aStaticShadows[C].ID = 0;
        aStaticShadows[C].pFirstBunch = NULL;
    }

    pEmptyBunchList = &aPolyBunches[0];
    for (int32 C = 0; C < MAX_POLYBUNCHES - 1; C++)
        aPolyBunches[C].pNext = &aPolyBunches[C + 1];
    aPolyBunches[MAX_POLYBUNCHES - 1].pNext = NULL;

    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
}

void CShadows::Shutdown()
{
    gpShadowCarTex->destroy();
    gpShadowPedTex->destroy();
    gpShadowHeliTex->destroy();
    gpShadowBikeTex->destroy();
    gpShadowBaronTex->destroy();
    gpShadowExplosionTex->destroy();
    gpShadowHeadLightsTex->destroy();
    gpShadowHeadLightsTex2->destroy();
    gpBloodPoolTex->destroy();
    gpHandManTex->destroy();
    gpCrackedGlassTex->destroy();
    gpPostShadowTex->destroy();
}

void CShadows::AddPermanentShadow(uint8 Type, rw::Texture* pTexture, CVector* pCoors, float ForwardX, float ForwardY, float SideX, float SideY, int16 Brightness, uint8 Red,
                                  uint8 Green, uint8 Blue, float ShadowDepth, uint32 Duration, float TextureScale)
{
    ASSERT_NOT_IN_JOB();
    int32 C;
    for (C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if (aPermanentShadows[C].Type == SHAD_TYPE_NONE)
            break;
    }

    if (C >= MAX_PERMANENT_SHADOWS)
    {
        uint32 TimeOldestFootStep = 0xffffffff;
        for (int32 TestC = 0; TestC < MAX_PERMANENT_SHADOWS; TestC++)
        {
            if (aPermanentShadows[TestC].ForwardX * aPermanentShadows[TestC].ForwardX + aPermanentShadows[TestC].ForwardY * aPermanentShadows[TestC].ForwardY < 0.25f &&
                aPermanentShadows[TestC].SideX * aPermanentShadows[TestC].SideX + aPermanentShadows[TestC].SideY * aPermanentShadows[TestC].SideY < 0.25f &&
                aPermanentShadows[TestC].StartTime < TimeOldestFootStep)
            {
                C = TestC;
                TimeOldestFootStep = aPermanentShadows[TestC].StartTime;
            }
        }
    }

    if (C < MAX_PERMANENT_SHADOWS)
    {
        aPermanentShadows[C].Type = Type;
        aPermanentShadows[C].pTex = pTexture;
        aPermanentShadows[C].Coors = *pCoors;
        aPermanentShadows[C].ForwardX = ForwardX;
        aPermanentShadows[C].ForwardY = ForwardY;
        aPermanentShadows[C].SideX = SideX;
        aPermanentShadows[C].SideY = SideY;
        aPermanentShadows[C].Brightness = Brightness;
        aPermanentShadows[C].Red = Red;
        aPermanentShadows[C].Green = Green;
        aPermanentShadows[C].Blue = Blue;
        aPermanentShadows[C].ShadowDepth = ShadowDepth;
        aPermanentShadows[C].Duration = Duration;
        aPermanentShadows[C].TextureScale = TextureScale;
        aPermanentShadows[C].StartTime = CTimer::GetTimeInMilliseconds();
    }
}

bool CShadows::StoreStaticShadow(uintptr_t ID, uint8 Type, rw::Texture* pTexture, CVector* pCoors, float ForwardX, float ForwardY, float SideX, float SideY, int16 Brightness,
                                 uint8 Red, uint8 Green, uint8 Blue, float ShadowDepth, float TextureScale, float MaxDist, bool bFromTree, float Margin)
{
    ASSERT_NOT_IN_JOB();
    int16 ShadowNum;
    float DistSqr, Dist, ShadowStrength;

    DistSqr = (pCoors->x - TheCamera.GetPosition().x) * (pCoors->x - TheCamera.GetPosition().x) + (pCoors->y - TheCamera.GetPosition().y) * (pCoors->y - TheCamera.GetPosition().y);

    if (MaxDist * MaxDist > DistSqr || MaxDist == 0.0f)
    {
        if (MaxDist != 0.0f)
        {
            Dist = CMaths::Sqrt(DistSqr);
            if (!(Dist < MaxDist * 0.75f))
            {
                ShadowStrength = (1.0f - (Dist - MaxDist * 0.75f) * (4.0f / MaxDist));
                Brightness *= ShadowStrength;
                Red *= ShadowStrength;
                Green *= ShadowStrength;
                Blue *= ShadowStrength;
            }
        }

        ShadowNum = 0;
        while (ShadowNum < MAX_STATIC_SHADOWS && (ID != aStaticShadows[ShadowNum].ID || aStaticShadows[ShadowNum].pFirstBunch == NULL))
        {
            ShadowNum++;
        }

        if (ShadowNum < MAX_STATIC_SHADOWS)
        {
            if ((CMaths::Abs(pCoors->x - aStaticShadows[ShadowNum].Coors.x) < Margin && CMaths::Abs(pCoors->y - aStaticShadows[ShadowNum].Coors.y) < Margin) ||
                (CMaths::Abs(pCoors->x - aStaticShadows[ShadowNum].Coors.x) < 0.05f && CMaths::Abs(pCoors->y - aStaticShadows[ShadowNum].Coors.y) < 0.05f &&
                 CMaths::Abs(pCoors->z - aStaticShadows[ShadowNum].Coors.z) < 2.0f && ForwardX == aStaticShadows[ShadowNum].ForwardX &&
                 ForwardY == aStaticShadows[ShadowNum].ForwardY && SideX == aStaticShadows[ShadowNum].SideX && SideY == aStaticShadows[ShadowNum].SideY))
            {
                aStaticShadows[ShadowNum].UpdatedThisFrame = true;
                aStaticShadows[ShadowNum].Type = Type;
                aStaticShadows[ShadowNum].pTex = pTexture;
                aStaticShadows[ShadowNum].Brightness = Brightness;
                aStaticShadows[ShadowNum].Red = Red;
                aStaticShadows[ShadowNum].Green = Green;
                aStaticShadows[ShadowNum].Blue = Blue;
                aStaticShadows[ShadowNum].ShadowDepth = ShadowDepth;
                aStaticShadows[ShadowNum].TextureScale = TextureScale;
                aStaticShadows[ShadowNum].bFromTree = bFromTree;
                aStaticShadows[ShadowNum].TimeAdded = CTimer::GetTimeInMilliseconds();
                return true;
            }
            aStaticShadows[ShadowNum].Free();
        }
        else
        {
            ShadowNum = 0;
            while (ShadowNum < MAX_STATIC_SHADOWS && aStaticShadows[ShadowNum].pFirstBunch)
            {
                ShadowNum++;
            }
            if (ShadowNum == MAX_STATIC_SHADOWS)
                return true;
        }

        {
            aStaticShadows[ShadowNum].ID = ID;
            aStaticShadows[ShadowNum].Type = Type;
            aStaticShadows[ShadowNum].pTex = pTexture;
            aStaticShadows[ShadowNum].Brightness = Brightness;
            aStaticShadows[ShadowNum].Red = Red;
            aStaticShadows[ShadowNum].Green = Green;
            aStaticShadows[ShadowNum].Blue = Blue;
            aStaticShadows[ShadowNum].ShadowDepth = ShadowDepth;
            aStaticShadows[ShadowNum].TextureScale = TextureScale;
            aStaticShadows[ShadowNum].Coors = *pCoors;
            aStaticShadows[ShadowNum].ForwardX = ForwardX;
            aStaticShadows[ShadowNum].ForwardY = ForwardY;
            aStaticShadows[ShadowNum].SideX = SideX;
            aStaticShadows[ShadowNum].SideY = SideY;
            aStaticShadows[ShadowNum].UpdatedThisFrame = true;
            aStaticShadows[ShadowNum].bFromTree = bFromTree;
            aStaticShadows[ShadowNum].TimeAdded = CTimer::GetTimeInMilliseconds();
            GeneratePolysForStaticShadow(ShadowNum);
            if (aStaticShadows[ShadowNum].pFirstBunch == NULL)
                return false;
        }
    }
    return true;
}

void CShadows::StoreShadowToBeRendered(uint8 Type, CVector* pCoors, float ForwardX, float ForwardY, float SideX, float SideY, int16 Brightness, uint8 Red, uint8 Green, uint8 Blue)
{
    ASSERT_NOT_IN_JOB();
    switch (Type)
    {
        case 0:
            return;
        case SHADOWTEX_CAR:
            StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowCarTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness, Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL,
                                    false);
            return;
        case SHADOWTEX_PED:
            StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowPedTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness, Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL,
                                    false);
            return;
        case SHADOWTEX_EXPLOSION:
            StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness, Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false,
                                    1.0f, NULL, false);
            return;
        case SHADOWTEX_HELI:
            StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowHeliTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness, Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f,
                                    NULL, false);
            return;
        case SHADOWTEX_HEADLIGHTS:
            StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowHeadLightsTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness, Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false,
                                    1.0f, NULL, false);
            return;
        case SHADOWTEX_BLOODPOOL:
            StoreShadowToBeRendered(SHAD_TYPE_DARK, gpBloodPoolTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness, Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL,
                                    false);
            return;
    }
}

void CShadows::StoreShadowToBeRendered(uint8 Type, rw::Texture* pTexture, CVector* pCoors, float ForwardX, float ForwardY, float SideX, float SideY, int16 Brightness, uint8 Red,
                                       uint8 Green, uint8 Blue, float ShadowDepth, bool OnWater, float TextureScale, CRealTimeShadow* pRealTimeShadow, bool bIsPlayer)
{
    ASSERT_NOT_IN_JOB();
    if (ShadowsStoredToBeRendered < MAX_STORED_SHADOWS)
    {
        CStoredShadow* pStoredShadow = &asShadowsStored[ShadowsStoredToBeRendered];
        pStoredShadow->Type = Type;
        pStoredShadow->pTex = pTexture;
        pStoredShadow->Coors = *pCoors;
        pStoredShadow->ForwardX = ForwardX;
        pStoredShadow->ForwardY = ForwardY;
        pStoredShadow->SideX = SideX;
        pStoredShadow->SideY = SideY;
        pStoredShadow->Brightness = Brightness;
        pStoredShadow->Red = Red;
        pStoredShadow->Green = Green;
        pStoredShadow->Blue = Blue;
        pStoredShadow->ShadowDepth = ShadowDepth;
        pStoredShadow->bIsPlayer = bIsPlayer;
        pStoredShadow->OnWater = OnWater;
        pStoredShadow->TextureScale = TextureScale;
        pStoredShadow->pRealTimeShadow = pRealTimeShadow;
        ShadowsStoredToBeRendered++;
    }
}

#include "RtShadows.h"
#include "StencilShadows.h"

// the vehicle's stencil shadow is on the ground: an aircraft may be too high up for it
static bool IsStencilShadowOnGround(CVehicle* pVehicle, VEH_SHD_TYPE VehicleShadowType)
{
    if (!HasStencilShadow(pVehicle))
        return false;
    if (VehicleShadowType != VEHICLE_SHADOW_HELI && VehicleShadowType != VEHICLE_SHADOW_PLANE && VehicleShadowType != VEHICLE_SHADOW_HUGEPLANE)
        return true;
    CColPoint colPoint;
    CEntity* pGround = NULL;
    const CVector& vecPos = pVehicle->GetPosition();
    return CWorld::ProcessVerticalLine(vecPos, GetStencilShadowBottom(pVehicle), colPoint, pGround, true, false, false, false, true, false, NULL);
}

void CShadows::StoreShadowForVehicle(CVehicle* pVehicle, VEH_SHD_TYPE VehicleShadowType)
{
    // the soft one stays where there's no stencil shadow
    if (AreRtShadowsEnabled() || CExtraSettings::Get(EXTRA_SETTING_SOFT_SHADOWS) == 0 || IsStencilShadowOnGround(pVehicle, VehicleShadowType))
        return;

    rw::Texture* pShadowTexture = gpShadowCarTex;

    if (CTimeCycle::GetShadowStrength())
    {
        float ShadowDepth = VEHICLE_SHADOW_DEPTH;
        CVector ShadowPos = pVehicle->GetPosition();
        CVector CamPos = TheCamera.GetPosition();

        float DistSqr = (ShadowPos.x - CamPos.x) * (ShadowPos.x - CamPos.x) + (ShadowPos.y - CamPos.y) * (ShadowPos.y - CamPos.y);
        float fMAX_SHADOW_DISTANCE;
        bool bDrawShadow = false;
        switch (VehicleShadowType)
        {
            case VEHICLE_SHADOW_PLANE:
            case VEHICLE_SHADOW_RCBARON:
                if (DistSqr < VEHICLE_SHADOW_FLYING_DIST * VEHICLE_SHADOW_FLYING_DIST)
                    bDrawShadow = true;
                fMAX_SHADOW_DISTANCE = VEHICLE_SHADOW_FLYING_DIST;
                break;
            case VEHICLE_SHADOW_HUGEPLANE:
                if (DistSqr < VEHICLE_SHADOW_HUGEPLANE_DIST * VEHICLE_SHADOW_HUGEPLANE_DIST)
                    bDrawShadow = true;
                fMAX_SHADOW_DISTANCE = VEHICLE_SHADOW_HUGEPLANE_DIST;
                break;
            case VEHICLE_SHADOW_HELI:
                if (DistSqr < VEHICLE_SHADOW_FLYING_DIST * VEHICLE_SHADOW_FLYING_DIST)
                    bDrawShadow = true;
                fMAX_SHADOW_DISTANCE = VEHICLE_SHADOW_FLYING_DIST;
                break;
            default:
                if (DistSqr < VEHICLE_SHADOW_DIST * VEHICLE_SHADOW_DIST)
                    bDrawShadow = true;
                fMAX_SHADOW_DISTANCE = VEHICLE_SHADOW_DIST;
                break;
        }

        if (bDrawShadow)
        {
            const float Dist = CMaths::Sqrt(DistSqr);
            int16 ShadowStrength;
            if (Dist < fMAX_SHADOW_DISTANCE * 0.75f)
                ShadowStrength = CTimeCycle::GetShadowStrength();
            else
                ShadowStrength = CTimeCycle::GetShadowStrength() * (1.0f - (Dist - fMAX_SHADOW_DISTANCE * 0.75f) / (fMAX_SHADOW_DISTANCE * 0.25f));

            const uint32 ModelIndex = pVehicle->GetModelIndex();
            CColModel* pColModel = &pVehicle->GetColModel();
            float ShadowLength = pColModel->GetBoundBoxMax().y - pColModel->GetBoundBoxMin().y;
            float ShadowWidth = pColModel->GetBoundBoxMax().x - pColModel->GetBoundBoxMin().x;
            float DisplaceScale = 1.0f;

            switch (ModelIndex)
            {
                case MODEL_RCRAIDER:
                case MODEL_RCGOBLIN:
                    ShadowLength *= 1.5f;
                    ShadowWidth *= 2.0f;
                    DisplaceScale = 0.2f;
                    break;
                case MODEL_LEVIATHN:
                case MODEL_HUNTER:
                case MODEL_SEASPAR:
                case MODEL_SPARROW:
                case MODEL_MAVERICK:
                case MODEL_POLMAV:
                    ShadowWidth *= 3.0f;
                    ShadowLength *= 1.4f;
                    DisplaceScale = 0.5f;
                    break;
                case MODEL_PIZZABOY:
                case MODEL_PCJ600:
                case MODEL_FAGGIO:
                case MODEL_BMX:
                case MODEL_BIKE:
                case MODEL_MTBIKE:
                case MODEL_FCR900:
                case MODEL_NRG500:
                    ShadowLength *= 1.2f;
                    DisplaceScale = 0.05f;
                    break;
                case MODEL_FREEWAY:
                case MODEL_SANCHEZ:
                case MODEL_COPBIKE:
                    ShadowLength *= 1.5f;
                    DisplaceScale = 0.03f;
                    break;
                case (uint32)-2:
                    ShadowLength *= 0.9f;
                    ShadowWidth *= 0.4f;
                    break;
                case MODEL_VORTEX:
                    return;
            }

            float Displace = (ShadowLength * 0.5f - pColModel->GetBoundBoxMax().y) * DisplaceScale;
            ShadowPos.x -= pVehicle->GetMatrix().GetForward().x * Displace;
            ShadowPos.y -= pVehicle->GetMatrix().GetForward().y * Displace;

            switch (VehicleShadowType)
            {
                case VEHICLE_SHADOW_BIKE:
                {
                    const float _1_8_rad = 16.0f / PI;
                    CBike* pBike = (CBike*)pVehicle;
                    float scale = 1.0f;
                    scale += CMaths::Abs(pBike->RideAnimData.m_fLeanAngle) * _1_8_rad;
                    if (pVehicle->GetStatus() == 4)
                    {
                        float fZet = CMaths::Abs(pVehicle->GetMatrix().GetRight().z);
                        if (fZet > 0.6f)
                            scale = scale + fZet * 4.0f;
                    }
                    ShadowWidth *= scale;
                    pShadowTexture = gpShadowBikeTex;
                    break;
                }
                case VEHICLE_SHADOW_HELI:
                    pShadowTexture = gpShadowHeliTex;
                    if (pVehicle == FindPlayerVehicle())
                        ShadowDepth = VEHICLE_SHADOW_PLAYER_FLYING_DEPTH;
                    break;
                case VEHICLE_SHADOW_PLANE:
                case VEHICLE_SHADOW_HUGEPLANE:
                    pShadowTexture = gpShadowBaronTex;
                    ShadowStrength = CTimeCycle::GetShadowStrength();
                    if (pVehicle == FindPlayerVehicle())
                        ShadowDepth = VEHICLE_SHADOW_PLAYER_FLYING_DEPTH;
                    break;
                case VEHICLE_SHADOW_RCBARON:
                    pShadowTexture = gpShadowBaronTex;
                    ShadowLength *= 1.5f;
                    ShadowWidth *= 2.2f;
                    break;
                case VEHICLE_SHADOW_CAR:
                    pShadowTexture = gpShadowCarTex;
                    break;
            }

            CVector2D ParamL, ParamW;
            ParamL.x = pVehicle->GetMatrix().GetForward().x;
            ParamL.y = pVehicle->GetMatrix().GetForward().y;

            CVector worldUpVec(0.0f, 0.0f, 1.0f);
            CVector carRightVec = CrossProduct(pVehicle->GetMatrix().GetForward(), worldUpVec);

            ParamW.x = carRightVec.x;
            ParamW.y = carRightVec.y;

            float lengthParamW = CMaths::Sqrt(ParamW.x * ParamW.x + ParamW.y * ParamW.y);
            if (lengthParamW < 0.5f)
            {
                ParamW.x = ParamW.x / lengthParamW * 0.5f;
                ParamW.y = ParamW.y / lengthParamW * 0.5f;
            }
            if (pVehicle->GetMatrix().GetUp().z < 0.0f)
            {
                ParamW.x = -ParamW.x;
                ParamW.y = -ParamW.y;
            }

            switch (VehicleShadowType)
            {
                case VEHICLE_SHADOW_BIKE:
                    if (CMaths::Abs(pVehicle->GetMatrix().GetRight().z) > 0.6f)
                    {
                        ParamW.x = pVehicle->GetMatrix().GetUp().x;
                        ParamW.y = pVehicle->GetMatrix().GetUp().y;
                    }
                    break;
                case VEHICLE_SHADOW_HELI:
                    if (CMaths::Abs(pVehicle->GetMatrix().GetRight().z) > 0.57f)
                    {
                        ParamW.x = pVehicle->GetMatrix().GetUp().x;
                        ParamW.y = pVehicle->GetMatrix().GetUp().y;
                    }
                    if (CMaths::Abs(pVehicle->GetMatrix().GetForward().z) > 0.57f)
                    {
                        ParamL.x = pVehicle->GetMatrix().GetUp().x;
                        ParamL.y = pVehicle->GetMatrix().GetUp().y;
                    }
                    break;
                default:
                    break;
            }

            bool bIsPlayerVehicle = false;
            if (pVehicle->m_nVehicleFlags.bIsRCVehicle)
                bIsPlayerVehicle = true;
            else
                bIsPlayerVehicle = (pVehicle == FindPlayerVehicle());

            if (pVehicle->m_vecMoveSpeed.Magnitude() * CTimer::GetTimeStep() > 0.1f || bIsPlayerVehicle)
            {
                if (pVehicle->GetMatrix().GetUp().z > 0.0f)
                {
                    StoreShadowToBeRendered(SHAD_TYPE_DARK, pShadowTexture, &ShadowPos, ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                            ParamW.x * (ShadowWidth * 0.5f), ParamW.y * (ShadowWidth * 0.5f), ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength,
                                            ShadowDepth, bIsPlayerVehicle, 1.0f, NULL, bIsPlayerVehicle);
                }
                else
                {
                    StoreShadowToBeRendered(SHAD_TYPE_DARK, pShadowTexture, &ShadowPos, ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                            -(ShadowWidth * 0.5f) * ParamW.x, -(ShadowWidth * 0.5f) * ParamW.y, ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength,
                                            ShadowDepth, bIsPlayerVehicle, 1.0f, NULL, bIsPlayerVehicle);
                }
            }
            else
            {
                if (pVehicle->GetMatrix().GetUp().z > 0.0f)
                {
                    // no margin: it follows the car, not in steps
                    StoreStaticShadow((uintptr_t)pVehicle + 1, SHAD_TYPE_DARK, pShadowTexture, &ShadowPos, ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                      ParamW.x * (ShadowWidth * 0.5f), ParamW.y * (ShadowWidth * 0.5f), ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength, 4.5f, 1.0f,
                                      0.0f, false, 0.0f);
                }
                else
                {
                    StoreStaticShadow((uintptr_t)pVehicle + 1, SHAD_TYPE_DARK, pShadowTexture, &ShadowPos, ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                      -(ShadowWidth * 0.5f) * ParamW.x, -(ShadowWidth * 0.5f) * ParamW.y, ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength, 4.5f,
                                      1.0f, 0.0f, false, 0.0f);
                }
            }
        }
    }
}

// fades by distance itself, skips the camera test from the top-down cameras and in cutscenes, and a moving car or the
// player's gets its light stored to be rendered rather than as a static shadow
void CShadows::StoreCarLightShadow(CVehicle* pCar, intptr_t ID, rw::Texture* pTexture, CVector* pShadowPos, float ForwardX, float ForwardY, float SideX, float SideY, uint8 Red,
                                   uint8 Green, uint8 Blue, float Radius)
{
    CVector CamPos = TheCamera.GetPosition();
    float DistSqr = (pShadowPos->x - CamPos.x) * (pShadowPos->x - CamPos.x) + (pShadowPos->y - CamPos.y) * (pShadowPos->y - CamPos.y);
    bool bRenderAlways = TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TOPDOWN || TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TOP_DOWN_PED;

    if (DistSqr < CAR_LIGHT_SHADOW_DIST * CAR_LIGHT_SHADOW_DIST || bRenderAlways)
    {
        if (bRenderAlways ||
            (pShadowPos->x - TheCamera.GetPosition().x) * TheCamera.CamFrontXNorm + (pShadowPos->y - TheCamera.GetPosition().y) * TheCamera.CamFrontYNorm > -Radius)
        {
            float Dist = CMaths::Sqrt(DistSqr);
            if (!(Dist < 27.0f * 0.75f) && !bRenderAlways)
            {
                float Strength = 1.0f - (Dist - 18.0f) * (1.0f / 9.0f);
                Red = Red * Strength;
                Green = Green * Strength;
                Blue = Blue * Strength;
            }

            if (pCar->m_vecMoveSpeed.Magnitude() * CTimer::ms_fTimeStep > 0.4f || pCar == FindPlayerVehicle())
            {
                StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, pTexture, pShadowPos, ForwardX, ForwardY, SideX, SideY, 128, Red, Green, Blue, 6.0f, false, 1.0f, NULL,
                                        pCar == FindPlayerVehicle());
            }
            else
            {
                // no margin: it follows the car, not in steps
                StoreStaticShadow((uintptr_t)pCar + ID, SHAD_TYPE_ADDITIVE, pTexture, pShadowPos, ForwardX, ForwardY, SideX, SideY, 128, Red, Green, Blue, 6.0f, 1.0f, 0.0f, false,
                                  0.0f);
            }
        }
    }
}

float MAX_DISTANCE_PED_SHADOWS_SQR = MAX_DISTANCE_PED_SHADOWS * MAX_DISTANCE_PED_SHADOWS;

void CShadows::StoreShadowForPedObject(CEntity* pPed, float ShadowDisplacementX, float ShadowDisplacementY, float ShadowFrontX, float ShadowFrontY, float ShadowSideX,
                                       float ShadowSideY)
{
    if (CExtraSettings::Get(EXTRA_SETTING_SOFT_SHADOWS) == 0)
        return;

    CVector ShadowPos;
    ((CPed*)pPed)->GetBonePosition(ShadowPos, BONETAG_ROOT, false);
    float DistSqr = (ShadowPos.x - TheCamera.GetPosition().x) * (ShadowPos.x - TheCamera.GetPosition().x) +
                    (ShadowPos.y - TheCamera.GetPosition().y) * (ShadowPos.y - TheCamera.GetPosition().y);
    if (DistSqr < MAX_DISTANCE_PED_SHADOWS_SQR)
    {
        CEntity* pPlayer = FindPlayerPed();
        bool bIsPlayer = pPlayer == pPed;
        if (pPed == pPlayer || TheCamera.IsSphereVisible(pPed->GetPosition(), 2.0f))
        {
            float Dist = CMaths::Sqrt(DistSqr);
            int16 ShadowStrength;
            if (Dist < MAX_DISTANCE_PED_SHADOWS * 0.5f)
                ShadowStrength = CTimeCycle::GetShadowStrength();
            else
                ShadowStrength = CTimeCycle::GetShadowStrength() * (1.0f - (Dist - MAX_DISTANCE_PED_SHADOWS * 0.5f) / (MAX_DISTANCE_PED_SHADOWS * 0.5f));

            ShadowPos.x += ShadowDisplacementX;
            ShadowPos.y += ShadowDisplacementY;

            StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowPedTex, &ShadowPos, ShadowFrontX, ShadowFrontY, ShadowSideX, ShadowSideY, ShadowStrength, ShadowStrength,
                                    ShadowStrength, ShadowStrength, 4.0f, false, 1.0f, NULL, bIsPlayer);
        }
    }
}

void CShadows::StoreRealTimeShadow(CPhysical* pPhysical, float ShadowDisplacementX, float ShadowDisplacementY, float ShadowFrontX, float ShadowFrontY, float ShadowSideX,
                                   float ShadowSideY)
{
    ASSERT_NOT_IN_JOB();
    CRealTimeShadow* pRealTimeShadow = pPhysical->m_pRealTimeShadow;
    if (!pRealTimeShadow)
        return;

    CVector ShadowPos = pPhysical->GetPosition();
    if (pPhysical->GetIsTypePed())
        ((CPed*)pPhysical)->GetBonePosition(ShadowPos, BONETAG_ROOT, false);

    float DistSqr = (ShadowPos.x - TheCamera.GetPosition().x) * (ShadowPos.x - TheCamera.GetPosition().x) +
                    (ShadowPos.y - TheCamera.GetPosition().y) * (ShadowPos.y - TheCamera.GetPosition().y);
    if (DistSqr < MAX_DISTANCE_PED_SHADOWS_SQR && (pPhysical == FindPlayerPed() || TheCamera.IsSphereVisible(ShadowPos, 2.0f)))
    {
        float Dist = CMaths::Sqrt(DistSqr);
        int16 ShadowStrength;
        if (Dist < MAX_DISTANCE_PED_SHADOWS * 0.5f)
        {
            ShadowStrength = CTimeCycle::GetShadowStrength();
        }
        else
        {
            ShadowStrength = CTimeCycle::GetShadowStrength() * (1.0f - (Dist - MAX_DISTANCE_PED_SHADOWS * 0.5f) / (MAX_DISTANCE_PED_SHADOWS * 0.5f));
        }
        ShadowStrength = ShadowStrength * (pRealTimeShadow->m_fadeVal * 0.01f);

        rw::Texture* pTexture = pRealTimeShadow->GetShadowRwTexture();

        rw::RGBA borderColor = {0, 0, 0, 255};
        pRealTimeShadow->DrawBorderAroundTexture(borderColor);

        CVector sunVec = -CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
        float azimuth = RADTODEG(CMaths::ATan2(sunVec.x, sunVec.y));
        float elevation = RADTODEG(CMaths::ATan2(sunVec.y, sunVec.z));
        rw::Frame* pLightFrame = pRealTimeShadow->SetLightProperties(azimuth, -elevation, true);

        CVector dir(pLightFrame->matrix.at);
        dir.Normalise();

        CalcPedShadowValues(dir, &ShadowFrontX, &ShadowFrontY, &ShadowSideX, &ShadowSideY, &ShadowDisplacementX, &ShadowDisplacementY);
        ShadowPos.x -= (ShadowDisplacementX * 2.5f);
        ShadowPos.y -= ShadowDisplacementY * 2.5f;

        StoreShadowToBeRendered(SHAD_TYPE_MASKCOLOR, pTexture, &ShadowPos, ShadowFrontX * 1.5f, ShadowFrontY * 1.5f, ShadowSideX * 1.5f, ShadowSideY * 1.5f, ShadowStrength,
                                ShadowStrength, ShadowStrength, ShadowStrength, 4.0f, false, 1.0f, pRealTimeShadow, false);
    }
}

void CShadows::StoreShadowForPole(CEntity* pPole, float OffsetX, float OffsetY, float ShiftUp, float Length, float Width, uint32 Number)
{
    if (AreRtShadowsEnabled() || CExtraSettings::Get(EXTRA_SETTING_SOFT_SHADOWS) == 0 || HasStencilShadow(pPole))
        return;

    if (CTimeCycle::GetPoleShadowStrength() == 0)
        return;

    {
        CVector ShadowPos;
        float DisplacementX, DisplacementY;
        int32 ShadowStrength;

        if (pPole->HasFullTransform() && pPole->GetMatrix().GetUp().z < 0.5f)
            return;

        ShadowStrength = CTimeCycle::GetPoleShadowStrength() * (pPole->GetMatrix().GetUp().z - 0.5f) * 2.0f;

        ShadowPos = pPole->GetPosition();

        ShadowPos.x += pPole->GetMatrix().GetForward().x * OffsetY + pPole->GetMatrix().GetRight().x * OffsetX;
        ShadowPos.y += pPole->GetMatrix().GetForward().y * OffsetY + pPole->GetMatrix().GetRight().y * OffsetX;
        ShadowPos.z += ShiftUp;

        DisplacementX = -(Length * 0.5f) * CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].x;
        DisplacementY = -(Length * 0.5f) * CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].y;
        ShadowPos.x += DisplacementX;
        ShadowPos.y += DisplacementY;

        StoreStaticShadow((uintptr_t)pPole + Number + 51, SHAD_TYPE_DARK, gpPostShadowTex, &ShadowPos, DisplacementX, DisplacementY,
                          CTimeCycle::m_fShadowSideX[CTimeCycle::m_CurrentStoredValue] * Width, CTimeCycle::m_fShadowSideY[CTimeCycle::m_CurrentStoredValue] * Width,
                          (int16)(2 * ShadowStrength / 3), 0, 0, 0, 9.0f, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);
    }
}

void CShadows::SetRenderModeForShadowType(uint8 ShadowType)
{
    switch (ShadowType)
    {
        case SHAD_TYPE_DARK:
        case SHAD_TYPE_OIL:
        case SHAD_TYPE_OIL_BURNING:
        case SHAD_TYPE_OIL_DONE_BURNING:
        case SHAD_TYPE_SCRIPT_OIL:
            rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
            rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
            break;
        case SHAD_TYPE_ADDITIVE:
            rw::SetRenderState(rw::SRCBLEND, rw::BLENDONE);
            rw::SetRenderState(rw::DESTBLEND, rw::BLENDONE);
            break;
        case SHAD_TYPE_MASKCOLOR:
            rw::SetRenderState(rw::SRCBLEND, rw::BLENDZERO);
            rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCCOLOR);
            break;
    }
}

#define WATER_SHADOW_VERTEX(N, VX, VY)                                                                                                                                             \
    {                                                                                                                                                                              \
        float U = float(DotProduct(CVector((float)(VX), (float)(VY), 0.0f) - asShadowsStored[ShadowNum].Coors,                                                                     \
                                   CVector(asShadowsStored[ShadowNum].SideX, asShadowsStored[ShadowNum].SideY, 0.0f)) *                                                            \
                            (1.0f / SideSqr) +                                                                                                                                     \
                        1.0f) *                                                                                                                                                    \
                  0.5f;                                                                                                                                                            \
        float V = 0.5f - DotProduct(CVector((float)(VX), (float)(VY), 0.0f) - asShadowsStored[ShadowNum].Coors,                                                                    \
                                    CVector(asShadowsStored[ShadowNum].ForwardX, asShadowsStored[ShadowNum].ForwardY, 0.0f)) *                                                     \
                             (1.0f / ForwardSqr) * 0.5f;                                                                                                                           \
        pVertex[N].setColor(asShadowsStored[ShadowNum].Red, asShadowsStored[ShadowNum].Green, asShadowsStored[ShadowNum].Blue,                                                     \
                            (uint8)(asShadowsStored[ShadowNum].Brightness * 0.6f));                                                                                                \
        pVertex[N].setU(U);                                                                                                                                                        \
        pVertex[N].setV(V);                                                                                                                                                        \
        (pVertex[N].setX((float)(VX)), pVertex[N].setY((float)(VY)), pVertex[N].setZ(Z + 0.06f));                                                                                  \
    }

// every shadow is cast and the list is always emptied. A second pass puts each shadow stored OnWater onto the water's
// waves, in 2 by 2 quads
void CShadows::CastStoredShadows()
{
    ZoneScopedN("CShadows::CastStoredShadows");
    CVector ShadowPos;
    CColPoint TestColPoint;
    uint8 lightingMult;
    float MaxDeltaX, MaxDeltaY;

    s_StoredShadowPolys.Clear();

    for (int32 ShadowNum = 0; ShadowNum < ShadowsStoredToBeRendered; ShadowNum++)
        asShadowsStored[ShadowNum].bRendered = false;

    for (int32 ShadowNum = 0; ShadowNum < ShadowsStoredToBeRendered; ShadowNum++)
    {
        if (asShadowsStored[ShadowNum].bRendered == false)
        {
            s_StoredShadowPolys.StartBatch(asShadowsStored[ShadowNum].Type, asShadowsStored[ShadowNum].pTex);

            for (int32 RenderShadowNum = ShadowNum; RenderShadowNum < ShadowsStoredToBeRendered; RenderShadowNum++)
            {
                if (asShadowsStored[ShadowNum].Type == asShadowsStored[RenderShadowNum].Type && asShadowsStored[ShadowNum].pTex == asShadowsStored[RenderShadowNum].pTex)
                {
                    MaxDeltaX = CMaths::Abs(asShadowsStored[RenderShadowNum].ForwardX) + CMaths::Abs(asShadowsStored[RenderShadowNum].SideX);
                    MaxDeltaY = CMaths::Abs(asShadowsStored[RenderShadowNum].ForwardY) + CMaths::Abs(asShadowsStored[RenderShadowNum].SideY);

                    ShadowPos = asShadowsStored[RenderShadowNum].Coors;

                    float XMin = ShadowPos.x - MaxDeltaX;
                    float XMax = ShadowPos.x + MaxDeltaX;
                    float YMin = ShadowPos.y - MaxDeltaY;
                    float YMax = ShadowPos.y + MaxDeltaY;

                    int32 nLeft = MAX((int32)SECTOR_FROM_COORD(XMin), 0);
                    int32 nBottom = MAX((int32)SECTOR_FROM_COORD(YMin), 0);
                    int32 nRight = MIN((int32)SECTOR_FROM_COORD(XMax), NUM_SECTORS_X - 1);
                    int32 nTop = MIN((int32)SECTOR_FROM_COORD(YMax), NUM_SECTORS_Y - 1);

                    CWorld::AdvanceCurrentScanCode();

                    CStoredShadow* pShadow = &asShadowsStored[RenderShadowNum];

                    for (int32 LoopY = nBottom; LoopY <= nTop; LoopY++)
                    {
                        for (int32 LoopX = nLeft; LoopX <= nRight; LoopX++)
                        {
                            CSector& sector = CWorld::GetSector(LoopX, LoopY);
                            if (pShadow->pRealTimeShadow)
                            {
                                CastRealTimeShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax, YMax, &ShadowPos, pShadow->ForwardX, pShadow->ForwardY,
                                                             pShadow->SideX, pShadow->SideY, pShadow->Brightness, pShadow->Red, pShadow->Green, pShadow->Blue, pShadow->ShadowDepth,
                                                             pShadow->TextureScale, NULL, pShadow->pRealTimeShadow, &lightingMult);
                            }
                            else if (pShadow->bIsPlayer)
                            {
                                CastPlayerShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax, YMax, &ShadowPos, pShadow->ForwardX, pShadow->ForwardY,
                                                           pShadow->SideX, pShadow->SideY, pShadow->Brightness, pShadow->Red, pShadow->Green, pShadow->Blue, pShadow->ShadowDepth,
                                                           pShadow->TextureScale, NULL, &lightingMult, asShadowsStored[ShadowNum].Type);
                            }
                            else
                            {
                                CastShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax, YMax, &ShadowPos, pShadow->ForwardX, pShadow->ForwardY, pShadow->SideX,
                                                     pShadow->SideY, pShadow->Brightness, pShadow->Red, pShadow->Green, pShadow->Blue, pShadow->ShadowDepth, pShadow->TextureScale,
                                                     NULL, &lightingMult, asShadowsStored[ShadowNum].Type);
                            }
                        }
                    }
                    asShadowsStored[RenderShadowNum].bRendered = true;
                }
            }
        }

        if (asShadowsStored[ShadowNum].OnWater)
        {
            float WaterZ, BigWaves, SmallWaves;
            if (CWaterLevel::GetWaterLevelNoWaves(ShadowPos.x, ShadowPos.y, ShadowPos.z, &WaterZ, &BigWaves, &SmallWaves) && WaterZ < asShadowsStored[ShadowNum].Coors.z)
            {
                MaxDeltaX = CMaths::Abs(asShadowsStored[ShadowNum].ForwardX) + CMaths::Abs(asShadowsStored[ShadowNum].SideX);
                MaxDeltaY = CMaths::Abs(asShadowsStored[ShadowNum].ForwardY) + CMaths::Abs(asShadowsStored[ShadowNum].SideY);

                int32 MinX = (int32)CMaths::Floor((asShadowsStored[ShadowNum].Coors.x - MaxDeltaX) * 0.5f) * 2;
                int32 MinY = (int32)CMaths::Floor((asShadowsStored[ShadowNum].Coors.y - MaxDeltaY) * 0.5f) * 2;
                int32 MaxX = (int32)CMaths::Ceil((asShadowsStored[ShadowNum].Coors.x + MaxDeltaX) * 0.5f) * 2;
                int32 MaxY = (int32)CMaths::Ceil((asShadowsStored[ShadowNum].Coors.y + MaxDeltaY) * 0.5f) * 2;

                float ForwardSqr =
                    asShadowsStored[ShadowNum].ForwardX * asShadowsStored[ShadowNum].ForwardX + asShadowsStored[ShadowNum].ForwardY * asShadowsStored[ShadowNum].ForwardY;
                float SideSqr = asShadowsStored[ShadowNum].SideX * asShadowsStored[ShadowNum].SideX + asShadowsStored[ShadowNum].SideY * asShadowsStored[ShadowNum].SideY;

                const SShadowPolys::SBatch& batch = s_StoredShadowPolys.Batches.back();
                s_StoredShadowPolys.StartBatch(batch.Type, batch.pTex);

                for (int32 X = MinX; X <= MaxX; X += 2)
                {
                    for (int32 Y = MinY; Y <= MaxY; Y += 2)
                    {
                        uint16* pIndex;
                        rw::RWDEVICE::Im3DVertex* pVertex;
                        s_StoredShadowPolys.StartStoring(6, 4, &pIndex, &pVertex);

                        float Z;
                        Z = WaterZ;
                        CWaterLevel::AddWaveToResult(X, Y, &Z, BigWaves, SmallWaves);
                        WATER_SHADOW_VERTEX(0, X, Y);
                        Z = WaterZ;
                        CWaterLevel::AddWaveToResult(X + 2, Y, &Z, BigWaves, SmallWaves);
                        WATER_SHADOW_VERTEX(1, X + 2, Y);
                        Z = WaterZ;
                        CWaterLevel::AddWaveToResult(X, Y + 2, &Z, BigWaves, SmallWaves);
                        WATER_SHADOW_VERTEX(2, X, Y + 2);
                        Z = WaterZ;
                        CWaterLevel::AddWaveToResult(X + 2, Y + 2, &Z, BigWaves, SmallWaves);
                        WATER_SHADOW_VERTEX(3, X + 2, Y + 2);

                        pIndex[0] = 0;
                        pIndex[1] = 1;
                        pIndex[2] = 2;
                        pIndex[3] = 1;
                        pIndex[4] = 3;
                        pIndex[5] = 2;

                        s_StoredShadowPolys.StopStoring(6, 4);
                    }
                }
            }
        }
    }

    ShadowsStoredToBeRendered = 0;
}

#undef WATER_SHADOW_VERTEX

void CShadows::RenderStoredShadows()
{
    CRenderZone zone("CShadows::RenderStoredShadows");
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::CLAMP);
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    rw::SetRenderState(rw::ALPHATESTREF, 0);
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);

    s_StoredShadowPolys.Render();

    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::TEXTUREADDRESS, rw::Texture::WRAP);
    rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
}

void CShadows::PutStaticShadows()
{
    ZoneScopedN("CShadows::PutStaticShadows");
    s_StaticShadowPolys.Clear();

    for (int32 ShadowNum = 0; ShadowNum < MAX_STATIC_SHADOWS; ShadowNum++)
        aStaticShadows[ShadowNum].bRendered = false;

    for (int32 ShadowNum = 0; ShadowNum < MAX_STATIC_SHADOWS; ShadowNum++)
    {
        if (!aStaticShadows[ShadowNum].pFirstBunch || aStaticShadows[ShadowNum].bRendered)
            continue;

        s_StaticShadowPolys.StartBatch(aStaticShadows[ShadowNum].Type, aStaticShadows[ShadowNum].pTex);

        for (int32 RenderShadowNum = ShadowNum; RenderShadowNum < MAX_STATIC_SHADOWS; RenderShadowNum++)
        {
            if (!aStaticShadows[RenderShadowNum].pFirstBunch || aStaticShadows[ShadowNum].Type != aStaticShadows[RenderShadowNum].Type ||
                aStaticShadows[ShadowNum].pTex != aStaticShadows[RenderShadowNum].pTex)
                continue;

            for (CPolyBunch* pCurrentBunch = aStaticShadows[RenderShadowNum].pFirstBunch; pCurrentBunch; pCurrentBunch = pCurrentBunch->pNext)
            {
                uint8 colR, colG, colB;
                AffectColourWithLighting(aStaticShadows[RenderShadowNum].Type, aStaticShadows[RenderShadowNum].lightingMult, aStaticShadows[RenderShadowNum].Red,
                                         aStaticShadows[RenderShadowNum].Green, aStaticShadows[RenderShadowNum].Blue, &colR, &colG, &colB);

                rw::RWDEVICE::Im3DVertex* pVertices;
                uint16* pIndices;
                s_StaticShadowPolys.StartStoring((pCurrentBunch->NumPoints - 2) * 3, pCurrentBunch->NumPoints, &pIndices, &pVertices);
                int32 QuickAlpha = aStaticShadows[RenderShadowNum].Brightness * (1.0f - g_view.weather.Foggyness * 0.5f);

                for (int32 C = 0; C < pCurrentBunch->NumPoints; C++)
                {
                    pVertices[C].setColor(colR, colG, colB, QuickAlpha);
                    pVertices[C].setU(pCurrentBunch->nTextureX[C] * 0.005f);
                    pVertices[C].setV(pCurrentBunch->nTextureY[C] * 0.005f);
                    pVertices[C].setX(pCurrentBunch->Coors[C].x);
                    pVertices[C].setY(pCurrentBunch->Coors[C].y);
                    pVertices[C].setZ(pCurrentBunch->Coors[C].z + 0.06f);
                }
                for (int32 C = 0; C < (pCurrentBunch->NumPoints - 2) * 3; C++)
                    pIndices[C] = ShadowIndexList[C];

                s_StaticShadowPolys.StopStoring((pCurrentBunch->NumPoints - 2) * 3, pCurrentBunch->NumPoints);
            }
            aStaticShadows[RenderShadowNum].bRendered = true;
        }
    }
}

void CShadows::RenderStaticShadows()
{
    CRenderZone zone("CShadows::RenderStaticShadows");
    rw::SetRenderState(rw::ZWRITEENABLE, FALSE);
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::VERTEXALPHA, TRUE);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    rw::SetRenderState(rw::ALPHATESTREF, 0);
    rw::SetRenderState(rw::TEXTUREFILTER, rw::Texture::LINEAR);

    s_StaticShadowPolys.Render();

    rw::SetRenderState(rw::VERTEXALPHA, FALSE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
}

void CShadows::BeforeRender()
{
    ZoneScopedN("CShadows::BeforeRender");
    UpdateStaticShadows();
    PutStaticShadows();
    CastStoredShadows();
}

void CShadows::GeneratePolysForStaticShadow(int16 ShadowNum)
{
    CVector ShadowPos;
    float MaxDeltaX, MaxDeltaY;
    int32 nLeft, nRight, nTop, nBottom, LoopX, LoopY;
    float XMin, XMax, YMin, YMax;

    MaxDeltaX = CMaths::Abs(aStaticShadows[ShadowNum].ForwardX) + CMaths::Abs(aStaticShadows[ShadowNum].SideX);
    MaxDeltaY = CMaths::Abs(aStaticShadows[ShadowNum].ForwardY) + CMaths::Abs(aStaticShadows[ShadowNum].SideY);

    ShadowPos = aStaticShadows[ShadowNum].Coors;

    XMin = ShadowPos.x - MaxDeltaX;
    XMax = ShadowPos.x + MaxDeltaX;
    YMin = ShadowPos.y - MaxDeltaY;
    YMax = ShadowPos.y + MaxDeltaY;

    nLeft = MAX((int32)SECTOR_FROM_COORD(XMin), 0);
    nBottom = MAX((int32)SECTOR_FROM_COORD(YMin), 0);
    nRight = MIN((int32)SECTOR_FROM_COORD(XMax), NUM_SECTORS_X - 1);
    nTop = MIN((int32)SECTOR_FROM_COORD(YMax), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CSector& sector = CWorld::GetSector(LoopX, LoopY);
            CastShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax, YMax, &ShadowPos, aStaticShadows[ShadowNum].ForwardX, aStaticShadows[ShadowNum].ForwardY,
                                 aStaticShadows[ShadowNum].SideX, aStaticShadows[ShadowNum].SideY, 0, 0, 0, 0, aStaticShadows[ShadowNum].ShadowDepth,
                                 aStaticShadows[ShadowNum].TextureScale, &aStaticShadows[ShadowNum].pFirstBunch, &aStaticShadows[ShadowNum].lightingMult, 0);
        }
    }
}

void CShadows::CastShadowSectorList(CPtrList& list, float XMin, float YMin, float XMax, float YMax, CVector* pShadowPos, float ForwardX, float ForwardY, float SideX, float SideY,
                                    int16 Brightness, uint8 Red, uint8 Green, uint8 Blue, float ShadowDepth, float TextureScale, CPolyBunch** ppBunch, uint8* lightingMult,
                                    int32 ShadowType)
{
    CPtrNode* pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (pEntity->GetUsesCollision() && !pEntity->m_nFlags.bDontCastShadowsOn && pEntity->IsInCurrentArea() && pEntity->GetMatrix().GetUp().z > 0.97f)
            {
                CRect boundRect = pEntity->GetBoundRect();
                if (XMin < boundRect.right && XMax > boundRect.left && YMin < boundRect.top && YMax > boundRect.bottom)
                {
                    if (pShadowPos->z - ShadowDepth < pEntity->GetPosition().z + CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z &&
                        pEntity->GetPosition().z + CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMin().z < pShadowPos->z)
                    {
                        CastShadowEntityXY(pEntity, XMin, YMin, XMax, YMax, pShadowPos, ForwardX, ForwardY, SideX, SideY, Brightness, Red, Green, Blue, ShadowDepth, TextureScale,
                                           ppBunch, lightingMult, ShadowType);
                    }
                }
            }
        }
    }
}

void CShadows::CastPlayerShadowSectorList(CPtrList& list, float XMin, float YMin, float XMax, float YMax, CVector* pShadowPos, float ForwardX, float ForwardY, float SideX,
                                          float SideY, int16 Brightness, uint8 Red, uint8 Green, uint8 Blue, float ShadowDepth, float TextureScale, CPolyBunch** ppBunch,
                                          uint8* lightingMult, int32 ShadowType)
{
    CPtrNode* pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (pEntity->GetUsesCollision() && pEntity->IsInCurrentArea() && pEntity->GetMatrix().GetUp().z > 0.97f)
            {
                CRect boundRect = pEntity->GetBoundRect();
                if (XMin < boundRect.right && XMax > boundRect.left && YMin < boundRect.top && YMax > boundRect.bottom)
                {
                    if (pShadowPos->z - ShadowDepth < pEntity->GetPosition().z + CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z &&
                        pEntity->GetPosition().z + CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMin().z < pShadowPos->z)
                    {
                        CastShadowEntityXY(pEntity, XMin, YMin, XMax, YMax, pShadowPos, ForwardX, ForwardY, SideX, SideY, Brightness, Red, Green, Blue, ShadowDepth, TextureScale,
                                           ppBunch, lightingMult, ShadowType);
                    }
                }
            }
        }
    }
}

void CShadows::CastRealTimeShadowSectorList(CPtrList& list, float XMin, float YMin, float XMax, float YMax, CVector* pShadowPos, float ForwardX, float ForwardY, float SideX,
                                            float SideY, int16 Brightness, uint8 Red, uint8 Green, uint8 Blue, float ShadowDepth, float TextureScale, CPolyBunch** ppBunch,
                                            CRealTimeShadow* pRealTimeShadow, uint8* lightingMult)
{
    CPtrNode* pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity* pEntity = (CEntity*)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            // on every model, as the player's simple shadow: a flagged floor had none under the detailed ones
            if (pEntity->GetUsesCollision() && pEntity->IsInCurrentArea())
            {
                CRect boundRect = pEntity->GetBoundRect();
                if (XMin < boundRect.right && XMax > boundRect.left && YMin < boundRect.top && YMax > boundRect.bottom)
                {
                    if (pShadowPos->z - ShadowDepth < pEntity->GetPosition().z + CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z &&
                        pEntity->GetPosition().z + CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMin().z < pShadowPos->z)
                    {
                        CastShadowEntityXYZ(pEntity, pShadowPos, ForwardX, ForwardY, SideX, SideY, Brightness, Red, Green, Blue, ShadowDepth, TextureScale, ppBunch,
                                            pRealTimeShadow, lightingMult);
                    }
                }
            }
        }
    }
}

void CShadows::CastShadowEntityXY(CEntity* pEntity, float XMin, float YMin, float XMax, float YMax, CVector* pShadowPos, float ForwardX, float ForwardY, float SideX, float SideY,
                                  int16 Brightness, uint8 Red, uint8 Green, uint8 Blue, float ShadowDepth, float TextureScale, CPolyBunch** ppBunch, uint8* lightingMult,
                                  int32 ShadowType)
{
    static CVector List[2][10];
    static CVector Texture[2][10];
    static CVector Points[4];
    CVector *pToList, *pFromList, *pToTexture, *pFromTexture;
    CVector Vtx1, Vtx2, Vtx3;
    int32 i, PointsOnToList, PointsOnFromList;
    float DeltaX, DeltaY, Distance, OldDistance, Interp;
    int16 InOrOut, ToList, FromList;
    enum
    {
        INOROUT_FIRST,            // the polygon's first point
        INOROUT_IN,
        INOROUT_OUT,
    };

    CColModel* pColModel = &CModelInfo::GetColModel(pEntity->GetModelIndex());
    CCollisionData* pColData = pColModel->GetCollisionData();
    if (!pColData || pColData->m_nNoOfTriangles == 0)
        return;

    CCollision::CalculateTrianglePlanes(pColModel);

    const float ForwardTX = ForwardX * pEntity->GetMatrix().GetRight().x + ForwardY * pEntity->GetMatrix().GetRight().y;
    const float ForwardTY = ForwardX * pEntity->GetMatrix().GetForward().x + ForwardY * pEntity->GetMatrix().GetForward().y;
    const float SideTX = SideX * pEntity->GetMatrix().GetRight().x + SideY * pEntity->GetMatrix().GetRight().y;
    const float SideTY = SideX * pEntity->GetMatrix().GetForward().x + SideY * pEntity->GetMatrix().GetForward().y;
    const float BaseX = pShadowPos->x - pEntity->GetPosition().x;
    const float BaseY = pShadowPos->y - pEntity->GetPosition().y;
    const float BaseTX = BaseX * pEntity->GetMatrix().GetRight().x + BaseY * pEntity->GetMatrix().GetRight().y;
    const float BaseTY = BaseX * pEntity->GetMatrix().GetForward().x + BaseY * pEntity->GetMatrix().GetForward().y;

    Points[0].x = BaseTX + ForwardTX - SideTX;
    Points[0].y = BaseTY + ForwardTY - SideTY;
    Points[1].x = BaseTX + ForwardTX + SideTX;
    Points[1].y = BaseTY + ForwardTY + SideTY;
    Points[2].x = BaseTX - ForwardTX + SideTX;
    Points[2].y = BaseTY - ForwardTY + SideTY;
    Points[3].x = BaseTX - ForwardTX - SideTX;
    Points[3].y = BaseTY - ForwardTY - SideTY;

    const float ShadowZXFormed = pShadowPos->z - pEntity->GetPosition().z;

    float MinTX, MaxTX, MinTY, MaxTY;

    MinTX = CMaths::Min(CMaths::Min(Points[0].x, Points[1].x), CMaths::Min(Points[2].x, Points[3].x));
    MaxTX = CMaths::Max(CMaths::Max(Points[0].x, Points[1].x), CMaths::Max(Points[2].x, Points[3].x));
    MinTY = CMaths::Min(CMaths::Min(Points[0].y, Points[1].y), CMaths::Min(Points[2].y, Points[3].y));
    MaxTY = CMaths::Max(CMaths::Max(Points[0].y, Points[1].y), CMaths::Max(Points[2].y, Points[3].y));

    int32 NumSect = pColData->m_useColModelSections ? pColData->GetNoOfColModelSections() : 1;

    for (i = 0; i < NumSect; i++)
    {
        bool bDoThisSegment = true;
        int32 StartTri = 0, EndTri = 0;
        if (pColData->m_useColModelSections)
        {
            const CColModelSection& section = pColData->GetColModelSection(i);
            if (MaxTX > section.bb.m_vecMin.x && MinTX < section.bb.m_vecMax.x && MaxTY > section.bb.m_vecMin.y && MinTY < section.bb.m_vecMax.y)
            {
                StartTri = section.startIndex;
                EndTri = section.endIndex + 1;
            }
            else
                bDoThisSegment = false;
        }
        else
        {
            StartTri = 0;
            EndTri = pColData->m_nNoOfTriangles;
        }

        if (bDoThisSegment)
        {
            for (int32 Tri = StartTri; Tri < EndTri; Tri++)
            {
                if (CMaths::Abs(pColData->m_pTrianglePlaneArray[Tri].GetNormalZ()) > 0.1f)
                {
                    CColTriangle& tri = pColData->m_pTriangleArray[Tri];
                    pColData->GetTrianglePoint(Vtx1, tri.m_nIndex1);
                    pColData->GetTrianglePoint(Vtx2, tri.m_nIndex2);
                    pColData->GetTrianglePoint(Vtx3, tri.m_nIndex3);

                    if (Vtx1.x > MinTX || Vtx2.x > MinTX || Vtx3.x > MinTX)
                        if (Vtx1.x < MaxTX || Vtx2.x < MaxTX || Vtx3.x < MaxTX)
                            if (Vtx1.y > MinTY || Vtx2.y > MinTY || Vtx3.y > MinTY)
                                if (Vtx1.y < MaxTY || Vtx2.y < MaxTY || Vtx3.y < MaxTY)
                                    if (Vtx1.z < ShadowZXFormed || Vtx2.z < ShadowZXFormed || Vtx3.z < ShadowZXFormed)
                                        if (Vtx1.z > (ShadowZXFormed - ShadowDepth) || Vtx2.z > (ShadowZXFormed - ShadowDepth) || Vtx3.z > (ShadowZXFormed - ShadowDepth))
                                        {
                                            List[0][0].x = Points[0].x;
                                            List[0][0].y = Points[0].y;
                                            List[0][1].x = Points[1].x;
                                            List[0][1].y = Points[1].y;
                                            List[0][2].x = Points[2].x;
                                            List[0][2].y = Points[2].y;
                                            List[0][3].x = Points[3].x;
                                            List[0][3].y = Points[3].y;
                                            Texture[0][0].x = 0.0f;
                                            Texture[0][0].y = 0.0f;
                                            Texture[0][1].x = 1.0f;
                                            Texture[0][1].y = 0.0f;
                                            Texture[0][2].x = 1.0f;
                                            Texture[0][2].y = 1.0f;
                                            Texture[0][3].x = 0.0f;
                                            Texture[0][3].y = 1.0f;

                                            PointsOnToList = 0;
                                            InOrOut = INOROUT_FIRST;
                                            PointsOnFromList = 4;
                                            ToList = 1;
                                            FromList = 0;

                                            pToList = List[ToList];
                                            pFromList = List[FromList];
                                            pToTexture = Texture[ToList];
                                            pFromTexture = Texture[FromList];

                                            for (int32 Point = 0; Point < PointsOnFromList; Point++)
                                            {
                                                DeltaX = Vtx2.x - Vtx1.x;
                                                DeltaY = Vtx2.y - Vtx1.y;
                                                Distance = (pFromList[Point].x - Vtx1.x) * DeltaY - (pFromList[Point].y - Vtx1.y) * DeltaX;
                                                if (Distance > 0.0f)
                                                {
                                                    switch (InOrOut)
                                                    {
                                                        case INOROUT_FIRST:
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                            pToList[PointsOnToList].x = pFromList[Point].x;
                                                            pToList[PointsOnToList++].y = pFromList[Point].y;
                                                            break;
                                                        case INOROUT_IN:
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                            pToList[PointsOnToList].x = pFromList[Point].x;
                                                            pToList[PointsOnToList++].y = pFromList[Point].y;
                                                            break;
                                                        case INOROUT_OUT:
                                                            OldDistance = (pFromList[Point - 1].x - Vtx1.x) * DeltaY - (pFromList[Point - 1].y - Vtx1.y) * DeltaX;
                                                            Interp = CMaths::Abs(OldDistance) / (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x * Interp + pFromTexture[Point - 1].x * (1.0f - Interp);
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y * Interp + pFromTexture[Point - 1].y * (1.0f - Interp);
                                                            pToList[PointsOnToList].x = pFromList[Point].x * Interp + pFromList[Point - 1].x * (1.0f - Interp);
                                                            pToList[PointsOnToList++].y = pFromList[Point].y * Interp + pFromList[Point - 1].y * (1.0f - Interp);
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                            pToList[PointsOnToList].x = pFromList[Point].x;
                                                            pToList[PointsOnToList++].y = pFromList[Point].y;
                                                            break;
                                                    }
                                                    InOrOut = INOROUT_IN;
                                                }
                                                else
                                                {
                                                    switch (InOrOut)
                                                    {
                                                        case INOROUT_IN:
                                                            OldDistance = (pFromList[Point - 1].x - Vtx1.x) * DeltaY - (pFromList[Point - 1].y - Vtx1.y) * DeltaX;
                                                            Interp = CMaths::Abs(OldDistance) / (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x * Interp + pFromTexture[Point - 1].x * (1.0f - Interp);
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y * Interp + pFromTexture[Point - 1].y * (1.0f - Interp);
                                                            pToList[PointsOnToList].x = pFromList[Point].x * Interp + pFromList[Point - 1].x * (1.0f - Interp);
                                                            pToList[PointsOnToList++].y = pFromList[Point].y * Interp + pFromList[Point - 1].y * (1.0f - Interp);
                                                            break;
                                                    }
                                                    InOrOut = INOROUT_OUT;
                                                }
                                            }
                                            Distance = ((pFromList[0].x - Vtx1.x) * DeltaY) - (pFromList[0].y - Vtx1.y) * DeltaX;
                                            if ((Distance > 0.0f && InOrOut == INOROUT_OUT) || (Distance <= 0.0f && InOrOut == INOROUT_IN))
                                            {
                                                OldDistance = (pFromList[PointsOnFromList - 1].x - Vtx1.x) * DeltaY - (pFromList[PointsOnFromList - 1].y - Vtx1.y) * DeltaX;
                                                Interp = CMaths::Abs(OldDistance) / (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                pToTexture[PointsOnToList].x = pFromTexture[0].x * Interp + pFromTexture[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToTexture[PointsOnToList].y = pFromTexture[0].y * Interp + pFromTexture[PointsOnFromList - 1].y * (1.0f - Interp);
                                                pToList[PointsOnToList].x = pFromList[0].x * Interp + pFromList[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToList[PointsOnToList++].y = pFromList[0].y * Interp + pFromList[PointsOnFromList - 1].y * (1.0f - Interp);
                                            }

                                            PointsOnFromList = PointsOnToList;
                                            FromList = ToList;
                                            ToList = 1 - ToList;
                                            pFromList = List[FromList];
                                            pToList = List[ToList];
                                            pFromTexture = Texture[FromList];
                                            pToTexture = Texture[ToList];

                                            PointsOnToList = 0;
                                            InOrOut = INOROUT_FIRST;
                                            for (int32 Point = 0; Point < PointsOnFromList; Point++)
                                            {
                                                DeltaX = Vtx3.x - Vtx2.x;
                                                DeltaY = Vtx3.y - Vtx2.y;
                                                Distance = (pFromList[Point].x - Vtx2.x) * DeltaY - (pFromList[Point].y - Vtx2.y) * DeltaX;
                                                if (Distance > 0.0f)
                                                {
                                                    switch (InOrOut)
                                                    {
                                                        case INOROUT_FIRST:
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                            pToList[PointsOnToList].x = pFromList[Point].x;
                                                            pToList[PointsOnToList++].y = pFromList[Point].y;
                                                            break;
                                                        case INOROUT_IN:
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                            pToList[PointsOnToList].x = pFromList[Point].x;
                                                            pToList[PointsOnToList++].y = pFromList[Point].y;
                                                            break;
                                                        case INOROUT_OUT:
                                                            OldDistance = (pFromList[Point - 1].x - Vtx2.x) * DeltaY - (pFromList[Point - 1].y - Vtx2.y) * DeltaX;
                                                            Interp = CMaths::Abs(OldDistance) / (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x * Interp + pFromTexture[Point - 1].x * (1.0f - Interp);
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y * Interp + pFromTexture[Point - 1].y * (1.0f - Interp);
                                                            pToList[PointsOnToList].x = pFromList[Point].x * Interp + pFromList[Point - 1].x * (1.0f - Interp);
                                                            pToList[PointsOnToList++].y = pFromList[Point].y * Interp + pFromList[Point - 1].y * (1.0f - Interp);
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                            pToList[PointsOnToList].x = pFromList[Point].x;
                                                            pToList[PointsOnToList++].y = pFromList[Point].y;
                                                            break;
                                                    }
                                                    InOrOut = INOROUT_IN;
                                                }
                                                else
                                                {
                                                    switch (InOrOut)
                                                    {
                                                        case INOROUT_IN:
                                                            OldDistance = (pFromList[Point - 1].x - Vtx2.x) * DeltaY - (pFromList[Point - 1].y - Vtx2.y) * DeltaX;
                                                            Interp = CMaths::Abs(OldDistance) / (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x * Interp + pFromTexture[Point - 1].x * (1.0f - Interp);
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y * Interp + pFromTexture[Point - 1].y * (1.0f - Interp);
                                                            pToList[PointsOnToList].x = pFromList[Point].x * Interp + pFromList[Point - 1].x * (1.0f - Interp);
                                                            pToList[PointsOnToList++].y = pFromList[Point].y * Interp + pFromList[Point - 1].y * (1.0f - Interp);
                                                            break;
                                                    }
                                                    InOrOut = INOROUT_OUT;
                                                }
                                            }
                                            Distance = ((pFromList[0].x - Vtx2.x) * DeltaY) - (pFromList[0].y - Vtx2.y) * DeltaX;
                                            if ((Distance > 0.0f && InOrOut == INOROUT_OUT) || (Distance <= 0.0f && InOrOut == INOROUT_IN))
                                            {
                                                OldDistance = (pFromList[PointsOnFromList - 1].x - Vtx2.x) * DeltaY - (pFromList[PointsOnFromList - 1].y - Vtx2.y) * DeltaX;
                                                Interp = CMaths::Abs(OldDistance) / (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                pToTexture[PointsOnToList].x = pFromTexture[0].x * Interp + pFromTexture[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToTexture[PointsOnToList].y = pFromTexture[0].y * Interp + pFromTexture[PointsOnFromList - 1].y * (1.0f - Interp);
                                                pToList[PointsOnToList].x = (pFromList[0].x * Interp) + pFromList[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToList[PointsOnToList++].y = pFromList[0].y * Interp + (pFromList[PointsOnFromList - 1].y * (1.0f - Interp));
                                            }

                                            PointsOnFromList = PointsOnToList;
                                            FromList = ToList;
                                            ToList = 1 - ToList;
                                            pFromList = List[FromList];
                                            pToList = List[ToList];
                                            pFromTexture = Texture[FromList];
                                            pToTexture = Texture[ToList];

                                            PointsOnToList = 0;
                                            InOrOut = INOROUT_FIRST;
                                            for (int32 Point = 0; Point < PointsOnFromList; Point++)
                                            {
                                                DeltaX = Vtx1.x - Vtx3.x;
                                                DeltaY = Vtx1.y - Vtx3.y;
                                                Distance = (pFromList[Point].x - Vtx3.x) * DeltaY - (pFromList[Point].y - Vtx3.y) * DeltaX;
                                                if (Distance > 0.0f)
                                                {
                                                    switch (InOrOut)
                                                    {
                                                        case INOROUT_FIRST:
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                            pToList[PointsOnToList].x = pFromList[Point].x;
                                                            pToList[PointsOnToList++].y = pFromList[Point].y;
                                                            break;
                                                        case INOROUT_IN:
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                            pToList[PointsOnToList].x = pFromList[Point].x;
                                                            pToList[PointsOnToList++].y = pFromList[Point].y;
                                                            break;
                                                        case INOROUT_OUT:
                                                            OldDistance = (pFromList[Point - 1].x - Vtx3.x) * DeltaY - (pFromList[Point - 1].y - Vtx3.y) * DeltaX;
                                                            Interp = CMaths::Abs(OldDistance) / (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x * Interp + pFromTexture[Point - 1].x * (1.0f - Interp);
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y * Interp + pFromTexture[Point - 1].y * (1.0f - Interp);
                                                            pToList[PointsOnToList].x = pFromList[Point].x * Interp + pFromList[Point - 1].x * (1.0f - Interp);
                                                            pToList[PointsOnToList++].y = pFromList[Point].y * Interp + pFromList[Point - 1].y * (1.0f - Interp);
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                            pToList[PointsOnToList].x = pFromList[Point].x;
                                                            pToList[PointsOnToList++].y = pFromList[Point].y;
                                                            break;
                                                    }
                                                    InOrOut = INOROUT_IN;
                                                }
                                                else
                                                {
                                                    switch (InOrOut)
                                                    {
                                                        case INOROUT_IN:
                                                            OldDistance = (pFromList[Point - 1].x - Vtx3.x) * DeltaY - (pFromList[Point - 1].y - Vtx3.y) * DeltaX;
                                                            Interp = CMaths::Abs(OldDistance) / (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                            pToTexture[PointsOnToList].x = pFromTexture[Point].x * Interp + pFromTexture[Point - 1].x * (1.0f - Interp);
                                                            pToTexture[PointsOnToList].y = pFromTexture[Point].y * Interp + pFromTexture[Point - 1].y * (1.0f - Interp);
                                                            pToList[PointsOnToList].x = pFromList[Point].x * Interp + pFromList[Point - 1].x * (1.0f - Interp);
                                                            pToList[PointsOnToList++].y = pFromList[Point].y * Interp + pFromList[Point - 1].y * (1.0f - Interp);
                                                            break;
                                                    }
                                                    InOrOut = INOROUT_OUT;
                                                }
                                            }
                                            Distance = (pFromList[0].x - Vtx3.x) * DeltaY - (pFromList[0].y - Vtx3.y) * DeltaX;
                                            if ((Distance > 0.0f && InOrOut == INOROUT_OUT) || (Distance <= 0.0f && InOrOut == INOROUT_IN))
                                            {
                                                OldDistance = (pFromList[PointsOnFromList - 1].x - Vtx3.x) * DeltaY - (pFromList[PointsOnFromList - 1].y - Vtx3.y) * DeltaX;
                                                Interp = CMaths::Abs(OldDistance) / (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                pToTexture[PointsOnToList].x = pFromTexture[0].x * Interp + pFromTexture[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToTexture[PointsOnToList].y = pFromTexture[0].y * Interp + pFromTexture[PointsOnFromList - 1].y * (1.0f - Interp);
                                                pToList[PointsOnToList].x = pFromList[0].x * Interp + pFromList[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToList[PointsOnToList++].y = pFromList[0].y * Interp + pFromList[PointsOnFromList - 1].y * (1.0f - Interp);
                                            }

                                            if (PointsOnToList >= 3)
                                            {
                                                CVector normal;
                                                pColData->m_pTrianglePlaneArray[Tri].GetNormal(normal);
                                                const float NormOffSet = DotProduct(normal, Vtx1);
                                                for (int32 C = 0; C < PointsOnToList; C++)
                                                    pToList[C].z = (-(((pToList[C].x * normal.x) + (pToList[C].y * normal.y)) - NormOffSet) / normal.z);

                                                // silentpatch: full transform, the up axis of tilted objects was ignored
                                                for (int32 C = 0; C < PointsOnToList; C++)
                                                    pToList[C] = pEntity->GetMatrix() * pToList[C];

                                                *lightingMult = pColData->m_pTriangleArray[Tri].m_nLighting;

                                                if (ppBunch)
                                                {
                                                    if (pEmptyBunchList)
                                                    {
                                                        CPolyBunch* pOurBunch = pEmptyBunchList;
                                                        pEmptyBunchList = pEmptyBunchList->pNext;
                                                        pOurBunch->pNext = *ppBunch;
                                                        *ppBunch = pOurBunch;
                                                        pOurBunch->NumPoints = PointsOnToList;
                                                        for (int32 C = 0; C < PointsOnToList; C++)
                                                        {
                                                            pOurBunch->Coors[C] = pToList[C];
                                                            pOurBunch->nTextureX[C] = pToTexture[C].x * 200.0f;
                                                            pOurBunch->nTextureY[C] = pToTexture[C].y * 200.0f;
                                                        }
                                                    }
                                                }
                                                else
                                                {
                                                    rw::RWDEVICE::Im3DVertex* pVertices;
                                                    uint16* pIndices;
                                                    s_StoredShadowPolys.StartStoring((PointsOnToList - 2) * 3, PointsOnToList, &pIndices, &pVertices);
                                                    uint8 colR, colG, colB;
                                                    AffectColourWithLighting(ShadowType, *lightingMult, Red, Green, Blue, &colR, &colG, &colB);
                                                    for (int32 C = 0; C < PointsOnToList; C++)
                                                    {
                                                        pVertices[C].setColor(colR, colG, colB, Brightness);
                                                        pVertices[C].setU(pToTexture[C].x * TextureScale);
                                                        pVertices[C].setV(pToTexture[C].y * TextureScale);
                                                        pVertices[C].setX(pToList[C].x);
                                                        pVertices[C].setY(pToList[C].y);
                                                        pVertices[C].setZ(pToList[C].z + 0.06f);
                                                    }
                                                    for (int32 C = 0; C < (PointsOnToList - 2) * 3; C++)
                                                        pIndices[C] = ShadowIndexList[C];
                                                    s_StoredShadowPolys.StopStoring((PointsOnToList - 2) * 3, PointsOnToList);
                                                }
                                            }
                                        }
                }
            }
        }
    }
}

struct ProjectionParam
{
    rw::V3d at;
    rw::Matrix invShdMatrix;
    uint8 shadowValue;
    rw::bool32 fade;
    rw::Matrix AtomicLTM;
};

// lifts each vertex by 0.06; the triangle isn't pushed out along its normal again before it's projected
static CVector* IntersectEntityRenderTriangleCB(CVector* collTriangle, CVector* collNormal, void* data)
{
    ProjectionParam* param = (ProjectionParam*)data;
    rw::V3d collVerts[3];

    rw::V3d::transformPoints(collVerts, collTriangle, 3, &param->AtomicLTM);

    if (DotProduct(*collNormal, CVector(param->at)) > 0.0f)
        return collTriangle;

    rw::V3d vShad[3];
    rw::V3d::transformPoints(vShad, collVerts, 3, &param->invShdMatrix);

    const float ZCLIP = 0.0f;
    if (vShad[0].z < ZCLIP && vShad[1].z < ZCLIP && vShad[2].z < ZCLIP)
        return collTriangle;
    if (vShad[0].x < 0.0f && vShad[1].x < 0.0f && vShad[2].x < 0.0f)
        return collTriangle;
    if (vShad[0].x > 1.0f && vShad[1].x > 1.0f && vShad[2].x > 1.0f)
        return collTriangle;
    if (vShad[0].y < 0.0f && vShad[1].y < 0.0f && vShad[2].y < 0.0f)
        return collTriangle;
    if (vShad[0].y > 1.0f && vShad[1].y > 1.0f && vShad[2].y > 1.0f)
        return collTriangle;

    {
        rw::RWDEVICE::Im3DVertex* pVertices;
        uint16* pIndices;

        s_StoredShadowPolys.StartStoring(3, 3, &pIndices, &pVertices);
        rw::RWDEVICE::Im3DVertex* imv = pVertices;

        imv[0].setX(collVerts[0].x);
        imv[0].setY(collVerts[0].y);
        imv[0].setZ(collVerts[0].z + 0.06f);
        imv[1].setX(collVerts[1].x);
        imv[1].setY(collVerts[1].y);
        imv[1].setZ(collVerts[1].z + 0.06f);
        imv[2].setX(collVerts[2].x);
        imv[2].setY(collVerts[2].y);
        imv[2].setZ(collVerts[2].z + 0.06f);

        imv[0].setU(vShad[0].x);
        imv[1].setU(vShad[1].x);
        imv[2].setU(vShad[2].x);

        imv[0].setV(vShad[0].y);
        imv[1].setV(vShad[1].y);
        imv[2].setV(vShad[2].y);

        if (param->fade)
        {
            float fadeVal = 1.0f - vShad[0].z * vShad[0].z;
            uint8 val = (fadeVal < 0.0f) ? 0 : (uint8)(fadeVal * param->shadowValue);
            imv[0].setColor(val, val, val, val);

            fadeVal = 1.0f - vShad[1].z * vShad[1].z;
            val = (fadeVal < 0.0f) ? 0 : (uint8)(fadeVal * param->shadowValue);
            imv[1].setColor(val, val, val, val);

            fadeVal = 1.0f - vShad[2].z * vShad[2].z;
            val = (fadeVal < 0.0f) ? 0 : (uint8)(fadeVal * param->shadowValue);
            imv[2].setColor(val, val, val, val);
        }
        else
        {
            uint8 val = param->shadowValue;
            imv[0].setColor(val, val, val, val);
            imv[1].setColor(val, val, val, val);
            imv[2].setColor(val, val, val, val);
        }

        pIndices[0] = 0;
        pIndices[1] = 1;
        pIndices[2] = 2;

        s_StoredShadowPolys.StopStoring(3, 3);
    }

    return collTriangle;
}

void CShadows::CastShadowEntityXYZ(CEntity* pEntity, CVector* pShadowPos, float ForwardX, float ForwardY, float SideX, float SideY, int16 Brightness, uint8 Red, uint8 Green,
                                   uint8 Blue, float ShadowDepth, float TextureScale, CPolyBunch** ppBunch, CRealTimeShadow* pRealTimeShadow, uint8* lightingMult)
{
    if (!pRealTimeShadow)
        return;

    CShadowCamera* shadowCamera = pRealTimeShadow->GetShadowCamera();

    CColModel* pColModel = &CModelInfo::GetColModel(pEntity->GetModelIndex());
    CCollisionData* pColData = pColModel->GetCollisionData();

    if (!pColData)
        return;

    CCollision::CalculateTrianglePlanes(pColModel);

    rw::Matrix shadowMatrix = *(&shadowCamera->GetRwCamera()->getFrame()->matrix);

    {
        const rw::V3d Xaxis = {1.0f, 0.0f, 0.0f};
        shadowMatrix.rotate(&Xaxis, -45.0f, rw::COMBINEPRECONCAT);
    }

    ProjectionParam param;

    param.at = shadowMatrix.at;
    pEntity->GetMatrix().CopyToRwMatrix(&param.AtomicLTM);

    rw::Matrix::invert(&param.invShdMatrix, &shadowMatrix);

    const float radius = shadowCamera->GetRwCamera()->viewWindow.x;

    rw::V3d scl;
    scl.x = scl.y = -0.5f / (radius * 0.9f);
    scl.z = 1.0f / (radius * 0.8f);
    param.invShdMatrix.scale(&scl, rw::COMBINEPOSTCONCAT);

    rw::V3d tr;
    tr.x = 0.5f;
    tr.y = 0.0f;
    tr.z = 0.0f;
    param.invShdMatrix.translate(&tr, rw::COMBINEPOSTCONCAT);

    param.fade = FALSE;
    param.shadowValue = Brightness;

    const float MAX_COLL_DIST = 2.0f;

    rw::Matrix LTMmatrix;
    pEntity->GetMatrix().CopyToRwMatrix(&LTMmatrix);
    rw::Matrix invLTMmatrix;
    rw::Matrix::invert(&invLTMmatrix, &LTMmatrix);

    rw::Sphere collSphereObj;
    {
        rw::Sphere* pCollSphereWorld = pRealTimeShadow->GetClumpWorldBoundingSphere();

        CVector center = pCollSphereWorld->center;
        center += CVector(ForwardX * -1.1f, ForwardY * -1.1f, -0.5f);

        rw::V3d::transformPoints(&collSphereObj.center, &center, 1, &invLTMmatrix);
        collSphereObj.radius = MAX_COLL_DIST;
    }

    CColSphere collSphereObj2;
    collSphereObj2.Set(collSphereObj.radius, CVector(collSphereObj.center), 0, 0, 255);

    // optimisation: the tree's triangles near the sphere, in the same order, not all of the model's. their points unpacked
    // only for those the sphere reaches
    static uint16 s_aNearTriangles[32768];
    const CColTriangleBvh* pBvh = pColData->GetTriangleBvh();
    const int32 nTriangles = pBvh ? pBvh->FindNearSphere(collSphereObj2, s_aNearTriangles) : pColData->m_nNoOfTriangles;
    for (int32 k = 0; k < nTriangles; k++)
    {
        const int32 Tri = pBvh ? s_aNearTriangles[k] : k;
        if (CCollision::TestSphereTriangle(collSphereObj2, pColData->m_pTriCompressedVectorArray, pColData->m_pTriangleArray[Tri], pColData->m_pTrianglePlaneArray[Tri]))
        {
            CVector collTriangle[3];
            pColData->GetTrianglePoint(collTriangle[0], pColData->m_pTriangleArray[Tri].m_nIndex1);
            pColData->GetTrianglePoint(collTriangle[1], pColData->m_pTriangleArray[Tri].m_nIndex2);
            pColData->GetTrianglePoint(collTriangle[2], pColData->m_pTriangleArray[Tri].m_nIndex3);

            const float NORMAL_SCALE = 0.028f;
            CVector collNormal;
            collNormal.x = pColData->m_pTrianglePlaneArray[Tri].GetNormalX();
            collNormal.y = pColData->m_pTrianglePlaneArray[Tri].GetNormalY();
            collNormal.z = pColData->m_pTrianglePlaneArray[Tri].GetNormalZ();

            CVector collNormalScaled = collNormal * NORMAL_SCALE;
            collTriangle[0] += collNormalScaled;
            collTriangle[1] += collNormalScaled;
            collTriangle[2] += collNormalScaled;

            if (IntersectEntityRenderTriangleCB(collTriangle, &collNormal, &param) == NULL)
                return;
        }
    }
}

void CShadows::UpdateStaticShadows()
{
    for (int32 C = 0; C < MAX_STATIC_SHADOWS; C++)
    {
        if (aStaticShadows[C].pFirstBunch && !aStaticShadows[C].UpdatedThisFrame &&
            (!aStaticShadows[C].bFromTree || g_view.time > aStaticShadows[C].TimeAdded + TREE_SHADOW_KEEP_TIME))
        {
            aStaticShadows[C].Free();
        }
        aStaticShadows[C].UpdatedThisFrame = false;
    }
}

void CShadows::UpdatePermanentShadows()
{
    ZoneScopedN("CShadows::UpdatePermanentShadows");
    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if (aPermanentShadows[C].Type != SHAD_TYPE_NONE)
        {
            uint32 UnderWay = CTimer::GetTimeInMilliseconds() - aPermanentShadows[C].StartTime;
            if (UnderWay >= aPermanentShadows[C].Duration)
            {
                aPermanentShadows[C].Type = SHAD_TYPE_NONE;
            }
            else if (UnderWay < aPermanentShadows[C].Duration * 3 / 4)
            {
                if (!StoreStaticShadow((uintptr_t)&aPermanentShadows[C], aPermanentShadows[C].Type, aPermanentShadows[C].pTex, &aPermanentShadows[C].Coors,
                                       aPermanentShadows[C].ForwardX, aPermanentShadows[C].ForwardY, aPermanentShadows[C].SideX, aPermanentShadows[C].SideY,
                                       aPermanentShadows[C].Brightness, aPermanentShadows[C].Red, aPermanentShadows[C].Green, aPermanentShadows[C].Blue,
                                       aPermanentShadows[C].ShadowDepth, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f))
                {
                    if (aPermanentShadows[C].Type != SHAD_TYPE_SCRIPT_OIL)
                        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
                }
            }
            else
            {
                const float Mult = 1.0f - (float)(UnderWay - aPermanentShadows[C].Duration * 3 / 4) / (float)(aPermanentShadows[C].Duration / 4);
                if (!StoreStaticShadow((uintptr_t)&aPermanentShadows[C], aPermanentShadows[C].Type, aPermanentShadows[C].pTex, &aPermanentShadows[C].Coors,
                                       aPermanentShadows[C].ForwardX, aPermanentShadows[C].ForwardY, aPermanentShadows[C].SideX, aPermanentShadows[C].SideY,
                                       aPermanentShadows[C].Brightness * Mult, aPermanentShadows[C].Red * Mult, aPermanentShadows[C].Green * Mult, aPermanentShadows[C].Blue * Mult,
                                       aPermanentShadows[C].ShadowDepth, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f))
                {
                    if (aPermanentShadows[C].Type != SHAD_TYPE_SCRIPT_OIL)
                        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
                }
            }
        }
    }

    if ((CTimer::m_FrameCounter & 3) == 0)
    {
        for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        {
            if (aPermanentShadows[C].Type != SHAD_TYPE_OIL_BURNING)
                continue;

            aPermanentShadows[C].Type = SHAD_TYPE_OIL_DONE_BURNING;
            aPermanentShadows[C].StartTime = CTimer::GetTimeInMilliseconds();
            aPermanentShadows[C].Duration = OIL_DONE_BURNING_TIME;

            float ClosestDist = OIL_FIRE_SPREAD_DIST;
            int32 ClosestFire = -1;
            for (int32 OtherFires = 0; OtherFires < MAX_PERMANENT_SHADOWS; OtherFires++)
            {
                if (aPermanentShadows[OtherFires].Type == SHAD_TYPE_OIL || aPermanentShadows[OtherFires].Type == SHAD_TYPE_SCRIPT_OIL)
                {
                    float Dist = (aPermanentShadows[C].Coors - aPermanentShadows[OtherFires].Coors).Magnitude();
                    if (Dist < ClosestDist)
                    {
                        ClosestDist = Dist;
                        ClosestFire = OtherFires;
                    }
                }
            }

            if (ClosestFire >= 0)
            {
                aPermanentShadows[ClosestFire].Type = SHAD_TYPE_OIL_JUST_IGNITED;
                gFireManager.StartFire(aPermanentShadows[ClosestFire].Coors, 1.8f, false, NULL, 2000, 0, true);

                float DirX = aPermanentShadows[ClosestFire].Coors.x - aPermanentShadows[C].Coors.x;
                float DirY = aPermanentShadows[ClosestFire].Coors.y - aPermanentShadows[C].Coors.y;
                ClosestDist = OIL_FIRE_SPREAD_DIST;
                ClosestFire = -1;
                for (int32 OtherFires = 0; OtherFires < MAX_PERMANENT_SHADOWS; OtherFires++)
                {
                    if (aPermanentShadows[OtherFires].Type == SHAD_TYPE_OIL || aPermanentShadows[OtherFires].Type == SHAD_TYPE_SCRIPT_OIL)
                    {
                        float Dist = (aPermanentShadows[C].Coors - aPermanentShadows[OtherFires].Coors).Magnitude();
                        if (Dist < ClosestDist && (aPermanentShadows[OtherFires].Coors.x - aPermanentShadows[C].Coors.x) * DirX +
                                                          (aPermanentShadows[OtherFires].Coors.y - aPermanentShadows[C].Coors.y) * DirY <
                                                      0.0f)
                        {
                            ClosestDist = Dist;
                            ClosestFire = OtherFires;
                        }
                    }
                }

                if (ClosestFire >= 0)
                {
                    aPermanentShadows[ClosestFire].Type = SHAD_TYPE_OIL_JUST_IGNITED;
                    gFireManager.StartFire(aPermanentShadows[ClosestFire].Coors, 1.8f, false, NULL, 2000, 0, true);
                }
            }
        }

        for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        {
            if (aPermanentShadows[C].Type == SHAD_TYPE_OIL_JUST_IGNITED)
                aPermanentShadows[C].Type = SHAD_TYPE_OIL_BURNING;
        }
    }
}

void CShadows::RemoveOilInArea(float MinX, float MaxX, float MinY, float MaxY)
{
    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if ((aPermanentShadows[C].Type == SHAD_TYPE_SCRIPT_OIL || aPermanentShadows[C].Type == SHAD_TYPE_OIL) && aPermanentShadows[C].Coors.x > MinX &&
            aPermanentShadows[C].Coors.x < MaxX && aPermanentShadows[C].Coors.y > MinY && aPermanentShadows[C].Coors.y < MaxY)
        {
            aPermanentShadows[C].Type = SHAD_TYPE_NONE;
        }
    }
}

void CShadows::GunShotSetsOilOnFire(const CVector* pShotStart, const CVector* pShotEnd)
{
    float SmallestDist = 1.0f;
    int32 NearestOilSlick = -1;
    CVector ShotStart = *pShotStart;
    CVector ShotEnd = *pShotEnd;

    ShotStart.z *= 0.27f;
    ShotEnd.z *= 0.27f;

    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if (aPermanentShadows[C].Type == SHAD_TYPE_OIL || aPermanentShadows[C].Type == SHAD_TYPE_SCRIPT_OIL)
        {
            CVector OilCoors = aPermanentShadows[C].Coors;
            OilCoors.z *= 0.27f;
            float Dist = CCollision::DistToLine(&ShotStart, &ShotEnd, &OilCoors);
            if (Dist < SmallestDist)
            {
                SmallestDist = Dist;
                NearestOilSlick = C;
            }
        }
    }

    if (NearestOilSlick >= 0)
    {
        aPermanentShadows[NearestOilSlick].Type = SHAD_TYPE_OIL_BURNING;
        gFireManager.StartFire(aPermanentShadows[NearestOilSlick].Coors, 1.8f, false, NULL, 2000, 0, true);
    }
}

void CStaticShadow::Free()
{
    CPolyBunch *pCurrentBunch, *pOldEmptyBunchList;

    if (pFirstBunch)
    {
        pOldEmptyBunchList = CShadows::pEmptyBunchList;
        CShadows::pEmptyBunchList = pFirstBunch;
        pCurrentBunch = pFirstBunch;
        while (pCurrentBunch->pNext)
            pCurrentBunch = pCurrentBunch->pNext;
        pCurrentBunch->pNext = pOldEmptyBunchList;
    }
    pFirstBunch = NULL;
    ID = 0;
}

void CShadows::CalcPedShadowValues(CVector UnitVecToLight, float* pShadowFrontX, float* pShadowFrontY, float* pShadowSideX, float* pShadowSideY, float* pShadowDisplacementX,
                                   float* pShadowDisplacementY)
{
    *pShadowFrontX = -UnitVecToLight.x;
    *pShadowFrontY = -UnitVecToLight.y;
    const float Length = CMaths::Sqrt(*pShadowFrontX * *pShadowFrontX + *pShadowFrontY * *pShadowFrontY);
    float Mult = (Length + 1.0f) / Length;
    *pShadowFrontX *= Mult;
    *pShadowFrontY *= Mult;
    *pShadowSideX = -UnitVecToLight.y / Length;
    *pShadowSideY = UnitVecToLight.x / Length;
    *pShadowDisplacementX = -UnitVecToLight.x;
    *pShadowDisplacementY = -UnitVecToLight.y;
    const float SHADOW_SCALE_FACTOR = 0.5f;
    *pShadowFrontX *= SHADOW_SCALE_FACTOR;
    *pShadowFrontY *= SHADOW_SCALE_FACTOR;
    *pShadowSideX *= SHADOW_SCALE_FACTOR;
    *pShadowSideY *= SHADOW_SCALE_FACTOR;
    *pShadowDisplacementX *= SHADOW_SCALE_FACTOR;
    *pShadowDisplacementY *= SHADOW_SCALE_FACTOR;
}

void CShadows::RenderExtraPlayerShadows()
{
    ZoneScopedN("CShadows::RenderExtraPlayerShadows");
    // ray traced lights cast the car's real shadow
    if (CTimeCycle::GetLightShadowStrength() == 0 || AreRtLightsEnabled() || CExtraSettings::Get(EXTRA_SETTING_SOFT_SHADOWS) == 0)
        return;

    CVehicle* pVeh = FindPlayerVehicle();
    if (!pVeh || pVeh->GetModelIndex() == MODEL_RCBANDIT || pVeh->GetVehicleAppearance() == APR_BIKE)
        return;
    if (pVeh->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || pVeh->GetBaseVehicleType() == VEHICLE_TYPE_FAKE_PLANE || pVeh->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        return;

    for (int32 Light = 0; Light < CPointLights::NumLights; Light++)
    {
        if (CPointLights::aLights[Light].Type == 0 && CPointLights::aLights[Light].bCastsShadowFromPlayerCarAndPed)
        {
            if (CPointLights::aLights[Light].Red != 0.0f || CPointLights::aLights[Light].Green != 0.0f || CPointLights::aLights[Light].Blue != 0.0f)
            {
                CVector Diff = CPointLights::aLights[Light].Coors - FindPlayerCoors();
                const float Distance = Diff.Magnitude();
                if (Distance < CPointLights::aLights[Light].Range)
                {
                    int16 Darkness;
                    if (Distance < CPointLights::aLights[Light].Range * 0.5f)
                        Darkness = 5 * CTimeCycle::GetLightShadowStrength() / 8;
                    else
                        Darkness =
                            (1.0f - (Distance * 2.0f - CPointLights::aLights[Light].Range) / CPointLights::aLights[Light].Range) * (5 * CTimeCycle::GetLightShadowStrength() / 8);

                    Diff *= 1.0f / Distance;

                    CVector ShadowPos = FindPlayerVehicle()->GetPosition();
                    ShadowPos.x -= Diff.x * 1.2f;
                    ShadowPos.y -= Diff.y * 1.2f;

                    const float ShadowLength = pVeh->GetColModel().GetBoundBoxMax().y - pVeh->GetColModel().GetBoundBoxMin().y;
                    const float ShadowWidth = pVeh->GetColModel().GetBoundBoxMax().x - pVeh->GetColModel().GetBoundBoxMin().x;

                    const float Displace = ShadowLength * 0.5f - pVeh->GetColModel().GetBoundBoxMax().y;
                    ShadowPos.x -= pVeh->GetMatrix().GetForward().x * Displace;
                    ShadowPos.y -= pVeh->GetMatrix().GetForward().y * Displace;

                    if (pVeh->GetMatrix().GetUp().z > 0.0f)
                    {
                        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowCarTex, &ShadowPos, (ShadowLength * 0.5f) * pVeh->GetMatrix().GetForward().x,
                                                (ShadowLength * 0.5f) * pVeh->GetMatrix().GetForward().y, (ShadowWidth * 0.5f) * pVeh->GetMatrix().GetRight().x,
                                                (ShadowWidth * 0.5f) * pVeh->GetMatrix().GetRight().y, Darkness, 0, 0, 0, 4.5f, false, 1.0f, NULL, false);
                    }
                    else
                    {
                        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowCarTex, &ShadowPos, (ShadowLength * 0.5f) * pVeh->GetMatrix().GetForward().x,
                                                (ShadowLength * 0.5f) * pVeh->GetMatrix().GetForward().y, -(ShadowWidth * 0.5f) * pVeh->GetMatrix().GetRight().x,
                                                -(ShadowWidth * 0.5f) * pVeh->GetMatrix().GetRight().y, Darkness, 0, 0, 0, 4.5f, false, 1.0f, NULL, false);
                    }
                }
            }
        }
    }
}

void CShadows::TidyUpShadows()
{
    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
}

void SShadowPolys::Clear()
{
    Batches.clear();
    Vertices.clear();
    Indices.clear();
}

void SShadowPolys::StartBatch(uint8 Type, rw::Texture* pTex)
{
    Batches.push_back({Type, pTex, (int32)Vertices.size(), 0, (int32)Indices.size(), 0});
}

void SShadowPolys::StartStoring(int32 IndicesWeNeed, int32 VerticesWeNeed, uint16** ppIndex, rw::RWDEVICE::Im3DVertex** ppVertex)
{
    const SBatch batch = Batches.back();
    if (IndicesWeNeed + batch.NumIndices >= TEMPBUFFERINDEXSIZE || VerticesWeNeed + batch.NumVertices >= TEMPBUFFERVERTSIZE)
        StartBatch(batch.Type, batch.pTex);
    const size_t nIndices = Indices.size();
    const size_t nVertices = Vertices.size();
    Indices.resize(nIndices + IndicesWeNeed);
    Vertices.resize(nVertices + VerticesWeNeed);
    *ppIndex = &Indices[nIndices];
    *ppVertex = &Vertices[nVertices];
}

void SShadowPolys::StopStoring(int32 IndicesStored, int32 VerticesStored)
{
    SBatch& batch = Batches.back();
    for (size_t C = Indices.size() - IndicesStored; C < Indices.size(); C++)
        Indices[C] += batch.NumVertices;
    batch.NumIndices += IndicesStored;
    batch.NumVertices += VerticesStored;
}

void SShadowPolys::Render()
{
    for (const SBatch& batch : Batches)
    {
        CShadows::SetRenderModeForShadowType(batch.Type);
        rw::SetRenderStatePtr(rw::TEXTURERASTER, batch.pTex->raster);
        if (batch.NumVertices == 0)
            continue;
        rw::im3d::Transform(&Vertices[batch.FirstVertex], batch.NumVertices, NULL, rw::im3d::VERTEXUV);
        rw::im3d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST, &Indices[batch.FirstIndex], batch.NumIndices);
        rw::im3d::End();
    }
}

void CShadows::RenderIndicatorShadow(uintptr_t ID, uint8 Type, rw::Texture* pTexture, CVector* pCoors, float ForwardX, float ForwardY, float SideX, float SideY, int16 Brightness)
{
    CVector SpriteCoors;
    float DistX, DistY, Dist, ColourMult;
    uint8 Red, Green, Blue;

    if (0)
    {
        DistX = pCoors->x - TheCamera.GetPosition().x;
        DistY = pCoors->y - TheCamera.GetPosition().y;
        Dist = CMaths::Sqrt(DistX * DistX + DistY * DistY);
        ColourMult = (40.0f - Dist) / 40.0f;
        Red = (uint8)(ColourMult * 255.0f);
        Green = (uint8)(ColourMult * 255.0f);
        Blue = (uint8)(ColourMult * 255.0f);
        StoreStaticShadow(ID, Type, pTexture, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness, Red, Green, Blue, 4.0f, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);
    }

    SpriteCoors = *pCoors;
    int32 alpha = 255;
    C3dMarkers::PlaceMarkerSet(ID, MARKER3D_CYLINDER2, SpriteCoors, MAX(ForwardX, -SideY) * 0.8f, COLMISSIONMARKER.red, COLMISSIONMARKER.green, COLMISSIONMARKER.blue, alpha, 2048,
                               0.2f, 0);
    C3dMarkers::PlaceMarkerSet(ID, MARKER3D_CYLINDER2, SpriteCoors, MAX(ForwardX, -SideY) * 0.9f, COLMISSIONMARKER.red, COLMISSIONMARKER.green, COLMISSIONMARKER.blue, alpha, 2048,
                               0.2f, 0);
    C3dMarkers::PlaceMarkerSet(ID, MARKER3D_CYLINDER2, SpriteCoors, MAX(ForwardX, -SideY), COLMISSIONMARKER.red, COLMISSIONMARKER.green, COLMISSIONMARKER.blue, alpha, 2048, 0.2f,
                               0);
}

void CShadows::AffectColourWithLighting(uint8 shadowType, uint8 lightingMult, uint8 origR, uint8 origG, uint8 origB, uint8* r, uint8* g, uint8* b)
{
    float colMult;
    if (shadowType == SHAD_TYPE_ADDITIVE)
        colMult = 1.0f;
    else
    {
        float dayNightLightingMult = 1.0f - cbrGetDayNightBalanceParam();
        dayNightLightingMult = 0.4f + dayNightLightingMult * 0.6f;
        float polyLightingMult = CColTriangle::CalculateLighting(lightingMult, 0.5f);
        polyLightingMult = 0.3f + polyLightingMult * 0.7f;
        colMult = MIN(dayNightLightingMult, polyLightingMult);
    }
    *r = origR * colMult;
    *g = origG * colMult;
    *b = origB * colMult;
}
