#include "ModelPreview.h"

#include "../../Animation/RpAnimBlend.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Peds/PlayerPed.h"
#include "../../Peds/PlayerSlots.h"
#include "../../Renderer/RwStuff/Setup.h"
#include "../../Renderer/World/Renderer.h"
#include "../../Renderer/World/VisibilityPlugins.h"
#include "../../Vehicles/Train.h"
#include "../../Vehicles/Vehicle.h"
#include "../../World/Streaming/Streaming.h"
#include "../../World/World.h"

#include <string.h>

CModelPreview* g_modelPreview;

static const float g_previewPedDistanceScale = -2.25f;
static const float g_previewBoatDistance = -5.5f;
static const float g_previewBoatRadiusScale = 2.5f;
static const float g_previewVehicleDistance = -1.0f;
static const float g_previewHeight = 50.0f;
static const float g_previewObjectDistance = -0.1f;
static const float g_previewObjectRadiusScale = 2.25f;
static const float g_previewVehicleCreationLift = 0.25f;
static rw::V3d g_previewAxes[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};

// the game player slot samp creates the preview ped in
#define PREVIEW_PED_SLOT 208
#pragma todo("previews render at 256 with no anti-aliasing, so they are jagged when stretched: render at 4x and halve down, clamp the texture's addressing")
#define PREVIEW_SIZE 256

static float GetModelCollisionRadius(int model)
{
    CBaseModelInfo* info = model >= 0 && model < NUM_MODEL_INFOS ? CModelInfo::GetModelInfo(model) : nullptr;
    if (!info || !info->HasColModel())
        return 0.0f;
    return info->GetColModel().GetBoundRadius();
}

static bool GetModelCollisionCentre(int model, CVector* centre)
{
    CBaseModelInfo* info = model >= 0 && model < NUM_MODEL_INFOS ? CModelInfo::GetModelInfo(model) : nullptr;
    if (!info || !info->HasColModel())
        return false;
    *centre = info->GetColModel().GetBoundOffset();
    return true;
}

// samp's CGame model helpers, the request/load/has-loaded/release script commands
static bool IsModelAvailable(int model)
{
    if (model <= 20000 && model >= 0)
        return CStreaming::HasModelLoaded(model);
    return true;
}

static void RequestAndLoadModel(int model)
{
    CStreaming::RequestModel(model, STRFLAG_MISSION_REQUIRED);
    CStreaming::LoadAllRequestedModels(false);
}

static void ReleaseModel(int model)
{
    if (model >= 0 && model < 20000 && CStreaming::HasModelLoaded(model))
        CStreaming::SetMissionDoesntRequireModel(model);
}

// samp's CEntity helpers
static void EntityTeleport(CEntity* entity, float x, float y, float z)
{
    entity->Teleport(CVector(x, y, z), false);
}

static void EntityAdd(CPhysical* entity)
{
    if (!entity->m_pMovingListNode)
    {
        entity->SetMoveSpeed(0.0f, 0.0f, 0.0f);
        entity->SetTurnSpeed(0.0f, 0.0f, 0.0f);
        CWorld::Add(entity);
        CVector position = entity->GetPosition();
        EntityTeleport(entity, position.x, position.y, position.z);
    }
}

static void EntityRemove(CPhysical* entity)
{
    if (entity->m_pMovingListNode)
        CWorld::Remove(entity);
}

static void EntitySetCollisionOff(CEntity* entity)
{
    // SetCollisionProcessed(FALSE), SetCollisionFlag(FALSE)
    entity->m_nFlags.bCollisionProcessed = true;
    entity->m_nFlags.bTunnelTransition = true;
    entity->m_nFlags.bUsesCollision = false;
}

static void EntityRotate(CEntity* entity, const CVector* rotation)
{
    rw::Matrix matrix;
    memset(&matrix, 0, sizeof(matrix));
    entity->GetMatrix().UpdateRwMatrix(&matrix);
    if (rotation->x != 0.0f)
        matrix.rotate(&g_previewAxes[0], rotation->x, rw::COMBINEPRECONCAT);
    if (rotation->y != 0.0f)
        matrix.rotate(&g_previewAxes[1], rotation->y, rw::COMBINEPRECONCAT);
    if (rotation->z != 0.0f)
        matrix.rotate(&g_previewAxes[2], rotation->z, rw::COMBINEPRECONCAT);
    // ApplyMatrix
    entity->Remove();
    entity->GetMatrix().UpdateMatrix(&matrix);
    entity->UpdateRwMatrix();
    entity->UpdateRwFrame();
    entity->Add();
}

static void EntityRenderForModelPreview(CEntity* entity)
{
    rw::Object* object = entity->m_pRwObject;
    int16 model = entity->m_nModelIndex;
    if (model >= 400 && model <= 611 && object)
        CVisibilityPlugins::SetupVehicleVariables((rw::Clump*)object);
    entity->PreRender();
    if (object)
    {
        CRenderer::RenderOneNonRoad(entity);
        // its glass went to the boat list, drawn after the scene's fading entities when the preview is gone
        if (entity->GetIsTypeVehicle() && ((CVehicle*)entity)->GetVehicleType() == VEHICLE_TYPE_BOAT)
            CVisibilityPlugins::RenderClumpBoatAlphaAtomics((rw::Clump*)object);
    }
}

static void SetPreviewRenderStates()
{
    rw::SetRenderState(rw::ZTESTENABLE, TRUE);
    rw::SetRenderState(rw::ZWRITEENABLE, TRUE);
}

// samp's CVehicle constructor at a position, heading 0
static CVehicle* CreatePreviewVehicle(int model, float x, float y, float z)
{
    CVehicle* vehicle = nullptr;
    if (model != 538 && model != 537 && model != 570 && model != 569 && model != 449)
    {
        if (!IsModelAvailable(model))
        {
            RequestAndLoadModel(model);
            // samp sleeps until it is in
            if (!IsModelAvailable(model))
                return nullptr;
        }
        vehicle = CVehicle::CreateCarForScript(model, CVector(x, y, z), false);
        if (!vehicle)
            return nullptr;
        vehicle->SetHeading(0.0f);
        vehicle->UpdateRwMatrix();
        vehicle->m_nVehicleFlags.bPetrolTankIsWeakPoint = false;
        vehicle->hFlagsLocal &= ~HF_HYDRAULICS_INSTALLED;
        vehicle->m_nVehicleFlags.bTyresDontBurst = true;
        int type = vehicle->GetVehicleType();
        CVector position(x, y, type != VEHICLE_TYPE_BIKE && type != VEHICLE_TYPE_BMX ? z + g_previewVehicleCreationLift : z);
        vehicle->SetPosition(position);
    }
    else if (model == 570 || model == 569)
    {
        // carriages only come out of an engine's chain
        return nullptr;
    }
    else
    {
        uint32 config = model == 538 ? 5 : (model == 537 ? 3 : 9);
        static const int trainModels[] = {538, 570, 537, 569, 449};
        for (int i = 0; i < 5; i++)
            CStreaming::RequestModel(trainModels[i], STRFLAG_MISSION_REQUIRED);
        CStreaming::LoadAllRequestedModels(false);
        for (int i = 0; i < 5; i++)
            if (!IsModelAvailable(trainModels[i]))
                return nullptr;
        CTrain* engine = nullptr;
        CTrain::CreateMissionTrain(CVector(x, y, z), false, config, &engine, nullptr, -1, -1, true);
        vehicle = engine;
        if (vehicle && vehicle->pDriver)
        {
            CPed* driver = vehicle->pDriver;
            vehicle->RemoveDriver(false);
            CWorld::RemovePed(driver);
        }
    }
    return vehicle;
}

static int CountLoadedVehicleModels()
{
    int count = 0;
    for (int model = 400; model != 611; model++)
        if (CStreaming::ms_aInfoForModel[model].GetStatus() != STRINFO_NOTLOADED)
            ++count;
    return count;
}

// samp's CVehicle destructor
static void DestroyPreviewVehicle(CVehicle* vehicle)
{
    int model = vehicle->GetModelIndex();
    if (model != 538 && model != 537)
    {
        CWorld::Remove(vehicle);
        CWorld::RemoveReferencesToDeletedObject(vehicle);
        delete vehicle;
        if (CModelInfo::GetModelInfo(model)->GetNumRefs() == 0 && CountLoadedVehicleModels() > 80 && IsModelAvailable(model))
            CStreaming::RemoveModel(model);
    }
    else
        CTrain::RemoveOneMissionTrain((CTrain*)vehicle);
}

CModelPreview::CModelPreview()
{
    camera = nullptr;
    frame = nullptr;
    texture = nullptr;
    unknown18 = 0;
    light = nullptr;
    colorRaster = nullptr;
    depthRaster = nullptr;
    Reset();
}

bool CModelPreview::Reset()
{
    light = rw::Light::create(rw::Light::AMBIENT);
    if (light)
    {
        const rw::RGBAf color = {1.0f, 1.0f, 1.0f, 1.0f};
        light->setColor(color.red, color.green, color.blue);
        colorRaster = rw::Raster::create(PREVIEW_SIZE, PREVIEW_SIZE, 0, rw::Raster::CAMERATEXTURE | rw::Raster::C8888);
        depthRaster = rw::Raster::create(PREVIEW_SIZE, PREVIEW_SIZE, 0, rw::Raster::ZBUFFER);
        camera = rw::Camera::create();
        frame = rw::Frame::create();
        rw::V3d position = {0.0f, 0.0f, 50.0f};
        frame->translate(&position, rw::COMBINEPRECONCAT);
        frame->rotate(&g_previewAxes[0], 90.0f, rw::COMBINEPRECONCAT);
        if (camera && frame && colorRaster && depthRaster)
        {
            camera->frameBuffer = colorRaster;
            camera->zBuffer = depthRaster;
            camera->setFrame(frame);
            camera->setFarPlane(300.0f);
            camera->setNearPlane(0.01f);
            rw::V2d window = {0.5f, 0.5f};
            camera->setViewWindow(&window);
            camera->setProjection(rw::Camera::PERSPECTIVE);
            if (Scene.world)
                Scene.world->addCamera(camera);
            texture = rw::Texture::create(colorRaster);
            return true;
        }
    }
    return false;
}

rw::Texture* CModelPreview::RenderPed(int model, uint32 background, const CVector* rotation, float zoom)
{
    rw::Raster* raster = rw::Raster::create(PREVIEW_SIZE, PREVIEW_SIZE, 0, rw::Raster::CAMERATEXTURE | rw::Raster::C8888);
    rw::Texture* result = rw::Texture::create(raster);
    // a remote player using the slot would be clobbered
    CPlayerPed* ped = CWorld::Players[PREVIEW_PED_SLOT].pPed ? nullptr : CreatePlayerPedInSlot(PREVIEW_PED_SLOT, 0, CVector(0.0f, 0.0f, 0.0f), 0.0f);
    if (!raster || !result || !ped)
        return nullptr;
    // 0x42489999, the float below 50.15
    EntityTeleport(ped, 0.0f, zoom * g_previewPedDistanceScale, model != 162 ? 50.05f : 50.149997711181640625f);
    ped->SetSkin(model);
    EntitySetCollisionOff(ped);
    EntityRotate(ped, rotation);
    camera->frameBuffer = raster;
    camera->zBuffer = depthRaster;
    CVisibilityPlugins::SetRenderWareCamera(camera);
    camera->clear((rw::RGBA*)&background, rw::Camera::CLEARIMAGE | rw::Camera::CLEARZ);
    camera->beginUpdate();
    if (Scene.world)
        Scene.world->addLight(light);
    SetPreviewRenderStates();
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    EntityAdd(ped);
    if (ped->m_pRwObject)
        RpAnimBlendClumpUpdateAnimations((rw::Clump*)ped->m_pRwObject, 100.0f, true);
    EntityRenderForModelPreview(ped);
    camera->endUpdate();
    if (Scene.world)
        Scene.world->removeLight(light);
    EntityRemove(ped);
    DestroyPlayerPedInSlot(PREVIEW_PED_SLOT);
    if (CModelInfo::GetModelInfo(model)->GetNumRefs() == 0)
        ReleaseModel(model);
    return result;
}

rw::Texture* CModelPreview::RenderVehicle(int model, uint32 background, const CVector* rotation, float zoom, int primary, int secondary)
{
    rw::Raster* raster = rw::Raster::create(PREVIEW_SIZE, PREVIEW_SIZE, 0, rw::Raster::CAMERATEXTURE | rw::Raster::C8888);
    rw::Texture* result = rw::Texture::create(raster);
    if (model == 570)
        model = 538;
    else if (model == 569)
        model = 537;
    CVehicle* vehicle = CreatePreviewVehicle(model, 0.0f, 0.0f, 50.0f);
    if (!raster || !result || !vehicle)
        return nullptr;
    EntitySetCollisionOff(vehicle);
    float distance = (g_previewVehicleDistance - 2.0f * GetModelCollisionRadius(model)) * zoom;
    if (vehicle->GetVehicleType() == VEHICLE_TYPE_BOAT)
        distance = g_previewBoatDistance - g_previewBoatRadiusScale * GetModelCollisionRadius(model);
    EntityTeleport(vehicle, 0.0f, distance, 50.0f);
    if (primary != -1 && secondary != -1)
    {
        vehicle->m_colour1 = (uint8)primary;
        vehicle->m_colour2 = (uint8)secondary;
    }
    EntityRotate(vehicle, rotation);
    camera->frameBuffer = raster;
    camera->zBuffer = depthRaster;
    CVisibilityPlugins::SetRenderWareCamera(camera);
    camera->clear((rw::RGBA*)&background, rw::Camera::CLEARIMAGE | rw::Camera::CLEARZ);
    camera->beginUpdate();
    if (Scene.world)
        Scene.world->addLight(light);
    SetPreviewRenderStates();
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    EntityAdd(vehicle);
    // samp's g_hookDisableFog keeps the fog off through the render
    EntityRenderForModelPreview(vehicle);
    camera->endUpdate();
    if (Scene.world)
        Scene.world->removeLight(light);
    DestroyPreviewVehicle(vehicle);
    return result;
}

rw::Texture* CModelPreview::RenderObject(int model, uint32 background, const CVector* rotation, float zoom)
{
    rw::Raster* raster = rw::Raster::create(PREVIEW_SIZE, PREVIEW_SIZE, 0, rw::Raster::CAMERATEXTURE | rw::Raster::C8888);
    rw::Texture* result = rw::Texture::create(raster);
    if (!raster || !result)
        return nullptr;
    if (model == 1373 || model == 3118 || model == 3552 || model == 3553)
        model = 18631;
    bool requested = false;
    if (!IsModelAvailable(model))
    {
        requested = TRUE;
        RequestAndLoadModel(model);
        // samp sleeps until it is in
        if (!IsModelAvailable(model))
            return result;
    }
    CBaseModelInfo* info = model >= 0 && model < NUM_MODEL_INFOS ? CModelInfo::GetModelInfo(model) : nullptr;
    rw::Object* object = info ? info->CreateInstance() : nullptr;
    if (!object)
        return result;
    const float distance = (g_previewObjectDistance - g_previewObjectRadiusScale * GetModelCollisionRadius(model)) * zoom;
    CVector centre(0.0f, 0.0f, 0.0f);
    GetModelCollisionCentre(model, &centre);
    rw::Frame* objectFrame = (rw::Frame*)object->parent;
    if (objectFrame)
    {
        rw::V3d position = {-centre.x, distance, g_previewHeight - centre.z};
        objectFrame->translate(&position, rw::COMBINEPRECONCAT);
        if (model == 18631)
            objectFrame->rotate(&g_previewAxes[2], 180.0f, rw::COMBINEPRECONCAT);
        else
        {
            if (rotation->x != 0.0f)
                objectFrame->rotate(&g_previewAxes[0], rotation->x, rw::COMBINEPRECONCAT);
            if (rotation->y != 0.0f)
                objectFrame->rotate(&g_previewAxes[1], rotation->y, rw::COMBINEPRECONCAT);
            if (rotation->z != 0.0f)
                objectFrame->rotate(&g_previewAxes[2], rotation->z, rw::COMBINEPRECONCAT);
        }
    }
    camera->frameBuffer = raster;
    camera->zBuffer = depthRaster;
    CVisibilityPlugins::SetRenderWareCamera(camera);
    camera->clear((rw::RGBA*)&background, rw::Camera::CLEARIMAGE | rw::Camera::CLEARZ);
    camera->beginUpdate();
    if (Scene.world)
        Scene.world->addLight(light);
    SetPreviewRenderStates();
    rw::SetRenderState(rw::ALPHATESTREF, 0);
    rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
    rw::SetRenderState(rw::FOGENABLE, FALSE);
    if (object->type == rw::Atomic::ID)
        ((rw::Atomic*)object)->render();
    else if (object->type == rw::Clump::ID)
        ((rw::Clump*)object)->render();
    camera->endUpdate();
    if (Scene.world)
        Scene.world->removeLight(light);
    if (object->type == rw::Atomic::ID)
    {
        rw::Frame* frame = ((rw::Atomic*)object)->getFrame();
        ((rw::Atomic*)object)->destroy();
        if (frame)
            frame->destroy();
    }
    else if (object->type == rw::Clump::ID)
        ((rw::Clump*)object)->destroy();
    if (requested)
        ReleaseModel(model);
    return result;
}
